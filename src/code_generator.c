/**
 * @file code_generator.c
 * @author Michal Česal [xcesalm00], Antonín Hrnčíř [xhrncia00]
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
#include "util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/*
AI (LLM) usage:
    Claude (Anthropic, Sonnet 5.5) and ChatGPT (OpenAI).
    Consulted for the design of the generator (stack-based expression evaluation, unique variable names,
    label scheme, calling convention) and used to generate several functions, which were then
    adapted and extended manually.

    prompts:

    1. "jak mi tento priklad pomaha? jak mam zacit programovat generator?"
       -> module skeleton (buffers, emit functions, label counter, gen_expr/gen_stmt outline)
    2. "chapu dobre, ze v case AST_LITERAL ma byt dalsi switch? jak by mel vypadat? jak mam postupovat dal?"
       -> gen_literal, gen_string_literal, emit_fmt
    3. "toto je kod k ast a code generatoru, funkce emit_fmt a gen_string_literal mi prijdou velice
       komplikovane, neexistuje jednodussi zpusob, ktery jde lepe pochopit?"
       -> simplified gen_string_literal
    4. "Jak ma vypadat case pro AST_IDENTIFIER? Jak pro AST_BIN_OP? Dej mi rady na dalsi funkce."
       -> gen_bin_op, gen_concat, AST_IDENTIFIER case
    5. "dopln chybejici casti kodu v techto dvou funkci a dukladne je vysvetli"
       -> variable registry, gen_stmt, gen_block
    6. "jak mam postupovat s gen_function? vygeneruj jednoduchou kostru nebo klidne funkcni funkci."
       -> gen_function, declare_params, pop_params, generate_code
    7. "napsal jsem spravne print? co tam mam vse dat? jak mam udelat v .c souboru if a while?"
       -> gen_print, gen_call, gen_body, AST_IF, AST_WHILE
    8. "Co mam udelat dalsi do pokusneho odevzdani? Jak mam pokracovat dal?"
       -> BUILTINS_CODE, gen_unary_op, gen_to_str, gen_simple_builtin
    9. "posilam muj kod, na cem mam pracovat dal? co je nejjednodussi cast, na ktere bych mohl pracovat?
       Kolik prace jeste zbyva?"
       -> gen_logic, node_type fallback for literals
    10. "Dej mi detailni tipy, jak naprogramovat zbyle funkce. Nejlepe, abych je mohl udelat sam."
        -> for-loop, interpolated strings, floor
    11. "jak mam doplnit zbytek funkce? klidne generuj kod"
        -> gen_for_init
    12. "jak mam pokracovat s gen_conditions?"
        -> gen_for_condition
    13. "negeneruj kod, jen mi detailne popis jak mam
         implementovat zbytek control rozsireni a jak mam
         funkce, ktere budu implementovat, pojmenovat"
        -> CONTROL extension design
*/

typedef struct var_entry {
    const char *src_name;   // name from source
    char *gen_name;         // generated name
    struct var_entry *prev; // previous variable
} var_entry_t;

typedef struct {
    const char *iter;
    const char *end;
    const char *step;
    unsigned id;
} for_context_t;

STATIC dynamic_buffer_t defvars;
STATIC dynamic_buffer_t body;
STATIC unsigned label_counter = 0;

static var_entry_t *vars_top  = NULL;
static unsigned var_counter   = 0; // makes sure names are unique
STATIC unsigned current_fn_id = 0;

/* -----------------------EMIT FUNCTIONS------------------------ */

// adds line and newline character to the body dynamic buffer
static bool emit(const char *line)
{
    return dynamic_buffer_concat(&body, line) && dynamic_buffer_concat(&body, "\n");
}

// generates instructions with one operand: "<instr> <arg>\n"
static bool emit_op1(const char *instr, const char *arg)
{
    return dynamic_buffer_concat(&body, instr) && dynamic_buffer_concat(&body, " ") &&
           dynamic_buffer_concat(&body, arg) && dynamic_buffer_concat(&body, "\n");
}

// generates instructions using a format string and variable number of arguments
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

// adds variable declaration to defvars dynamic buffer
static bool emit_defvar(const char *name)
{
    return dynamic_buffer_concat(&defvars, "DEFVAR ") && dynamic_buffer_concat(&defvars, name) &&
           dynamic_buffer_concat(&defvars, "\n");
}

