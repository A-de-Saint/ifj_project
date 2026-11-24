/**
 * @file semantic_analysis.c
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief File with definitions of functions for semantic analysis
 * @date 2026-11-24
 */

#define _POSIX_C_SOURCE 200809L // for strdup to work on C11
#include "semantic_analysis.h"
#include "error.h"
#include "symtable.h"
#include "util.h"
#include <assert.h>
#include <string.h>

// error code global var
error_code_t err_code = LEXICAL_ERROR;

// helper macros for return
#define sem_ret_err (int)(err_code)
#define sem_ret_ok  0

// global pointer to the function that is now being resolved
node_AST_t *resolving_func = NULL;

// Helper macro for better error reports (includes function that is being resolved (if possible))
// AI Disclaimer: I used Google Gemini to generate this macro
#define SEM_ERR(format, ...)                                                               \
    error_report(err_code, "%s%s%s" format, resolving_func != NULL ? "in function '" : "", \
                 resolving_func != NULL ? resolving_func->as.fun_decl.name.data : "",      \
                 resolving_func != NULL ? "': " : "", ##__VA_ARGS__)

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

static inline void scope_stack_free(scope_stack_t *scope_stack)
{
    vector_free(scope_stack);
}

/* ------------------------------------------------------------------ */

// TODO move this
bool resolve_block(node_AST_t *block_p, symtable_t *symtable, scope_stack_t *stack, semantic_datatype_t *ret_dt);
bool resolve_function(symtable_element_t *ste_function, symtable_t *symtable, scope_stack_t *stack,
                      semantic_datatype_t *ret_val);
bool convert_extension(node_AST_t *ext_node);
bool convert_all_types(node_AST_t *ast_head, symtable_t symtab);
bool convert_type_rec(node_AST_t *node, symtable_t symtab);
bool input_standard_functions(symtable_t *symtab, node_AST_t **fun_nodes);
bool resolve_case_class(node_AST_t *class_node, symtable_t symtable);
bool resolve_type_alias(node_AST_t *alias_node, symtable_t symtable);

/* -----------------------IDENTIFIER APPENDS------------------------- */
/* Functions that help append scope number or '*e' to identifiers */

/// The length of UINT32_MAX if written as a string
#define UINT_LIMIT_STRLEN 10

unsigned scope_number = 0;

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
bool semantic_datatype_copy(semantic_datatype_t *dst, semantic_datatype_t *src)
{
    dst->base_type           = src->base_type;
    dst->has_been_semantized = src->has_been_semantized;
    dst->class_types_count   = src->class_types_count;

    if (src->class_types_count == 0)
        return true;

    // copy the class_ids vector and its contents
    if (!vector_init(&dst->class_types.class_ids, src->class_types.class_ids.member_size,
                     src->class_types.class_ids.count))
        goto dt_cpy_fail;
    for (size_t i = 0; i < src->class_types.class_ids.count; i++)
    {
        // duplicate string and add
        char *dup = strdup(class_ids_vector_get_data(&src->class_types.class_ids, i));
        if (dup == NULL)
            goto fail_class_ids;
        vector_add(&dst->class_types.class_ids, &dup);
    }

    // if has not been semantized, nothing more to copy
    if (!src->has_been_semantized)
        return true;

    // copy the datatypes vectors also
    dst->class_types.class_types = malloc(sizeof(semantic_class_type_t) * src->class_types_count);
    if (dst->class_types.class_types == NULL)
    {
        goto fail_class_ids;
    }
    size_t i = 0;
    for (; i < src->class_types_count; i++)
    {
        // init the new vector with the reference vector's size
        datatype_vector_t *dst_dt_vec = &dst->class_types.class_types[i].base_types; // pointer to current dst vect
        datatype_vector_t *src_dt_vec = &src->class_types.class_types[i].base_types; // pointer to current src vect

        if (!vector_init(dst_dt_vec, sizeof(datatype_t), src_dt_vec->count))
            goto fail_class_types;

        // copy data and count
        memcpy(dst_dt_vec->data, src_dt_vec->data, sizeof(datatype_t) * src_dt_vec->count);
        dst_dt_vec->count = src_dt_vec->count;
    }

    return true;

fail_class_types:
    for (size_t j = 0; j < i; j++)
    {
        vector_free(&dst->class_types.class_types[j].base_types);
    }
    free(dst->class_types.class_types);
fail_class_ids:
    for (size_t j = 0; j < dst->class_types.class_ids.count; j++)
    {
        // free duped strings
        free(class_ids_vector_get_data(&dst->class_types.class_ids, j));
    }
    vector_free(&dst->class_types.class_ids);
dt_cpy_fail:
    return NULL;
}

/**
 * @brief Allocates new datatype identical to type
 *
 * @param type semantic_datatype_t to be duplicated
 * @return semantic_datatype_t* type duplicate
 */
semantic_datatype_t *semantic_datatype_duplicate(semantic_datatype_t *type)
{
    // alloc new dt
    semantic_datatype_t *new_dt = malloc(sizeof(semantic_datatype_t));
    if (new_dt == NULL)
        return NULL;

    // copy
    if (!semantic_datatype_copy(new_dt, type))
    {
        free(new_dt);
        return NULL;
    }

    return new_dt;
}

/**
 * @brief Determines if type_1 and type_2 are the same semantic datatypes
 *
 * @param type_1 semantic datatype 1
 * @param type_2 semantic datatype 2
 * @return true if they are the same
 * @return false if they are not the same
 */
bool are_same_types(semantic_datatype_t *type_1, semantic_datatype_t *type_2)
{
    if (!DT_ARE_SAME_DATATYPES(type_1->base_type, type_2->base_type))
        return false;

    if (type_1->class_types_count != type_2->class_types_count)
        return false;

    // gotta do this O(N^2) search, because of random order (I HATE ALGEBDT)
    for (unsigned i = 0; i < type_1->class_types_count; i++)
    {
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

/**
 * @brief Determines if subset is a subset of set's semantical types
 *
 * @param set Semantic datatype suspected to contain set
 * @param subset Semantic datatype suspected to be in set
 * @return true if subset is set's subset
 * @return false if subset is not set's subset
 */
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

/**
 * @brief Combines src and dst, result is in dst
 *
 * @param dst Datatype into which to combine
 * @param src Datatype which to combine with dst
 * @return true All went well
 * @return false Allocation failuer
 */
bool datatypes_combine(semantic_datatype_t *dst, semantic_datatype_t *src)
{
    // macro bitwise OR magic
    dst->base_type |= src->base_type;

    // no classes to copy
    if (src->class_types_count == 0)
        return true;

    // if no classes, alloc the class_ids vector
    if (dst->class_types_count == 0)
    {
        if (!vector_init(&dst->class_types.class_ids, src->class_types.class_ids.member_size, src->class_types_count))
        {
            err_code = INTERNAL_ERROR;
            return false;
        }
    }

    for (unsigned i = 0; i < src->class_types_count; i++)
    {
        char *class_id_1 = class_ids_vector_get_data(&src->class_types.class_ids, i);
        bool found       = false;

        for (unsigned j = 0; j < dst->class_types_count; j++)
        {
            char *class_id_2 = class_ids_vector_get_data(&dst->class_types.class_ids, j);
            if (strcmp(class_id_1, class_id_2) == 0)
            {
                found = true;
                break;
            }
        }

        // add only if not already contained
        if (!found)
        {
            char *dup = strdup(class_id_1);
            semantic_class_type_t *sct =
                realloc(dst->class_types.class_types, (dst->class_types_count + 1) * sizeof(semantic_class_type_t));

            if (dup == NULL)
                return false;
            if (sct == NULL)
            {
                free(dup);
                return false;
            }
            dst->class_types.class_types = sct;
            if (!class_ids_vector_add(&dst->class_types.class_ids, dup))
            {
                free(dup);
                return false;
            }
            if (!vector_init(&dst->class_types.class_types[dst->class_types_count].base_types, sizeof(datatype_t),
                             src->class_types.class_types[i].base_types.count))
            {
                return false;
            }

            // copy the vector
            memcpy(dst->class_types.class_types[dst->class_types_count].base_types.data,
                   src->class_types.class_types[i].base_types.data,
                   src->class_types.class_types[i].base_types.count * sizeof(datatype_t));

            dst->class_types.class_types[dst->class_types_count].base_types.count =
                src->class_types.class_types[i].base_types.count;

            dst->class_types_count++;
        }
    }

    return true;
}

/**
 * @brief Checks if src is a subset of target or if casting int2float solves the issue
 *
 * @param target the transaction accepter
 * @param src the one that must be compatible with target
 * @param needs_cast reference bool into which information about casting is saved
 * @return true src is a subset of target with or without cast
 * @return false src is uncompatible with target
 */
bool datatypes_are_compatible(semantic_datatype_t *target, semantic_datatype_t *src, bool *needs_cast)
{
    if (needs_cast != NULL)
        *needs_cast = false;

    // check subset
    bool res = datatype_is_subset(target, src);

    if (res)
        return true;

    // if not subset, src must be Int and target must include Double
    if (src->class_types_count == 0 && DT_ARE_SAME_DATATYPES(src->base_type, DT_INT) &&
        DT_CONTAINS_DATATYPE(target->base_type, DT_DOUBLE))
    {
        if (needs_cast != NULL)
            *needs_cast = true;

        return true;
    }

    return false;
}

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

/**
 * @brief Inputs classes' own datatypes into the datatype
 *
 * @param datatype datatype upon which this action takes place
 * @param symtable symtable with which to work
 * @return true if input work, otherwise false
 */
bool semantic_datatype_input_classes(semantic_datatype_t *datatype, symtable_t symtable)
{
    // shouldnt happen
    assert(!datatype->has_been_semantized); // TODO debug

    // if no classes present, no need to do anything
    if (datatype->class_types_count == 0)
    {
        datatype->has_been_semantized = true;
        return true;
    }

    if (!ast_type_alloc_class_types(datatype))
    {
        err_code = INTERNAL_ERROR;
        return false;
    }

    // ATP, class types alloc'd, so this needs to be true for ast_type_free to work on failure
    datatype->has_been_semantized = true;

    // measure how many of those were actually classes
    size_t measured_count = 0;
    size_t orig_count     = datatype->class_types_count;

    for (size_t i = 0; i < datatype->class_types_count; i++) // foreach class_id
    {
        // gets class id (string of name)
        char *class_id = class_ids_vector_get_data(&datatype->class_types.class_ids, i);

        // find in symtable
        symtable_element_t *class_st = symtable_find(symtable, class_id);
        if (class_st == NULL || (class_st->type != STE_CASE_CLASS && class_st->type != STE_TYPE_ALIAS))
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("Undefined class or type usage: '%s'", class_id);
            return false;
        }

        if (class_st->type == STE_CASE_CLASS)
        {
            if (class_st->fun_res_state != RS_RESOLVED)
            {
                if (!resolve_case_class(class_st->fun_node, symtable))
                    return false;
            }

            // a case class in symtable should have a type that only contains its own datatype vector
            semantic_datatype_t *class_dt = class_st->datatype;
            assert(class_dt->class_types_count == 1); // TODO debug
            datatype_vector_t *dt_vec = &class_dt->class_types.class_types[0].base_types;

            // this essentially copies the vector
            if (!ast_type_add_class_type(datatype, dt_vec, i))
            {
                err_code = INTERNAL_ERROR;
                return false;
            }

            measured_count++;
        }
        else // type alias
        {
            if (class_st->fun_res_state != RS_RESOLVED)
            {
                if (!resolve_type_alias(class_st->fun_node, symtable))
                    return false;
            }

            datatype->base_type |= class_st->datatype->base_type;

            // free the string (won't be needed anymore)
            free(((char **)(datatype->class_types.class_ids.data))[i]);

            // remove the free string from the vector
            vector_remove_at(&datatype->class_types.class_ids, i);

            // the last element in the vector has been swapped and nothing was added, so repeat
            i--;
            datatype->class_types_count--;

            // if there are classes contained in this datatype, inline them into class_ids
            if (class_st->datatype->class_types_count > 0)
            {
                for (size_t i = 0; i < class_st->datatype->class_types_count; i++)
                {
                    // copy class name and push back
                    char *class_id = strdup(class_ids_vector_get_data(&class_st->datatype->class_types.class_ids, i));
                    if (class_id == NULL || !class_ids_vector_add(&datatype->class_types.class_ids, class_id))
                    {
                        err_code = INTERNAL_ERROR;
                        return false;
                    }
                    datatype->class_types_count++;
                }

                // if class_types_count has been increased, realloc and increase orig_count
                if (datatype->class_types_count > orig_count)
                {
                    semantic_class_type_t *tmp =
                        realloc(datatype->class_types.class_types, datatype->class_types_count);
                    if (tmp == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        return false;
                    }

                    // also init the new vectors
                    for (size_t j = datatype->class_types_count; j < orig_count; j++)
                    {
                        if (!vector_init(&datatype->class_types.class_types[i].base_types, sizeof(datatype_t), 8))
                        {
                            err_code = INTERNAL_ERROR;
                            return false;
                        }
                    }

                    // update orig_count
                    orig_count = datatype->class_types_count;
                }
            }
        }
    }

    // now, free all the vectors that were saved for classes that just didn't come
    for (size_t j = measured_count; j < orig_count; j++)
    {
        vector_free(&datatype->class_types.class_types[j].base_types);
    }

    datatype->class_types_count = measured_count;

    return true;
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
symtable_element_t *find_id_in_symtable(dynamic_buffer_t *identifier, symtable_t symtable, scope_stack_t *stack)
{
    size_t orig_stack_count = stack->count;
    unsigned curr_scope_id;

    // need to add something first so that the change_scope_id function works
    if (!add_scope_id(identifier, stack))
    {
        err_code = INTERNAL_ERROR;
        return NULL;
    }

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

/**
 * @brief Tries to find a member function element in symtable, taking into account standard functions
 *
 * @param memb_id identifier of the member function
 * @param symtable symtable
 * @return symtable_element_t* found element of NULL if not found
 */
symtable_element_t *find_member_func_in_symtable(dynamic_buffer_t *memb_id, symtable_t symtable)
{
    // check if it's not a standard function
    if (dynamic_buffer_strcmp(memb_id, "toInt") == 0)
    {
        // nothing to change here
        goto standard_func_pass;
    }
    else if (dynamic_buffer_strcmp(memb_id, "toString") == 0)
    {
        // convert the memb_id string to toStr - just remove the 'ing'
        memb_id->size -= 3;
        memb_id->data[memb_id->size] = '\0';
        assert(strcmp(memb_id->data, "toStr") == 0); // TODO debug
    }
    else if (dynamic_buffer_strcmp(memb_id, "length") == 0)
    {
        // rewrite to strLength
        dynamic_buffer_reset(memb_id);
        if (!dynamic_buffer_concat(memb_id, "strLength"))
        {
            err_code = INTERNAL_ERROR;
            return NULL;
        }
    }
    else if (dynamic_buffer_strcmp(memb_id, "floor") == 0)
    {
        // nothing to change here
        goto standard_func_pass;
    }
    else
    {
        // if not a standard function, append '*e' and try to find
        if (!add_e_to_id(memb_id))
            return NULL;
    }

standard_func_pass:

    // now, try to find it in symtable
    symtable_element_t *memb_el = symtable_find(symtable, memb_id->data);
    if (memb_el == NULL)
    {
        err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
        SEM_ERR("Call to undefined member function: '%s'", memb_id->data);
    }
    return memb_el;
}

/**
 * @brief Attempts to insert CAST_INT2FLOAT to the block's last expression (which holds the body eval)
 *
 * @param body_node AST_BLOCK node
 * @return true Success
 * @return false Fail
 *
 * @pre body_node MUST be AST_BLOCK, otherwise UB
 */
bool body_insert_cast(node_AST_t *body_node)
{
    // keep track of the two last statements
    node_AST_t *prev = NULL;
    node_AST_t *curr = body_node->as.block.first_stmt;

    if (curr == NULL)
        return false;

    while (curr->next != NULL)
    {
        prev = curr;
        curr = curr->next;
    }

    // now, curr is last and prev is pre-last
    node_AST_t *cast = ast_node_create(AST_CAST_INT2FLOAT);
    if (cast == NULL)
    {
        err_code = INTERNAL_ERROR;
        return false;
    }

    cast->as.cast.operand = curr;
    cast->next            = NULL;
    if (prev != NULL)
    {
        prev->next = cast;
    }
    else
    {
        body_node->as.block.first_stmt = cast;
    }

    return true;
}

/* ------------------------------------------------------------------ */

/**
 * @brief Resolves an expression, saves result into res_dt
 *
 * @param expr expression node
 * @param symtable pointer to symtable_t
 * @param stack scope stack
 * @param res_dt [out] datatype of the result of the expression
 * @return true Success
 * @return false Fail (sets err_code)
 *
 * @pre res_dt must not be NULL and must be allocated and initialized
 */
bool resolve_expression(node_AST_t *expr, symtable_t *symtable, scope_stack_t *stack, semantic_datatype_t *res_dt)
{
    // information if the function should skip the first parameter (already has been resolved in member access)
    bool func_skip_first_param = false;

    // To resolve an expression, all datatypes included must be the same (I think (hope))
    switch (expr->type)
    {

    /* BINARY OPERATOR */
    case AST_BIN_OP:

        // both sides must be the same datatype
        semantic_datatype_t *left_res_dt = ast_type_create();
        if (left_res_dt == NULL)
        {
            err_code = INTERNAL_ERROR;
            return false;
        }
        left_res_dt->has_been_semantized = true;
        if (!resolve_expression(expr->as.bin_op.left, symtable, stack, left_res_dt))
            goto ast_bin_err;
        if (!resolve_expression(expr->as.bin_op.right, symtable, stack, res_dt))
            goto ast_bin_err;

        // binary operations are undefined on classes (I hope)
        if (left_res_dt->class_types_count > 0 || res_dt->class_types_count > 0)
        {
            err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
            SEM_ERR("Cannot perform a binary operation on a case class datatype");
            goto ast_bin_err;
        }

        // on unions too (I believe) - both must contain only one datatype
        if ((!DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_UNIT) &&
             !DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_BOOL) &&
             !DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_INT) &&
             !DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_DOUBLE) &&
             !DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_STRING)) ||
            (!DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_UNIT) && !DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL) &&
             !DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_INT) &&
             !DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_DOUBLE) &&
             !DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_STRING)))
        {
            err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
            SEM_ERR("Cannot perform a binary operation on a type union");
            goto ast_bin_err;
        }

        // '&&' and '||' must be between booleans
        if (expr->as.bin_op.op_type == TT_BOOL_OPERATOR &&
            (expr->as.bin_op.bool_op == BOP_AND || expr->as.bin_op.bool_op == BOP_OR))
        {
            if (!(DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_BOOL) &&
                  DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL)))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Cannot perform '||' or '&&' on a non-boolean dataype");
                goto ast_bin_err;
            }
        }
        // not a logical operator, therefore must be numbers or string concatenation
        else
        {
            // '==' and '!=' can be on any type (if same)
            if (DT_ARE_SAME_DATATYPES(left_res_dt->base_type, res_dt->base_type) &&
                expr->as.bin_op.op_type == TT_BOOL_OPERATOR &&
                (expr->as.bin_op.bool_op == BOP_EQ || expr->as.bin_op.bool_op == BOP_NE))
            {
                goto ast_bin_pass;
            }

            // bool operators also defined on strings
            if (expr->as.bin_op.op_type == TT_BOOL_OPERATOR &&
                DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_STRING) &&
                DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_STRING))
            {
                goto ast_bin_pass;
            }

            // other binary operations are only defined on numbers
            datatype_t unwanted_types_mask = DT_UNIT | DT_BOOL | DT_STRING;
            if ((unwanted_types_mask & left_res_dt->base_type) != 0)
            {
                // only let pass if plus and both are strictly strings
                if (((expr->as.bin_op.op_type == TT_OPERATOR) && expr->as.bin_op.op == OP_PLUS &&
                     DT_ARE_SAME_DATATYPES(left_res_dt->base_type, DT_STRING) &&
                     DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_STRING)))
                {
                    goto ast_bin_pass;
                }
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Cannot perform a binary operation on a non-number datatype");
                goto ast_bin_err;
            }

            // resolved now, check if both same type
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
                        err_code = INTERNAL_ERROR;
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
                        err_code = INTERNAL_ERROR;
                        goto ast_bin_err;
                    }

                    // since res_dt is the one that's returned, set it to DT_DOUBLE
                    res_dt->base_type = DT_DOUBLE;

                    cast_node->as.cast.operand = expr->as.bin_op.right;
                    expr->as.bin_op.right      = cast_node;

                    goto ast_bin_pass;
                }

                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Cannot perform a binary operation on different datatypes");
                goto ast_bin_err;
            }
        }

    ast_bin_pass:
        // now we know they are the same types
        ast_type_free(left_res_dt);

        // if bool op, the result will be bool
        if (expr->as.bin_op.op_type == TT_BOOL_OPERATOR)
        {
            semantic_datatype_clear(res_dt);
            res_dt->base_type = DT_BOOL;
        }

        break;

    ast_bin_err:
        ast_type_free(left_res_dt);
        return false;

    // unary operator
    case AST_UNARY_OP:

        // resolve datatype
        if (!resolve_expression(expr->as.unary_op.operand, symtable, stack, res_dt))
        {
            return false;
        }

        // check if the datatype is valid for this operator

        // classes definitely undefined
        if (res_dt->class_types_count > 0)
        {
            err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
            SEM_ERR("Cannot perform a unary operation on a case class datatype");
            return false;
        }

        // if unary NOT, must be bool
        if (expr->as.unary_op.op_type == TT_BOOL_OPERATOR)
        {
            assert(expr->as.unary_op.bool_op == BOP_NOT); // TODO DEBUG
            if (!DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Cannot perform unary NOT '!' on a non-boolean datatype");
                return false;
            }
        }
        else
        {
            assert(expr->as.unary_op.op_type == TT_OPERATOR); // TODO debug
            datatype_t unwanted_types_mask = DT_UNIT | DT_BOOL | DT_STRING;
            if ((res_dt->base_type & unwanted_types_mask) != 0)
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Cannot perform unary plus or minus on a non-number datatype");
                return false;
            }
        }

        // here, it got through all checks, so valid
        break;
    /* END OF BINARY OPERATOR */

    /* FUNCTION CALL */
    case AST_FUNC_CALL:

    func_call_resol:

        // if the function datatype is unresolved, "reserve the stack"
        // if I'm not mistaken, it can be done by pushing an extra 0 (global stack)
        // then, the stack for the next function will be built on top of the current stack
        // I must not forget to pop the stack at the end
        // then, of course, resolve

        symtable_element_t *func_st = symtable_find(*symtable, expr->as.func_call.func_name.data);
        if (func_st == NULL)
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("Undefined function call: '%s'", expr->as.func_call.func_name.data);
            return false;
        }

        // first of all, check if it's a function call or a class constructor
        // both look the same: foo(3, 5) vs. Point(10, 20)

        if (func_st->type == STE_FUNCTION)
        {
            // check if all parameters match
            node_AST_t *fun_param       = func_st->fun_node->as.fun_decl.first_param;
            node_AST_t *param_expr      = expr->as.func_call.first_arg;
            node_AST_t *prev_param_expr = NULL;

            // for member access, the first argument is already resolved, so skip
            if (func_skip_first_param)
            {
                if (fun_param != NULL)
                    fun_param = fun_param->next;

                prev_param_expr = param_expr;
                if (param_expr != NULL)
                    param_expr = param_expr->next;

                func_skip_first_param = false;
            }

            while (fun_param != NULL)
            {
                if (param_expr == NULL)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Unmatching parameter count in call of function: '%s'", expr->as.func_call.func_name.data);
                    return false;
                }

                // resolve the datatype of the expression
                if (!resolve_expression(param_expr, symtable, stack, res_dt))
                    return false;

                // check if types match
                bool needs_cast = false;
                if (!datatypes_are_compatible(fun_param->as.param.data_type, res_dt, &needs_cast))
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Unmatching parameter datatypes in call of function: '%s'",
                            expr->as.func_call.func_name.data);
                    return false;
                }

                if (needs_cast)
                {
                    // cast needed
                    node_AST_t *cast = ast_node_create(AST_CAST_INT2FLOAT);
                    if (cast == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        return false;
                    }

                    // link into arguments
                    cast->as.cast.operand = param_expr;
                    cast->next            = param_expr->next;
                    param_expr->next      = NULL;
                    param_expr            = cast;
                    if (prev_param_expr != NULL)
                    {
                        prev_param_expr->next = cast;
                    }
                    else
                    {
                        expr->as.func_call.first_arg = cast;
                    }
                }

                // clear res_dt for next iterations
                semantic_datatype_clear(res_dt);

                fun_param       = fun_param->next;
                prev_param_expr = param_expr;
                param_expr      = param_expr->next;
            }
            if (param_expr != NULL) // expected parameters ended, but expressions continue
            {
                err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                SEM_ERR("Unmatching parameter count in call of function: '%s'", expr->as.func_call.func_name.data);
                return false;
            }

            // if return value known, use that
            if (func_st->datatype != NULL)
            {
                // this works as a copy without pointer failures
                semantic_datatype_clear(res_dt);
                if (!semantic_datatype_copy(res_dt, func_st->datatype))
                {
                    err_code = INTERNAL_ERROR;
                    return false;
                }
            }
            else
            {
                //"reserve" the stack
                scope_stack_push(stack, 0);

                // if return value unknown, resolve the function first
                if (!resolve_function(func_st, symtable, stack, res_dt))
                    return false;

                scope_stack_pop(stack);
            }
        }

        // it's not a function, it's a class constructor
        else if (func_st->type == STE_CASE_CLASS)
        {
            // change the type

            // for me to do this, the two structs in the union MUST be the same
            static_assert(sizeof(expr->as.func_call) == sizeof(expr->as.class_construct));

            expr->type = AST_CLASS_CONSTRUCT;

            assert(func_st->datatype->class_types_count == 1); // TODO debug

            datatype_vector_t *arg_dt_vec = &func_st->datatype->class_types.class_types[0].base_types;
            node_AST_t *prev_arg          = NULL; // for correct casting
            node_AST_t *arg               = expr->as.class_construct.first_arg;

            // check if all datatypes match
            for (size_t i = 0; i < arg_dt_vec->count; i++)
            {
                if (arg == NULL)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Unmatching parameter count in construction of class: %s",
                            expr->as.class_construct.class_name.data);
                    return false;
                }

                // resolve the argument expression
                if (!resolve_expression(arg, symtable, stack, res_dt))
                    return false;

                // datatypes must be compatible
                // can't do this by datatypes_are_compatible(), because the vector's cotents are just base datatyeps
                if (res_dt->class_types_count > 0)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Unmatching argument datatypes in construction of class: %s",
                            expr->as.class_construct.class_name.data);
                    return false;
                }
                if (!DT_ARE_SAME_DATATYPES(res_dt->base_type, datatype_vector_get_data(arg_dt_vec, i)))
                {
                    // now, only the case where the dst is float and the src is int can pass
                    if (DT_ARE_SAME_DATATYPES(datatype_vector_get_data(arg_dt_vec, i), DT_DOUBLE) &&
                        DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_INT))
                    {
                        // cast needed
                        node_AST_t *cast = ast_node_create(AST_CAST_INT2FLOAT);
                        if (cast == NULL)
                        {
                            err_code = INTERNAL_ERROR;
                            return false;
                        }

                        cast->as.cast.operand = arg;
                        cast->next            = arg->next;
                        arg->next             = NULL;
                        arg                   = cast;
                        if (prev_arg != NULL)
                            prev_arg->next = cast;
                        else
                            expr->as.class_construct.first_arg = cast;

                        goto pass;
                    }

                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Unmatching argument datatypes in construction of class: %s",
                            expr->as.class_construct.class_name.data);
                    return false;
                }

            pass:
                semantic_datatype_clear(res_dt);
                prev_arg = arg;
                arg      = arg->next;
            }
            // if more arguments to come...
            if (arg != NULL)
            {
                err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                SEM_ERR("Unmatching parameter count in construction of class: %s",
                        expr->as.class_construct.class_name.data);
                return false;
            }

            // set res_dt to the result
            if (!semantic_datatype_copy(res_dt, func_st->datatype))
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
        }

        // not a class nor a function
        else
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("Undefined function or class call: %s", expr->as.func_call.func_name.data);
            return false;
        }

        break;
    /* END OF FUNCTION CALL */

    /* LITERAL */
    case AST_LITERAL:

        // just reroute the literal type into the macro
        switch (expr->as.literal.lit.lit_type)
        {
        case LT_UNIT:
            res_dt->base_type = DT_UNIT;
            break;
        case LT_BOOL:
            res_dt->base_type = DT_BOOL;
            break;
        case LT_DOUBLE:
            res_dt->base_type = DT_DOUBLE;
            break;
        case LT_INT:
            res_dt->base_type = DT_INT;
            break;
        case LT_STRING:
            res_dt->base_type = DT_STRING;
            break;
        }

        break;
    /* END OF LITERAL */

    /* INTERPOLATED STRING */
    case AST_IPS_STRING:

        // in this case, it is needed to check if all parts of the IPS are resolvable, only then return true with string
        node_AST_t *ips_part = expr->as.ips_string.first_part;
        assert(ips_part != NULL); // TODO debug
        while (ips_part != NULL)
        {
            // these can only be ips_text, identifier or a valid expression
            if (ips_part->type == AST_IPS_TEXT_PART)
            {
                ips_part = ips_part->next;
                continue; // nothing can go wrong here (semantically)
            }

            // else it must be an expression (identifier is also an expression)
            // also I don't really care about return type, so just reset it afterward
            if (!resolve_expression(ips_part, symtable, stack, res_dt))
                return false;
            semantic_datatype_clear(res_dt);

            ips_part = ips_part->next;
        }

        res_dt->base_type = DT_STRING;

        break;

    case AST_IDENTIFIER:

        // find in symtable
        // this function also checks previous scopes
        symtable_element_t *id_elem = find_id_in_symtable(&expr->as.ident.name, *symtable, stack);

        if (id_elem == NULL)
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("Undeclared variable usage: '%s'", expr->as.ident.name.data);
            return false;
        }

        if (id_elem->type != STE_VAR && id_elem->type != STE_VAL)
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("%s is not a variable", expr->as.ident.name.data);
            return false;
        }

        assert(id_elem->datatype != NULL); // TODO debug

        // datatype_copy to res_dt
        semantic_datatype_clear(res_dt);
        bool cpy_res = semantic_datatype_copy(res_dt, id_elem->datatype);
        if (!cpy_res)
        {
            err_code = INTERNAL_ERROR;
            return false;
        }

        break;
    /* END OF INTERPOLATED STRING */

    /* IF STATEMENT */
    case AST_IF:

        // eval expression with cond, must be of type Bool
        if (!resolve_expression(expr->as.if_stmt.cond, symtable, stack, res_dt))
            return false;
        if (res_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(res_dt->base_type, DT_BOOL))
        {
            err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
            SEM_ERR("'if' condition must be of type boolean");
            return false;
        }
        semantic_datatype_clear(res_dt); // clear for next checks

        // resolve then
        scope_number++;
        scope_stack_push(stack, scope_number);
        if (!resolve_block(expr->as.if_stmt.then_body, symtable, stack, res_dt))
            return false;
        scope_stack_pop(stack);

        // if there is else, resolve it
        if (expr->as.if_stmt.else_body != NULL)
        {
            scope_number++;
            scope_stack_push(stack, scope_number);
            semantic_datatype_t *else_dt = ast_type_create(); // need to create a completely new datatype
            else_dt->has_been_semantized = true;
            if (!resolve_block(expr->as.if_stmt.else_body, symtable, stack, else_dt))
            {
                ast_type_free(else_dt);
                return false;
            }
            scope_stack_pop(stack);

            // if cast can reduce the number of returned datatypes, do it
            bool cast_possible = false;
            if (datatypes_are_compatible(res_dt, else_dt, &cast_possible) && cast_possible) // if to cast
            {
                // else can be casted
                if (!body_insert_cast(expr->as.if_stmt.else_body))
                {
                    err_code = INTERNAL_ERROR;
                    ast_type_free(else_dt);
                    return false;
                }
                // remove the int datatype from else_dt by bitwise magic
                else_dt->base_type = (else_dt->base_type & (~(DT_INT)));
            }
            else if (datatypes_are_compatible(else_dt, res_dt, &cast_possible) && cast_possible) // else to cast
            {
                // if can be casted
                if (!body_insert_cast(expr->as.if_stmt.then_body))
                {
                    err_code = INTERNAL_ERROR;
                    ast_type_free(else_dt);
                    return false;
                }
                // remove the int datatype from res_dt by bitwise magic
                res_dt->base_type = (res_dt->base_type & (~(DT_INT)));
            }

            // combine types of then and else - that is the resulting res_dt
            datatypes_combine(res_dt, else_dt);

            ast_type_free(else_dt);
        }
        // if else is missing, the evaluation is whatever the body of if returns plus Unit
        else
            res_dt->base_type |= DT_UNIT;

        break;
    /* END OF IF STATEMENT */

    /* MATCH STATEMENT */ // (I HATE this one)
    case AST_MATCH:

        // resolve tested expression
        semantic_datatype_t *tested_dt = ast_type_create();
        if (tested_dt == NULL)
        {
            err_code = INTERNAL_ERROR;
            return false;
        }
        tested_dt->has_been_semantized = true;
        if (!resolve_expression(expr->as.match_stmt.tested_expr, symtable, stack, tested_dt))
            goto match_early_err_0;

        // temporary helper datatype - for match cases
        semantic_datatype_t *tmp_dt = ast_type_create();
        if (tmp_dt == NULL)
        {
            err_code = INTERNAL_ERROR;
            goto match_early_err_0;
        }
        tmp_dt->has_been_semantized = true;

        // datatype storing covered cases
        semantic_datatype_t *covered_dt = ast_type_create();
        if (covered_dt == NULL)
        {
            err_code = INTERNAL_ERROR;
            goto match_early_err_1;
        }
        covered_dt->has_been_semantized = true;

        // now, all match cases must be a subset of tested_expr
        node_AST_t *match_case = expr->as.match_stmt.first_case;
        while (match_case != NULL)
        {
            assert(match_case->type == AST_CASE_BRANCH); // TODO debug

            // find the pattern
            switch (match_case->as.case_branch.pat_kind)
            {
            //"case 0 => ..."
            case CASE_PAT_LITERAL:
                // the literal type must be a subset of tested_dt
                if (!resolve_expression(match_case->as.case_branch.pat_node, symtable, stack, tmp_dt))
                    goto match_err;

                assert(tmp_dt->class_types_count == 0); // TODO debug

                if (!datatype_is_subset(tested_dt, tmp_dt))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("Unmatchable value found in match construct");
                    goto match_err;
                }

                // don't add to covered_dt, since one value rarely matches the entire set of values (except for
                // boolean, of course)

                semantic_datatype_clear(tmp_dt); // clear for next usage

                // prep for the body
                scope_number++;
                scope_stack_push(stack, scope_number);

                break;

            //"case x: Int"
            case CASE_PAT_TYPED_VAR:
                // pat_type must be a subset of tested_dt
                if (!datatype_is_subset(tested_dt, match_case->as.case_branch.pat_type))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR(
                        "Match construct case has a datatype that is not a subset of resolved expression's datatypes");
                    goto match_err;
                }

                // add to covered cases
                if (!datatypes_combine(covered_dt, match_case->as.case_branch.pat_type))
                {
                    err_code = INTERNAL_ERROR;
                    goto match_err;
                }

                // prep for the body
                scope_number++;
                scope_stack_push(stack, scope_number);

                // append scope id
                if (!add_scope_id(&match_case->as.case_branch.ident_name, stack))
                {
                    err_code = INTERNAL_ERROR;
                    goto match_err;
                }

                // add named val to symtable
                symtable_element_t *val_el = symtable_lookup_add(symtable, match_case->as.case_branch.ident_name.data);
                if (val_el == NULL)
                {
                    err_code = INTERNAL_ERROR;
                    goto match_err;
                }
                assert(val_el->type == STE_UNKNOWN); // TODO debug
                val_el->type     = STE_VAL;
                val_el->datatype = match_case->as.case_branch.pat_type;

                break;

            case CASE_PAT_CONSTRUCT:

                // basically just check if the class identifier is valid and if the parameter count matches
                symtable_element_t *class_el = symtable_find(*symtable, match_case->as.case_branch.ident_name.data);
                if (class_el == NULL || class_el->type != STE_CASE_CLASS)
                {
                    err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
                    SEM_ERR("Match construct comparing to an undefined case class");
                    goto match_err;
                }
                // must be a subset
                if (!datatype_is_subset(tested_dt, class_el->datatype))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("Match construct compares to a case class that is not a part of the tested expression");
                    goto match_err;
                }

                // add to covered cases
                if (!datatypes_combine(covered_dt, class_el->datatype))
                {
                    err_code = INTERNAL_ERROR;
                    goto match_err;
                }

                // check if the parameters count matches and add them to the next scope
                scope_number++;
                scope_stack_push(stack, scope_number);
                datatype_vector_t *dt_vec = &class_el->datatype->class_types.class_types[0].base_types;
                node_AST_t *par           = match_case->as.case_branch.first_destruct_id;
                for (size_t i = 0; i < dt_vec->count; i++)
                {
                    if (par == NULL)
                    {
                        err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                        SEM_ERR("Match construct has an invalid argument count for case class deconstruction");
                        goto match_err;
                    }

                    // append scope id
                    if (!add_scope_id(&par->as.ident.name, stack))
                    {
                        err_code = INTERNAL_ERROR;
                        goto match_err;
                    }

                    // also add datatype to the parameter
                    par->semantic_type                      = ast_type_create();
                    par->semantic_type->has_been_semantized = true;
                    if (par->semantic_type == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        goto match_err;
                    }
                    par->semantic_type->base_type = datatype_vector_get_data(dt_vec, i);

                    // add to symtable
                    symtable_element_t *par_el = symtable_lookup_add(symtable, par->as.ident.name.data);
                    if (par_el == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        goto match_err;
                    }
                    if (par_el->type != STE_UNKNOWN) // not the first one
                    {
                        err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                        SEM_ERR("Match construct reuses the same name for two parameters");
                        goto match_err;
                    }
                    par_el->type = STE_VAL;

                    // assign datatype
                    par_el->datatype = par->semantic_type;

                    par = par->next;
                }
                if (par != NULL)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("Match construct class deconstruction has too many arguments");
                    goto match_err;
                }

                // I hope that's all

                break;

            // the "default case"
            case CASE_PAT_WILDCARD:
                // all cases automatically covered
                if (!datatypes_combine(covered_dt, tested_dt))
                {
                    err_code = INTERNAL_ERROR;
                    goto match_err;
                }

                // prep for the body
                scope_number++;
                scope_stack_push(stack, scope_number);

                break;
            }

            // resolve guards (all must be Bool)
            node_AST_t *guard = match_case->as.case_branch.first_guard;
            while (guard != NULL)
            {
                if (!resolve_expression(guard, symtable, stack, tmp_dt))
                    goto match_err;
                // the condition datatype must be strictly bool
                if (tmp_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(tmp_dt->base_type, DT_BOOL))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("Match construct's guard has an expression not resolving to the bool datatype");
                    goto match_err;
                }
                semantic_datatype_clear(tmp_dt); // clear for next checks

                guard = guard->next;
            }

            // resolve the body after '=>'
            if (!resolve_block(match_case->as.case_branch.body_expr, symtable, stack, tmp_dt))
                goto match_err;

            // pop the stack
            scope_stack_pop(stack);

            // combine with res_dt - it's a part of the final datatype
            if (!datatypes_combine(res_dt, tmp_dt))
            {
                err_code = INTERNAL_ERROR;
                goto match_err;
            }

            // FINALLY, clear tmp_dt for next iterations
            semantic_datatype_clear(tmp_dt);

            match_case = match_case->next;
        }

        // now, the resulting datatype should be inside ret_dt

        // check if all datatypes are covered
        if (!are_same_types(tested_dt, covered_dt))
        {
            err_code = SEMANTIC_ERROR_OTHER;
            SEM_ERR("Match construct does not cover all cases");
            goto match_err;
        }

        // free everything allocated
        ast_type_free(tested_dt);
        ast_type_free(covered_dt);
        ast_type_free(tmp_dt);

        break;

    match_err:
        ast_type_free(covered_dt);
    match_early_err_1:
        ast_type_free(tmp_dt);
    match_early_err_0:
        ast_type_free(tested_dt);

        return false;
    /* END OF MATCH STATEMENT */

    /* MEMBER FUNCTION CALL OR CASE CLASS ACCESS */
    case AST_MEMBER_ACCESS:

        // member access means smth.smth or smth.smth(smth, ...)
        // one can be case class access -> point.x
        //      this one is to be resolved here
        // the second one can be a member function x.foo(...)
        //      since I converted that to foo(x, ...), just reconstruct and reroute here again (also parentheses check)

        // resolve the target
        if (!resolve_expression(expr->as.member_access.target, symtable, stack, res_dt))
            return false;

        // if res_dt is just a class, it is probably a class access
        if (res_dt->base_type == DT_EMPTY && res_dt->class_types_count == 1 &&
            !expr->as.member_access.has_parens) // case class access never has parentheses
        {
            // find the class name in symtable
            char *class_name              = class_ids_vector_get_data(&res_dt->class_types.class_ids, 0);
            symtable_element_t *class_ste = symtable_find(*symtable, class_name);

            // shouldn't be possible to NOT find
            assert(class_ste != NULL);

            // get first parameter through the reference in symtable
            node_AST_t *class_node = class_ste->fun_node;
            node_AST_t *param      = class_node->as.case_class.first_field;

            // do a linear search for the matching field name
            // count which index it is - important for code generator
            unsigned idx = 0;
            bool found   = false;
            while (param != NULL)
            {
                if (strcmp(param->as.param.name.data, expr->as.member_access.member_name.data) == 0)
                {
                    found = true;
                    break;
                }

                param = param->next;
                idx++;
            }

            // if not found, it can still be an extension for this class
            if (!found)
                goto amends; // make amends if you wanna pass

            assert(expr->as.member_access.first_arg == NULL); // TODO debug

            // convert to AST_CLASS_ACCESS

            // free buffer (not needed anymore)
            dynamic_buffer_free(&expr->as.member_access.member_name);

            node_AST_t *targ = expr->as.member_access.target;

            // copy useful data
            expr->type                       = AST_CLASS_ACCESS;
            expr->as.class_access.expr       = targ;
            expr->as.class_access.data_index = idx;

            // set the return datatype to the parameter's datatype
            semantic_datatype_clear(res_dt);

            // its datatype is the result of the expression
            if (!semantic_datatype_copy(res_dt, param->as.param.data_type))
            {
                err_code = INTERNAL_ERROR;
                return false;
            }

            // here, everything seems to be alright
            break;
        }

    amends:

        // in this case, we're definitely looking for a member function
        // member name is the function identifier
        symtable_element_t *memb_func = find_member_func_in_symtable(&expr->as.member_access.member_name, *symtable);
        if (memb_func == NULL)
        {
            return false;
        }

        if (memb_func->type != STE_FUNCTION)
        {
            err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
            SEM_ERR("Meber function '%s' is not a function", expr->as.member_access.member_name.data);
            return false;
        }

        // check if both have parentheses (or not)
        if (expr->as.member_access.has_parens != memb_func->fun_node->as.fun_decl.has_param_parens)
        {
            err_code = SEMANTIC_ERROR_OTHER;
            SEM_ERR("Meber function '%s' wrong parentheses usage", expr->as.member_access.member_name.data);
            return false;
        }

        // resolve first parameter (its datatype is in res_dt)
        bool cast_need = false;
        if (!datatypes_are_compatible(memb_func->fun_node->as.fun_decl.first_param->as.param.data_type, res_dt,
                                      &cast_need))
        {
            err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
            SEM_ERR("In call of member function '%s': wrong expression datatype",
                    expr->as.member_access.member_name.data);
            return false;
        }

        if (cast_need)
        {
            node_AST_t *new_node = ast_node_create(AST_CAST_INT2FLOAT);
            if (new_node == NULL)
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
            new_node->as.cast.operand     = expr->as.member_access.target;
            expr->as.member_access.target = new_node;
        }

        // since there is a goto back to the function resolution (case AST_FUNC_CALL), but the first argument
        //(the 'x' in "x.foo()") has been resolved, notify that the first parameter should be skipped (or problems)
        func_skip_first_param = true;

        // convert to an equivalent function call and resolve
        node_AST_t *args          = expr->as.member_access.target;    // target as the first argument
        args->next                = expr->as.member_access.first_arg; // append other params
        dynamic_buffer_t fun_name = expr->as.member_access.member_name;

        // now just change the type
        expr->type                   = AST_FUNC_CALL;
        expr->as.func_call.func_name = fun_name;
        expr->as.func_call.first_arg = args;

        // jump back to resolve function call
        goto func_call_resol;
        /* END OF MEMBER FUNCTION CALL OR CASE CLASS ACCESS */

    default:
        // shouldn't happen
        break;
    }

    // copy the resulting datatype to the current expression node's type (for code gen)
    if ((expr->semantic_type = semantic_datatype_duplicate(res_dt)) == NULL)
    {
        err_code = INTERNAL_ERROR;
        return false;
    }

    return true;
}

