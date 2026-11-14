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

/* ---------------------------INDENT STACK--------------------------- */

#define INDENT_STACK_INITIAL_CAPACITY 8

/**
 * @brief Dynamic stack used for storing indentation values (spaces)
 */
typedef struct {
    unsigned *data;  /// Dynamically allocated array of indentation values
    size_t size;     /// Current total of items stored
    size_t capacity; /// Allocated capacity of the array
} indent_stack_t;

static indent_stack_t indent_stack;

/**
 * @brief Initializes the indentation stack with a base indentation of 0
 *
 * @param stack Pointer to the indentation stack to initialize
 * @return true Initialization successful
 * @return false Memory allocation failed
 */
static bool indent_stack_init(indent_stack_t *stack)
{
    stack->data = malloc(sizeof(unsigned) * INDENT_STACK_INITIAL_CAPACITY);
    if (stack->data == NULL)
    {
        return false;
    }

    stack->capacity = INDENT_STACK_INITIAL_CAPACITY;
    stack->data[0] = 0; // Base indentation level is always zero
    stack->size = 1;

    return true;
}

/**
 * @brief Pushes a new indentation level into the stack
 *
 * Automatically reallocates the array if capacity is reached.
 *
 * @param stack Pointer to the indentation stack
 * @param spaces_count Number of spaces on the new line - indentation level
 * @return true Pushed successfully
 * @return false Reallocation failed
 */
static bool indent_stack_push(indent_stack_t *stack, unsigned spaces_count)
{
    if (stack->size >= stack->capacity)
    {
        size_t new_capacity = stack->capacity * 2;
        unsigned *new_data = realloc(stack->data, sizeof(unsigned) * new_capacity);
        if (new_data == NULL)
        {
            return false;
        }

        stack->data = new_data;
        stack->capacity = new_capacity;
    }

    stack->data[stack->size] = spaces_count;
    stack->size++;
    return true;
}

/**
 * @brief Pops and returns the top indentation level from the stack
 *
 * If the stack is empty - returns 0
 *
 * @param stack Pointer to the indentation stack
 * @return unsigned The popped indentation space count
 */
static unsigned indent_stack_pop(indent_stack_t *stack)
{
    if (stack->size == 0)
    {
        return 0;
    }

    stack->size--;
    return stack->data[stack->size];
}

/**
 * @brief Returns the top indentation level without removing it
 *
 * If the stack is empty - returns 0
 *
 * @param stack Pointer to the indentation stack
 * @return unsigned Current top indentation space count
 */
static unsigned indent_stack_top(const indent_stack_t *stack)
{
    if (stack->size == 0)
    {
        return 0;
    }

    return stack->data[stack->size - 1];
}

/**
 * @brief Frees dynamically allocated memory of the indentation stack
 *
 * @param stack Pointer to the indentation stack
 */
static void indent_stack_free(indent_stack_t *stack)
{
    free(stack->data);
    stack->data = NULL;
    stack->size = 0;
    stack->capacity = 0;
}

/* ------------------------------------------------------------------ */

/* ----------------------------MODE STACK---------------------------- */

#define MODE_STACK_INITIAL_CAPACITY 8

/**
 * @brief Enum of scanner modes for strings and interpolated strings
 */
typedef enum {
    SCANNER_MODE_DEFAULT = 0,    /// Default mode
    SCANNER_MODE_IN_STRING,      /// Inside single-line regular string "..."
    SCANNER_MODE_IN_MULTILINE,   /// Inside multiline regular string """..."""
    SCANNER_MODE_IN_S_STRING,    /// Inside single-line interpolated string s"..."
    SCANNER_MODE_IN_S_MULTILINE  /// Inside multiline interpolated string s"""..."""
} scanner_mode_t;

/**
 * @brief Structure representing one entry in the scanner mode stack
 */
typedef struct {
    scanner_mode_t mode; /// Mode of the scanner
    int bracket_counter; /// Number of opened brackets () for this mode
} mode_entry_t;

/**
 * @brief Dynamic stack used for tracking scanner modes and bracket counters
 */
typedef struct {
    mode_entry_t *data; /// Dynamically allocated array of mode entries
    size_t size;        /// Current number of elements
    size_t capacity;    /// Max capacity of the array
} mode_stack_t;

static mode_stack_t mode_stack;

/**
 * @brief Initializes the mode stack with a default mode entry (SCANNER_MODE_DEFAULT, bracket_counter 0)
 *
 * @param stack Pointer to the mode stack to initialize
 * @return true Initialization successful
 * @return false Memory allocation failed
 */
