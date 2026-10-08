/**
 * @file util.c
 * @author TBD
 * @brief File for definitions of utility functions needed for this program
 * @date 2026-10-07
 */

#include "util.h"

/**
 * @brief Reallocates the dynamic buffer to new_capacity
 *
 * @param db pointer to the buffer
 * @param new_capacity requested new capacity
 * @return false if reallocation failed
 * @pre new_capacity >= db.size
 */
bool dynamic_buffer_realloc(dynamic_buffer_t *db, size_t new_capacity)
{
    // TODO
    (void)db;
    (void)new_capacity;
    return false;
}

bool dynamic_buffer_init(dynamic_buffer_t *db, size_t start_capacity)
{
    // TODO
    (void)db;
    (void)start_capacity;
    return false;
}

bool dynamic_buffer_putchar(dynamic_buffer_t *db, char ch)
{
    // TODO
    (void)db;
    (void)ch;
    return false;
}

bool dynamic_buffer_concat(dynamic_buffer_t *db, const char *str)
{
    // TODO
    (void)db;
    (void)str;
    return false;
}

void dynamic_buffer_reset(dynamic_buffer_t *db)
{
    // TODO
    (void)db;
}

void dynamic_buffer_free(dynamic_buffer_t *db)
{
    // TODO
    (void)db;
}
