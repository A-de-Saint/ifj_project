/**
 * @file syntactic_analysis_test.cpp
 * @brief Extensive Google Test suite for IFJ26 syntactic analysis & AST construction
 *        - Intercepts AST_PROGRAM via --wrap=ast_node_free without requiring semanthic_anal()
 *        - Tests large pure-base IFJ26 programs and all 7 extensions (FUNEXP, BOOLTHEN,
 *          CONTROL, VALMEM, ALGEBDT, INTERPOLATEDS, EXTKW)
 *        - Verifies false-positive immunity, exact error codes (1, 2, 3, 4, 5, 6, 10),
 *          and deep recursive AST deallocation
 */

#include <gtest/gtest.h>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

extern "C" {
#include "ast.h"
#include "error.h"
#include "scanner.h"
#include "syntactic_analysis.h"
#include "tokens.h"
#include "util.h"

extern int how_deep_in_brackets;
extern bool have_seen_main;
extern bool in_on_line_function;
extern bool hanging_token;
extern bool in_brackets;
extern bool forced_body;
extern bool indent_after_for_appeared;
extern bool for_expression;
extern bool just_dedented;

void __real_ast_node_free(node_AST_t *node);
void __wrap_ast_node_free(node_AST_t *node);
}

// ============================================================================
// AST INTERCEPTOR & TEST RUNNERS
// ============================================================================

static std::function<void(node_AST_t *)> g_ast_inspector = nullptr;
static bool g_program_ast_captured = false;

extern "C" void __wrap_ast_node_free(node_AST_t *node)
{
    if (node != nullptr && node->type == AST_PROGRAM && !g_program_ast_captured)
    {
        g_program_ast_captured = true;
        if (g_ast_inspector)
        {
            g_ast_inspector(node);
        }
    }
    __real_ast_node_free(node);
}

static void reset_parser_globals()
{
    how_deep_in_brackets      = 0;
    have_seen_main            = false;
    in_on_line_function       = false;
    hanging_token             = false;
    in_brackets               = false;
    forced_body               = false;
    indent_after_for_appeared = false;
    for_expression            = false;
    just_dedented             = false;
}

static void parse_and_inspect_ast(const std::string &code, std::function<void(node_AST_t *)> inspector)
{
    reset_parser_globals();
    g_program_ast_captured = false;
    g_ast_inspector        = inspector;

    FILE *stream = fmemopen(const_cast<char *>(code.c_str()), code.size(), "r");
    ASSERT_NE(stream, nullptr);

    int res = Analysis(stream);
    fclose(stream);

    g_ast_inspector = nullptr;
    EXPECT_EQ(res, 0);
    EXPECT_TRUE(g_program_ast_captured) << "AST_PROGRAM was not built or not intercepted!";
}

static void run_parser_raw(const std::string &code)
{
    reset_parser_globals();
    g_ast_inspector = nullptr;
    FILE *stream    = fmemopen(const_cast<char *>(code.c_str()), code.size(), "r");
    if (!stream)
        exit(INTERNAL_ERROR);
    int res = Analysis(stream);
    fclose(stream);
    exit(res);
}

#define EXPECT_VALID_PROGRAM(code_str) \
    EXPECT_EXIT(run_parser_raw(code_str), ::testing::ExitedWithCode(0), "")

#define EXPECT_SYNTAX_ERR(code_str) \
    EXPECT_EXIT(run_parser_raw(code_str), ::testing::ExitedWithCode(SYNTAX_ERROR), "syntax error")

#define EXPECT_LEXICAL_ERR(code_str) \
    EXPECT_EXIT(run_parser_raw(code_str), ::testing::ExitedWithCode(LEXICAL_ERROR), "lexical error")

#define EXPECT_COMPILER_ERR(code_str, err_code) \
    EXPECT_EXIT(run_parser_raw(code_str), ::testing::ExitedWithCode(err_code), "")

// ============================================================================
// AST INSPECTION HELPERS
// ============================================================================

static size_t count_nodes(node_AST_t *head)
{
    size_t count = 0;
    while (head != nullptr)
    {
        count++;
        head = head->next;
    }
    return count;
}

static node_AST_t *nth_node(node_AST_t *head, size_t n)
{
    while (head != nullptr && n > 0)
    {
        head = head->next;
        n--;
    }
    return head;
}

static void expect_ident(node_AST_t *node, const char *expected_name)
{
    ASSERT_NE(node, nullptr);
    ASSERT_EQ(node->type, AST_IDENTIFIER);
    EXPECT_STREQ(node->as.ident.name.data, expected_name);
}

static void expect_int_lit(node_AST_t *node, int expected_val)
{
    ASSERT_NE(node, nullptr);
    ASSERT_EQ(node->type, AST_LITERAL);
    ASSERT_EQ(node->as.literal.lit.lit_type, LT_INT);
    EXPECT_EQ(node->as.literal.lit.integer_val, expected_val);
}

static void expect_double_lit(node_AST_t *node, double expected_val)
{
    ASSERT_NE(node, nullptr);
    ASSERT_EQ(node->type, AST_LITERAL);
    ASSERT_EQ(node->as.literal.lit.lit_type, LT_DOUBLE);
    EXPECT_DOUBLE_EQ(node->as.literal.lit.double_val, expected_val);
}

static void expect_string_lit(node_AST_t *node, const char *expected_val)
{
    ASSERT_NE(node, nullptr);
    ASSERT_EQ(node->type, AST_LITERAL);
    ASSERT_EQ(node->as.literal.lit.lit_type, LT_STRING);
    EXPECT_STREQ(node->as.literal.lit.string_val, expected_val);
}

static void expect_unit_lit(node_AST_t *node)
{
    ASSERT_NE(node, nullptr);
    ASSERT_EQ(node->type, AST_LITERAL);
    EXPECT_EQ(node->as.literal.lit.lit_type, LT_UNIT);
}

