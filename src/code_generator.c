/**
 * @file code_generator.c
 * @author Michal Česal [xcesalm00]
 * @brief File with definitions of functions that generate the final compiled code
 * @date 2026-10-07
 */

#ifdef UNIT_TEST
#define STATIC
#else
#define STATIC static
#endif

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "code_generator.h"
#include "util.h"
#include "ast.h"

// AI was used to generate file structure (declaration of functions and global variables)

typedef struct var_entry {
    const char *src_name;   // name from source
    char *gen_name;         // generated name
    struct var_entry *prev; // previous variable
} var_entry_t;

STATIC dynamic_buffer_t defvars;
STATIC dynamic_buffer_t body;
STATIC unsigned label_counter = 0;

static var_entry_t *vars_top = NULL;
static unsigned var_counter  = 0;   // makes sure names are unique
STATIC unsigned current_fn_id = 0;

// emit functions 

static bool emit(const char *line)
{
    return dynamic_buffer_concat(&body, line) && dynamic_buffer_concat(&body, "\n");
}

// instructions with one operand: "<instr> <arg>\n"
static bool emit_op1(const char *instr, const char *arg)
{
    return dynamic_buffer_concat(&body, instr) && dynamic_buffer_concat(&body, " ")
        && dynamic_buffer_concat(&body, arg) && dynamic_buffer_concat(&body, "\n");
}

static bool emit_fmt(const char *fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    if (len < 0 || (size_t)len >= sizeof line)
        return false;
    return emit(line);
}

static bool emit_defvar(const char *name)
{
    return dynamic_buffer_concat(&defvars, "DEFVAR ") && dynamic_buffer_concat(&defvars, name)
        && dynamic_buffer_concat(&defvars, "\n");
}

STATIC const char *declare_var(const char *src_name)
{
    var_entry_t *entry = malloc(sizeof *entry);
    if (entry == NULL)
        return NULL;

    size_t len      = strlen(src_name) + 32; // "LF@" + name + "$" + number + '\0'
    entry->gen_name = malloc(len);
    if (entry->gen_name == NULL)
    {
        free(entry);
        return NULL;
    }
    snprintf(entry->gen_name, len, "LF@%s$%u", src_name, ++var_counter);

    if (!emit_defvar(entry->gen_name))
    {
        free(entry->gen_name);
        free(entry);
        return NULL;
    }

    entry->src_name = src_name;
    entry->prev     = vars_top;
    vars_top        = entry;
    return entry->gen_name;
}

STATIC const char *lookup_var(const char *src_name)
{
    for (var_entry_t *e = vars_top; e != NULL; e = e->prev)
    {
        if (strcmp(e->src_name, src_name) == 0)
            return e->gen_name;
    }
    return NULL;
}

static void scope_restore(var_entry_t *saved)
{
    while (vars_top != saved)
    {
        var_entry_t *old = vars_top;
        vars_top         = old->prev;
        free(old->gen_name);
        free(old);
    }
}

STATIC void vars_reset(void)
{
    scope_restore(NULL);
    var_counter = 0;
}

// generate functions

STATIC bool gen_string_literal(const char *s)
{
    if (!dynamic_buffer_concat(&body, "PUSHS string@"))
        return false;

    for (int i = 0; s[i] != '\0'; i++)
    {
        int c = (unsigned char)s[i];

        if (c <= 32 || c == 35 || c == 92) {
            // special characters (i.e. space = \032)
            if (!dynamic_buffer_putchar(&body, '\\')
                || !dynamic_buffer_putchar(&body, '0' + c / 100)
                || !dynamic_buffer_putchar(&body, '0' + (c / 10) % 10)
                || !dynamic_buffer_putchar(&body, '0' + c % 10))
                return false;
        } else if (!dynamic_buffer_putchar(&body, (char)c)) {
            return false;
        }
    }
    return dynamic_buffer_putchar(&body, '\n');
}

STATIC bool gen_literal(const literal_t *lit)
{
    switch (lit->lit_type)
    {
        case LT_INT:
            return emit_fmt("PUSHS int@%d", lit->integer_val);
        case LT_DOUBLE:
            return emit_fmt("PUSHS float@%a", lit->double_val);
        case LT_BOOL:
            return emit_fmt("PUSHS bool@%s", lit->bool_val ? "true" : "false");
        case LT_UNIT:
            return emit("PUSHS nil@nil");
        case LT_STRING:
            return gen_string_literal(lit->string_val);
    }
    return false;
}

static datatype_t node_type(const node_AST_t *n)
{
    return n->semantic_type ? n->semantic_type->base_type : DT_EMPTY;
}

static bool gen_concat(void)
{
    return emit("POPS GF@%tmp2")
        && emit("POPS GF@%tmp1")
        && emit("CONCAT GF@%tmp1 GF@%tmp1 GF@%tmp2")
        && emit("PUSHS GF@%tmp1");
}

