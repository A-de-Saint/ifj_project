/**
 * @file ast.h
 * @authors Jindřich Sedláček [xsedlaj00]
 * @brief Header for abstract syntax tree used by semanthic and code generation
 * @date 2026-11-11
 */

/*
AI (LLM) usage:
    AI was used for consulting and generating the Abstract syntax tree structure. 
    * prompts: [synthactic_analysis.h|.c , expression.h|.c,tokens.h inserted] 
    " Ahoj, mám syntaktický analyzátor, a v něm chci generovat AST který následně bude používat sémantická analyza, takže by měl obsahovat tokeny? Nebo by stačilo aby obsahoval data tokenů?
    A taky bych potřeboval aby se z něj potom hezky generoval výsledný kód podobný 3adresnemu kodu. Jak by měla taková výsledná struktura vypadat. Klidně si zjisti kontext mých ostatních konverzací na téma syntaktické analyzy ať jsi co nejvíc v obraze, o co konkrétně mi jde. "
    
    "A ten strom by asi měl být extern struktura, která bude obsahovat na začátku ukazatel na empty node , a postupně se rozrustat. Zároveň.. kolik synů může mít každý node. Není jich poměrně hodně? "
    
    "A teď po tomhle našem povídání mi napiš podrobný návod jak mám udělat tu strukturu Ast. Sežeň si informace o mém projektu z předchozích konverzací. Buď velmi pečlivý. A zkus respektovat jak už jsem nazval ast části v expression.c a .h. "
    
    " Hele pro jistotu to udelej jeste jednou aby sis byl 100 procentne jisty ze mas postihnute vse ze syntakticke analyzy.
    A to ze generujes kod je fajn, klidne ho zase vygeneruj, ale hlavne navod na implementaci, Navod jak tu structuru udelat " 
    
    " Hele nevim kdes sebral operator type_t, Tady mas soubor Tokens.h a expression .h a operator_type_t se zbav nebo ho definuj "[Google Gemini Argon Highest]
        points taken (everything written manually):
            - use "///" for inline comments (better for Doxygen)
            - add include guard (#ifndef TOKENS_H ...)
*/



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
    SEM_TYPE_UNKNOWN = 0, // Výchozí stav před sémantikou (u neterminálů/výrazů)
    SEM_TYPE_INT,         // K_INT / LT_INT
    SEM_TYPE_DOUBLE,      // K_DOUBLE / LT_DOUBLE
    SEM_TYPE_STRING,      // K_STRING / LT_STRING
    SEM_TYPE_BOOL,        // K_BOOLEAN / LT_BOOL
    SEM_TYPE_UNIT,        // K_UNIT / LT_UNIT
    SEM_TYPE_CUSTOM       // TT_IDENTIFIER v Is_Data_Type (type alias / case class)
} sem_base_type_t;

struct ast_type_info {
    sem_base_type_t base;
    char *custom_name;                // Vyplněno, pokud base == SEM_TYPE_CUSTOM
    ast_type_info_t *next_union_type; // Další typ při sjednocení přes TT_UNION_BAR ('|')
};

// ============================================================================
// 2. POMOCNÉ ENUMY PRO KONSTRUKCE ZE SYNTACTIC_ANALYSIS.C
// ============================================================================
typedef enum {
    VAR_KIND_VAL = 0,     // K_VAL (neměnná hodnota)
    VAR_KIND_VAR          // K_VAR (měnitelná proměnná)
} var_kind_t;

typedef enum {
    FOR_RANGE_TO = 0,     // TT_FOR_TO
    FOR_RANGE_UNTIL       // TT_FOR_UNTIL
} for_range_kind_t;

typedef enum {
    CASE_PAT_WILDCARD = 0,// TT_UNDERSCORE ('_')
    CASE_PAT_LITERAL,     // TT_LITERAL
    CASE_PAT_IPS,         // TT_IPS_START (s"...")
    CASE_PAT_TYPED_VAR,   // TT_IDENTIFIER + TT_COLON + Data_Type
    CASE_PAT_DESTRUCT     // TT_IDENTIFIER + '(' + guts() + ')'
} case_pattern_kind_t;

