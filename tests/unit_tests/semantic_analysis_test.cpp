/**
 * @file semantic_analysis_test.cpp
 * @brief Thorough isolated GoogleTest suite for IFJ26 semantic analysis
 *
 * Covers Core IFJ26 + chosen extensions:
 *   FUNEXP, BOOLTHEN, CONTROL, ALGEBDT, INTERPOLATEDS, EXTKW (+ VALMEM & Built-ins)
 *
 * Every check runs in a forked child process with stderr capture so that
 * exit(err_code), assert() aborts, or segfaults never stop the remaining tests
 * and every failure prints the exact discrepancy.
 */

#include <gtest/gtest.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <sstream>
#include <string>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" {
#include "ast.h"
#include "semantic_analysis.h"
#include "tokens.h"
#include "util.h"
}

// ============================================================================
// ERROR CODES (IFJ26 Spec Section 6) & SUBPROCESS ISOLATION RUNNER
// ============================================================================

namespace {

constexpr int ERR_OK     = 0;
constexpr int ERR_UNDEF  = 3;  // Undefined function/var/type; missing @main
constexpr int ERR_REDEF  = 4;  // Redefinition of function/var/type/extension/param
constexpr int ERR_PARAMS = 5;  // Wrong arg count/type; @main has parameters
constexpr int ERR_TYPE   = 6;  // Type compatibility / inference error; non-Unit @main
constexpr int ERR_IMMUT  = 7;  // Write to val / parameter / iterator / pattern var
constexpr int ERR_OTHER  = 10; // Non-exhaustive match, literal step 0, forbidden return

// Internal sentinel exit codes reserved for the test harness (outside 0..99)
constexpr int EXIT_UNEXPECTED_OK    = 200;
constexpr int EXIT_RETURNED_FALSE   = 201;
constexpr int EXIT_AST_CHECK_FAILED = 202;

const char *error_code_name(int code)
{
    switch (code)
    {
    case 0:  return "OK";
    case 1:  return "LEXICAL_ERROR (likely unset err_code initialized to LEXICAL_ERROR)";
    case 2:  return "SYNTAX_ERROR";
    case 3:  return "ERR_UNDEF (3)";
    case 4:  return "ERR_REDEF (4)";
    case 5:  return "ERR_PARAMS (5)";
    case 6:  return "ERR_TYPE (6)";
    case 7:  return "ERR_IMMUT (7)";
    case 10: return "ERR_OTHER (10)";
    case 99: return "INTERNAL_ERROR (99)";
    default: return "UNKNOWN_EXIT_CODE";
    }
}

const char *signal_name(int sig)
{
    switch (sig)
    {
    case SIGABRT: return "SIGABRT (likely failed assert() or heap corruption)";
    case SIGSEGV: return "SIGSEGV (segmentation fault / null or invalid pointer)";
    case SIGFPE:  return "SIGFPE (arithmetic exception)";
    case SIGBUS:  return "SIGBUS (bus error)";
    case SIGILL:  return "SIGILL (illegal instruction)";
    case SIGKILL: return "SIGKILL";
    default:      return "UNKNOWN_SIGNAL";
    }
}

struct SubprocessResult {
    bool exited        = false;
    int exit_code      = -1;
    bool signaled      = false;
    int term_signal    = 0;
    std::string stderr_output;
};

SubprocessResult run_in_subprocess(const std::function<void()> &child_fn)
{
    SubprocessResult res;
    int pipe_fd[2];
    if (pipe(pipe_fd) != 0)
    {
        res.stderr_output = "Failed to create pipe for subprocess test";
        return res;
    }

    // Flush parent stdio buffers before fork so GoogleTest output is not duplicated
    std::fflush(nullptr);

    pid_t pid = fork();
    if (pid < 0)
    {
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        res.stderr_output = "fork() failed";
        return res;
    }

    if (pid == 0)
    {
        close(pipe_fd[0]);
        dup2(pipe_fd[1], STDERR_FILENO);
        close(pipe_fd[1]);

        child_fn();
        _exit(0);
    }

    // Parent: read captured stderr until child closes it
    close(pipe_fd[1]);
    char buf[512];
    for (;;)
    {
        ssize_t n = read(pipe_fd[0], buf, sizeof(buf));
        if (n > 0)
        {
            res.stderr_output.append(buf, static_cast<size_t>(n));
        }
        else if (n == 0)
        {
            break;
        }
        else if (errno != EINTR)
        {
            break;
        }
    }
    close(pipe_fd[0]);

    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}

    if (WIFEXITED(status))
    {
        res.exited    = true;
        res.exit_code = WEXITSTATUS(status);
    }
    else if (WIFSIGNALED(status))
    {
        res.signaled    = true;
        res.term_signal = WTERMSIG(status);
    }

    return res;
}

std::string format_stderr(const std::string &s)
{
    if (s.empty())
        return "";
    return "\n  Child stderr:\n    " + s;
}

void check_sem_ok(node_AST_t *prog, const char *file, int line, const char *desc = nullptr,
                  const std::function<std::string()> &post_check = nullptr)
{
    SubprocessResult res = run_in_subprocess([&]() {
        bool ok = semantic_analysis(prog);
        if (!ok)
        {
            _exit(EXIT_RETURNED_FALSE);
        }
        if (post_check)
        {
            std::string err = post_check();
            if (!err.empty())
            {
                std::fprintf(stderr, "%s\n", err.c_str());
                std::fflush(stderr);
                _exit(EXIT_AST_CHECK_FAILED);
            }
        }
        // Also verify ast_node_free doesn't crash on the mutated AST
        ast_node_free(prog);
        _exit(ERR_OK);
    });

    // Free parent's untouched copy of the AST
    ast_node_free(prog);

    std::string prefix = desc ? (std::string("[") + desc + "] ") : "";

    if (res.signaled)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: success (return true, exit 0)\n"
                                   << "  Actual:   crashed with signal " << res.term_signal << " — "
                                   << signal_name(res.term_signal) << format_stderr(res.stderr_output);
    }
    else if (!res.exited)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Subprocess did not exit normally"
                                   << format_stderr(res.stderr_output);
    }
    else if (res.exit_code == EXIT_RETURNED_FALSE)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: success (return true)\n"
                                   << "  Actual:   semantic_analysis() returned false without calling exit()"
                                   << format_stderr(res.stderr_output);
    }
    else if (res.exit_code == EXIT_AST_CHECK_FAILED)
    {
        ADD_FAILURE_AT(file, line) << prefix << "semantic_analysis() succeeded, but AST post-check failed:"
                                   << format_stderr(res.stderr_output);
    }
    else if (res.exit_code != ERR_OK)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: success (return true, exit 0)\n"
                                   << "  Actual:   exited with code " << res.exit_code << " — "
                                   << error_code_name(res.exit_code) << format_stderr(res.stderr_output);
    }
}

void check_sem_err(node_AST_t *prog, int expected_code, const char *file, int line, const char *desc = nullptr)
{
    SubprocessResult res = run_in_subprocess([&]() {
        bool ok = semantic_analysis(prog);
        if (ok)
        {
            _exit(EXIT_UNEXPECTED_OK);
        }
        _exit(EXIT_RETURNED_FALSE);
    });

    ast_node_free(prog);

    std::string prefix = desc ? (std::string("[") + desc + "] ") : "";

    if (res.signaled)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: exit code " << expected_code << " — "
                                   << error_code_name(expected_code) << "\n"
                                   << "  Actual:   crashed with signal " << res.term_signal << " — "
                                   << signal_name(res.term_signal) << format_stderr(res.stderr_output);
    }
    else if (!res.exited)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Subprocess did not exit normally"
                                   << format_stderr(res.stderr_output);
    }
    else if (res.exit_code == EXIT_UNEXPECTED_OK)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: exit code " << expected_code << " — "
                                   << error_code_name(expected_code) << "\n"
                                   << "  Actual:   semantic_analysis() returned true (accepted invalid program!)"
                                   << format_stderr(res.stderr_output);
    }
    else if (res.exit_code == EXIT_RETURNED_FALSE)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: exit code " << expected_code << " — "
                                   << error_code_name(expected_code) << "\n"
                                   << "  Actual:   semantic_analysis() returned false instead of calling exit("
                                   << expected_code << ")" << format_stderr(res.stderr_output);
    }
    else if (res.exit_code != expected_code)
    {
        ADD_FAILURE_AT(file, line) << prefix << "Expected: exit code " << expected_code << " — "
                                   << error_code_name(expected_code) << "\n"
                                   << "  Actual:   exit code " << res.exit_code << " — "
                                   << error_code_name(res.exit_code) << format_stderr(res.stderr_output);
    }
}

} // namespace

