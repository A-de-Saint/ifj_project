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

bool semantic_analysis(node_AST_t *ast_head);

#endif
