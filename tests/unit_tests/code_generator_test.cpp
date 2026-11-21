#include <gtest/gtest.h>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <initializer_list>
#include <string>
#include <vector>

extern "C" {
#include "util.h"
#include "ast.h"
#include "code_generator.h"

extern dynamic_buffer_t body;
extern dynamic_buffer_t defvars;
extern unsigned current_fn_id;
extern unsigned label_counter;
bool gen_literal(const literal_t *lit);
bool gen_expr(node_AST_t *n);
bool gen_stmt(node_AST_t *n, bool keep_value);
bool gen_block(node_AST_t *block, bool want_value);
bool gen_function(node_AST_t *fn, FILE *out);
const char *declare_var(const char *src_name);
const char *lookup_var(const char *src_name);
void vars_reset(void);
}

class CodeGenTest : public ::testing::Test {
protected:
    std::deque<node_AST_t> nodes_;          // deque: adresy uzlů se nemění
    std::vector<dynamic_buffer_t *> names_; // jména, která se uvolní v TearDown
    semantic_datatype_t int_type_{};
    semantic_datatype_t unit_type_{};

    void SetUp() override
    {
        vars_reset();
        current_fn_id        = 0;
        label_counter        = 0;
        int_type_.base_type  = DT_INT;
        unit_type_.base_type = DT_UNIT;
        ASSERT_TRUE(dynamic_buffer_init(&body, 1024));
        ASSERT_TRUE(dynamic_buffer_init(&defvars, 1024));
    }
    void TearDown() override
    {
        vars_reset();
        for (dynamic_buffer_t *db : names_)
            dynamic_buffer_free(db);
        dynamic_buffer_free(&body);
        dynamic_buffer_free(&defvars);
    }

    // --- pomocné funkce pro stavbu AST ---

    node_AST_t *new_node(ast_node_type_t type)
    {
        nodes_.emplace_back(); // vynulovaný uzel
        node_AST_t *n = &nodes_.back();
        n->type       = type;
        return n;
    }

    void set_name(dynamic_buffer_t *db, const char *text)
    {
        ASSERT_TRUE(dynamic_buffer_init(db, 16));
        names_.push_back(db);
        ASSERT_TRUE(dynamic_buffer_concat(db, text));
    }

    node_AST_t *int_lit(int value)
    {
        node_AST_t *n                 = new_node(AST_LITERAL);
        n->semantic_type              = &int_type_;
        n->as.literal.lit.lit_type    = LT_INT;
        n->as.literal.lit.integer_val = value;
        return n;
    }

    node_AST_t *ident(const char *name)
    {
        node_AST_t *n = new_node(AST_IDENTIFIER);
        set_name(&n->as.ident.name, name);
        return n;
    }

    node_AST_t *plus(node_AST_t *l, node_AST_t *r)
    {
        node_AST_t *n         = new_node(AST_BIN_OP);
        n->as.bin_op.op_type  = TT_OPERATOR;
        n->as.bin_op.op       = OP_PLUS;
        n->as.bin_op.left     = l;
        n->as.bin_op.right    = r;
        return n;
    }

    node_AST_t *var_decl(const char *name, node_AST_t *init)
    {
        node_AST_t *n            = new_node(AST_VAR_DECL);
        n->as.var_decl.kind      = VAR_KIND_VAL;
        n->as.var_decl.init_expr = init;
        set_name(&n->as.var_decl.name, name);
        return n;
    }

    node_AST_t *assign(const char *name, node_AST_t *expr)
    {
        node_AST_t *n     = new_node(AST_ASSIGN);
        n->as.assign.expr = expr;
        set_name(&n->as.assign.target_name, name);
        return n;
    }

    node_AST_t *ret(node_AST_t *expr)
    {
        node_AST_t *n          = new_node(AST_RETURN);
        n->as._return.expression = expr;
        return n;
    }

    node_AST_t *param(const char *name)
    {
        node_AST_t *n = new_node(AST_PARAM);
        set_name(&n->as.param.name, name);
        return n;
    }

    node_AST_t *fun(const char *name, std::initializer_list<node_AST_t *> params, node_AST_t *fbody,
                    bool returns_unit)
    {
        node_AST_t *n = new_node(AST_FUN_DECL);
        set_name(&n->as.fun_decl.name, name);
        node_AST_t **link = &n->as.fun_decl.first_param;
        for (node_AST_t *p : params)
        {
            *link = p;
            link  = &p->next;
        }
        n->as.fun_decl.ret_type = returns_unit ? &unit_type_ : &int_type_;
        n->as.fun_decl.body     = fbody;
        return n;
    }

