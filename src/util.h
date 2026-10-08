/**
 * @file util.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Header for utilities needed for this program
 * @date 2026-10-07
 */

#ifndef IFJ26_UTIL_H
#define IFJ26_UTIL_H

#include <stdbool.h>
#include <stdio.h>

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
 * @brief Adds a single character to the dynamic buffer
 *
 * @param db pointer to the buffer
 * @param ch character to be added
 * @return false if reallocation failed
 * @pre db is initialized
 *
 * @todo make this static inline and define it right here
 */
bool dynamic_buffer_putchar(dynamic_buffer_t *db, char ch);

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
 * @brief Returns a null-terminated allocated copy of the buffer's current data
 *
 * @param db Pointer to the dynamic buffer
 * @return char* allocated copy of the buffer's data
 */
char *dynamic_buffer_export(dynamic_buffer_t *db);

/**
 * @brief Sets the buffer's size to 0 while keeping the data array allocated
 *
 * @param db pointer to the buffer
 *
 * @todo make this static inline and define right here
 */
void dynamic_buffer_reset(dynamic_buffer_t *db);

/**
 * @brief Frees and uninitializes the dynamic buffer
 *
 * @param db pointer to the buffer
 */
void dynamic_buffer_free(dynamic_buffer_t *db);

/* ------------------------------------------------------------------ */

#endif
