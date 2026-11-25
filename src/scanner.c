/**
 * @file scanner.c
 * @author Jan Chládek [xchladj00]
 * @author Jan Chládek [xchladj00]
 * @brief File with definitions of functions of the scanner
 * @date 2026-11-14
 * @date 2026-11-14
 */

#include "scanner.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

/* -----------------------LINE INFO DEFINITIONS---------------------- */

unsigned current_line   = 1;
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
    ring_buffer.head        = 0;
    ring_buffer.count       = 0; // Number of characters loaded
    ring_buffer.source      = source;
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

        size_t write_index            = (ring_buffer.head + ring_buffer.count) % RING_BUFFER_CAPACITY;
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
    stack->data[0]  = 0; // Base indentation level is always zero
    stack->size     = 1;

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
        unsigned *new_data  = realloc(stack->data, sizeof(unsigned) * new_capacity);
        if (new_data == NULL)
        {
            return false;
        }

        stack->data     = new_data;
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
    stack->data     = NULL;
    stack->size     = 0;
    stack->capacity = 0;
}

/* ------------------------------------------------------------------ */

/* ----------------------------MODE STACK---------------------------- */

#define MODE_STACK_INITIAL_CAPACITY 8

/**
 * @brief Enum of scanner modes for interpolated strings
 */
typedef enum {
    SCANNER_MODE_DEFAULT = 0,   /// Default mode
    SCANNER_MODE_IN_S_STRING,   /// Inside single-line interpolated string s"..."
    SCANNER_MODE_IN_S_MULTILINE /// Inside multiline interpolated string s"""..."""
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

    stack->capacity                = MODE_STACK_INITIAL_CAPACITY;
    stack->data[0].mode            = SCANNER_MODE_DEFAULT;
    stack->data[0].bracket_counter = 0;
    stack->size                    = 1;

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
        mode_entry_t *new_data    = realloc(stack->data, sizeof(mode_entry_t) * new_capacity);
        if (new_data == NULL)
        {
            return false;
        }

        stack->data     = new_data;
        stack->capacity = new_capacity;
    }

    stack->data[stack->size].mode            = mode;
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
 * @brief Increments the bracket counter of the mode on top of the mode stack
 *
 * @param stack Pointer to the mode stack
 */
static void mode_stack_increment_bracket_counter(const mode_stack_t *stack)
{
    // If the stack is not empty
    if (stack->size > 0)
    {
        stack->data[stack->size - 1].bracket_counter++;
    }
}

/**
 * @brief Decrements the bracket counter of the mode on top of the mode stack
 *
 * @param stack Pointer to the mode stack
 */
static void mode_stack_decrement_bracket_counter(const mode_stack_t *stack)
{
    // If the stack is not empty & bracket counter is already not zero (in case of unpair () - this error would be
    // identified by parser)
    if (stack->size > 0 && stack->data[stack->size - 1].bracket_counter > 0)
    {
        stack->data[stack->size - 1].bracket_counter--;
    }
}

/**
 * @brief Frees dynamically allocated memory of the mode stack
 *
 * @param stack Pointer to the mode stack
 */
static void mode_stack_free(mode_stack_t *stack)
{
    free(stack->data);
    stack->data     = NULL;
    stack->size     = 0;
    stack->capacity = 0;
}

/* ------------------------------------------------------------------ */

/* ---------------------------TOKEN QUEUE--------------------------- */

/**
 * @brief One node of the token queue
 */
typedef struct token_queue_node {
    token_t token;                 /// Token data stored in the node
    struct token_queue_node *next; /// Pointer to the next node in the queue
} token_queue_node_t;

/**
 * @brief FIFO queue for storing multiple tokens produced at once (e.g. INDENT, DEDENT)
 */
typedef struct {
    token_queue_node_t *head; /// Pointer to the first element to be sent
    token_queue_node_t *tail; /// Pointer to the last element appended
    size_t count;             /// Number of tokens currently in the queue
} token_queue_t;

static token_queue_t token_queue;

/**
 * @brief Initializes the token queue
 *
 * @param queue Pointer to the token queue to be initialized
 */
static void token_queue_init(token_queue_t *queue)
{
    queue->head  = NULL;
    queue->tail  = NULL;
    queue->count = 0;
}

/**
 * @brief Checks if the token queue is empty
 *
 * @param queue Pointer to the token queue
 * @return true The queue contains no tokens
 * @return false The queue contains at least one token
 */
static bool token_queue_is_empty(const token_queue_t *queue)
{
    return (queue->head == NULL);
}

/**
 * @brief Adds a new token to the end of the queue
 *
 * @param queue Pointer to the token queue
 * @param token Pointer to the token to be copied and inserted
 * @return true Added successfully
 * @return false Memory allocation failed
 */
static bool token_queue_push(token_queue_t *queue, const token_t *token)
{
    token_queue_node_t *new_node = malloc(sizeof(token_queue_node_t));
    if (new_node == NULL)
    {
        return false;
    }

    new_node->token = *token;
    new_node->next  = NULL;

    if (queue->tail == NULL)
    {
        queue->head = new_node;
        queue->tail = new_node;
    }
    else
    {
        queue->tail->next = new_node;
        queue->tail       = new_node;
    }

    queue->count++;
    return true;
}

/**
 * @brief Removes the front token from the queue
 *
 * @param queue Pointer to the token queue
 * @param out_token Pointer to store the token before removal (can be NULL)
 * @return true Token was successfully removed
 * @return false The queue was already empty
 */
static bool token_queue_pop(token_queue_t *queue, token_t *out_token)
{
    if (queue->head == NULL)
    {
        return false;
    }

    token_queue_node_t *node_to_remove = queue->head;

    if (out_token != NULL)
    {
        *out_token = node_to_remove->token;
    }

    queue->head = node_to_remove->next;
    if (queue->head == NULL)
    {
        queue->tail = NULL;
    }

    free(node_to_remove);
    queue->count--;

    return true;
}

/**
 * @brief Clears the entire token queue and frees all token in there
 *
 * @param queue Pointer to the token queue
 */
static void token_queue_clear(token_queue_t *queue)
{
    token_queue_node_t *current = queue->head;
    while (current != NULL)
    {
        token_queue_node_t *next = current->next;
        token_destructor(&current->token);
        free(current);
        current = next;
    }

    queue->head  = NULL;
    queue->tail  = NULL;
    queue->count = 0;
}

/* ------------------------------------------------------------------ */

/* ------------------------TOKEN ACCUMULATOR------------------------- */