// writes out text to output stream
static bool write_out(FILE *out, const char *text)
{
    return fputs(text, out) != EOF;
}

/* -----------------------VAR FUNCTIONS------------------------ */

// AI-assisted: variable registry with unique names (x$1, x$2) and scope handling (Claude, #5)
// declares a variable with a unique name and adds it to the list of variables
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

// looks up the generated variable name starting from the newest entry
STATIC const char *lookup_var(const char *src_name)
{
    for (var_entry_t *e = vars_top; e != NULL; e = e->prev)
    {
        if (strcmp(e->src_name, src_name) == 0)
            return e->gen_name;
    }
    return NULL;
}

// restores the saved scope by removing newer variable entries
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

// empties list of variables and resets their counter
STATIC void vars_reset(void)
{
    scope_restore(NULL);
    var_counter = 0;
}

/* -----------------------PARAM FUNCTIONS------------------------ */

// generates declerations of all parameters from left to right
static bool declare_params(node_AST_t *param)
{
    for (; param != NULL; param = param->next)
    {
        if (declare_var(param->as.param.name.data) == NULL)
            return false;
    }
    return true;
}

// assigns arguments from the stack to parameters in reverse order
static bool pop_params(node_AST_t *param)
{
    if (param == NULL)
        return true;
    if (!pop_params(param->next))
        return false;

    const char *gen_name = lookup_var(param->as.param.name.data);
    return gen_name != NULL && emit_op1("POPS", gen_name);
}

/* -----------------------GENERATE FUNCTIONS------------------------ */

// AI-generated, adapted manually (Claude, #2, #3)
// generates string literal including special characters and pushes it onto stack
STATIC bool gen_string_literal(const char *s)
{
    if (!dynamic_buffer_concat(&body, "PUSHS string@"))
        return false;

    for (int i = 0; s[i] != '\0'; i++)
    {
        int c = (unsigned char)s[i];

        if (c <= 32 || c == 35 || c == 92)
        {
            // special characters (i.e. space = \032)
            if (!dynamic_buffer_putchar(&body, '\\') || !dynamic_buffer_putchar(&body, '0' + c / 100) ||
                !dynamic_buffer_putchar(&body, '0' + (c / 10) % 10) || !dynamic_buffer_putchar(&body, '0' + c % 10))
                return false;
        }
        else if (!dynamic_buffer_putchar(&body, (char)c))
        {
            return false;
        }
    }
    return dynamic_buffer_putchar(&body, '\n');
}

// generates literal based on what data type it is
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

// determines the data type of a node using semantic or literal information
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
        }
    }
    return DT_EMPTY;
}

// generates combining two strings and pushes it onto stack
static bool gen_concat(void)
{
    return emit("POPS GF@%tmp2") && emit("POPS GF@%tmp1") && emit("CONCAT GF@%tmp1 GF@%tmp1 GF@%tmp2") &&
           emit("PUSHS GF@%tmp1");
}

// functions added here for recursion
STATIC bool gen_expr(node_AST_t *n);
STATIC bool gen_stmt(node_AST_t *n, bool keep_value);
STATIC bool gen_block(node_AST_t *block, bool want_value);

// generates body based on if it's a block, single statement or empty
static bool gen_body(node_AST_t *n, bool want_value)
{
    if (n == NULL)
        return want_value ? emit("PUSHS nil@nil") : true;
    if (n->type == AST_BLOCK)
        return gen_block(n, want_value);
    return gen_stmt(n, want_value);
}

// AI-assisted: short-circuit && and || (Claude, #9)
// generates && and || logic operators
static bool gen_logic(node_AST_t *n)
{
    node_AST_t *left  = n->as.bin_op.left;
    node_AST_t *right = n->as.bin_op.right;

    bool is_and = (n->as.bin_op.bool_op == BOP_AND);

    unsigned id      = ++label_counter;
    const char *name = is_and ? "and" : "or";

    return gen_expr(left) && emit(is_and ? "PUSHS bool@false" : "PUSHS bool@true") &&
           emit_fmt("JUMPIFEQS %s$%u$short", name, id) && gen_expr(right) && emit_fmt("JUMP %s$%u$end", name, id) &&
           emit_fmt("LABEL %s$%u$short", name, id) && emit(is_and ? "PUSHS bool@false" : "PUSHS bool@true") &&
           emit_fmt("LABEL %s$%u$end", name, id);
}