/**
 * @brief Resolves a block and saves its value into ret_dt
 *
 * @param block_p AST_BLOCK node
 * @param symtable symtable pointer
 * @param stack scope stack
 * @param ret_dt [out] eval of the body's datatype
 * @return true Success
 * @return false Fail (sets err_code)
 *
 * @pre block_p must be AST_BLOCK, ret_dt mustn't be NULL and must be allocated
 * @pre This function does NOT push or pop scope number - it should be done before calling her
 */
bool resolve_block(node_AST_t *block_p, symtable_t *symtable, scope_stack_t *stack, semantic_datatype_t *ret_dt)
{
    assert(block_p->type == AST_BLOCK); // TODO debug
    node_AST_t *curr_node = block_p->as.block.first_stmt;
    assert(curr_node != NULL); // TODO remove - debug
    assert(ret_dt != NULL);    // TODO remove - debug

    while (curr_node != NULL)
    {
        // always reset return type - return value is the result of the last command on that block
        semantic_datatype_clear(ret_dt);

        switch (curr_node->type)
        {
        // var/val declaration and assignment
        case AST_VAR_DECL:

            // resolve the expression first, then resolve the LHS

            // eval expression
            if (!resolve_expression(curr_node->as.var_decl.init_expr, symtable, stack, ret_dt))
                return false;

            // add to symtable
            if (!add_scope_id(&curr_node->as.var_decl.name, stack))
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
            symtable_element_t *var_elem = symtable_lookup_add(symtable, curr_node->as.var_decl.name.data);

            // if previously declared...
            if (var_elem->type != STE_UNKNOWN)
            {
                err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                SEM_ERR("Invalid redefinition of variable '%s'", curr_node->as.var_decl.name.data);
                return false;
            }

            // determine type (val/var)
            if (curr_node->as.var_decl.kind == VAR_KIND_VAL)
                var_elem->type = STE_VAL;
            else
                var_elem->type = STE_VAR;

            // now, if datatype declared, check if it matches (only needs to be a subset)
            // if datatype not declared, assign it

            // declared
            if (curr_node->as.var_decl.declared_type != NULL)
            {
                // evaluated datatype must be a subset of declared datatype
                bool cast_needed = false;
                if (!datatypes_are_compatible(curr_node->as.var_decl.declared_type, ret_dt, &cast_needed))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("Variable type does not match declared type: '%s'", curr_node->as.var_decl.name.data);
                    return false;
                }

                if (cast_needed)
                {
                    node_AST_t *new_node = ast_node_create(AST_CAST_INT2FLOAT);
                    if (new_node == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        return false;
                    }
                    new_node->as.cast.operand        = curr_node->as.var_decl.init_expr;
                    curr_node->as.var_decl.init_expr = new_node;
                }

                // still, the type MUST be the declared type
                var_elem->datatype = curr_node->as.var_decl.declared_type;
            }
            // undeclared
            else // set to the determined datatype
            {
                semantic_datatype_t *new_dt = semantic_datatype_duplicate(ret_dt);
                if (new_dt == NULL)
                {
                    err_code = INTERNAL_ERROR;
                    return false;
                }

                curr_node->as.var_decl.declared_type = new_dt;
                var_elem->datatype                   = new_dt;
            }
            // set datatype for generator
            curr_node->semantic_type = semantic_datatype_duplicate(var_elem->datatype);

            // result is unit
            semantic_datatype_clear(ret_dt);
            ret_dt->base_type = DT_UNIT;

            break;

        // assignment
        case AST_ASSIGN:

            // find in symtable, taking into account all previous scopes
            symtable_element_t *var = find_id_in_symtable(&curr_node->as.assign.target_name, *symtable, stack);
            if (var == NULL)
            {
                err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
                SEM_ERR("Assignment to undefined variable: '%s'", curr_node->as.assign.target_name.data);
                return false;
            }

            // backup - since symtable can realloc in resolve_expression, it is safe to find it again later
            symtable_key_t var_bckp = var->key;

            if (var->type != STE_VAR)
            {
                if (var->type == STE_VAL)
                {
                    err_code = SEMANTIC_ERROR_INVALID_WRITE;
                    SEM_ERR("Attempt to write to val variable: '%s'", curr_node->as.assign.target_name.data);
                }
                else
                {
                    err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
                    SEM_ERR("Assignment LHS is not a variable: '%s'", curr_node->as.assign.target_name.data);
                }
                return false;
            }

            // eval the expression
            if (!resolve_expression(curr_node->as.assign.expr, symtable, stack, ret_dt))
                return false;

            // since symtable realloc is possible, it's safer to just get it again
            var = symtable_find(*symtable, var_bckp);

            // check if types match
            bool cast_need = false;
            if (!datatypes_are_compatible(var->datatype, ret_dt, &cast_need))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("LHS and RHS datatypes don't match for given variable: '%s'",
                        curr_node->as.assign.target_name.data);
                return false;
            }

            if (cast_need)
            {
                node_AST_t *new_node = ast_node_create(AST_CAST_INT2FLOAT);
                if (new_node == NULL)
                {
                    err_code = INTERNAL_ERROR;
                    return false;
                }
                new_node->as.cast.operand = curr_node->as.assign.expr;
                curr_node->as.assign.expr = new_node;
            }

            curr_node->semantic_type = semantic_datatype_duplicate(ret_dt);
            if (curr_node->semantic_type == NULL)
            {
                err_code = INTERNAL_ERROR;
                return false;
            }

            // result is unit
            semantic_datatype_clear(ret_dt);
            ret_dt->base_type = DT_UNIT;

            break;

        // while
        case AST_WHILE:

            if (!resolve_expression(curr_node->as.while_stmt.cond, symtable, stack, ret_dt))
                return false;

            // the condition datatype must be strictly bool
            if (ret_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(ret_dt->base_type, DT_BOOL))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("While condition must be of boolean datatype");
                return false;
            }
            semantic_datatype_clear(ret_dt); // clear for next checks

            scope_number++;
            scope_stack_push(stack, scope_number);
            if (!resolve_block(curr_node->as.while_stmt.body, symtable, stack, ret_dt))
                return false;
            semantic_datatype_clear(ret_dt); // clear, since I dont't care (again)
            scope_stack_pop(stack);

            // value of while loop is unit
            ret_dt->base_type = DT_UNIT;
            break;

        case AST_FOR:

            // expressions before and after by/until must lead to the same datatype

            // start expression eval
            if (!resolve_expression(curr_node->as.for_stmt.start_expr, symtable, stack, ret_dt))
                return false;
            if (ret_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(ret_dt->base_type, DT_INT))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("'for' construct iterator start datatype must be of integer type");
                return false;
            }
            semantic_datatype_clear(ret_dt);

            // end expression eval
            if (!resolve_expression(curr_node->as.for_stmt.end_expr, symtable, stack, ret_dt))
                return false;
            if (ret_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(ret_dt->base_type, DT_INT))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("'for' construct iterator end datatype must be of integer type");
                return false;
            }
            semantic_datatype_clear(ret_dt); // clear for future checks

            // possible by expression eval
            if (curr_node->as.for_stmt.step_expr != NULL)
            {
                if (!resolve_expression(curr_node->as.for_stmt.step_expr, symtable, stack, ret_dt))
                    return false;
                if (ret_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(ret_dt->base_type, DT_INT))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("'for' construct iterator step datatype must be of integer type");
                    return false;
                }

                // check if step size is not literal 0
                if (curr_node->as.for_stmt.step_expr->type == AST_LITERAL)
                {
                    if (curr_node->as.for_stmt.step_expr->as.literal.lit.integer_val == 0)
                    {
                        err_code = SEMANTIC_ERROR_OTHER;
                        SEM_ERR("'for' construct iterator step cannot be literal 0");
                        return false;
                    }
                }

                semantic_datatype_clear(ret_dt); // clear for future checks
            }

            // push scope and the integer var
            scope_number++;
            scope_stack_push(stack, scope_number);

            // push iterator after resolving the expression
            // pushing iterator
            if (!add_scope_id(&curr_node->as.for_stmt.iter_name, stack))
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
            symtable_element_t *it_el = symtable_lookup_add(symtable, curr_node->as.for_stmt.iter_name.data);
            if (it_el == NULL)
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
            semantic_datatype_t *it_dt = ast_type_create();
            if (it_dt == NULL)
            {
                err_code = INTERNAL_ERROR;
                return false;
            }
            it_dt->has_been_semantized = true;
            it_dt->base_type           = DT_INT;
            it_el->datatype            = it_dt;
            it_el->type                = STE_VAL;
            curr_node->semantic_type   = it_dt; // save into the node - memory safe

            // now, check if all if guards' expressions return strictly Bool
            node_AST_t *guard = curr_node->as.for_stmt.first_guard;
            while (guard != NULL)
            {
                if (!resolve_expression(guard, symtable, stack, ret_dt))
                    return false;
                // the condition datatype must be strictly bool
                if (ret_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(ret_dt->base_type, DT_BOOL))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("'for' construct guard expression must be of boolean datatype");
                    return false;
                }
                semantic_datatype_clear(ret_dt); // clear for next checks

                guard = guard->next;
            }

            // now, resolve the body
            if (!resolve_block(curr_node->as.for_stmt.body, symtable, stack, ret_dt))
                return false;
            semantic_datatype_clear(ret_dt); // clear for unit
            scope_stack_pop(stack);

            // datatype of for is unit
            ret_dt->base_type = DT_UNIT;

            break;

        case AST_RETURN:
            // all returns must be a subset of the function's return type

            assert(resolving_func != NULL); // shouldn't happen after syntax //TODO debug

            // any return is invalid for an unexplicitly typed function
            if (resolving_func->as.fun_decl.ret_type == NULL)
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("'return' cannot occur in an unexplicitly typed function");
                return false;
            }

            // if just return, the type is unit
            // but it must be explicitly said
            if (curr_node->as._return.expression == NULL)
            {
                if (resolving_func->as.fun_decl.ret_type->class_types_count > 0 ||
                    !DT_ARE_SAME_DATATYPES(resolving_func->as.fun_decl.ret_type->base_type, DT_UNIT))
                {
                    err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                    SEM_ERR("'return' without an expression is only valid in an explicitly Unit function");
                    return false;
                }
                ret_dt->base_type = DT_UNIT;
            }
            else if (!resolve_expression(curr_node->as._return.expression, symtable, stack, ret_dt))
                return false;

            // if Unit function, throw away and return Unit
            if (resolving_func->as.fun_decl.ret_type->class_types_count == 0 &&
                DT_ARE_SAME_DATATYPES(resolving_func->as.fun_decl.ret_type->base_type, DT_UNIT))
            {
                semantic_datatype_clear(ret_dt);
                ret_dt->base_type = DT_UNIT;
                break;
            }

            // return value must be a subset of the declared return
            bool cast_needed = false;
            if (!datatypes_are_compatible(resolving_func->as.fun_decl.ret_type, ret_dt, &cast_needed))
            {
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Value of 'return' expression does not match the function's declared type");
                return false;
            }

            // cast to double if needed
            if (cast_needed)
            {
                node_AST_t *new_node = ast_node_create(AST_CAST_INT2FLOAT);
                if (new_node == NULL)
                {
                    err_code = INTERNAL_ERROR;
                    return false;
                }
                new_node->as.cast.operand        = curr_node->as._return.expression;
                curr_node->as._return.expression = new_node;
                ret_dt->base_type                = DT_DOUBLE; // update after cast
            }

            break;

        // something else - must be an expression
        default:
            if (!resolve_expression(curr_node, symtable, stack, ret_dt))
                return false;
        }

        curr_node = curr_node->next;
    }

    // FINALLY, all passed
    return true;
}

