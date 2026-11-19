/**
 * @file ast.c
 * @authors TBD
 * @brief AST functions implementation
 * @date 2026-11-11
 */

#include "ast.h"
#include "error.h"
#include <stdlib.h>

#define CLASS_IDS_VECTOR_START_CAPACITY 2

/**
 * @brief checks for allocation fail
 * @param node newly created node
 */
void node_null_check(node_AST_t *node)
{
    if (node == NULL)
    {
        error_report(INTERNAL_ERROR, "allocation of ast node failed\n");
        exit(LEXICAL_ERROR);
    }
}

semantic_datatype_t *ast_type_create()
{
    semantic_datatype_t *new_datatype = malloc(sizeof(semantic_datatype_t));
    if (new_datatype == NULL)
        return NULL;
    new_datatype->has_been_semantized     = false;
    new_datatype->class_types_count       = 0;
    new_datatype->base_type               = DT_EMPTY;
    new_datatype->class_types.class_types = NULL;
    return new_datatype;
}

bool ast_type_add_class_id(semantic_datatype_t *type, char *class_id)
{
    // if no classes yet, no malloc done
    if (type->class_types_count == 0)
    {
        if (!vector_init(&type->class_types.class_ids, sizeof(char *), CLASS_IDS_VECTOR_START_CAPACITY))
            return false;
    }

    // attempt to add using the inline function
    bool res = class_ids_vector_add(&type->class_types.class_ids, class_id);
    if (res)
        type->class_types_count++;
    return res;
}

void ast_type_add_base_type(semantic_datatype_t *type, datatype_t base_type)
{
    type->base_type = DT_COMBINE_TYPES(type->base_type, base_type);
}

bool ast_type_alloc_class_types(semantic_datatype_t *type)
{
    assert(type->class_types.class_types == NULL); // TODO debug
    if (type->class_types_count > 0)
    {
        // allocate as many places for vectors as needed
        type->class_types.class_types = malloc(sizeof(semantic_class_type_t) * type->class_types_count);
        if (type->class_types.class_types == NULL)
            return false; // alloc fail

        // init individual vectors
        for (size_t i = 0; i < type->class_types_count; i++)
        {
            if (!vector_init(&type->class_types.class_types[i].base_types, sizeof(datatype_t), 8))
            {
                // TODO free
                return false;
            }
        }
    }

    return true;
}

// copies the data from one vector to the other
bool ast_type_add_class_type(semantic_datatype_t *type, datatype_vector_t *dt_vec, size_t idx)
{
    datatype_vector_t *dst = &type->class_types.class_types[idx].base_types;

    for (size_t i = 0; i < dt_vec->count; i++)
    {
        if (!datatype_vector_add(dst, datatype_vector_get_data(dt_vec, i)))
            return false;
    }
    return true;
}

dynamic_buffer_t string_pointer_provider(token_t *Token)
{
    dynamic_buffer_t vracenka    = Token->value.identifier;
    Token->value.identifier.data = NULL;
    return vracenka;
}

void ast_append_node(node_AST_t **head, node_AST_t *new_node)
{
    if (head == NULL || new_node == NULL)
        return;

    while (*head != NULL)
    {
        head = &((*head)->next);
    }

    *head = new_node;
}