// ============================================================================
// SECTION 1: VALID COMPLEX CONSTRUCTS & FALSE-POSITIVE IMMUNITY
// ============================================================================

TEST(ValidProgramsSmokeTest, AcceptsMinimalAndCommentedPrograms)
{
    EXPECT_VALID_PROGRAM(
        "// Comment before prologue\n"
        "/* Block comment /* nested */ before prologue */\n"
        "import ifj26.*\n"
        "@main\n"
        "def run(): Unit = ()\n"
        "// Trailing comment at EOF without newline");

    EXPECT_VALID_PROGRAM(
        "import ifj26.*\n"
        "def constOne() = 1\n"
        "def add(a: Int, b: Int): Int = a + b\n"
        "@main def main(): Unit =\n"
        "    val x = constOne(); val y = add(x, 2); print(y)\n");
}

TEST(ValidProgramsSmokeTest, AcceptsProgressiveMultilineParenthesesAndTrailingCommas)
{
    EXPECT_VALID_PROGRAM(
        "import ifj26.*\n"
        "def compute(\n"
        "    first: Int,\n"
        "    second: Double,\n"
        "    third: String,\n"
        "    ): Double =\n"
        "    val res = (\n"
        "        (\n"
        "            first + 10 *\n"
        "                2\n"
        "            ) +\n"
        "            (\n"
        "                first - 3\n"
        "                )\n"
        "        )\n"
        "    second\n"
        "@main def main(): Unit =\n"
        "    val x = compute(\n"
        "        1,\n"
        "        2.5,\n"
        "        \"abc\",\n"
        "        )\n");
}

TEST(ValidProgramsSmokeTest, AcceptsAllControlStructuresAndExtensions)
{
    EXPECT_VALID_PROGRAM(
        "import ifj26.*\n"
        "case class Pair(a: Int, b: Int)\n"
        "type IntOrPair = Int | Pair\n"
        "extension (x: Int)\n"
        "    def inc: Int = x + 1\n"
        "    def add(y: Int): Int = x + y\n"
        "@main def main(): Unit =\n"
        "    if true then print(1)\n"
        "    if false then print(1) else if true then print(2) else print(3)\n"
        "    val m = if 1 < 2 then 10 else 20\n"
        "    for i <- 0 until 5 do print(i)\n"
        "    for j <- 1 to 10 by 2 if j > 3 do print(j.inc.toString)\n"
        "    val p = Pair(1, 2)\n"
        "    val out = p match\n"
        "        case Pair(a, b) if a < b => s\"${a.add(b)}\"\n"
        "        case _ => \"other\"\n"
        "    print(out)\n");
}

TEST(ValidProgramsSmokeTest, AcceptsAllSixForLoopPermutationsAndForcedBodies)
{
    EXPECT_VALID_PROGRAM(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    var acc = 0\n"
        "    for i <- 1 to 5 do acc = acc + i\n"
        "    for i <- 1 to 10 by 2 do acc = acc + i\n"
        "    for i <- 0 until 20 if i > 2 if i < 15 do\n"
        "        acc = acc + i\n"
        "    for\n"
        "        i <- 0 to 30 by 3\n"
        "        if i != 6\n"
        "        if i != 12\n"
        "    do\n"
        "        acc = acc + i\n"
        "    for\n"
        "        i <- 1 until 4\n"
        "    do acc = acc + i\n"
        "    if acc > 0 then for k <- 1 to 3 do acc = acc + k else acc = 0\n");
}

TEST(ValidProgramsSmokeTest, AcceptsKeywordPrefixedIdentifiersAndInlineBlockComments)
{
    EXPECT_VALID_PROGRAM(
        "/* Level 1 /* Level 2 /* Level 3 */ still 2 */ still 1 */\n"
        "import/*c1*/ifj26/*c2*/./*c3*/*\n"
        "def typeOfExtension(\n"
        "    importData: Int,\n"
        "    defineVar: Int,\n"
        "    forEachItem: Int,\n"
        "    toLimit: Int,\n"
        "    untilBound: Int,\n"
        "    byIncrement: Int,\n"
        "    matchPattern: Int,\n"
        "    caseBranch: Int,\n"
        "    classInstance: Int,\n"
        "    trueFlag: Int,\n"
        "    falseFlag: Int,\n"
        "    _private_1: Int,\n"
        "    ): Int =\n"
        "    val x = importData + defineVar + forEachItem\n"
        "    \t    \t   \n"
        "    if x > 0 then\n"
        "        val x = toLimit + untilBound + byIncrement\n"
        "        val y = matchPattern + caseBranch + classInstance\n"
        "        x + y + trueFlag + falseFlag + _private_1\n"
        "    else\n"
        "        x\n"
        "@main def main(): Unit = ()\n");
}

// ============================================================================
// SECTION 2: LARGE PURE-BASE IFJ26 PROGRAMS + FULL AST VERIFICATION
// ============================================================================

