/**
 * @file semantic_analysis.c
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief File with definitions of functions for semantic analysis
 * @date 2026-10-07
 */

#include "semantic_analysis.h"
#include "symtable.h"
#include "util.h"
#include <assert.h>
#include <string.h>

/// The length of UINT32_MAX if written as a string
#define UINT_LIMIT_STRLEN 10

unsigned scope_number = 0;

static inline bool add_scope_id(dynamic_buffer_t *identifier, scope_stack_t *stack)
{
    // +2 for '&' and '\0', UINT_LIMIT_STRLEN for 1 uint
    char scope_id[UINT_LIMIT_STRLEN + 2];
    snprintf(scope_id, sizeof(scope_id) / sizeof(scope_id[0]), "&%u",
             *((unsigned *)(vector_get_data(stack, stack->count - 1))));
    return dynamic_buffer_concat(identifier, scope_id);
}

static inline void change_scope_id(dynamic_buffer_t *identifier, unsigned changed_scope)
{
    // index that holds the info about where the change should be written
    //  -2 because there *must* be at least one char after '&'
    size_t change_idx = identifier->size - 2;
    while (true)
    {
        if (identifier->data[change_idx] == '&')
        {
            change_idx++;
            break;
        }
        change_idx--;
    }
    int write_len    = snprintf(&identifier->data[change_idx], UINT_LIMIT_STRLEN, "%u", changed_scope);
    identifier->size = change_idx + write_len; // size update
}

/* -----------------------PSEUDO SCOPE STACK------------------------- */

#define SCOPE_STACK_START_CAPACITY 16

typedef vector_t scope_stack_t;

static inline bool scope_stack_init(scope_stack_t *scope_stack, size_t init_capacity)
{
    return vector_init(scope_stack, sizeof(unsigned), init_capacity);
}

static inline bool scope_stack_push(scope_stack_t *scope_stack, unsigned scope_number)
{
    return vector_add(scope_stack, &scope_number);
}

static inline unsigned scope_stack_pop(scope_stack_t *scope_stack)
{
    unsigned ret = *((unsigned *)(vector_get_data(scope_stack, scope_stack->count - 1)));
    scope_stack->count--;
    return ret;
}

/* ------------------------------------------------------------------ */

bool are_same_types(semantic_datatype_t *type_1, semantic_datatype_t *type_2)
{
    if (!DT_ARE_SAME_DATATYPES(type_1->base_type, type_2->base_type))
        return false;

    if (type_1->class_types_count != type_2->class_types_count)
        return false;

    // gotta do this O(N^2) search, because of random order (I HATE ALGEBDT)
    for (unsigned i = 0; i < type_1->class_types_count; i++)
    {
        // TODO fix in ast.h
        char *class_id_1 = class_ids_vector_get_data(&type_1->class_types.class_ids, i);
        bool found       = false;

        for (unsigned j = 0; j < type_2->class_types_count; j++)
        {
            char *class_id_2 = class_ids_vector_get_data(&type_2->class_types.class_ids, j);

            if (strcmp(class_id_1, class_id_2) == 0)
            {
                found = true;
                break;
            }
        }

        if (!found)
            return false;
    }

    return true;
}

bool datatype_is_subset(semantic_datatype_t *set, semantic_datatype_t *subset)
{
    // masking with set should return subset (set:1110 & subset:0100 = 0100)
    if (((set->base_type) & (subset->base_type)) != subset->base_type)
        return false;

    // check all classes
    if (subset->class_types_count > set->class_types_count)
        return false;

    // set must contain all classes of subset
    for (unsigned i = 0; i < subset->class_types_count; i++)
    {
        char *class_id_1 = class_ids_vector_get_data(&subset->class_types.class_ids, i);
        bool found       = false;

        for (unsigned j = 0; j < set->class_types_count; j++)
        {
            char *class_id_2 = class_ids_vector_get_data(&set->class_types.class_ids, j);
            if (strcmp(class_id_1, class_id_2) == 0)
            {
                found = true;
                break;
            }
        }

        if (!found)
            return false;
    }

    return true;
}

void datatypes_combine(semantic_datatype_t *dst, semantic_datatype_t *src)
{
    // macro bitwise OR magic
    dst->base_type |= src->base_type;

    for (unsigned i = 0; i < src->class_types_count; i++)
    {
        char *class_id_1 = class_ids_vector_get_data(&src->class_types.class_ids, i);
        bool found       = false;

        for (unsigned j = 0; j < dst->class_types_count; j++)
        {
            char *class_id_2 = class_ids_vector_get_data(&dst->class_types.class_ids, i);
            if (strcmp(class_id_1, class_id_2) == true)
            {
                found = true;
                break;
            }
        }

        // add only if not already contained
        if (!found)
            class_ids_vector_add(&dst->class_types.class_ids, class_id_1);
    }
}

