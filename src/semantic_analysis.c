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

/// The length of UINT32_MAX if written as a string
#define UINT_LIMIT_STRLEN 10

unsigned scope_number = 0;

static inline bool add_scope_id(dynamic_buffer_t *identifier)
{
    // +2 for '&' and '\0', UINT_LIMIT_STRLEN for 1 uint
    char scope_id[UINT_LIMIT_STRLEN + 2];
    snprintf(scope_id, sizeof(scope_id) / sizeof(scope_id[0]), "&%u",
             scope_number); // TODO fix (need to add from top of the stack, not the number)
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

symtable_element_t *find_id_in_symtable(dynamic_buffer_t *identifier, symtable_t symtable, scope_stack_t *stack)
{
    size_t orig_stack_count = stack->count;
    unsigned curr_scope_id;

    // need to add something first so that the change_scope_id function works
    if (!add_scope_id(identifier))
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

// PRE - THIS FUNCTION DOES NOT INCREASE SCOPE_NUMBER (need to do it beforehand)
semantic_datatype_t *resolve_block(node_AST_t *block_p, symtable_t *symtable, scope_stack_t *stack)
{
    // get return semantic datatype
    semantic_datatype_t *ret_dt = ast_type_create();

    node_AST_t *curr_node = block_p->as.block.first_stmt;
    assert(curr_node != NULL); // TODO remove - debug

    while (curr_node != NULL)
    {
        switch (curr_node->type)
        {
        // var/val declaration and assignment
        case AST_VAR_DECL:
            // add to symtable
            if (!add_scope_id(&curr_node->as.var_decl.name))
            {
                // TODO internal error
                return NULL;
            }
            symtable_element_t *var_elem = symtable_lookup_add(symtable, curr_node->as.var_decl.name.data);

            // if previously declared...
            if (var_elem->type != STE_UNKNOWN)
            {
                // TODO err - redefinition
                return NULL;
            }

            // assign declared datype
            if (curr_node->as.var_decl.declared_type != NULL)
            {
                var_elem->datatype = curr_node->as.var_decl.declared_type;
            }

            // determine type (val/var)
            if (curr_node->as.var_decl.kind == VAR_KIND_VAL)
                var_elem->type = STE_VAL;
            else
                var_elem->type = STE_VAR;

            //! TODO eval expression

            break;

        // assignment
        case AST_ASSIGN:
            symtable_element_t *var = find_id_in_symtable(&curr_node->as.assign.target_name, *symtable, stack);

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
            //! TODO eval expression with cond, must be of type Bool

            // resolve then
            scope_number++;
            scope_stack_push(stack, scope_number);
            semantic_datatype_t *then_dt = resolve_block(curr_node->as.if_stmt.then_body, symtable, stack);
            scope_stack_pop(stack);

            // if there is else, resolve it
            if (curr_node->as.if_stmt.else_body != NULL)
            {
                scope_number++;
                scope_stack_push(stack, scope_number);
                semantic_datatype_t *else_dt = resolve_block(curr_node->as.if_stmt.else_body, symtable, stack);
                scope_stack_pop(stack);

                //! TODO combine types of then and else and set them to ret_dt
                ast_type_free(else_dt);
            }
            //! TODO add Unit to then_dt and set to ret_dt
            ast_type_free(then_dt);
            break;

        // while
        case AST_WHILE:
            //! TODO eval expression with cond, must be Bool

            scope_number++;
            scope_stack_push(stack, scope_number);
            semantic_datatype_t *while_dt = resolve_block(curr_node->as.while_stmt.body, symtable, stack);
            scope_stack_pop(stack);

            //! TODO set ret_dt to while_dt (which will be Unit, so maybe skip?)
            break;

        case AST_FOR:
            //! TODO resolve start expression, end expression, step expression and all guard expressions

            scope_number++;
            scope_stack_push(stack, scope_number);
            semantic_datatype_t *for_dt =
                resolve_block(curr_node->as.for_stmt.body, symtable, stack); // TODO also unneeded
            scope_stack_pop(stack);

            //! TODO set ret_type to unit
            break;

        // case class match (I HATE ALGEBDT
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
        if (!add_scope_id(&param->as.param.name))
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
        elem->resolved = true;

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
            if (!add_scope_id(&body_command->as.var_decl.name))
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

    // global functions and variables
    while (curr_node != NULL)
    {
        switch (curr_node->type)
        {
        case AST_FUN_DECL:
            // check main
            if (curr_node->as.fun_decl.is_main)
            {
                if (!main_encountered)
                    main_encountered = true;
                // TODO else - error
            }

            // construct unique id for function
            if (!add_scope_id(&curr_node->as.fun_decl.name))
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