TEST(LargeBaseProgramAstTest, IterativeAndRecursiveFactorialProgram)
{
    const std::string code =
        "// Iterative & recursive factorial in base IFJ26\n"
        "import ifj26.*\n"
        "\n"
        "def factorialIter(n: Int): Int =\n"
        "    var result = 1\n"
        "    var i: Int = n\n"
        "    while i > 1 do\n"
        "        result = result * i\n"
        "        i = i - 1\n"
        "    result\n"
        "\n"
        "def factorialRec(n: Int): Int =\n"
        "    if n < 2 then\n"
        "        return 1\n"
        "    else\n"
        "        val prev = n - 1\n"
        "        val subRes = factorialRec(prev)\n"
        "        return n * subRes\n"
        "\n"
        "@main\n"
        "def runProgram(): Unit =\n"
        "    print(\"Enter number: \")\n"
        "    val n = readInt()\n"
        "    if n < 0 then\n"
        "        print(\"Negative input\\n\")\n"
        "    else\n"
        "        val res1 = factorialIter(n)\n"
        "        val res2 = factorialRec(n)\n"
        "        val str1 = toStr(res1)\n"
        "        print(str1)\n"
        "        print(\"\\n\")\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->type, AST_PROGRAM);
        ASSERT_EQ(count_nodes(root->as.program.first_decl), 3u);

        node_AST_t *fn_iter = nth_node(root->as.program.first_decl, 0);
        ASSERT_EQ(fn_iter->type, AST_FUN_DECL);
        EXPECT_FALSE(fn_iter->as.fun_decl.is_main);
        EXPECT_STREQ(fn_iter->as.fun_decl.name.data, "factorialIter");
        ASSERT_EQ(count_nodes(fn_iter->as.fun_decl.first_param), 1u);
        EXPECT_STREQ(fn_iter->as.fun_decl.first_param->as.param.name.data, "n");
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(fn_iter->as.fun_decl.ret_type->base_type, DT_INT));

        node_AST_t *iter_stmts = fn_iter->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(iter_stmts), 4u);
        node_AST_t *while_node = nth_node(iter_stmts, 2);
        ASSERT_EQ(while_node->type, AST_WHILE);
        EXPECT_EQ(while_node->as.while_stmt.cond->type, AST_BIN_OP);
        EXPECT_EQ(while_node->as.while_stmt.cond->as.bin_op.bool_op, BOP_GT);
        ASSERT_EQ(count_nodes(while_node->as.while_stmt.body->as.block.first_stmt), 2u);
        expect_ident(nth_node(iter_stmts, 3), "result");

        node_AST_t *fn_rec = nth_node(root->as.program.first_decl, 1);
        ASSERT_EQ(fn_rec->type, AST_FUN_DECL);
        node_AST_t *rec_if = fn_rec->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(rec_if->type, AST_IF);

        node_AST_t *then_ret = rec_if->as.if_stmt.then_body->as.block.first_stmt;
        ASSERT_EQ(then_ret->type, AST_RETURN);
        expect_int_lit(then_ret->as._return.expression, 1);

        node_AST_t *else_stmts = rec_if->as.if_stmt.else_body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(else_stmts), 3u);
        node_AST_t *else_ret = nth_node(else_stmts, 2);
        ASSERT_EQ(else_ret->type, AST_RETURN);
        EXPECT_EQ(else_ret->as._return.expression->type, AST_BIN_OP);
        EXPECT_EQ(else_ret->as._return.expression->as.bin_op.op, OP_MUL);

        node_AST_t *fn_main = nth_node(root->as.program.first_decl, 2);
        ASSERT_EQ(fn_main->type, AST_FUN_DECL);
        EXPECT_TRUE(fn_main->as.fun_decl.is_main);
        EXPECT_STREQ(fn_main->as.fun_decl.name.data, "runProgram");
        ASSERT_EQ(count_nodes(fn_main->as.fun_decl.body->as.block.first_stmt), 3u);
    });
}

TEST(LargeBaseProgramAstTest, NumberTheoryPrimeAndModularExpLargeProgram)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "def mod(a: Int, m: Int): Int =\n"
        "    val q = a / m\n"
        "    a - q * m\n"
        "\n"
        "def gcd(a: Int, b: Int): Int =\n"
        "    var x = a; var y = b\n"
        "    while y != 0 do\n"
        "        val r = mod(x, y)\n"
        "        x = y\n"
        "        y = r\n"
        "    x\n"
        "\n"
        "def powMod(base: Int, exp: Int, m: Int): Int =\n"
        "    var res = 1\n"
        "    var b = mod(base, m)\n"
        "    var e = exp\n"
        "    while e > 0 do\n"
        "        val rem = mod(e, 2)\n"
        "        if rem == 1 then\n"
        "            val prod = res * b\n"
        "            res = mod(prod, m)\n"
        "        else\n"
        "            ()\n"
        "        e = e / 2\n"
        "        val sq = b * b\n"
        "        b = mod(sq, m)\n"
        "    res\n"
        "\n"
        "def isPrime(n: Int): Int =\n"
        "    if n <= 1 then\n"
        "        return 0\n"
        "    else\n"
        "        ()\n"
        "    var d = 2\n"
        "    while d * d <= n do\n"
        "        val r = mod(n, d)\n"
        "        if r == 0 then\n"
        "            return 0\n"
        "        else\n"
        "            d = d + 1\n"
        "    1\n"
        "\n"
        "def printBanner(): Unit =\n"
        "    print(\"=== NUMBER THEORY REPORT ===\\n\")\n"
        "    return\n"
        "\n"
        "@main def main(): Unit =\n"
        "    printBanner()\n"
        "    val limit = readInt()\n"
        "    var cur = 2\n"
        "    var primeCount = 0\n"
        "    while cur <= limit do\n"
        "        val p = isPrime(cur)\n"
        "        if p == 1 then\n"
        "            primeCount = primeCount + 1\n"
        "            val g = gcd(cur, 100)\n"
        "            val pm = powMod(cur, 5, 97)\n"
        "            val line = toStr(cur) + \": gcd=\" + toStr(g) + \", pm=\" + toStr(pm) + \"\\n\"\n"
        "            print(line)\n"
        "        else\n"
        "            ()\n"
        "        cur = cur + 1\n"
        "    print(\"Total primes: \")\n"
        "    print(toStr(primeCount))\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->type, AST_PROGRAM);
        ASSERT_EQ(count_nodes(root->as.program.first_decl), 6u);

        node_AST_t *fn_mod    = nth_node(root->as.program.first_decl, 0);
        node_AST_t *fn_gcd    = nth_node(root->as.program.first_decl, 1);
        node_AST_t *fn_pow    = nth_node(root->as.program.first_decl, 2);
        node_AST_t *fn_prime  = nth_node(root->as.program.first_decl, 3);
        node_AST_t *fn_banner = nth_node(root->as.program.first_decl, 4);
        node_AST_t *fn_main   = nth_node(root->as.program.first_decl, 5);

        EXPECT_EQ(count_nodes(fn_mod->as.fun_decl.first_param), 2u);
        EXPECT_EQ(count_nodes(fn_gcd->as.fun_decl.first_param), 2u);
        EXPECT_EQ(count_nodes(fn_pow->as.fun_decl.first_param), 3u);
        EXPECT_EQ(count_nodes(fn_prime->as.fun_decl.first_param), 1u);
        EXPECT_EQ(count_nodes(fn_banner->as.fun_decl.first_param), 0u);
        EXPECT_TRUE(fn_main->as.fun_decl.is_main);

        node_AST_t *gcd_stmts = fn_gcd->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(gcd_stmts), 4u);
        EXPECT_EQ(nth_node(gcd_stmts, 2)->type, AST_WHILE);

        node_AST_t *prime_stmts = fn_prime->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(prime_stmts), 4u);
        node_AST_t *prime_while = nth_node(prime_stmts, 2);
        ASSERT_EQ(prime_while->type, AST_WHILE);
        node_AST_t *inner_if = nth_node(prime_while->as.while_stmt.body->as.block.first_stmt, 1);
        ASSERT_EQ(inner_if->type, AST_IF);
        ASSERT_EQ(inner_if->as.if_stmt.then_body->as.block.first_stmt->type, AST_RETURN);

        node_AST_t *banner_stmts = fn_banner->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(banner_stmts), 2u);
        node_AST_t *bare_ret = nth_node(banner_stmts, 1);
        ASSERT_EQ(bare_ret->type, AST_RETURN);
        EXPECT_EQ(bare_ret->as._return.expression, nullptr);
    });
}