#define EXPECT_SEM_OK(prog)                     check_sem_ok((prog), __FILE__, __LINE__)
#define EXPECT_SEM_OK_DESC(prog, desc)          check_sem_ok((prog), __FILE__, __LINE__, (desc))
#define EXPECT_SEM_OK_CHECK(prog, desc, fn)     check_sem_ok((prog), __FILE__, __LINE__, (desc), (fn))
#define EXPECT_SEM_ERR(prog, code)              check_sem_err((prog), (code), __FILE__, __LINE__)
#define EXPECT_SEM_ERR_DESC(prog, code, desc)   check_sem_err((prog), (code), __FILE__, __LINE__, (desc))

// ============================================================================
// AST BUILDER HELPERS (matching syntactic_analysis.c memory ownership 1:1)
// ============================================================================

namespace {

char *heap_strdup(const char *s)
{
    size_t len = std::strlen(s) + 1;
    char *copy = static_cast<char *>(std::malloc(len));
    std::memcpy(copy, s, len);
    return copy;
}

dynamic_buffer_t make_db(const char *s)
{
    dynamic_buffer_t db{};
    dynamic_buffer_init(&db, std::strlen(s) + 16);
    dynamic_buffer_concat(&db, s);
    return db;
}

node_AST_t *chain(std::initializer_list<node_AST_t *> nodes)
{
    node_AST_t *head = nullptr;
    for (node_AST_t *n : nodes)
    {
        ast_append_node(&head, n);
    }
    return head;
}

// --- Type Builders ---

semantic_datatype_t *t_base(datatype_t dt)
{
    semantic_datatype_t *t = ast_type_create();
    ast_type_add_base_type(t, dt);
    return t;
}

semantic_datatype_t *t_int()    { return t_base(DT_INT); }
semantic_datatype_t *t_double() { return t_base(DT_DOUBLE); }
semantic_datatype_t *t_string() { return t_base(DT_STRING); }
semantic_datatype_t *t_bool()   { return t_base(DT_BOOL); }
semantic_datatype_t *t_unit()   { return t_base(DT_UNIT); }

semantic_datatype_t *t_named(const char *name)
{
    semantic_datatype_t *t = ast_type_create();
    ast_type_add_class_id(t, heap_strdup(name));
    return t;
}

semantic_datatype_t *t_union(datatype_t base_mask, std::initializer_list<const char *> names = {})
{
    semantic_datatype_t *t = ast_type_create();
    if (base_mask != DT_EMPTY)
    {
        ast_type_add_base_type(t, base_mask);
    }
    for (const char *name : names)
    {
        ast_type_add_class_id(t, heap_strdup(name));
    }
    return t;
}

// --- Expression Builders ---

node_AST_t *n_int(int val)
{
    literal_t lit{};
    lit.lit_type    = LT_INT;
    lit.integer_val = val;
    return ast_create_literal_node(lit);
}

node_AST_t *n_double(double val)
{
    literal_t lit{};
    lit.lit_type   = LT_DOUBLE;
    lit.double_val = val;
    return ast_create_literal_node(lit);
}

node_AST_t *n_bool(bool val)
{
    literal_t lit{};
    lit.lit_type = LT_BOOL;
    lit.bool_val = val;
    return ast_create_literal_node(lit);
}

node_AST_t *n_str(const char *s)
{
    literal_t lit{};
    lit.lit_type   = LT_STRING;
    lit.string_val = heap_strdup(s);
    return ast_create_literal_node(lit);
}

node_AST_t *n_unit()
{
    literal_t lit{};
    lit.lit_type = LT_UNIT;
    return ast_create_literal_node(lit);
}

node_AST_t *n_id(const char *name)
{
    node_AST_t *n    = ast_node_create(AST_IDENTIFIER);
    n->as.ident.name = make_db(name);
    return n;
}

node_AST_t *n_bin(operator_t op, node_AST_t *lhs, node_AST_t *rhs)
{
    node_AST_t *n        = ast_node_create(AST_BIN_OP);
    n->as.bin_op.op_type = TT_OPERATOR;
    n->as.bin_op.op      = op;
    n->as.bin_op.left    = lhs;
    n->as.bin_op.right   = rhs;
    return n;
}

node_AST_t *n_bop(bool_operator_t op, node_AST_t *lhs, node_AST_t *rhs)
{
    node_AST_t *n        = ast_node_create(AST_BIN_OP);
    n->as.bin_op.op_type = TT_BOOL_OPERATOR;
    n->as.bin_op.bool_op = op;
    n->as.bin_op.left    = lhs;
    n->as.bin_op.right   = rhs;
    return n;
}

node_AST_t *n_unary(operator_t op, node_AST_t *operand)
{
    node_AST_t *n          = ast_node_create(AST_UNARY_OP);
    n->as.unary_op.op_type = TT_OPERATOR;
    n->as.unary_op.op      = op;
    n->as.unary_op.operand = operand;
    return n;
}

node_AST_t *n_not(node_AST_t *operand)
{
    node_AST_t *n          = ast_node_create(AST_UNARY_OP);
    n->as.unary_op.op_type = TT_BOOL_OPERATOR;
    n->as.unary_op.bool_op = BOP_NOT;
    n->as.unary_op.operand = operand;
    return n;
}

node_AST_t *n_call(const char *name, std::initializer_list<node_AST_t *> args = {})
{
    node_AST_t *n             = ast_node_create(AST_FUNC_CALL);
    n->as.func_call.func_name = make_db(name);
    n->as.func_call.first_arg = chain(args);
    return n;
}

node_AST_t *n_member(node_AST_t *target, const char *name, bool has_parens = false,
                     std::initializer_list<node_AST_t *> args = {})
{
    node_AST_t *n                   = ast_node_create(AST_MEMBER_ACCESS);
    n->as.member_access.target      = target;
    n->as.member_access.member_name = make_db(name);
    n->as.member_access.has_parens  = has_parens;
    n->as.member_access.first_arg   = chain(args);
    return n;
}

node_AST_t *n_ips_text(const char *text)
{
    node_AST_t *n      = ast_node_create(AST_IPS_TEXT_PART);
    n->as.ips_text.text = heap_strdup(text);
    return n;
}

node_AST_t *n_ips(std::initializer_list<node_AST_t *> parts)
{
    node_AST_t *n               = ast_node_create(AST_IPS_STRING);
    n->as.ips_string.first_part = chain(parts);
    return n;
}

// --- Statement & Control Builders ---

node_AST_t *n_block(std::initializer_list<node_AST_t *> stmts)
{
    node_AST_t *n          = ast_node_create(AST_BLOCK);
    n->as.block.first_stmt = chain(stmts);
    return n;
}

node_AST_t *n_val(const char *name, semantic_datatype_t *dt, node_AST_t *init)
{
    node_AST_t *n                = ast_node_create(AST_VAR_DECL);
    n->as.var_decl.kind          = VAR_KIND_VAL;
    n->as.var_decl.name          = make_db(name);
    n->as.var_decl.declared_type = dt;
    n->as.var_decl.init_expr     = init;
    return n;
}

node_AST_t *n_var(const char *name, semantic_datatype_t *dt, node_AST_t *init)
{
    node_AST_t *n                = ast_node_create(AST_VAR_DECL);
    n->as.var_decl.kind          = VAR_KIND_VAR;
    n->as.var_decl.name          = make_db(name);
    n->as.var_decl.declared_type = dt;
    n->as.var_decl.init_expr     = init;
    return n;
}

node_AST_t *n_assign(const char *name, node_AST_t *expr)
{
    node_AST_t *n            = ast_node_create(AST_ASSIGN);
    n->as.assign.target_name = make_db(name);
    n->as.assign.expr        = expr;
    return n;
}

node_AST_t *n_return(node_AST_t *expr = nullptr)
{
    node_AST_t *n            = ast_node_create(AST_RETURN);
    n->as._return.expression = expr;
    return n;
}

node_AST_t *n_if(node_AST_t *cond, node_AST_t *then_b, node_AST_t *else_b = nullptr, bool is_expr = false)
{
    node_AST_t *n               = ast_node_create(AST_IF);
    n->as.if_stmt.is_expression = is_expr;
    n->as.if_stmt.cond          = cond;
    n->as.if_stmt.then_body     = then_b;
    n->as.if_stmt.else_body     = else_b;
    return n;
}

node_AST_t *n_while(node_AST_t *cond, node_AST_t *body)
{
    node_AST_t *n         = ast_node_create(AST_WHILE);
    n->as.while_stmt.cond = cond;
    n->as.while_stmt.body = body;
    return n;
}

node_AST_t *n_for(const char *iter, for_range_kind_t kind, node_AST_t *start, node_AST_t *end,
                  node_AST_t *step, std::initializer_list<node_AST_t *> guards, node_AST_t *body)
{
    node_AST_t *n             = ast_node_create(AST_FOR);
    n->as.for_stmt.iter_name  = make_db(iter);
    n->as.for_stmt.range_kind = kind;
    n->as.for_stmt.start_expr = start;
    n->as.for_stmt.end_expr   = end;
    n->as.for_stmt.step_expr  = step;
    n->as.for_stmt.first_guard = chain(guards);
    n->as.for_stmt.body       = body;
    return n;
}

node_AST_t *n_case_wild(node_AST_t *body)
{
    node_AST_t *n               = ast_node_create(AST_CASE_BRANCH);
    n->as.case_branch.pat_kind  = CASE_PAT_WILDCARD;
    n->as.case_branch.body_expr = body;
    return n;
}

node_AST_t *n_case_lit(node_AST_t *lit, node_AST_t *body, std::initializer_list<node_AST_t *> guards = {})
{
    node_AST_t *n                 = ast_node_create(AST_CASE_BRANCH);
    n->as.case_branch.pat_kind    = CASE_PAT_LITERAL;
    n->as.case_branch.pat_node    = lit;
    n->as.case_branch.first_guard = chain(guards);
    n->as.case_branch.body_expr   = body;
    return n;
}

node_AST_t *n_case_typed(const char *var_name, semantic_datatype_t *dt, node_AST_t *body,
                         std::initializer_list<node_AST_t *> guards = {})
{
    node_AST_t *n                 = ast_node_create(AST_CASE_BRANCH);
    n->as.case_branch.pat_kind    = CASE_PAT_TYPED_VAR;
    n->as.case_branch.ident_name  = make_db(var_name);
    n->as.case_branch.pat_type    = dt;
    n->as.case_branch.first_guard = chain(guards);
    n->as.case_branch.body_expr   = body;
    return n;
}

node_AST_t *n_case_construct(const char *cls_name, std::initializer_list<const char *> field_vars,
                             node_AST_t *body, std::initializer_list<node_AST_t *> guards = {})
{
    node_AST_t *n                = ast_node_create(AST_CASE_BRANCH);
    n->as.case_branch.pat_kind   = CASE_PAT_CONSTRUCT;
    n->as.case_branch.ident_name = make_db(cls_name);
    node_AST_t *destruct_head    = nullptr;
    for (const char *v : field_vars)
    {
        ast_append_node(&destruct_head, n_id(v));
    }
    n->as.case_branch.first_destruct_id = destruct_head;
    n->as.case_branch.first_guard       = chain(guards);
    n->as.case_branch.body_expr         = body;
    return n;
}

node_AST_t *n_match(node_AST_t *tested, std::initializer_list<node_AST_t *> cases)
{
    node_AST_t *n                = ast_node_create(AST_MATCH);
    n->as.match_stmt.tested_expr = tested;
    n->as.match_stmt.first_case  = chain(cases);
    return n;
}

// --- Top-Level Declaration Builders ---

node_AST_t *n_param(const char *name, semantic_datatype_t *dt)
{
    node_AST_t *n         = ast_node_create(AST_PARAM);
    n->as.param.name      = make_db(name);
    n->as.param.data_type = dt;
    return n;
}

node_AST_t *n_fun(const char *name, std::initializer_list<node_AST_t *> params, semantic_datatype_t *ret,
                  node_AST_t *body, bool is_main = false, bool has_parens = true)
{
    node_AST_t *n                   = ast_node_create(AST_FUN_DECL);
    n->as.fun_decl.is_main          = is_main;
    n->as.fun_decl.has_param_parens = has_parens;
    n->as.fun_decl.name             = make_db(name);
    n->as.fun_decl.first_param      = chain(params);
    n->as.fun_decl.ret_type         = ret;
    n->as.fun_decl.body             = body;
    return n;
}

node_AST_t *n_main(node_AST_t *body, const char *name = "main")
{
    return n_fun(name, {}, t_unit(), body, /*is_main=*/true, /*has_parens=*/true);
}

node_AST_t *n_case_class(const char *name, std::initializer_list<node_AST_t *> fields)
{
    node_AST_t *n                = ast_node_create(AST_CASE_CLASS);
    n->as.case_class.name        = make_db(name);
    n->as.case_class.first_field = chain(fields);
    return n;
}

node_AST_t *n_type_alias(const char *name, semantic_datatype_t *target)
{
    node_AST_t *n                = ast_node_create(AST_TYPE_ALIAS);
    n->as.type_alias.alias_name  = make_db(name);
    n->as.type_alias.target_type = target;
    return n;
}

node_AST_t *n_extension(const char *recv_name, semantic_datatype_t *recv_type,
                        std::initializer_list<node_AST_t *> methods)
{
    node_AST_t *n                = ast_node_create(AST_EXTENSION);
    n->as.extension.recv_name    = make_db(recv_name);
    n->as.extension.recv_type    = recv_type;
    n->as.extension.first_method = chain(methods);
    return n;
}

node_AST_t *n_prog(std::initializer_list<node_AST_t *> decls)
{
    node_AST_t *p            = ast_node_create(AST_PROGRAM);
    p->as.program.first_decl = chain(decls);
    return p;
}

node_AST_t *n_prog_main(std::initializer_list<node_AST_t *> stmts)
{
    return n_prog({n_main(n_block(stmts))});
}

} // namespace