    // blok z příkazů propojených přes ->next
    node_AST_t *block(std::initializer_list<node_AST_t *> stmts)
    {
        node_AST_t *b      = new_node(AST_BLOCK);
        node_AST_t **link  = &b->as.block.first_stmt;
        for (node_AST_t *s : stmts)
        {
            *link = s;
            link  = &s->next;
        }
        return b;
    }

    // spustí gen_function a vrátí, co zapsala na výstup
    std::string run_function(node_AST_t *fn, bool *ok)
    {
        char *buf   = nullptr;
        size_t size = 0;
        FILE *out   = open_memstream(&buf, &size);
        *ok         = gen_function(fn, out);
        fclose(out);
        std::string result = buf ? buf : "";
        free(buf);
        return result;
    }

    // propojí uzly přes ->next a vrátí první
    node_AST_t *chain(std::initializer_list<node_AST_t *> items)
    {
        node_AST_t *first = nullptr;
        node_AST_t **link = &first;
        for (node_AST_t *item : items)
        {
            *link = item;
            link  = &item->next;
        }
        return first;
    }

    node_AST_t *bool_lit(bool value)
    {
        node_AST_t *n              = new_node(AST_LITERAL);
        n->as.literal.lit.lit_type = LT_BOOL;
        n->as.literal.lit.bool_val = value;
        return n;
    }

    node_AST_t *unit_lit()
    {
        node_AST_t *n              = new_node(AST_LITERAL);
        n->semantic_type           = &unit_type_;
        n->as.literal.lit.lit_type = LT_UNIT;
        return n;
    }

    node_AST_t *str_lit(const char *text)
    {
        node_AST_t *n                 = new_node(AST_LITERAL);
        n->as.literal.lit.lit_type    = LT_STRING;
        n->as.literal.lit.string_val  = const_cast<char *>(text); // generátor jen čte
        return n;
    }

    node_AST_t *arith(operator_t op, node_AST_t *l, node_AST_t *r)
    {
        node_AST_t *n   = plus(l, r);
        n->as.bin_op.op = op;
        return n;
    }

    node_AST_t *compare(bool_operator_t op, node_AST_t *l, node_AST_t *r)
    {
        node_AST_t *n        = new_node(AST_BIN_OP);
        n->as.bin_op.op_type = TT_BOOL_OPERATOR;
        n->as.bin_op.bool_op = op;
        n->as.bin_op.left    = l;
        n->as.bin_op.right   = r;
        return n;
    }

    node_AST_t *call(const char *name, std::initializer_list<node_AST_t *> args)
    {
        node_AST_t *n = new_node(AST_FUNC_CALL);
        set_name(&n->as.func_call.func_name, name);
        n->as.func_call.first_arg = chain(args);
        return n;
    }

    node_AST_t *make_while(node_AST_t *cond, node_AST_t *loop_body)
    {
        node_AST_t *n         = new_node(AST_WHILE);
        n->as.while_stmt.cond = cond;
        n->as.while_stmt.body = loop_body;
        return n;
    }

    node_AST_t *make_if(node_AST_t *cond, node_AST_t *then_body, node_AST_t *else_body)
    {
        node_AST_t *n           = new_node(AST_IF);
        n->as.if_stmt.cond      = cond;
        n->as.if_stmt.then_body = then_body;
        n->as.if_stmt.else_body = else_body;
        return n;
    }

    node_AST_t *program(std::initializer_list<node_AST_t *> decls)
    {
        node_AST_t *n            = new_node(AST_PROGRAM);
        n->as.program.first_decl = chain(decls);
        return n;
    }

    // spustí generate_code a vrátí, co zapsala na výstup
    std::string run_program(node_AST_t *prog, bool *ok)
    {
        // generate_code si buffery inicializuje sama, ty z fixture proto nejdřív uvolníme
        dynamic_buffer_free(&body);
        dynamic_buffer_free(&defvars);

        char *buf   = nullptr;
        size_t size = 0;
        FILE *out   = open_memstream(&buf, &size);
        *ok         = generate_code(prog, out);
        fclose(out);
        std::string result = buf ? buf : "";
        free(buf);
        return result;
    }
};

