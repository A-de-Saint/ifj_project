/**
 * @file expression.h
 * @author Jindřich Sedláček [xsedlaj00]
 * @brief Header file for expression analysis via PSA table and stack
 * @date 2026-11-10
 */

#ifndef IFJ26_EXPR_H
#define IFJ26_EXPR_H
#include "ast.h"
#include "scanner.h"
#include "tokens.h"
#include <stdlib.h>

/**
 * @brief Expression with all possible begginings
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *std_expr_PSA(scan_report_t *report, token_t *Token);

/**
 * @brief Expresion with Node 1 already on a stack expecting operand
 * @attention I might need to receive node
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param node first member of Psa table
 */
node_AST_t *PSA_rest_first_is_operand(scan_report_t *report, token_t *Token, node_AST_t *node);

/**
 * @brief Expresion when first item is not identif
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *PSA_no_identif(scan_report_t *report, token_t *Token);


typedef enum {
    S, // Shift (<)
    R, // Reduce (>)
    A  // Accept
} psa_rule_t;

/**
 * @enum Indexes for precedence table.
 */
typedef enum {
    I_OR,         /// 0 ||
    I_AND,        /// 1 &&
    I_BOOL_COMP,  /// 2 !=
    I_COMP,       /// 3 <,>
    I_PLUS_MINUS, /// 4 +-
    I_MUL_DIV,    /// 5 */
    I_DOLLAR      /// 6 $
} Prec_table_index_enum;

/*-----------------------------STACK----------------------------------*/

typedef enum {
    NODE = 0,
    EXP_OPERATOR,
    L_SHIFT

} expression_inside_t;

typedef union {
    token_t Token;
    node_AST_t *Node;

} data_for_expression_t;

typedef struct {
    expression_inside_t type;
    data_for_expression_t data;
} stack_item_t;

typedef struct {
    stack_item_t *stack;
    int capacity;
    int top_index;
} stack_t;

bool stack_init(stack_t *stack, size_t start_capacity);

void stack_free(stack_t *stack);

bool push_stack(stack_item_t *Item, stack_t *stack);

bool push_Lshift_stack(stack_item_t *Item, stack_t *stack);

stack_item_t *get_top_terminal(stack_t *stack);

#endif