void ast_node_free(node_AST_t *node)
{
    if (node == NULL)
        return;

    ast_node_free(node->next);

    if (node->semantic_type != NULL)
        ast_type_free(node->semantic_type);

    /// FREE all strings and under nodes and datatypes and literals
    switch (node->type)
    {
    case AST_PROGRAM:
        ast_node_free(node->as.program.first_decl);
        break;

    case AST_FUN_DECL:
        dynamic_buffer_free(&node->as.fun_decl.name);
        ast_node_free(node->as.fun_decl.first_param);
        ast_type_free(node->as.fun_decl.ret_type);
        ast_node_free(node->as.fun_decl.body);
        break;

    case AST_EXTENSION:
        dynamic_buffer_free(&node->as.extension.recv_name);
        ast_type_free(node->as.extension.recv_type);
        ast_node_free(node->as.extension.first_method);
        break;

    case AST_CASE_CLASS:
        dynamic_buffer_free(&node->as.case_class.name);
        ast_node_free(node->as.case_class.first_field);
        break;

    case AST_TYPE_ALIAS:
        dynamic_buffer_free(&node->as.type_alias.alias_name);
        ast_type_free(node->as.type_alias.target_type);
        break;

    case AST_PARAM:
        dynamic_buffer_free(&node->as.param.name);
        ast_type_free(node->as.param.data_type);
        break;

    case AST_BLOCK:
        ast_node_free(node->as.block.first_stmt);
        break;

    case AST_VAR_DECL:
        dynamic_buffer_free(&node->as.var_decl.name);
        ast_type_free(node->as.var_decl.declared_type);
        ast_node_free(node->as.var_decl.init_expr);
        break;

    case AST_ASSIGN:
        dynamic_buffer_free(&node->as.assign.target_name);
        ast_node_free(node->as.assign.expr);
        break;

    case AST_IF:
        ast_node_free(node->as.if_stmt.cond);
        ast_node_free(node->as.if_stmt.then_body);
        ast_node_free(node->as.if_stmt.else_body);
        break;

    case AST_WHILE:
        ast_node_free(node->as.while_stmt.cond);
        ast_node_free(node->as.while_stmt.body);
        break;

    case AST_FOR:
        dynamic_buffer_free(&node->as.for_stmt.iter_name);
        ast_node_free(node->as.for_stmt.start_expr);
        ast_node_free(node->as.for_stmt.end_expr);
        ast_node_free(node->as.for_stmt.step_expr);
        ast_node_free(node->as.for_stmt.first_guard);
        ast_node_free(node->as.for_stmt.body);
        break;

    case AST_MATCH:
        ast_node_free(node->as.match_stmt.tested_expr);
        ast_node_free(node->as.match_stmt.first_case);
        break;

    case AST_CASE_BRANCH:
        dynamic_buffer_free(&node->as.case_branch.ident_name);
        ast_type_free(node->as.case_branch.pat_type);
        ast_node_free(node->as.case_branch.pat_node);
        ast_node_free(node->as.case_branch.first_destruct_id);
        ast_node_free(node->as.case_branch.first_guard);
        ast_node_free(node->as.case_branch.body_expr);
        break;

    case AST_BIN_OP:
        ast_node_free(node->as.bin_op.left);
        ast_node_free(node->as.bin_op.right);
        break;

    case AST_UNARY_OP:
        ast_node_free(node->as.unary_op.operand);
        break;

    case AST_IDENTIFIER:
        dynamic_buffer_free(&node->as.ident.name);
        break;

    case AST_FUNC_CALL:
        dynamic_buffer_free(&node->as.func_call.func_name);
        ast_node_free(node->as.func_call.first_arg);
        break;

    case AST_MEMBER_ACCESS:
        ast_node_free(node->as.member_access.target);
        dynamic_buffer_free(&node->as.member_access.member_name);
        ast_node_free(node->as.member_access.first_arg);
        break;

    case AST_CLASS_CONSTRUCT:
        dynamic_buffer_free(&node->as.class_construct.class_name);
        ast_node_free(node->as.class_construct.first_arg);
        break;

    case AST_CLASS_ACCESS:
        dynamic_buffer_free(&node->as.class_access.class_identifier);
        break;

    case AST_LITERAL:
        if (node->as.literal.lit.lit_type == LT_STRING)
        {
            free(node->as.literal.lit.string_val);
        }
        break;

    case AST_IPS_STRING:
        ast_node_free(node->as.ips_string.first_part);
        break;

    case AST_IPS_TEXT_PART:
        free(node->as.ips_text.text);
        break;

    case AST_CAST_INT2FLOAT:
        ast_node_free(node->as.cast.operand);
        break;

    case AST_RETURN:
        ast_node_free(node->as._return.expression);
        break;
    }

    free(node);
}

node_AST_t *ast_node_create(ast_node_type_t type)
{
    node_AST_t *result = calloc(1, sizeof(node_AST_t));
    node_null_check(result);

    result->type = type;
    result->next = NULL;

    return result;
}

void ast_type_free(semantic_datatype_t *type)
{
    if (type == NULL)
        return;

    if (type->class_types_count > 0)
    {
        // semantic free
        if (type->has_been_semantized)
        {
            if (type->class_types.class_types != NULL)
            {
                for (unsigned i = 0; i < type->class_types_count; i++)
                {
                    vector_free(&type->class_types.class_types[i].base_types);
                }
            }
        }

        // char *s stay till the end, free them as well
        for (size_t i = 0; i < type->class_types.class_ids.count; i++)
        {
            free(((char **)(type->class_types.class_ids.data))[i]);
        }
        vector_free(&type->class_types.class_ids);
    }

    free(type);
}

node_AST_t *ast_create_literal_node(literal_t lit)
{
    node_AST_t *literalek = ast_node_create(AST_LITERAL);

    literalek->as.literal.lit = lit;
    return literalek;
}