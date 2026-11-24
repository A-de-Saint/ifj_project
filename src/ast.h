/**
 * @file ast.h
 * @authors Jindřich Sedláček [xsedlaj00], Antonín Hrnčíř [xhrncia00]
 * @brief Header for abstract syntax tree used by semanthic and code generation
 * @date 2026-11-11
 */

/*
AI (LLM) usage:
    AI was used for consulting and generating the Abstract syntax tree structure.
    * prompts: [synthactic_analysis.h|.c , expression.h|.c,tokens.h inserted]
    " Ahoj, mám syntaktický analyzátor, a v něm chci generovat AST který následně bude používat sémantická analyza,
takže by měl obsahovat tokeny? Nebo by stačilo aby obsahoval data tokenů? A taky bych potřeboval aby se z něj potom
hezky generoval výsledný kód podobný 3adresnemu kodu. Jak by měla taková výsledná struktura vypadat. Klidně si zjisti
kontext mých ostatních konverzací na téma syntaktické analyzy ať jsi co nejvíc v obraze, o co konkrétně mi jde. "

    "A ten strom by asi měl být extern struktura, která bude obsahovat na začátku ukazatel na empty node , a postupně se
rozrustat. Zároveň.. kolik synů může mít každý node. Není jich poměrně hodně? "

    "A teď po tomhle našem povídání mi napiš podrobný návod jak mám udělat tu strukturu Ast. Sežeň si informace o mém
projektu z předchozích konverzací. Buď velmi pečlivý. A zkus respektovat jak už jsem nazval ast části v expression.c a
.h. "

    " Hele pro jistotu to udelej jeste jednou aby sis byl 100 procentne jisty ze mas postihnute vse ze syntakticke
analyzy. A to ze generujes kod je fajn, klidne ho zase vygeneruj, ale hlavne navod na implementaci, Navod jak tu
structuru udelat "

    " Hele nevim kdes sebral operator type_t, Tady mas soubor Tokens.h a expression .h a operator_type_t se zbav nebo ho
definuj "[Google Gemini Argon Highest] points taken (everything written manually):
            - use "///" for inline comments (better for Doxygen)
            - add include guard (#ifndef TOKENS_H ...)
*/

#ifndef IFJ26_AST_H
#define IFJ26_AST_H

#include "tokens.h"
#include "util.h"   //for vector_t
#include <assert.h> //TODO debug only
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct node_AST node_AST_t;

/* -----------------------DATATYPE MACROS------------------------- */

/*
    Since we need to be able to have multiple datatypes in one,
    thanks to the ALGEBDT extension, I decided to realize it using
    a custom known-size datatype and macros with bitwise logic

    An information for the datatype will be saved as an 8-bit uint,
    where each consecutive pair of 1s will signify a datatype.

    Int:        00000011 (0x3)
    Double:     00001100 (0xc)
    String:     00110000 (0x30)
    Boolean:    11000000 (0xc0)

    Then, for example (Int | String | Boolean) = 11110011
*/

/**
 * @brief Information about datatype (8-bit integer)
 */
typedef uint8_t datatype_t;

#define DT_EMPTY  ((datatype_t)0)    /// No datatype (yet)   (0b00000000)
#define DT_INT    ((datatype_t)0x1)  /// Integer datatype    (0b00000001)
#define DT_DOUBLE ((datatype_t)0x2)  /// Double datatype     (0b00000010)
#define DT_STRING ((datatype_t)0x4)  /// String datatype     (0b00000100)
#define DT_BOOL   ((datatype_t)0x8)  /// Boolean datatype    (0b00001000)
#define DT_UNIT   ((datatype_t)0x10) /// Unit datatype       (0b00010000)

/**
 * @brief Macro substituting a bool that datatype_1 and datatype_2 contain the same datatypes
 *
 * Example: if (DT_ARE_SAME_DATATYPES(my_datatype, DT_INT)) -> if (my_datatype is DT_INT)
 */
#define DT_ARE_SAME_DATATYPES(datatype_1, datatype_2) (((datatype_1) & (datatype_2)) == ((datatype_1) | (datatype_2)))

/**
 * @brief Macro substituting a bool that dt_haystack contains the given dt_needle
 *
 * Example: if (DT_CONTAINS_DATATYPE(my_datatype, DT_INT)) -> if (my_datatype contains Int datatype)
 *
 * @pre For safety, dt_needle should be DT_INT, DT_DOUBLE, DT_STRING or DT_BOOL
 */
#define DT_CONTAINS_DATATYPE(dt_haystack, dt_needle) ((bool)((dt_haystack) & (dt_needle)))