/* ------------------------- literály ------------------------- */

TEST_F(CodeGenTest, IntLiteral)
{
    literal_t lit{};
    lit.lit_type    = LT_INT;
    lit.integer_val = 5;

    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS int@5\n");
}

TEST_F(CodeGenTest, BoolLiterals)
{
    literal_t lit{};
    lit.lit_type = LT_BOOL;

    lit.bool_val = true;
    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS bool@true\n");

    dynamic_buffer_reset(&body);
    lit.bool_val = false;
    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS bool@false\n");
}

TEST_F(CodeGenTest, UnitLiteral)
{
    literal_t lit{};
    lit.lit_type = LT_UNIT;

    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS nil@nil\n");
}

TEST_F(CodeGenTest, DoubleLiteral)
{
    literal_t lit{};
    lit.lit_type   = LT_DOUBLE;
    lit.double_val = 1.5;

    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS float@0x1.8p+0\n"); // formát %a (glibc)
}

TEST_F(CodeGenTest, StringEscapes)
{
    char text[] = "a b#\\"; // a, mezera, b, #, zpětné lomítko
    literal_t lit{};
    lit.lit_type   = LT_STRING;
    lit.string_val = text;

    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS string@a\\032b\\035\\092\n");
}

TEST_F(CodeGenTest, EmptyString)
{
    char text[] = "";
    literal_t lit{};
    lit.lit_type   = LT_STRING;
    lit.string_val = text;

    ASSERT_TRUE(gen_literal(&lit));
    EXPECT_STREQ(body.data, "PUSHS string@\n");
}

/* ------------------------- binární operátory ------------------------- */

static node_AST_t int_node(int value, semantic_datatype_t *type)
{
    node_AST_t n{};
    n.type                       = AST_LITERAL;
    n.semantic_type              = type;
    n.as.literal.lit.lit_type    = LT_INT;
    n.as.literal.lit.integer_val = value;
    return n;
}

TEST_F(CodeGenTest, AddInts)
{
    semantic_datatype_t t{};
    t.base_type = DT_INT;

    node_AST_t l = int_node(2, &t);
    node_AST_t r = int_node(3, &t);

    node_AST_t add{};
    add.type                = AST_BIN_OP;
    add.as.bin_op.op_type   = TT_OPERATOR;
    add.as.bin_op.op        = OP_PLUS;
    add.as.bin_op.left      = &l;
    add.as.bin_op.right     = &r;

    ASSERT_TRUE(gen_expr(&add));
    EXPECT_STREQ(body.data, "PUSHS int@2\nPUSHS int@3\nADDS\n");
}

TEST_F(CodeGenTest, IntegerDivisionUsesIdivs)
{
    semantic_datatype_t t{};
    t.base_type = DT_INT;
    node_AST_t l = int_node(7, &t);
    node_AST_t r = int_node(2, &t);

    node_AST_t div{};
    div.type              = AST_BIN_OP;
    div.as.bin_op.op_type = TT_OPERATOR;
    div.as.bin_op.op      = OP_DIV;
    div.as.bin_op.left    = &l;
    div.as.bin_op.right   = &r;

    ASSERT_TRUE(gen_expr(&div));
    EXPECT_STREQ(body.data, "PUSHS int@7\nPUSHS int@2\nIDIVS\n");
}

TEST_F(CodeGenTest, LessOrEqualIsNotGreater)
{
    semantic_datatype_t t{};
    t.base_type = DT_INT;
    node_AST_t l = int_node(1, &t);
    node_AST_t r = int_node(2, &t);

    node_AST_t cmp{};
    cmp.type                = AST_BIN_OP;
    cmp.as.bin_op.op_type   = TT_BOOL_OPERATOR;
    cmp.as.bin_op.bool_op   = BOP_LTE;
    cmp.as.bin_op.left      = &l;
    cmp.as.bin_op.right     = &r;

    ASSERT_TRUE(gen_expr(&cmp));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPUSHS int@2\nGTS\nNOTS\n");
}

/* ------------------------- registr proměnných a identifikátory ------------------------- */