TEST(LargeBaseProgramAstTest, StringCipherNewtonSqrtAndRecursiveTokenizerAfterMain)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "def absDouble(x: Double): Double =\n"
        "    var res: Double = x\n"
        "    if x < 0.0d then\n"
        "        res = 0.0 - x\n"
        "    else\n"
        "        ()\n"
        "    res\n"
        "\n"
        "def sqrtNewton(num: Double): Double =\n"
        "    if num <= 0.0 then\n"
        "        return 0.0\n"
        "    else\n"
        "        ()\n"
        "    var guess: Double = num * .5\n"
        "    val eps: Double = 1e-6\n"
        "    var diff: Double = 1_000_000.0\n"
        "    while diff > eps do\n"
        "        val nextGuess = 0.5d * (guess + num / guess)\n"
        "        val rawDiff = nextGuess - guess\n"
        "        diff = absDouble(rawDiff); guess = nextGuess\n"
        "    guess\n"
        "\n"
        "def shiftString(input: String, shift: Int): String =\n"
        "    val len: Int = strLength(input)\n"
        "    var idx: Int = 0; var out: String = \"\"\n"
        "    while idx < len do\n"
        "        val code = ord(input, idx)\n"
        "        if code >= 65 then\n"
        "            if code <= 90 then\n"
        "                val shifted = code + shift\n"
        "                val ch = chr(shifted)\n"
        "                out = out + ch\n"
        "            else\n"
        "                val ch = substr(input, idx, idx + 1)\n"
        "                out = out + ch\n"
        "        else\n"
        "            val ch = substr(input, idx, idx + 1)\n"
        "            out = out + ch\n"
        "        idx = idx + 1\n"
        "    out\n"
        "\n"
        "@main def main(): Unit =\n"
        "    val banner: String = \"\"\"=== IFJ26 Cipher & Math ===\n"
        "Line 2 with \"quotes\" and \\n literal\"\"\"\n"
        "    print(banner)\n"
        "    val line = readLine()\n"
        "    val encrypted = shiftString(line, 3)\n"
        "    print(encrypted)\n"
        "    val d = readDouble()\n"
        "    val root = sqrtNewton(d)\n"
        "    val rootInt = toInt(root) + parseTail(line, 0)\n"
        "    val rootStr = toStr(rootInt)\n"
        "    print(rootStr)\n"
        "\n"
        "def parseTail(s: String, idx: Int): Int =\n"
        "    val len = strLength(s)\n"
        "    if idx >= len then return 0 else return parseTail(s, idx + 1)\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        ASSERT_EQ(count_nodes(root->as.program.first_decl), 5u);

        node_AST_t *fn_abs = nth_node(root->as.program.first_decl, 0);
        node_AST_t *abs_if = nth_node(fn_abs->as.fun_decl.body->as.block.first_stmt, 1);
        expect_unit_lit(abs_if->as.if_stmt.else_body->as.block.first_stmt);

        node_AST_t *fn_sqrt    = nth_node(root->as.program.first_decl, 1);
        node_AST_t *sqrt_stmts = fn_sqrt->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(sqrt_stmts), 6u);
        expect_double_lit(nth_node(sqrt_stmts, 2)->as.var_decl.init_expr, 1e-6);
        expect_double_lit(nth_node(sqrt_stmts, 3)->as.var_decl.init_expr, 1000000.0);

        node_AST_t *while_stmts = nth_node(sqrt_stmts, 4)->as.while_stmt.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(while_stmts), 4u);
        EXPECT_EQ(nth_node(while_stmts, 2)->type, AST_ASSIGN);
        EXPECT_EQ(nth_node(while_stmts, 3)->type, AST_ASSIGN);

        node_AST_t *fn_main    = nth_node(root->as.program.first_decl, 3);
        EXPECT_TRUE(fn_main->as.fun_decl.is_main);
        node_AST_t *main_stmts = fn_main->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(main_stmts), 10u);
        expect_string_lit(nth_node(main_stmts, 0)->as.var_decl.init_expr,
                          "=== IFJ26 Cipher & Math ===\nLine 2 with \"quotes\" and \\n literal");

        node_AST_t *fn_tail = nth_node(root->as.program.first_decl, 4);
        EXPECT_STREQ(fn_tail->as.fun_decl.name.data, "parseTail");
        EXPECT_FALSE(fn_tail->as.fun_decl.is_main);
    });
}