// generates binary operations based on operator and data type of operands
static bool gen_bin_op(node_AST_t *n)
{
    if (n->as.bin_op.op_type == TT_BOOL_OPERATOR)
    {
        if (n->as.bin_op.bool_op == BOP_AND || n->as.bin_op.bool_op == BOP_OR)
        {
            return gen_logic(n);
        }
    }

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
    }
}

// generates evaluation and printing of the argument
static bool gen_print(node_AST_t *call)
{
    node_AST_t *arg = call->as.func_call.first_arg;
    if (arg == NULL || !gen_expr(arg)) // value goes to stack
        return false;

    if (node_type(arg) == DT_UNIT)
        return emit("POPS GF@%discard") && emit("WRITE string@()") && emit("PUSHS nil@nil");

    return emit("POPS GF@%tmp1") && emit("WRITE GF@%tmp1") && emit("PUSHS nil@nil");
}

// applies an instruction to the value at the top of the stack
// expects one value on the stack
static bool gen_stack_builtin(const char *instr)
{
    return emit("POPS GF@%tmp1") && emit_fmt("%s GF@%%tmp1 GF@%%tmp1", instr) && emit("PUSHS GF@%tmp1");
}

// generates evaluation of arguments and execution of a simple built-in function
static bool gen_simple_builtin(node_AST_t *call, const char *instr)
{
    node_AST_t *arg = call->as.func_call.first_arg;

    return arg != NULL && gen_expr(arg) && gen_stack_builtin(instr);
}

// generates evaluation of unary logic and arithmetic operators
static bool gen_unary_op(node_AST_t *n)
{
    node_AST_t *operand = n->as.unary_op.operand;

    if (operand == NULL)
        return false;

    if (n->as.unary_op.op_type == TT_BOOL_OPERATOR)
    {
        if (n->as.unary_op.bool_op == BOP_NOT)
            return gen_expr(operand) && emit("NOTS");

        return false;
    }

    if (n->as.unary_op.op_type != TT_OPERATOR)
        return false;

    switch (n->as.unary_op.op)
    {
    case OP_UNARY_PLUS:
        return gen_expr(operand);

    case OP_UNARY_MINUS:
        return emit(node_type(operand) == DT_DOUBLE ? "PUSHS float@0x0p+0" : "PUSHS int@0") && gen_expr(operand) &&
               emit("SUBS");

    default:
        return false;
    }
}

// generates conversion of the top of the stack to string based on data type
static bool gen_stack_to_str(datatype_t type)
{
    switch (type)
    {
    case DT_INT:
        return gen_stack_builtin("INT2STR");

    case DT_DOUBLE:
        return gen_stack_builtin("FLOAT2STR");

    case DT_STRING:
        return true;

    case DT_UNIT:
        return emit("POPS GF@%discard") && emit("PUSHS string@()");

    case DT_BOOL: {
        unsigned id = ++label_counter;

        return emit("POPS GF@%tmp1") && emit_fmt("JUMPIFEQ tostr$%u$true GF@%%tmp1 bool@true", id) &&
               emit("PUSHS string@false") && emit_fmt("JUMP tostr$%u$end", id) && emit_fmt("LABEL tostr$%u$true", id) &&
               emit("PUSHS string@true") && emit_fmt("LABEL tostr$%u$end", id);
    }

    default:
        return false;
    }
}

// generates evaluation of argument and it's conversion to string
static bool gen_to_str(node_AST_t *call)
{
    node_AST_t *arg = call->as.func_call.first_arg;

    return arg != NULL && gen_expr(arg) && gen_stack_to_str(node_type(arg));
}