/**
 * @brief Resolves a function and saves its return value to ret_val
 *
 * @param ste_function function's symtable entry
 * @param symtable symtable pointer
 * @param stack scope stack
 * @param ret_val [out] return value of function
 * @return true Success
 * @return false Fail (sets err_code)
 *
 * @pre ret_val must not be NULL and must be allocated
 */
bool resolve_function(symtable_element_t *ste_function, symtable_t *symtable, scope_stack_t *stack,
                      semantic_datatype_t *ret_val)
{
    assert(ste_function->fun_res_state != RS_RESOLVED); // TODO debug

    if (ste_function->fun_res_state == RS_RESOLVING)
    {
        err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
        SEM_ERR("Cyclic dependency (recursive calls) of unexplicitly typed functions");
        return false;
    }

    // since the symtable could be reallocated, it's better to hold onto the key rathen than the element
    symtable_key_t ste_func_backup = ste_function->key;

    // set status to resolving (this avoids cyclic dependency)
    ste_function->fun_res_state = RS_RESOLVING;

    scope_number++;
    scope_stack_push(stack, scope_number);

    node_AST_t *fun_node = ste_function->fun_node;

    // backup the previously resolving func pointer
    node_AST_t *resolving_func_backup = resolving_func;
    resolving_func                    = fun_node;

    // resolve parameters - add them to symtable as local vals
    node_AST_t *param = fun_node->as.fun_decl.first_param;
    while (param != false)
    {
        if (!add_scope_id(&param->as.param.name, stack))
        {
            err_code = INTERNAL_ERROR;
            return false;
        }
        symtable_element_t *elem = symtable_lookup_add(symtable, param->as.param.name.data);
        if (elem == NULL)
        {
            err_code = INTERNAL_ERROR;
            return false;
        }

        if (elem->type != STE_UNKNOWN) // if already added
        {
            err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
            SEM_ERR("Multiple function parameters of the same name: '%s'", param->as.param.name.data);
            return false;
        }
        elem->datatype = param->as.param.data_type;
        elem->type     = STE_VAL; // parameters are read-only

        param = param->next;
    }

    // resolve function body
    node_AST_t *body_command = fun_node->as.fun_decl.body;

    if (!resolve_block(body_command, symtable, stack, ret_val))
        return false;

    // all possible reallocs of symtable are now done, retreive
    ste_function = symtable_find(*symtable, ste_func_backup);

    // now, the body eval datatype is in ret_val

    // if expected return datatype exists, compare
    if (ste_function->datatype != NULL)
    {
        if (ste_function->datatype->class_types_count == 0 && ste_function->datatype->base_type == DT_UNIT)
        {
            // don't care, discard result
            // rewrite the ret_val
            semantic_datatype_clear(ret_val);
            ret_val->base_type = DT_UNIT;
            goto func_res_pass;
        }

        bool needs_cast = false;
        if (!datatypes_are_compatible(ste_function->datatype, ret_val, &needs_cast))
        {
            err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
            SEM_ERR("Function's declared return datatype does not match the actual return datatype");
            return false;
        }

        // if cast on the last statement is needed, do it
        if (needs_cast)
        {
            if (!body_insert_cast(fun_node->as.fun_decl.body))
                return false;
        }

        // the return value is still the whole declared thing
        if (!datatypes_combine(ret_val, ste_function->datatype))
        {
            err_code = INTERNAL_ERROR;
            return false;
        }
    }
    else // inferred return datatype
    {
        // copy return value and store it
        fun_node->as.fun_decl.ret_type = semantic_datatype_duplicate(ret_val);
        if (fun_node->as.fun_decl.ret_type == NULL)
        {
            err_code = INTERNAL_ERROR;
            return false;
        }

        // reference in symtable
        ste_function->datatype = fun_node->as.fun_decl.ret_type;
    }

func_res_pass:
    // FINALLY, function resolved
    ste_function->fun_res_state = RS_RESOLVED;

    // restore function that was previously being resolved
    resolving_func = resolving_func_backup;

    scope_stack_pop(stack);

    return true;
}

