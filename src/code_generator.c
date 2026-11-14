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
#include "code_generator.h"
#include "util.h"
#include "ast.h"

// AI was used to generate file structure (declaration of functions and global variables)

STATIC dynamic_buffer_t defvars;
STATIC dynamic_buffer_t body;
static unsigned label_counter = 0;

// emit functions 

static bool emit(const char *line)
{
    return dynamic_buffer_concat(&body, line) && dynamic_buffer_concat(&body, "\n");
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

// generate literal functions

STATIC bool gen_string_literal(const char *s)
{
    if (!dynamic_buffer_concat(&body, "PUSHS string@"))
        return false;

    for (int i = 0; s[i] != '\0'; i++)
    {
        int c = (unsigned char)s[i];

        if (c <= 32 || c == 35 || c == 92) {
            // speciální znak se zapíše jako \xyz (např. mezera = \032)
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
        // PUSHS LF@name
        return dynamic_buffer_concat(&body, "PUSHS LF@")
            && dynamic_buffer_concat(&body, n->as.ident.name)
            && dynamic_buffer_concat(&body, "\n");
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

static bool gen_stmt(node_AST_t *n)
{

}

static bool gen_block(node_AST_t *block)
{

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