// ============================================================================
// SECTION 3: DEEP PSA PRECEDENCE, ASSOCIATIVITY & NESTED EXPRESSIONS
// ============================================================================

TEST(DeepExpressionAndPsaAstTest, FullSevenLevelOperatorPrecedencePyramid)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val res = !p || q && r != s + t * -u <= v - w / +z\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *expr = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt->as.var_decl.init_expr;

        // (!p) || (q && (r != ((s + (t * (-u))) <= (v - (w / (+z))))))
        ASSERT_EQ(expr->type, AST_BIN_OP);
        EXPECT_EQ(expr->as.bin_op.bool_op, BOP_OR);

        ASSERT_EQ(expr->as.bin_op.left->type, AST_UNARY_OP);
        EXPECT_EQ(expr->as.bin_op.left->as.unary_op.bool_op, BOP_NOT);
        expect_ident(expr->as.bin_op.left->as.unary_op.operand, "p");

        node_AST_t *and_n = expr->as.bin_op.right;
        EXPECT_EQ(and_n->as.bin_op.bool_op, BOP_AND);
        expect_ident(and_n->as.bin_op.left, "q");

        node_AST_t *neq_n = and_n->as.bin_op.right;
        EXPECT_EQ(neq_n->as.bin_op.bool_op, BOP_NE);
        expect_ident(neq_n->as.bin_op.left, "r");

        node_AST_t *lte_n = neq_n->as.bin_op.right;
        EXPECT_EQ(lte_n->as.bin_op.bool_op, BOP_LTE);

        node_AST_t *lhs_add = lte_n->as.bin_op.left;
        EXPECT_EQ(lhs_add->as.bin_op.op, OP_PLUS);
        expect_ident(lhs_add->as.bin_op.left, "s");
        node_AST_t *lhs_mul = lhs_add->as.bin_op.right;
        EXPECT_EQ(lhs_mul->as.bin_op.op, OP_MUL);
        expect_ident(lhs_mul->as.bin_op.left, "t");
        ASSERT_EQ(lhs_mul->as.bin_op.right->type, AST_UNARY_OP);
        EXPECT_EQ(lhs_mul->as.bin_op.right->as.unary_op.op, OP_UNARY_MINUS);
        expect_ident(lhs_mul->as.bin_op.right->as.unary_op.operand, "u");

        node_AST_t *rhs_sub = lte_n->as.bin_op.right;
        EXPECT_EQ(rhs_sub->as.bin_op.op, OP_MINUS);
        expect_ident(rhs_sub->as.bin_op.left, "v");
        node_AST_t *rhs_div = rhs_sub->as.bin_op.right;
        EXPECT_EQ(rhs_div->as.bin_op.op, OP_DIV);
        expect_ident(rhs_div->as.bin_op.left, "w");
        ASSERT_EQ(rhs_div->as.bin_op.right->type, AST_UNARY_OP);
        EXPECT_EQ(rhs_div->as.bin_op.right->as.unary_op.op, OP_UNARY_PLUS);
        expect_ident(rhs_div->as.bin_op.right->as.unary_op.operand, "z");
    });
}

TEST(DeepExpressionAndPsaAstTest, StrictLeftAssociativityChains)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val addChain = a - b + c - d\n"
        "    val mulChain = a * b / c * d\n"
        "    val orChain  = b1 || b2 || b3\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *stmts = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt;

        // (((a - b) + c) - d)
        node_AST_t *n3 = nth_node(stmts, 0)->as.var_decl.init_expr;
        EXPECT_EQ(n3->as.bin_op.op, OP_MINUS);
        expect_ident(n3->as.bin_op.right, "d");
        node_AST_t *n2 = n3->as.bin_op.left;
        EXPECT_EQ(n2->as.bin_op.op, OP_PLUS);
        expect_ident(n2->as.bin_op.right, "c");
        node_AST_t *n1 = n2->as.bin_op.left;
        EXPECT_EQ(n1->as.bin_op.op, OP_MINUS);
        expect_ident(n1->as.bin_op.left, "a");
        expect_ident(n1->as.bin_op.right, "b");

        // (((a * b) / c) * d)
        node_AST_t *m3 = nth_node(stmts, 1)->as.var_decl.init_expr;
        EXPECT_EQ(m3->as.bin_op.op, OP_MUL);
        expect_ident(m3->as.bin_op.right, "d");
        node_AST_t *m2 = m3->as.bin_op.left;
        EXPECT_EQ(m2->as.bin_op.op, OP_DIV);
        expect_ident(m2->as.bin_op.right, "c");
        node_AST_t *m1 = m2->as.bin_op.left;
        EXPECT_EQ(m1->as.bin_op.op, OP_MUL);
        expect_ident(m1->as.bin_op.left, "a");
        expect_ident(m1->as.bin_op.right, "b");

        // ((b1 || b2) || b3)
        node_AST_t *o2 = nth_node(stmts, 2)->as.var_decl.init_expr;
        EXPECT_EQ(o2->as.bin_op.bool_op, BOP_OR);
        expect_ident(o2->as.bin_op.right, "b3");
        node_AST_t *o1 = o2->as.bin_op.left;
        EXPECT_EQ(o1->as.bin_op.bool_op, BOP_OR);
        expect_ident(o1->as.bin_op.left, "b1");
        expect_ident(o1->as.bin_op.right, "b2");
    });
}