/**
 * @brief Resolves case class's datatype
 *
 * @param class_node AST_CASE_CLASS node
 * @param symtable symtable
 * @return true Success
 * @return false Fail (sets err_code)
 */
bool resolve_case_class(node_AST_t *class_node, symtable_t symtable)
{
    // find in symtable
    symtable_element_t *class_el = symtable_find(symtable, class_node->as.case_class.name.data);
    assert(class_el != NULL && class_el->type == STE_CASE_CLASS); // TODO debug

    if (class_el->fun_res_state == RS_RESOLVED)
        return true; // already done

    if (class_el->fun_res_state == RS_RESOLVING)
    {
        err_code = SEMANTIC_ERROR_OTHER;
        SEM_ERR("Cyclic dependency between class and type");
        return false;
    }

    class_el->fun_res_state = RS_RESOLVING;

    // now, try to semantize

    // alloc space and vector inside the class datatype
    semantic_datatype_t *class_dt     = class_el->datatype;
    class_dt->class_types.class_types = malloc(sizeof(semantic_class_type_t));
    if (class_dt->class_types.class_types == NULL ||
        !vector_init(&class_dt->class_types.class_types[0].base_types, sizeof(datatype_t), 4))
    {
        err_code = INTERNAL_ERROR;
        return false;
    }
    node_AST_t *arg              = class_node->as.case_class.first_field;
    datatype_vector_t *cl_dt_vec = &class_dt->class_types.class_types[0].base_types;
    while (arg != NULL)
    {
        semantic_datatype_t *arg_dt = arg->as.param.data_type;

        // the base type to add to cl_dt_vec
        datatype_t base_type = arg_dt->base_type;

        if (arg_dt->class_types_count > 0)
        {
            // check if all of those are at most the type things

            for (size_t i = 0; i < arg_dt->class_types_count; i++)
            {
                symtable_element_t *arg_el = symtable_find(symtable, arg->as.param.name.data);
                if (arg_el == NULL)
                {
                    err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
                    SEM_ERR("In definition of class '%s': Undefined identifier '%s'",
                            class_node->as.case_class.name.data, arg->as.param.name.data);
                    return false;
                }
                if (arg_el->type == STE_CASE_CLASS)
                {
                gimme_a_break:
                    err_code = SEMANTIC_ERROR_OTHER;
                    SEM_ERR("Nested classes are not supported (give me a break...)");
                    return false;
                }
                else if (arg_el->type != STE_TYPE_ALIAS)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("In definition of class '%s': '%s' is not a datatype identifier",
                            class_node->as.case_class.name.data, arg->as.param.name.data);
                    return false;
                }

                // now, FINALLY, it is definitely a type alias

                // if unresolved, resolve
                if (arg_el->fun_res_state != RS_RESOLVED)
                {
                    if (!resolve_type_alias(arg_el->fun_node, symtable))
                        return false;
                }

                if (arg_el->datatype->class_types_count > 0)
                    goto gimme_a_break;

                // add the type's arguments to the class
                arg_dt->base_type |= arg_el->datatype->base_type;
            }
        }

        // add to the vector
        if (!datatype_vector_add(cl_dt_vec, base_type))
        {
            err_code = INTERNAL_ERROR;
            return false;
        }

        arg = arg->next;
    }

    // mark as resolved
    class_el                                = symtable_find(symtable, class_node->as.case_class.name.data);
    class_el->fun_res_state                 = RS_RESOLVED;
    class_el->datatype->has_been_semantized = true;

    // now, everything should be done
    return true;
}

