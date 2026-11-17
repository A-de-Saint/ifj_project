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
#include "util.h" //for vector_t
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct node_AST node_AST_t;

// ============================================================================
// 1. DATOVÉ TYPY (pro Of_Type, Data_Type a sémantickou analýzu)
// ============================================================================

#ifndef CLANKER_VERSION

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
    return *((char **)(vector_get_data(&class_ids_vector, idx)));
}

static inline bool class_ids_vector_add(class_ids_vector_t *class_ids_vector, dynamic_buffer_t *data)
{
    return vector_add(&class_ids_vector, (void *)(data));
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

    // this union is represented by an array of identifiers (filled in by syntax)
    // semantics then take the identifiers and turn them into class_info array
    struct {
        class_ids_vector_t class_ids;       // this one is for syntax
        semantic_class_type_t *class_types; // this one is for semantics (and code generator)
    } class_types;
};

#else

typedef enum {
    SEM_TYPE_UNKNOWN = 0, // Výchozí stav před sémantikou (u neterminálů/výrazů)
    SEM_TYPE_INT,         // K_INT / LT_INT
    SEM_TYPE_DOUBLE,      // K_DOUBLE / LT_DOUBLE
    SEM_TYPE_STRING,      // K_STRING / LT_STRING
    SEM_TYPE_BOOL,        // K_BOOLEAN / LT_BOOL
    SEM_TYPE_UNIT,        // K_UNIT / LT_UNIT
    //& CUSTOM questionable
    SEM_TYPE_CUSTOM // TT_IDENTIFIER v Is_Data_Type (type alias / case class)
} sem_base_type_t;

//& fix - custom f______ algebdt s___
struct semantic_datatype {
    sem_base_type_t base;
    char *custom_name; // Vyplněno, pokud base == SEM_TYPE_CUSTOM
    //& questionable
    semantic_datatype_t *next_union_type; // Další typ při sjednocení přes TT_UNION_BAR ('|')
};

#endif

// ============================================================================
// 2. POMOCNÉ ENUMY PRO KONSTRUKCE ZE SYNTACTIC_ANALYSIS.C
// ============================================================================
typedef enum {
    VAR_KIND_VAL = 0, // K_VAL (neměnná hodnota)
    VAR_KIND_VAR      // K_VAR (měnitelná proměnná)
} var_kind_t;

typedef enum {
    FOR_RANGE_TO = 0, // TT_FOR_TO
    FOR_RANGE_UNTIL,  // TT_FOR_UNTIL
    FOR_RANGE_BY
} for_range_kind_t;

//& rename
typedef enum {
    CASE_PAT_WILDCARD = 0, // TT_UNDERSCORE ('_')
    CASE_PAT_LITERAL,      // TT_LITERAL
    CASE_PAT_TYPED_VAR,    // TT_IDENTIFIER + TT_COLON + Data_Type
    CASE_PAT_CONSTRUCT     // TT_IDENTIFIER + '(' + guts() + ')'
} case_pattern_kind_t;

typedef enum {
    // Top-level konstrukce (Analysis, Phase_1)
    AST_PROGRAM = 0,
    AST_FUN_DECL,   // Fun_Decl, @main i metody uvnitř Extension
    AST_EXTENSION,  // Extension (hlavička + seznam metod)
    AST_CASE_CLASS, // case_class
    AST_TYPE_ALIAS, // Type (type id = ...)
    AST_PARAM,      // Parameter (parametr funkce nebo pole v case_class)

    // Těla a příkazy (body, body_normal, body_forced, body_on_line)
    AST_BLOCK,       // Posloupnost příkazů v těle
    AST_VAR_DECL,    // val / var deklarace
    AST_ASSIGN,      // id = expression
    AST_IF,          // if (v body_on_line i if_forced_else)
    AST_WHILE,       // while_function + body
    AST_FOR,         // for_function + body
    AST_MATCH,       // MATCH_OPT + match
    AST_CASE_BRANCH, // Jedna větev v case_loop
    AST_RETURN,      // Return and following expression

    // Výrazy a atomy (expression, PSA, atom, identif_tail, dot_func_call_part)
    AST_BIN_OP,        // Binární operátor z PSA redukce
    AST_UNARY_OP,      // Unární +, -, ! z atom()
    AST_IDENTIFIER,    // Samotný identifikátor (proměnná nebo položka v guts)
    AST_FUNC_CALL,     // Volání funkce id(arg1, arg2, ...)
    AST_MEMBER_ACCESS, // Tečková notace: target.member nebo target.method(args)
    AST_LITERAL,       // TT_LITERAL nebo prázdné závorky () -> LT_UNIT
    AST_IPS_STRING,    // Interpolovaný řetězec s"..." z IPS_string()
    AST_IPS_TEXT_PART, // Textová část TT_IPS_STRING_LITERAL uvnitř s"..."

    // Pomocný uzel pro sémantiku (implicitní přetypování Int -> Double pro 3AC)
    AST_CAST_INT2FLOAT
} ast_node_type_t;

