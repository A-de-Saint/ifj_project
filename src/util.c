/**
 * @file util.c
 * @authors Michal Česal [xcesalm00], Antonín Hrnčíř [xhrncia00]
 * @brief File for definitions of utility functions needed for this program
 * @date 2026-10-28
 */

#include "util.h"
#include <stdlib.h>
#include <string.h>

/* -----------------------DYNAMIC BUFFER----------------------------- */

bool dynamic_buffer_init(dynamic_buffer_t *db, size_t start_capacity)
{
    db->data = malloc(sizeof(char) * start_capacity);

    // failed to allocate memory
    if (db->data == NULL)
    {
        return false;
    }

    db->data[0]  = '\0';
    db->size     = 0;
    db->capacity = start_capacity;

    return true;
}

bool dynamic_buffer_realloc(dynamic_buffer_t *db, size_t new_capacity)
{
    char *help_pointer = realloc(db->data, sizeof(char) * new_capacity);

    // failed to reallocate memory
    if (help_pointer == NULL)
    {
        return false;
    }

    db->data     = help_pointer;
    db->capacity = new_capacity;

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

int dynamic_buffer_strcmp(dynamic_buffer_t *db, const char *str)
{
    return strcmp(db->data, str);
}

char *dynamic_buffer_export(dynamic_buffer_t *db)
{
    char *export = malloc(sizeof(char) * (db->size + 1)); // +1 for '\0'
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
    db->data     = NULL;
    db->capacity = 0;
    db->size     = 0;
}

/* ------------------------------------------------------------------ */

/* -----------------------VECTOR ADT--------------------------------- */

bool vector_init(vector_t *vector, size_t member_size, size_t capacity)
{
    vector->data = malloc(member_size * capacity);
    if (vector->data == NULL)
        return false;
    vector->member_size = member_size;
    vector->capacity    = capacity;
    vector->count       = 0;
    return true;
}

bool vector_add(vector_t *vector, void *item)
{
    // realloc if needed
    if (vector->count >= vector->capacity)
    {
        void *tmp = realloc(vector->data, vector->capacity * 2 * vector->member_size);
        if (tmp == NULL)
            return false;
        vector->data = tmp;
        vector->capacity *= 2;
    }

    // data of given index start at vector->data + index * member_size
    void *data_start = ((char *)vector->data) + (vector->count * vector->member_size);
    memcpy(data_start, item, vector->member_size);
    vector->count++;
    return true;
}

void vector_remove_at(vector_t *vector, size_t index)
{
    if (index >= vector->count)
        return;

    // data of given index start at vector->data + index * member_size
    void *data_start = (void *)(((char *)vector->data) + (index * vector->member_size));
    void *last_elem  = (void *)(((char *)vector->data) + ((vector->count - 1) * vector->member_size));

    //"swap"
    memcpy(data_start, last_elem, vector->member_size);
    vector->count--;
}

void *vector_get_data(vector_t *vector, size_t index)
{
    if (index > vector->count)
        return NULL;

    // same logic as in vector_add
    return (void *)((char *)vector->data) + (index * vector->member_size);
}

void vector_free(vector_t *vector)
{
    free(vector->data);
    vector->member_size = 0;
    vector->capacity    = 0;
    vector->count       = 0;
}

/* ------------------------------------------------------------------ */