/**
 * @brief Macro substituting datatype union
 *
 * Example: datatype_t my_dt = DT_COMBINE_DATATYPES(DT_INT, DT_DOUBLE) -> my_dt is the union of Int and Double
 */
#define DT_COMBINE_TYPES(datatype_1, datatype_2) ((datatype_1) | (datatype_2))

/* ------------------------------------------------------------------ */

/* -----------------------CLASS IDS VECTOR--------------------------- */
typedef vector_t class_ids_vector_t;

static inline char *class_ids_vector_get_data(class_ids_vector_t *class_ids_vector, size_t idx)
{
    return *((char **)(vector_get_data(class_ids_vector, idx)));
}

static inline bool class_ids_vector_add(class_ids_vector_t *class_ids_vector, char *data)
{
    return vector_add(class_ids_vector, (void *)(&data));
}

/* ------------------------------------------------------------------ */

/* -----------------------DATATYPE VECTOR---------------------------- */

typedef vector_t datatype_vector_t;

static inline datatype_t datatype_vector_get_data(datatype_vector_t *datatype_vector, size_t idx)
{
    return *((datatype_t *)(vector_get_data(datatype_vector, idx)));
}

static inline bool datatype_vector_add(datatype_vector_t *datatype_vector, datatype_t data)
{
    return vector_add(datatype_vector, (void *)(&data));
}

/* ------------------------------------------------------------------ */

// strictly for semantics
typedef struct {
    datatype_vector_t base_types;
} semantic_class_type_t;

typedef struct semantic_datatype semantic_datatype_t;

struct semantic_datatype {
    datatype_t base_type;     // base types
    size_t class_types_count; // number of class_types or class_ids
    bool has_been_semantized; // if false -> use class_ids; if true -> use class_types

    // this union is represented by an array of identifiers (filled in by syntax)
    // semantics then take the identifiers and turn them into class_info array
    struct {
        class_ids_vector_t class_ids;       // this one is for syntax
        semantic_class_type_t *class_types; // this one is for semantics (and code generator)
    } class_types;
};

// ============================================================================
// 2. ENUMS EXTRACTED FORM SYNTACTIC_ANALYSIS.C
// ============================================================================
typedef enum {
    VAR_KIND_VAL = 0, // K_VAL
    VAR_KIND_VAR      // K_VAR
} var_kind_t;

typedef enum {
    FOR_RANGE_TO = 0, // TT_FOR_TO
    FOR_RANGE_UNTIL   // TT_FOR_UNTIL
} for_range_kind_t;

//& rename
typedef enum {
    CASE_PAT_WILDCARD = 0, // TT_UNDERSCORE ('_')
    CASE_PAT_LITERAL,      // TT_LITERAL
    CASE_PAT_TYPED_VAR,    // TT_IDENTIFIER + TT_COLON + Data_Type
    CASE_PAT_CONSTRUCT     // TT_IDENTIFIER + '(' + guts() + ')'
} case_pattern_kind_t;

typedef enum {
    // Top-level constructs (Analysis, Phase_1)
    AST_PROGRAM = 0,
    AST_FUN_DECL,   // Fun_Decl, @main and methods inside of Extension
    AST_EXTENSION,  // Extension (header + list of methods)
    AST_CASE_CLASS, // case_class
    AST_TYPE_ALIAS, // Type (type id = ...)
    AST_PARAM,      // Parameter (param of function or member in case_class)

    // blocks and commands (body, body_normal, body_forced, body_on_line)
    AST_BLOCK,       // list of commands in body
    AST_VAR_DECL,    // val / var deklaration
    AST_ASSIGN,      // id = expression
    AST_IF,          // if (body_on_line and if_forced_else)
    AST_WHILE,       // while_function + body
    AST_FOR,         // for_function + body
    AST_MATCH,       // MATCH_OPT + match
    AST_CASE_BRANCH, // a single branch in case_loop
    AST_RETURN,      // Return and following expression

    // expressions and atoms (expression, PSA, atom, identif_tail, dot_func_call_part)
    AST_BIN_OP,        // Binary op
    AST_UNARY_OP,      // Unary's from atom()
    AST_IDENTIFIER,    // identificator (variable or member of guts - part of case class inside of match)
    AST_FUNC_CALL,     // id(arg1, arg2, ...)
    AST_MEMBER_ACCESS, //  target.member or target.method(args)
    AST_CLASS_CONSTRUCT,
    AST_CLASS_ACCESS,
    AST_LITERAL,       // TT_LITERAL or () -> LT_UNIT
    AST_IPS_STRING,    // IPSc s"..." from IPS_string()
    AST_IPS_TEXT_PART, // text part from TT_IPS_STRING_LITERAL

    // semanthic implicit retype node for conversion of Int -> Double for 3AC code
    AST_CAST_INT2FLOAT
} ast_node_type_t;