// ============================================================================
// 3. HLAVNÍ STRUKTURA UZLU (node_AST_t)
// ============================================================================
struct node_AST {
    ast_node_type_t type;
#ifdef CLANKER_VERSION
    semantic_datatype_t *eval_type; // Výsledný datový typ uzlu (pro sémantiku a 3AC)
#else
    semantic_datatype_t *semantic_type; // This does not have to be on the heap
#endif

    // Univerzální ukazatel na dalšího sourozence ve spojovém seznamu
    node_AST_t *next;

    union {
        // 1. AST_PROGRAM
        struct {
            node_AST_t *first_decl; // Spojový seznam top-level deklarací (přes ->next)
        } program;

        // 2. AST_FUN_DECL (Fun_Decl, @main, Extension_One_Line_no_DEF)
        struct {
            bool is_main;                  // true pro @main
            bool has_param_parens;         // u extension metod rozliší 'def f =' od 'def f() ='
            dynamic_buffer_t name;         // Název funkce
            node_AST_t *first_param;       // Seznam AST_PARAM (přes ->next)
            semantic_datatype_t *ret_type; // Návratový typ z Of_Type (NULL, pokud chybí)
            node_AST_t *body;              // AST_BLOCK z funkce body()
        } fun_decl;

        // 3. AST_EXTENSION
        struct {
            dynamic_buffer_t recv_name;     // Identifikátor v 'extension (id: Type)'
            semantic_datatype_t *recv_type; // Typ z Of_Type v hlavičce extension
            node_AST_t *first_method;       // Seznam AST_FUN_DECL (přes ->next)
        } extension;

        // 4. AST_CASE_CLASS
        struct {
            dynamic_buffer_t name;
            node_AST_t *first_field; // Seznam AST_PARAM z Parameter() (přes ->next)
        } case_class;

        // 5. AST_TYPE_ALIAS
        struct {
            dynamic_buffer_t alias_name;
            semantic_datatype_t *target_type; // Zřetězené typy z Data_Type()
        } type_alias;

        // 6. AST_PARAM
        struct {
            dynamic_buffer_t name;
            semantic_datatype_t *data_type;
        } param;

        // 7. AST_BLOCK
        struct {
            node_AST_t *first_stmt; // Seznam příkazů v bloku (přes ->next)
        } block;

        // 8. AST_VAR_DECL
        struct {
            var_kind_t kind; // VAR_KIND_VAL (K_VAL) nebo VAR_KIND_VAR (K_VAR)
            dynamic_buffer_t name;
            semantic_datatype_t *declared_type; // Typ z Of_Type (NULL, pokud nebyl zadán)
            node_AST_t *init_expr;              // Výraz za '='
        } var_decl;

        // 9. AST_ASSIGN
        struct {
            dynamic_buffer_t target_name;
            node_AST_t *expr;
        } assign;

        // 10. AST_IF
        struct {
            bool is_expression; // true, pokud pochází z if_forced_else
            node_AST_t *cond;
            node_AST_t *then_body; // AST_BLOCK
            node_AST_t *else_body; // AST_BLOCK nebo NULL
        } if_stmt;

        // 11. AST_WHILE
        struct {
            node_AST_t *cond;
            node_AST_t *body;
        } while_stmt;

        // 12. AST_FOR
        struct {
            dynamic_buffer_t iter_name;  // Řídicí proměnná před '<-'
            for_range_kind_t range_kind; // FOR_RANGE_TO nebo FOR_RANGE_UNTIL
            node_AST_t *start_expr;      // Výraz za '<-'
            node_AST_t *end_expr;        // Výraz za 'to' / 'until'
            node_AST_t *step_expr;       // Výraz za 'by' (nebo NULL)
            node_AST_t *first_guard;     // Seznam podmínek za 'if' (přes ->next)
            node_AST_t *body;            // Tělo cyklu za 'do'
        } for_stmt;

        // 13. AST_MATCH
        struct {
            node_AST_t *tested_expr; // Výraz před klíčovým slovem 'match'
            node_AST_t *first_case;  // Seznam AST_CASE_BRANCH (přes ->next)
        } match_stmt;

