/**
 * @file symtable.c
 * @author TBD
 * @brief File with definitions of functions for table of symbols
 * @date 2026-10-07
 */

#include "symtable.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Symtable capacity upon initialization - a prime number to increase effectivity
// #define SYMTABLE_INIT_CAPACITY 257

#define MAX_LOAD_FACTOR 0.75

/* -----------------------ENCAPSULATED FUNCTIONS--------------------- */

/**
 * @brief Struct of a single symtable slot.
 * The information whether the slot was previously occupied is crucial if I want to allow removal
 */
struct symtable_slot {
    bool previously_occupied;
    struct symtable_element data;
};

/**
 * @brief Encapsulated definition of symtable's contents,
 * realized using an open-addressing hashtable
 */
struct symtable {
    size_t count;
    size_t bucket_count;
    struct symtable_slot data[];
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
 * @brief Helper function for getting initial index in symtable
 *
 * @param symtable pointer to symtable in which the index is to be found
 * @param key value of the key
 * @return size_t initial index of key in symtable
 */
static inline size_t symtable_hash_index(struct symtable *symtable, symtable_key_t key)
{
    return symtable_hash_function(key) % symtable->bucket_count;
}

/**
 * @brief Rehashes and copies all elements from the old symtable to the new symtable
 *
 * @param old_symtable pointer to the old symtable (with the elements to be rehashed)
 * @param new_symtable pointer to the new symtable (where the rehashed elements will be placed)
 */
void symtable_rehash_all(struct symtable *old_symtable, struct symtable *new_symtable)
{
    // loop that rehashed all elements and copies their data
    for (size_t i = 0; i < old_symtable->bucket_count; i++)
    {
        symtable_key_t curr_key = old_symtable->data[i].data.key;

        // if data found, copy
        if (curr_key != NULL)
        {
            // get index in new_symtable
            size_t idx = symtable_hash_index(new_symtable, curr_key);

            // while not a free slot, increase idx in a circular manner
            while (new_symtable->data[idx].data.key != NULL)
                idx = (idx + 1) % new_symtable->bucket_count;

            // now, idx should be on a free slot

            // copy the slot
            memcpy(&new_symtable->data[idx], &old_symtable->data[i], sizeof(struct symtable_slot));
        }
    }

    new_symtable->count = old_symtable->count;
}

/* ------------------------------------------------------------------ */

/* -----------------------PUBLIC FUNCTIONS--------------------------- */

symtable_t symtable_init(size_t bucket_count)
{
    // allocs symtable + bucket_count elements
    struct symtable *symtab =
        (struct symtable *)calloc(1, sizeof(struct symtable) + bucket_count * sizeof(struct symtable_slot));
    if (symtab == NULL)
        return NULL;

    symtab->bucket_count = bucket_count;
    symtab->count        = 0;

    return symtab;
}

// TODO check if this is needed
size_t symtable_size(symtable_t symtable)
{
    if (symtable)
        return symtable->count;
    return 0;
}

symtable_element_t *symtable_find(symtable_t symtable, symtable_key_t key)
{
    if (!symtable || !key)
        return NULL;

    size_t idx = symtable_hash_index(symtable, key);

    struct symtable_slot *slot = &symtable->data[idx];

    // iteration through indices (only those that have ever been occupied)
    // count limit, because it's possible that all have been occupied
    for (unsigned cnt = 0; slot->previously_occupied && cnt < symtable->bucket_count; cnt++)
    {
        if (slot->data.key != NULL)
        {
            // match
            if (strcmp(key, slot->data.key) == 0)
                return &slot->data;
        }
        idx  = (idx + 1) % symtable->bucket_count; // increase index in a circular manner
        slot = &symtable->data[idx];
    }

    // in this case, no match
    return NULL;
}

symtable_element_t *symtable_lookup_add(symtable_t *symtable, symtable_key_t key)
{
    if (!symtable || !(*symtable) || !key)
        return NULL;

    // get the actual symtable
    struct symtable *symtab = *symtable;

    // if the load factor (lf = count / bucket_count) exceeds the given ideal factor, rehash
    if ((float)((float)(symtab->count + 1) / (float)symtab->bucket_count) > MAX_LOAD_FACTOR)
    {
        // alloc new symtable
        struct symtable *new_symtable = (struct symtable *)calloc(
            1, sizeof(struct symtable) + symtab->bucket_count * 2 * sizeof(struct symtable_slot));
        if (!new_symtable)
            return NULL;

        new_symtable->bucket_count = symtab->bucket_count * 2;

        // rehash
        symtable_rehash_all(symtab, new_symtable);

        // no free for old symtable's elements, since they made it into the new symtable
        // there is just the old table to free
        free(symtab);

        // set the pointer to the new symtable and update symtab
        *symtable = new_symtable;
        symtab    = new_symtable;
    }

    size_t idx = symtable_hash_index(symtab, key);

    // now we look for the element - trying to find it
    // that means searching until a free slot is found, not counting those that have been previously occupied
    // if it is not found, the element should be placed at the first free (possibly previously occupied) element

    // in case the element should be added, keep track of the first free space
    struct symtable_slot *first_free_slot = NULL; // a value that is invalid

    struct symtable_slot *slot = &symtab->data[idx];

    // count limit, because it's possible that all have been occupied
    for (unsigned cnt = 0; slot->previously_occupied && cnt < symtab->bucket_count; cnt++)
    {
        if (slot->data.key == NULL)
        {
            if (first_free_slot == NULL)
                first_free_slot = slot;
        }
        else
        {
            // if match found, return it
            if (strcmp(slot->data.key, key) == 0)
                return &slot->data;
        }
        idx  = (idx + 1) % symtab->bucket_count;
        slot = &symtab->data[idx];
    }

    // here, no match has been found

    // if no previously occupied slot has been found, the next free slot is at current idx
    if (first_free_slot == NULL)
        first_free_slot = &symtab->data[idx];

    // copy the key
    // had to do this with this temp variable because of the const qualifier
    char *str_dup = (char *)malloc(strlen(key) + 1);
    if (str_dup == NULL)
        return NULL; // alloc err

    strcpy(str_dup, key);
    first_free_slot->data.key = str_dup;

    // mark the slot as previously occupied (since it is now)
    first_free_slot->previously_occupied = true;

    symtab->count++; // element added atp

    return &first_free_slot->data;
}

bool symtable_remove_key(symtable_t symtable, symtable_key_t key)
{
    if (!symtable || !key)
        return false;

    size_t idx = symtable_hash_index(symtable, key);

    struct symtable_slot *slot = &symtable->data[idx];

    // count limit, because it's possible that all have been occupied
    for (unsigned cnt = 0; slot->previously_occupied && cnt < symtable->bucket_count; cnt++)
    {
        if (slot->data.key != NULL)
        {
            // if found, free
            if (strcmp(slot->data.key, key) == 0)
            {
                free((void *)slot->data.key); // void * retype needed for discarding const

                // reset everything to zeros
                memset(&slot->data, 0, sizeof(struct symtable_element));

                symtable->count--;
                return true;
            }
        }
        idx  = (idx + 1) % symtable->bucket_count;
        slot = &symtable->data[idx];
    }

    // nothing found in this case
    return false;
}

void symtable_free(symtable_t symtable)
{
    // need to free all elements inside
    for (size_t i = 0; i < symtable->bucket_count; i++)
    {
        if (symtable->data[i].data.key != NULL)
            free((void *)symtable->data[i].data.key); // void * retype needed for discarding const
    }

    // free the symtable itself
    free(symtable);
}

/* ------------------------------------------------------------------ */