/**
 * @brief Resolves type alias' datatype
 *
 * @param alias_node AST_TYPE_ALIAS node
 * @param symtable symtable
 * @return true Success
 * @return false Fail (sets err_code)
 */
bool resolve_type_alias(node_AST_t *alias_node, symtable_t symtable)
{
    // find in symtable
    symtable_element_t *alias_el = symtable_find(symtable, alias_node->as.type_alias.alias_name.data);
    assert(alias_el != NULL && alias_el->type == STE_TYPE_ALIAS); // TODO debug

    if (alias_el->fun_res_state == RS_RESOLVED)
        return true; // already done

    if (alias_el->fun_res_state == RS_RESOLVING)
    {
        err_code = SEMANTIC_ERROR_OTHER;
        SEM_ERR("Cyclic dependency between class and type or two types");
        return false;
    }

    if (!semantic_datatype_input_classes(alias_el->datatype, symtable))
        return false;

    alias_el->fun_res_state = RS_RESOLVED;
    return true;
}

/// Start capacity of symtable, best when it's prime
#define SYMTABLE_START_CAPACITY 509

int semantic_analysis(node_AST_t *ast_head)
{
    scope_number   = 0;
    resolving_func = NULL;

    // initialize
    symtable_t symtable = symtable_init(SYMTABLE_START_CAPACITY);
    if (symtable == NULL)
    {
        err_code = INTERNAL_ERROR;
        return sem_ret_err;
    }

    scope_stack_t scope_stack;
    if (!scope_stack_init(&scope_stack, SCOPE_STACK_START_CAPACITY))
    {
        symtable_free(symtable);
        err_code = INTERNAL_ERROR;
        goto err_exit_early;
    }

    // read program head
    node_AST_t *curr_node;
    assert(ast_head->type == AST_PROGRAM); // TODO debug

    // start stack with 0 - the global stack id
    scope_stack_push(&scope_stack, 0);
    curr_node             = ast_head->as.program.first_decl; // global node
    node_AST_t *prev_node = NULL;                            // enables unlinking in a singly-linked list
    bool main_encountered = false; // info on whether main function has been encountered already

    // add standard functions
    node_AST_t *standard_funcs; // standard_funcs is detached from the AST, since it's not needed there
    input_standard_functions(&symtable, &standard_funcs);

    /* FIRST ITERATION */
    // Only a partial iteration (just global)
    // load all top-level constructs to make resolution possible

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
                else
                {
                    err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                    SEM_ERR("Multiple main functions");
                    goto err_exit;
                }
            }

            // add to symtable
            symtable_element_t *fun_elem = symtable_lookup_add(&symtable, curr_node->as.fun_decl.name.data);
            if (fun_elem == NULL)
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }

            // if not first occurence
            if (fun_elem->type != STE_UNKNOWN)
            {
                err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                SEM_ERR("Multiple declarations of function: '%s'", curr_node->as.fun_decl.name.data);
                goto err_exit;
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

            // also check that all parameters have an explicit type
            node_AST_t *par = curr_node->as.fun_decl.first_param;
            if (curr_node->as.fun_decl.is_main && par != NULL) // main with parameters
            {
                err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                SEM_ERR("Main function must not accept any parameters");
                goto err_exit;
            }
            while (par != NULL)
            {
                assert(par->type == AST_PARAM); // TODO debug
                if (par->as.param.data_type == NULL)
                {
                    err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
                    SEM_ERR("In function '%s': Unexplicitly typed parameter: '%s'", curr_node->as.fun_decl.name.data,
                            par->as.param.name.data);
                    goto err_exit;
                }

                par = par->next;
            }

            break;

        case AST_EXTENSION:

            if (!convert_extension(curr_node))
            {
                goto err_exit;
            }

            // unlink self
            if (prev_node != NULL)
            {
                prev_node->next = curr_node->next;
                free(curr_node);
                curr_node = prev_node->next;
                continue;
            }
            else // this was the very start
            {
                ast_head->as.program.first_decl = curr_node->next;
                free(curr_node);
                curr_node = ast_head->as.program.first_decl;
                continue;
            }

        case AST_CASE_CLASS:

            // add to symtable
            symtable_element_t *class_elem = symtable_lookup_add(&symtable, curr_node->as.case_class.name.data);
            if (class_elem == NULL)
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }

            // if not first occurence
            if (class_elem->type != STE_UNKNOWN)
            {
                err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                SEM_ERR("Multiple occurences of class identificator: '%s'", curr_node->as.case_class.name.data);
                goto err_exit;
            }

            class_elem->type = STE_CASE_CLASS;

            // save a reference to self so that all parameters are accessible
            class_elem->fun_node = curr_node;

            class_elem->fun_res_state = RS_UNRESOLVED; // not yet resolved

            // create datatype for this (I STILL HATE ALGEBDT)
            semantic_datatype_t *class_dt = ast_type_create();

            // add the identifier to it, just to be sure
            char *cl_id = strdup(curr_node->as.case_class.name.data);

            if (cl_id == NULL || !vector_init(&class_dt->class_types.class_ids, sizeof(char *), 1))
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }

            // adding the identifier
            class_ids_vector_add(&class_dt->class_types.class_ids, cl_id);

            // add to semantic_datatype
            class_dt->class_types_count = 1;

            // add datatype to symtable
            class_elem->datatype = class_dt;

            // also add it to the element itself to avoid memory leaks
            curr_node->semantic_type = class_dt;

            break;

        case AST_TYPE_ALIAS:

            // add to symtable
            symtable_element_t *alias_elem = symtable_lookup_add(&symtable, curr_node->as.type_alias.alias_name.data);
            if (alias_elem == NULL)
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }

            // if not first occurence
            if (alias_elem->type != STE_UNKNOWN)
            {
                err_code = SEMANTIC_ERROR_INVALID_REDEFINITION;
                SEM_ERR("Multiple identifier definitions of type alias: '%s'",
                        curr_node->as.type_alias.alias_name.data);
                goto err_exit;
            }

            alias_elem->type = STE_TYPE_ALIAS;

            alias_elem->datatype = curr_node->as.type_alias.target_type;

            // also add reference to here
            alias_elem->fun_node = curr_node;

            // if no special ids (types, classes...), nothing to be resolved
            if (alias_elem->datatype->class_types_count == 0)
                alias_elem->fun_res_state = RS_RESOLVED;
            else
                alias_elem->fun_res_state = RS_UNRESOLVED;

            break;

        default:
            // shouldn't happen
            break;
        }

        prev_node = curr_node;
        curr_node = curr_node->next;
    }

    // check if any main has been found
    if (!main_encountered)
    {
        err_code = SEMANTIC_ERROR_UNDEFINED_USAGE;
        SEM_ERR("No main function found in the entire program");
        goto err_exit;
    }

    // reset the curr node to the start
    curr_node = ast_head->as.program.first_decl;

    /* END OF FIRST ITERATION */

    /* SECOND ITERATION */
    // making types readable for code gen

    if (!convert_all_types(ast_head, symtable))
    {
        goto err_exit;
    }

    /* END OF SECOND ITERATION */

    /* THIRD ITERATION */
    // Resolving just the functions

    while (curr_node != NULL)
    {
        if (curr_node->type == AST_FUN_DECL)
        {
            // add to symtable
            symtable_element_t *fun_elem = symtable_lookup_add(&symtable, curr_node->as.fun_decl.name.data);
            if (fun_elem == NULL)
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }

            // fun_elem will definitely be found, since it's already been added
            assert(fun_elem != NULL); // TODO debug

            // if resolved, nothing to add to that
            if (fun_elem->fun_res_state == RS_RESOLVED)
            {
                curr_node = curr_node->next;
                continue;
            }

            assert(fun_elem->fun_res_state != RS_RESOLVING); // should not happen // TODO debug

            semantic_datatype_t *tmp_dt = ast_type_create();
            if (tmp_dt == NULL)
            {
                err_code = INTERNAL_ERROR;
                goto err_exit;
            }
            tmp_dt->has_been_semantized = true;
            if (!resolve_function(fun_elem, &symtable, &scope_stack, tmp_dt))
            {
                ast_type_free(tmp_dt);
                goto err_exit;
            }

            // if main and return type is not unit, error
            if (curr_node->as.fun_decl.is_main &&
                (tmp_dt->class_types_count > 0 || !DT_ARE_SAME_DATATYPES(tmp_dt->base_type, DT_UNIT)))
            {
                ast_type_free(tmp_dt);
                err_code = SEMANTIC_ERROR_INVALID_DATATYPE;
                SEM_ERR("Main function must return Unit");
                goto err_exit;
            }

            ast_type_free(tmp_dt);
        }

        // if not a function, resolved

        curr_node = curr_node->next;
    }

    /* END OF THIRD ITERATION */

    symtable_free(symtable);
    scope_stack_free(&scope_stack);
    ast_node_free(standard_funcs);
    return sem_ret_ok;