TEST(DeepExpressionAndPsaAstTest, NestedFunExpAndIfExpressionsInArithmetic)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val v = 10 + (if flag then f(g(1 + 2, h()), 3) else g(4, 5)) * 2\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *v_expr = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt->as.var_decl.init_expr;
        ASSERT_EQ(v_expr->type, AST_BIN_OP);
        EXPECT_EQ(v_expr->as.bin_op.op, OP_PLUS);
        expect_int_lit(v_expr->as.bin_op.left, 10);

        node_AST_t *mul_n = v_expr->as.bin_op.right;
        EXPECT_EQ(mul_n->as.bin_op.op, OP_MUL);
        expect_int_lit(mul_n->as.bin_op.right, 2);

        node_AST_t *if_n = mul_n->as.bin_op.left;
        ASSERT_EQ(if_n->type, AST_IF);
        EXPECT_TRUE(if_n->as.if_stmt.is_expression);

        node_AST_t *call_f = if_n->as.if_stmt.then_body->as.block.first_stmt;
        ASSERT_EQ(call_f->type, AST_FUNC_CALL);
        EXPECT_STREQ(call_f->as.func_call.func_name.data, "f");
        ASSERT_EQ(count_nodes(call_f->as.func_call.first_arg), 2u);

        node_AST_t *call_g = call_f->as.func_call.first_arg;
        ASSERT_EQ(call_g->type, AST_FUNC_CALL);
        EXPECT_STREQ(call_g->as.func_call.func_name.data, "g");
        EXPECT_EQ(call_g->as.func_call.first_arg->type, AST_BIN_OP);
        EXPECT_EQ(call_g->as.func_call.first_arg->next->type, AST_FUNC_CALL);
    });
}

// ============================================================================
// SECTION 4: DEEP AST TESTS FOR ALL 7 EXTENSIONS & INTERACTIONS
// ============================================================================

TEST(ComplexAstExtensionsTest, BoolThenControlNestedForAndIfExpressions)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    if flag then\n"
        "        print(\"short\")\n"
        "    val nested = if a then if b then 1 else 2 else 3\n"
        "    for\n"
        "        row <- start + 1 to limit * 2 by step - 1\n"
        "        if row > 0 && row != 5\n"
        "        if !(row == 9)\n"
        "    do\n"
        "        for col <- 0 until row + 1 if col < 10 do\n"
        "            sum = sum + row * col\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *stmts = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt;
        ASSERT_EQ(count_nodes(stmts), 3u);

        node_AST_t *short_if = nth_node(stmts, 0);
        ASSERT_EQ(short_if->type, AST_IF);
        EXPECT_EQ(short_if->as.if_stmt.else_body, nullptr);

        node_AST_t *nested = nth_node(stmts, 1)->as.var_decl.init_expr;
        ASSERT_EQ(nested->type, AST_IF);
        EXPECT_TRUE(nested->as.if_stmt.is_expression);
        expect_int_lit(nested->as.if_stmt.else_body->as.block.first_stmt, 3);
        node_AST_t *inner = nested->as.if_stmt.then_body->as.block.first_stmt;
        ASSERT_EQ(inner->type, AST_IF);
        expect_int_lit(inner->as.if_stmt.then_body->as.block.first_stmt, 1);
        expect_int_lit(inner->as.if_stmt.else_body->as.block.first_stmt, 2);

        node_AST_t *outer_for = nth_node(stmts, 2);
        ASSERT_EQ(outer_for->type, AST_FOR);
        EXPECT_EQ(outer_for->as.for_stmt.range_kind, FOR_RANGE_TO);
        EXPECT_NE(outer_for->as.for_stmt.step_expr, nullptr);
        ASSERT_EQ(count_nodes(outer_for->as.for_stmt.first_guard), 2u);

        node_AST_t *inner_for = outer_for->as.for_stmt.body->as.block.first_stmt;
        ASSERT_EQ(inner_for->type, AST_FOR);
        EXPECT_EQ(inner_for->as.for_stmt.range_kind, FOR_RANGE_UNTIL);
        EXPECT_EQ(inner_for->as.for_stmt.step_expr, nullptr);
        ASSERT_EQ(count_nodes(inner_for->as.for_stmt.first_guard), 1u);
    });
}

TEST(ComplexAstExtensionsTest, ValMemAndExtKwSevenStepChaining)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = (d + 1.5).floor.toInt.twice.clamp(0, 100).reset().toString.length\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *m_len = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt->as.var_decl.init_expr;

        ASSERT_EQ(m_len->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_len->as.member_access.member_name.data, "length");
        EXPECT_FALSE(m_len->as.member_access.has_parens);

        node_AST_t *m_str = m_len->as.member_access.target;
        EXPECT_STREQ(m_str->as.member_access.member_name.data, "toString");
        EXPECT_FALSE(m_str->as.member_access.has_parens);

        node_AST_t *m_reset = m_str->as.member_access.target;
        EXPECT_STREQ(m_reset->as.member_access.member_name.data, "reset");
        EXPECT_TRUE(m_reset->as.member_access.has_parens);
        EXPECT_EQ(m_reset->as.member_access.first_arg, nullptr);

        node_AST_t *m_clamp = m_reset->as.member_access.target;
        EXPECT_STREQ(m_clamp->as.member_access.member_name.data, "clamp");
        EXPECT_TRUE(m_clamp->as.member_access.has_parens);
        ASSERT_EQ(count_nodes(m_clamp->as.member_access.first_arg), 2u);

        node_AST_t *m_twice = m_clamp->as.member_access.target;
        EXPECT_STREQ(m_twice->as.member_access.member_name.data, "twice");
        EXPECT_FALSE(m_twice->as.member_access.has_parens);

        node_AST_t *m_int = m_twice->as.member_access.target;
        EXPECT_STREQ(m_int->as.member_access.member_name.data, "toInt");
        EXPECT_FALSE(m_int->as.member_access.has_parens);

        node_AST_t *m_floor = m_int->as.member_access.target;
        EXPECT_STREQ(m_floor->as.member_access.member_name.data, "floor");
        EXPECT_FALSE(m_floor->as.member_access.has_parens);

        ASSERT_EQ(m_floor->as.member_access.target->type, AST_BIN_OP);
    });
}