// generates rounding down of a number
// expects a Double on the stack, leaves floor(value) as Double on the stack
static bool gen_floor(void)
{
    unsigned id = ++label_counter;

    return emit("POPS GF@%tmp1")

           // Truncate toward zero.
           && emit("FLOAT2INT GF@%tmp2 GF@%tmp1") &&
           emit("INT2FLOAT GF@%tmp2 GF@%tmp2")

           // If truncated value > original value,
           // subtract 1.0 (negative non-integer input).
           && emit("GT GF@%tmp3 GF@%tmp2 GF@%tmp1") && emit_fmt("JUMPIFEQ floor$%u$done GF@%%tmp3 bool@false", id)

           && emit("SUB GF@%tmp2 GF@%tmp2 float@0x1p+0")

           && emit_fmt("LABEL floor$%u$done", id) && emit("PUSHS GF@%tmp2");
}

// generates interpolated string by going through each of it's parts
static bool gen_ips_string(node_AST_t *n)
{
    if (n == NULL || n->type != AST_IPS_STRING)
    {
        return false;
    }

    node_AST_t *part = n->as.ips_string.first_part;

    if (!gen_string_literal(""))
        return false;

    while (part != NULL)
    {
        if (part->type == AST_IPS_TEXT_PART)
        {
            if (!gen_string_literal(part->as.ips_text.text))
                return false;
        }
        else
        {
            if (!gen_expr(part))
                return false;

            if (!gen_stack_to_str(node_type(part)))
                return false;
        }

        if (!gen_concat())
            return false;

        part = part->next;
    }

    return true;
}

// generates evaluation of the for loop conditionals and possibly skips ahead
static bool gen_for_guards(node_AST_t *n, const for_context_t *ctx)
{
    node_AST_t *guard = n->as.for_stmt.first_guard;

    while (guard != NULL)
    {
        if (!gen_expr(guard))
        {
            return false;
        }

        if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS for$%u$update", ctx->id))
        {
            return false;
        }

        guard = guard->next;
    }

    return true;
}

// AI-assisted (ChatGPT, #12)
// generates the condition for continuing the for loop based on the step and range
static bool gen_for_condition(node_AST_t *n, const for_context_t *ctx)
{
    // to or until
    bool inclusive = n->as.for_stmt.range_kind == FOR_RANGE_TO;

    if (!emit_op1("PUSHS", ctx->step) || !emit("PUSHS int@0") || !emit("LTS") || !emit("PUSHS bool@true") ||
        !emit_fmt("JUMPIFEQS for$%u$negative", ctx->id))
    {
        return false;
    }

    // positive step
    if (!emit_op1("PUSHS", ctx->iter) || !emit_op1("PUSHS", ctx->end))
    {
        return false;
    }

    if (inclusive)
    {
        // iter <= end
        if (!emit("GTS") || !emit("NOTS"))
            return false;
    }
    else
    {
        // iter < end
        if (!emit("LTS"))
            return false;
    }

    if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS for$%u$end", ctx->id) ||
        !emit_fmt("JUMP for$%u$body", ctx->id))
    {
        return false;
    }

    // negative step
    if (!emit_fmt("LABEL for$%u$negative", ctx->id) || !emit_op1("PUSHS", ctx->iter) || !emit_op1("PUSHS", ctx->end))
    {
        return false;
    }

    if (inclusive)
    {
        // iter >= end
        if (!emit("LTS") || !emit("NOTS"))
            return false;
    }
    else
    {
        // iter > end
        if (!emit("GTS"))
            return false;
    }

    if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS for$%u$end", ctx->id))
    {
        return false;
    }

    return emit_fmt("LABEL for$%u$body", ctx->id);
}

// AI-generated (ChatGPT, #11)
// generates initialization of iterator, end point and step of the for loop
static bool gen_for_init(node_AST_t *n, for_context_t *ctx)
{
    ctx->end  = declare_var("%for_end");
    ctx->step = declare_var("%for_step");

    if (ctx->end == NULL || ctx->step == NULL)
        return false;

    if (!gen_expr(n->as.for_stmt.start_expr))
        return false;

    if (!gen_expr(n->as.for_stmt.end_expr))
        return false;

    if (!emit_op1("POPS", ctx->end))
        return false;

    if (n->as.for_stmt.step_expr == NULL)
    {
        if (!emit("PUSHS int@1"))
            return false;
    }
    else
    {
        if (!gen_expr(n->as.for_stmt.step_expr))
            return false;
    }

    if (!emit_op1("POPS", ctx->step))
        return false;

    ctx->iter = declare_var(n->as.for_stmt.iter_name.data);

    if (ctx->iter == NULL)
        return false;

    return emit_op1("POPS", ctx->iter);
}