err_exit:
    ast_node_free(standard_funcs);
err_exit_early:
    scope_stack_free(&scope_stack);
    symtable_free(symtable);
    return sem_ret_err;
}

/**
 * @brief Converts all datatypes in AST to be readable for code gen, inlines all type aliases
 *
 * @param ast_head AST_PROGRAM node
 * @param symtab symtable
 * @return true Success
 * @return false Fail (sets err_code)
 */
bool convert_all_types(node_AST_t *ast_head, symtable_t symtab)
{
    node_AST_t *curr_node = ast_head->as.program.first_decl;

    while (curr_node != NULL)
    {
        // convert entire function bodies and all parameters
        if (curr_node->type == AST_FUN_DECL)
        {
            if (curr_node->as.fun_decl.ret_type != NULL)
            {
                if (!semantic_datatype_input_classes(curr_node->as.fun_decl.ret_type, symtab))
                    return false;
            }

            // convert parameters and body
            node_AST_t *param = curr_node->as.fun_decl.first_param;
            while (param != NULL)
            {
                if (!semantic_datatype_input_classes(param->as.param.data_type, symtab))
                    return false;
                param->semantic_type = semantic_datatype_duplicate(param->as.param.data_type);
                if (param->semantic_type == NULL)
                {
                    err_code = INTERNAL_ERROR;
                    return false;
                }

                param = param->next;
            }

            if (!convert_type_rec(curr_node->as.fun_decl.body, symtab))
                return false;
        }

        // convert case classes differently
        else if (curr_node->type == AST_CASE_CLASS)
        {
            if (!resolve_case_class(curr_node, symtab))
                return false;
        }

        // convert type aliases differently
        else if (curr_node->type == AST_TYPE_ALIAS)
        {
            if (!resolve_type_alias(curr_node, symtab))
                return false;
        }

        // else - should not happen

        curr_node = curr_node->next;
    }

    return true;
}