TEST_F(CodeGenTest, IdentifierUsesDeclaredName)
{
    const char *name = declare_var("x");
    ASSERT_NE(name, nullptr);
    EXPECT_STREQ(name, "LF@x$1");
    EXPECT_STREQ(defvars.data, "DEFVAR LF@x$1\n");

    ASSERT_TRUE(gen_expr(ident("x")));
    EXPECT_STREQ(body.data, "PUSHS LF@x$1\n");
}

TEST_F(CodeGenTest, UndeclaredIdentifierFails)
{
    EXPECT_FALSE(gen_expr(ident("y")));
}

/* ------------------------- příkazy ------------------------- */

TEST_F(CodeGenTest, VarDeclWithoutKeepingValue)
{
    ASSERT_TRUE(gen_stmt(var_decl("x", int_lit(1)), false));
    EXPECT_STREQ(defvars.data, "DEFVAR LF@x$1\n");
    EXPECT_STREQ(body.data, "PUSHS int@1\nPOPS LF@x$1\n");
}

TEST_F(CodeGenTest, VarDeclKeepingValueYieldsNil)
{
    ASSERT_TRUE(gen_stmt(var_decl("x", int_lit(1)), true));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPOPS LF@x$1\nPUSHS nil@nil\n");
}

TEST_F(CodeGenTest, SameNameDeclaredTwiceGetsDifferentNames)
{
    ASSERT_TRUE(gen_stmt(var_decl("x", int_lit(1)), false));
    ASSERT_TRUE(gen_stmt(var_decl("x", int_lit(2)), false));
    EXPECT_STREQ(defvars.data, "DEFVAR LF@x$1\nDEFVAR LF@x$2\n");
    EXPECT_STREQ(lookup_var("x"), "LF@x$2"); // nejvnitřnější deklarace
}

TEST_F(CodeGenTest, InitializerSeesOuterVariable)
{
    ASSERT_NE(declare_var("x"), nullptr); // x$1
    ASSERT_TRUE(gen_stmt(var_decl("x", plus(ident("x"), int_lit(1))), false));
    EXPECT_STREQ(body.data, "PUSHS LF@x$1\nPUSHS int@1\nADDS\nPOPS LF@x$2\n");
}

TEST_F(CodeGenTest, InitializerCannotSeeItsOwnVariable)
{
    EXPECT_FALSE(gen_stmt(var_decl("x", plus(ident("x"), int_lit(1))), false));
    EXPECT_EQ(lookup_var("x"), nullptr); // proměnná se nezavedla
}

TEST_F(CodeGenTest, Assignment)
{
    ASSERT_NE(declare_var("x"), nullptr);
    ASSERT_TRUE(gen_stmt(assign("x", int_lit(5)), false));
    EXPECT_STREQ(body.data, "PUSHS int@5\nPOPS LF@x$1\n");
}

TEST_F(CodeGenTest, AssignmentToUndeclaredVariableFails)
{
    EXPECT_FALSE(gen_stmt(assign("x", int_lit(5)), false));
}

TEST_F(CodeGenTest, ExpressionStatementDiscardsValue)
{
    ASSERT_NE(declare_var("x"), nullptr);
    ASSERT_TRUE(gen_stmt(ident("x"), false));
    EXPECT_STREQ(body.data, "PUSHS LF@x$1\nPOPS GF@%discard\n");
}

TEST_F(CodeGenTest, ExpressionStatementKeepsValue)
{
    ASSERT_NE(declare_var("x"), nullptr);
    ASSERT_TRUE(gen_stmt(ident("x"), true));
    EXPECT_STREQ(body.data, "PUSHS LF@x$1\n");
}

TEST_F(CodeGenTest, ReturnWithValueJumpsToFunctionEnd)
{
    current_fn_id = 3;
    ASSERT_TRUE(gen_stmt(ret(int_lit(5)), false));
    EXPECT_STREQ(body.data, "PUSHS int@5\nJUMP ret$3\n");
}

TEST_F(CodeGenTest, BareReturnReturnsNil)
{
    current_fn_id = 3;
    ASSERT_TRUE(gen_stmt(ret(nullptr), false));
    EXPECT_STREQ(body.data, "PUSHS nil@nil\nJUMP ret$3\n");
}

/* ------------------------- bloky ------------------------- */