static inline void semantic_datatype_clear(semantic_datatype_t *datatype)
{
    datatype->base_type         = DT_EMPTY;
    datatype->class_types_count = 0;
}

symtable_element_t *find_id_in_symtable(dynamic_buffer_t *identifier, symtable_t symtable, scope_stack_t *stack)
{
    size_t orig_stack_count = stack->count;
    unsigned curr_scope_id;

    // need to add something first so that the change_scope_id function works
    if (!add_scope_id(identifier, stack))
        return NULL; // alloc fail

    // pop from stack until the id is found
    do
    {
        curr_scope_id = scope_stack_pop(stack);

        // change scope id to the current stack top
        change_scope_id(identifier, curr_scope_id);

        // try to find the value in symtable
        symtable_element_t *elem = symtable_find(symtable, identifier->data);

        // found
        if (elem != NULL)
        {
            // restore the stack size
            stack->count = orig_stack_count;
            return elem;
        }
    }
    while (curr_scope_id != 0);

    // restore and return not found
    stack->count = orig_stack_count;
    return NULL;
}

bool resolve_expression(node_AST_t *expr, symtable_t symtable, scope_stack_t *stack, semantic_datatype_t *res_dt)
{
    // To resolve an expression, all datatypes included must be the same (I think (hope))
    switch (expr->type)
    {
    // binary operator
    case AST_BIN_OP:

        // both sides must be the same datatype
        semantic_datatype_t *left_res_dt = ast_type_create();
        if (!resolve_expression(expr->as.bin_op.left, symtable, stack, left_res_dt))
            goto ast_bin_err;
        if (!resolve_expression(expr->as.bin_op.right, symtable, stack, res_dt))
            goto ast_bin_err;

        // binary operations are undefined on classes (I hope)
        if (left_res_dt->class_types_count > 0 || res_dt->class_types_count > 0)
        {
            // TODO err report
            goto ast_bin_err;
        }

        // '&&' and '||' must be between booleans
        if (expr->as.bin_op.op_type == TT_BOOL_OPERATOR) //! TODO logical operators (&& type == BOP_AND)
        {
            if (!(DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_BOOL) &&
                  DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL)))
            {
                // TODO err report
                goto ast_bin_err;
            }
        }
        // not a logical operator, therefore must be numbers or string concatenation
        else
        {
            // binary operations are only defined on numbers
            datatype_t unwanted_types_mask = DT_UNIT | DT_BOOL | DT_STRING;
            if ((unwanted_types_mask & left_res_dt->base_type) != 0)
            {
                // only let pass if plus and both are strictly strings
                if (!((expr->as.bin_op.op_type == TT_OPERATOR) && expr->as.bin_op.op == OP_PLUS &&
                      DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_STRING) &&
                      DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_STRING)))
                {
                    // TODO error report
                    goto ast_bin_err;
                }
            }

            // resolved now, check if both same type
            // TODO maybe both should be only ONE datatype
            if (!DT_ARE_SAME_DATATYPES(left_res_dt->base_type, res_dt->base_type))
            {
                // there can only be one case in which this passes
                // when one is STRICTLY Int and the other one is STRICTLY Double

                // left is int
                if ((DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_INT) &&
                     DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_DOUBLE)))
                {
                    // add cast2float
                    node_AST_t *cast_node = ast_node_create(AST_CAST_INT2FLOAT);
                    if (cast_node == NULL)
                    {
                        // TODO internal error
                        goto ast_bin_err;
                    }

                    cast_node->as.cast.operand = expr->as.bin_op.left;
                    expr->as.bin_op.left       = cast_node;

                    goto ast_bin_pass;
                }

                // right is int
                if ((DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_INT) &&
                     DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_DOUBLE)))
                {
                    // add cast2float
                    node_AST_t *cast_node = ast_node_create(AST_CAST_INT2FLOAT);
                    if (cast_node == NULL)
                    {
                        // TODO internal error
                        goto ast_bin_err;
                    }

                    cast_node->as.cast.operand = expr->as.bin_op.right;
                    expr->as.bin_op.right      = cast_node;

                    goto ast_bin_pass;
                }

                // TODO possibly error report
                goto ast_bin_err;
            }
        }

    ast_bin_pass:
        // now we know they are the same types
        ast_type_free(left_res_dt);
        return true;

    ast_bin_err:
        ast_type_free(left_res_dt);
        return false;

    // unary operator
    case AST_UNARY_OP:

        // resolve datatype
        if (!resolve_expression(expr->as.unary_op.operand, symtable, stack, res_dt))
        {
            // TODO internal error
            return false;
        }

        // check if the datatype is valid for this operator

        // classes definitely undefined
        if (res_dt->class_types_count > 0)
        {
            // TODO error report
            return false;
        }

        // if unary NOT, must be bool
        if (expr->as.unary_op.op_type == TT_BOOL_OPERATOR)
        {
            // assert(expr->as.unary_op.bool_op == ) //TODO must be the not //TODO debug
            if (!DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL))
            {
                // TODO err
                return false;
            }
        }
        else
        {
            assert(expr->as.unary_op.op_type == TT_OPERATOR); // TODO debug
            datatype_t unwanted_types_mask = DT_UNIT | DT_BOOL | DT_STRING;
            if ((res_dt->base_type & unwanted_types_mask) != 0)
            {
                // TODO err
                return false;
            }
        }

        // here, it got through all checks, so valid
        return true;

    // fun call
    case AST_FUNC_CALL:

        //! TODO
        // if the function datatype is unresolved, "reserve the stack"
        // if I'm not mistaken, it can be done by pushing an extra 0 (global stack)
        // then, the stack for the next function will be built on top of the current stack
        // I must not forget to pop the stack at the end
        // then, of course, resolve

        break;
    }
}