TEST(ComplexAstExtensionsTest, AlgebDtNestedMatchAndAllPatternForms)
{
    const std::string code =
        "import ifj26.*\n"
        "case class Leaf()\n"
        "case class Node(id: Int, tag: String)\n"
        "type Tree = Leaf | Node | Int\n"
        "@main def main(): Unit =\n"
        "    val out = (x + 1) match\n"
        "        case 0 => \"zero\"\n"
        "        case n: Node if n.id > 0 if n.tag.length > 0 => n.tag\n"
        "        case Node(id, tag) => tag match\n"
        "            case \"root\" => \"R\"\n"
        "            case _ => \"L\"\n"
        "        case Leaf() => \"leaf\"\n"
        "        case _ => \"fallback\"\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *main_fn  = nth_node(root->as.program.first_decl, 3);
        node_AST_t *val_stmt = main_fn->as.fun_decl.body->as.block.first_stmt;
        node_AST_t *outer_m  = val_stmt->as.var_decl.init_expr;

        ASSERT_EQ(outer_m->type, AST_MATCH);
        ASSERT_EQ(outer_m->as.match_stmt.tested_expr->type, AST_BIN_OP);
        ASSERT_EQ(count_nodes(outer_m->as.match_stmt.first_case), 5u);

        node_AST_t *b1 = nth_node(outer_m->as.match_stmt.first_case, 1);
        EXPECT_EQ(b1->as.case_branch.pat_kind, CASE_PAT_TYPED_VAR);
        EXPECT_STREQ(b1->as.case_branch.ident_name.data, "n");
        ASSERT_EQ(b1->as.case_branch.pat_type->class_types_count, 1u);
        EXPECT_STREQ(class_ids_vector_get_data(&b1->as.case_branch.pat_type->class_types.class_ids, 0), "Node");
        ASSERT_EQ(count_nodes(b1->as.case_branch.first_guard), 2u);

        node_AST_t *b2 = nth_node(outer_m->as.match_stmt.first_case, 2);
        EXPECT_EQ(b2->as.case_branch.pat_kind, CASE_PAT_CONSTRUCT);
        ASSERT_EQ(count_nodes(b2->as.case_branch.first_destruct_id), 2u);
        node_AST_t *inner_m = b2->as.case_branch.body_expr;
        ASSERT_EQ(inner_m->type, AST_MATCH);
        expect_ident(inner_m->as.match_stmt.tested_expr, "tag");
        ASSERT_EQ(count_nodes(inner_m->as.match_stmt.first_case), 2u);
    });
}

TEST(ComplexAstExtensionsTest, InterpolatedStringsBoundaryAndNestedExpressions)
{
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val empty = s\"\"\n"
        "    val onlyId = s\"$username\"\n"
        "    val dollars = s\"$$$$=${if ok then obj.valStr else \"no\"}\"\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *stmts = root->as.program.first_decl->as.fun_decl.body->as.block.first_stmt;

        node_AST_t *ips_empty = nth_node(stmts, 0)->as.var_decl.init_expr;
        ASSERT_EQ(ips_empty->type, AST_IPS_STRING);
        ASSERT_EQ(count_nodes(ips_empty->as.ips_string.first_part), 1u);
        EXPECT_STREQ(ips_empty->as.ips_string.first_part->as.ips_text.text, "");

        node_AST_t *ips_id = nth_node(stmts, 1)->as.var_decl.init_expr;
        ASSERT_EQ(ips_id->type, AST_IPS_STRING);
        ASSERT_EQ(count_nodes(ips_id->as.ips_string.first_part), 3u);
        expect_ident(nth_node(ips_id->as.ips_string.first_part, 1), "username");

        node_AST_t *ips_dol = nth_node(stmts, 2)->as.var_decl.init_expr;
        ASSERT_EQ(ips_dol->type, AST_IPS_STRING);
        ASSERT_EQ(count_nodes(ips_dol->as.ips_string.first_part), 3u);
        EXPECT_STREQ(nth_node(ips_dol->as.ips_string.first_part, 0)->as.ips_text.text, "$$=");
        EXPECT_EQ(nth_node(ips_dol->as.ips_string.first_part, 1)->type, AST_IF);
        EXPECT_STREQ(nth_node(ips_dol->as.ips_string.first_part, 2)->as.ips_text.text, "");
    });
}

TEST(ComplexAstExtensionsTest, FullAstInterpreterIntegratingAllSevenExtensions)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "case class Lit(value: Int)\n"
        "case class BinAdd(lhs: Int, rhs: Int)\n"
        "case class BinMul(lhs: Int, rhs: Int)\n"
        "type AstNode = Lit | BinAdd | BinMul | Int\n"
        "\n"
        "extension (n: Int)\n"
        "    def absVal: Int = if n < 0 then 0 - n else n\n"
        "    def inRange(lo: Int, hi: Int): Boolean = n >= lo && n <= hi\n"
        "\n"
        "def evalNode(node: AstNode) =\n"
        "    node match\n"
        "        case x: Int => x\n"
        "        case Lit(v) => v\n"
        "        case BinAdd(l, r) if l.inRange(-1000, 1000) => l + r\n"
        "        case BinMul(l, r) => l * r\n"
        "        case _ => 0\n"
        "\n"
        "def formatEval(node: AstNode, index: Int): String =\n"
        "    val res = evalNode(node)\n"
        "    val prefix = s\"[$index]\"\n"
        "    s\"\"\"$prefix result = ${res.absVal.toString} (len=${res.toString.length})\"\"\"\n"
        "\n"
        "@main def runInterpreter(): Unit =\n"
        "    var checksum = 0\n"
        "    for\n"
        "        step <- 1 to 12 by 2\n"
        "        if step.inRange(1, 10) && !(step == 5)\n"
        "    do\n"
        "        val expr: AstNode = if step < 4 then Lit(step * 10) else if step < 8 then BinAdd(step, 3) else BinMul(step, 2)\n"
        "        val report = formatEval(expr, step)\n"
        "        print(report + \"\\n\")\n"
        "        checksum = checksum + report.length\n"
        "    print(s\"Final checksum: $checksum\\n\")\n"
        "\n"
        "extension (s: String) def banner(): String = s\"*** $s ***\"; def twiceLen: Int = s.length * 2\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        // 3 case classes + 1 type alias + 2 extensions + 2 functions + 1 @main = 9 declarations
        ASSERT_EQ(count_nodes(root->as.program.first_decl), 9u);

        node_AST_t *fn_eval = nth_node(root->as.program.first_decl, 5);
        EXPECT_STREQ(fn_eval->as.fun_decl.name.data, "evalNode");
        EXPECT_EQ(fn_eval->as.fun_decl.ret_type, nullptr);

        node_AST_t *fn_main = nth_node(root->as.program.first_decl, 7);
        EXPECT_TRUE(fn_main->as.fun_decl.is_main);
        ASSERT_EQ(count_nodes(fn_main->as.fun_decl.body->as.block.first_stmt), 3u);

        node_AST_t *ext_str = nth_node(root->as.program.first_decl, 8);
        ASSERT_EQ(ext_str->type, AST_EXTENSION);
        ASSERT_EQ(count_nodes(ext_str->as.extension.first_method), 2u);
    });
}