// ============================================================================
// 1. PROGRAM STRUCTURE & @main (Spec Section 2)
// ============================================================================

TEST(SemanticMainTest, MinimalValidMain)
{
    EXPECT_SEM_OK(n_prog({n_main(n_block({n_unit()}), "runFoo")}));
}

TEST(SemanticMainTest, MainDiscardsNonUnitLastExpressionWhenExplicitUnit)
{
    EXPECT_SEM_OK(n_prog({n_main(n_block({n_int(42)}))}));
}

TEST(SemanticMainTest, MainWithInferredUnitReturnType)
{
    EXPECT_SEM_OK(n_prog({n_fun("run", {}, nullptr, n_block({n_unit()}), true)}));
}

TEST(SemanticMainTest, MissingMainIsError3)
{
    EXPECT_SEM_ERR(n_prog({n_fun("helper", {}, t_int(), n_block({n_int(1)}))}), ERR_UNDEF);
}

TEST(SemanticMainTest, EmptyProgramMissingMainIsError3)
{
    EXPECT_SEM_ERR(n_prog({}), ERR_UNDEF);
}

TEST(SemanticMainTest, DuplicateMainIsError4)
{
    EXPECT_SEM_ERR(n_prog({
        n_main(n_block({n_unit()}), "main1"),
        n_main(n_block({n_unit()}), "main2"),
    }), ERR_REDEF);
}

TEST(SemanticMainTest, MainWithParametersIsError5)
{
    EXPECT_SEM_ERR(n_prog({n_fun("main", {n_param("x", t_int())}, t_unit(), n_block({n_unit()}), true)}), ERR_PARAMS);
}

TEST(SemanticMainTest, MainWithExplicitIntReturnTypeIsError6)
{
    EXPECT_SEM_ERR(n_prog({n_fun("main", {}, t_int(), n_block({n_int(0)}), true)}), ERR_TYPE);
}

TEST(SemanticMainTest, MainWithInferredIntReturnTypeIsError6)
{
    EXPECT_SEM_ERR(n_prog({n_fun("main", {}, nullptr, n_block({n_int(0)}), true)}), ERR_TYPE);
}

// ============================================================================
// 2. VARIABLES, INITIALIZATION, ASSIGNMENT & SCOPING (Spec Section 2.2)
// ============================================================================

TEST(SemanticVarScopeTest, ExplicitAndInferredDeclarations)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("a", t_int(), n_int(1)),
        n_val("b", t_double(), n_double(2.5)),
        n_val("c", t_string(), n_str("hi")),
        n_val("d", t_bool(), n_bool(true)),
        n_val("u", t_unit(), n_unit()),
        n_var("ia", nullptr, n_int(10)),
        n_var("id", nullptr, n_double(1.0)),
        n_var("is", nullptr, n_str("abc")),
        n_var("ib", nullptr, n_bool(false)),
        n_var("iu", nullptr, n_unit()),
    }));
}

