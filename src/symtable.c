/**
 * @file symtable.c
 * @author TBD
 * @brief File with definitions of functions for table of symbols
 * @date 2026-10-07
 */

#include "symtable.h"
#include <stdint.h>

/* -----------------------ENCAPSULATED FUNCTIONS--------------------- */

/**
 * @brief Encapsulated definition of symtable's contents,
 * realized using an open-addressing hashtable
 */
struct symtable {
    size_t count;
    size_t bucket_count;
    symtable_element_t data[];
};

/**
 * @brief Our hash function, returning hash for the key
 *
 * @param key given key to be hashed
 * @return size_t hash for the key
 *
 * @note This hash function is based on the sdbm hash function and its example I found on the internet
 * @see http://www.cse.yorku.ca/~oz/hash.html
 *
 */
size_t symtable_hash_function(symtable_key_t key)
{
    uint32_t hash = 0;
    unsigned char c;
    while ((c = *key++) != '\0')
        hash = c + (hash << 6) + (hash << 16) - hash;

    return hash;
}

/**
 * @brief Rehashes and copies all elements from the old symtable to the new symtable
 *
 * @param old_symtable pointer to the old symtable (with the elements to be rehashed)
 * @param new_symtable pointer to the new symtable (where the rehashed elements will be placed)
 */
void symtable_rehash_all(struct symtable *old_symtable, struct symtable *new_symtable)
{
    // TODO
    (void)old_symtable;
    (void)new_symtable;
}

/**
 * @brief Resizes and rehashes old symtable
 *
 * @param symtable symtable to be resized
 * @param new_bucket_count the desired bucket count for the reallocated symtable
 * @return true if success
 * @return false if reallocation failed
 */
bool symtable_resize(symtable_t symtable, size_t new_bucket_count)
{
    // TODO
    (void)symtable;
    (void)new_bucket_count;
    return NULL;
}

/* ------------------------------------------------------------------ */

/* -----------------------PUBLIC FUNCTIONS--------------------------- */

symtable_t symtable_init(size_t bucket_count)
{
    // TODO
    (void)bucket_count;
    return NULL;
}

size_t symtable_size(symtable_t symtable)
{
    // TODO
    (void)symtable;
    return 0;
}

symtable_element_t *symtable_find(symtable_t symtable, symtable_key_t key)
{
    // TODO
    (void)symtable;
    (void)key;
    return NULL;
}

symtable_element_t *symtable_lookup_add(symtable_t *symtable, symtable_key_t key)
{
    // TODO
    (void)symtable;
    (void)key;
    return NULL;
}

bool symtable_remove_key(symtable_t symtable, symtable_key_t key)
{
    // TODO
    (void)symtable;
    (void)key;
    return false;
}

void symtable_free(symtable_t symtable)
{
    // TODO
    (void)symtable;
}

/* ------------------------------------------------------------------ */