// AI-assisted: explained how to implement the CONTROL extension (ChatGPT, #13)
// generates complete for loop and restores the scope of variables afterwards
static bool gen_for(node_AST_t *n)
{
    var_entry_t *saved_scope = vars_top;

    for_context_t ctx = {0};
    ctx.id            = ++label_counter;

    bool ok = gen_for_init(n, &ctx) && emit_fmt("LABEL for$%u$start", ctx.id) && gen_for_condition(n, &ctx) &&
              gen_for_guards(n, &ctx) && gen_body(n->as.for_stmt.body, false) &&
              emit_fmt("LABEL for$%u$update", ctx.id) && emit_fmt("ADD %s %s %s", ctx.iter, ctx.iter, ctx.step) &&
              emit_fmt("JUMP for$%u$start", ctx.id) && emit_fmt("LABEL for$%u$end", ctx.id);

    scope_restore(saved_scope);

    return ok;
}

// generates calling user and built-in functions while also managing their arguments
static bool gen_call(node_AST_t *call)
{
    const char *name = call->as.func_call.func_name.data;

    if (strcmp(name, "print") == 0)
        return gen_print(call);
    if (strcmp(name, "toInt") == 0)
        return gen_simple_builtin(call, "FLOAT2INT");
    if (strcmp(name, "chr") == 0)
        return gen_simple_builtin(call, "INT2CHAR");

    if (strcmp(name, "toStr") == 0 || strcmp(name, "toString") == 0)
        return gen_to_str(call);

    if (strcmp(name, "strLength") == 0 || strcmp(name, "length") == 0)
        return gen_simple_builtin(call, "STRLEN");

    if (strcmp(name, "floor") == 0)
    {
        node_AST_t *arg = call->as.func_call.first_arg;

        if (arg == NULL || arg->next != NULL)
            return false;

        return gen_expr(arg) && gen_floor();
    }

    // arguments from left to right, result will stay on stack
    for (node_AST_t *a = call->as.func_call.first_arg; a != NULL; a = a->next)
    {
        if (!gen_expr(a))
            return false;
    }
    return dynamic_buffer_concat(&body, "CALL fn$") && dynamic_buffer_concat(&body, name) &&
           dynamic_buffer_concat(&body, "\n");
}

// returns string representation of basic data type from bit mask and possibly removes it
static const char *datatype_next_to_str(datatype_t *type, bool remove)
{
    if (DT_CONTAINS_DATATYPE(*type, DT_BOOL))
    {
        if (remove)
            *type &= ~DT_BOOL;
        return "bool";
    }
    else if (DT_CONTAINS_DATATYPE(*type, DT_DOUBLE))
    {
        if (remove)
            *type &= ~DT_DOUBLE;
        return "float";
    }
    else if (DT_CONTAINS_DATATYPE(*type, DT_INT))
    {
        if (remove)
            *type &= ~DT_INT;
        return "int";
    }
    else if (DT_CONTAINS_DATATYPE(*type, DT_STRING))
    {
        if (remove)
            *type &= ~DT_STRING;
        return "string";
    }
    else if (DT_CONTAINS_DATATYPE(*type, DT_UNIT))
    {
        if (remove)
            *type &= ~DT_UNIT;
        return "nil";
    }
    else
        return NULL;
}