TEST(SemanticVarScopeTest, ImplicitIntToDoubleWideningInVarInitAndAssignInsertsCast)
{
    node_AST_t *decl = n_var("d", t_double(), n_int(5));
    node_AST_t *asgn = n_assign("d", n_int(7));
    auto *p          = n_prog_main({decl, asgn});

    EXPECT_SEM_OK_CHECK(p, "var init & assign cast", [&]() -> std::string {
        if (decl->as.var_decl.init_expr->type != AST_CAST_INT2FLOAT)
            return "Expected AST_CAST_INT2FLOAT on var_decl.init_expr";
        if (asgn->as.assign.expr->type != AST_CAST_INT2FLOAT)
            return "Expected AST_CAST_INT2FLOAT on assign.expr";
        return "";
    });
}

TEST(SemanticVarScopeTest, NarrowingDoubleToIntInInitIsError6)
{
    EXPECT_SEM_ERR(n_prog_main({n_val("x", t_int(), n_double(3.14))}), ERR_TYPE);
}

TEST(SemanticVarScopeTest, NarrowingDoubleToIntInAssignIsError6)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_var("x", t_int(), n_int(1)),
        n_assign("x", n_double(2.0)),
    }), ERR_TYPE);
}

TEST(SemanticVarScopeTest, IncompatibleInitTypesAreError6)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_int(), n_str("1"))}), ERR_TYPE, "Int = String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_string(), n_int(1))}), ERR_TYPE, "String = Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_bool(), n_int(1))}), ERR_TYPE, "Bool = Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_unit(), n_int(0))}), ERR_TYPE, "Unit = Int");
}

TEST(SemanticVarScopeTest, AssignToValIsError7)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_assign("x", n_int(2)),
    }), ERR_IMMUT);
}

TEST(SemanticVarScopeTest, AssignToFunctionParameterIsError7)
{
    EXPECT_SEM_ERR(n_prog({
        n_fun("f", {n_param("p", t_int())}, t_unit(), n_block({n_assign("p", n_int(5))})),
        n_main(n_block({n_call("f", {n_int(1)})})),
    }), ERR_IMMUT);
}

TEST(SemanticVarScopeTest, UseBeforeDeclarationIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("y", nullptr, n_id("x")),
        n_val("x", nullptr, n_int(1)),
    }), ERR_UNDEF);
}

TEST(SemanticVarScopeTest, SelfReferencingInitWithoutOuterVarIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("x", t_int(), n_bin(OP_PLUS, n_id("x"), n_int(1))),
    }), ERR_UNDEF);
}

TEST(SemanticVarScopeTest, AssignToUndefinedVarIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({n_assign("ghost", n_int(1))}), ERR_UNDEF);
}

TEST(SemanticVarScopeTest, RedefinitionInSameBlockIsError4)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("x", t_int(), n_int(2)),
    }), ERR_REDEF, "two vals same name");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_var("x", t_int(), n_int(1)),
        n_val("x", t_string(), n_str("a")),
    }), ERR_REDEF, "var then val same name");
}

TEST(SemanticVarScopeTest, RedefinitionOfParameterInTopBlockIsError4)
{
    EXPECT_SEM_ERR(n_prog({
        n_fun("f", {n_param("x", t_int())}, t_unit(), n_block({n_val("x", t_int(), n_int(2))})),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF);
}

TEST(SemanticVarScopeTest, ShadowingInNestedBlockWithDifferentTypeAndMutability)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("x", t_int(), n_int(10)),
        n_if(n_bool(true),
             n_block({
                 n_var("x", t_string(), n_str("a")),
                 n_assign("x", n_str("b")),
             }),
             n_block({
                 n_val("x", t_double(), n_double(3.5)),
             })),
        n_val("y", t_int(), n_bin(OP_PLUS, n_id("x"), n_int(1))),
    }));
}

TEST(SemanticVarScopeTest, ShadowingInitCanReadOuterVariable)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_if(n_bool(true), n_block({
            n_val("x", t_int(), n_bin(OP_PLUS, n_id("x"), n_int(1))),
        })),
    }));
}

TEST(SemanticVarScopeTest, OuterVarStillImmutableAfterMutableShadowEndsIsError7)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_if(n_bool(true), n_block({
            n_var("x", t_int(), n_int(2)),
            n_assign("x", n_int(3)),
        })),
        n_assign("x", n_int(4)),
    }), ERR_IMMUT);
}

TEST(SemanticVarScopeTest, VariableNotVisibleOutsideItsBlockIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_if(n_bool(true), n_block({n_val("inner", t_int(), n_int(1))})),
        n_val("outer", t_int(), n_id("inner")),
    }), ERR_UNDEF);
}

// ============================================================================
// 3. FUNCTIONS, CALLS, RECURSION & RETURN RULES (Spec Section 2.3)
// ============================================================================

TEST(SemanticFunctionTest, ForwardCallAndInferredReturnType)
{
    node_AST_t *callee = n_fun("add", {n_param("a", t_int()), n_param("b", t_int())}, nullptr,
                               n_block({n_bin(OP_PLUS, n_id("a"), n_id("b"))}));
    auto *p            = n_prog({
        n_main(n_block({n_val("r", t_int(), n_call("add", {n_int(2), n_int(3)}))})),
        callee,
    });
    EXPECT_SEM_OK_CHECK(p, "inferred ret_type == Int", [&]() -> std::string {
        if (callee->as.fun_decl.ret_type == nullptr)
            return "Expected callee->as.fun_decl.ret_type to be inferred (non-NULL)";
        if (!DT_ARE_SAME_DATATYPES(callee->as.fun_decl.ret_type->base_type, DT_INT))
            return "Expected inferred ret_type to be DT_INT";
        return "";
    });
}

TEST(SemanticFunctionTest, DirectAndMutualRecursionWithExplicitReturnTypes)
{
    EXPECT_SEM_OK(n_prog({
        n_fun("isEven", {n_param("n", t_int())}, t_bool(),
              n_block({
                  n_if(n_bop(BOP_EQ, n_id("n"), n_int(0)), n_block({n_return(n_bool(true))})),
                  n_call("isOdd", {n_bin(OP_MINUS, n_id("n"), n_int(1))}),
              })),
        n_fun("isOdd", {n_param("n", t_int())}, t_bool(),
              n_block({
                  n_if(n_bop(BOP_EQ, n_id("n"), n_int(0)), n_block({n_return(n_bool(false))})),
                  n_call("isEven", {n_bin(OP_MINUS, n_id("n"), n_int(1))}),
              })),
        n_main(n_block({n_val("b", t_bool(), n_call("isEven", {n_int(4)}))})),
    }));
}

TEST(SemanticFunctionTest, DirectRecursionWithoutReturnTypeIsError6)
{
    // Spec 2.3: explicit return type required for recursion; violation is type error 6
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("rec", {n_param("n", t_int())}, nullptr,
              n_block({n_call("rec", {n_bin(OP_MINUS, n_id("n"), n_int(1))})})),
        n_main(n_block({n_call("rec", {n_int(1)})})),
    }), ERR_TYPE, "direct recursion without explicit return type (spec 2.3 -> 6)");
}

TEST(SemanticFunctionTest, MutualRecursionWithoutReturnTypeIsError6)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("a", {n_param("n", t_int())}, nullptr, n_block({n_call("b", {n_id("n")})})),
        n_fun("b", {n_param("n", t_int())}, nullptr, n_block({n_call("a", {n_id("n")})})),
        n_main(n_block({n_call("a", {n_int(1)})})),
    }), ERR_TYPE, "mutual recursion without explicit return type (spec 2.3 -> 6)");
}

TEST(SemanticFunctionTest, FunctionOverloadingIsError4)
{
    EXPECT_SEM_ERR(n_prog({
        n_fun("f", {n_param("a", t_int())}, t_int(), n_block({n_id("a")})),
        n_fun("f", {n_param("a", t_int()), n_param("b", t_int())}, t_int(), n_block({n_id("a")})),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF);
}

TEST(SemanticFunctionTest, DuplicateParameterNamesIsError4)
{
    EXPECT_SEM_ERR(n_prog({
        n_fun("f", {n_param("a", t_int()), n_param("a", t_double())}, t_unit(), n_block({n_unit()})),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF);
}

TEST(SemanticFunctionTest, CallUndefinedFunctionIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({n_call("missing", {n_int(1)})}), ERR_UNDEF);
}

TEST(SemanticFunctionTest, WrongArgumentCountIsError5)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("a", t_int()), n_param("b", t_int())}, t_int(), n_block({n_id("a")})),
        n_main(n_block({n_call("f", {n_int(1)})})),
    }), ERR_PARAMS, "too few args");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("a", t_int())}, t_int(), n_block({n_id("a")})),
        n_main(n_block({n_call("f", {n_int(1), n_int(2)})})),
    }), ERR_PARAMS, "too many args");
}

