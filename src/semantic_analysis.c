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

#define SYMTABLE_START_CAPACITY 256

bool semantic_analysis(node_AST_t *ast_head)
{
    // initialize
    symtable_t symtable = symtable_init(SYMTABLE_START_CAPACITY);
    if (symtable == NULL)
        return false; // alloc error

    // read program head
    node_AST_t *curr_node;
    if (ast_head->type != AST_PROGRAM)
    {
        return false;
    }

    curr_node = ast_head->as.program.first_decl;

    // global functions and variables
    while (curr_node != NULL)
    {
        switch (curr_node->type)
        {
            // TODO
        }
    }
}