typedef enum {
    // Top-level konstrukce (Analysis, Phase_1)
    AST_PROGRAM = 0,
    AST_FUN_DECL,         // Fun_Decl, @main i metody uvnitř Extension
    AST_EXTENSION,        // Extension (hlavička + seznam metod)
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
    AST_IDENTIFIER,       // Samotný identifikátor (proměnná nebo položka v guts)
    AST_FUNC_CALL,        // Volání funkce id(arg1, arg2, ...)
    AST_MEMBER_ACCESS,    // Tečková notace: target.member nebo target.method(args)
    AST_LITERAL,          // TT_LITERAL nebo prázdné závorky () -> LT_UNIT
    AST_IPS_STRING,       // Interpolovaný řetězec s"..." z IPS_string()
    AST_IPS_TEXT_PART,    // Textová část TT_IPS_STRING_LITERAL uvnitř s"..."

    // Pomocný uzel pro sémantiku (implicitní přetypování Int -> Double pro 3AC)
    AST_CAST_INT2FLOAT
} ast_node_type_t;

// ============================================================================
// 3. HLAVNÍ STRUKTURA UZLU (node_AST_t)
// ============================================================================
struct node_AST {
    ast_node_type_t type;
    ast_type_info_t *eval_type; // Výsledný datový typ uzlu (pro sémantiku a 3AC)

    // Univerzální ukazatel na dalšího sourozence ve spojovém seznamu
    node_AST_t *next;

    union {
        // 1. AST_PROGRAM
        struct {
            node_AST_t *first_decl; // Spojový seznam top-level deklarací (přes ->next)
        } program;

        // 2. AST_FUN_DECL (Fun_Decl, @main, Extension_One_Line_no_DEF)
        struct {
            bool is_main;              // true pro @main
            bool has_param_parens;     // u extension metod rozliší 'def f =' od 'def f() ='
            char *name;                // Název funkce
            node_AST_t *first_param;   // Seznam AST_PARAM (přes ->next)
            ast_type_info_t *ret_type; // Návratový typ z Of_Type (NULL, pokud chybí)
            node_AST_t *body;          // AST_BLOCK z funkce body()
        } fun_decl;

        // 3. AST_EXTENSION
        struct {
            char *recv_name;            // Identifikátor v 'extension (id: Type)'
            ast_type_info_t *recv_type; // Typ z Of_Type v hlavičce extension
            node_AST_t *first_method;   // Seznam AST_FUN_DECL (přes ->next)
        } extension;

        // 4. AST_CASE_CLASS
        struct {
            char *name;
            node_AST_t *first_field;   // Seznam AST_PARAM z Parameter() (přes ->next)
        } case_class;

        // 5. AST_TYPE_ALIAS
        struct {
            char *alias_name;
            ast_type_info_t *target_type; // Zřetězené typy z Data_Type()
        } type_alias;

        // 6. AST_PARAM
        struct {
            char *name;
            ast_type_info_t *data_type;
        } param;

        // 7. AST_BLOCK
        struct {
            node_AST_t *first_stmt;    // Seznam příkazů v bloku (přes ->next)
        } block;

        // 8. AST_VAR_DECL
        struct {
            var_kind_t kind;           // VAR_KIND_VAL (K_VAL) nebo VAR_KIND_VAR (K_VAR)
            char *name;
            ast_type_info_t *declared_type; // Typ z Of_Type (NULL, pokud nebyl zadán)
            node_AST_t *init_expr;     // Výraz za '='
        } var_decl;

        // 9. AST_ASSIGN
        struct {
            char *target_name;
            node_AST_t *expr;
        } assign;

        // 10. AST_IF
        struct {
            bool is_expression;        // true, pokud pochází z if_forced_else
            node_AST_t *cond;
            node_AST_t *then_body;     // AST_BLOCK
            node_AST_t *else_body;     // AST_BLOCK nebo NULL
        } if_stmt;

        // 11. AST_WHILE
        struct {
            node_AST_t *cond;
            node_AST_t *body;
        } while_stmt;

        // 12. AST_FOR
        struct {
            char *iter_name;            // Řídicí proměnná před '<-'
            for_range_kind_t range_kind;// FOR_RANGE_TO nebo FOR_RANGE_UNTIL
            node_AST_t *start_expr;     // Výraz za '<-'
            node_AST_t *end_expr;       // Výraz za 'to' / 'until'
            node_AST_t *step_expr;      // Výraz za 'by' (nebo NULL)
            node_AST_t *first_guard;    // Seznam podmínek za 'if' (přes ->next)
            node_AST_t *body;           // Tělo cyklu za 'do'
        } for_stmt;