// generates match construction including pattern comparisons, conditions and individual branches
static bool gen_match(node_AST_t *match)
{
    var_entry_t *saved_scope = vars_top;

    unsigned shared_label = ++label_counter;
    unsigned offs         = 0;

    // tested expression local var
    char *test_expr = malloc(strlen("m*expr&") + 11);
    if (test_expr == NULL)
    {
        scope_restore(saved_scope);
        return false;
    }
    sprintf(test_expr, "m*expr&%u", shared_label);

    // tested type string local var
    char *type_str = malloc(strlen("m*tp&") + 11);
    if (type_str == NULL)
    {
        free(test_expr);
        scope_restore(saved_scope);
        return false;
    }
    sprintf(type_str, "m*tp&%u", shared_label);

    declare_var(test_expr);
    declare_var(type_str);

    // resolve test_expr and save it
    if (!gen_expr(match->as.match_stmt.tested_expr))
        goto err_exit;
    if (!emit_fmt("POPS %s", lookup_var(test_expr)) ||
        !emit_fmt("TYPE %s %s", lookup_var(type_str), lookup_var(test_expr)))
    {
        goto err_exit;
    }

    node_AST_t *branch = match->as.match_stmt.first_case;

    while (branch != NULL)
    {
        switch (branch->as.case_branch.pat_kind)
        {
        case CASE_PAT_LITERAL:

            // resolve the "literal" expr
            if (!gen_expr(branch->as.case_branch.pat_node))
                goto err_exit;

            // expr result in tmp1
            if (!emit("POPS GF@%tmp1"))
            {
                goto err_exit;
            }

            // expr type in tmp2
            if (!emit("TYPE GF@%tmp2 GF@%tmp1") ||
                !emit_fmt("JUMPIFNEQ m*tch%u&%u GF@%%tmp2 %s", shared_label, offs, lookup_var(type_str)) ||
                !emit_fmt("JUMPIFNEQ m*tch%u&%u GF@%%tmp1 %s", shared_label, offs, lookup_var(test_expr)))
            {
                goto err_exit;
            }

            break;

        case CASE_PAT_TYPED_VAR: {
            const char *var_type_str;
            semantic_datatype_t *pat_type = branch->as.case_branch.pat_type;

            // base types
            while ((var_type_str = datatype_next_to_str(&pat_type->base_type, true)) != NULL)
            {
                if (!emit_fmt("JUMPIFEQ m*tchs%u&%u %s string@%s", shared_label, offs, lookup_var(type_str),
                              var_type_str))
                {
                    goto err_exit;
                }
            }

            // classes
            if (pat_type->class_types_count > 0)
            {
                // must be array
                if (!emit_fmt("JUMPIFNEQ m*tch%u&%u %s string@array", shared_label, offs, lookup_var(type_str)))
                    goto err_exit;

                // check if the array class matches
                for (size_t i = 0; i < pat_type->class_types_count; i++)
                {
                    // save array name to tmp4 and compare
                    if (!emit_fmt("ARRAYGET GF@%%tmp4 %s int@0", lookup_var(test_expr)) ||
                        !emit_fmt("JUMPIFEQ m*tchs%u&%u GF@%%tmp4 string@%s", shared_label, offs,
                                  class_ids_vector_get_data(&pat_type->class_types.class_ids, i)))
                    {
                        goto err_exit;
                    }
                }
            }

            if (!emit_fmt("JUMP m*tch%u&%u", shared_label, offs) || !emit_fmt("LABEL m*tchs%u&%u", shared_label, offs))
            {
                goto err_exit;
            }

            if (!declare_var(branch->as.case_branch.ident_name.data) ||
                !emit_fmt("MOVE %s %s", lookup_var(branch->as.case_branch.ident_name.data), lookup_var(test_expr)))
            {
                goto err_exit;
            }

            break;
        }

        case CASE_PAT_CONSTRUCT: {
            // compare class, push values
            char *class_name = branch->as.case_branch.ident_name.data;

            // compare if it is a class
            if (!emit_fmt("JUMPIFNEQ m*tch%u&%u %s string@array", shared_label, offs, lookup_var(type_str)))
                goto err_exit;

            // save array name to tmp4 and compare
            if (!emit_fmt("ARRAYGET GF@%%tmp4 %s int@0", lookup_var(test_expr)) ||
                !emit_fmt("JUMPIFNEQ m*tch%u&%u GF@%%tmp4 string@%s", shared_label, offs, class_name))
            {
                goto err_exit;
            }

            // push all members of the array
            node_AST_t *des_id = branch->as.case_branch.first_destruct_id;
            unsigned arr_idx   = 1;
            while (des_id != NULL)
            {
                char *id = des_id->as.ident.name.data;
                if (!declare_var(id))
                    goto err_exit;
                if (!emit_fmt("ARRAYGET %s %s int@%u", lookup_var(id), lookup_var(test_expr), arr_idx))
                {
                    goto err_exit;
                }

                arr_idx++;
                des_id = des_id->next;
            }

            break;
        }
        case CASE_PAT_WILDCARD:
            // nothing to do here, just pass
            break;
        }

        // resolve if guards
        node_AST_t *guard = branch->as.case_branch.first_guard;
        while (guard != NULL)
        {
            if (!gen_expr(guard))
                goto err_exit;

            // if false, skip
            if (!emit("PUSHS bool@false") || !emit_fmt("JUMPIFEQS m*tch%u&%u", shared_label, offs))
            {
                goto err_exit;
            }

            guard = guard->next;
        }

        //!! TODO resolve body
        if (!gen_body(branch->as.case_branch.body_expr, true))
            goto err_exit;

        // if here (in code), skip the next cases
        if (!emit_fmt("JUMP m*tch%u&end", shared_label))
            goto err_exit;

        // set label here
        if (!emit_fmt("LABEL m*tch%u&%u", shared_label, offs))
            goto err_exit;

        offs++;
        branch = branch->next;
    }

    // place end label
    if (!emit_fmt("LABEL m*tch%u&end", shared_label))
        goto err_exit;

    scope_restore(saved_scope);
    free(type_str);
    free(test_expr);
    return true;

err_exit:
    scope_restore(saved_scope);
    free(type_str);
    free(test_expr);
    return false;
}