// PRE - THIS FUNCTION DOES NOT INCREASE SCOPE_NUMBER (need to do it beforehand)
bool resolve_block(node_AST_t *block_p, symtable_t *symtable, scope_stack_t *stack, semantic_datatype_t *ret_dt)
{
    node_AST_t *curr_node = block_p->as.block.first_stmt;
    assert(curr_node != NULL); // TODO remove - debug

    while (curr_node != NULL)
    {
        if (ret_dt != NULL)
            semantic_datatype_clear(ret_dt);

        switch (curr_node->type)
        {
        // var/val declaration and assignment
        case AST_VAR_DECL:
            // add to symtable
            if (!add_scope_id(&curr_node->as.var_decl.name, stack))
            {
                // TODO internal error
                return false;
            }
            symtable_element_t *var_elem = symtable_lookup_add(symtable, curr_node->as.var_decl.name.data);

            // if previously declared...
            if (var_elem->type != STE_UNKNOWN)
            {
                // TODO err - redefinition
                return false;
            }

            // assign declared datype
            if (curr_node->as.var_decl.declared_type != false)
            {
                var_elem->datatype = curr_node->as.var_decl.declared_type;
            }

            // determine type (val/var)
            if (curr_node->as.var_decl.kind == VAR_KIND_VAL)
                var_elem->type = STE_VAL;
            else
                var_elem->type = STE_VAR;

            //! TODO eval expression
            //! TODO set ret_dt

            break;

        // assignment
        case AST_ASSIGN:
            symtable_element_t *var = find_id_in_symtable(&curr_node->as.assign.target_name, *symtable, stack);

            if (var == NULL)
            {
                // TODO err - undefined variable
                return false;
            }

            if (var->type != STE_VAR)
            {
                // TODO unmatching type for assignment or val editation
                return false;
            }

            //! TODO eval expression

            // !TODO ret_dt set

            break;

        // if (expression or not)
        case AST_IF:
            //! TODO eval expression with cond, must be of type Bool

            // resolve then
            scope_number++;
            scope_stack_push(stack, scope_number);
            if (!resolve_block(curr_node->as.if_stmt.then_body, symtable, stack, ret_dt))
            {
                // TODO error
                return false;
            }
            scope_stack_pop(stack);

            // if there is else, resolve it
            if (curr_node->as.if_stmt.else_body != NULL)
            {
                scope_number++;
                scope_stack_push(stack, scope_number);
                semantic_datatype_t *else_dt = ast_type_create(); // need to create a completely new datatype
                if (!resolve_block(curr_node->as.if_stmt.else_body, symtable, stack, else_dt))
                {
                    // TODO error
                    ast_type_free(else_dt);
                    return false;
                }
                scope_stack_pop(stack);

                // combine types of then and else - that is the resulting ret_dt
                if (ret_dt != NULL)
                {
                    datatypes_combine(ret_dt, else_dt);
                }

                ast_type_free(else_dt);
            }
            // if else is missing, the evaluation is whatever the body of if returns plus Unit
            else if (ret_dt != NULL)
            {
                ret_dt->base_type |= DT_UNIT;
            }

            break;

        // while
        case AST_WHILE:
            //! TODO eval expression with cond, must be Bool

            scope_number++;
            scope_stack_push(stack, scope_number);
            resolve_block(curr_node->as.while_stmt.body, symtable, stack, NULL);
            scope_stack_pop(stack);

            // value of while loop is unit
            if (ret_dt != NULL)
                ret_dt->base_type = DT_UNIT;
            break;

        case AST_FOR:
            //! TODO resolve start expression, end expression, step expression and all guard expressions

            scope_number++;
            scope_stack_push(stack, scope_number);
            if (!resolve_block(curr_node->as.for_stmt.body, symtable, stack, NULL))
            {
                // TODO err
                return false;
            }
            scope_stack_pop(stack);

            // datatype of for is unit
            if (ret_dt != NULL)
                ret_dt->base_type = DT_UNIT;

            break;

        // case class match (I HATE ALGEBDT)
        case AST_MATCH:
            //! TODO resolve tested_expr
            //! TODO all match cases MUST be a subset of tested_expr
            break;

        //! TODO case return (functions only)

        // something else - must be an expression
        default:
            //! TODO
        }

        curr_node = curr_node->next;
    }
}