TEST(SemanticFunctionTest, WrongArgumentTypeIsError5)
{
    // Spec 4 & 6: wrong argument type in function call -> Error 5
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("a", t_int())}, t_unit(), n_block({n_unit()})),
        n_main(n_block({n_call("f", {n_double(1.5)})})),
    }), ERR_PARAMS, "Double passed to Int param (spec -> 5)");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("a", t_string())}, t_unit(), n_block({n_unit()})),
        n_main(n_block({n_call("f", {n_int(1)})})),
    }), ERR_PARAMS, "Int passed to String param (spec -> 5)");
}

TEST(SemanticFunctionTest, ArgumentIntToDoubleWideningInsertsCast)
{
    node_AST_t *call = n_call("f", {n_int(42)});
    auto *p          = n_prog({
        n_fun("f", {n_param("x", t_double())}, t_double(), n_block({n_id("x")})),
        n_main(n_block({n_val("r", t_double(), call)})),
    });
    EXPECT_SEM_OK_CHECK(p, "arg widening cast", [&]() -> std::string {
        if (call->as.func_call.first_arg->type != AST_CAST_INT2FLOAT)
            return "Expected AST_CAST_INT2FLOAT on func_call.first_arg";
        return "";
    });
}

TEST(SemanticFunctionTest, BlockEndingWithVarAssignWhileForReturnsUnit)
{
    EXPECT_SEM_OK(n_prog({
        n_fun("endVar", {}, nullptr, n_block({n_val("x", t_int(), n_int(1))})),
        n_fun("endAssign", {}, nullptr, n_block({n_var("x", t_int(), n_int(1)), n_assign("x", n_int(2))})),
        n_fun("endWhile", {}, nullptr, n_block({n_while(n_bool(false), n_block({n_int(99)}))})),
        n_fun("endFor", {}, nullptr,
              n_block({n_for("i", FOR_RANGE_TO, n_int(1), n_int(3), nullptr, {}, n_block({n_int(99)}))})),
        n_main(n_block({
            n_val("u1", t_unit(), n_call("endVar")),
            n_val("u2", t_unit(), n_call("endAssign")),
            n_val("u3", t_unit(), n_call("endWhile")),
            n_val("u4", t_unit(), n_call("endFor")),
        })),
    }));
}

TEST(SemanticFunctionTest, ExplicitReturnRulesValidCases)
{
    EXPECT_SEM_OK_DESC(n_prog({
        n_fun("bareUnit", {}, t_unit(), n_block({n_return(nullptr)})),
        n_fun("discardUnit", {}, t_unit(), n_block({n_return(n_int(123))})),
        n_fun("widenRet", {}, t_double(), n_block({n_return(n_int(7))})),
        n_main(n_block({
            n_call("bareUnit"),
            n_call("discardUnit"),
            n_val("d1", t_double(), n_call("widenRet")),
        })),
    }), "bare Unit return, discarded Unit return, explicit return Int->Double");

    // Separated so implicit body widening failure doesn't mask the 3 cases above
    EXPECT_SEM_OK_DESC(n_prog({
        n_fun("widenBody", {}, t_double(), n_block({n_int(7)})),
        n_main(n_block({n_val("d2", t_double(), n_call("widenBody"))})),
    }), "implicit body return Int widened to explicit Double (spec 2.3 rule 4)");
}

TEST(SemanticFunctionTest, ReturnInInferredFunctionIsError6)
{
    // Spec 2.3: explicit return type required if return appears anywhere in body (spec 2.3 -> 6)
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, nullptr, n_block({n_return(n_int(1))})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "return expr in inferred fn (spec 2.3 -> 6)");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, nullptr, n_block({n_return(nullptr)})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "bare return in inferred fn (spec 2.3 -> 6)");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, nullptr,
              n_block({
                  n_if(n_bool(true), n_block({n_return(n_int(1))})),
                  n_int(2),
              })),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "nested return in inferred fn (spec 2.3 -> 6)");
}

TEST(SemanticFunctionTest, BareReturnInNonUnitFunctionIsError6)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, t_int(), n_block({n_return(nullptr)})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "bare return in Int fn (spec 2.3 -> 6)");
}

TEST(SemanticFunctionTest, ReturnWrongTypeIsError6)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, t_int(), n_block({n_return(n_str("nope"))})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "explicit return wrong type");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, t_int(), n_block({n_str("nope")})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "implicit body return wrong type");
}

TEST(SemanticFunctionTest, UnreachableCodeAfterReturnIsStillChecked)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, t_int(), n_block({n_return(n_int(1)), n_val("bad", t_int(), n_str("x")), n_int(2)})),
        n_main(n_block({n_unit()})),
    }), ERR_TYPE, "type error after return");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {}, t_int(), n_block({n_return(n_int(1)), n_id("undefVar"), n_int(2)})),
        n_main(n_block({n_unit()})),
    }), ERR_UNDEF, "undef var after return");
}

// ============================================================================
// 4. EXPRESSIONS, OPERATORS, FUNEXP & BOOLTHEN (Spec Sections 3, 5.1, 5.2)
// ============================================================================

TEST(SemanticExprTest, ArithmeticAndWideningInsertsCastOnCorrectSide)
{
    node_AST_t *leftInt  = n_bin(OP_PLUS, n_int(1), n_double(2.5));
    node_AST_t *rightInt = n_bin(OP_DIV, n_double(5.0), n_int(2));
    auto *p              = n_prog_main({
        n_val("i", t_int(), n_bin(OP_MUL, n_bin(OP_PLUS, n_int(2), n_int(3)), n_bin(OP_DIV, n_int(10), n_int(2)))),
        n_val("d1", t_double(), leftInt),
        n_val("d2", t_double(), rightInt),
        n_val("d3", t_double(), n_bin(OP_MINUS, n_double(1.0), n_double(0.5))),
    });
    EXPECT_SEM_OK_CHECK(p, "binary op int->double casts", [&]() -> std::string {
        if (leftInt->as.bin_op.left->type != AST_CAST_INT2FLOAT)
            return "Expected AST_CAST_INT2FLOAT on left operand of 1 + 2.5";
        if (rightInt->as.bin_op.right->type != AST_CAST_INT2FLOAT)
            return "Expected AST_CAST_INT2FLOAT on right operand of 5.0 / 2";
        return "";
    });
}

TEST(SemanticExprTest, StringConcatenationValidAndInvalid)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("s", t_string(), n_bin(OP_PLUS, n_str("foo"), n_str("bar"))),
    }));

    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("s", t_string(), n_bin(OP_PLUS, n_str("a"), n_int(1)))}), ERR_TYPE,
                        "String + Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("s", t_string(), n_bin(OP_PLUS, n_int(1), n_str("a")))}), ERR_TYPE,
                        "Int + String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("s", t_string(), n_bin(OP_MINUS, n_str("a"), n_str("b")))}), ERR_TYPE,
                        "String - String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("s", t_string(), n_bin(OP_MUL, n_str("a"), n_int(3)))}), ERR_TYPE,
                        "String * Int");
}

TEST(SemanticExprTest, UnaryOperatorsValidAndInvalid)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("ni", t_int(), n_unary(OP_UNARY_MINUS, n_int(5))),
        n_val("nd", t_double(), n_unary(OP_UNARY_MINUS, n_double(2.5))),
        n_val("pi", t_int(), n_unary(OP_UNARY_PLUS, n_int(5))),
        n_val("nb", t_bool(), n_not(n_bool(true))),
    }));

    EXPECT_SEM_ERR_DESC(n_prog_main({n_unary(OP_UNARY_MINUS, n_str("5"))}), ERR_TYPE, "-String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_unary(OP_UNARY_MINUS, n_bool(true))}), ERR_TYPE, "-Bool");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_unary(OP_UNARY_MINUS, n_unit())}), ERR_TYPE, "-Unit");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_not(n_int(1))}), ERR_TYPE, "!Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_not(n_str("true"))}), ERR_TYPE, "!String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_not(n_unit())}), ERR_TYPE, "!Unit");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_unary(OP_UNARY_MINUS, n_id("undef"))}), ERR_UNDEF, "-undefVar should stay ERR_UNDEF (3)");
}

