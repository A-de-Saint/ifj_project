/**
 * @file expression.c
 * @author Jindřich Sedláček [xsedlaj00]
 * @brief File for expression analysis via PSA table and stack
 * @date 2026-11-10
 */

#include "expression.h"
#include "syntactic_analysis.h"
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
 * @brief Function converts symbol to precedence table index.
 * @param symbol Symbol to be converted.
 * @return Returns precedence table index.
 */
static Prec_table_index_enum get_prec_table_index(token_t *Token)
{
	switch (Token->type)
	{
	case TT_OPERATOR:
        if (Token->value.op==OP_PLUS || Token->value.op==OP_MINUS)
		    return I_PLUS_MINUS;
        else
		    return I_MUL_DIV;

	
	case TT_BOOL_OPERATOR:
        if (Token->value.bool_op==BOP_LT || Token->value.bool_op== BOP_GT || Token->value.bool_op== BOP_GTE || Token->value.bool_op== BOP_LTE)
		    return I_COMP;
        else if (Token->value.bool_op==BOP_EQ || Token->value.bool_op==BOP_NE)
            return I_BOOL_COMP;
        else if (Token->value.bool_op==BOP_OR)
            return I_OR;
        else 
            return I_AND;
    
	default:
        if (!is_standard_expression(Token))
        {
            hanging_token=true;
            return I_DOLLAR;
        }
        else 
            return -1;//Maybe CHECK ME
    }
}

bool check_function(stack_t *stack)
{
    if (stack->top_index>=4 && stack->stack[stack->top_index].type==NODE && stack->stack[stack->top_index-1].type==EXP_OPERATOR
        && stack->stack[stack->top_index-2].type==NODE && stack->stack[stack->top_index-3].type==L_SHIFT)
        return false;
    /// NEW NOde creation FIX ME

    stack->top_index-=4;
    stack_item_t new_item;
    new_item.type=NODE;
    new_item.data.Node=NULL;
    push_stack(&new_item,stack);
    return true;
}

void PSA_no_identif(scan_report_t *report, token_t *Token)
{
    bool expecting_atom = true;
    stack_t stack;
    //Why 16
    stack_init(&stack,16);
    //FIX ME, hanging Token issue possible.
    stack_item_t * bottom;
    push_stack(bottom,&stack);
    
}