TEST_F(CodeGenTest, BlockEndingWithExpressionKeepsValue)
{
    // val x = 1; val y = x + 2; y
    node_AST_t *b = block({var_decl("x", int_lit(1)),
                           var_decl("y", plus(ident("x"), int_lit(2))),
                           ident("y")});

    ASSERT_TRUE(gen_block(b, true));
    EXPECT_STREQ(defvars.data, "DEFVAR LF@x$1\nDEFVAR LF@y$2\n");
    EXPECT_STREQ(body.data,
                 "PUSHS int@1\nPOPS LF@x$1\n"
                 "PUSHS LF@x$1\nPUSHS int@2\nADDS\nPOPS LF@y$2\n"
                 "PUSHS LF@y$2\n");
}

TEST_F(CodeGenTest, BlockWithUnwantedValueDiscardsIt)
{
    node_AST_t *b = block({var_decl("x", int_lit(1)), ident("x")});

    ASSERT_TRUE(gen_block(b, false));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPOPS LF@x$1\nPUSHS LF@x$1\nPOPS GF@%discard\n");
}

TEST_F(CodeGenTest, BlockEndingWithDeclarationYieldsNilOnlyWhenWanted)
{
    ASSERT_TRUE(gen_block(block({var_decl("x", int_lit(1))}), true));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPOPS LF@x$1\nPUSHS nil@nil\n");

    dynamic_buffer_reset(&body);
    vars_reset();
    ASSERT_TRUE(gen_block(block({var_decl("x", int_lit(1))}), false));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPOPS LF@x$1\n");
}

TEST_F(CodeGenTest, VariablesEndWithTheirBlock)
{
    ASSERT_TRUE(gen_block(block({var_decl("x", int_lit(1))}), false));
    EXPECT_EQ(lookup_var("x"), nullptr);
}

TEST_F(CodeGenTest, InnerBlockShadowsAndOuterVariableReturns)
{
    ASSERT_NE(declare_var("x"), nullptr); // x$1
    ASSERT_TRUE(gen_block(block({var_decl("x", int_lit(2))}), false)); // x$2 jen uvnitř
    EXPECT_STREQ(lookup_var("x"), "LF@x$1");
    EXPECT_STREQ(defvars.data, "DEFVAR LF@x$1\nDEFVAR LF@x$2\n");
}

TEST_F(CodeGenTest, FailingBlockStillEndsItsScope)
{
    node_AST_t *b = block({var_decl("x", int_lit(1)), ident("nope")});

    EXPECT_FALSE(gen_block(b, false));
    EXPECT_EQ(lookup_var("x"), nullptr);
}

TEST_F(CodeGenTest, EmptyBlock)
{
    node_AST_t *b = block({});

    ASSERT_TRUE(gen_block(b, true));
    EXPECT_STREQ(body.data, "PUSHS nil@nil\n");

    dynamic_buffer_reset(&body);
    ASSERT_TRUE(gen_block(b, false));
    EXPECT_STREQ(body.data, "");
}

TEST_F(CodeGenTest, InvalidBlockArgumentsFail)
{
    EXPECT_FALSE(gen_block(nullptr, true));
    EXPECT_FALSE(gen_block(int_lit(1), true)); // není AST_BLOCK
}

/* ------------------------- funkce ------------------------- */

TEST_F(CodeGenTest, FunctionPopsParametersInReverseOrder)
{
    // def f(a: Int, b: Int): Int = a + b
    node_AST_t *f = fun("f", {param("a"), param("b")}, block({plus(ident("a"), ident("b"))}), false);

    bool ok = false;
    std::string out = run_function(f, &ok);

    ASSERT_TRUE(ok);
    EXPECT_EQ(out,
              "LABEL fn$f\nCREATEFRAME\nPUSHFRAME\n"
              "DEFVAR LF@a$1\nDEFVAR LF@b$2\n"
              "POPS LF@b$2\nPOPS LF@a$1\n"
              "PUSHS LF@a$1\nPUSHS LF@b$2\nADDS\n"
              "LABEL ret$1\nPOPFRAME\nRETURN\n");
}

TEST_F(CodeGenTest, UnitFunctionDiscardsValueAndReturnsNil)
{
    // def g(): Unit = { val x = 1 }
    node_AST_t *g = fun("g", {}, block({var_decl("x", int_lit(1))}), true);

    bool ok = false;
    std::string out = run_function(g, &ok);

    ASSERT_TRUE(ok);
    EXPECT_EQ(out,
              "LABEL fn$g\nCREATEFRAME\nPUSHFRAME\n"
              "DEFVAR LF@x$1\n"
              "PUSHS int@1\nPOPS LF@x$1\nPUSHS nil@nil\n"
              "LABEL ret$1\nPOPS GF@%discard\nPUSHS nil@nil\nPOPFRAME\nRETURN\n");
}