// ============================================================================
// 3. MAIN NODE STRUCTURE (node_AST_t)
// ============================================================================
struct node_AST {
    ast_node_type_t type;

    semantic_datatype_t *semantic_type; // This does not have to be on the heap

    // pointer to a sibling
    node_AST_t *next;

    union {
        // 1. AST_PROGRAM
        struct {
            node_AST_t *first_decl; // linked list of top-level declarations (via ->next)
        } program;

        // 2. AST_FUN_DECL (fun_decl, @main, extension_one_line_no_DEF)
        struct {
            bool is_main;                  // true for @main
            bool has_param_parens;         // to distinguish 'def f =' from 'def f() ='
            dynamic_buffer_t name;         // name
            node_AST_t *first_param;       // list of AST_PARAM
            semantic_datatype_t *ret_type; // return type (NULL, if empty)
            node_AST_t *body;              // AST_BLOCK -> body()
        } fun_decl;

        // 3. AST_EXTENSION
        struct {
            dynamic_buffer_t recv_name;     // Identificator in 'extension (id: Type)'
            semantic_datatype_t *recv_type; // type of parameter in extension function
            node_AST_t *first_method;       // list of AST_FUN_DECL (via ->next)
        } extension;

        // 4. AST_CASE_CLASS
        struct {
            dynamic_buffer_t name;
            node_AST_t *first_field; // list AST_PARAM -> Parameter() (via ->next)
        } case_class;

        // 5. AST_TYPE_ALIAS
        struct {
            dynamic_buffer_t alias_name;
            semantic_datatype_t *target_type; // linked types -> Data_Type()
        } type_alias;

        // 6. AST_PARAM
        struct {
            dynamic_buffer_t name;
            semantic_datatype_t *data_type;
        } param;

        // 7. AST_BLOCK
        struct {
            node_AST_t *first_stmt; // list of statements in block (via ->next)
        } block;

        // 8. AST_VAR_DECL
        struct {
            var_kind_t kind; // VAR_KIND_VAL (K_VAL) or VAR_KIND_VAR (K_VAR)
            dynamic_buffer_t name;
            semantic_datatype_t *declared_type; // Type -> Of_Type (NULL, if empty)
            node_AST_t *init_expr;              // expression following after '='
        } var_decl;

        // 9. AST_ASSIGN
        struct {
            dynamic_buffer_t target_name;
            node_AST_t *expr;
        } assign;

        // 10. AST_IF
        struct {
            bool is_expression; // true, if is a if_forced_else
            node_AST_t *cond;
            node_AST_t *then_body; // AST_BLOCK
            node_AST_t *else_body; // AST_BLOCK or  NULL when not is expression
        } if_stmt;

        // 11. AST_WHILE
        struct {
            node_AST_t *cond;
            node_AST_t *body;
        } while_stmt;

        // 12. AST_FOR
        struct {
            dynamic_buffer_t iter_name;  // int i '<-'
            for_range_kind_t range_kind; // FOR_RANGE_TO or FOR_RANGE_UNTIL
            node_AST_t *start_expr;      // expression following agter '<-'
            node_AST_t *end_expr;        // expression following agter 'to' / 'until'
            node_AST_t *step_expr;       // expression following agter 'by' (nebo NULL)
            node_AST_t *first_guard;     // list of guards 'if' (via ->next)
            node_AST_t *body;            // body of the cycle construct 'do'
        } for_stmt;

        // 13. AST_MATCH
        struct {
            node_AST_t *tested_expr; // expression to be matched just before the keyword 'match'
            node_AST_t *first_case;  // list of AST_CASE_BRANCH (via ->next)
        } match_stmt;

        // 14. AST_CASE_BRANCH
        struct {
            case_pattern_kind_t pat_kind;
            dynamic_buffer_t ident_name;   // name of variable (TYPED_VAR) or of class (DESTRUCT)
            semantic_datatype_t *pat_type; // Type when it is CASE_PAT_TYPED_VAR
            node_AST_t *pat_node;          //  AST_LITERAL node or AST_IPS_STRING node
            node_AST_t *first_destruct_id; // list of AST_IDENTIFIER from guts() (via ->next)
            node_AST_t *first_guard;       // list of guard expresisons (via ->next)
            node_AST_t *body_expr;         // expression after '=>'
        } case_branch;

        // 15. AST_BIN_OP (uses token types)
        struct {
            token_type_t op_type; // TT_OPERATOR or TT_BOOL_OPERATOR
            union {
                operator_t op;           // OP_MUL, OP_DIV, OP_PLUS, OP_MINUS ( tokens.h)
                bool_operator_t bool_op; // BOP_LT, BOP_LTE, BOP_GT, BOP_GTE, BOP_EQ, BOP_NE... ( tokens.h)
            };
            node_AST_t *left;
            node_AST_t *right;
        } bin_op;

