#ifndef IFJ26_AST_H
#define IFJ26_AST_H

#include <stdbool.h>
#include <stddef.h>
#include "tokens.h"

typedef struct node_AST node_AST_t;
typedef struct ast_type_info ast_type_info_t;

// ============================================================================
// 1. DATOVÉ TYPY (pro Of_Type, Data_Type a sémantickou analýzu)
// ============================================================================
typedef enum {
    SEM_TYPE_UNKNOWN = 0, // Výchozí stav před sémantikou
    SEM_TYPE_INT,         // K_INT
    SEM_TYPE_DOUBLE,      // K_DOUBLE
    SEM_TYPE_STRING,      // K_STRING
    SEM_TYPE_BOOL,        // K_BOOLEAN
    SEM_TYPE_UNIT,        // K_UNIT nebo ()
    SEM_TYPE_NULL,
    SEM_TYPE_CUSTOM       // TT_IDENTIFIER v Is_Data_Type (type alias / case class)
} sem_base_type_t;

struct ast_type_info {
    sem_base_type_t base;
    char *custom_name;                // Vyplněno, pokud base == SEM_TYPE_CUSTOM
    ast_type_info_t *next_union_type; // Řetězení přes TT_UNION_BAR ('|') v Data_Type
};

// ============================================================================
// 2. POMOCNÉ ENUMY PRO KONSTRUKCE Z SYNTACTIC_ANALYSIS.C
// ============================================================================
typedef enum {
    VAR_KIND_VAL,         // K_VAL (neměnná)
    VAR_KIND_VAR          // K_VAR (proměnná)
} var_kind_t;

typedef enum {
    FOR_RANGE_TO,         // TT_FOR_TO (včetně horní meze)
    FOR_RANGE_UNTIL       // TT_FOR_UNTIL (bez horní meze)
} for_range_kind_t;

typedef enum {
    CASE_PAT_WILDCARD,    // case _ =>
    CASE_PAT_LITERAL,     // case 42 =>
    CASE_PAT_IPS,         // case s"..." =>
    CASE_PAT_TYPED_VAR,   // case id : DataType =>
    CASE_PAT_DESTRUCT     // case ClassName(id1, id2) => (z funkce guts)
} case_pattern_kind_t;

typedef enum {
    // Top-level konstrukce (Analysis, Phase_1)
    AST_PROGRAM,
    AST_FUN_DECL,         // Fun_Decl, @main i metody uvnitř Extension
    AST_EXTENSION,        // Extension (obsahuje seznam metod)
    AST_CASE_CLASS,       // case_class
    AST_TYPE_ALIAS,       // Type (type id = ...)
    AST_PARAM,            // Parameter (parametr funkce nebo pole v case_class)

    // Těla a příkazy (body, body_normal, body_forced, body_on_line)
    AST_BLOCK,            // Posloupnost příkazů v těle
    AST_VAR_DECL,         // val / var deklarace
    AST_ASSIGN,           // id = expression
    AST_IF,               // if (v body_on_line i if_forced_else)
    AST_WHILE,            // while_function + body
    AST_FOR,              // for_function + body
    AST_MATCH,            // MATCH_OPT + match
    AST_CASE_BRANCH,      // Jedna větev v case_loop

    // Výrazy a atomy (expression, PSA, atom, identif_tail, dot_func_call_part)
    AST_BIN_OP,           // Binární operátor z PSA redukce
    AST_UNARY_OP,         // Unární +, -, ! z atom()
    AST_IDENTIFIER,       // Samotný identifikátor (proměnná nebo název v guts)
    AST_FUNC_CALL,        // Volání funkce id(arg1, arg2, ...)
    AST_MEMBER_ACCESS,    // Tečková notace: target.member nebo target.method(args)
    AST_LITERAL,          // TT_LITERAL nebo prázdné závorky () jako Unit
    AST_IPS_STRING,       // Interpolovaný řetězec z IPS_string()

    // Pomocný uzel pro sémantiku (implicitní přetypování Int -> Double pro 3AC)
    AST_CAST_INT2FLOAT
} ast_node_type_t;