        // 13. AST_MATCH
        struct {
            node_AST_t *tested_expr;   // Výraz před klíčovým slovem 'match'
            node_AST_t *first_case;    // Seznam AST_CASE_BRANCH (přes ->next)
        } match_stmt;

        // 14. AST_CASE_BRANCH
        struct {
            case_pattern_kind_t pat_kind;
            char *ident_name;          // Jméno proměnné (TYPED_VAR) nebo třídy (DESTRUCT)
            ast_type_info_t *pat_type; // Typ u CASE_PAT_TYPED_VAR
            node_AST_t *pat_node;      // Uzel AST_LITERAL nebo AST_IPS_STRING
            node_AST_t *first_destruct_id; // Seznam AST_IDENTIFIER z guts() (přes ->next)
            node_AST_t *first_guard;   // Seznam guard výrazů (přes ->next)
            node_AST_t *body_expr;     // Výraz za '=>'
        } case_branch;

        // 15. AST_BIN_OP (využívá přímo typy z tokens.h!)
        struct {
            token_type_t op_type;      // TT_OPERATOR nebo TT_BOOL_OPERATOR
            union {
                operator_t op;         // OP_MUL, OP_DIV, OP_PLUS, OP_MINUS (z tokens.h)
                bool_operator_t bool_op; // BOP_LT, BOP_LTE, BOP_GT, BOP_GTE, BOP_EQ, BOP_NE... (z tokens.h)
            };
            node_AST_t *left;
            node_AST_t *right;
        } bin_op;

        // 16. AST_UNARY_OP (využívá přímo typy z tokens.h!)
        struct {
            token_type_t op_type;      // TT_OPERATOR nebo TT_BOOL_OPERATOR
            union {
                operator_t op;         // OP_UNARY_PLUS, OP_UNARY_MINUS (z tokens.h)
                bool_operator_t bool_op; // BOP_NOT (pro '!')
            };
            node_AST_t *operand;
        } unary_op;

        // 17. AST_IDENTIFIER
        struct {
            char *name;
        } ident;

        // 18. AST_FUNC_CALL
        struct {
            char *func_name;
            node_AST_t *first_arg;     // Seznam argumentů z argument() (přes ->next)
        } func_call;

        // 19. AST_MEMBER_ACCESS (dot_func_call_part)
        struct {
            node_AST_t *target;        // Výraz před tečkou '.'
            char *member_name;         // Identifikátor za tečkou
            bool has_parens;           // true, pokud za jménem následovaly závorky (...)
            node_AST_t *first_arg;     // Argumenty v závorkách (přes ->next) nebo NULL
        } member_access;

        // 20. AST_LITERAL (využívá přímo literal_t z tokens.h!)
        struct {
            literal_t lit;             // Obsahuje lit_type (LT_INT..LT_UNIT) a unii hodnot
        } literal;

        // 21. AST_IPS_STRING (celý interpolovaný řetězec s"...")
        struct {
            node_AST_t *first_part;    // Zřetězené části (AST_IPS_TEXT_PART, AST_IDENTIFIER, výrazy)
        } ips_string;

        // 22. AST_IPS_TEXT_PART (TT_IPS_STRING_LITERAL uvnitř s"...")
        struct {
            char *text;                // Hodnota z Token->value.interps_str_lit
        } ips_text;

        // 23. AST_CAST_INT2FLOAT
        struct {
            node_AST_t *operand;
        } cast;
    } as;
};

// ============================================================================
// 4. DEKLARACE FUNKCÍ PRO PRÁCI S AST (v ast.c)
// ============================================================================
node_AST_t *ast_node_create(ast_node_type_t type);
ast_type_info_t *ast_type_create(sem_base_type_t base, const char *custom_name);

// Vytvoří uzel AST_LITERAL a rovnou mu nastaví eval_type podle lit.lit_type!
node_AST_t *ast_create_literal_node(literal_t lit);

// Zkopíruje řetězec z Token->value.identifier na haldu
char *ast_strdup_ident(token_t *Token);

// Připojí uzel/typ na konec spojového seznamu
void ast_append_node(node_AST_t **head, node_AST_t *new_node);
void ast_append_type(ast_type_info_t **head, ast_type_info_t *new_type);

// Uvolnění paměti (voláno i ve stack_free v expression.c)
void ast_node_free(node_AST_t *node);
void ast_type_free(ast_type_info_t *type);

#endif // IFJ26_AST_H