TEST_F(CodeGenTest, FunctionWithoutBodyFails)
{
    node_AST_t *f = fun("f", {}, nullptr, false);

    bool ok = true;
    run_function(f, &ok);
    EXPECT_FALSE(ok);
}

/* ------------------------- print a volání funkcí ------------------------- */

TEST_F(CodeGenTest, PrintInt)
{
    ASSERT_TRUE(gen_expr(call("print", {int_lit(5)})));
    EXPECT_STREQ(body.data, "PUSHS int@5\nPOPS GF@%tmp1\nWRITE GF@%tmp1\nPUSHS nil@nil\n");
}

TEST_F(CodeGenTest, PrintUnitWritesParentheses)
{
    ASSERT_TRUE(gen_expr(call("print", {unit_lit()})));
    EXPECT_STREQ(body.data, "PUSHS nil@nil\nPOPS GF@%discard\nWRITE string@()\nPUSHS nil@nil\n");
}

TEST_F(CodeGenTest, PrintWithoutArgumentFails)
{
    EXPECT_FALSE(gen_expr(call("print", {})));
}

TEST_F(CodeGenTest, CallPushesArgumentsLeftToRight)
{
    ASSERT_TRUE(gen_expr(call("f", {int_lit(1), int_lit(2)})));
    EXPECT_STREQ(body.data, "PUSHS int@1\nPUSHS int@2\nCALL fn$f\n");
}

TEST_F(CodeGenTest, CallWithoutArguments)
{
    ASSERT_TRUE(gen_expr(call("f", {})));
    EXPECT_STREQ(body.data, "CALL fn$f\n");
}

TEST_F(CodeGenTest, NestedCall)
{
    ASSERT_TRUE(gen_expr(call("f", {call("g", {int_lit(1)})})));
    EXPECT_STREQ(body.data, "PUSHS int@1\nCALL fn$g\nCALL fn$f\n");
}

TEST_F(CodeGenTest, CallStatementDiscardsResult)
{
    ASSERT_TRUE(gen_stmt(call("f", {}), false));
    EXPECT_STREQ(body.data, "CALL fn$f\nPOPS GF@%discard\n");
}

/* ------------------------- while ------------------------- */

TEST_F(CodeGenTest, WhileLoop)
{
    ASSERT_NE(declare_var("x"), nullptr); // LF@x$1
    // while x < 3 do x = x + 1
    node_AST_t *loop = make_while(compare(BOP_LT, ident("x"), int_lit(3)),
                                  block({assign("x", plus(ident("x"), int_lit(1)))}));

    ASSERT_TRUE(gen_stmt(loop, false));
    EXPECT_STREQ(body.data,
                 "LABEL while$1$start\n"
                 "PUSHS LF@x$1\nPUSHS int@3\nLTS\n"
                 "PUSHS bool@false\nJUMPIFEQS while$1$end\n"
                 "PUSHS LF@x$1\nPUSHS int@1\nADDS\nPOPS LF@x$1\n"
                 "JUMP while$1$start\n"
                 "LABEL while$1$end\n");
}

TEST_F(CodeGenTest, WhileYieldsNilWhenValueWanted)
{
    node_AST_t *loop = make_while(bool_lit(false), block({int_lit(1)}));

    ASSERT_TRUE(gen_stmt(loop, true));
    std::string out = body.data;
    EXPECT_EQ(out.substr(out.size() - 14), "PUSHS nil@nil\n");
}

TEST_F(CodeGenTest, TwoLoopsGetDifferentLabels)
{
    ASSERT_TRUE(gen_stmt(make_while(bool_lit(false), block({int_lit(1)})), false));
    ASSERT_TRUE(gen_stmt(make_while(bool_lit(false), block({int_lit(1)})), false));

    std::string out = body.data;
    EXPECT_NE(out.find("LABEL while$1$end"), std::string::npos);
    EXPECT_NE(out.find("LABEL while$2$end"), std::string::npos);
}