// ============================================================================
// 3. HLAVNÍ STRUKTURA UZLU (node_AST_t)
// ============================================================================
struct node_AST {
    ast_node_type_t type;
    ast_type_info_t *eval_type; // Výsledný typ uzlu (pro sémantiku a 3AC)

    // Univerzální spojový seznam pro sourozence na stejné úrovni:
    // - další top-level deklarace v Phase_1
    // - další parametr v Parameter()
    // - další příkaz v body_normal()
    // - další argument v argument()
    // - další guard (if) ve for_function() nebo case_loop()
    // - další case větev v case_loop()
    // - další část interpolovaného stringu v IPS_string()
    node_AST_t *next;

    union {
        // 1. AST_PROGRAM (kořen celého stromu vrácený z Analysis)
        struct {
            node_AST_t *first_decl; // Spojový seznam deklarací z Phase_1 a @main
        } program;

        // 2. AST_FUN_DECL (Fun_Decl, @main, Extension_One_Line_no_DEF)
        struct {
            bool is_main;              // true pro @main
            bool has_param_parens;     // u extension metod rozliší 'def f =' od 'def f() ='
            char *name;                // Název funkce
            node_AST_t *first_param;   // Seznam AST_PARAM přes ->next
            ast_type_info_t *ret_type; // Návratový typ z Of_Type (NULL, pokud chybí)
            node_AST_t *body;          // AST_BLOCK z funkce body()
        } fun_decl;

        // 3. AST_EXTENSION (Extension + Extension_Multiple_NL / SEMI)
        struct {
            char *recv_name;            // Identifikátor v 'extension (id: Type)'
            ast_type_info_t *recv_type; // Typ z Of_Type v hlavičce extension
            node_AST_t *first_method;   // Seznam AST_FUN_DECL přes ->next
        } extension;

        // 4. AST_CASE_CLASS (case_class)
        struct {
            char *name;
            node_AST_t *first_field;   // Seznam AST_PARAM z Parameter() přes ->next
        } case_class;

        // 5. AST_TYPE_ALIAS (Type)
        struct {
            char *alias_name;
            ast_type_info_t *target_type; // Zřetězené typy z Data_Type()
        } type_alias;

        // 6. AST_PARAM (Parameter)
        struct {
            char *name;
            ast_type_info_t *data_type;
        } param;

        // 7. AST_BLOCK (body, body_normal, body_forced)
        struct {
            node_AST_t *first_stmt;    // Seznam příkazů v bloku přes ->next
        } block;

        // 8. AST_VAR_DECL (K_VAL / K_VAR v body_on_line)
        struct {
            var_kind_t kind;           // VAR_KIND_VAL nebo VAR_KIND_VAR
            char *name;
            ast_type_info_t *declared_type; // Typ z Of_Type (NULL, pokud nebyl zadán)
            node_AST_t *init_expr;     // Výraz za '='
        } var_decl;

        // 9. AST_ASSIGN (id = expression v body_on_line)
        struct {
            char *target_name;
            node_AST_t *expr;
        } assign;

        // 10. AST_IF (K_IF v body_on_line a if_forced_else)
        struct {
            bool is_expression;        // true, pokud pochází z if_forced_else
            node_AST_t *cond;
            node_AST_t *then_body;     // AST_BLOCK
            node_AST_t *else_body;     // AST_BLOCK nebo NULL (pokud else chybí)
        } if_stmt;

        // 11. AST_WHILE (while_function + body)
        struct {
            node_AST_t *cond;
            node_AST_t *body;
        } while_stmt;

        // 12. AST_FOR (for_function + body)
        struct {
            char *iter_name;            // Řídicí proměnná před '<-'
            for_range_kind_t range_kind;// FOR_RANGE_TO nebo FOR_RANGE_UNTIL
            node_AST_t *start_expr;     // Výraz za '<-'
            node_AST_t *end_expr;       // Výraz za 'to' / 'until'
            node_AST_t *step_expr;      // Výraz za 'by' (nebo NULL)
            node_AST_t *first_guard;    // Seznam podmínek za 'if' zřetězených přes ->next
            node_AST_t *body;           // Tělo cyklu za 'do'
        } for_stmt;

