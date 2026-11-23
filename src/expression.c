/**
 * @file expression.c
 * @author Jindřich Sedláček [xsedlaj00]
 * @brief File for expression analysis via PSA table and stack
 * @date 2026-11-10
 */

#include "expression.h"
#include "error.h"
#include "syntactic_analysis.h"
#include "util.h"

#define buffer_start_capacity 16

/**
 * @brief used after stack push in other than the initial functions beacause of &stack
 */
#define reallocation_error                                     \
    do                                                         \
    {                                                          \
        stack_free(stack);                                     \
        error_report(INTERNAL_ERROR, "reallocation failed\n"); \
        die(INTERNAL_ERROR);                                   \
    }                                                          \
    while (0)

/**
 * @brief start of analysis which would otherwise needed to be at multiple places
 */
#define start_expression_analysis                              \
    stack_t stack;                                             \
    if (!stack_init(&stack, buffer_start_capacity))            \
    {                                                          \
        /* Could be changed*/                                  \
        stack_free(&stack);                                    \
        error_report(INTERNAL_ERROR, "reallocation failed\n"); \
        die(INTERNAL_ERROR);                                   \
    }                                                          \
    stack_item_t bottom;                                       \
    bottom.type = EXP_OPERATOR;                                \
    if (!push_stack(&bottom, &stack))                          \
    {                                                          \
        stack_free(&stack);                                    \
        error_report(INTERNAL_ERROR, "reallocation failed\n"); \
        die(INTERNAL_ERROR);                                   \
    }
/*-----------------------------------------------------------------------*/

bool stack_init(stack_t *stack, size_t start_capacity)
{
    stack->stack = malloc(sizeof(stack_item_t) * start_capacity);
    if (stack->stack == NULL)
        return false;
    stack->top_index = -1;
    stack->capacity  = start_capacity;
    return true;
}

void stack_free(stack_t *stack)
{
    if (!stack || !stack->stack)
        return;
    for (int i = 0; i <= stack->top_index; i++)
    {
        if (stack->stack[i].type == NODE)
            ast_node_free(stack->stack[i].data.Node);
    }

    free(stack->stack);
    stack->capacity  = 0;
    stack->stack     = NULL;
    stack->top_index = -1;
}

bool push_stack(stack_item_t *Item, stack_t *stack)
{
    if (stack->top_index + 1 == stack->capacity)
    {
        stack_item_t *tmp;
        tmp = realloc(stack->stack, 2 * stack->capacity * sizeof(stack_item_t));
        if (tmp == NULL)
        {

            stack_free(stack);
            return false;
        }
        stack->stack    = tmp;
        stack->capacity = stack->capacity * 2;
    }

    stack->stack[stack->top_index + 1] = *Item;
    stack->top_index++;

    return true;
}

bool push_Lshift_stack(stack_item_t *Item, stack_t *stack)
{
    if (stack->top_index + 1 == stack->capacity)
    {
        stack_item_t *tmp;
        tmp = realloc(stack->stack, 2 * stack->capacity * sizeof(stack_item_t));
        if (tmp == NULL)
        {

            stack_free(stack);
            return false;
        }
        stack->stack    = tmp;
        stack->capacity = stack->capacity * 2;
    }

    /// FIND nearest operator, or Terminal
    int target_index = 0;
    for (int i = stack->top_index; i >= 0; i--)
    {
        if (stack->stack[i].type == EXP_OPERATOR)
        {
            target_index = i + 1;
            break;
        }
    }

    /// Move the Data
    for (int j = stack->top_index; j >= target_index; j--)
    {
        stack->stack[j + 1] = stack->stack[j];
    }

    stack->stack[target_index] = *Item;
    stack->top_index++;
    return true;
}

stack_item_t *get_top_terminal(stack_t *stack)
{
    if (stack->top_index == -1)
        return NULL;
    for (int i = stack->top_index; i >= 0; i--)
    {
        if (stack->stack[i].type == EXP_OPERATOR)
        {
            return &stack->stack[i];
        }
    }
    return NULL;
}

/*--------------------------STACK-END------------------------------------*/
/**
 * @brief PSA table of operators relationships
 */
