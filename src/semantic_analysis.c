/**
 * @file semantic_analysis.c
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief File with definitions of functions for semantic analysis
 * @date 2026-10-07
 */

#include "semantic_analysis.h"
#include "symtable.h"
#include "util.h"

/// The length of UINT32_MAX if written as a string
#define UINT_LIMIT_STRLEN 10

unsigned scope_number = 0;

static inline bool add_scope_id(dynamic_buffer_t *identifier)
{
    // +2 for '&' and '\0', UINT_LIMIT_STRLEN for 1 uint
    char scope_id[UINT_LIMIT_STRLEN + 2];
    snprintf(scope_id, sizeof(scope_id) / sizeof(scope_id[0]), "&%u", scope_number);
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

            // TODO

            break;
        }

        curr_node = curr_node->next;
    }
}
