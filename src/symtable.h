/**
 * @file symtable.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Header file for table of symbols
 * @date 2026-10-07
 */

#ifndef IFJ26_SYMTABLE_H
#define IFJ26_SYMTABLE_H

#include "ast.h"
#include <stdbool.h>
#include <stdint.h> //needed for datatypes
#include <stdlib.h>

/* -----------------------SYMTABLE----------------------------------- */

/* --- SYMTABLE ELEMENT --- */

/**
 * @brief Definition of the type of the key of symtable
 */
typedef const char *symtable_key_t;

typedef enum {
    STE_UNKNOWN = 0,
    STE_VAR,
    STE_VAL,
    STE_FUNCTION,
    STE_EXTENSION,
    STE_CASE_CLASS,
    STE_TYPE_ALIAS
} symtable_element_type_t;

typedef enum {
    RS_UNRESOLVED = 0,
    RS_RESOLVING,
    RS_RESOLVED
} resolution_state_t;

typedef struct symtable_element {
    symtable_key_t key;
    symtable_element_type_t type;
    semantic_datatype_t *datatype;
    resolution_state_t fun_res_state;
    node_AST_t *fun_node;
    bool is_member_function; // TODO maybe remove
} symtable_element_t;

/* ------------------------ */

/**
 * @brief Encapsulated symtable structure
 *
 */
struct symtable;

/**
 * @brief Encapsulated definition of symtable
 *
 * @note Note that it's a pointer to a pointer, it's this way for realloc purposes
 */
typedef struct symtable *symtable_t;

/**
 * @brief Initializes the symbol table to bucket_count
 *
 * @param bucket_count number of buckets upon initialization
 * @return symtable_t initialized symtable or NULL in case of allocation failure
 * @pre bucket_count > 0
 */
symtable_t symtable_init(size_t bucket_count);

/**
 * @brief Returns number of elements inside symtable
 *
 * @param symtable symbol table
 * @return @size_t number of symtable's elements
 */
size_t symtable_size(symtable_t symtable);

/**
 * @brief Attempts to find element with key in symtable
 *
 * @param symtable symbol table
 * @param key key to be found
 * @return symtable_element_t* found element or NULL if not found
 */
symtable_element_t *symtable_find(symtable_t symtable, symtable_key_t key);

/**
 * @brief Looks up an element with given key and if not found, creates new element and returns it
 *
 * @param symtable symbol table
 * @param key key to be found or added
 * @return symtable_element_t* found or added element or NULL in case of allocation failure
 */
symtable_element_t *symtable_lookup_add(symtable_t *symtable, symtable_key_t key);

/**
 * @brief Removes element with given key from symtable
 *
 * @param symtable symbol table
 * @param key key to be erased
 * @return true if the key was found and removed
 * @return false if the key was not found
 */
bool symtable_remove_key(symtable_t symtable, symtable_key_t key);

/**
 * @brief Frees symtable
 *
 * @param symtable symbol table to be freed
 */
void symtable_free(symtable_t symtable);

/* ------------------------------------------------------------------ */

#endif