STATIC bool gen_expr(node_AST_t *n);

static bool gen_bin_op(node_AST_t *n)
{
    node_AST_t *l = n->as.bin_op.left;
    node_AST_t *r = n->as.bin_op.right;

    if (!gen_expr(l) || !gen_expr(r))
        return false;

    datatype_t t = node_type(l);

    if (n->as.bin_op.op_type == TT_OPERATOR) {
        switch (n->as.bin_op.op) {
            case OP_PLUS:
                if (t == DT_STRING)
                    return gen_concat();
                return emit("ADDS");
            case OP_MINUS:
                return emit("SUBS");
            case OP_MUL:
                return emit("MULS");
            case OP_DIV:
                return emit(t == DT_INT ? "IDIVS" : "DIVS");
            default:
                return false;
        }
    }

    switch (n->as.bin_op.bool_op) {
        case BOP_LT:  return emit("LTS");
        case BOP_GT:  return emit("GTS");
        case BOP_EQ:  return emit("EQS");
        case BOP_LTE: return emit("GTS") && emit("NOTS");  // a <= b  je  !(a > b)
        case BOP_GTE: return emit("LTS") && emit("NOTS");  // a >= b  je  !(a < b)
        case BOP_NE:  return emit("EQS") && emit("NOTS");  // a != b  je  !(a == b)
        default:      return false;
    }
}

STATIC bool gen_expr(node_AST_t *n)
{
    switch (n->type) {
    case AST_LITERAL:
        // PUSHS datatype@value
        return gen_literal(&n->as.literal.lit);
        break;
    case AST_IDENTIFIER:
        const char *gen_name = lookup_var(n->as.ident.name.data);
        if (gen_name == NULL)
            return false;
        return emit_op1("PUSHS", gen_name);
        break;
    case AST_BIN_OP:
        // emit ADDS / MULS / ...
        return gen_bin_op(n);
        break;
    case AST_CAST_INT2FLOAT:
        return gen_expr(n->as.cast.operand) && emit("INT2FLOATS");
        break;
    default:
        return false;
    }
    return true;
}

STATIC bool gen_stmt(node_AST_t *n, bool keep_value)
{
    switch (n->type)
    {
        case AST_VAR_DECL: {
            // 1. expression first (goes to stack)
            if (!gen_expr(n->as.var_decl.init_expr))
                return false;

            // 2. then declare variable, so that the expression doesn't see a new uninitialized variable
            const char *gen_name = declare_var(n->as.var_decl.name.data);
            if (gen_name == NULL)
                return false;

            // 3. save value from stack to a variable
            if (!emit_op1("POPS", gen_name))
                return false;
            break;
        }
        case AST_ASSIGN: {
            if (!gen_expr(n->as.assign.expr))
                return false;

            const char *gen_name = lookup_var(n->as.assign.target_name.data);
            if (gen_name == NULL)
                return false;

            if (!emit_op1("POPS", gen_name))
                return false;
            break;
        }
        case AST_RETURN: {
            node_AST_t *e = n->as._return.expression;
            // "return" returns ()
            if (e == NULL ? !emit("PUSHS nil@nil") : !gen_expr(e))
                return false;
            // jump to the end of the function, value stays on the stack
            return emit_fmt("JUMP ret$%u", current_fn_id);
        }
        default:
            // anything else is an expression used a command
            if (!gen_expr(n))
                return false;
            return keep_value ? true : emit("POPS GF@%discard");
    }

    // declaration and initiation doesn't have a value,if the called functions wants the value, return ()
    return keep_value ? emit("PUSHS nil@nil") : true;
}

STATIC bool gen_block(node_AST_t *block, bool want_value)
{
    if (block == NULL || block->type != AST_BLOCK)
        return false;

    node_AST_t *first = block->as.block.first_stmt;

    // block always has body, if body is empty return ()
    if (first == NULL)
        return want_value ? emit("PUSHS nil@nil") : true;

    var_entry_t *saved_scope = vars_top; // variables declared in block get cleaned up
    bool ok                  = true;

    for (node_AST_t *s = first; ok && s != NULL; s = s->next)
    {
        bool is_last = (s->next == NULL);
        // value will save on last statement and if the value is wanted to be saved
        ok = gen_stmt(s, is_last && want_value);
    }

    scope_restore(saved_scope);
    return ok;
}

static bool gen_function(node_AST_t *fn)
{

}

bool generate_code(node_AST_t *program, FILE *out)
{
    size_t start_capacity = 1024;
    dynamic_buffer_init(&defvars, start_capacity);
    dynamic_buffer_init(&body, start_capacity);

    // insert generating stuff here

    dynamic_buffer_free(&defvars);
    dynamic_buffer_free(&body);
}
