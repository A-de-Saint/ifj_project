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

#include "code_generator.h"
#include "ast.h"
#include "code_generator.h"
#include "util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

// AI was used to generate file structure (declaration of functions and global variables)

typedef struct var_entry {
    const char *src_name;   // name from source
    char *gen_name;         // generated name
    struct var_entry *prev; // previous variable
} var_entry_t;

STATIC dynamic_buffer_t defvars;
STATIC dynamic_buffer_t body;
STATIC unsigned label_counter = 0;

static var_entry_t *vars_top  = NULL;
static unsigned var_counter   = 0; // makes sure names are unique
static var_entry_t *vars_top  = NULL;
static unsigned var_counter   = 0; // makes sure names are unique
STATIC unsigned current_fn_id = 0;

// emit functions
// emit functions

static bool emit(const char *line)
{
    return dynamic_buffer_concat(&body, line) && dynamic_buffer_concat(&body, "\n");
}

// instructions with one operand: "<instr> <arg>\n"
static bool emit_op1(const char *instr, const char *arg)
{
    return dynamic_buffer_concat(&body, instr) && dynamic_buffer_concat(&body, " ") &&
           dynamic_buffer_concat(&body, arg) && dynamic_buffer_concat(&body, "\n");
    return dynamic_buffer_concat(&body, instr) && dynamic_buffer_concat(&body, " ") &&
           dynamic_buffer_concat(&body, arg) && dynamic_buffer_concat(&body, "\n");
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
    return dynamic_buffer_concat(&defvars, "DEFVAR ") && dynamic_buffer_concat(&defvars, name) &&
           dynamic_buffer_concat(&defvars, "\n");
    return dynamic_buffer_concat(&defvars, "DEFVAR ") && dynamic_buffer_concat(&defvars, name) &&
           dynamic_buffer_concat(&defvars, "\n");
}

static bool write_out(FILE *out, const char *text)
{
    return fputs(text, out) != EOF;
}

// var functions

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

// param functions

static bool declare_params(node_AST_t *param)
{
    for (; param != NULL; param = param->next)
    {
        if (declare_var(param->as.param.name.data) == NULL)
            return false;
    }
    return true;
}

static bool pop_params(node_AST_t *param)
{
    if (param == NULL)
        return true;
    if (!pop_params(param->next))
        return false;

    const char *gen_name = lookup_var(param->as.param.name.data);
    return gen_name != NULL && emit_op1("POPS", gen_name);
}

// generate functions

