/**
 * @file util.h
 * @authors Antonín Hrnčíř [xhrncia00], Michal Česal [xcesalm00]
 * @brief Header for utilities needed for this program
 * @date 2026-10-07
 */

#ifndef IFJ26_UTIL_H
#define IFJ26_UTIL_H

#include <stdbool.h>
#include <stdio.h>

/* -----------------------VECTOR ADT--------------------------------- */

/**
 * @brief Vector abstract datatype
 *
 */
typedef struct {
    size_t member_size; /// size of one member (one item in data)
    size_t count;       /// count of members in vector
    size_t capacity;    /// capacity of vector
    void *data;         /// vector's data
} vector_t;

/**
 * @brief Initializes vector (allocation)
 *
 * @param vector Pointer to vector
 * @param member_size Size of one member item
 * @param capacity Initial capacity of vector
 * @return true Operation successful
 * @return false Allocation failed
 */
bool vector_init(vector_t *vector, size_t member_size, size_t capacity);

/**
 * @brief Adds one item to vector
 *
 * @param vector pointer to initialized vector
 * @param item pointer to data that is to be added
 * @return true success
 * @return false allocation failed
 *
 * @pre sizeof(*item) == vector->member_size
 */
bool vector_add(vector_t *vector, void *item);

/**
 * @brief Removes element on index and moves the last one there
 *
 * @param vector vector to remove from
 * @param index index where the deletion should take place
 */
void vector_remove_at(vector_t *vector, size_t index);

/**
 * @brief Returns pointer to vector data at index
 *
 * @param vector pointer to initialized vector
 * @param index idex of sought item
 * @return void* data of the given index
 * @return NULL if index is invalid
 */
void *vector_get_data(vector_t *vector, size_t index);

/**
 * @brief Frees vector
 *
 * @param vector pointer to vector
 *
 * @pre if vector holds pointers to allocated memory, they should be freed before calling this function
 */
void vector_free(vector_t *vector);

/* ------------------------------------------------------------------ */

/* -----------------------DYNAMIC BUFFER----------------------------- */

/**
 * @brief Definition of the dynamic buffer struct
 */
typedef struct {
    char *data;      /// allocated string
    size_t size;     /// size (strlen)
    size_t capacity; /// capacity
} dynamic_buffer_t;

/**
 * @brief Initializes dynamic buffer to start_capacity
 *
 * @param db pointer to the uninitialized buffer
 * @param start_capacity capacity to which the buffer should be initialized
 * @return true if initialization was successful
 * @return false if allocation failed
 */
bool dynamic_buffer_init(dynamic_buffer_t *db, size_t start_capacity);

/**
 * @brief Reallocates the dynamic buffer to new_capacity
 *
 * @param db pointer to the buffer
 * @param new_capacity requested new capacity
 * @return false if reallocation failed
 * @pre new_capacity >= db.size
 */
bool dynamic_buffer_realloc(dynamic_buffer_t *db, size_t new_capacity);

/**
 * @brief Adds a single character to the dynamic buffer
 *
 * @param db pointer to the buffer
 * @param ch character to be added
 * @return false if reallocation failed
 * @pre db is initialized
 */
static inline bool dynamic_buffer_putchar(dynamic_buffer_t *db, char ch)
{
    // if buffer is filled, realloc and multiply capacity by 2
    if (db->size + 1 >= db->capacity) // room for '\0'
    {
        if (!dynamic_buffer_realloc(db, db->capacity * 2))
        {
            return false;
        }
    }

    db->data[db->size] = ch;
    db->size++;
    db->data[db->size] = '\0';

    return true;
}

/**
 * @brief Appends str to the buffer's data
 *
 * @param db pointer to the buffer
 * @param str string to be appended
 * @return false if reallocation failed
 * @pre db is initialized
 * @pre str is a valid pointer to a null-terminated string
 */
bool dynamic_buffer_concat(dynamic_buffer_t *db, const char *str);

/**
 * @brief Compares the data in dynamic buffer with the string parameter
 *
 * @param db pointer to the buffer
 * @param str string to compare with
 * @return 0 if identical, negative number if db->data has smaller ascii value than str and a positive number if not
 */
int dynamic_buffer_strcmp(dynamic_buffer_t *db, const char *str);

/**
 * @brief Returns a null-terminated allocated copy of the buffer's current data
 *
 * @param db Pointer to the dynamic buffer
 * @return char* allocated copy of the buffer's data or NULL if copy failed
 */
char *dynamic_buffer_export(dynamic_buffer_t *db);

/**
 * @brief Sets the buffer's size to 0 while keeping the data array allocated
 *
 * @param db pointer to the buffer
 */
static inline void dynamic_buffer_reset(dynamic_buffer_t *db)
{
    db->data[0] = '\0';
    db->size    = 0;
}

/**
 * @brief Frees and uninitializes the dynamic buffer
 *
 * @param db pointer to the buffer
 */
void dynamic_buffer_free(dynamic_buffer_t *db);

/* ------------------------------------------------------------------ */

#endif
