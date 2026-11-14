#include <gtest/gtest.h>

extern "C" {
#include "util.h"
#include "ast.h"

extern dynamic_buffer_t body;
extern dynamic_buffer_t defvars;
bool gen_literal(const literal_t *lit);
bool gen_expr(node_AST_t *n);
}

class CodeGenTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        ASSERT_TRUE(dynamic_buffer_init(&body, 1024));
        ASSERT_TRUE(dynamic_buffer_init(&defvars, 1024));
    }
    void TearDown() override
    {
        dynamic_buffer_free(&body);
        dynamic_buffer_free(&defvars);
    }
};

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

TEST_F(CodeGenTest, Identifier)
{
    char name[] = "x";
    node_AST_t id{};
    id.type          = AST_IDENTIFIER;
    id.as.ident.name = name;

    ASSERT_TRUE(gen_expr(&id));
    EXPECT_STREQ(body.data, "PUSHS LF@x\n");
}