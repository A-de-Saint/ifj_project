/**
 * @file scanner.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Header for the scanner module
 * @date 2026-10-06
 */

#ifndef IFJ26_SCANNER_H
#define IFJ26_SCANNER_H

#include "tokens.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdio.h>

/* -----------------------SCAN_REPORT MACROS------------------------- */

/**
 * @brief Type of scan report - custom bitarray
 */
typedef unsigned char scan_report_t;

#define REPORT_EMPTY          ((scan_options_t)0)  /// scan_options_t with no flags    (00000000) [is NOT OK]
#define REPORT_OK             ((scan_report_t)0x1) /// flag that scanning was OK       (00000001)
#define REPORT_NEWLINE_READ   ((scan_report_t)0x2) /// flag that newline was read      (00000010)
#define REPORT_SEMICOLON_READ ((scan_report_t)0x4) /// flag that semicolon was read    (00000100)
#define REPORT_ALLOC_FAIL     ((scan_report_t)0x8) /// flag that allocation failed     (00001000)
#define REPORT_LEXICAL_ERROR  ((scan_report_t)0x10)/// flag that lexical error occured (00010000)

/// macro returning true if scan_report contains the REPORT_OK flag
#define REPORT_IS_OK(scan_report) (((scan_report) & REPORT_OK) != 0)

/// macro returning true if scan_report contains report_flag; report flag shoul be one of the flag defining macros
#define REPORT_CONTAINS_FLAG(scan_report, report_flag) (((scan_report) & (report_flag)) != 0)

/// macro returning scan_report_t with removed report_flag
#define REPORT_REMOVE_FLAG(scan_report, report_flag) (scan_report_t)(((scan_report) & (~(report_flag))))

/* ------------------------------------------------------------------ */

/* -----------------------SCAN_OPTIONS MACROS------------------------ */

/**
 * @brief Type of scan options - custom bitarray
 */
typedef unsigned char scan_options_t;

#define OPT_NEWLINE_REQUIRED    ((scan_options_t)0x1)  /// flag that newline is required       (00000001)
#define OPT_NEWLINE_ALLOWED     ((scan_options_t)0x4)  /// flag that newline is allowed        (00000100)
#define OPT_NEWLINE_FORBIDDEN   ((scan_options_t)0x8)  /// flag that newline is forbidden      (00001000)
#define OPT_SEMICOLON_ALLOWED   ((scan_options_t)0x2)  /// flag that semicolon is allowed      (00000010)
#define OPT_SEMICOLON_FORBIDDEN ((scan_options_t)0x10) /// flag that semicolon is forbidden    (00010000)
#define OPT_EITHER_REQUIRED     ((scan_options_t)0x20) /// flag that either is required        (00100000)

/// macro returning scan_options_t with both newline and semicolon allowed
#define OPT_ALL_ALLOWED ((scan_options_t)(OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_ALLOWED))

/// macro returning scan_options_t with both newline and semicolon forbidden
#define OPT_ALL_FORBIDDEN ((scan_options_t)(OPT_NEWLINE_FORBIDDEN | OPT_SEMICOLON_FORBIDDEN))

/// macro returning true if scan_options contains flag that newline is required
#define OPTIONS_NEWLINE_IS_REQUIRED(scan_options) (((scan_options) & (OPT_NEWLINE_REQUIRED)) != 0)
#define OPTIONS_NEWLINE_IS_REQUIRED(scan_options) (((scan_options) & (OPT_NEWLINE_REQUIRED)) != 0)

/// macro returning true if scan_options contains flag that either newline or semicolon is required
#define OPTIONS_EITHER_IS_REQUIRED(scan_options) (((scan_options) & (OPT_EITHER_REQUIRED)) != 0)
#define OPTIONS_EITHER_IS_REQUIRED(scan_options) (((scan_options) & (OPT_EITHER_REQUIRED)) != 0)

/// macro returning true if scan_options contains options_flag; scan flag should be one of the flag defining macros
#define OPTIONS_CONTAINS_FLAG(scan_options, options_flag) (((scan_options) & (options_flag)) != 0)

/// macro returning scan_options without options_flag
#define OPTIONS_REMOVE_FLAG(scan_options, options_flag) (scan_options_t)(((scan_options) & (~(options_flag))))

/* ------------------------------------------------------------------ */

/**
 * @brief Allocates and initializes needed global structures for scanner
 *
 * @param source source from which the scanner reads characters
 * @param source source from which the scanner reads characters
 * @return true if successful
 * @return false if allocation failed
 */
bool scanner_start(FILE *source);
bool scanner_start(FILE *source);

scan_report_t get_token(token_t *token, scan_options_t options);

/**
 * @brief Frees all scanner's globally allocated resources
 */
void scanner_end(void);
void scanner_end(void);

#endif