#define TOKEN_DB_INITIAL_CAPACITY 32

/**
 * @brief Global dynamic buffer used as a reusable space for accumulating token values (characters)
 */
static dynamic_buffer_t token_db;

/* ------------------------------------------------------------------ */

/* ---------------------------KEYWORDS TABLE------------------------- */

// The idea for this method of searching for keywords was suggested by xhrncia00

#define KEYWORDS_COUNT 21

/**
 * @brief Array of keyword string literals indexed directly by keyword_t enum values
 */
static const char *const keyword_names[KEYWORDS_COUNT] = {
    [K_DEF] = "def",     [K_DO] = "do",         [K_DOUBLE] = "Double",
    [K_ELSE] = "else",   [K_IF] = "if",         [K_IMPORT] = "import",
    [K_INT] = "Int",     [K_RETURN] = "return", [K_STRING] = "String",
    [K_THEN] = "then",   [K_UNIT] = "Unit",     [K_VAL] = "val",
    [K_VAR] = "var",     [K_WHILE] = "while",   [K_BOOLEAN] = "Boolean",
    [K_CASE] = "case",   [K_FOR] = "for",       [K_EXTENSION] = "extension",
    [K_CLASS] = "class", [K_MATCH] = "match",   [K_TYPE] = "type"};

/**
 * @brief Searches for a keyword in the given string
 *
 * @param string_to_find String to look up
 * @param out_keyword Pointer to store the matched keyword enum value (can be NULL)
 * @return true The string matches a keyword
 * @return false The string is not a keyword
 */
static bool find_keyword(const char *string_to_find, keyword_t *out_keyword)
{
    if (string_to_find == NULL)
    {
        return false;
    }

    for (size_t index = 0; index < KEYWORDS_COUNT; index++)
    {
        if (keyword_names[index] != NULL && strcmp(string_to_find, keyword_names[index]) == 0)
        {
            if (out_keyword != NULL)
            {
                *out_keyword = (keyword_t)index;
            }
            return true;
        }
    }

    return false;
}

/**
 * @brief Checks if a string is a boolean ("true" or "false")
 *
 * @param string_to_find String to look up
 * @param out_boolean_value Pointer to store the boolean value (can be NULL)
 * @return true The string matches "true" or "false"
 * @return false The string is not a boolean literal
 */
static bool check_boolean_literal(const char *string_to_find, bool *out_boolean_value)
{
    if (string_to_find == NULL)
    {
        return false;
    }

    if (strcmp(string_to_find, "true") == 0)
    {
        if (out_boolean_value != NULL)
        {
            *out_boolean_value = true;
        }
        return true;
    }

    if (strcmp(string_to_find, "false") == 0)
    {
        if (out_boolean_value != NULL)
        {
            *out_boolean_value = false;
        }
        return true;
    }

    return false;
}

/**
 * @brief Checks if a character can start an identifier
 *
 * @param character Character to check
 * @return true Character is a letter or underscore
 * @return false Otherwise
 */
static inline bool is_identifier_start_char(const int character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character == '_');
}

/**
 * @brief Checks if a character can be part of an identifier
 *
 * @param character Character to check
 * @return true Character is a letter, digit, or underscore
 * @return false Otherwise
 */
static inline bool is_identifier_part_char(const int character)
{
    return is_identifier_start_char(character) || (character >= '0' && character <= '9');
}

/* ------------------------------------------------------------------ */

#define IDENTIFIER_EXTRA_CAPACITY 6

/**
 * @brief Exports an identifier from a dynamic buffer into a token with extra capacity
 *
 * Leaves extra capacity for semantic analysis (e.g. suffixes).
 *
 * @param source Pointer to the source dynamic buffer containing the read identifier
 * @param destination Pointer to the destination dynamic buffer inside token_value_t
 * @return true Finished successfully
 * @return false Memory allocation failed
 */
static bool export_identifier_buffer(const dynamic_buffer_t *source, dynamic_buffer_t *destination)
{
    const size_t extra_capacity = source->size + IDENTIFIER_EXTRA_CAPACITY;
    destination->data           = malloc(sizeof(char) * extra_capacity);
    if (destination->data == NULL)
    {
        destination->size     = 0;
        destination->capacity = 0;
        return false;
    }

    destination->size     = source->size;
    destination->capacity = extra_capacity;
    strncpy(destination->data, source->data, source->size);
    destination->data[destination->size] = '\0';

    return true;
}