/**
 * @brief Recursively converts all datatypes of a subtree for code gen
 *
 * @param node ast node of the subtree
 * @param symtab symtable
 * @return true Success
 * @return false Fail (sets err_code)
 */
bool convert_type_rec(node_AST_t *node, symtable_t symtab)
{
    if (node == NULL)
        return true;

    switch (node->type)
    {
    case AST_PARAM:
        if (node->as.param.data_type != NULL)
        {
            if (!semantic_datatype_input_classes(node->as.param.data_type, symtab))
                return false;
        }
        break;
    case AST_BLOCK:
        if (!convert_type_rec(node->as.block.first_stmt, symtab))
            return false;
        break;
    case AST_VAR_DECL:
        if (node->as.var_decl.declared_type != NULL)
        {
            if (!semantic_datatype_input_classes(node->as.var_decl.declared_type, symtab))
                return false;
        }
        assert(node->as.var_decl.init_expr != NULL); // TODO debug
        if (!convert_type_rec(node->as.var_decl.init_expr, symtab))
            return false;
        break;
    case AST_ASSIGN:
        if (!convert_type_rec(node->as.assign.expr, symtab))
            return false;
        break;
    case AST_IF:
        if (!convert_type_rec(node->as.if_stmt.cond, symtab) || !convert_type_rec(node->as.if_stmt.then_body, symtab) ||
            !convert_type_rec(node->as.if_stmt.else_body, symtab))
            return false;
        break;
    case AST_WHILE:
        if (!convert_type_rec(node->as.while_stmt.cond, symtab) || !convert_type_rec(node->as.while_stmt.body, symtab))
            return false;
        break;
    case AST_FOR:
        if (!convert_type_rec(node->as.for_stmt.start_expr, symtab) ||
            !convert_type_rec(node->as.for_stmt.end_expr, symtab) ||
            !convert_type_rec(node->as.for_stmt.step_expr, symtab) ||
            !convert_type_rec(node->as.for_stmt.first_guard, symtab) ||
            !convert_type_rec(node->as.for_stmt.body, symtab))
        {
            return false;
        }
        break;
    case AST_MATCH:
        if (!convert_type_rec(node->as.match_stmt.tested_expr, symtab) ||
            !convert_type_rec(node->as.match_stmt.first_case, symtab))
        {
            return false;
        }
        break;
    case AST_CASE_BRANCH:
        if (node->as.case_branch.pat_kind == CASE_PAT_TYPED_VAR && node->as.case_branch.pat_type != NULL)
        {
            if (!semantic_datatype_input_classes(node->as.case_branch.pat_type, symtab))
                return false;
        }
        if (!convert_type_rec(node->as.case_branch.pat_node, symtab) ||
            !convert_type_rec(node->as.case_branch.first_destruct_id, symtab) ||
            !convert_type_rec(node->as.case_branch.first_guard, symtab) ||
            !convert_type_rec(node->as.case_branch.body_expr, symtab))
        {
            return false;
        }
        break;
    case AST_BIN_OP:
        if (!convert_type_rec(node->as.bin_op.left, symtab) || !convert_type_rec(node->as.bin_op.right, symtab))
            return false;
        break;
    case AST_UNARY_OP:
        if (!convert_type_rec(node->as.unary_op.operand, symtab))
            return false;
        break;
    case AST_FUNC_CALL:
        if (!convert_type_rec(node->as.func_call.first_arg, symtab))
            return false;
        break;
    case AST_MEMBER_ACCESS:
        if (!convert_type_rec(node->as.member_access.first_arg, symtab) ||
            !convert_type_rec(node->as.member_access.target, symtab))
        {
            return false;
        }
        break;
    case AST_IPS_STRING:
        if (!convert_type_rec(node->as.ips_string.first_part, symtab))
            return false;
        break;
    case AST_RETURN:
        if (!convert_type_rec(node->as._return.expression, symtab))
            return false;
    default:
        // anything else just breaks (shouldn't happen)
        break;
    }

    // check for nexts
    if (node->next != NULL)
    {
        if (!convert_type_rec(node->next, symtab))
            return false;
    }

    return true;
}