// generates a class instance represented by an array
static bool gen_class_construct(node_AST_t *class_construct)
{
    assert(class_construct->semantic_type != NULL); // TODO debug
    char *class_name = class_construct->as.class_construct.class_name.data;
    size_t arr_size  = class_construct->semantic_type->class_types.class_types[0].base_types.count;
    if (!emit_fmt("NEWARRAY GF@%%tmp1 int@%zu", arr_size + 1) ||       //+1 for tag
        !emit_fmt("ARRAYSET GF@%%tmp1 int@0 string@%s", class_name) || // first elem will be classname
        !emit("PUSHS GF@%tmp1"))
    {
        return false;
    }

    // go through all arguments and write into array
    node_AST_t *arg   = class_construct->as.class_construct.first_arg;
    unsigned curr_idx = 0;
    while (arg != NULL)
    {
        if (!gen_expr(arg))
            return false;

        if (!emit("POPS GF@%tmp1") ||                                         // result of the expression
            !emit("POPS GF@%tmp2") ||                                         // array
            !emit_fmt("ARRAYSET GF@%%tmp2 int@%u GF@%%tmp1", curr_idx + 1) || // set
            !emit("PUSHS GF@%tmp2"))                                          // push back on
        {
            return false;
        }

        curr_idx++;
        arg = arg->next;
    }

    return true;
}

// retrieves a class attribute and pushes it's value onto the stack
static bool gen_class_access(node_AST_t *class_acc)
{
    if (!gen_expr(class_acc->as.class_access.expr))
        return false;

    // now the array is on the top of the stack
    if (!emit("POPS GF@%tmp1") ||
        !emit_fmt("ARRAYGET GF@%%tmp2 GF@%%tmp1 int@%u",
                  class_acc->as.class_access.data_index + 1) || // first one is name
        !emit("PUSHS GF@%tmp2"))
    {
        return false;
    }

    return true;
}

// generates expression evaluation based on the node type and puts the result on the stack
STATIC bool gen_expr(node_AST_t *n)
{
    switch (n->type)
    {
    case AST_LITERAL:
        // PUSHS datatype@value
        return gen_literal(&n->as.literal.lit);
    case AST_IDENTIFIER: {
        const char *gen_name = lookup_var(n->as.ident.name.data);
        if (gen_name == NULL)
            return false;
        return emit_op1("PUSHS", gen_name);
    }
    case AST_BIN_OP:
        return gen_bin_op(n);
    case AST_CAST_INT2FLOAT:
        return gen_expr(n->as.cast.operand) && emit("INT2FLOATS");
    case AST_FUNC_CALL:
        return gen_call(n);
    case AST_IF:
        return gen_stmt(n, true);
    case AST_UNARY_OP:
        return gen_unary_op(n);
    case AST_IPS_STRING:
        return gen_ips_string(n);
    case AST_CLASS_CONSTRUCT:
        return gen_class_construct(n);
    case AST_CLASS_ACCESS:
        return gen_class_access(n);
    case AST_MATCH:
        return gen_match(n);

    default:
        return false;
    }
    return true;
}

