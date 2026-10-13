/**
 * @file error.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Error handling interface file
 * @date 2026-10-07
 */

#ifndef IFJ26_ERROR_H
#define IFJ26_ERROR_H

#include <stdarg.h> //for error_report's arguments
#include <stdio.h>
#include <stdlib.h>

// definition of the program's name
// TODO maybe could be defined in main or somewhere
#define PROGRAM_NAME_STRING "ifj26_compiler"

/* -----------------------LINE INFO---------------------------------- */

/**
 * @brief Number of line that is currently being read
 * 
 * @note Should be defined in scanner.c
 */
extern unsigned current_line;

/**
 * @brief Number of column that is currently being read
 * 
 * @note Should be defined in scanner.c
 */
extern unsigned current_column;

/* ------------------------------------------------------------------ */

/* -----------------------ERROR CODES-------------------------------- */

/**
 * @brief Enum of error codes
 */
typedef enum {
    /// lexical error
    LEXICAL_ERROR = 1,

    /// syntactic error
    SYNTAX_ERROR = 2,

    /// usage of undefined function, variable or type or missing "@main"
    SEMANTIC_ERROR_UNDEFINED_USAGE = 3,

    /// invalid redefinition of a function, variable or type
    SEMANTIC_ERROR_INVALID_REDEFINITION = 4,

    /// invalid number or types of arguments when calling a function, invalid "@main" parameters
    SEMANTIC_ERROR_INVALID_PARAMETERS = 5,

    /// incompatible types in an expression, assignment, initialization, return value or control
    SEMANTIC_ERROR_INVALID_DATATYPE = 6,

    /// attempt to write into a "val" variable or a formal function parameter
    SEMANTIC_ERROR_INVALID_WRITE = 7,

    /// other semantic errors
    SEMANTIC_ERROR_OTHER = 10,

    /// internal error (allocation failure)
    INTERNAL_ERROR = 99
} error_code_t;

/* ------------------------------------------------------------------ */

/* -----------------------ERROR REPORT------------------------------- */

/**
 * @brief Reports an error in this format: "ifj26_compiler: [error type] error: [custom message]"
 *
 * if format == NULL, leaves out the ": [custom message]" part
 *
 * Does NOT exit the program (should be exited externally)
 *
 * @note This function is partially based on a function written by ME [xhrncia00] in a project in the IJC course
 * Original: https://github.com/A-de-Saint/IJC_DU_1/blob/main/error.c
 *
 * @param error_code code of the encountered error
 * @param format custom message to add to the error report in the standard C string format
 * @param ... optional arguments for format
 */
static void error_report(error_code_t error_code, const char *format, ...)
{
    // get arguments into the list only if there is any custom message
    va_list args;
    if (format != NULL)
        va_start(args, format);

    // print which program is reporting the error
    fprintf(stderr, PROGRAM_NAME_STRING ": ");

    // print the type of the error
    switch (error_code)
    {
    case LEXICAL_ERROR:
        fprintf(stderr, "Line %u Col %u: lexical error", current_line, current_column);
        break;

    case SYNTAX_ERROR:
        fprintf(stderr, "syntax error");
        break;

    // for all semantic errors print the same message
    [[fallthrough]] case SEMANTIC_ERROR_UNDEFINED_USAGE:
    [[fallthrough]] case SEMANTIC_ERROR_INVALID_REDEFINITION:
    [[fallthrough]] case SEMANTIC_ERROR_INVALID_PARAMETERS:
    [[fallthrough]] case SEMANTIC_ERROR_INVALID_DATATYPE:
    [[fallthrough]] case SEMANTIC_ERROR_INVALID_WRITE:
    case SEMANTIC_ERROR_OTHER:
        fprintf(stderr, "semantic error");
        break;

    case INTERNAL_ERROR:
        fprintf(stderr, "internal error");
    }

    // if there are arguments to come, format the report and report the custom message
    if (format != NULL)
    {
        fprintf(stderr, ": ");
        vfprintf(stderr, format, args);
    }
    fputc('\n', stderr);

    if (format != NULL)
        va_end(args);
}

/* ------------------------------------------------------------------ */

#endif