STATIC bool gen_string_literal(const char *s)
{
    if (!dynamic_buffer_concat(&body, "PUSHS string@"))
        return false;

    for (int i = 0; s[i] != '\0'; i++)
    {
        int c = (unsigned char)s[i];

        if (c <= 32 || c == 35 || c == 92)
        {
            if (c <= 32 || c == 35 || c == 92)
            {
                // special characters (i.e. space = \032)
                if (!dynamic_buffer_putchar(&body, '\\') || !dynamic_buffer_putchar(&body, '0' + c / 100) ||
                    !dynamic_buffer_putchar(&body, '0' + (c / 10) % 10) || !dynamic_buffer_putchar(&body, '0' + c % 10))
                    if (!dynamic_buffer_putchar(&body, '\\') || !dynamic_buffer_putchar(&body, '0' + c / 100) ||
                        !dynamic_buffer_putchar(&body, '0' + (c / 10) % 10) ||
                        !dynamic_buffer_putchar(&body, '0' + c % 10))
                        return false;
            }
            else if (!dynamic_buffer_putchar(&body, (char)c))
            {
            }
            else if (!dynamic_buffer_putchar(&body, (char)c))
            {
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
        if (n->semantic_type != NULL)
            return n->semantic_type->base_type;

        if (n->type == AST_LITERAL)
        {
            switch (n->as.literal.lit.lit_type)
            {
            case LT_INT:
                return DT_INT;
            case LT_DOUBLE:
                return DT_DOUBLE;
            case LT_STRING:
                return DT_STRING;
            case LT_BOOL:
                return DT_BOOL;
            case LT_UNIT:
                return DT_UNIT;
            case LT_INT:
                return DT_INT;
            case LT_DOUBLE:
                return DT_DOUBLE;
            case LT_STRING:
                return DT_STRING;
            case LT_BOOL:
                return DT_BOOL;
            case LT_UNIT:
                return DT_UNIT;
            }
        }
        return DT_EMPTY;
    }

    static bool gen_concat(void)
    {
        return emit("POPS GF@%tmp2") && emit("POPS GF@%tmp1") && emit("CONCAT GF@%tmp1 GF@%tmp1 GF@%tmp2") &&
               emit("PUSHS GF@%tmp1");
        return emit("POPS GF@%tmp2") && emit("POPS GF@%tmp1") && emit("CONCAT GF@%tmp1 GF@%tmp1 GF@%tmp2") &&
               emit("PUSHS GF@%tmp1");
    }

    STATIC bool gen_expr(node_AST_t * n);
    STATIC bool gen_stmt(node_AST_t * n, bool keep_value);
    STATIC bool gen_block(node_AST_t * block, bool want_value);

    static bool gen_body(node_AST_t * n, bool want_value)
    {
        if (n == NULL)
            return want_value ? emit("PUSHS nil@nil") : true;
        if (n->type == AST_BLOCK)
            return gen_block(n, want_value);
        return gen_stmt(n, want_value);
    }

    static bool gen_bin_op(node_AST_t * n)
    {
        node_AST_t *l = n->as.bin_op.left;
        node_AST_t *r = n->as.bin_op.right;

        if (!gen_expr(l) || !gen_expr(r))
            return false;

        datatype_t t = node_type(l);

        if (n->as.bin_op.op_type == TT_OPERATOR)
        {
            switch (n->as.bin_op.op)
            {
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
                if (n->as.bin_op.op_type == TT_OPERATOR)
                {
                    switch (n->as.bin_op.op)
                    {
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

                switch (n->as.bin_op.bool_op)
                {
                case BOP_LT:
                    return emit("LTS");
                case BOP_GT:
                    return emit("GTS");
                case BOP_EQ:
                    return emit("EQS");
                case BOP_LTE:
                    return emit("GTS") && emit("NOTS"); // a <= b  je  !(a > b)
                case BOP_GTE:
                    return emit("LTS") && emit("NOTS"); // a >= b  je  !(a < b)
                case BOP_NE:
                    return emit("EQS") && emit("NOTS"); // a != b  je  !(a == b)
                default:
                    return false;
                    switch (n->as.bin_op.bool_op)
                    {
                    case BOP_LT:
                        return emit("LTS");
                    case BOP_GT:
                        return emit("GTS");
                    case BOP_EQ:
                        return emit("EQS");
                    case BOP_LTE:
                        return emit("GTS") && emit("NOTS"); // a <= b  je  !(a > b)
                    case BOP_GTE:
                        return emit("LTS") && emit("NOTS"); // a >= b  je  !(a < b)
                    case BOP_NE:
                        return emit("EQS") && emit("NOTS"); // a != b  je  !(a == b)
                    default:
                        return false;
                    }
                }

                static bool gen_print(node_AST_t * call)
                {
                    node_AST_t *arg = call->as.func_call.first_arg;
                    if (arg == NULL || !gen_expr(arg)) // value goes to stack
                        return false;

                    if (node_type(arg) == DT_UNIT)
                        return emit("POPS GF@%discard") && emit("WRITE string@()") && emit("PUSHS nil@nil");

                    return emit("POPS GF@%tmp1") && emit("WRITE GF@%tmp1") && emit("PUSHS nil@nil");
                }

                // argument, POPS, "<instr> tmp tmp", PUSHS
                static bool gen_simple_builtin(node_AST_t * call, const char *instr)
                {
                    node_AST_t *arg = call->as.func_call.first_arg;
                    return arg != NULL && gen_expr(arg) && emit("POPS GF@%tmp1") &&
                           emit_fmt("%s GF@%%tmp1 GF@%%tmp1", instr) && emit("PUSHS GF@%tmp1");
                    return arg != NULL && gen_expr(arg) && emit("POPS GF@%tmp1") &&
                           emit_fmt("%s GF@%%tmp1 GF@%%tmp1", instr) && emit("PUSHS GF@%tmp1");
                }

                static bool gen_to_str(node_AST_t * call)
                {
                    node_AST_t *arg = call->as.func_call.first_arg;
                    if (arg == NULL || !gen_expr(arg))
                        return false;

                    switch (node_type(arg))
                    {
                    case DT_INT:
                        return emit("POPS GF@%tmp1") && emit("INT2STR GF@%tmp1 GF@%tmp1") && emit("PUSHS GF@%tmp1");
                    case DT_DOUBLE:
                        return emit("POPS GF@%tmp1") && emit("FLOAT2STR GF@%tmp1 GF@%tmp1") && emit("PUSHS GF@%tmp1");
                    case DT_STRING:
                        return true; // the string is already on the stack
                    case DT_UNIT:
                        return emit("POPS GF@%discard") && emit("PUSHS string@()");
                    case DT_BOOL: {
                        unsigned id = ++label_counter;
                        return emit("POPS GF@%tmp1") && emit_fmt("JUMPIFEQ tostr$%u$true GF@%%tmp1 bool@true", id) &&
                               emit("PUSHS string@false") && emit_fmt("JUMP tostr$%u$end", id) &&
                               emit_fmt("LABEL tostr$%u$true", id) && emit("PUSHS string@true") &&
                               emit_fmt("LABEL tostr$%u$end", id);
                    }
                    default:
                        return false; // type unknown
                    case DT_INT:
                        return emit("POPS GF@%tmp1") && emit("INT2STR GF@%tmp1 GF@%tmp1") && emit("PUSHS GF@%tmp1");
                    case DT_DOUBLE:
                        return emit("POPS GF@%tmp1") && emit("FLOAT2STR GF@%tmp1 GF@%tmp1") && emit("PUSHS GF@%tmp1");
                    case DT_STRING:
                        return true; // the string is already on the stack
                    case DT_UNIT:
                        return emit("POPS GF@%discard") && emit("PUSHS string@()");
                    case DT_BOOL: {
                        unsigned id = ++label_counter;
                        return emit("POPS GF@%tmp1") && emit_fmt("JUMPIFEQ tostr$%u$true GF@%%tmp1 bool@true", id) &&
                               emit("PUSHS string@false") && emit_fmt("JUMP tostr$%u$end", id) &&
                               emit_fmt("LABEL tostr$%u$true", id) && emit("PUSHS string@true") &&
                               emit_fmt("LABEL tostr$%u$end", id);
                    }
                    default:
                        return false; // type unknown
                    }
                }

                static bool gen_call(node_AST_t * call)
                {
                    const char *name = call->as.func_call.func_name.data;
                    if (strcmp(name, "print") == 0)
                        return gen_print(call);
                    if (strcmp(name, "toStr") == 0)
                        return gen_to_str(call);
                    if (strcmp(name, "strLength") == 0)
                        return gen_simple_builtin(call, "STRLEN");
                    if (strcmp(name, "toInt") == 0)
                        return gen_simple_builtin(call, "FLOAT2INT");
                    if (strcmp(name, "chr") == 0)
                        return gen_simple_builtin(call, "INT2CHAR");

                    // argumenty zleva doprava; výsledek volání zůstane na zásobníku
                    for (node_AST_t *a = call->as.func_call.first_arg; a != NULL; a = a->next)
                    {
                        if (!gen_expr(a))
                            return false;
                    }
                    return dynamic_buffer_concat(&body, "CALL fn$") && dynamic_buffer_concat(&body, name) &&
                           dynamic_buffer_concat(&body, "\n");
                    return dynamic_buffer_concat(&body, "CALL fn$") && dynamic_buffer_concat(&body, name) &&
                           dynamic_buffer_concat(&body, "\n");
                }

                STATIC bool gen_expr(node_AST_t * n)
                {
                    switch (n->type)
                    {
                        switch (n->type)
                        {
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
                        case AST_FUNC_CALL:
                            return gen_call(n);
                        case AST_IF:
                            return gen_stmt(n, true);
                        default:
                            return false;
                        }
                        return true;
                    }

                    STATIC bool gen_stmt(node_AST_t * n, bool keep_value)
                    {
                        switch (n->type)
                        {
                        case AST_VAR_DECL: {
                            // 1. expression first (goes to stack)
                            if (!gen_expr(n->as.var_decl.init_expr))
                                return false;
                        case AST_VAR_DECL: {
                            // 1. expression first (goes to stack)
                            if (!gen_expr(n->as.var_decl.init_expr))
                                return false;

                            // 2. then declare variable, so that the expression doesn't see a new uninitialized variable
                            const char *gen_name = declare_var(n->as.var_decl.name.data);
                            if (gen_name == NULL)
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
                            break;
                        }
                        case AST_IF: {
                            unsigned id = ++label_counter;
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
                            break;
                        }
                        case AST_IF: {
                            unsigned id = ++label_counter;

                            if (!gen_expr(n->as.if_stmt.cond))
                                return false;
                            if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS if$%u$else", id))
                                return false;
                            if (!gen_body(n->as.if_stmt.then_body, keep_value))
                                return false;
                            if (!emit_fmt("JUMP if$%u$end", id) || !emit_fmt("LABEL if$%u$else", id))
                                return false;
                            if (!gen_body(n->as.if_stmt.else_body, keep_value)) // NULL = missing else
                                return false;
                            if (!emit_fmt("LABEL if$%u$end", id))
                                return false;
                            return true;
                            if (!gen_expr(n->as.if_stmt.cond))
                                return false;
                            if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS if$%u$else", id))
                                return false;
                            if (!gen_body(n->as.if_stmt.then_body, keep_value))
                                return false;
                            if (!emit_fmt("JUMP if$%u$end", id) || !emit_fmt("LABEL if$%u$else", id))
                                return false;
                            if (!gen_body(n->as.if_stmt.else_body, keep_value)) // NULL = missing else
                                return false;
                            if (!emit_fmt("LABEL if$%u$end", id))
                                return false;
                            return true;

                            break;
                        }
                        case AST_WHILE: {
                            unsigned id = ++label_counter;
                            break;
                        }
                        case AST_WHILE: {
                            unsigned id = ++label_counter;

                            if (!emit_fmt("LABEL while$%u$start", id))
                                return false;
                            if (!gen_expr(n->as.while_stmt.cond)) // bool on stack
                                return false;
                            if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS while$%u$end", id))
                                return false;
                            if (!gen_body(n->as.while_stmt.body, false)) // body doesn't return anything
                                return false;
                            if (!emit_fmt("JUMP while$%u$start", id) || !emit_fmt("LABEL while$%u$end", id))
                                return false;
                            break;
                        }
                        default:
                            // anything else is an expression used a command
                            if (!gen_expr(n))
                                return false;
                            return keep_value ? true : emit("POPS GF@%discard");
                            if (!emit_fmt("LABEL while$%u$start", id))
                                return false;
                            if (!gen_expr(n->as.while_stmt.cond)) // bool on stack
                                return false;
                            if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS while$%u$end", id))
                                return false;
                            if (!gen_body(n->as.while_stmt.body, false)) // body doesn't return anything
                                return false;
                            if (!emit_fmt("JUMP while$%u$start", id) || !emit_fmt("LABEL while$%u$end", id))
                                return false;
                            break;
                        }
                        default:
                            // anything else is an expression used a command
                            if (!gen_expr(n))
                                return false;
                            return keep_value ? true : emit("POPS GF@%discard");
                        }

                        // declaration and initiation doesn't have a value,if the called functions wants the value,
                        // return ()
                        return keep_value ? emit("PUSHS nil@nil") : true;
                    }

                    STATIC bool gen_block(node_AST_t * block, bool want_value)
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

                    STATIC bool gen_function(node_AST_t * fn, FILE * out)
                    {
                        if (fn == NULL || fn->type != AST_FUN_DECL || out == NULL)
                            return false;

                        // 1. clean slate for new function
                        dynamic_buffer_reset(&defvars);
                        dynamic_buffer_reset(&body);
                        vars_reset();
                        current_fn_id = ++label_counter;

                        node_AST_t *first_param = fn->as.fun_decl.first_param;
                        node_AST_t *fbody       = fn->as.fun_decl.body;
                        bool returns_unit =
                            fn->as.fun_decl.ret_type != NULL && fn->as.fun_decl.ret_type->base_type == DT_UNIT;
                        bool returns_unit =
                            fn->as.fun_decl.ret_type != NULL && fn->as.fun_decl.ret_type->base_type == DT_UNIT;

                        // 2. parameters: first DEFVAR all, then POPS in opposite order
                        bool ok = declare_params(first_param) && pop_params(first_param);

                        // 3. body, always with want_value = true
                        if (ok)
                        {
                            if (fbody == NULL)
                                ok = false;
                            else if (fbody->type == AST_BLOCK)
                                ok = gen_block(fbody, true);
                            else
                                ok = gen_stmt(fbody, true); // one line body without a block
                        }

                        // 4. return address
                        ok = ok && emit_fmt("LABEL ret$%u", current_fn_id);
                        if (ok && returns_unit)
                            ok = emit("POPS GF@%discard") && emit("PUSHS nil@nil");
                        ok = ok && emit("POPFRAME") && emit("RETURN");

                        // 5. now at the end write out
                        if (ok)
                        {
                            ok = write_out(out, "LABEL fn$") && write_out(out, fn->as.fun_decl.name.data) &&
                                 write_out(out, "\nCREATEFRAME\nPUSHFRAME\n") && write_out(out, defvars.data) &&
                                 write_out(out, body.data);
                            {
                                ok = write_out(out, "LABEL fn$") && write_out(out, fn->as.fun_decl.name.data) &&
                                     write_out(out, "\nCREATEFRAME\nPUSHFRAME\n") && write_out(out, defvars.data) &&
                                     write_out(out, body.data);
                            }

                            vars_reset(); // reset even with error
                            return ok;
                        }

                        // builtins with a fixed label; arguments come on the stack, the result is pushed back
                        static const char BUILTINS_CODE[] = "LABEL fn$readInt\n"
                                                            "READ GF@%tmp1 int\n"
                                                            "TYPE GF@%tmp2 GF@%tmp1\n"
                                                            "JUMPIFNEQ fn$readInt$ok GF@%tmp2 string@nil\n"
                                                            "MOVE GF@%tmp1 int@0\n"
                                                            "LABEL fn$readInt$ok\n"
                                                            "PUSHS GF@%tmp1\n"
                                                            "RETURN\n"
#ifdef I_HATE_ALGEBDT__
                            static const char BUILTINS_CODE[] =
                                "LABEL fn$readInt\n"
                                "READ GF@%tmp1 int\n"
                                "TYPE GF@%tmp2 GF@%tmp1\n"
                                "JUMPIFNEQ fn$readInt$ok GF@%tmp2 string@nil\n"
                                "MOVE GF@%tmp1 int@0\n"
                                "LABEL fn$readInt$ok\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"

                                "LABEL fn$readDouble\n"
                                "READ GF@%tmp1 float\n"
                                "TYPE GF@%tmp2 GF@%tmp1\n"
                                "JUMPIFNEQ fn$readDouble$ok GF@%tmp2 string@nil\n"
                                "MOVE GF@%tmp1 float@0x0p+0\n"
                                "LABEL fn$readDouble$ok\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"
                                "LABEL fn$readDouble\n"
                                "READ GF@%tmp1 float\n"
                                "TYPE GF@%tmp2 GF@%tmp1\n"
                                "JUMPIFNEQ fn$readDouble$ok GF@%tmp2 string@nil\n"
                                "MOVE GF@%tmp1 float@0x0p+0\n"
                                "LABEL fn$readDouble$ok\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"

                                "LABEL fn$readLine\n"
                                "READ GF@%tmp1 string\n"
                                "TYPE GF@%tmp2 GF@%tmp1\n"
                                "JUMPIFNEQ fn$readLine$ok GF@%tmp2 string@nil\n"
                                "MOVE GF@%tmp1 string@\n"
                                "LABEL fn$readLine$ok\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"
                                "LABEL fn$readLine\n"
                                "READ GF@%tmp1 string\n"
                                "TYPE GF@%tmp2 GF@%tmp1\n"
                                "JUMPIFNEQ fn$readLine$ok GF@%tmp2 string@nil\n"
                                "MOVE GF@%tmp1 string@\n"
                                "LABEL fn$readLine$ok\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"

                                "LABEL fn$ord\n"
                                "POPS GF@%tmp2\n"
                                "POPS GF@%tmp1\n"
                                "LT GF@%tmp3 GF@%tmp2 int@0\n"
                                "JUMPIFEQ fn$ord$bad GF@%tmp3 bool@true\n"
                                "STRLEN GF@%tmp3 GF@%tmp1\n"
                                "LT GF@%tmp3 GF@%tmp2 GF@%tmp3\n"
                                "JUMPIFEQ fn$ord$bad GF@%tmp3 bool@false\n"
                                "STRI2INT GF@%tmp1 GF@%tmp1 GF@%tmp2\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"
                                "LABEL fn$ord$bad\n"
                                "PUSHS int@-1\n"
                                "RETURN\n"
                                "LABEL fn$ord\n"
                                "POPS GF@%tmp2\n"
                                "POPS GF@%tmp1\n"
                                "LT GF@%tmp3 GF@%tmp2 int@0\n"
                                "JUMPIFEQ fn$ord$bad GF@%tmp3 bool@true\n"
                                "STRLEN GF@%tmp3 GF@%tmp1\n"
                                "LT GF@%tmp3 GF@%tmp2 GF@%tmp3\n"
                                "JUMPIFEQ fn$ord$bad GF@%tmp3 bool@false\n"
                                "STRI2INT GF@%tmp1 GF@%tmp1 GF@%tmp2\n"
                                "PUSHS GF@%tmp1\n"
                                "RETURN\n"
                                "LABEL fn$ord$bad\n"
                                "PUSHS int@-1\n"
                                "RETURN\n"

                                "LABEL fn$subStr\n"
                                "POPS GF@%tmp3\n" /* end   */
                                "POPS GF@%tmp2\n" /* start */
                                "POPS GF@%tmp1\n" /* string */
                                "STRLEN GF@%tmp4 GF@%tmp1\n"
                                "LT GF@%tmp5 GF@%tmp2 int@0\n"
                                "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* start < 0 */
                                "LT GF@%tmp5 GF@%tmp3 int@0\n"
                                "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* end < 0 */
                                "GT GF@%tmp5 GF@%tmp2 GF@%tmp3\n"
                                "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* start > end */
                                "LT GF@%tmp5 GF@%tmp2 GF@%tmp4\n"
                                "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@false\n" /* start >= length */
                                "GT GF@%tmp5 GF@%tmp3 GF@%tmp4\n"
                                "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* end > length */
                                "MOVE GF@%tmp4 string@\n"
                                "LABEL fn$subStr$loop\n"
                                "JUMPIFEQ fn$subStr$done GF@%tmp2 GF@%tmp3\n"
                                "GETCHAR GF@%tmp5 GF@%tmp1 GF@%tmp2\n"
                                "CONCAT GF@%tmp4 GF@%tmp4 GF@%tmp5\n"
                                "ADD GF@%tmp2 GF@%tmp2 int@1\n"
                                "JUMP fn$subStr$loop\n"
                                "LABEL fn$subStr$done\n"
                                "PUSHS GF@%tmp4\n"
                                "RETURN\n"
                                "LABEL fn$subStr$err\n"
                                "EXIT int@40\n";
                        "LABEL fn$subStr\n"
                        "POPS GF@%tmp3\n" /* end   */
                        "POPS GF@%tmp2\n" /* start */
                        "POPS GF@%tmp1\n" /* string */
                        "STRLEN GF@%tmp4 GF@%tmp1\n"
                        "LT GF@%tmp5 GF@%tmp2 int@0\n"
                        "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* start < 0 */
                        "LT GF@%tmp5 GF@%tmp3 int@0\n"
                        "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* end < 0 */
                        "GT GF@%tmp5 GF@%tmp2 GF@%tmp3\n"
                        "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* start > end */
                        "LT GF@%tmp5 GF@%tmp2 GF@%tmp4\n"
                        "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@false\n" /* start >= length */
                        "GT GF@%tmp5 GF@%tmp3 GF@%tmp4\n"
                        "JUMPIFEQ fn$subStr$err GF@%tmp5 bool@true\n" /* end > length */
                        "MOVE GF@%tmp4 string@\n"
                        "LABEL fn$subStr$loop\n"
                        "JUMPIFEQ fn$subStr$done GF@%tmp2 GF@%tmp3\n"
                        "GETCHAR GF@%tmp5 GF@%tmp1 GF@%tmp2\n"
                        "CONCAT GF@%tmp4 GF@%tmp4 GF@%tmp5\n"
                        "ADD GF@%tmp2 GF@%tmp2 int@1\n"
                        "JUMP fn$subStr$loop\n"
                        "LABEL fn$subStr$done\n"
                        "PUSHS GF@%tmp4\n"
                        "RETURN\n"
                        "LABEL fn$subStr$err\n"
                        "EXIT int@40\n";
#endif

                        bool generate_code(node_AST_t * program, FILE * out)
                        {
                            label_counter = 0;
                            if (program == NULL || program->type != AST_PROGRAM || out == NULL)
                                return false;

                            const size_t start_capacity = 1024;
                            if (!dynamic_buffer_init(&defvars, start_capacity))
                                return false;
                            if (!dynamic_buffer_init(&body, start_capacity))
                            {
                                dynamic_buffer_free(&defvars);
                                return false;
                            }

                            // @main can have any name
                            const char *main_name = NULL;
                            for (node_AST_t *d = program->as.program.first_decl; d != NULL; d = d->next)
                            {
                                if (d->type == AST_FUN_DECL && d->as.fun_decl.is_main)
                                    main_name = d->as.fun_decl.name.data;
                            }

                            bool ok = main_name != NULL &&
                                      write_out(out, ".IFJcode26\n" bool ok =
                                                         main_name != NULL &&
                                                         write_out(out, ".IFJcode26\n"
                                                                        "DEFVAR GF@%tmp1\n"
                                                                        "DEFVAR GF@%tmp2\n"
                                                                        //"DEFVAR GF@%tmp3\n"
                                                                        //"DEFVAR GF@%tmp4\n"
                                                                        //"DEFVAR GF@%tmp5\n"
                                                                        "DEFVAR GF@%discard\n"
                                                                        "CALL fn$") &&
                                                         write_out(out, main_name) &&
                                                         write_out(out, "\nPOPS GF@%discard\nEXIT int@0\n");
                                                "CALL fn$") &&
                                      write_out(out, main_name) && write_out(out, "\nPOPS GF@%discard\nEXIT int@0\n");

                            for (node_AST_t *d = program->as.program.first_decl; ok && d != NULL; d = d->next)
                            {
                                if (d->type == AST_FUN_DECL)
                                    ok = gen_function(d, out);
                                // TODO: AST_EXTENSION, AST_CASE_CLASS, AST_TYPE_ALIAS
                            }

                            // ok = ok && write_out(out, BUILTINS_CODE);
                            // ok = ok && write_out(out, BUILTINS_CODE);

                            vars_reset();
                            dynamic_buffer_free(&defvars);
                            dynamic_buffer_free(&body);
                            return ok;
                        }