semantic_datatype_t *resolve_function_body(node_AST_t *fun_node, symtable_t *symtable, scope_stack_t *stack)
{
    scope_number++;
    scope_stack_push(&stack, scope_number);

    // resolve parameters - add them to symtable as local vals
    node_AST_t *param = fun_node->as.fun_decl.first_param;
    while (param != NULL)
    {
        if (!add_scope_id(&param->as.param.name, stack))
        {
            // TODO internal error
            return NULL;
        }
        symtable_element_t *elem = symtable_lookup_add(symtable, param->as.param.name.data);
        if (elem->type != STE_UNKNOWN) // if already added
        {
            // TODO error - double parameter with the same name
            return NULL;
        }
        elem->datatype = param->as.param.data_type;
        elem->type     = STE_VAL; // parameters are read-only

        param = param->next;
    }

    // resolve function body
    node_AST_t *body_command = fun_node->as.fun_decl.body->as.block.first_stmt;
    while (body_command != NULL)
    {
        switch (body_command->type)
        {
        // var/val declaration and assignment
        case AST_VAR_DECL:
            // add to symtable
            if (!add_scope_id(&body_command->as.var_decl.name, stack))
            {
                // TODO internal error
                return NULL;
            }
            symtable_element_t *var_elem = symtable_lookup_add(symtable, body_command->as.var_decl.name.data);

            // if previously declared...
            if (var_elem->type != STE_UNKNOWN)
            {
                // TODO err - redefinition
                return NULL;
            }

            // assign declared datype
            if (body_command->as.var_decl.declared_type != NULL)
            {
                var_elem->datatype = body_command->as.var_decl.declared_type;
            }

            // determine type (val/var)
            if (body_command->as.var_decl.kind == VAR_KIND_VAL)
                var_elem->type = STE_VAL;
            else
                var_elem->type = STE_VAR;

            //! TODO eval expression

            break;

        // assignment
        case AST_ASSIGN:
            symtable_element_t *var = find_id_in_symtable(&body_command->as.assign.target_name, *symtable, stack);

            if (var == NULL)
            {
                // TODO err - undefined variable
                return NULL;
            }

            if (var->type != STE_VAR)
            {
                // TODO unmatching type for assignment or val editation
                return NULL;
            }

            //! TODO eval expression

            break;

        // if (expression or not)
        case AST_IF:
            //! TODO
            break;

        // while
        case AST_WHILE:
            //! TODO
            break;

        // case class match (I HATE ALGEBDT
        case AST_MATCH:
            //! TODO
            break;

        //! TODO case return

        // something else - must be an expression
        default:
            //! TODO
        }
    }

    scope_stack_pop(&stack);
}

#define SYMTABLE_START_CAPACITY 256