TEST(SemanticExprTest, RelationalEqualityAndBooleanOperators)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("r1", t_bool(), n_bop(BOP_LT, n_int(1), n_int(2))),
        n_val("r2", t_bool(), n_bop(BOP_LTE, n_int(1), n_double(2.0))),
        n_val("r3", t_bool(), n_bop(BOP_GT, n_double(3.0), n_int(2))),
        n_val("r4", t_bool(), n_bop(BOP_GTE, n_str("b"), n_str("a"))),
        n_val("e1", t_bool(), n_bop(BOP_EQ, n_int(1), n_double(1.0))),
        n_val("e2", t_bool(), n_bop(BOP_NE, n_str("a"), n_str("b"))),
        n_val("e3", t_bool(), n_bop(BOP_EQ, n_bool(true), n_bool(false))),
        n_val("e4", t_bool(), n_bop(BOP_EQ, n_unit(), n_unit())),
        n_val("l1", t_bool(), n_bop(BOP_AND, n_id("r1"), n_not(n_id("e3")))),
        n_val("l2", t_bool(), n_bop(BOP_OR, n_id("l1"), n_bool(false))),
    }));

    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_LT, n_bool(false), n_bool(true))}), ERR_TYPE, "Bool < Bool");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_LT, n_unit(), n_unit())}), ERR_TYPE, "Unit < Unit");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_LT, n_str("a"), n_int(1))}), ERR_TYPE, "String < Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_EQ, n_int(1), n_str("1"))}), ERR_TYPE, "Int == String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_NE, n_bool(true), n_int(1))}), ERR_TYPE, "Bool != Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_AND, n_int(1), n_bool(true))}), ERR_TYPE, "Int && Bool");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bop(BOP_OR, n_str("a"), n_str("b"))}), ERR_TYPE, "String || String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bin(OP_PLUS, n_bool(true), n_bool(false))}), ERR_TYPE, "Bool + Bool");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_bin(OP_PLUS, n_unit(), n_unit())}), ERR_TYPE, "Unit + Unit");
}

TEST(SemanticExprTest, FunExpNestedCallsInExpressions)
{
    EXPECT_SEM_OK(n_prog({
        n_fun("inc", {n_param("x", t_int())}, t_int(), n_block({n_bin(OP_PLUS, n_id("x"), n_int(1))})),
        n_fun("mul", {n_param("a", t_int()), n_param("b", t_double())}, t_double(),
              n_block({n_bin(OP_MUL, n_id("a"), n_id("b"))})),
        n_main(n_block({
            n_val("res", t_double(),
                  n_bin(OP_PLUS, n_call("mul", {n_call("inc", {n_int(2)}), n_call("inc", {n_int(3)})}), n_int(1))),
        })),
    }));
}

// ============================================================================
// 5. CONTROL STRUCTURES: IF, WHILE, FOR (Spec Sections 2.4, 2.5, 5.2, 5.3)
// ============================================================================

TEST(SemanticControlTest, IfStatementShortAndElseIf)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("x", t_int(), n_int(0)),
        n_if(n_bop(BOP_LT, n_id("x"), n_int(0)),
             n_block({n_unit()}),
             n_block({
                 n_if(n_bop(BOP_EQ, n_id("x"), n_int(0)), n_block({n_unit()})),
             })),
    }));
}

TEST(SemanticControlTest, IfAndWhileRequireStrictBooleanCondition)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({n_if(n_int(1), n_block({n_unit()}))}), ERR_TYPE, "if Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_if(n_str("true"), n_block({n_unit()}))}), ERR_TYPE, "if String");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_if(n_unit(), n_block({n_unit()}))}), ERR_TYPE, "if Unit");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_while(n_int(1), n_block({n_unit()}))}), ERR_TYPE, "while Int");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_while(n_double(1.0), n_block({n_unit()}))}), ERR_TYPE, "while Double");
}

TEST(SemanticControlTest, IfAsExpressionSameTypeAndWidening)
{
    EXPECT_SEM_OK_DESC(n_prog_main({
        n_val("x", t_int(), n_int(-5)),
        n_val("abs", t_int(),
              n_if(n_bop(BOP_LT, n_id("x"), n_int(0)), n_block({n_bin(OP_MINUS, n_int(0), n_id("x"))}),
                   n_block({n_id("x")}), /*is_expr=*/true)),
    }), "same-type if expression");

    EXPECT_SEM_OK_DESC(n_prog_main({
        n_val("widened", t_double(),
              n_if(n_bool(true), n_block({n_int(1)}), n_block({n_double(2.5)}), /*is_expr=*/true)),
    }), "Int/Double widened if expression");
}

TEST(SemanticControlTest, IfAsExpressionIncompatibleBranchesIsError6)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_if(n_bool(true), n_block({n_int(1)}), n_block({n_str("no")}), true)),
    }), ERR_TYPE, "typed var = mismatched if expr");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", nullptr, n_if(n_bool(true), n_block({n_int(1)}), n_block({n_str("no")}), true)),
    }), ERR_TYPE, "inferred var = mismatched if expr (spec 5.3 forbids implicit union)");
}

TEST(SemanticControlTest, ForLoopValidWithGuardsAndStep)
{
    EXPECT_SEM_OK(n_prog_main({
        n_var("sum", t_int(), n_int(0)),
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(10), n_int(2),
              {n_bop(BOP_NE, n_id("i"), n_int(3)), n_bop(BOP_LT, n_id("i"), n_int(8))},
              n_block({n_assign("sum", n_bin(OP_PLUS, n_id("sum"), n_id("i")))})),
        n_for("j", FOR_RANGE_TO, n_int(10), n_int(1), n_unary(OP_UNARY_MINUS, n_int(1)), {},
              n_block({n_assign("sum", n_bin(OP_PLUS, n_id("sum"), n_id("j")))})),
        n_val("st", t_int(), n_int(1)),
        n_for("k", FOR_RANGE_UNTIL, n_int(0), n_int(5), n_id("st"), {}, n_block({n_unit()})),
    }));
}

TEST(SemanticControlTest, ForLoopIteratorImmutabilityAndScoping)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(5), nullptr, {}, n_block({n_assign("i", n_int(2))})),
    }), ERR_IMMUT, "assign to for iterator");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(5), nullptr, {}, n_block({n_unit()})),
        n_val("x", t_int(), n_id("i")),
    }), ERR_UNDEF, "iterator used outside loop");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_id("i"), nullptr, {}, n_block({n_unit()})),
    }), ERR_UNDEF, "iterator referenced in its own end expr");
}

TEST(SemanticControlTest, ForLoopNonIntBoundsOrStepIsError6)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_double(1.0), n_int(5), nullptr, {}, n_block({n_unit()})),
    }), ERR_TYPE, "Double start bound");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_UNTIL, n_int(1), n_str("5"), nullptr, {}, n_block({n_unit()})),
    }), ERR_TYPE, "String end bound");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(5), n_double(1.0), {}, n_block({n_unit()})),
    }), ERR_TYPE, "Double step");
}

TEST(SemanticControlTest, ForLoopNonBooleanGuardIsError6)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(5), nullptr, {n_id("i")}, n_block({n_unit()})),
    }), ERR_TYPE);
}

TEST(SemanticControlTest, ForLoopLiteralZeroStepIsError10)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_for("i", FOR_RANGE_TO, n_int(1), n_int(5), n_int(0), {}, n_block({n_unit()})),
    }), ERR_OTHER);
}

// ============================================================================
// 6. ALGEBDT: UNIONS, TYPE ALIASES, CASE CLASSES & MATCH (Spec Section 5.5)
// ============================================================================

TEST(SemanticAlgebdtTest, TypeAliasAndUnionCompatibility)
{
    EXPECT_SEM_OK(n_prog({
        n_type_alias("Scalar", t_union(DT_INT | DT_DOUBLE | DT_STRING)),
        n_fun("foo", {n_param("x", t_union(DT_DOUBLE | DT_STRING))}, t_unit(), n_block({n_unit()})),
        n_main(n_block({
            n_var("anything", t_named("Scalar"), n_int(5)),
            n_assign("anything", n_str("hello")),
            n_assign("anything", n_double(3.14)),
            n_call("foo", {n_int(5)}),
            n_call("foo", {n_str("ok")}),
        })),
    }));
}