// ============================================================================
// SECTION 5: COMPREHENSIVE ERROR REPORTING TESTS (CODES 1, 2, 3, 4, 5, 6, 10)
// ============================================================================

TEST(ErrorAndFalsePositiveTest, LexicalErrorsIndentationTabsAndComments)
{
    EXPECT_LEXICAL_ERR("import ifj26.*\n@main def main(): Unit =\n\tval x = 1\n");

    EXPECT_LEXICAL_ERR(
        "import ifj26.*\n@main def main(): Unit =\n    if true then\n        val x = 1\n      val y = 2\n");

    EXPECT_LEXICAL_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = (1 +\n    2)\n");

    EXPECT_LEXICAL_ERR("import ifj26.*\n@main def main(): Unit =\n    /* multi\n       line */ val x = 1\n");

    EXPECT_LEXICAL_ERR("import ifj26.*\n/* outer /* inner */ @main def main(): Unit = ()\n");

    EXPECT_LEXICAL_ERR("import ifj26.*\n@main def main(): Unit =\n    val s = s\"$123\"\n");
}

TEST(ErrorAndFalsePositiveTest, SyntaxErrorsAcrossBaseAndExtensions)
{
    EXPECT_SYNTAX_ERR("@main def main(): Unit = ()\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\nimport ifj26.*\n@main def main(): Unit = ()\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\nval x = 1\n@main def main(): Unit = ()\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = 5 +\n    3\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = 5\n    * 3\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = (1 + 2; 3)\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\ndef foo(a: Int, ): Int = a\n@main def main(): Unit = ()\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = if true then 1\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    for i <- 1 until 10 by 2 do print(i)\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = a.\n        toString\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    x match\n        val y = 1\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = (y match\n        case _ => 1)\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val x = y\n    match\n        case _ => 1\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\n@main def main(): Unit =\n    val s = s\"bad ${} expr\"\n");
    EXPECT_SYNTAX_ERR("import ifj26.*\nextension (a: Int, b: Int)\n    def f: Int = a + b\n@main def main(): Unit = ()\n");
}

TEST(ErrorAndFalsePositiveTest, MainAndExhaustiveMatchSpecificErrorCodes)
{
    EXPECT_COMPILER_ERR("import ifj26.*\ndef foo(): Unit = ()\n", SEMANTIC_ERROR_UNDEFINED_USAGE);
    EXPECT_COMPILER_ERR(
        "import ifj26.*\n@main def m1(): Unit = ()\n@main def m2(): Unit = ()\n",
        SEMANTIC_ERROR_INVALID_REDEFINITION);
    EXPECT_COMPILER_ERR("import ifj26.*\n@main def main(x: Int): Unit = ()\n", SEMANTIC_ERROR_INVALID_PARAMETERS);
    EXPECT_COMPILER_ERR("import ifj26.*\n@main def main(): Int = 0\n", SEMANTIC_ERROR_INVALID_DATATYPE);
    EXPECT_COMPILER_ERR(
        "import ifj26.*\n@main def main(): Unit =\n    x match\n        case 1 => 10\n        case 2 => 20\n",
        SEMANTIC_ERROR_OTHER);
}

// ============================================================================
// SECTION 6: DEEP AST & MEMORY DEALLOCATION STRESS TEST
// ============================================================================

TEST(MemoryCleanupStressTest, DeeplyNestedExpressionsAndBlocksFreeCleanly)
{
    const std::string code =
        "import ifj26.*\n"
        "type DeepUnion = CustomA | CustomB | CustomC | Int | Double | String | Boolean\n"
        "@main def main(): Unit =\n"
        "    val deepExpr = ((((((((((1 + 2) * 3) - 4) / 5) + 6) * 7) - 8) / 9) + 10) * (11 - 12))\n"
        "    if deepExpr > 0 then\n"
        "        while deepExpr > 10 do\n"
        "            for i <- 1 to 5 if i > 1 if i < 5 do\n"
        "                val u: DeepUnion = i\n"
        "                print(s\"$u:${(i + 1).toString}\")\n"
        "    else\n"
        "        ()\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->type, AST_PROGRAM);
        ASSERT_EQ(count_nodes(root->as.program.first_decl), 2u);
        node_AST_t *ta = nth_node(root->as.program.first_decl, 0);
        ASSERT_EQ(ta->type, AST_TYPE_ALIAS);
        EXPECT_EQ(ta->as.type_alias.target_type->class_types_count, 3u);
    });
}