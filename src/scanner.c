/**
 * @file scanner.c
 * @author Jan Chládek [xchladj00]
 * @brief File with definitions of functions of the scanner
 * @date 2026-11-14
 */

#include "scanner.h"
#include <stdlib.h>

void token_destructor(token_t *token)
{
    if (token == NULL)
    {
        return;
    }

    if (token->type == TT_IDENTIFIER)
    {
        free(token->value.identifier);
        token->value.identifier = NULL;
    }
    else if (token->type == TT_LITERAL && token->value.literal.lit_type == LT_STRING)
    {
        free(token->value.literal.string_val);
        token->value.literal.string_val = NULL;
    }
    else if (token->type == TT_IPS_STRING_LITERAL)
    {
        free(token->value.interps_str_lit);
        token->value.interps_str_lit = NULL;
    }
}

bool scanner_start(FILE *source)
{
    (void)source;
    // TODO
    return false;
}

scan_report_t get_token(token_t *token, scan_options_t options)
{
    // TODO
    (void)token;
    (void)options;
    return REPORT_EMPTY;
}

void scanner_end()
{
    // TODO
}