TEST(SemanticAlgebdtTest, WiderUnionPassedToNarrowerParamIsError5)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_type_alias("Scalar", t_union(DT_INT | DT_DOUBLE | DT_STRING)),
        n_fun("foo", {n_param("x", t_union(DT_DOUBLE | DT_STRING))}, t_unit(), n_block({n_unit()})),
        n_main(n_block({
            n_var("anything", t_named("Scalar"), n_int(5)),
            n_call("foo", {n_id("anything")}),
        })),
    }), ERR_PARAMS, "Scalar passed to Double|String param (spec -> 5)");
}

TEST(SemanticAlgebdtTest, UnionUsedDirectlyInBinaryOpIsError6)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("u", t_union(DT_INT | DT_DOUBLE), n_int(5)),
        n_val("bad", t_double(), n_bin(OP_PLUS, n_id("u"), n_int(1))),
    }), ERR_TYPE);
}

TEST(SemanticAlgebdtTest, UndefinedTypeNameIsError3)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_named("NoSuchType"), n_int(1))}), ERR_UNDEF, "undef var type");
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("x", t_named("Ghost"))}, t_unit(), n_block({n_unit()})),
        n_main(n_block({n_unit()})),
    }), ERR_UNDEF, "undef param type");
}

TEST(SemanticAlgebdtTest, DuplicateTypeAliasOrClassCollisionIsError4)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_type_alias("T", t_union(DT_INT | DT_STRING)),
        n_type_alias("T", t_union(DT_DOUBLE | DT_BOOL)),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF, "duplicate type alias");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_case_class("Point", {n_param("a", t_int())}),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF, "duplicate case class");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Dup", {n_param("x", t_int())}),
        n_fun("Dup", {n_param("x", t_int())}, t_unit(), n_block({n_unit()})),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF, "case class collides with function");
}

TEST(SemanticAlgebdtTest, CaseClassConstructionFieldAccessAndAstRewrite)
{
    node_AST_t *ctor   = n_call("Point", {n_int(10), n_int(20)});
    node_AST_t *access = n_member(n_id("pt"), "y", /*has_parens=*/false);

    auto *p = n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_double())}),
        n_main(n_block({
            n_val("pt", t_named("Point"), ctor),
            n_val("yv", t_double(), access),
        })),
    });

    EXPECT_SEM_OK_CHECK(p, "case class AST rewrites", [&]() -> std::string {
        if (ctor->type != AST_CLASS_CONSTRUCT)
            return "Expected Point(...) to be rewritten to AST_CLASS_CONSTRUCT";
        if (ctor->as.class_construct.first_arg->next->type != AST_CAST_INT2FLOAT)
            return "Expected 2nd arg of Point(10, 20) to be wrapped in AST_CAST_INT2FLOAT";
        if (access->type != AST_CLASS_ACCESS)
            return "Expected pt.y to be rewritten to AST_CLASS_ACCESS";
        if (access->as.class_access.data_index != 1u)
            return "Expected pt.y data_index == 1";
        return "";
    });
}

TEST(SemanticAlgebdtTest, CaseClassInvalidConstructionAndFieldAccess)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_main(n_block({n_val("pt", t_named("Point"), n_call("Point", {n_int(1)}))})),
    }), ERR_PARAMS, "case class ctor wrong arg count");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_main(n_block({n_val("pt", t_named("Point"), n_call("Point", {n_int(1), n_str("bad")}))})),
    }), ERR_PARAMS, "case class ctor wrong arg type (spec -> 5)");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_main(n_block({
            n_val("pt", t_named("Point"), n_call("Point", {n_int(1), n_int(2)})),
            n_val("z", t_int(), n_member(n_id("pt"), "z", false)),
        })),
    }), ERR_UNDEF, "case class non-existent field");
}

TEST(SemanticAlgebdtTest, ExhaustiveMatchWithAllPatternKindsAndGuards)
{
    EXPECT_SEM_OK(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_fun("describe", {n_param("value", t_union(DT_INT | DT_STRING, {"Point"}))}, t_string(),
              n_block({
                  n_match(n_id("value"), {
                      n_case_lit(n_int(0), n_str("zero")),
                      n_case_typed("n", t_int(), n_str("positive"), {n_bop(BOP_GT, n_id("n"), n_int(0))}),
                      n_case_typed("text", t_string(), n_id("text")),
                      n_case_construct("Point", {"a", "b"},
                                       n_if(n_bop(BOP_GT, n_id("a"), n_id("b")), n_block({n_str("gt")}),
                                            n_block({n_str("le")}), true)),
                      n_case_wild(n_str("other")),
                  }),
              })),
        n_main(n_block({
            n_val("s", t_string(), n_call("describe", {n_call("Point", {n_int(1), n_int(2)})})),
        })),
    }));
}

TEST(SemanticAlgebdtTest, MatchErrors)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_fun("f", {n_param("v", t_union(DT_INT | DT_STRING))}, t_string(),
              n_block({
                  n_match(n_id("v"), {
                      n_case_typed("n", t_int(), n_str("int")),
                  }),
              })),
        n_main(n_block({n_unit()})),
    }), ERR_OTHER, "non-exhaustive match");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("r", t_string(),
              n_match(n_id("x"), {
                  n_case_typed("s", t_string(), n_id("s")),
                  n_case_wild(n_str("default")),
              })),
    }), ERR_TYPE, "typed pattern not in scrutinee");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("r", t_int(),
              n_match(n_id("x"), {
                  n_case_lit(n_str("zero"), n_int(0)),
                  n_case_wild(n_int(1)),
              })),
    }), ERR_TYPE, "literal pattern type mismatch");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("r", t_int(),
              n_match(n_id("x"), {
                  n_case_typed("n", t_int(), n_id("n"), {n_id("n")}),
                  n_case_wild(n_int(0)),
              })),
    }), ERR_TYPE, "non-Boolean guard in match");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("r", t_string(),
              n_match(n_id("x"), {
                  n_case_lit(n_int(0), n_str("zero")),
                  n_case_wild(n_int(999)),
              })),
    }), ERR_TYPE, "incompatible branch result types");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_main(n_block({
            n_val("pt", t_named("Point"), n_call("Point", {n_int(1), n_int(2)})),
            n_val("r", t_int(),
                  n_match(n_id("pt"), {
                      n_case_construct("Point", {"a"}, n_id("a")),
                      n_case_wild(n_int(0)),
                  })),
        })),
    }), ERR_PARAMS, "destructuring wrong field count");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_main(n_block({
            n_val("pt", t_named("Point"), n_call("Point", {n_int(1), n_int(2)})),
            n_val("r", t_int(),
                  n_match(n_id("pt"), {
                      n_case_construct("Point", {"a", "a"}, n_id("a")),
                      n_case_wild(n_int(0)),
                  })),
        })),
    }), ERR_REDEF, "duplicate destructured variable name");

    EXPECT_SEM_ERR_DESC(n_prog_main({
        n_val("x", t_int(), n_int(1)),
        n_val("r", t_int(),
              n_match(n_id("x"), {
                  n_case_typed("n", t_int(), n_id("n")),
                  n_case_wild(n_id("n")),
              })),
    }), ERR_UNDEF, "pattern var leaks to next branch");
}

// ============================================================================
// 7. INTERPOLATED STRINGS — INTERPOLATEDS (Spec Section 5.6)
// ============================================================================

TEST(SemanticInterpolatedTest, ValidInterpolatedStringAndConcatenation)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("name", t_string(), n_str("IFJ")),
        n_val("n", t_int(), n_int(26)),
        n_val("msg", t_string(),
              n_bin(OP_PLUS,
                    n_ips({n_ips_text("Hi "), n_id("name"), n_bin(OP_PLUS, n_id("n"), n_int(1)), n_ips_text("!")}),
                    n_str("\n"))),
    }));
}

TEST(SemanticInterpolatedTest, UndefinedVariableInsideIpsIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("msg", t_string(), n_ips({n_ips_text("x="), n_id("missing")})),
    }), ERR_UNDEF);
}

TEST(SemanticInterpolatedTest, TypeErrorInsideIpsExpressionIsError6)
{
    EXPECT_SEM_ERR(n_prog_main({
        n_val("msg", t_string(), n_ips({n_ips_text("bad="), n_bin(OP_PLUS, n_int(1), n_str("a"))})),
    }), ERR_TYPE);
}

// ============================================================================
// 8. EXTENSION METHODS — EXTKW (Spec Section 5.9)
// ============================================================================