const psa_rule_t psa_table[7][7] = {
    /*       || AND EQ REL ADD MUL $ */
    /* ||  */ {R, S, S, S, S, S, R},
    /* AND */ {R, R, S, S, S, S, R},
    /* ==  */ {R, R, R, S, S, S, R},
    /* <,  */ {R, R, R, R, S, S, R},
    /* +-  */ {R, R, R, R, R, S, R},
    /* /   */ {R, R, R, R, R, R, R},
    /* $   */ {S, S, S, S, S, S, A}};

/**
 * @return  index of concrete token according to its place in the PSA table
 * @param report lexer report.
 * @param token token to be evaluated
 */
static Prec_table_index_enum get_prec_table_index(scan_report_t *report, token_t *token)
{
    switch (token->type)
    {
    case TT_OPERATOR:
        if (token->value.op == OP_PLUS || token->value.op == OP_MINUS)
            return I_PLUS_MINUS;
        else if (token->value.op == OP_MUL || token->value.op == OP_DIV)
            return I_MUL_DIV;
        else
            return -1;

    case TT_BOOL_OPERATOR:
        if (token->value.bool_op == BOP_LT || token->value.bool_op == BOP_GT || token->value.bool_op == BOP_GTE ||
            token->value.bool_op == BOP_LTE)
            return I_COMP;
        else if (token->value.bool_op == BOP_EQ || token->value.bool_op == BOP_NE)
            return I_BOOL_COMP;
        else if (token->value.bool_op == BOP_OR)
            return I_OR;
        else if (token->value.bool_op == BOP_AND)
            return I_AND;
        else
            return -1;

    default:
        if (!is_standard_expression(token) || REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ) ||
            (!in_brackets && REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ)))
        {
            hanging_token = true;
            return I_DOLLAR;
        }
        else
        {
            /// FOR Identifs handling
            if (for_expression && token->type == TT_IDENTIFIER &&
                (dynamic_buffer_strcmp(&token->value.identifier, "to") == 0 ||
                 dynamic_buffer_strcmp(&token->value.identifier, "by") == 0 ||
                 dynamic_buffer_strcmp(&token->value.identifier, "until") == 0))
            {
                hanging_token = true;
                return I_DOLLAR;
            }
            return -1; // Maybe CHECK ME
        }
    }
}

/**
 * @brief when called merges nodes and operators into one bigger node
 * @param stack place where the nodes and operators ae stored.
 */
bool reduce_function(stack_t *stack)
{
    if (!(stack->top_index >= 4 && stack->stack[stack->top_index].type == NODE &&
          stack->stack[stack->top_index - 1].type == EXP_OPERATOR && stack->stack[stack->top_index - 2].type == NODE &&
          stack->stack[stack->top_index - 3].type == L_SHIFT))
        return false;

    /// NEW NOde creation
    node_AST_t *new_node        = ast_node_create(AST_BIN_OP);
    new_node->as.bin_op.op_type = stack->stack[stack->top_index - 1].data.token.type;

    // OPERATORS ASSIGNED
    if (new_node->as.bin_op.op_type == TT_BOOL_OPERATOR)
        new_node->as.bin_op.bool_op = stack->stack[stack->top_index - 1].data.token.value.bool_op;
    else
        new_node->as.bin_op.op = stack->stack[stack->top_index - 1].data.token.value.op;

    // NODES ASSIGNED
    new_node->as.bin_op.right = stack->stack[stack->top_index].data.Node;
    new_node->as.bin_op.left  = stack->stack[stack->top_index - 2].data.Node;

    stack->top_index -= 4;
    stack_item_t new_item;
    new_item.type      = NODE;
    new_item.data.Node = new_node;
    if (!push_stack(&new_item, stack))
    {
        stack_free(stack);
        error_report(INTERNAL_ERROR, "reallocation failed\n");
        die(INTERNAL_ERROR);
    }
    return true;
}

/**
 * @brief Function for placing tokens in the stack and for deciding which action should now take place
 * @param stack place where the nodes and operators ae stored.
 * @param token token to be evaluated
 * @param report lexer report.
 * @param expecting_atom Whether to call atom function for a node or whether a operator is expected
 */