        // 13. AST_MATCH (MATCH_OPT + match)
        struct {
            node_AST_t *tested_expr;   // Výraz před klíčovým slovem 'match'
            node_AST_t *first_case;    // Seznam AST_CASE_BRANCH přes ->next
        } match_stmt;

        // 14. AST_CASE_BRANCH (case_loop + guts)
        struct {
            case_pattern_kind_t pat_kind;
            char *ident_name;          // Jméno proměnné (TYPED_VAR) nebo třídy (DESTRUCT)
            ast_type_info_t *pat_type; // Typ u CASE_PAT_TYPED_VAR
            node_AST_t *pat_node;      // Literál (CASE_PAT_LITERAL) nebo IPS (CASE_PAT_IPS)
            node_AST_t *first_destruct_id; // Seznam AST_IDENTIFIER z funkce guts() přes ->next
            node_AST_t *first_guard;   // Seznam guard výrazů (while K_IF) přes ->next
            node_AST_t *body_expr;     // Výraz za '=>'
        } case_branch;

        // 15. AST_BIN_OP (PSA redukce binárních operátorů)
        struct {
            token_type_t op_token_type;// TT_OPERATOR, TT_BOOL_OPERATOR, TT_REL_OPERATOR...
            operator_type_t arith_op;  // OP_PLUS, OP_MINUS, OP_MUL, OP_DIV...
            node_AST_t *left;
            node_AST_t *right;
        } bin_op;

        // 16. AST_UNARY_OP (unární operátory v atom())
        struct {
            bool is_bool_not;          // true pro BOP_NOT ('!'), false pro unární +/-
            operator_type_t unary_op;  // OP_UNARY_MINUS nebo OP_UNARY_PLUS
            node_AST_t *operand;
        } unary_op;

        // 17. AST_IDENTIFIER (proměnná ve výrazu nebo položka v guts)
        struct {
            char *name;
        } ident;

        // 18. AST_FUNC_CALL (volání id(args) z identif_tail)
        struct {
            char *func_name;
            node_AST_t *first_arg;     // Seznam výrazů z argument() přes ->next
        } func_call;

        // 19. AST_MEMBER_ACCESS (dot_func_call_part: target.member nebo target.method(args))
        struct {
            node_AST_t *target;        // Objekt/výraz před tečkou '.'
            char *member_name;         // Identifikátor za tečkou
            bool has_parens;           // true, pokud za jménem následovaly závorky (...)
            node_AST_t *first_arg;     // Argumenty v závorkách přes ->next (nebo NULL)
        } member_access;

        // 20. AST_LITERAL (TT_LITERAL nebo () Unit)
        struct {
            bool is_unit;              // true pro prázdné závorky () v atom()
            token_value_t value;       // Hodnota literálu z tokenu
        } literal;

        // 21. AST_IPS_STRING (IPS_string)
        struct {
            node_AST_t *first_part;    // Části (AST_LITERAL, AST_IDENTIFIER, výrazy) přes ->next
        } ips_string;

        // 22. AST_CAST_INT2FLOAT (vkládá až sémantická analýza)
        struct {
            node_AST_t *operand;
        } cast;
    } as;
};

// ============================================================================
// 4. FUNKCE PRO PRÁCI S AST
// ============================================================================
node_AST_t *ast_node_create(ast_node_type_t type);
ast_type_info_t *ast_type_create(sem_base_type_t base, const char *custom_name);

// Pomocná funkce pro duplikaci řetězce z tvého dynamic_bufferu v Token->value.identifier
char *ast_strdup_from_token(token_t *Token);

// Řetězení seznamů (připojí prvek na konec spojového seznamu)
void ast_append_node(node_AST_t **head, node_AST_t *new_node);
void ast_append_type(ast_type_info_t **head, ast_type_info_t *new_type);

// Uvolnění paměti (kompatibilní s tvým stack_free v expression.c)
void ast_node_free(node_AST_t *node);
void ast_type_free(ast_type_info_t *type);

#endif // IFJ26_AST_H