TEST_F(CodeGenTest, NestedLoopsUseDistinctLabels)
{
    node_AST_t *inner = make_while(bool_lit(false), block({int_lit(1)}));
    node_AST_t *outer = make_while(bool_lit(false), block({inner}));

    ASSERT_TRUE(gen_stmt(outer, false));
    std::string out = body.data;
    EXPECT_NE(out.find("LABEL while$1$start"), std::string::npos); // vnější
    EXPECT_NE(out.find("LABEL while$2$start"), std::string::npos); // vnitřní
}

/* ------------------------- if ------------------------- */

TEST_F(CodeGenTest, IfElseStatement)
{
    ASSERT_NE(declare_var("x"), nullptr); // LF@x$1
    node_AST_t *cond = make_if(compare(BOP_LT, ident("x"), int_lit(3)),
                               block({assign("x", int_lit(1))}),
                               block({assign("x", int_lit(2))}));

    ASSERT_TRUE(gen_stmt(cond, false));
    EXPECT_STREQ(body.data,
                 "PUSHS LF@x$1\nPUSHS int@3\nLTS\n"
                 "PUSHS bool@false\nJUMPIFEQS if$1$else\n"
                 "PUSHS int@1\nPOPS LF@x$1\n"
                 "JUMP if$1$end\n"
                 "LABEL if$1$else\n"
                 "PUSHS int@2\nPOPS LF@x$1\n"
                 "LABEL if$1$end\n");
}

TEST_F(CodeGenTest, IfAsExpressionLeavesOneValue)
{
    node_AST_t *expr = make_if(bool_lit(true), block({int_lit(1)}), block({int_lit(2)}));

    ASSERT_TRUE(gen_expr(expr));
    EXPECT_STREQ(body.data,
                 "PUSHS bool@true\nPUSHS bool@false\nJUMPIFEQS if$1$else\n"
                 "PUSHS int@1\n"
                 "JUMP if$1$end\n"
                 "LABEL if$1$else\n"
                 "PUSHS int@2\n"
                 "LABEL if$1$end\n");
}

TEST_F(CodeGenTest, IfWithoutElseYieldsNilWhenValueWanted)
{
    node_AST_t *cond = make_if(bool_lit(true), block({int_lit(1)}), nullptr);

    ASSERT_TRUE(gen_stmt(cond, true));
    EXPECT_STREQ(body.data,
                 "PUSHS bool@true\nPUSHS bool@false\nJUMPIFEQS if$1$else\n"
                 "PUSHS int@1\n"
                 "JUMP if$1$end\n"
                 "LABEL if$1$else\n"
                 "PUSHS nil@nil\n"
                 "LABEL if$1$end\n");
}

TEST_F(CodeGenTest, IfWithoutElseAndWithoutValueHasEmptyElse)
{
    node_AST_t *cond = make_if(bool_lit(true), block({int_lit(1)}), nullptr);

    ASSERT_TRUE(gen_stmt(cond, false));
    EXPECT_STREQ(body.data,
                 "PUSHS bool@true\nPUSHS bool@false\nJUMPIFEQS if$1$else\n"
                 "PUSHS int@1\nPOPS GF@%discard\n"
                 "JUMP if$1$end\n"
                 "LABEL if$1$else\n"
                 "LABEL if$1$end\n");
}

/* ------------------------- celé programy ------------------------- */

TEST_F(CodeGenTest, HelloProgram)
{
    // @main def main(): Unit = print("ahoj")
    node_AST_t *main_fn = fun("main", {}, block({call("print", {str_lit("ahoj")})}), true);
    main_fn->as.fun_decl.is_main = true;

    bool ok         = false;
    std::string out = run_program(program({main_fn}), &ok);

    const std::string expected = ".IFJcode26\nDEFVAR GF@%tmp1\nDEFVAR GF@%tmp2\nDEFVAR GF@%tmp3\nDEFVAR GF@%tmp4\nDEFVAR GF@%tmp5\nDEFVAR GF@%discard\n"
                                 "CALL fn$main\nPOPS GF@%discard\nEXIT int@0\n"
                                 "LABEL fn$main\nCREATEFRAME\nPUSHFRAME\n"
                                 "PUSHS string@ahoj\nPOPS GF@%tmp1\nWRITE GF@%tmp1\nPUSHS nil@nil\n"
                                 "LABEL ret$1\nPOPS GF@%discard\nPUSHS nil@nil\nPOPFRAME\nRETURN\n";

    ASSERT_TRUE(ok);
    EXPECT_EQ(out.substr(0, expected.size()), expected);
    EXPECT_NE(out.find("LABEL fn$readInt\n"), std::string::npos); // vestavěné jsou na konci
}

