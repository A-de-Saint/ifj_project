/**
 * @file semantic_util.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Helper utility functions for semantic_analysis.h
 * @date 2026-11-24
 */

#include "ast.h"
#include "error.h"
#include "symtable.h"
#include "util.h"

/* -----------------------HELPER MACROS------------------------------ */

extern node_AST_t *resolving_func;

extern error_code_t err_code;

// Helper macro for better error reports (includes function that is being resolved (if possible))
// AI Disclaimer: I used Google Gemini to generate this macro
#define SEM_ERR(format, ...)                                                               \
    error_report(err_code, "%s%s%s" format, resolving_func != NULL ? "in function '" : "", \
                 resolving_func != NULL ? resolving_func->as.fun_decl.name.data : "",      \
                 resolving_func != NULL ? "': " : "", ##__VA_ARGS__)

/* -----------------------PSEUDO SCOPE STACK------------------------- */

extern unsigned scope_number;

#define SCOPE_STACK_START_CAPACITY 16

typedef vector_t scope_stack_t;

/// Allocs scope stack
static inline bool scope_stack_init(scope_stack_t *scope_stack, size_t init_capacity)
{
    return vector_init(scope_stack, sizeof(unsigned), init_capacity);
}

/// Pushes scope_number on scope_stack
static inline bool scope_stack_push(scope_stack_t *scope_stack, unsigned scope_number)
{
    return vector_add(scope_stack, &scope_number);
}

/// Pushes returns scope number on top of stack and decreases stack size
static inline unsigned scope_stack_pop(scope_stack_t *scope_stack)
{
    unsigned ret = *((unsigned *)(vector_get_data(scope_stack, scope_stack->count - 1)));
    scope_stack->count--;
    return ret;
}

/// Frees scope_stack
static inline void scope_stack_free(scope_stack_t *scope_stack)
{
    vector_free(scope_stack);
}

/* ------------------------------------------------------------------ */

/* -----------------------IDENTIFIER APPENDS------------------------- */
/* Functions that help append scope number or '*e' to identifiers */

/// The length of UINT32_MAX if written as a string
#define UINT_LIMIT_STRLEN 10

extern unsigned scope_number;

/**
 * @brief Appends '&' and scope id (from top of stack) to identifier ("id" -> "id&2" (for scope 2))
 *
 * @param identifier Identifier to append id to
 * @param stack Scope stack
 * @return true Transaction complete
 * @return false Alloc fail
 */
static inline bool add_scope_id(dynamic_buffer_t *identifier, scope_stack_t *stack)
{
    // +2 for '&' and '\0', UINT_LIMIT_STRLEN for 1 uint
    char scope_id[UINT_LIMIT_STRLEN + 2];
    snprintf(scope_id, sizeof(scope_id) / sizeof(scope_id[0]), "&%u",
             *((unsigned *)(vector_get_data(stack, stack->count - 1))));
    return dynamic_buffer_concat(identifier, scope_id);
}

/**
 * @brief Changes idntifier's scope id after '&'
 *
 * @param identifier identifier to have its scope changed
 * @param changed_scope new scope number
 *
 * @pre add_scope_id has been used on identifier
 */
static inline void change_scope_id(dynamic_buffer_t *identifier, unsigned changed_scope)
{
    // index that holds the info about where the change should be written
    size_t change_idx = identifier->size - 1;
    while (change_idx > 0)
    {
        if (identifier->data[change_idx] == '&')
        {
            change_idx++; /// write after '&'
            break;
        }
        change_idx--;
    }

    // cannot overflow if used correctly, that is 'change' -> add_scope_id has been used first
    int write_len    = snprintf(&identifier->data[change_idx], UINT_LIMIT_STRLEN, "%u", changed_scope);
    identifier->size = change_idx + write_len; // size update
}

/**
 * @brief Appends "*e" to the identifier to mark an extension function ("id1" -> "id1*e")
 *
 * @param identifier dynamic buffer of the id
 * @return true Success
 * @return false Alloc fail
 */
static inline bool add_e_to_id(dynamic_buffer_t *identifier)
{
    return (dynamic_buffer_putchar(identifier, '*') && dynamic_buffer_putchar(identifier, 'e'));
}

/* ------------------------------------------------------------------ */

/* -----------------------DATATYPE HANDLING-------------------------- */

/**
 * @brief Copies src to dst (dst should be empty)
 *
 * @param dst empty datatype to copy to
 * @param src datatype to copy to dst
 * @return true Success
 * @return false Alloc fail
 */
bool semantic_datatype_copy(semantic_datatype_t *dst, semantic_datatype_t *src);

/**
 * @brief Allocates new datatype identical to type
 *
 * @param type semantic_datatype_t to be duplicated
 * @return semantic_datatype_t* type duplicate
 */
semantic_datatype_t *semantic_datatype_duplicate(semantic_datatype_t *type);

/**
 * @brief Determines if type_1 and type_2 are the same semantic datatypes
 *
 * @param type_1 semantic datatype 1
 * @param type_2 semantic datatype 2
 * @return true if they are the same
 * @return false if they are not the same
 */
bool are_same_types(semantic_datatype_t *type_1, semantic_datatype_t *type_2);

/**
 * @brief Determines if subset is a subset of set's semantical types
 *
 * @param set Semantic datatype suspected to contain set
 * @param subset Semantic datatype suspected to be in set
 * @return true if subset is set's subset
 * @return false if subset is not set's subset
 */
bool datatype_is_subset(semantic_datatype_t *set, semantic_datatype_t *subset);

/**
 * @brief Combines src and dst, result is in dst
 *
 * @param dst Datatype into which to combine
 * @param src Datatype which to combine with dst
 * @return true All went well
 * @return false Allocation failuer
 */
bool datatypes_combine(semantic_datatype_t *dst, semantic_datatype_t *src);

/**
 * @brief Checks if src is a subset of target or if casting int2float solves the issue
 *
 * @param target the transaction accepter
 * @param src the one that must be compatible with target
 * @param needs_cast reference bool into which information about casting is saved
 * @return true src is a subset of target with or without cast
 * @return false src is uncompatible with target
 */
bool datatypes_are_compatible(semantic_datatype_t *target, semantic_datatype_t *src, bool *needs_cast);

/**
 * @brief Inputs classes' own datatypes into the datatype
 *
 * @param datatype datatype upon which this action takes place
 * @param symtable symtable with which to work
 * @return true if input work, otherwise false
 */
bool semantic_datatype_input_classes(semantic_datatype_t *datatype, symtable_t symtable);

/**
 * @brief Clears the datatype, frees allocated memory and sets base_type to DT_EMPTY (0)
 *
 * @param datatype semantic_datatype_t to be cleared
 */
static inline void semantic_datatype_clear(semantic_datatype_t *datatype)
{
    datatype->base_type = DT_EMPTY;
    if (datatype->class_types_count > 0)
    {
        // free the class ids
        for (size_t i = 0; i < datatype->class_types.class_ids.count; i++)
        {
            free(class_ids_vector_get_data(&datatype->class_types.class_ids, i));
        }
        vector_free(&datatype->class_types.class_ids);

        // free the datatypes
        if (datatype->class_types.class_types != NULL)
        {
            for (size_t i = 0; i < datatype->class_types_count; i++)
            {
                vector_free(&datatype->class_types.class_types[i].base_types);
            }
            free(datatype->class_types.class_types);
        }
        datatype->class_types_count       = 0;
        datatype->class_types.class_types = NULL;
    }
}

/* ------------------------------------------------------------------ */

/* -----------------------OTHER HELPER FUNCTIONS--------------------- */

/**
 * @brief Finds identifier in symtable, taking into account scope and shadowing
 *
 * @param identifier Identifier's dynamic buffer
 * @param symtable symtable
 * @param stack scope stack
 * @return symtable_element_t* Found element or NULL (not found)
 *
 * @pre identifier must be unchanged since semantic_analysis
 * @post identifier now has appended scope number "id" -> "id&12"
 */
symtable_element_t *find_id_in_symtable(dynamic_buffer_t *identifier, symtable_t symtable, scope_stack_t *stack);

/**
 * @brief Tries to find a member function element in symtable, taking into account standard functions
 *
 * @param memb_id identifier of the member function
 * @param symtable symtable
 * @return symtable_element_t* found element of NULL if not found
 */
symtable_element_t *find_member_func_in_symtable(dynamic_buffer_t *memb_id, symtable_t symtable);

/**
 * @brief Attempts to insert CAST_INT2FLOAT to the block's last expression (which holds the body eval)
 *
 * @param body_node AST_BLOCK node
 * @return true Success
 * @return false Fail
 *
 * @pre body_node MUST be AST_BLOCK, otherwise UB
 */
bool body_insert_cast(node_AST_t *body_node);

/// @brief Prints error of conflicting types. If say_exp_act, "names" the datatypes "Expected" and "Actual"
void print_datatypes_conflict(semantic_datatype_t *exp_type, semantic_datatype_t *act_type, bool say_exp_act);

/// Prints type with no newline -> e. g. "Int | Bool | Point"
void print_datatype(semantic_datatype_t *type);