        // 16. AST_UNARY_OP (tokens.h!)
        struct {
            token_type_t op_type; // TT_OPERATOR or TT_BOOL_OPERATOR
            union {
                operator_t op;           // OP_UNARY_PLUS, OP_UNARY_MINUS ( tokens.h)
                bool_operator_t bool_op; // BOP_NOT ( '!')
            };
            node_AST_t *operand;
        } unary_op;

        // 17. AST_IDENTIFIER
        struct {
            dynamic_buffer_t name;
        } ident;

        // 18. AST_FUNC_CALL
        struct {
            dynamic_buffer_t func_name;
            node_AST_t *first_arg; // list of arguments -> argument() (via ->next)
        } func_call;

        // 19. AST_MEMBER_ACCESS (dot_func_call_part)
        struct {
            node_AST_t *target;           // expression right before '.'
            dynamic_buffer_t member_name; // id following after dot
            bool has_parens;              // true, if params followed after id (...)
            node_AST_t *first_arg;        // Aarguments inside of param brackets (via ->next) or NULL
        } member_access;

        // AST_CLASS_CONSTRUCT - class constructor, like 'x: Point = Point(1, 2)'
        struct {
            dynamic_buffer_t class_name;
            node_AST_t *first_arg; // list of arguments -> argument() (via ->next)
        } class_construct;

        // AST_CLASS_ACCESS - class object access, such as 'point.x', where 'case class Point(x: Int, y: Int)'
        struct {
            node_AST_t *expr; // expression before the access ('pnt' in 'pnt.x', 'Point(10, 20)' in 'Point(10, 20).y')
            unsigned data_index; // the index of the data (in 'Point(x, y)' -> 'pnt.y' -> 1)
            // datatype is in this->semantic_type (for code gen)
        } class_access;

        // 20. AST_LITERAL (uses literal_t from tokens.h)
        struct {
            literal_t lit; // contains lit_type (LT_INT..LT_UNIT) a unification of values
        } literal;

        // 21. AST_IPS_STRING (celý interpolovaný řetězec s"...")
        struct {
            node_AST_t *first_part; // Chained parts of IPS (AST_IPS_TEXT_PART, AST_IDENTIFIER, expressions)
        } ips_string;

        // 22. AST_IPS_TEXT_PART (TT_IPS_STRING_LITERAL uvnitř s"...")
        struct {
            char *text; // value from Token->value.interps_str_lit
        } ips_text;

        // 23. AST_CAST_INT2FLOAT
        struct {
            node_AST_t *operand;
        } cast;

        // 24. AST_RETURN
        struct {
            node_AST_t *expression;
        } _return;
    } as;
};

// ============================================================================
// 4. FUNCTION DECLARATIONS TO USE WHEN WORKING WITH AST (implemented in ast.c)
// ============================================================================

/**
 * @brief handles allocation errors
 */
node_AST_t *ast_node_create(ast_node_type_t type);

/**
 * @brief Allocates and initializes a new semantic_datatype_t
 *
 * @return semantic_datatype_t* allocated datatype
 *
 * @todo this doesn't have to be another allocation - but the way this header is, it would be complicated rewrite
 */
semantic_datatype_t *ast_type_create();

// creates AST_LITERAL node and and sets eval_type according to lit.lit_type!
node_AST_t *ast_create_literal_node(literal_t lit);

// copys identifier from Token->value.identifier on stack
dynamic_buffer_t string_pointer_provider(token_t *Token);

// Connects node to the end of linked list
void ast_append_node(node_AST_t **head, node_AST_t *new_node);

/**
 * @brief Adds a single class identifier to semantic_datatype
 *
 * @param type semantic datatype to add the identifier to
 * @param class_id class identifier
 * @return true everything went as expected
 * @return false allocation failure
 *
 * @pre if class_id is a shared pointer, maybe strdup it
 */
bool ast_type_add_class_id(semantic_datatype_t *type, char *class_id);

/**
 * @brief Adds base_type to type
 *
 * @param type semantic datatype to add base_type to
 * @param base_type datatype_t (macro) type to add
 */
void ast_type_add_base_type(semantic_datatype_t *type, datatype_t base_type);

// memory free (used even in stack_free in expression.c)
void ast_node_free(node_AST_t *node);
void ast_type_free(semantic_datatype_t *type);

// TODO doc
bool ast_type_alloc_class_types(semantic_datatype_t *type);
bool ast_type_add_class_type(semantic_datatype_t *type, datatype_vector_t *dt_vec, size_t idx);

#endif // IFJ26_AST_H