/**
 * @brief Converts extension's functions to equivalent normal functions
 *
 * @param ext_node AST_EXTENSION node
 * @return true Success
 * @return false Fail (sets err_code)
 */
bool convert_extension(node_AST_t *ext_node)
{
    assert(ext_node->type == AST_EXTENSION); // TODO debug

    // basically, convert all functions like this:
    // extension (value: Int) def plus(other: Int) -> plus(value: Int, other: Int)

    if (ext_node->as.extension.recv_type == NULL)
    {
        err_code = SEMANTIC_ERROR_INVALID_PARAMETERS;
        SEM_ERR("Extension '%s': Datatype for extension not defined", ext_node->as.extension.recv_name.data);
        return false;
    }

    node_AST_t *fun = ext_node->as.extension.first_method;
    while (fun != NULL)
    {
        assert(fun->type == AST_FUN_DECL); // TODO debug

        // add '*e' to function name (so that it is distictive from normal functions)
        if (!add_e_to_id(&fun->as.fun_decl.name))
            goto internal_err;

        node_AST_t *param = ast_node_create(AST_PARAM);
        if (param == NULL)
            goto internal_err;

        // copy datatype
        param->as.param.data_type = semantic_datatype_duplicate(ext_node->as.extension.recv_type);
        if (param->as.param.data_type == NULL)
            goto param_err;

        // copy identifier
        param->as.param.name.data     = dynamic_buffer_export(&ext_node->as.extension.recv_name);
        param->as.param.name.size     = ext_node->as.extension.recv_name.size;
        param->as.param.name.capacity = ext_node->as.extension.recv_name.size + 1;
        if (param->as.param.name.data == NULL)
            goto param_err;

        // link into parameter linklist
        param->next                  = fun->as.fun_decl.first_param;
        fun->as.fun_decl.first_param = param;

        // link the function among other functions
        node_AST_t *tmp = fun->next;
        fun->next       = ext_node->next;
        ext_node->next  = fun;

        fun = tmp;

        continue;

    param_err:
        ast_node_free(param);
    internal_err:
        err_code = INTERNAL_ERROR;
        return false;
    }

    // free self
    ast_type_free(ext_node->as.extension.recv_type);
    dynamic_buffer_free(&ext_node->as.extension.recv_name);

    return true;
}

/**
 * @brief Loads standard functions, their declarations are equivalent to normal functions' declarations
 *
 * @param symtab Symtable
 * @param fun_nodes [out] Linked list of standard function nodes
 * @return true Success
 * @return false Allocation failure
 *
 * @pre fun_nodes must not be NULL
 * @post fun_nodes should not be appended to the main AST - they don't behave like normal functions
 */
bool input_standard_functions(symtable_t *symtab, node_AST_t **fun_nodes)
{
    // Valmem standard functions .toString, .toInt and .length will be rerouted to toStr, toInt and strLength

    const char *standard_functions[] = {"print",        "readLine",        "readInt",     "readDouble", "toStr",
                                        "toInt",        "strLength",       "subStr",      "ord",        "chr",
                                        "readIntMaybe", "readDoubleMaybe", "readBoolean", "floor"};

    datatype_t ret_types[] = {
        DT_UNIT,             // print
        DT_STRING,           // readLine
        DT_INT,              // readInt
        DT_DOUBLE,           // readDouble
        DT_STRING,           // toStr
        DT_INT,              // toInt
        DT_INT,              // strLength
        DT_STRING,           // subStr
        DT_INT,              // ord
        DT_STRING,           // chr
        DT_INT | DT_UNIT,    // readIntMaybe
        DT_DOUBLE | DT_UNIT, // readDoubleMaybe
        DT_BOOL,             // readBoolean
        DT_DOUBLE,           // floor
    };

    datatype_t parameters[][4] = {
        {DT_INT | DT_DOUBLE | DT_BOOL | DT_STRING | DT_UNIT, DT_EMPTY}, // print
        {DT_EMPTY},                                                     // readLine
        {DT_EMPTY},                                                     // readInt
        {DT_EMPTY},                                                     // readDouble
        {DT_INT | DT_DOUBLE | DT_BOOL | DT_STRING | DT_UNIT, DT_EMPTY}, // toStr
        {DT_DOUBLE, DT_EMPTY},                                          // toInt
        {DT_STRING, DT_EMPTY},                                          // strLength
        {DT_STRING, DT_INT, DT_INT, DT_EMPTY},                          // subStr
        {DT_STRING, DT_INT, DT_EMPTY},                                  // ord
        {DT_INT, DT_EMPTY},                                             // chr
        {DT_EMPTY},                                                     // readIntMaybe
        {DT_EMPTY},                                                     // readDoubleMaybe
        {DT_EMPTY},                                                     // readBoolean
        {DT_DOUBLE, DT_EMPTY},                                          // floor
    };

    node_AST_t *start = NULL;

    for (size_t i = 0; i < sizeof(standard_functions) / sizeof(*standard_functions); i++)
    {
        // function node
        node_AST_t *fun_node = ast_node_create(AST_FUN_DECL);
        if (fun_node == NULL)
            goto stand_err;

        // return datatype
        semantic_datatype_t *ret_val = ast_type_create();
        if (ret_val == NULL)
        {
            ast_node_free(fun_node);
            goto stand_err;
        }
        ret_val->has_been_semantized = true;
        ret_val->base_type           = ret_types[i];

        if (i == 13) // floor has no parentheses
            fun_node->as.fun_decl.has_param_parens = false;

        // set datatype
        fun_node->as.fun_decl.ret_type = ret_val;

        // link
        fun_node->next = start;
        start          = fun_node;

        // resolve parameters
        // the way I do this is I create the parameters and link them after the prev one
        node_AST_t *prev_param = NULL;
        for (size_t j = 0; j < sizeof(parameters[i]) / sizeof(parameters[i][0]); j++)
        {
            if (parameters[i][j] == DT_EMPTY)
                break;

            node_AST_t *param_node = ast_node_create(AST_PARAM);
            if (param_node == NULL)
                goto stand_err;
            semantic_datatype_t *param_type = ast_type_create();
            if (param_type == NULL)
            {
                ast_node_free(param_node);
                goto stand_err;
            }
            param_type->has_been_semantized = true;
            param_type->base_type           = parameters[i][j];
            param_node->as.param.data_type  = param_type;

            // link after prev
            if (prev_param != NULL)
                prev_param->next = param_node;
            else
                fun_node->as.fun_decl.first_param = param_node;

            prev_param = param_node;
        }

        // params added, now add to symtable
        symtable_element_t *fel = symtable_lookup_add(symtab, standard_functions[i]);
        if (fel == NULL)
            goto stand_err;

        fel->datatype      = ret_val;
        fel->type          = STE_FUNCTION;
        fel->fun_res_state = RS_RESOLVED;
        fel->fun_node      = fun_node;

        continue;

    stand_err:
        err_code = INTERNAL_ERROR;
        ast_node_free(start);
    }

    *fun_nodes = start;
    return true;
}