static bool mode_stack_init(mode_stack_t *stack)
{
    stack->data = malloc(sizeof(mode_entry_t) * MODE_STACK_INITIAL_CAPACITY);
    if (stack->data == NULL)
    {
        return false;
    }

    stack->capacity = MODE_STACK_INITIAL_CAPACITY;
    stack->data[0].mode = SCANNER_MODE_DEFAULT;
    stack->data[0].bracket_counter = 0;
    stack->size = 1;

    return true;
}

/**
 * @brief Pushes a new mode entry into the stack
 *
 * Automatically reallocates the array if max capacity is reached
 *
 * @param stack Pointer to the mode stack
 * @param mode The new scanner mode
 * @param bracket_counter Initial bracket counter value for this mode
 * @return true Pushed successfully
 * @return false Reallocation failed
 */
static bool mode_stack_push(mode_stack_t *stack, const scanner_mode_t mode, const int bracket_counter)
{
    if (stack->size >= stack->capacity)
    {
        const size_t new_capacity = stack->capacity * 2;
        mode_entry_t *new_data = realloc(stack->data, sizeof(mode_entry_t) * new_capacity);
        if (new_data == NULL)
        {
            return false;
        }

        stack->data = new_data;
        stack->capacity = new_capacity;
    }

    stack->data[stack->size].mode = mode;
    stack->data[stack->size].bracket_counter = bracket_counter;
    stack->size++;
    return true;
}

/**
 * @brief Pops the top mode entry from the stack
 *
 * Cannot pop the base default mode (at least one entry remains)
 *
 * @param stack Pointer to the mode stack
 * @param popped_entry Optional pointer to store the popped entry (can be NULL)
 * @return true Entry was popped successfully
 * @return false Only the base mode remains or stack is invalid
 */
static bool mode_stack_pop(mode_stack_t *stack, mode_entry_t *popped_entry)
{
    if (stack->size <= 1)
    {
        return false;
    }

    stack->size--;
    if (popped_entry != NULL)
    {
        *popped_entry = stack->data[stack->size];
    }
    return true;
}

/**
 * @brief Returns a pointer to the top mode entry on the stack
 *
 * @param stack Pointer to the mode stack
 * @return mode_entry_t* Pointer to the top entry, or NULL if empty
 */
static mode_entry_t *mode_stack_top(const mode_stack_t *stack)
{
    if (stack->size == 0)
    {
        return NULL;
    }

    return &stack->data[stack->size - 1];
}

/**
 * @brief Helper function to get the current active mode
 *
 * @param stack Pointer to the mode stack
 * @return scanner_mode_t Current active mode
 */
static scanner_mode_t mode_stack_get_current_mode(const mode_stack_t *stack)
{
    if (stack->size == 0)
    {
        return SCANNER_MODE_DEFAULT;
    }

    return stack->data[stack->size - 1].mode;
}

/**
 * @brief Helper function to get the current bracket counter
 *
 * @param stack Pointer to the mode stack
 * @return int Current bracket counter
 */
static int mode_stack_get_bracket_counter(const mode_stack_t *stack)
{
    if (stack->size == 0)
    {
        return 0;
    }

    return stack->data[stack->size - 1].bracket_counter;
}

/**
 * @brief Frees dynamically allocated memory of the mode stack
 *
 * @param stack Pointer to the mode stack
 */
static void mode_stack_free(mode_stack_t *stack)
{
    free(stack->data);
    stack->data = NULL;
    stack->size = 0;
    stack->capacity = 0;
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

/* ------------------------------------------------------------------ */

bool scanner_start(FILE *source)
{
    if (source == NULL)
    {
        return false;
    }

    current_line = 1;
    current_column = 0;
    ring_buffer_init(source);

    if (!indent_stack_init(&indent_stack))
    {
        return false;
    }

    if (!mode_stack_init(&mode_stack))
    {
        indent_stack_free(&indent_stack);
        return false;
    }

    // TBD - Temporary solution for compilability
    (void)&peek;
    (void)&consume;
    (void)&indent_stack_push;
    (void)&indent_stack_pop;
    (void)&indent_stack_top;
    (void)&mode_stack_push;
    (void)&mode_stack_pop;
    (void)&mode_stack_top;
    (void)&mode_stack_get_current_mode;
    (void)&mode_stack_get_bracket_counter;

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
    indent_stack_free(&indent_stack);
    mode_stack_free(&mode_stack);
}