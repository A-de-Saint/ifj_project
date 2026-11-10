/**
 * @file expression.c
 * @author Jindřich Sedláček [xsedlaj00]
 * @brief File for expression analysis via PSA table and stack
 * @date 2026-11-10
 */

#include <expression.h>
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

/*------------------------------------------STACK
 * END------------------------------------------------------------------*/

stack_item_t *get_top_terminal(stack_t *stack)
{
    if (stack->top_index == -1)
        return NULL;
    for (int i = stack->top_index; i <= 0; i--)
    {
        if (stack->stack[i].type == EXP_OPERATOR)
        {
            return &stack->stack[i];
        }
    }
    return NULL;
}
