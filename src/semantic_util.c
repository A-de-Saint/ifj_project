/**
 * @file semantic_util.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Implementation of helper utility functions for semantic_analysis.h
 * @date 2026-11-24
 */

#define _POSIX_C_SOURCE 200809L // for strdup to work on C11
#include "semantic_util.h"
#include "error.h"
#include "semantic_analysis.h"
#include "symtable.h"
#include "util.h"
#include <assert.h>
#include <string.h>

// extern functions
bool resolve_type_alias(node_AST_t *alias_node, symtable_t symtable);
bool resolve_case_class(node_AST_t *class_node, symtable_t symtable);

/* -----------------------DATATYPE HANDLING-------------------------- */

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
                    semantic_class_type_t *tmp = realloc(datatype->class_types.class_types,
                                                         datatype->class_types_count * sizeof(semantic_class_type_t));
                    if (tmp == NULL)
                    {
                        err_code = INTERNAL_ERROR;
                        return false;
                    }
                    datatype->class_types.class_types = tmp;

                    // also init the new vectors
                    for (size_t j = orig_count; j < datatype->class_types_count; j++)
                    {
                        if (!vector_init(&datatype->class_types.class_types[j].base_types, sizeof(datatype_t), 8))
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

    if (measured_count == 0)
    {
        free(datatype->class_types.class_types);
        vector_free(&datatype->class_types.class_ids);
    }

    datatype->class_types_count = measured_count;

    return true;
}

void print_datatype(semantic_datatype_t *type)
{
    datatype_t bt = type->base_type;
    bool is_first = true;
    while (bt != DT_EMPTY)
    {
        if (!is_first)
            fprintf(stderr, " | ");
        else
            is_first = false;

        if (DT_CONTAINS_DATATYPE(bt, DT_INT))
        {
            fprintf(stderr, "Int");
            bt &= ~DT_INT;
        }
        else if (DT_CONTAINS_DATATYPE(bt, DT_DOUBLE))
        {
            fprintf(stderr, "Double");
            bt &= ~DT_DOUBLE;
        }
        else if (DT_CONTAINS_DATATYPE(bt, DT_STRING))
        {
            fprintf(stderr, "String");
            bt &= ~DT_STRING;
        }
        else if (DT_CONTAINS_DATATYPE(bt, DT_BOOL))
        {
            fprintf(stderr, "Boolean");
            bt &= ~DT_BOOL;
        }
        else if (DT_CONTAINS_DATATYPE(bt, DT_UNIT))
        {
            fprintf(stderr, "Unit");
            bt &= ~DT_UNIT;
        }
        else
            break;
    }

    if (type->class_types_count == 0)
        return;
    class_ids_vector_t *id_vec = &type->class_types.class_ids;
    for (size_t i = 0; i < id_vec->count; i++)
    {
        if (!is_first)
            fprintf(stderr, " | ");
        else
            is_first = false;

        fprintf(stderr, "%s", class_ids_vector_get_data(id_vec, i));
    }
}

void print_datatypes_conflict(semantic_datatype_t *exp_type, semantic_datatype_t *act_type, bool say_exp_act)
{
    fprintf(stderr, "Note on conflicting datatypes: ");
    if (say_exp_act)
        fprintf(stderr, "Expected: ");
    print_datatype(exp_type);
    fprintf(stderr, " vs. ");
    if (say_exp_act)
        fprintf(stderr, "Actual: ");
    print_datatype(act_type);
}

/* ------------------------------------------------------------------ */

/* -----------------------OTHER HELPER FUNCTIONS--------------------- */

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