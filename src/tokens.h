/**
 * @file tokens.h
 * @authors Antonín Hrnčíř [xhrncia00], Jan Chládek [xchladj00]
 * @brief Header defining tokens, their types and their values
 * @date 2026-10-07
 */

#ifndef IFJ26_TOKENS_H
#define IFJ26_TOKENS_H

#include "util.h"
#include <stdbool.h>

/*
AI (LLM) usage:
    * prompt: [this file inserted] "Is this a readable and well-documented header?" [Google Gemini Plus]
        points taken (everything written manually):
            - use "///" for inline comments (better for Doxygen)
            - add include guard (#ifndef TOKENS_H ...)
*/

/* -----------------------LITERALS----------------------------------- */

/**
 * @brief Enum defining possible types of literals
 */
typedef enum {
    LT_INT = 0, /// integer literal type
    LT_DOUBLE,  /// double literal type
    LT_STRING,  /// string literal type
    LT_BOOL,    /// bool literal type
    LT_UNIT     /// unit literal type (valueless, represented by "()")
} literal_type_t;

/**
 * @brief Structure defining a single literal
 */
typedef struct {
    literal_type_t lit_type; /// type of the literal (determines what to look for in the union)

    /// possible values, value to read determined by lit_type
    union {
        int integer_val;   // integer value
        double double_val; // double value
        char *string_val;  // string value
        bool bool_val;     // bool value
    };
} literal_t;

/* ------------------------------------------------------------------ */

/* -----------------------OPERATOR ENUMS----------------------------- */

/**
 * @brief Enum of arithmetic operators
 */
typedef enum {
    OP_UNARY_PLUS = 0, /// unary '+' (+a)
    OP_UNARY_MINUS,    /// unary '-' (-a)
    OP_MUL,            /// multiplication '*' (a*b)
    OP_DIV,            /// division '/' (a/b)
    OP_PLUS,           /// addition '+' (a+b)
    OP_MINUS           /// subtraction '-' (a-b)
} operator_t;

/**
 * @brief Enum of boolean operators
 */
typedef enum {
    BOP_LT = 0, /// less than '<' (a < b)
    BOP_LTE,    /// less than or equal "<=" (a <= b)
    BOP_GT,     /// greater than '>' (a > b)
    BOP_GTE,    /// greater than or equal ">=" (a >= b)
    BOP_EQ,     /// equals "==" (a == b)
    BOP_NE,     /// does not equal "!=" (a != b)
    BOP_OR,     /// ||
    BOP_AND,    /// &&
    BOP_NOT     /// !
} bool_operator_t;

/* ------------------------------------------------------------------ */

/* -----------------------KEYWORDS----------------------------------- */

/**
 * @brief Enum of keywords
 */
typedef enum {
    K_DEF = 0,   /// "def" - function definition
    K_DO,        /// "do" - part of a for or a while loop
    K_DOUBLE,    /// "Double" - double datatype
    K_ELSE,      /// "else" - part of an if - else statement
    K_IF,        /// "if" - if statement
    K_IMPORT,    /// "import" - part of an import at the head of a file
    K_INT,       /// "Int" - integer datatype
    K_RETURN,    /// "return" - return from a function
    K_STRING,    /// "String" - string datatype
    K_THEN,      /// "then" - part of an if statement (if [cond] then)
    K_UNIT,      /// "Unit" - unit (void-like) datatype
    K_VAL,       /// "val" - constant declaration
    K_VAR,       /// "var" - variable declaration
    K_WHILE,     /// "while" - while loop
    K_BOOLEAN,   /// "Boolean" - bool datatype
    K_CASE,      /// "case" - part of a match
    K_FOR,       /// "for" - for loop
    K_EXTENSION, /// "extension" - custom extension for a datatype
    K_CLASS,     /// "class" - class declaration
    K_MATCH,     /// "match" - match expression (like C's switch)
    K_TYPE       /// "type" - algebraic datatype
} keyword_t;

