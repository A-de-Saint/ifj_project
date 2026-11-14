/**
 * @file scanner.c
 * @author Jan Chládek [xchladj00]
 * @brief File with definitions of functions of the scanner
 * @date 2026-11-14
 */

#include "scanner.h"
#include <stdlib.h>

/* -----------------------LINE INFO DEFINITIONS---------------------- */

unsigned current_line = 1;
unsigned current_column = 0;

/* ------------------------------------------------------------------ */

/* ----------------------------RING BUFFER--------------------------- */

#define RING_BUFFER_CAPACITY 8

/**
 * @brief Circular buffer used for looking at characters without consuming them
 */
typedef struct {
    int data[RING_BUFFER_CAPACITY]; /// Buffer for characters
    size_t head;                    /// Index of the next character to be read
    size_t count;                   /// Current count of buffered characters
    FILE *source;                   /// Source input
    bool eof_reached;               /// Flag indicating whether EOF was hit on source
} ring_buffer_t;

static ring_buffer_t ring_buffer;

/**
 * @brief Initializes the ring buffer with the given input source
 *
 * @param source Source input stream
 */
static void ring_buffer_init(FILE *source)
{
    ring_buffer.head = 0;
    ring_buffer.count = 0;          // Number of characters loaded
    ring_buffer.source = source;
    ring_buffer.eof_reached = (source == NULL);
}

/**
 * @brief Peeks at a character with a given offset without consuming it
 *
 * @param offset offset from current position (peek(0) is current character)
 * @return int ASCII character - or EOF at the file end or when the offset is out of range
 */
static int peek(size_t offset)
{
    if (offset >= RING_BUFFER_CAPACITY || ring_buffer.source == NULL)
    {
        return EOF;
    }

    // Reads characters from the source until we reach the requested offset
    while (ring_buffer.count <= offset && !ring_buffer.eof_reached)
    {
        int character = fgetc(ring_buffer.source);
        if (character == EOF)
        {
            ring_buffer.eof_reached = true;
            break;
        }

        size_t write_index = (ring_buffer.head + ring_buffer.count) % RING_BUFFER_CAPACITY;
        ring_buffer.data[write_index] = character;
        ring_buffer.count++;
    }

    // We have enough read characters already
    if (offset < ring_buffer.count)
    {
        size_t read_index = (ring_buffer.head + offset) % RING_BUFFER_CAPACITY;
        return ring_buffer.data[read_index];
    }

    // Otherwise
    return EOF;
}

/**
 * @brief Consumes and returns the current character, advancing the position
 *
 * Also updates current_line and current_column counters. (used when reporting errors)
 *
 * @return int ASCII character consumed, or EOF if no more characters are available
 */
static int consume(void)
{
    int character = peek(0);
    if (character == EOF)
    {
        return EOF;
    }

    // Update ring buffer
    ring_buffer.head = (ring_buffer.head + 1) % RING_BUFFER_CAPACITY;
    ring_buffer.count--;

    // Update position in file
    if (character == '\n')
    {
        current_line++;
        current_column = 0;
    }
    else
    {
        current_column++;
    }

    return character;
}

/* ------------------------------------------------------------------ */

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
    if (source == NULL)
    {
        return false;
    }

    current_line = 1;
    current_column = 0;
    ring_buffer_init(source);

    // TBD - Temporary solution for compilability
    (void)&peek;
    (void)&consume;

    return true;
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