void token_destructor(token_t *token)
{
    if (token == NULL)
    {
        return;
    }

    if (token->type == TT_IDENTIFIER || token->type == TT_IPS_IDENTIFIER)
    {
        dynamic_buffer_free(&token->value.identifier);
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

/* --------------------CONTROL AND VALIDATION LOGIC------------------ */

/**
 * @brief Validates a newline character against parser scan options and updates scan report
 *
 * @param options Scan options provided by the parser
 * @param report Pointer to the scan report to update
 * @return true The newline character is allowed or required in this context
 * @return false The newline character is forbidden or unexpected
 */
static bool lf_valid(const scan_options_t options, scan_report_t *report)
{
    if (report == NULL)
    {
        return false;
    }

    if (OPTIONS_CONTAINS_FLAG(options, OPT_NEWLINE_FORBIDDEN))
    {
        error_report(SYNTAX_ERROR, "Newline character is forbidden in this context");
        *report |= REPORT_NEWLINE_READ;
        return false;
    }

    if (OPTIONS_CONTAINS_FLAG(options, OPT_NEWLINE_ALLOWED) || OPTIONS_NEWLINE_IS_REQUIRED(options) ||
        OPTIONS_EITHER_IS_REQUIRED(options))
    {
        *report |= REPORT_NEWLINE_READ;
        return true;
    }

    error_report(SYNTAX_ERROR, "Unexpected newline character");
    *report |= REPORT_NEWLINE_READ;
    return false;
}

/**
 * @brief Validates a semicolon character against parser scan options and updates scan report
 *
 * Consumes the semicolon character if it is valid in this context.
 *
 * @param options Scan options provided by the parser
 * @param report Pointer to the scan report to update
 * @return true The semicolon character is allowed or required in this context
 * @return false The semicolon character is forbidden or unexpected
 */
static bool semicolon_valid(const scan_options_t options, scan_report_t *report)
{
    if (report == NULL)
    {
        return false;
    }

    if (OPTIONS_CONTAINS_FLAG(options, OPT_SEMICOLON_FORBIDDEN))
    {
        error_report(SYNTAX_ERROR, "Semicolon character is forbidden in this context");
        *report |= REPORT_SEMICOLON_READ;
        return false;
    }

    if (OPTIONS_CONTAINS_FLAG(options, OPT_SEMICOLON_ALLOWED) || OPTIONS_EITHER_IS_REQUIRED(options))
    {
        consume();
        *report |= REPORT_SEMICOLON_READ;
        return true;
    }

    error_report(SYNTAX_ERROR, "Unexpected semicolon character");
    *report |= REPORT_SEMICOLON_READ;
    return false;
}

/**
 * @brief Skips single line and nested block comments
 *
 * Checks if the next character (after ' / ') starts a comment.
 * If single line (//), characters are skipped until newline or EOF - without consuming the newline.
 * If block comment (/ * ... * /), skips all nested levels.
 * A single line block comment behaves as whitespace.
 * A multiline block comment behaves as end of line and makes sure that no unexpected tokens follow on the rest of the
 * same line.
 *
 * @retval 2  if not a comment (e. g. division operator),
 * @retval 1  if single line block comment - still on the same line,
 * @retval 0  if comment skipped with the next character being newline,
 * @retval -1 if lexical error occurred (unclosed comment / token right after a multiline block comment)
 */
static int skip_comments(void)
{
    // Other character present - not even a division
    if (peek(0) != '/')
    {
        return 2;
    }

    const int next_character = peek(1);
    // Not a comment - it is division
    if (next_character != '/' && next_character != '*')
    {
        return 2;
    }

    // Consumes the opening '/' and the second character '/' or '*'
    consume();
    consume();

    if (next_character == '/')
    {
        // Single line comment - skip characters until newline or end of file
        while (peek(0) != '\n' && peek(0) != EOF)
        {
            consume();
        }

        return 0;
    }

    // Block comment - can be nested and can be on multiple lines
    size_t nest_level     = 1;
    bool newline_detected = false;

    while (nest_level > 0)
    {
        if (peek(0) == EOF)
        {
            error_report(LEXICAL_ERROR, "Unclosed block comment before reaching end of file");
            return -1;
        }

        if (peek(0) == '/' && peek(1) == '*')
        {
            consume();
            consume();
            nest_level++;
        }
        else if (peek(0) == '*' && peek(1) == '/')
        {
            consume();
            consume();
            nest_level--;
        }
        else if (peek(0) == '\n')
        {
            newline_detected = true;
            consume();
        }
        else
        {
            consume();
        }
    }

    // Still on the same line
    if (!newline_detected)
    {
        return 1;
    }

    // Multiline block comment - no tokens are allowed on the rest of the line
    while (true)
    {
        while (peek(0) == ' ' || peek(0) == '\t' || peek(0) == '\r')
        {
            consume();
        }

        if (peek(0) == '\n' || peek(0) == EOF)
        {
            return 0;
        }

        if (peek(0) == '/')
        {
            const int comment_result = skip_comments();
            if (comment_result == -1)
            {
                return -1;
            }

            if (comment_result == 2)
            {
                error_report(LEXICAL_ERROR, "Unexpected token following multiline block comment on the same line");
                return -1;
            }

            // If comment_result == 0 or 1, continue verifying the rest of the line
            continue;
        }

        error_report(LEXICAL_ERROR, "Unexpected token following multiline block comment on the same line");
        return -1;
    }
}

/**
 * @brief Updates the indentation stack and generates INDENT/DEDENT tokens
 *
 * Inside parentheses (bracket_counter > 0) doesn't check indentation, only
 * whether new lines are indented deeper than the last logical line.
 *
 * Else (bracket_counter == 0):
 * - If spaces_count >  current_indent: generates an INDENT token and pushes to the stack.
 * - If spaces_count <  current_indent: pops indentation from stack, generating DEDENT tokens,
 *   and checks that the target indentation (spaces_count) exists.
 * - If spaces_count == current_indent: no tokens generates.
 *
 * @param spaces_count Number of spaces (indentation) at the start of current not empty line
 * @param report Pointer to the scan report to update with error flags
 * @return true Indentation updated successfully
 * @return false Inconsistent indentation or memory error
 */
static bool update_indentation(const unsigned spaces_count, scan_report_t *report)
{
    const int bracket_counter = mode_stack_get_bracket_counter(&mode_stack);

    // Inside parentheses ( ... )
    if (bracket_counter > 0)
    {
        const unsigned last_logical_line_indent = indent_stack_top(&indent_stack);
        if (spaces_count <= last_logical_line_indent)
        {
            error_report(SYNTAX_ERROR, "New line inside parentheses must be indented more than the last logical line");
            // Syntax error: do NOT set REPORT_LEXICAL_ERROR in report
            return false;
        }

        return true;
    }

    const unsigned current_indent = indent_stack_top(&indent_stack);

    // Increased indentation - new block started
    if (spaces_count > current_indent)
    {
        const token_t indent_token = {.type = TT_INDENT};
        if (!token_queue_push(&token_queue, &indent_token))
        {
            error_report(INTERNAL_ERROR, "Memory allocation failed when queuing indent token");
            if (report != NULL)
            {
                *report |= REPORT_ALLOC_FAIL;
            }
            return false;
        }

        if (!indent_stack_push(&indent_stack, spaces_count))
        {
            error_report(INTERNAL_ERROR, "Memory allocation failed when pushing to indent stack");
            if (report != NULL)
            {
                *report |= REPORT_ALLOC_FAIL;
            }
            return false;
        }

        return true;
    }

    // Decreased indentation - one or more blocks ended
    if (spaces_count < current_indent)
    {
        while (spaces_count < indent_stack_top(&indent_stack))
        {
            token_t dedent_token = {.type = TT_DEDENT};
            if (!token_queue_push(&token_queue, &dedent_token))
            {
                error_report(INTERNAL_ERROR, "Memory allocation failed when queuing dedent token");
                if (report != NULL)
                {
                    *report |= REPORT_ALLOC_FAIL;
                }
                return false;
            }

            indent_stack_pop(&indent_stack);
        }

        // Verify that the new indentation level matches the spaces_count
        if (spaces_count != indent_stack_top(&indent_stack))
        {
            error_report(LEXICAL_ERROR, "Inconsistent indentation level, does not match any outer block");
            if (report != NULL)
            {
                *report |= REPORT_LEXICAL_ERROR;
            }
            return false;
        }

        return true;
    }

    // Same indentation level - no indentation tokens needed
    return true;
}

/**
 * @brief Analyzes line after LF - checks if it's empty, and updates indentation where necessary
 *
 * Consumes whitespace and comments at the start of the line.
 * Line only with whitespace/comments is empty and tabs are allowed (LF is consumed).
 * If the line isn't empty:
 * - Checks for tabs in indentation (lexical error)
 * - Calls update_indentation(spaces_counter, report) to generate INDENT/DEDENT tokens
 * - Does not consume any non-whitespace/comment characters
 *
 * @param report Pointer to the scan report to update with error flags
 * @retval 1  The line is empty (LF consumed)
 * @retval 0  The line is not empty (indentation updated, first code character in peek(0))
 * @retval -1 Lexical, syntax, or indentation error occurred
 */
static int is_line_empty(scan_report_t *report)
{
    unsigned spaces_counter = 0;
    bool tab_in_indentation = false;
    bool only_spaces_yet    = true;

    while (true)
    {
        const int character = peek(0);

        if (character == ' ')
        {
            if (only_spaces_yet)
            {
                spaces_counter++;
            }
            consume();
        }
        else if (character == '\t')
        {
            only_spaces_yet    = false;
            tab_in_indentation = true;
            consume();
        }
        else if (character == '\r')
        {
            // Consume CR character before LF if present
            consume();
        }
        else if (character == '\n')
        {
            // Empty line - contains only whitespace
            consume();
            return 1;
        }
        else if (character == EOF)
        {
            // End of file reached without code characters
            return 1;
        }
        else if (character == '/' && (peek(1) == '/' || peek(1) == '*'))
        {
            const int comment_status = skip_comments();
            if (comment_status == -1)
            {
                if (report != NULL)
                {
                    *report |= REPORT_LEXICAL_ERROR;
                }
                return -1;
            }

            if (comment_status == 0)
            {
                // Comment contained a newline, or it was a single line comment
                // skip_comments leaves '\n' or EOF as peek(0)
                if (peek(0) == '\n')
                {
                    consume();
                }
                return 1;
            }

            // comment_status == 1: single line block comment on this line
            // Continue scanning the remainder of the line
            only_spaces_yet = false;
        }
        else
        {
            // First non-whitespace code character encountered
            if (tab_in_indentation)
            {
                error_report(LEXICAL_ERROR, "Tabulator character used for indentation on a non-empty line");
                if (report != NULL)
                {
                    *report |= REPORT_LEXICAL_ERROR;
                }
                return -1;
            }

            if (!update_indentation(spaces_counter, report))
            {
                return -1;
            }

            return 0;
        }
    }
}

/* ------------------------------------------------------------------ */

/**
 * @brief Completes scan report by checking options
 *
 * @param report Current scan report
 * @param options Requested scan options
 * @return scan_report_t Updated scan report
 */
static scan_report_t finalize_report(const scan_report_t report, const scan_options_t options)
{
    // Error occurred
    if (REPORT_CONTAINS_FLAG(report, REPORT_LEXICAL_ERROR) || REPORT_CONTAINS_FLAG(report, REPORT_ALLOC_FAIL))
    {
        return report;
    }

    // Newline wasn't read, but is required
    if (OPTIONS_NEWLINE_IS_REQUIRED(options) && !REPORT_CONTAINS_FLAG(report, REPORT_NEWLINE_READ))
    {
        return report;
    }

    // Either is required, but either wasn't read
    if (OPTIONS_EITHER_IS_REQUIRED(options) && !REPORT_CONTAINS_FLAG(report, REPORT_NEWLINE_READ) &&
        !REPORT_CONTAINS_FLAG(report, REPORT_SEMICOLON_READ))
    {
        return report;
    }

    // Else it must be OK
    return (scan_report_t)(report | REPORT_OK);
}

/**
 * @brief Handles incoming newline - checks options and does line indentation
 *
 * @param options Parser scan options
 * @param report Pointer to the scan report to update
 * @param token Pointer to store an indentation token popped from queue
 * @param out_has_token Pointer to flag - true if an indentation token was popped
 * @return true Newline processed successfully
 * @return false Error occurred (forbidden newline or indentation error)
 */
static bool handle_newline(const scan_options_t options, scan_report_t *report, token_t *token, bool *out_has_token)
{
    *out_has_token = false;

    if (!lf_valid(options, report))
    {
        return false;
    }

    // Pass allowed '\n'
    consume();

    while (true)
    {
        const int line_status = is_line_empty(report);
        if (line_status == -1)
        {
            return false;
        }

        if (line_status == 0)
        {
            // Not empty line reached - update_indentation was already executed
            break;
        }

        // otherwise line_status == 1 - empty line consumed
        if (peek(0) == EOF)
        {
            break;
        }
    }

    if (token_queue_pop(&token_queue, token))
    {
        *out_has_token = true;
    }

    return true;
}

/* ------------------------------------------------------------------ */

bool scanner_start(FILE *source)
{
    if (source == NULL)
    {
        return false;
    }

    // Clean up any previously allocated state before starting a new scan
    scanner_end();

    current_line   = 1;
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

    if (!dynamic_buffer_init(&token_db, TOKEN_DB_INITIAL_CAPACITY))
    {
        indent_stack_free(&indent_stack);
        mode_stack_free(&mode_stack);
        return false;
    }

    token_queue_init(&token_queue);

    return true;
}

/**
 * @brief Reads decimal digits (with optional underscores) and puts them into dynamic buffer
 *
 * @param buffer Pointer to dynamic buffer to gather digits
 * @param out_ended_with_digit Pointer to boolean - to set whether the last character consumed was a digit
 * @param report Pointer to scan report to set if allocation fails
 * @return true Read successfully
 * @return false Allocation failed
 */
static bool read_digits_and_underscores(dynamic_buffer_t *buffer, bool *out_ended_with_digit, scan_report_t *report)
{
    // To be able to tell if there was digit on either side of a '_'
    bool ended_with_digit = false;

    while ((peek(0) >= '0' && peek(0) <= '9') || peek(0) == '_')
    {
        const int current_character = consume();
        if (current_character == '_')
        {
            ended_with_digit = false;
        }
        else
        {
            if (!dynamic_buffer_putchar(buffer, (char)current_character))
            {
                *report |= REPORT_ALLOC_FAIL;
                return false;
            }
            ended_with_digit = true;
        }
    }

    *out_ended_with_digit = ended_with_digit;
    return true;
}

/**
 * @brief Reads an integer or floating point number literal
 *
 * Handles integers and doubles with optional decimal parts, e exponents, underscores and 'd'/'D' suffixes
 *
 * @param token Pointer to token where the number is stored
 * @param report Pointer to scan report to update in case of error
 * @return true Number processed successfully
 * @return false Lexical or allocation error occurred
 */
static bool read_number_literal(token_t *token, scan_report_t *report)
{
    bool is_double                   = false;
    bool integer_starts_with_zero    = false;
    bool integer_has_multiple_digits = false;
    dynamic_buffer_reset(&token_db);

    const int initial_character = peek(0);

    // Number starts with decimal point without integer part (e.g. '.42')
    if (initial_character == '.')
    {
        is_double = true;
        consume(); // '.'
        if (!dynamic_buffer_putchar(&token_db, '0') || !dynamic_buffer_putchar(&token_db, '.'))
        {
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_ALLOC_FAIL;
            return false;
        }

        bool decimal_ended_with_digit = false;
        if (!read_digits_and_underscores(&token_db, &decimal_ended_with_digit, report))
        {
            dynamic_buffer_reset(&token_db);
            return false;
        }

        // Ended with '_' (e. g. '.42_')
        if (!decimal_ended_with_digit)
        {
            error_report(LEXICAL_ERROR, "Decimal part of number literal must end with a number");
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_LEXICAL_ERROR;
            return false;
        }
    }
    else
    {
        // Starts with integer digits
        integer_starts_with_zero = (initial_character == '0');
        if (integer_starts_with_zero)
        {
            const int next_character = peek(1);
            if ((next_character >= '0' && next_character <= '9') || next_character == '_')
            {
                integer_has_multiple_digits = true;
            }
        }

        bool integer_ended_with_digit = false;
        if (!read_digits_and_underscores(&token_db, &integer_ended_with_digit, report))
        {
            dynamic_buffer_reset(&token_db);
            return false;
        }

        if (!integer_ended_with_digit)
        {
            error_report(LEXICAL_ERROR, "Integer literal must end with a number");
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_LEXICAL_ERROR;
            return false;
        }

        // Check if decimal point follows with digit
        if (peek(0) == '.' && peek(1) >= '0' && peek(1) <= '9')
        {
            is_double = true;
            consume(); // '.'
            if (!dynamic_buffer_putchar(&token_db, '.'))
            {
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_ALLOC_FAIL;
                return false;
            }

            bool decimal_ended_with_digit = false;
            if (!read_digits_and_underscores(&token_db, &decimal_ended_with_digit, report))
            {
                dynamic_buffer_reset(&token_db);
                return false;
            }

            if (!decimal_ended_with_digit)
            {
                error_report(LEXICAL_ERROR, "Decimal part of number literal must end with a number");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }
        }
    }

    // Check for exponent - 'e' or 'E'
    if (peek(0) == 'e' || peek(0) == 'E')
    {
        const int character_after_exponent = peek(1);
        const bool has_sign                = (character_after_exponent == '+' || character_after_exponent == '-');
        const int digit_after_exponent     = has_sign ? peek(2) : character_after_exponent;

        if (digit_after_exponent >= '0' && digit_after_exponent <= '9')
        {
            is_double = true;
            consume(); // 'e' or 'E'
            if (!dynamic_buffer_putchar(&token_db, 'e'))
            {
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_ALLOC_FAIL;
                return false;
            }

            if (has_sign)
            {
                const int sign_character = consume();
                if (!dynamic_buffer_putchar(&token_db, (char)sign_character))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }

            bool exponent_ended_with_digit = false;
            if (!read_digits_and_underscores(&token_db, &exponent_ended_with_digit, report))
            {
                dynamic_buffer_reset(&token_db);
                return false;
            }

            if (!exponent_ended_with_digit)
            {
                error_report(LEXICAL_ERROR, "Exponent part of number literal must end with a number");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }
        }
        else
        {
            error_report(LEXICAL_ERROR, "Invalid exponent in number literal");
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_LEXICAL_ERROR;
            return false;
        }
    }

    // Check for optional Double suffix ('d' or 'D')
    if (peek(0) == 'd' || peek(0) == 'D')
    {
        if (!is_identifier_part_char(peek(1)))
        {
            consume(); // 'd' or 'D'
            is_double = true;
        }
    }

    // Check for invalid trailing characters (e.g. 123a, 1.5foo)
    if (is_identifier_start_char(peek(0)))
    {
        error_report(LEXICAL_ERROR, "Invalid character following number literal");
        dynamic_buffer_reset(&token_db);
        *report |= REPORT_LEXICAL_ERROR;
        return false;
    }

    // Check for integer literal with zeros at start (not allowed for Int)
    if (!is_double && integer_starts_with_zero && integer_has_multiple_digits)
    {
        error_report(LEXICAL_ERROR, "Non-zero integer literal cannot start with zeros");
        dynamic_buffer_reset(&token_db);
        *report |= REPORT_LEXICAL_ERROR;
        return false;
    }

    // Create final token
    token->type = TT_LITERAL;
    if (is_double)
    {
        token->value.literal.lit_type   = LT_DOUBLE;
        token->value.literal.double_val = strtod(token_db.data, NULL);
    }
    else
    {
        token->value.literal.lit_type    = LT_INT;
        token->value.literal.integer_val = (int)strtoll(token_db.data, NULL, 10);
    }

    dynamic_buffer_reset(&token_db);
    return true;
}

/**
 * @brief Processes a single line or multiline string literal
 *
 * Handles single line strings with escape sequences
 * and multiline strings with characters as they are
 *
 * @param token Pointer to token where the parsed string is stored
 * @param report Pointer to scan report to update in case of lexical or allocation error
 * @return true String parsed successfully
 * @return false Lexical or allocation error occurred
 */
static bool read_string_literal(token_t *token, scan_report_t *report)
{
    dynamic_buffer_reset(&token_db);

    // Check if it is a multiline string literal (""")
    if (peek(0) == '"' && peek(1) == '"' && peek(2) == '"')
    {
        consume(); // '"'
        consume(); // '"'
        consume(); // '"'

        while (true)
        {
            int current_character = peek(0);

            if (current_character == EOF)
            {
                error_report(LEXICAL_ERROR, "Unclosed multiline string literal before end of file");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }

            if (current_character == '"' && peek(1) == '"' && peek(2) == '"')
            {
                consume(); // '"'
                consume(); // '"'
                consume(); // '"'
                break;
            }

            current_character = consume();
            if (!dynamic_buffer_putchar(&token_db, (char)current_character))
            {
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_ALLOC_FAIL;
                return false;
            }
        }
    }
    else
    {
        // Single line string literal ("...")
        consume(); // opening '"'

        while (true)
        {
            const int current_character = peek(0);

            if (current_character == EOF)
            {
                error_report(LEXICAL_ERROR, "Unclosed string literal before end of file");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }

            if (current_character == '\n' || current_character == '\r')
            {
                error_report(LEXICAL_ERROR, "Unclosed string literal on line");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }

            if (current_character == '"')
            {
                consume(); // closing '"'
                break;
            }

            if (current_character == '\\')
            {
                consume(); // '\'
                const int escape_character = peek(0);

                if (escape_character == '\\')
                {
                    consume();
                    if (!dynamic_buffer_putchar(&token_db, '\\'))
                    {
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }
                else if (escape_character == '"')
                {
                    consume();
                    if (!dynamic_buffer_putchar(&token_db, '"'))
                    {
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }
                else if (escape_character == 'n')
                {
                    consume();
                    if (!dynamic_buffer_putchar(&token_db, '\n'))
                    {
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }
                else if (escape_character == 'r')
                {
                    consume();
                    if (!dynamic_buffer_putchar(&token_db, '\r'))
                    {
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }
                else if (escape_character == 't')
                {
                    consume();
                    if (!dynamic_buffer_putchar(&token_db, '\t'))
                    {
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }
                else
                {
                    error_report(LEXICAL_ERROR, "Invalid escape sequence in string literal");
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_LEXICAL_ERROR;
                    return false;
                }
            }
            else
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, (char)current_character))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
        }
    }

    token->type                     = TT_LITERAL;
    token->value.literal.lit_type   = LT_STRING;
    token->value.literal.string_val = dynamic_buffer_export(&token_db);
    if (token->value.literal.string_val == NULL)
    {
        dynamic_buffer_reset(&token_db);
        *report |= REPORT_ALLOC_FAIL;
        return false;
    }

    dynamic_buffer_reset(&token_db);
    return true;
}

/**
 * @brief Reads a chunk of an interpolated string (text until '$', '${', or closing quote)
 *
 * @param token Pointer to token where result is stored
 * @param report Pointer to scan report to update in case of error
 * @param mode Current active scanner mode (SCANNER_MODE_IN_S_STRING or SCANNER_MODE_IN_S_MULTILINE)
 * @return true Chunk or token processed successfully
 * @return false Lexical or allocation error occurred
 */
static bool read_interpolated_string_chunk(token_t *token, scan_report_t *report, const scanner_mode_t mode)
{
    dynamic_buffer_reset(&token_db);

    while (true)
    {
        const int current_character = peek(0);

        if (current_character == EOF)
        {
            error_report(LEXICAL_ERROR, "Unclosed interpolated string literal before end of file");
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_LEXICAL_ERROR;
            return false;
        }

        // Check for closing """
        if (mode == SCANNER_MODE_IN_S_MULTILINE)
        {
            if (current_character == '"' && peek(1) == '"' && peek(2) == '"')
            {
                consume(); // '"'
                consume(); // '"'
                consume(); // '"'

                mode_stack_pop(&mode_stack, NULL);

                const token_t end_token = {.type = TT_IPS_END};
                if (!token_queue_push(&token_queue, &end_token))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                // token_db contains the string chunk up to this point and will be exported as TT_IPS_STRING_LITERAL
                // below
                break;
            }
        }
        else
        {
            // Single line interpolated string

            // Check for closing "
            if (current_character == '"')
            {
                consume(); // '"'
                mode_stack_pop(&mode_stack, NULL);

                const token_t end_token = {.type = TT_IPS_END};
                if (!token_queue_push(&token_queue, &end_token))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                // token_db contains the string chunk up to this point and will be exported as TT_IPS_STRING_LITERAL
                // below
                break;
            }

            if (current_character == '\n' || current_character == '\r')
            {
                error_report(LEXICAL_ERROR, "Unclosed interpolated string literal on line");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }
        }

        // Check for escape sequences in single-line interpolated string
        if (mode == SCANNER_MODE_IN_S_STRING && current_character == '\\')
        {
            consume(); // '\'
            const int escape_character = peek(0);

            if (escape_character == '\\')
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, '\\'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
            else if (escape_character == '"')
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, '"'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
            else if (escape_character == 'n')
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, '\n'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
            else if (escape_character == 'r')
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, '\r'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
            else if (escape_character == 't')
            {
                consume();
                if (!dynamic_buffer_putchar(&token_db, '\t'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
            }
            else
            {
                error_report(LEXICAL_ERROR, "Invalid escape sequence in interpolated string literal");
                dynamic_buffer_reset(&token_db);
                *report |= REPORT_LEXICAL_ERROR;
                return false;
            }
            continue;
        }

        // Check for '$'
        if (current_character == '$')
        {
            const int next_character = peek(1);

            // Double '$$' stores one '$'
            if (next_character == '$')
            {
                consume(); // '$'
                consume(); // '$'
                if (!dynamic_buffer_putchar(&token_db, '$'))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
                continue;
            }

            // '${' - start of expression
            if (next_character == '{')
            {
                consume(); // '$'
                consume(); // '{'

                if (!mode_stack_push(&mode_stack, SCANNER_MODE_DEFAULT, 0))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                const token_t expr_start_token = {.type = TT_IPS_EXPRESSION_START};
                if (!token_queue_push(&token_queue, &expr_start_token))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                // token_db contains the string chunk before '${' and will be exported as TT_IPS_STRING_LITERAL below
                break;
            }

            // '$id' - identifier
            if (is_identifier_start_char(next_character) &&
                !(next_character == '_' && !is_identifier_part_char(peek(2))))
            {
                consume(); // '$'

                dynamic_buffer_t identifier_buffer;
                if (!dynamic_buffer_init(&identifier_buffer, 16))
                {
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                while (is_identifier_part_char(peek(0)))
                {
                    const int identifier_character = consume();
                    if (!dynamic_buffer_putchar(&identifier_buffer, (char)identifier_character))
                    {
                        dynamic_buffer_free(&identifier_buffer);
                        dynamic_buffer_reset(&token_db);
                        *report |= REPORT_ALLOC_FAIL;
                        return false;
                    }
                }

                token_t identifier_token = {.type = TT_IPS_IDENTIFIER};
                if (!export_identifier_buffer(&identifier_buffer, &identifier_token.value.identifier))
                {
                    dynamic_buffer_free(&identifier_buffer);
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }
                dynamic_buffer_free(&identifier_buffer);

                if (!token_queue_push(&token_queue, &identifier_token))
                {
                    token_destructor(&identifier_token);
                    dynamic_buffer_reset(&token_db);
                    *report |= REPORT_ALLOC_FAIL;
                    return false;
                }

                // token_db contains the string chunk before '$id' and will be exported as TT_IPS_STRING_LITERAL below
                break;
            }

            // Invalid '$'
            error_report(LEXICAL_ERROR, "Invalid character after '$' in interpolated string literal");
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_LEXICAL_ERROR;
            return false;
        }

        // Regular character
        consume();
        if (!dynamic_buffer_putchar(&token_db, (char)current_character))
        {
            dynamic_buffer_reset(&token_db);
            *report |= REPORT_ALLOC_FAIL;
            return false;
        }
    }

    token->type                  = TT_IPS_STRING_LITERAL;
    token->value.interps_str_lit = dynamic_buffer_export(&token_db);
    if (token->value.interps_str_lit == NULL)
    {
        dynamic_buffer_reset(&token_db);
        *report |= REPORT_ALLOC_FAIL;
        return false;
    }

    dynamic_buffer_reset(&token_db);
    return true;
}

scan_report_t get_token(token_t *token, scan_options_t options)
{
    if (token == NULL)
    {
        return REPORT_LEXICAL_ERROR;
    }

    // First - check token queue - if it isn't empty, return token from there
    if (token_queue_pop(&token_queue, token))
    {
        return REPORT_OK;
    }

    // Set report to zeros
    scan_report_t report = REPORT_EMPTY;

    // Check if scanner is inside an interpolated string
    const scanner_mode_t current_mode = mode_stack_get_current_mode(&mode_stack);
    if (current_mode == SCANNER_MODE_IN_S_STRING || current_mode == SCANNER_MODE_IN_S_MULTILINE)
    {
        if (!read_interpolated_string_chunk(token, &report, current_mode))
        {
            return report;
        }
        return finalize_report(report, options);
    }

    // Main loop for handling stuff between code characters (whitespaces, comments, ;, newline, EOF)
    while (true)
    {
        const int character = peek(0);

        // Token separators
        if (character == ' ' || character == '\t' || character == '\r')
        {
            consume();
            continue;
        }

        // Semicolon - error or as a separator
        if (character == ';')
        {
            if (!semicolon_valid(options, &report))
            {
                return report;
            }
            continue;
        }

        // Comments - skip // and / * ... * /
        if (character == '/' && (peek(1) == '/' || peek(1) == '*'))
        {
            const int comment_status = skip_comments();
            if (comment_status == -1)
            {
                report |= REPORT_LEXICAL_ERROR;
                return report;
            }

            if (comment_status == 0)
            {
                // Comment ended with newline
                if (peek(0) == '\n')
                {
                    bool has_indent_token = false;
                    if (!handle_newline(options, &report, token, &has_indent_token))
                    {
                        return report;
                    }

                    // Indentation changed
                    if (has_indent_token)
                    {
                        return finalize_report(report, options);
                    }
                }
            }

            // comment_status == 1 - single line block comment
            continue;
        }

        // Newline
        if (character == '\n')
        {
            bool has_indent_token = false;
            if (!handle_newline(options, &report, token, &has_indent_token))
            {
                return report;
            }

            // Indentation changed
            if (has_indent_token)
            {
                return finalize_report(report, options);
            }
            continue;
        }

        // End of file
        if (character == EOF)
        {
            // Generate all remaining indentation tokens
            while (indent_stack_top(&indent_stack) > 0)
            {
                const token_t dedent_token = {.type = TT_DEDENT};
                if (!token_queue_push(&token_queue, &dedent_token))
                {
                    report |= REPORT_ALLOC_FAIL;
                    return report;
                }

                indent_stack_pop(&indent_stack);
            }

            if (!token_queue_is_empty(&token_queue))
            {
                const token_t eof_token = {.type = TT_EOF};
                if (!token_queue_push(&token_queue, &eof_token))
                {
                    report |= REPORT_ALLOC_FAIL;
                    return report;
                }

                token_queue_pop(&token_queue, token);
                return finalize_report(report, options);
            }

            // Queue is empty return end of file immediately
            token->type = TT_EOF;
            return finalize_report(report, options);
        }

        // ------------------ PUNCTUATION AND OPERATORS ------------------

        // Left bracket '('
        if (character == '(')
        {
            consume();
            mode_stack_increment_bracket_counter(&mode_stack);
            token->type = TT_BRACKET_OPEN;
            return finalize_report(report, options);
        }

        // Right bracket ')'
        if (character == ')')
        {
            consume();
            mode_stack_decrement_bracket_counter(&mode_stack);
            token->type = TT_BRACKET_CLOSE;
            return finalize_report(report, options);
        }

        // Interpolated string expression end '}'
        if (character == '}')
        {
            if (mode_stack.size > 1)
            {
                const scanner_mode_t parent_mode = mode_stack.data[mode_stack.size - 2].mode;
                if (parent_mode == SCANNER_MODE_IN_S_STRING || parent_mode == SCANNER_MODE_IN_S_MULTILINE)
                {
                    consume(); // '}'
                    mode_stack_pop(&mode_stack, NULL);
                    token->type = TT_IPS_EXPRESSION_END;
                    return finalize_report(report, options);
                }
            }

            error_report(LEXICAL_ERROR, "Unexpected '}' character outside interpolated string expression");
            report |= REPORT_LEXICAL_ERROR;
            return report;
        }

        // Colon ':'
        if (character == ':')
        {
            consume();
            token->type = TT_COLON;
            return finalize_report(report, options);
        }

        // Comma ','
        if (character == ',')
        {
            consume();
            token->type = TT_COMMA;
            return finalize_report(report, options);
        }

        // Member dot '.'
        if (character == '.')
        {
            const int next_character = peek(1);
            if (next_character >= '0' && next_character <= '9')
            {
                if (!read_number_literal(token, &report))
                {
                    return report;
                }
                return finalize_report(report, options);
            }

            consume();
            token->type = TT_MEMBER_DOT;
            return finalize_report(report, options);
        }

        // Standalone underscore '_'
        if (character == '_')
        {
            const int next_character = peek(1);
            if (!is_identifier_part_char(next_character))
            {
                consume();
                token->type = TT_UNDERSCORE;
                return finalize_report(report, options);
            }
        }

        // Annotation '@main'
        if (character == '@')
        {
            if (peek(1) == 'm' && peek(2) == 'a' && peek(3) == 'i' && peek(4) == 'n' &&
                !is_identifier_part_char(peek(5)))
            {
                consume(); // '@'
                consume(); // 'm'
                consume(); // 'a'
                consume(); // 'i'
                consume(); // 'n'
                token->type = TT_AT_MAIN;
                return finalize_report(report, options);
            }

            error_report(LEXICAL_ERROR, "Unexpected '@' character, expected '@main'");
            report |= REPORT_LEXICAL_ERROR;
            return report;
        }

        // Plus '+'
        if (character == '+')
        {
            consume();
            token->type     = TT_OPERATOR;
            token->value.op = OP_PLUS;
            return finalize_report(report, options);
        }

        // Minus '-'
        if (character == '-')
        {
            consume();
            token->type     = TT_OPERATOR;
            token->value.op = OP_MINUS;
            return finalize_report(report, options);
        }

        // Multiplication '*'
        if (character == '*')
        {
            consume();
            token->type     = TT_OPERATOR;
            token->value.op = OP_MUL;
            return finalize_report(report, options);
        }

        // Division '/' (comments already skipped above)
        if (character == '/')
        {
            consume();
            token->type     = TT_OPERATOR;
            token->value.op = OP_DIV;
            return finalize_report(report, options);
        }

        // Assignment '=', Equality '==', Case arrow '=>'
        if (character == '=')
        {
            const int next_character = peek(1);
            if (next_character == '=')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_EQ;
                return finalize_report(report, options);
            }
            if (next_character == '>')
            {
                consume();
                consume();
                token->type = TT_CASE_ARROW;
                return finalize_report(report, options);
            }

            consume();
            token->type = TT_ASSIGNMENT;
            return finalize_report(report, options);
        }

        // Less than '<', Less than or equal '<='
        if (character == '<')
        {
            if (peek(1) == '=')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_LTE;
                return finalize_report(report, options);
            }

            consume();
            token->type          = TT_BOOL_OPERATOR;
            token->value.bool_op = BOP_LT;
            return finalize_report(report, options);
        }

        // Greater than '>', Greater than or equal '>='
        if (character == '>')
        {
            if (peek(1) == '=')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_GTE;
                return finalize_report(report, options);
            }

            consume();
            token->type          = TT_BOOL_OPERATOR;
            token->value.bool_op = BOP_GT;
            return finalize_report(report, options);
        }

        // Negation '!', Not equal '!='
        if (character == '!')
        {
            if (peek(1) == '=')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_NE;
                return finalize_report(report, options);
            }

            consume();
            token->type          = TT_BOOL_OPERATOR;
            token->value.bool_op = BOP_NOT;
            return finalize_report(report, options);
        }

        // Union bar '|', Logical OR '||'
        if (character == '|')
        {
            if (peek(1) == '|')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_OR;
                return finalize_report(report, options);
            }

            consume();
            token->type = TT_UNION_BAR;
            return finalize_report(report, options);
        }

        // Logical AND '&&'
        if (character == '&')
        {
            if (peek(1) == '&')
            {
                consume();
                consume();
                token->type          = TT_BOOL_OPERATOR;
                token->value.bool_op = BOP_AND;
                return finalize_report(report, options);
            }

            error_report(LEXICAL_ERROR, "Unexpected '&' character, expected '&&'");
            report |= REPORT_LEXICAL_ERROR;
            return report;
        }

        // Identifiers, keywords, and boolean literals
        if (((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
             (character == '_' && is_identifier_part_char(peek(1)))) &&
            !(character == 's' && peek(1) == '"'))
        {
            dynamic_buffer_reset(&token_db);

            while (is_identifier_part_char(peek(0)))
            {
                const int current_character = consume();
                if (!dynamic_buffer_putchar(&token_db, (char)current_character))
                {
                    dynamic_buffer_reset(&token_db);
                    report |= REPORT_ALLOC_FAIL;
                    return report;
                }
            }

            // Check if it is a boolean literal ("true" or "false")
            bool boolean_value = false;
            if (check_boolean_literal(token_db.data, &boolean_value))
            {
                token->type                   = TT_LITERAL;
                token->value.literal.lit_type = LT_BOOL;
                token->value.literal.bool_val = boolean_value;
                dynamic_buffer_reset(&token_db);
                return finalize_report(report, options);
            }

            // Check if it is a keyword
            keyword_t keyword = K_DEF;
            if (find_keyword(token_db.data, &keyword))
            {
                token->type          = TT_KEYWORD;
                token->value.keyword = keyword;
                dynamic_buffer_reset(&token_db);
                return finalize_report(report, options);
            }

            // Otherwise, it is an identifier
            token->type = TT_IDENTIFIER;
            if (!export_identifier_buffer(&token_db, &token->value.identifier))
            {
                dynamic_buffer_reset(&token_db);
                report |= REPORT_ALLOC_FAIL;
                return report;
            }

            dynamic_buffer_reset(&token_db);
            return finalize_report(report, options);
        }

        // Numeric literals
        if (character >= '0' && character <= '9')
        {
            if (!read_number_literal(token, &report))
            {
                return report;
            }
            return finalize_report(report, options);
        }

        // String literals - single line and multiline
        if (character == '"')
        {
            if (!read_string_literal(token, &report))
            {
                return report;
            }
            return finalize_report(report, options);
        }

        // Interpolated string start - s" or s"""
        if (character == 's' && peek(1) == '"')
        {
            consume(); // 's'
            if (peek(0) == '"' && peek(1) == '"' && peek(2) == '"')
            {
                consume(); // '"'
                consume(); // '"'
                consume(); // '"'
                if (!mode_stack_push(&mode_stack, SCANNER_MODE_IN_S_MULTILINE, 0))
                {
                    report |= REPORT_ALLOC_FAIL;
                    return report;
                }
            }
            else
            {
                consume(); // '"'
                if (!mode_stack_push(&mode_stack, SCANNER_MODE_IN_S_STRING, 0))
                {
                    report |= REPORT_ALLOC_FAIL;
                    return report;
                }
            }

            token->type = TT_IPS_START;
            return finalize_report(report, options);
        }

        // Unknown character
        error_report(LEXICAL_ERROR, "Unexpected character '%c'", character);
        report |= REPORT_LEXICAL_ERROR;
        return report;
    }
}

void scanner_end(void)
{
    token_queue_clear(&token_queue);
    indent_stack_free(&indent_stack);
    mode_stack_free(&mode_stack);
    dynamic_buffer_free(&token_db);
}