node_AST_t *psa_loop(stack_t *stack, scan_report_t *report, token_t *token, bool expecting_atom)
{
    while (true)
    {
        if (expecting_atom)
        {
            stack_item_t node_item;
            node_item.type      = NODE;
            node_item.data.Node = atom(report, token);
            if (!push_stack(&node_item, stack))
            {
                reallocation_error;
            }

            expecting_atom = false;
        }
        else
        {
            all_allowed(report, token);

            ///@brief Incoming token is a column in the table
            int column;

            /// HANDLING OF NEWLINES AND HOW DO I CHECK THAT I READ newline CHECK ME A LOT
            if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ) ||
                REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
            {
                if (in_brackets)
                {
                    if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
                    {
                        syntax_error("semicolon inside of brackets");
                        die(SYNTAX_ERROR);
                    }

                    // Zde je NEWLINE a jsme v závorkách.
                    // token pokračuje na dalším řádku, výraz NEKONČÍ!
                    column = get_prec_table_index(report, token);

                    // NESMÍME nastavit hanging_token a nesmíme jít na I_DOLLAR,
                    // takže blok opustíme.
                }
                else
                {
                    // Nejsme v závorkách, odřádkování nebo středník UKONČUJE VÝRAZ
                    hanging_token = true;
                    column        = I_DOLLAR;
                }
            }
            else
            {
                // Nebylo odřádkování ani středník, běžný průchod
                column = get_prec_table_index(report, token);
            }

            if (column == -1)
            {
                syntax_error("Invalid expression");
                stack_free(stack);
                die(SYNTAX_ERROR);
            }

            int row;

            /// HANDLING THE Hanging token issue by checking, that top terminal is not bottom
            stack_item_t *top_term = get_top_terminal(stack);
            if (top_term == &stack->stack[0])
                row = I_DOLLAR;
            else
                row = get_prec_table_index(report, &top_term->data.token);
            psa_rule_t rule = psa_table[row][column];

            switch (rule)
            {
            case S:
                stack_item_t shift;
                shift.type = L_SHIFT;
                if (!push_Lshift_stack(&shift, stack))
                {
                    reallocation_error;
                }

                stack_item_t op_item;
                op_item.type       = EXP_OPERATOR;
                op_item.data.token = *token;
                if (!push_stack(&op_item, stack))
                {
                    reallocation_error;
                }

                expecting_atom = true;
                break;

            /// HAPPY END
            case A:
                if (!(stack->top_index == 1 && stack->stack[1].type == NODE))
                {
                    // soME ERROR.
                    stack_free(stack);
                    syntax_error("I DIED in expression and dont know why.");
                    die(SYNTAX_ERROR);
                }
                else
                {
                    /// Return the node
                    node_AST_t *result        = stack->stack[1].data.Node;
                    stack->stack[1].data.Node = NULL;
                    stack_free(stack);

                    return result;
                }
                break;

            case R:
                if (!reduce_function(stack))
                {
                    syntax_error("Invalid expression syntax");
                    stack_free(stack);
                    die(SYNTAX_ERROR);
                }
                expecting_atom = false;
                hanging_token  = true;
                break;
            }
        }
    }
}

node_AST_t *PSA_no_identif(scan_report_t *report, token_t *token)
{
    bool expecting_atom = true;
    start_expression_analysis

        return psa_loop(&stack, report, token, expecting_atom);
}

node_AST_t *PSA_rest_first_is_operand(scan_report_t *report, token_t *token, node_AST_t *node)
{
    // no semicolon here
    start_expression_analysis
        // Because i expect operator
        bool expecting_atom = false;

    stack_item_t start;
    start.type      = NODE;
    start.data.Node = node;
    if (!push_stack(&start, &stack))
    {
        stack_free(&stack);
        error_report(INTERNAL_ERROR, "reallocation failed\n");
        die(INTERNAL_ERROR);
    }

    return psa_loop(&stack, report, token, expecting_atom);
}

node_AST_t *std_expr_PSA(scan_report_t *report, token_t *token)
{
    // IT is basically the same;
    hanging_token = true;
    node_AST_t *node;
    node = PSA_no_identif(report, token);

    if (!for_expression)
        MATCH_OPT(node);

    return node;
}