// AI-generated, adapted manually (Claude, #5, #7)
// generates individual statements and based on keeping the value it either puts or doesn't put the result to the stack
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
    case AST_FOR: {
        if (!gen_for(n))
            return false;
        break;
    }

    default:
        // anything else is an expression used as statement
        if (!gen_expr(n))
            return false;
        return keep_value ? true : emit("POPS GF@%discard");
    }

    // declaration and initiation doesn't have a value,if the called functions wants the value, return ()
    return keep_value ? emit("PUSHS nil@nil") : true;
}

// AI-generated, adapted manually (Claude, #5)
// generates sequence of statements in a block and makes sure to restore the scope afterwards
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

// AI-generated, adapted manually (Claude, #6)
// generates complete definition of a function including it's frame, parameters, local variables and body
STATIC bool gen_function(node_AST_t *fn, FILE *out)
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
    bool returns_unit       = fn->as.fun_decl.ret_type != NULL && fn->as.fun_decl.ret_type->base_type == DT_UNIT;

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
             write_out(out, "\nCREATEFRAME\nPUSHFRAME\n") && write_out(out, defvars.data) && write_out(out, body.data);
    }

    vars_reset(); // reset even with error
    return ok;
}

// AI-assisted: fixed-label builtin functions (readInt, readDouble, readLine, readBoolean, ord, subStr) (Claude, #8)
// builtins with a fixed label; arguments come on the stack, the result is pushed back
static const char BUILTINS_CODE[] = "LABEL fn$readInt\n"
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

                                    "LABEL fn$readLine\n"
                                    "READ GF@%tmp1 string\n"
                                    "TYPE GF@%tmp2 GF@%tmp1\n"
                                    "JUMPIFNEQ fn$readLine$ok GF@%tmp2 string@nil\n"
                                    "MOVE GF@%tmp1 string@\n"
                                    "LABEL fn$readLine$ok\n"
                                    "PUSHS GF@%tmp1\n"
                                    "RETURN\n"

                                    "LABEL fn$readBoolean\n"
                                    "READ GF@%tmp1 bool\n"
                                    "TYPE GF@%tmp2 GF@%tmp1\n"
                                    "JUMPIFNEQ fn$readBoolean$ok GF@%tmp2 string@nil\n"
                                    "MOVE GF@%tmp1 bool@false\n"
                                    "LABEL fn$readBoolean$ok\n"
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
                                    "EXIT int@40\n"

                                    "LABEL fn$readIntMaybe\n"
                                    "READ GF@%tmp1 int\n"
                                    "PUSHS GF@%tmp1\n"
                                    "RETURN\n"

                                    "LABEL fn$readDoubleMaybe\n"
                                    "READ GF@%tmp1 float\n"
                                    "PUSHS GF@%tmp1\n"
                                    "RETURN\n";

// AI-assisted: program skeleton, @main call, builtins emission (Claude, #6)
// initializes the generator and creates the complete translated program
bool generate_code(node_AST_t *program, FILE *out)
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
        {
            main_name = d->as.fun_decl.name.data;
        }
    }

    bool ok = main_name != NULL &&
              write_out(out, ".IFJcode26\n"
                             "DEFVAR GF@%tmp1\n"
                             "DEFVAR GF@%tmp2\n"
                             "DEFVAR GF@%tmp3\n"
                             "DEFVAR GF@%tmp4\n"
                             "DEFVAR GF@%tmp5\n"
                             "DEFVAR GF@%discard\n"
                             "CALL fn$") &&
              write_out(out, main_name) && write_out(out, "\nPOPS GF@%discard\nEXIT int@0\n");

    for (node_AST_t *d = program->as.program.first_decl; ok && d != NULL; d = d->next)
    {
        if (d->type == AST_FUN_DECL)
        {
            ok = gen_function(d, out);
        }
    }

    ok = ok && write_out(out, BUILTINS_CODE);

    vars_reset();
    dynamic_buffer_free(&defvars);
    dynamic_buffer_free(&body);
    return ok;
}
