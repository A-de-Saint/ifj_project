/**
 * @file semantic_analysis.h
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Header file for semantic analysis
 * @date 2026-10-07
 */

#ifndef IFJ26_SEMANTIC_ANALYSIS_H
#define IFJ26_SEMANTIC_ANALYSIS_H

#include "ast.h"
#include <stdbool.h>

/**
 * @brief Performs semantic analysis on an AST
 *
 * @param ast_head AST's PROGRAM head
 * @return int 0 if all checks passed, otherwise the equivalent value of given error_code_t
 */
int semantic_analysis(node_AST_t *ast_head);

#endif