        // 14. AST_CASE_BRANCH
        struct {
            case_pattern_kind_t pat_kind;
            dynamic_buffer_t ident_name;   // Jméno proměnné (TYPED_VAR) nebo třídy (DESTRUCT)
            semantic_datatype_t *pat_type; // Typ u CASE_PAT_TYPED_VAR
            node_AST_t *pat_node;          // Uzel AST_LITERAL nebo AST_IPS_STRING
            node_AST_t *first_destruct_id; // Seznam AST_IDENTIFIER z guts() (přes ->next)
            node_AST_t *first_guard;       // Seznam guard výrazů (přes ->next)
            node_AST_t *body_expr;         // Výraz za '=>'
        } case_branch;

        // 15. AST_BIN_OP (využívá přímo typy z tokens.h!)
        struct {
            token_type_t op_type; // TT_OPERATOR nebo TT_BOOL_OPERATOR
            union {
                operator_t op;           // OP_MUL, OP_DIV, OP_PLUS, OP_MINUS (z tokens.h)
                bool_operator_t bool_op; // BOP_LT, BOP_LTE, BOP_GT, BOP_GTE, BOP_EQ, BOP_NE... (z tokens.h)
            };
            node_AST_t *left;
            node_AST_t *right;
        } bin_op;

        // 16. AST_UNARY_OP (využívá přímo typy z tokens.h!)
        struct {
            token_type_t op_type; // TT_OPERATOR nebo TT_BOOL_OPERATOR
            union {
                operator_t op;           // OP_UNARY_PLUS, OP_UNARY_MINUS (z tokens.h)
                bool_operator_t bool_op; // BOP_NOT (pro '!')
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
            node_AST_t *first_arg; // Seznam argumentů z argument() (přes ->next)
        } func_call;

        // 19. AST_MEMBER_ACCESS (dot_func_call_part)
        struct {
            node_AST_t *target;           // Výraz před tečkou '.'
            dynamic_buffer_t member_name; // Identifikátor za tečkou
            bool has_parens;              // true, pokud za jménem následovaly závorky (...)
            node_AST_t *first_arg;        // Argumenty v závorkách (přes ->next) nebo NULL
        } member_access;

        // 20. AST_LITERAL (využívá přímo literal_t z tokens.h!)
        struct {
            literal_t lit; // Obsahuje lit_type (LT_INT..LT_UNIT) a unii hodnot
        } literal;

        // 21. AST_IPS_STRING (celý interpolovaný řetězec s"...")
        struct {
            node_AST_t *first_part; // Zřetězené části (AST_IPS_TEXT_PART, AST_IDENTIFIER, výrazy)
        } ips_string;

        // 22. AST_IPS_TEXT_PART (TT_IPS_STRING_LITERAL uvnitř s"...")
        struct {
            char *text; // Hodnota z Token->value.interps_str_lit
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
// 4. DEKLARACE FUNKCÍ PRO PRÁCI S AST (v ast.c)
// ============================================================================

/**
 * @brief handles allocation errors 
 */
node_AST_t *ast_node_create(ast_node_type_t type);
#ifdef CLANKER_VERSION
semantic_datatype_t *ast_type_create(sem_base_type_t base, const char *custom_name);
#else

/**
 * @brief Allocates and initializes a new semantic_datatype_t
 *
 * @return semantic_datatype_t* allocated datatype
 *
 * @todo this doesn't have to be another allocation - but the way this header is, it would be complicated rewrite
 */
semantic_datatype_t *ast_type_create();

#endif

// Vytvoří uzel AST_LITERAL a rovnou mu nastaví eval_type podle lit.lit_type!
node_AST_t *ast_create_literal_node(literal_t lit);

// Zkopíruje řetězec z Token->value.identifier na haldu
dynamic_buffer_t string_pointer_provider(token_t *Token);

// Připojí uzel/typ na konec spojového seznamu
void ast_append_node(node_AST_t **head, node_AST_t *new_node);
#ifdef CLANKER_VERSION
void ast_append_type(semantic_datatype_t **head, semantic_datatype_t *new_type);
#else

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
bool ast_type_add_class_id(semantic_datatype_t *type, dynamic_buffer_t class_id);

/**
 * @brief Adds base_type to type
 *
 * @param type semantic datatype to add base_type to
 * @param base_type datatype_t (macro) type to add
 */
void ast_type_add_base_type(semantic_datatype_t *type, datatype_t base_type);

#endif

// Uvolnění paměti (voláno i ve stack_free v expression.c)
void ast_node_free(node_AST_t *node);
void ast_type_free(semantic_datatype_t *type);

// TODO doc
bool ast_type_alloc_class_types(semantic_datatype_t *type);
bool ast_type_add_class_type(semantic_datatype_t *type, datatype_vector_t *dt_vec, size_t idx);

#endif // IFJ26_AST_H