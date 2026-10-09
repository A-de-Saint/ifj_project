/**
 * @file util.c
 * @author Michal Česal [xcesalm00]
 * @brief File for definitions of utility functions needed for this program
 * @date 2026-10-07
 */

#include "util.h"
#include <stdlib.h>
#include <string.h>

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
    char *help_pointer = realloc(db->data, sizeof(char) * new_capacity);

    // failed to reallocate memory
    if (help_pointer == NULL) 
    {
        return false;
    }

    db->data = help_pointer;
    db->capacity = new_capacity;

    return true;
}

bool dynamic_buffer_init(dynamic_buffer_t *db, size_t start_capacity)
{
    db->data = malloc(sizeof(char) * start_capacity);

    // failed to allocate memory
    if (db->data == NULL)
    {
        return false;
    }

    db->data[0] = '\0';
    db->size = 0;
    db->capacity = start_capacity;

    return true;
}

bool dynamic_buffer_concat(dynamic_buffer_t *db, const char *str)
{
    for (int i = 0; str[i] != '\0'; i++)
    {
        if (!dynamic_buffer_putchar(db, str[i])) 
        {
            return false;
        }
    }
    return true;
}

char *dynamic_buffer_export(dynamic_buffer_t *db) {
    char *export = malloc(sizeof(char) * db->size);
    if (export == NULL)
    {
        return NULL;
    }
    
    memcpy(export, db->data, db->size + 1); // +1 for '\0'
    return export;
}

void dynamic_buffer_free(dynamic_buffer_t *db)
{
    free(db->data);
    db->data = NULL;
    db->capacity = 0;
    db->size = 0;
}
