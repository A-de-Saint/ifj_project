/**
 * @file syntactic_analysis.h
 * @author TBD
 * @brief Header file for syntactic analysis
 * @date 2026-10-07
 */

#ifndef IFJ26_SYNTACTIC_ANALYSIS_H
#define IFJ26_SYNTACTIC_ANALYSIS_H
#include "ast.h"
#include "error.h"
#include "scanner.h"
#include "tokens.h"
#include <stdbool.h>

#define syntax_error(message) error_report(SYNTAX_ERROR, message "\n")

/// I am left with a read token when no Match.
#define MATCH_OPT(expr_node)                                              \
    do                                                                    \
    {                                                                     \
        All_Allowed(report, Token);                                       \
        if (Token->type == TT_KEYWORD && Token->value.keyword == K_MATCH) \
        {                                                                 \
            if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ) ||   \
                REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))       \
            {                                                             \
                syntax_error("Semicolon not allowed before match");       \
                DIE(SYNTAX_ERROR);                                        \
            }                                                             \
            expr_node = match(report, Token, expr_node);                  \
        }                                                                 \
        else                                                              \
        {                                                                 \
            hanging_token = true;                                         \
        }                                                                 \
    }                                                                     \
    while (0)

/**
 * @brief Main function of this modul. Handles scanner. Its combination of LL1 and PSA.
 * @param source usually stdin
 * @return AST
 */
node_AST_t *Analysis(FILE *source);

/**
 * @brief TOKENS inside expression.
 * @param Token A variable to store current token
 * @return true if matches
 */
bool is_standard_expression(token_t *Token);

///  CHECK ME
/**
 * @brief whether to call for next token or not
 */
extern bool hanging_token;

/**
 * @brief whether i am inside of brackets or not
 */
extern bool in_brackets;

/**
 * @brief to know when to check identifier for, To or until or other things
 */
extern bool for_expression;

/**
 * @brief represents match structure
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param tested_expr Node that stores the expression that is evaluated by match
 */
node_AST_t *match(scan_report_t *report, token_t *Token, node_AST_t *tested_expr);

/**
 * @brief Creates nodes for expression.
 * @param Token A structure to store current token
 * @param report A variable to store scan reports
 */
node_AST_t *atom(scan_report_t *report, token_t *Token);

/**
 * @brief Get token with flag SEMICOLON_FORBIDDEN
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void NoSemicolon(scan_report_t *report, token_t *Token);

/**
 * @brief Get_token with all flags allowed
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void All_Allowed(scan_report_t *report, token_t *Token);

/**
 * @brief Get_token with all flags forbidden
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Nothing_Allowed(scan_report_t *report, token_t *Token);

/**
 * @brief Functions thats frees all resources and quits the analysis completely.
 */
void DIE(error_code_t A);

#endif