TEST(SemanticExtKwTest, ParameterlessEmptyParensParameterizedAndChaining)
{
    EXPECT_SEM_OK(n_prog({
        n_extension("value", t_int(), {
            n_fun("twice", {}, t_int(), n_block({n_bin(OP_MUL, n_id("value"), n_int(2))}), false, false),
            n_fun("foo", {}, t_string(), n_block({n_str("foo")}), false, true),
            n_fun("plus", {n_param("other", t_int())}, t_int(),
                  n_block({n_bin(OP_PLUS, n_id("value"), n_id("other"))}), false, true),
        }),
        n_main(n_block({
            n_val("x", t_int(), n_int(6)),
            n_val("y", t_int(), n_member(n_id("x"), "twice", false)),
            n_val("z", t_string(), n_member(n_id("x"), "foo", true)),
            n_val("w", t_int(), n_member(n_id("x"), "plus", true, {n_int(12)})),
            n_val("chained", t_int(), n_member(n_member(n_id("x"), "twice", false), "plus", true, {n_int(1)})),
        })),
    }));
}

TEST(SemanticExtKwTest, ExtensionVisibleBeforeDefinition)
{
    EXPECT_SEM_OK(n_prog({
        n_main(n_block({
            n_val("y", t_int(), n_member(n_int(5), "twice", false)),
        })),
        n_extension("v", t_int(), {
            n_fun("twice", {}, t_int(), n_block({n_bin(OP_MUL, n_id("v"), n_int(2))}), false, false),
        }),
    }));
}

TEST(SemanticExtKwTest, ExtensionOnCaseClass)
{
    EXPECT_SEM_OK(n_prog({
        n_case_class("Point", {n_param("x", t_int()), n_param("y", t_int())}),
        n_extension("p", t_named("Point"), {
            n_fun("sum", {}, t_int(),
                  n_block({n_bin(OP_PLUS, n_member(n_id("p"), "x", false), n_member(n_id("p"), "y", false))}),
                  false, false),
        }),
        n_main(n_block({
            n_val("pt", t_named("Point"), n_call("Point", {n_int(3), n_int(4)})),
            n_val("s", t_int(), n_member(n_id("pt"), "sum", false)),
        })),
    }));
}

TEST(SemanticExtKwTest, ParensMismatchOnExtensionMethodsIsError)
{
    EXPECT_SEM_ERR_DESC(n_prog({
        n_extension("v", t_int(), {
            n_fun("twice", {}, t_int(), n_block({n_bin(OP_MUL, n_id("v"), n_int(2))}), false, false),
        }),
        n_main(n_block({n_val("y", t_int(), n_member(n_int(5), "twice", /*has_parens=*/true))})),
    }), ERR_OTHER, "x.twice() when defined without parens");

    EXPECT_SEM_ERR_DESC(n_prog({
        n_extension("v", t_int(), {
            n_fun("foo", {}, t_int(), n_block({n_id("v")}), false, true),
        }),
        n_main(n_block({n_val("y", t_int(), n_member(n_int(5), "foo", /*has_parens=*/false))})),
    }), ERR_OTHER, "x.foo when defined with ()");
}

TEST(SemanticExtKwTest, ExtensionReceiverIsImmutableIsError7)
{
    EXPECT_SEM_ERR(n_prog({
        n_extension("v", t_int(), {
            n_fun("bad", {}, t_unit(), n_block({n_assign("v", n_int(0))}), false, false),
        }),
        n_main(n_block({n_unit()})),
    }), ERR_IMMUT);
}

TEST(SemanticExtKwTest, ExtensionCalledOnWrongReceiverTypeIsError5)
{
    EXPECT_SEM_ERR(n_prog({
        n_extension("v", t_int(), {
            n_fun("twice", {}, t_int(), n_block({n_bin(OP_MUL, n_id("v"), n_int(2))}), false, false),
        }),
        n_main(n_block({n_val("y", t_int(), n_member(n_str("abc"), "twice", false))})),
    }), ERR_PARAMS);
}

TEST(SemanticExtKwTest, DuplicateExtensionMethodForSameTypeIsError4)
{
    EXPECT_SEM_ERR(n_prog({
        n_extension("v", t_int(), {
            n_fun("twice", {}, t_int(), n_block({n_id("v")}), false, false),
            n_fun("twice", {}, t_int(), n_block({n_id("v")}), false, false),
        }),
        n_main(n_block({n_unit()})),
    }), ERR_REDEF);
}

TEST(SemanticExtKwTest, UndefinedMemberCallIsError3)
{
    EXPECT_SEM_ERR(n_prog_main({n_val("y", t_int(), n_member(n_int(5), "doesNotExist", false))}), ERR_UNDEF);
}

// ============================================================================
// 9. BUILT-IN FUNCTIONS (Spec Sections 4, 5.2, 5.5)
// ============================================================================

TEST(SemanticBuiltinsTest, CoreBuiltinsValidUsage)
{
    EXPECT_SEM_OK(n_prog_main({
        n_call("print", {n_int(1)}),
        n_call("print", {n_double(1.5)}),
        n_call("print", {n_str("hi")}),
        n_call("print", {n_bool(true)}),
        n_call("print", {n_unit()}),
        n_val("s1", t_string(), n_call("readLine")),
        n_val("i1", t_int(), n_call("readInt")),
        n_val("d1", t_double(), n_call("readDouble")),
        n_val("b1", t_bool(), n_call("readBoolean")),
        n_val("ts", t_string(), n_call("toStr", {n_id("d1")})),
        n_val("ti1", t_int(), n_call("toInt", {n_id("d1")})),
        n_val("ti2", t_int(), n_call("toInt", {n_int(5)})),
        n_val("len", t_int(), n_call("strLength", {n_id("s1")})),
        n_val("sub", t_string(), n_call("substr", {n_id("s1"), n_int(0), n_int(2)})),
        n_val("o", t_int(), n_call("ord", {n_id("s1"), n_int(0)})),
        n_val("c", t_string(), n_call("chr", {n_int(65)})),
    }));
}

TEST(SemanticBuiltinsTest, AlgebdtMaybeReadBuiltins)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("mi", t_union(DT_INT | DT_UNIT), n_call("readIntMaybe")),
        n_val("md", t_union(DT_DOUBLE | DT_UNIT), n_call("readDoubleMaybe")),
    }));
}

TEST(SemanticBuiltinsTest, BuiltinWrongArgCountOrTypeIsError5)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("print")}), ERR_PARAMS, "print()");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("print", {n_int(1), n_int(2)})}), ERR_PARAMS, "print(1, 2)");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("readInt", {n_int(1)})}), ERR_PARAMS, "readInt(1)");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("toInt", {n_str("12")})}), ERR_PARAMS, "toInt(String)");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("strLength", {n_int(5)})}), ERR_PARAMS, "strLength(Int)");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("substr", {n_str("abc"), n_double(0.0), n_int(1)})}), ERR_PARAMS,
                        "substr Double start");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("ord", {n_str("abc"), n_str("0")})}), ERR_PARAMS, "ord String idx");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_call("chr", {n_double(65.0)})}), ERR_PARAMS, "chr Double");
}

// ============================================================================
// 10. VALMEM — VALUE MEMBERS (Spec Section 5.4)
// ============================================================================

TEST(SemanticValmemTest, ValidMembersAndChaining)
{
    EXPECT_SEM_OK(n_prog_main({
        n_val("s1", t_string(), n_member(n_int(42), "toString", false)),
        n_val("s2", t_string(), n_member(n_bool(true), "toString", false)),
        n_val("f", t_double(), n_member(n_double(3.7), "floor", false)),
        n_val("i", t_int(), n_member(n_member(n_double(3.7), "floor", false), "toInt", false)),
        n_val("len", t_int(), n_member(n_str("abc"), "length", false)),
        n_val("chainLen", t_int(),
              n_member(n_member(n_member(n_member(n_double(1.9), "floor", false), "toInt", false), "toString", false),
                       "length", false)),
    }));
}

TEST(SemanticValmemTest, InvalidReceiverOrExtraParensIsError5)
{
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_int(), n_member(n_str("abc"), "toInt", false))}), ERR_PARAMS,
                        "String.toInt");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_int(), n_member(n_int(5), "length", false))}), ERR_PARAMS,
                        "Int.length");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_double(), n_member(n_bool(true), "floor", false))}), ERR_PARAMS,
                        "Bool.floor");
    EXPECT_SEM_ERR_DESC(n_prog_main({n_val("x", t_int(), n_member(n_str("abc"), "length", /*has_parens=*/true))}),
                        ERR_PARAMS, "String.length()");
}