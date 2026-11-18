/**
 * @file test_syntax_and_ast.cpp
 * @brief Google Test suite for IFJ26 syntactic analysis and AST construction
 *        Verified against IFJ26 specification (Base + FUNEXP, BOOLTHEN, CONTROL, VALMEM, ALGEBDT, INTERPOLATEDS, EXTKW)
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

// Externí globální proměnné ze syntactic_analysis.c pro reset mezi testy
extern int how_deep_in_brackets;
extern bool have_seen_main;
extern bool in_on_line_function;
extern bool hanging_token;
extern bool in_brackets;
extern bool forced_body;
extern bool indent_after_for_appeared;
extern bool for_expression;
}

// ============================================================================
// TEST HARNESS & MOCK PRO semanthic_anal(node_AST_t *root)
// ============================================================================

static std::function<void(node_AST_t *)> g_ast_inspector = nullptr;
static bool g_semantic_called = false;

extern "C" void semanthic_anal(node_AST_t *root)
{
    g_semantic_called = true;
    if (g_ast_inspector)
    {
        g_ast_inspector(root);
    }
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
}

static void parse_and_inspect_ast(const std::string &code, std::function<void(node_AST_t *)> inspector)
{
    reset_parser_globals();
    g_semantic_called = false;
    g_ast_inspector   = inspector;

    FILE *stream = fmemopen(const_cast<char *>(code.c_str()), code.size(), "r");
    ASSERT_NE(stream, nullptr);

    int res = Analysis(stream);
    fclose(stream);

    g_ast_inspector = nullptr;
    EXPECT_EQ(res, 0);
    EXPECT_TRUE(g_semantic_called) << "semanthic_anal(root) nebyla zavolana!";
}

static void run_parser_raw(const std::string &code)
{
    reset_parser_globals();
    g_ast_inspector = nullptr;
    FILE *stream    = fmemopen(const_cast<char *>(code.c_str()), code.size(), "r");
    if (!stream)
        exit(INTERNAL_ERROR);
    Analysis(stream);
    fclose(stream);
    exit(0);
}

#define EXPECT_SYNTAX_ERR(code_str) \
    EXPECT_EXIT(run_parser_raw(code_str), ::testing::ExitedWithCode(SYNTAX_ERROR), "")

// ============================================================================
// 1. TESTY SYNTAKTICKÝCH CHYB (Base + Rozšíření dle specifikace IFJ26)
// ============================================================================

TEST(SyntaxErrorBaseTest, MissingPrologueImport)
{
    // Sekce 2: Absence prologu vede na syntaktickou chybu 2
    EXPECT_SYNTAX_ERR(
        "@main def main(): Unit =\n"
        "    val x = 1\n");
}

TEST(SyntaxErrorBaseTest, MalformedPrologue)
{
    EXPECT_SYNTAX_ERR(
        "import ifj26\n"
        "@main def main(): Unit =\n"
        "    val x = 1\n");

    EXPECT_SYNTAX_ERR(
        "import other.*\n"
        "@main def main(): Unit =\n"
        "    val x = 1\n");
}

TEST(SyntaxErrorBaseTest, FunctionDeclarationErrors)
{
    // Odřádkování mezi jménem funkce a '('
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "def foo\n"
        "(a: Int): Int = a\n"
        "@main def main(): Unit = ()\n");

    // Chybějící '=' v definici funkce
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "def foo(a: Int): Int\n"
        "    a\n"
        "@main def main(): Unit = ()\n");

    // Sekce 1.2: Koncová čárka bez znaku konce řádku před ')' je zakázána
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "def foo(a: Int, ): Int = a\n"
        "@main def main(): Unit = ()\n");

    // Čárka na novém řádku za parametrem
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "def foo(a: Int\n"
        "    , b: Int): Int = a\n"
        "@main def main(): Unit = ()\n");
}

TEST(SyntaxErrorBaseTest, VariableAndAssignmentErrors)
{
    // Sekce 2.2: Inicializace proměnné je vždy povinná
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x: Int\n");

    // Sekce 1.2: Příkaz přiřazení rozdělený na dva logické řádky před '='
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    var x = 1\n"
        "    x\n"
        "    = 2\n");

    // Chybějící datový typ za ':'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x: = 5\n");
}

TEST(SyntaxErrorBaseTest, ExpressionAndBracketErrors)
{
    // Dva binární operátory za sebou
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = 5 + * 3\n");

    // Sekce 1.2: Neukončený výraz nemůže pokračovat na dalším logickém řádku mimo závorky
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = 5 +\n"
        "    3\n");

    // Středník uvnitř kulatých závorek
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = (1 + 2; 3)\n");

    // Neuzavřená závorka ve výrazu
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = (1 + 2\n");

    // Sekce 1.2: Koncová čárka ve volání funkce na stejném řádku jako ')'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "def add(a: Int, b: Int): Int = a + b\n"
        "@main def main(): Unit =\n"
        "    val x = add(1, 2, )\n");
}

TEST(SyntaxErrorExtensionsTest, ControlIfExpressionMissingElse)
{
    // Sekce 5.3 (CONTROL): Pokud je 'if' použit jako výraz, větev 'else' je povinná
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = if true then 1\n");

    // Středník i nový řádek současně před 'else' v jednořádkovém if-výrazu
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = if true then 1;\n"
        "    else 2\n");
}

TEST(SyntaxErrorExtensionsTest, BoolThenErrors)
{
    // Chybějící pravý operand logického operátoru
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val b = true &&\n");

    // Binární operátor ihned za unární negací '!'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val b = !*5\n");
}

TEST(SyntaxErrorExtensionsTest, ControlForAndWhileErrors)
{
    // Sekce 5.3 (CONTROL): Po 'until' NESMÍ následovat 'by' ('by' je povoleno pouze po 'to')
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for i <- 1 until 10 by 2 do\n"
        "        val x = i\n");

    // Chybějící '<-' v hlavičce cyklu for
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for i = 1 to 10 do\n"
        "        val x = i\n");

    // Chybějící 'to' nebo 'until' v cyklu for
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for i <- 1 do\n"
        "        val x = i\n");

    // Chybějící 'do' v jednořádkovém cyklu for
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for i <- 1 to 10 val x = i\n");

    // Sekce 5.3: Nový řádek před stráží 'if' v jednořádkovém zápisu for (bez odsazení za for)
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for i <- 1 to 10\n"
        "        if i > 2 do val x = i\n");

    // Chybějící 'do' v cyklu while
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    while true\n"
        "        val x = 1\n");
}

TEST(SyntaxErrorExtensionsTest, ValMemErrors)
{
    // Chybějící identifikátor člena po tečce '.'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = a..toString\n");

    // Odřádkování bezprostředně za tečkou '.'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = a.\n"
        "        toString\n");
}

TEST(SyntaxErrorExtensionsTest, AlgebDtErrors)
{
    // Sjednocení typů ukončené svislítkem '|' bez dalšího typu
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "type BadUnion = Int | String |\n"
        "@main def main(): Unit = ()\n");

    // Datová třída (case class) bez závorek s parametry
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "case class Point\n"
        "@main def main(): Unit = ()\n");

    // Match bez odsazeného bloku větví case
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = 1\n"
        "    x match\n"
        "    case _ => 0\n");

    // Match obsahující jiný příkaz místo větve 'case'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = 1\n"
        "    x match\n"
        "        val y = 2\n");

    // Větev case bez šipky '=>'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val x = 1\n"
        "    x match\n"
        "        case 1 10\n"
        "        case _ => 0\n");
}

TEST(SyntaxErrorExtensionsTest, InterpolatedStringErrors)
{
    // Prázdný výraz ${} v interpolovaném řetězci
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val s = s\"hello ${} world\"\n");

    // Syntakticky chybný výraz uvnitř ${...}
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val s = s\"hello ${1 + * 2}\"\n");
}

TEST(SyntaxErrorExtensionsTest, ExtKwErrors)
{
    // Sekce 5.9: Příjemce v 'extension' musí mít explicitně uvedený typ
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "extension (x)\n"
        "    def foo: Int = 1\n"
        "@main def main(): Unit = ()\n");

    // Sekce 5.9: Příjemce v 'extension' musí být právě jeden parametr
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "extension (x: Int, y: Int)\n"
        "    def foo: Int = x + y\n"
        "@main def main(): Unit = ()\n");

    // Tělo 'extension' obsahující 'val' místo definice metody 'def'
    EXPECT_SYNTAX_ERR(
        "import ifj26.*\n"
        "extension (x: Int)\n"
        "    val a = 1\n"
        "@main def main(): Unit = ()\n");
}

// ============================================================================
// 2. TESTY SESTAVENÍ AST STROMU (Base + Všech 7 rozšíření)
// ============================================================================

TEST(AstAssemblyTest, MinimalMainVarDeclsAndTrailingCommaWithNewline)
{
    // Ověřuje také povolenou koncovou čárku před '\n' a ')' dle sekce 1.2
    const std::string code =
        "import ifj26.*\n"
        "def helper(\n"
        "    p1: Int,\n"
        "    p2: Double,\n"
        "): Double = p2\n"
        "@main def main(): Unit =\n"
        "    val a: Int = 42\n"
        "    var b = \"hello\"\n"
        "    b = \"world\"\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        ASSERT_NE(root, nullptr);
        EXPECT_EQ(root->type, AST_PROGRAM);

        node_AST_t *helper_decl = root->as.program.first_decl;
        ASSERT_NE(helper_decl, nullptr);
        EXPECT_EQ(helper_decl->type, AST_FUN_DECL);
        EXPECT_STREQ(helper_decl->as.fun_decl.name.data, "helper");
        ASSERT_NE(helper_decl->as.fun_decl.first_param, nullptr);
        EXPECT_STREQ(helper_decl->as.fun_decl.first_param->as.param.name.data, "p1");
        ASSERT_NE(helper_decl->as.fun_decl.first_param->next, nullptr);
        EXPECT_STREQ(helper_decl->as.fun_decl.first_param->next->as.param.name.data, "p2");

        node_AST_t *main_decl = helper_decl->next;
        ASSERT_NE(main_decl, nullptr);
        EXPECT_EQ(main_decl->type, AST_FUN_DECL);
        EXPECT_TRUE(main_decl->as.fun_decl.is_main);
        EXPECT_STREQ(main_decl->as.fun_decl.name.data, "main");
        EXPECT_EQ(main_decl->as.fun_decl.first_param, nullptr);
        ASSERT_NE(main_decl->as.fun_decl.ret_type, nullptr);
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(main_decl->as.fun_decl.ret_type->base_type, DT_UNIT));

        node_AST_t *block = main_decl->as.fun_decl.body;
        ASSERT_NE(block, nullptr);
        EXPECT_EQ(block->type, AST_BLOCK);

        // 1. val a: Int = 42
        node_AST_t *s1 = block->as.block.first_stmt;
        ASSERT_NE(s1, nullptr);
        EXPECT_EQ(s1->type, AST_VAR_DECL);
        EXPECT_EQ(s1->as.var_decl.kind, VAR_KIND_VAL);
        EXPECT_STREQ(s1->as.var_decl.name.data, "a");
        ASSERT_NE(s1->as.var_decl.declared_type, nullptr);
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(s1->as.var_decl.declared_type->base_type, DT_INT));
        ASSERT_NE(s1->as.var_decl.init_expr, nullptr);
        EXPECT_EQ(s1->as.var_decl.init_expr->type, AST_LITERAL);
        EXPECT_EQ(s1->as.var_decl.init_expr->as.literal.lit.lit_type, LT_INT);
        EXPECT_EQ(s1->as.var_decl.init_expr->as.literal.lit.integer_val, 42);

        // 2. var b = "hello"
        node_AST_t *s2 = s1->next;
        ASSERT_NE(s2, nullptr);
        EXPECT_EQ(s2->type, AST_VAR_DECL);
        EXPECT_EQ(s2->as.var_decl.kind, VAR_KIND_VAR);
        EXPECT_STREQ(s2->as.var_decl.name.data, "b");
        EXPECT_EQ(s2->as.var_decl.declared_type, nullptr);
        ASSERT_NE(s2->as.var_decl.init_expr, nullptr);
        EXPECT_EQ(s2->as.var_decl.init_expr->type, AST_LITERAL);
        EXPECT_EQ(s2->as.var_decl.init_expr->as.literal.lit.lit_type, LT_STRING);
        EXPECT_STREQ(s2->as.var_decl.init_expr->as.literal.lit.string_val, "hello");

        // 3. b = "world"
        node_AST_t *s3 = s2->next;
        ASSERT_NE(s3, nullptr);
        EXPECT_EQ(s3->type, AST_ASSIGN);
        EXPECT_STREQ(s3->as.assign.target_name.data, "b");
        ASSERT_NE(s3->as.assign.expr, nullptr);
        EXPECT_EQ(s3->as.assign.expr->type, AST_LITERAL);
        EXPECT_STREQ(s3->as.assign.expr->as.literal.lit.string_val, "world");
        EXPECT_EQ(s3->next, nullptr);
    });
}

TEST(AstAssemblyTest, OperatorPrecedenceAndBoolThenTree)
{
    // Sekce 1.2: Řádky uvnitř závorek vč. ')' jsou odsazeny více (8 mezer) než logický řádek (4 mezery)
    // Priorita dle Sekce 3 a 5.2: || < && < == < < < + < * < unární (!, -)
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val res = !a || b && c == d + e * (\n"
        "        -f\n"
        "        )\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *main_decl = root->as.program.first_decl;
        node_AST_t *stmt      = main_decl->as.fun_decl.body->as.block.first_stmt;
        ASSERT_NE(stmt, nullptr);
        node_AST_t *expr = stmt->as.var_decl.init_expr;

        // Vrchol: (!a) || (b && (c == (d + (e * (-f)))))
        ASSERT_NE(expr, nullptr);
        EXPECT_EQ(expr->type, AST_BIN_OP);
        EXPECT_EQ(expr->as.bin_op.op_type, TT_BOOL_OPERATOR);
        EXPECT_EQ(expr->as.bin_op.bool_op, BOP_OR);

        // Levý podstrom ||: !a
        node_AST_t *not_a = expr->as.bin_op.left;
        ASSERT_NE(not_a, nullptr);
        EXPECT_EQ(not_a->type, AST_UNARY_OP);
        EXPECT_EQ(not_a->as.unary_op.op_type, TT_BOOL_OPERATOR);
        EXPECT_EQ(not_a->as.unary_op.bool_op, BOP_NOT);
        EXPECT_EQ(not_a->as.unary_op.operand->type, AST_IDENTIFIER);
        EXPECT_STREQ(not_a->as.unary_op.operand->as.ident.name.data, "a");

        // Pravý podstrom ||: b && (...)
        node_AST_t *and_node = expr->as.bin_op.right;
        ASSERT_NE(and_node, nullptr);
        EXPECT_EQ(and_node->type, AST_BIN_OP);
        EXPECT_EQ(and_node->as.bin_op.bool_op, BOP_AND);
        EXPECT_STREQ(and_node->as.bin_op.left->as.ident.name.data, "b");

        // Pravý podstrom &&: c == (...)
        node_AST_t *eq_node = and_node->as.bin_op.right;
        ASSERT_NE(eq_node, nullptr);
        EXPECT_EQ(eq_node->type, AST_BIN_OP);
        EXPECT_EQ(eq_node->as.bin_op.bool_op, BOP_EQ);
        EXPECT_STREQ(eq_node->as.bin_op.left->as.ident.name.data, "c");

        // Pravý podstrom ==: d + (e * (-f))
        node_AST_t *plus_node = eq_node->as.bin_op.right;
        ASSERT_NE(plus_node, nullptr);
        EXPECT_EQ(plus_node->type, AST_BIN_OP);
        EXPECT_EQ(plus_node->as.bin_op.op_type, TT_OPERATOR);
        EXPECT_EQ(plus_node->as.bin_op.op, OP_PLUS);
        EXPECT_STREQ(plus_node->as.bin_op.left->as.ident.name.data, "d");

        // Pravý podstrom +: e * (-f)
        node_AST_t *mul_node = plus_node->as.bin_op.right;
        ASSERT_NE(mul_node, nullptr);
        EXPECT_EQ(mul_node->type, AST_BIN_OP);
        EXPECT_EQ(mul_node->as.bin_op.op, OP_MUL);
        EXPECT_STREQ(mul_node->as.bin_op.left->as.ident.name.data, "e");

        // Pravý podstrom *: -f
        node_AST_t *neg_f = mul_node->as.bin_op.right;
        ASSERT_NE(neg_f, nullptr);
        EXPECT_EQ(neg_f->type, AST_UNARY_OP);
        EXPECT_EQ(neg_f->as.unary_op.op_type, TT_OPERATOR);
        EXPECT_EQ(neg_f->as.unary_op.op, OP_UNARY_MINUS);
        EXPECT_STREQ(neg_f->as.unary_op.operand->as.ident.name.data, "f");
    });
}

TEST(AstAssemblyTest, FunExpAndControlIfExpressions)
{
    const std::string code =
        "import ifj26.*\n"
        "def max(a: Int, b: Int) = if a > b then a else b\n"
        "@main def main(): Unit =\n"
        "    val x = max(if true then 10 else 20, 15)\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        // 1. Funkce 'max' s vynechaným návratovým typem (Sekce 2.3) a jednořádkovým if tělem (CONTROL)
        node_AST_t *max_fn = root->as.program.first_decl;
        ASSERT_NE(max_fn, nullptr);
        EXPECT_EQ(max_fn->type, AST_FUN_DECL);
        EXPECT_FALSE(max_fn->as.fun_decl.is_main);
        EXPECT_STREQ(max_fn->as.fun_decl.name.data, "max");
        EXPECT_EQ(max_fn->as.fun_decl.ret_type, nullptr);

        // Parametry a, b
        node_AST_t *p1 = max_fn->as.fun_decl.first_param;
        ASSERT_NE(p1, nullptr);
        EXPECT_STREQ(p1->as.param.name.data, "a");
        node_AST_t *p2 = p1->next;
        ASSERT_NE(p2, nullptr);
        EXPECT_STREQ(p2->as.param.name.data, "b");
        EXPECT_EQ(p2->next, nullptr);

        // Tělo max: AST_IF
        node_AST_t *if_stmt = max_fn->as.fun_decl.body->as.block.first_stmt;
        ASSERT_NE(if_stmt, nullptr);
        EXPECT_EQ(if_stmt->type, AST_IF);
        ASSERT_NE(if_stmt->as.if_stmt.then_body, nullptr);
        ASSERT_NE(if_stmt->as.if_stmt.else_body, nullptr);

        // 2. Main: max(if true then 10 else 20, 15) (FUNEXP + CONTROL)
        node_AST_t *main_fn   = max_fn->next;
        ASSERT_NE(main_fn, nullptr);
        node_AST_t *val_x     = main_fn->as.fun_decl.body->as.block.first_stmt;
        node_AST_t *call_node = val_x->as.var_decl.init_expr;
        ASSERT_NE(call_node, nullptr);
        EXPECT_EQ(call_node->type, AST_FUNC_CALL);
        EXPECT_STREQ(call_node->as.func_call.func_name.data, "max");

        node_AST_t *arg1 = call_node->as.func_call.first_arg;
        ASSERT_NE(arg1, nullptr);
        EXPECT_EQ(arg1->type, AST_IF);
        EXPECT_TRUE(arg1->as.if_stmt.is_expression);

        node_AST_t *arg2 = arg1->next;
        ASSERT_NE(arg2, nullptr);
        EXPECT_EQ(arg2->type, AST_LITERAL);
        EXPECT_EQ(arg2->as.literal.lit.integer_val, 15);
    });
}

TEST(AstAssemblyTest, ControlForLoopsToByAndUntilWithGuards)
{
    // Sekce 5.3: Testuje víceřádkový 'for ... to ... by' se strážemi i jednořádkový 'for ... until' (bez 'by')
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    for\n"
        "        i <- 0 to 10 by 2\n"
        "        if i > 0\n"
        "        if i < 8\n"
        "    do\n"
        "        val x = i\n"
        "    for j <- 0 until 5 if j != 2 do val y = j\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *main_fn  = root->as.program.first_decl;
        node_AST_t *for_node = main_fn->as.fun_decl.body->as.block.first_stmt;
        ASSERT_NE(for_node, nullptr);
        EXPECT_EQ(for_node->type, AST_FOR);
        EXPECT_STREQ(for_node->as.for_stmt.iter_name.data, "i");
        EXPECT_EQ(for_node->as.for_stmt.range_kind, FOR_RANGE_TO);

        ASSERT_NE(for_node->as.for_stmt.start_expr, nullptr);
        EXPECT_EQ(for_node->as.for_stmt.start_expr->as.literal.lit.integer_val, 0);
        ASSERT_NE(for_node->as.for_stmt.end_expr, nullptr);
        EXPECT_EQ(for_node->as.for_stmt.end_expr->as.literal.lit.integer_val, 10);
        ASSERT_NE(for_node->as.for_stmt.step_expr, nullptr);
        EXPECT_EQ(for_node->as.for_stmt.step_expr->as.literal.lit.integer_val, 2);

        // Stráže: i > 0 a i < 8
        node_AST_t *g1 = for_node->as.for_stmt.first_guard;
        ASSERT_NE(g1, nullptr);
        EXPECT_EQ(g1->type, AST_BIN_OP);
        EXPECT_EQ(g1->as.bin_op.bool_op, BOP_GT);
        node_AST_t *g2 = g1->next;
        ASSERT_NE(g2, nullptr);
        EXPECT_EQ(g2->type, AST_BIN_OP);
        EXPECT_EQ(g2->as.bin_op.bool_op, BOP_LT);
        EXPECT_EQ(g2->next, nullptr);

        // Druhý cyklus: for j <- 0 until 5 if j != 2 do val y = j
        node_AST_t *for_until = for_node->next;
        ASSERT_NE(for_until, nullptr);
        EXPECT_EQ(for_until->type, AST_FOR);
        EXPECT_STREQ(for_until->as.for_stmt.iter_name.data, "j");
        EXPECT_EQ(for_until->as.for_stmt.range_kind, FOR_RANGE_UNTIL);
        EXPECT_EQ(for_until->as.for_stmt.step_expr, nullptr);
        ASSERT_NE(for_until->as.for_stmt.first_guard, nullptr);
        EXPECT_EQ(for_until->as.for_stmt.first_guard->as.bin_op.bool_op, BOP_NE);
    });
}

TEST(AstAssemblyTest, ValMemAndExtKwChainedCalls)
{
    // Sekce 5.4 (VALMEM: .floor, .toInt, .toString, .length) + Sekce 5.9 (EXTKW: .slice(0, 3))
    const std::string code =
        "import ifj26.*\n"
        "extension (s: String)\n"
        "    def slice(from: Int, to: Int): String = substr(s, from, to)\n"
        "@main def main(): Unit =\n"
        "    val res = (a + b).floor.toInt.toString.slice(0, 3).length\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *ext_decl = root->as.program.first_decl;
        ASSERT_NE(ext_decl, nullptr);
        EXPECT_EQ(ext_decl->type, AST_EXTENSION);

        node_AST_t *main_fn = ext_decl->next;
        ASSERT_NE(main_fn, nullptr);
        node_AST_t *stmt  = main_fn->as.fun_decl.body->as.block.first_stmt;
        node_AST_t *m_len = stmt->as.var_decl.init_expr;

        // 1. .length (VALMEM, has_parens = false)
        ASSERT_NE(m_len, nullptr);
        EXPECT_EQ(m_len->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_len->as.member_access.member_name.data, "length");
        EXPECT_FALSE(m_len->as.member_access.has_parens);
        EXPECT_EQ(m_len->as.member_access.first_arg, nullptr);

        // 2. .slice(0, 3) (EXTKW, has_parens = true, 2 argumenty)
        node_AST_t *m_slice = m_len->as.member_access.target;
        ASSERT_NE(m_slice, nullptr);
        EXPECT_EQ(m_slice->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_slice->as.member_access.member_name.data, "slice");
        EXPECT_TRUE(m_slice->as.member_access.has_parens);
        ASSERT_NE(m_slice->as.member_access.first_arg, nullptr);
        EXPECT_EQ(m_slice->as.member_access.first_arg->as.literal.lit.integer_val, 0);
        ASSERT_NE(m_slice->as.member_access.first_arg->next, nullptr);
        EXPECT_EQ(m_slice->as.member_access.first_arg->next->as.literal.lit.integer_val, 3);

        // 3. .toString (VALMEM, has_parens = false)
        node_AST_t *m_str = m_slice->as.member_access.target;
        ASSERT_NE(m_str, nullptr);
        EXPECT_EQ(m_str->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_str->as.member_access.member_name.data, "toString");
        EXPECT_FALSE(m_str->as.member_access.has_parens);

        // 4. .toInt (VALMEM, has_parens = false)
        node_AST_t *m_int = m_str->as.member_access.target;
        ASSERT_NE(m_int, nullptr);
        EXPECT_EQ(m_int->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_int->as.member_access.member_name.data, "toInt");
        EXPECT_FALSE(m_int->as.member_access.has_parens);

        // 5. .floor (VALMEM, has_parens = false)
        node_AST_t *m_floor = m_int->as.member_access.target;
        ASSERT_NE(m_floor, nullptr);
        EXPECT_EQ(m_floor->type, AST_MEMBER_ACCESS);
        EXPECT_STREQ(m_floor->as.member_access.member_name.data, "floor");
        EXPECT_FALSE(m_floor->as.member_access.has_parens);

        // 6. Základ: (a + b)
        node_AST_t *base_add = m_floor->as.member_access.target;
        ASSERT_NE(base_add, nullptr);
        EXPECT_EQ(base_add->type, AST_BIN_OP);
        EXPECT_EQ(base_add->as.bin_op.op, OP_PLUS);
    });
}

TEST(AstAssemblyTest, AlgebDtTypeAliasCaseClassAndMatch)
{
    // Sekce 5.5 (ALGEBDT): case class, type alias sjednocení a match se všemi 4 druhy vzorů a strážemi
    const std::string code =
        "import ifj26.*\n"
        "case class Vec2(x: Int, y: Int)\n"
        "type NumberOrVec = Int | Double | Vec2\n"
        "@main def main(): Unit =\n"
        "    item match\n"
        "        case 0 => 100\n"
        "        case n: Int if n > 0 => n + 1\n"
        "        case Vec2(vx, vy) if vx == vy => vx\n"
        "        case _ => 0\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        // 1. case class Vec2(x: Int, y: Int)
        node_AST_t *cc = root->as.program.first_decl;
        ASSERT_NE(cc, nullptr);
        EXPECT_EQ(cc->type, AST_CASE_CLASS);
        EXPECT_STREQ(cc->as.case_class.name.data, "Vec2");
        ASSERT_NE(cc->as.case_class.first_field, nullptr);
        EXPECT_STREQ(cc->as.case_class.first_field->as.param.name.data, "x");
        ASSERT_NE(cc->as.case_class.first_field->next, nullptr);
        EXPECT_STREQ(cc->as.case_class.first_field->next->as.param.name.data, "y");

        // 2. type NumberOrVec = Int | Double | Vec2
        node_AST_t *ta = cc->next;
        ASSERT_NE(ta, nullptr);
        EXPECT_EQ(ta->type, AST_TYPE_ALIAS);
        EXPECT_STREQ(ta->as.type_alias.alias_name.data, "NumberOrVec");
        semantic_datatype_t *tt = ta->as.type_alias.target_type;
        ASSERT_NE(tt, nullptr);
        EXPECT_TRUE(DT_CONTAINS_DATATYPE(tt->base_type, DT_INT));
        EXPECT_TRUE(DT_CONTAINS_DATATYPE(tt->base_type, DT_DOUBLE));
        EXPECT_EQ(tt->class_types_count, 1u);
        EXPECT_STREQ(class_ids_vector_get_data(&tt->class_types.class_ids, 0), "Vec2");

        // 3. @main match výraz
        node_AST_t *main_fn    = ta->next;
        ASSERT_NE(main_fn, nullptr);
        node_AST_t *match_node = main_fn->as.fun_decl.body->as.block.first_stmt;
        ASSERT_NE(match_node, nullptr);
        EXPECT_EQ(match_node->type, AST_MATCH);
        EXPECT_STREQ(match_node->as.match_stmt.tested_expr->as.ident.name.data, "item");

        // Větev 1: case 0 => 100 (literál)
        node_AST_t *c1 = match_node->as.match_stmt.first_case;
        ASSERT_NE(c1, nullptr);
        EXPECT_EQ(c1->as.case_branch.pat_kind, CASE_PAT_LITERAL);
        EXPECT_EQ(c1->as.case_branch.pat_node->as.literal.lit.integer_val, 0);

        // Větev 2: case n: Int if n > 0 => n + 1 (typový vzor se stráží)
        node_AST_t *c2 = c1->next;
        ASSERT_NE(c2, nullptr);
        EXPECT_EQ(c2->as.case_branch.pat_kind, CASE_PAT_TYPED_VAR);
        EXPECT_STREQ(c2->as.case_branch.ident_name.data, "n");
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(c2->as.case_branch.pat_type->base_type, DT_INT));
        ASSERT_NE(c2->as.case_branch.first_guard, nullptr);
        EXPECT_EQ(c2->as.case_branch.first_guard->type, AST_BIN_OP);

        // Větev 3: case Vec2(vx, vy) if vx == vy => vx (konstruktor datové třídy se stráží)
        node_AST_t *c3 = c2->next;
        ASSERT_NE(c3, nullptr);
        EXPECT_EQ(c3->as.case_branch.pat_kind, CASE_PAT_CONSTRUCT);
        EXPECT_STREQ(c3->as.case_branch.ident_name.data, "Vec2");
        node_AST_t *d1 = c3->as.case_branch.first_destruct_id;
        ASSERT_NE(d1, nullptr);
        EXPECT_STREQ(d1->as.ident.name.data, "vx");
        ASSERT_NE(d1->next, nullptr);
        EXPECT_STREQ(d1->next->as.ident.name.data, "vy");
        ASSERT_NE(c3->as.case_branch.first_guard, nullptr);

        // Větev 4: case _ => 0 (zástupný vzor _)
        node_AST_t *c4 = c3->next;
        ASSERT_NE(c4, nullptr);
        EXPECT_EQ(c4->as.case_branch.pat_kind, CASE_PAT_WILDCARD);
        EXPECT_EQ(c4->next, nullptr);
    });
}

TEST(AstAssemblyTest, InterpolatedStringPartsAndNestedExpressions)
{
    // Sekce 5.6 (INTERPOLATEDS): s"..." s $id, ${výraz} a $$
    const std::string code =
        "import ifj26.*\n"
        "@main def main(): Unit =\n"
        "    val msg = s\"Hello $name, sum is ${a + b} for $$0!\"\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *main_fn = root->as.program.first_decl;
        node_AST_t *stmt    = main_fn->as.fun_decl.body->as.block.first_stmt;
        node_AST_t *ips     = stmt->as.var_decl.init_expr;

        ASSERT_NE(ips, nullptr);
        EXPECT_EQ(ips->type, AST_IPS_STRING);

        node_AST_t *p1 = ips->as.ips_string.first_part;
        ASSERT_NE(p1, nullptr);
        EXPECT_EQ(p1->type, AST_IPS_TEXT_PART);
        EXPECT_STREQ(p1->as.ips_text.text, "Hello ");

        node_AST_t *p2 = p1->next;
        ASSERT_NE(p2, nullptr);
        EXPECT_EQ(p2->type, AST_IDENTIFIER);
        EXPECT_STREQ(p2->as.ident.name.data, "name");

        node_AST_t *p3 = p2->next;
        ASSERT_NE(p3, nullptr);
        EXPECT_EQ(p3->type, AST_IPS_TEXT_PART);
        EXPECT_STREQ(p3->as.ips_text.text, ", sum is ");

        node_AST_t *p4 = p3->next;
        ASSERT_NE(p4, nullptr);
        EXPECT_EQ(p4->type, AST_BIN_OP);
        EXPECT_EQ(p4->as.bin_op.op, OP_PLUS);

        node_AST_t *p5 = p4->next;
        ASSERT_NE(p5, nullptr);
        EXPECT_EQ(p5->type, AST_IPS_TEXT_PART);
        EXPECT_STREQ(p5->as.ips_text.text, " for $0!");
        EXPECT_EQ(p5->next, nullptr);
    });
}

TEST(AstAssemblyTest, ExtKwIndentedAndSingleLineSemicolonExtensions)
{
    // Sekce 5.9 (EXTKW): rozlišení bezparametrické metody (bez závorek) a metody s ()
    const std::string code =
        "import ifj26.*\n"
        "extension (x: Int)\n"
        "    def twice: Int = x * 2\n"
        "    def plus(other: Int): Int = x + other\n"
        "extension (s: String) def first: String = s; def echo(): String = s\n"
        "@main def main(): Unit = ()\n";

    parse_and_inspect_ast(code, [](node_AST_t *root) {
        node_AST_t *ext1 = root->as.program.first_decl;
        ASSERT_NE(ext1, nullptr);
        EXPECT_EQ(ext1->type, AST_EXTENSION);
        EXPECT_STREQ(ext1->as.extension.recv_name.data, "x");
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(ext1->as.extension.recv_type->base_type, DT_INT));

        node_AST_t *m1 = ext1->as.extension.first_method;
        ASSERT_NE(m1, nullptr);
        EXPECT_EQ(m1->type, AST_FUN_DECL);
        EXPECT_STREQ(m1->as.fun_decl.name.data, "twice");
        EXPECT_FALSE(m1->as.fun_decl.has_param_parens);

        node_AST_t *m2 = m1->next;
        ASSERT_NE(m2, nullptr);
        EXPECT_EQ(m2->type, AST_FUN_DECL);
        EXPECT_STREQ(m2->as.fun_decl.name.data, "plus");
        EXPECT_TRUE(m2->as.fun_decl.has_param_parens);
        ASSERT_NE(m2->as.fun_decl.first_param, nullptr);
        EXPECT_STREQ(m2->as.fun_decl.first_param->as.param.name.data, "other");

        node_AST_t *ext2 = ext1->next;
        ASSERT_NE(ext2, nullptr);
        EXPECT_EQ(ext2->type, AST_EXTENSION);
        EXPECT_STREQ(ext2->as.extension.recv_name.data, "s");
        EXPECT_TRUE(DT_ARE_SAME_DATATYPES(ext2->as.extension.recv_type->base_type, DT_STRING));

        node_AST_t *sm1 = ext2->as.extension.first_method;
        ASSERT_NE(sm1, nullptr);
        EXPECT_STREQ(sm1->as.fun_decl.name.data, "first");
        EXPECT_FALSE(sm1->as.fun_decl.has_param_parens);

        node_AST_t *sm2 = sm1->next;
        ASSERT_NE(sm2, nullptr);
        EXPECT_STREQ(sm2->as.fun_decl.name.data, "echo");
        EXPECT_TRUE(sm2->as.fun_decl.has_param_parens);
        EXPECT_EQ(sm2->as.fun_decl.first_param, nullptr);
    });
}