/* ------------------------------------------------------------------ */

/* -----------------------TOKEN TYPES-------------------------------- */

/**
 * @brief Enum of all possible token types
 */
typedef enum {
    /* base assignment */
    TT_IDENTIFIER = 0, /// identifier              -> value: <dynamic_buffer_t> identifier
    TT_KEYWORD,        /// keyword                 -> value: <keyword_t> keyword
    TT_LITERAL,        /// literal                 -> value: <literal_t> literal
    TT_ASSIGNMENT,     /// assignment '='          -> valueless
    TT_OPERATOR,       /// operator                -> value: <operator_t> op
    TT_COMMA,          /// comma ','               -> valueless
    TT_COLON,          /// colon ':'               -> valueless
    TT_INDENT,         /// indent                  -> valueless
    TT_DEDENT,         /// dedent                  -> valueless
    TT_EOF,            /// end of file EOF         -> valueless
    TT_BRACKET_OPEN,   /// bracket open '('        -> valueless
    TT_BRACKET_CLOSE,  /// bracket close ')'       -> valueless
    TT_AT_MAIN,        /// main annotation "@main" -> valueless

    /* BOOLTHEN extension */
    TT_BOOL_OPERATOR, /// boolean operator     -> value: <bool_operator_t> bool_op

    /* CONTROL extension */
    TT_FOR_ARROW, /// for assignment arrow '<-' -> valueless
    TT_FOR_TO,    /// for magic word 'to'       -> valueless
    TT_FOR_UNTIL, /// for magic word 'from'     -> valueless
    TT_FOR_BY,    /// for magic word 'by'       -> valueless

    /* VALMEM extension */
    TT_MEMBER_DOT, /// member '.' (smth.toString)   -> valueless

    /* ALGEBDT extension */
    TT_UNION_BAR,  /// union bar '|' (Int | Double) -> valueless
    TT_CASE_ARROW, /// case "=>"                    -> valueless
    TT_UNDERSCORE, /// '_' meaning default case     -> valueless

    /* INTERPOLATEDS extension */
    TT_IPS_START,            /// start of an interpolated string 's"'          -> valueless
    TT_IPS_STRING_LITERAL,   /// string literal part of an interpolated string -> value: <char*> interps_str_lit
    TT_IPS_IDENTIFIER,       /// interpolated string identifier ("$id$")       -> value: <dynamic_buffer_t> identifier
    TT_IPS_EXPRESSION_START, /// interpolated string expression start ("${")   -> valueless
    TT_IPS_EXPRESSION_END,   /// interpolated string expression end ("}")      -> valueless
    TT_IPS_END               /// end of an interpolated string '"'             -> valueless
} token_type_t;

/* ------------------------------------------------------------------ */

/* -----------------------TOKEN VALUES------------------------------- */

/**
 * @brief Union of all possible values of a token
 */
typedef union {
    dynamic_buffer_t identifier; /// identifier string                       (struct)<dynamic_buffer_t>
    unsigned indent;             /// number of spaces used on indentation    <unsigned>
    literal_t literal;           /// literal of some type                    (struct)<literal_t>
    keyword_t keyword;           /// keyword                                 (enum)<keyword_t>
    operator_t op;               /// operator                                (enum)<operator_t>
    bool_operator_t bool_op;     /// boolean operator                        (enum)<bool_operator_t>
    char *interps_str_lit;       /// interpolated string literal part        <char *>
} token_value_t;

/* ------------------------------------------------------------------ */

/* -----------------------THE TOKEN TYPE----------------------------- */

/**
 * @brief Structure of a token containing its type and value
 */
typedef struct {
    token_type_t type;   /// type of the token
    token_value_t value; /// token's data
} token_t;

/* ------------------------------------------------------------------ */

/**
 * @brief Frees dynamically allocated memory for a token
 *
 * @param token Pointer to the token to be destroyed
 */
void token_destructor(token_t *token);

#endif