bool semantic_analysis(node_AST_t *ast_head)
{
    // initialize
    symtable_t symtable = symtable_init(SYMTABLE_START_CAPACITY);
    if (symtable == NULL)
        return false; // alloc error

    scope_stack_t scope_stack;
    if (!scope_stack_init(&scope_stack, SCOPE_STACK_START_CAPACITY))
    {
        symtable_free(symtable);
        return false;
    }

    // read program head
    node_AST_t *curr_node;
    if (ast_head->type != AST_PROGRAM)
    {
        return false;
    }

    // start stack with 0 - the global stack id
    scope_stack_push(&scope_stack, 0);
    curr_node             = ast_head->as.program.first_decl; // global node
    bool main_encountered = false; // info on whether main function has been encountered already

    // load all top-level constructs
    // basically, I'm loading them all to minimise unresolved issues
    // and then to make resolution possible
    while (curr_node != NULL)
    {
        switch (curr_node->type)
        {
        case AST_FUN_DECL:

            // check main
            if (curr_node->as.fun_decl.is_main)
            {
                if (curr_node->as.fun_decl.is_main)
                {
                    if (!main_encountered)
                        main_encountered = true;
                    // TODO else - error
                }
            }

            // add to symtable
            symtable_element_t *fun_elem = symtable_lookup_add(&symtable, curr_node->as.fun_decl.name.data);

            // if not first occurence
            if (fun_elem->datatype != STE_UNKNOWN)
            {
                // TODO error - double occurence
                return false;
            }

            fun_elem->type = STE_FUNCTION;

            // if explicit return type, set it
            if (curr_node->as.fun_decl.ret_type != NULL)
                fun_elem->datatype = curr_node->as.fun_decl.ret_type;

            // not resolved yet
            fun_elem->fun_res_state = RS_UNRESOLVED;

            // set reference here
            fun_elem->fun_node = curr_node;

            fun_elem->is_member_function = false;

            break;

        case AST_EXTENSION:

            //! TODO convert to equivalent function form

            break;

        case AST_CASE_CLASS:

            // add to symtable
            symtable_element_t *class_elem = symtable_lookup_add(&symtable, curr_node->as.case_class.name.data);

            // if not first occurence
            if (class_elem->datatype != STE_UNKNOWN)
            {
                // TODO error - double occurence
                return false;
            }

            class_elem->type = STE_CASE_CLASS;

            // create datatype for this (I STILL HATE ALGEBDT)
            semantic_datatype_t *class_dt = ast_type_create();
            class_dt->base_type           = DT_EMPTY;

            // create vector for datatype array
            semantic_class_type_t *dt_cl_type = malloc(sizeof(semantic_class_type_t));
            datatype_vector_t *dt_vec         = &dt_cl_type->base_types;
            if (dt_vec == NULL || !vector_init(dt_vec, sizeof(datatype_t), 4))
            {
                // TODO internal error
                return false;
            }

            // iterate through parameters - add that to the datatype
            node_AST_t *curr_dt = curr_node->as.case_class.first_field;
            assert(curr_dt != NULL); // TODO debug
            while (curr_dt != NULL)
            {
                if (curr_dt->as.param.data_type == NULL)
                {
                    // TODO error - must be explicit
                    return false;
                }
                if (curr_dt->as.param.data_type->class_types_count > 0)
                {
                    // TODO error - don't support nested classes
                    return false;
                }

                // add datatype to vector
                if (!datatype_vector_add(dt_vec, curr_dt->as.param.data_type->base_type))
                {
                    // TODO internal error
                    return false;
                }

                curr_dt = curr_dt->next;
            }

            // add to semantic_datatype
            class_dt->class_types_count       = 1;
            class_dt->class_types.class_types = dt_cl_type;

            // finally, add the damn type to the symtable
            class_elem->datatype = class_dt;

            break;

        case AST_TYPE_ALIAS:

            // add to symtable
            symtable_element_t *alias_elem = symtable_lookup_add(&symtable, curr_node->as.type_alias.alias_name.data);

            // if not first occurence
            if (alias_elem->datatype != STE_UNKNOWN)
            {
                // TODO error - double occurence
                return false;
            }

            alias_elem->type = STE_TYPE_ALIAS;

            alias_elem->datatype = curr_node->as.type_alias.target_type;

            break;
        }

        curr_node = curr_node->next;
    }

    // reset the curr node to the start
    curr_node = ast_head->as.program.first_decl;

    // global functions and variables
    while (curr_node != NULL)
    {
        //! TODO probably rewrite all

        switch (curr_node->type)
        {
        case AST_FUN_DECL:

            // construct unique id for function
            if (!add_scope_id(&curr_node->as.fun_decl.name, &scope_stack))
            {
                // TODO internal error, free all
                return false;
            }

            // add to symtable
            symtable_element_t *fun_elem = symtable_lookup_add(&symtable, curr_node->as.fun_decl.name.data);

            // if not first occurence
            if (fun_elem->datatype != STE_UNKNOWN)
            {
                // TODO error - double occurence
                return false;
            }

            fun_elem->type = STE_FUNCTION;

            // if explicit return type, set it
            if (curr_node->as.fun_decl.ret_type != NULL)
                fun_elem->datatype = curr_node->as.fun_decl.ret_type;

            break;
        }

        curr_node = curr_node->next;
    }
}