TEST_F(CodeGenTest, ProgramWithoutMainFails)
{
    node_AST_t *f = fun("f", {}, block({int_lit(1)}), false);

    bool ok         = true;
    std::string out = run_program(program({f}), &ok);

    EXPECT_FALSE(ok);
    EXPECT_EQ(out, "");
}

TEST_F(CodeGenTest, FactorialProgram)
{
    // def factorial(n: Int): Int =
    //   var result = 1
    //   var i = n
    //   while i > 1 do
    //     result = result * i
    //     i = i - 1
    //   result
    //
    // @main def main(): Unit = print(factorial(5))
    node_AST_t *factorial = fun(
        "factorial", {param("n")},
        block({var_decl("result", int_lit(1)),
               var_decl("i", ident("n")),
               make_while(compare(BOP_GT, ident("i"), int_lit(1)),
                          block({assign("result", arith(OP_MUL, ident("result"), ident("i"))),
                                 assign("i", arith(OP_MINUS, ident("i"), int_lit(1)))})),
               ident("result")}),
        false);

    node_AST_t *main_fn = fun("main", {}, block({call("print", {call("factorial", {int_lit(5)})})}), true);
    main_fn->as.fun_decl.is_main = true;

    bool ok         = false;
    std::string out = run_program(program({factorial, main_fn}), &ok);

    const std::string expected = ".IFJcode26\nDEFVAR GF@%tmp1\nDEFVAR GF@%tmp2\nDEFVAR GF@%tmp3\nDEFVAR GF@%tmp4\nDEFVAR GF@%tmp5\nDEFVAR GF@%discard\n"
                                 "CALL fn$main\nPOPS GF@%discard\nEXIT int@0\n"

                                 "LABEL fn$factorial\nCREATEFRAME\nPUSHFRAME\n"
                                 "DEFVAR LF@n$1\nDEFVAR LF@result$2\nDEFVAR LF@i$3\n"
                                 "POPS LF@n$1\n"
                                 "PUSHS int@1\nPOPS LF@result$2\n"
                                 "PUSHS LF@n$1\nPOPS LF@i$3\n"
                                 "LABEL while$2$start\n"
                                 "PUSHS LF@i$3\nPUSHS int@1\nGTS\n"
                                 "PUSHS bool@false\nJUMPIFEQS while$2$end\n"
                                 "PUSHS LF@result$2\nPUSHS LF@i$3\nMULS\nPOPS LF@result$2\n"
                                 "PUSHS LF@i$3\nPUSHS int@1\nSUBS\nPOPS LF@i$3\n"
                                 "JUMP while$2$start\n"
                                 "LABEL while$2$end\n"
                                 "PUSHS LF@result$2\n"
                                 "LABEL ret$1\nPOPFRAME\nRETURN\n"

                                 "LABEL fn$main\nCREATEFRAME\nPUSHFRAME\n"
                                 "PUSHS int@5\nCALL fn$factorial\nPOPS GF@%tmp1\nWRITE GF@%tmp1\nPUSHS nil@nil\n"
                                 "LABEL ret$3\nPOPS GF@%discard\nPUSHS nil@nil\nPOPFRAME\nRETURN\n";

    EXPECT_EQ(out.substr(0, expected.size()), expected);
    EXPECT_NE(out.find("LABEL fn$readInt\n"), std::string::npos); // vestavěné jsou na konci
}

TEST_F(CodeGenTest, ProgramContainsBuiltinLabels)
{
    node_AST_t *main_fn = fun("main", {}, block({int_lit(1)}), true);
    main_fn->as.fun_decl.is_main = true;

    bool ok         = false;
    std::string out = run_program(program({main_fn}), &ok);

    ASSERT_TRUE(ok);
    for (const char *label : {"fn$readInt", "fn$readDouble", "fn$readLine", "fn$ord", "fn$subStr"})
        EXPECT_NE(out.find(std::string("LABEL ") + label + "\n"), std::string::npos) << label;
}