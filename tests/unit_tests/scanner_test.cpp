#include <gtest/gtest.h>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
#include "error.h"
#include "scanner.h"
#include "tokens.h"
}

TEST(scan_report_macros, doing_something)
{
    scan_report_t reps[] = {
        REPORT_EMPTY,
        REPORT_EMPTY | REPORT_OK,
        REPORT_EMPTY | REPORT_OK | REPORT_NEWLINE_READ,
        REPORT_EMPTY | REPORT_OK | REPORT_NEWLINE_READ | REPORT_SEMICOLON_READ,
        REPORT_EMPTY | REPORT_NEWLINE_READ | REPORT_ALLOC_FAIL | REPORT_SEMICOLON_READ
    };

    for (size_t i = 0; i < sizeof(reps) / sizeof(reps[0]); i++)
    {
        for (size_t j = i + 1; j < sizeof(reps) / sizeof(reps[0]); j++)
        {
            EXPECT_NE(reps[i], reps[j]);
        }
    }
}

TEST(scan_report_macros, axioms)
{
    scan_report_t rep = REPORT_OK | REPORT_ALLOC_FAIL | REPORT_NEWLINE_READ | REPORT_SEMICOLON_READ;
    EXPECT_TRUE(rep == 0xf);
    scan_report_t rep1 = REPORT_OK;
    EXPECT_FALSE(rep == rep1);
    EXPECT_TRUE((rep | rep1) == rep);
}

TEST(scan_report_macros, report_is_ok)
{
    scan_report_t rep = REPORT_OK;
    EXPECT_TRUE(REPORT_IS_OK(rep));
    rep |= REPORT_NEWLINE_READ;
    EXPECT_TRUE(REPORT_IS_OK(rep));
    rep |= REPORT_SEMICOLON_READ;
    EXPECT_TRUE(REPORT_IS_OK(rep));

    rep = REPORT_EMPTY;
    EXPECT_FALSE(REPORT_IS_OK(rep));
    rep |= REPORT_NEWLINE_READ;
    EXPECT_FALSE(REPORT_IS_OK(rep));
    rep |= REPORT_SEMICOLON_READ;
    EXPECT_FALSE(REPORT_IS_OK(rep));
    rep |= REPORT_ALLOC_FAIL;
    EXPECT_FALSE(REPORT_IS_OK(rep));
}

TEST(scan_report_macros, report_contains_flag)
{
    scan_report_t reps[] = {
        REPORT_OK,
        REPORT_NEWLINE_READ,
        REPORT_SEMICOLON_READ,
        REPORT_ALLOC_FAIL
    };

    scan_report_t rep = REPORT_EMPTY;

    for (size_t i = 0; i < sizeof(reps) / sizeof(reps[0]); i++)
    {
        rep |= reps[i];
        for (size_t j = 0; j < sizeof(reps) / sizeof(reps[0]); j++)
        {
            if (j <= i)
                EXPECT_TRUE(REPORT_CONTAINS_FLAG(rep, reps[j]));
            else
                EXPECT_FALSE(REPORT_CONTAINS_FLAG(rep, reps[j]));
        }
    }
}

TEST(scan_report_macros, report_remove_flag)
{
    scan_report_t rep = REPORT_OK | REPORT_NEWLINE_READ | REPORT_SEMICOLON_READ;
    EXPECT_FALSE(REPORT_CONTAINS_FLAG(REPORT_REMOVE_FLAG(rep, REPORT_NEWLINE_READ), REPORT_NEWLINE_READ));
    rep = REPORT_REMOVE_FLAG(rep, REPORT_SEMICOLON_READ);
    EXPECT_TRUE(REPORT_IS_OK(rep));
    EXPECT_TRUE(REPORT_CONTAINS_FLAG(rep, REPORT_OK));
    EXPECT_TRUE(REPORT_CONTAINS_FLAG(rep, REPORT_NEWLINE_READ));
    EXPECT_FALSE(REPORT_CONTAINS_FLAG(rep, REPORT_SEMICOLON_READ));
    EXPECT_FALSE(REPORT_CONTAINS_FLAG(rep, REPORT_SEMICOLON_READ));
    EXPECT_FALSE(REPORT_IS_OK(REPORT_REMOVE_FLAG(rep, REPORT_OK)));
}

TEST(scan_options_macros, doing_something)
{
    scan_options_t opts[] = {
        OPT_NEWLINE_REQUIRED,
        OPT_NEWLINE_ALLOWED,
        OPT_NEWLINE_FORBIDDEN,
        OPT_SEMICOLON_FORBIDDEN,
        OPT_SEMICOLON_ALLOWED,
        OPT_EITHER_REQUIRED,
        OPT_ALL_ALLOWED,
        OPT_NEWLINE_FORBIDDEN | OPT_SEMICOLON_ALLOWED,
        OPT_ALL_FORBIDDEN
    };

    for (size_t i = 0; i < sizeof(opts) / sizeof(opts[0]); i++)
    {
        for (size_t j = i + 1; j < sizeof(opts) / sizeof(opts[0]); j++)
        {
            EXPECT_NE(opts[i], opts[j]);
        }
    }
}

TEST(scan_options_macros, axioms)
{
    EXPECT_EQ(OPT_ALL_ALLOWED, OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_ALLOWED);
    EXPECT_EQ(OPT_ALL_FORBIDDEN, OPT_NEWLINE_FORBIDDEN | OPT_SEMICOLON_FORBIDDEN);
}

TEST(scan_options_macros, required)
{
    scan_options_t opt = OPT_NEWLINE_REQUIRED;
    EXPECT_TRUE(OPTIONS_NEWLINE_IS_REQUIRED(opt));
    opt |= OPT_SEMICOLON_ALLOWED;
    EXPECT_TRUE(OPTIONS_NEWLINE_IS_REQUIRED(opt));
    opt = OPTIONS_REMOVE_FLAG(opt, OPT_NEWLINE_REQUIRED);
    EXPECT_FALSE(OPTIONS_NEWLINE_IS_REQUIRED(opt));
    EXPECT_FALSE(OPTIONS_NEWLINE_IS_REQUIRED(opt | OPT_EITHER_REQUIRED | OPT_NEWLINE_ALLOWED));
}

TEST(scan_options_macros, options_contains_flag)
{
    scan_options_t opts[] = {
        OPT_NEWLINE_ALLOWED,
        OPT_NEWLINE_FORBIDDEN,
        OPT_NEWLINE_REQUIRED,
        OPT_SEMICOLON_ALLOWED,
        OPT_SEMICOLON_FORBIDDEN,
        OPT_EITHER_REQUIRED
    };

    scan_options_t opt = 0;

    for (size_t i = 0; i < sizeof(opts) / sizeof(opts[0]); i++)
    {
        opt |= opts[i];
        for (size_t j = 0; j < sizeof(opts) / sizeof(opts[0]); j++)
        {
            if (j <= i)
                EXPECT_TRUE(REPORT_CONTAINS_FLAG(opt, opts[j]));
            else
                EXPECT_FALSE(REPORT_CONTAINS_FLAG(opt, opts[j]));
        }
    }

    EXPECT_TRUE(OPTIONS_EITHER_IS_REQUIRED(opt));
    EXPECT_TRUE(OPTIONS_CONTAINS_FLAG(opt, OPT_ALL_ALLOWED));
    EXPECT_TRUE(OPTIONS_CONTAINS_FLAG(opt, OPT_ALL_FORBIDDEN));
}


/*
AI (LLM) usage:
    All of the following tests were generated using Google's Gemini.
    I provided it with specific scenarios to test.
    I then edited them manually as needed.
*/

/* ========================================================================== */
/*                        TEST FIXTURE AND HELPER FUNCTIONS                   */
/* ========================================================================== */

class ScannerFixture : public ::testing::Test
{
protected:
    void SetUp() override
    {
        scanner_end();
    }

    void TearDown() override
    {
        scanner_end();
    }
};

struct TokenScanResult
{
    std::vector<token_t> tokens;
    scan_report_t last_report = REPORT_EMPTY;
    bool had_lexical_error = false;
    bool had_report_error = false;
};

static TokenScanResult scan_all(const std::string &code, scan_options_t options = OPT_ALL_ALLOWED)
{
    TokenScanResult result;
    FILE *stream = fmemopen(const_cast<char *>(code.data()), code.size(), "r");
    if (!stream)
    {
        result.had_report_error = true;
        return result;
    }

    if (!scanner_start(stream))
    {
        fclose(stream);
        result.had_report_error = true;
        return result;
    }

    while (true)
    {
        token_t tok;
        memset(&tok, 0, sizeof(tok));
        scan_report_t rep = get_token(&tok, options);
        result.last_report = rep;

        if (REPORT_CONTAINS_FLAG(rep, REPORT_LEXICAL_ERROR))
        {
            result.had_lexical_error = true;
            token_destructor(&tok);
            break;
        }

        if (!REPORT_IS_OK(rep))
        {
            result.had_report_error = true;
            token_destructor(&tok);
            break;
        }

        result.tokens.push_back(tok);
        if (tok.type == TT_EOF)
        {
            break;
        }
    }

    scanner_end();
    fclose(stream);
    return result;
}

static void free_scan_result(TokenScanResult &res)
{
    for (auto &tok : res.tokens)
    {
        token_destructor(&tok);
    }
    res.tokens.clear();
}

static void expect_lexical_error(const std::string &code, scan_options_t options = OPT_ALL_ALLOWED)
{
    FILE *stream = fmemopen(const_cast<char *>(code.data()), code.size(), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    bool error_encountered = false;
    while (true)
    {
        token_t tok;
        memset(&tok, 0, sizeof(tok));
        scan_report_t rep = get_token(&tok, options);
        if (REPORT_CONTAINS_FLAG(rep, REPORT_LEXICAL_ERROR) || !REPORT_IS_OK(rep))
        {
            error_encountered = true;
            token_destructor(&tok);
            break;
        }
        if (tok.type == TT_EOF)
        {
            token_destructor(&tok);
            break;
        }
        token_destructor(&tok);
    }

    scanner_end();
    fclose(stream);
    EXPECT_TRUE(error_encountered) << "Expected lexical error for code: " << code;
}

/* ========================================================================== */
/*                          IDENTIFIERS AND KEYWORDS                          */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_ID_01_BasicIdentifiers)
{
    TokenScanResult res = scan_all("x abc fooBar myVar123");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_FALSE(res.had_report_error);
    ASSERT_EQ(res.tokens.size(), 5u); // 4 identifiers + TT_EOF

    EXPECT_EQ(res.tokens[0].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[0].value.identifier.data, "x");

    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "abc");

    EXPECT_EQ(res.tokens[2].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[2].value.identifier.data, "fooBar");

    EXPECT_EQ(res.tokens[3].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[3].value.identifier.data, "myVar123");

    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_02_UnderscoreIdentifiers)
{
    TokenScanResult res = scan_all("_init __hidden a_b_c_1");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_EQ(res.tokens[0].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[0].value.identifier.data, "_init");

    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "__hidden");

    EXPECT_EQ(res.tokens[2].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[2].value.identifier.data, "a_b_c_1");

    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_03_PrefixS)
{
    TokenScanResult res = scan_all("s sum stringVar s1");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    for (size_t i = 0; i < 4; i++)
    {
        EXPECT_EQ(res.tokens[i].type, TT_IDENTIFIER);
    }
    EXPECT_STREQ(res.tokens[0].value.identifier.data, "s");
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "sum");
    EXPECT_STREQ(res.tokens[2].value.identifier.data, "stringVar");
    EXPECT_STREQ(res.tokens[3].value.identifier.data, "s1");

    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_04_StandaloneUnderscore)
{
    TokenScanResult res = scan_all("_");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_EQ(res.tokens[0].type, TT_UNDERSCORE);
    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_05_BaseKeywords)
{
    TokenScanResult res = scan_all("def do Double else if import Int return String then Unit val var while");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 15u);

    keyword_t expected_keywords[] = {
        K_DEF, K_DO, K_DOUBLE, K_ELSE, K_IF, K_IMPORT, K_INT, K_RETURN,
        K_STRING, K_THEN, K_UNIT, K_VAL, K_VAR, K_WHILE
    };

    for (size_t i = 0; i < 14; i++)
    {
        EXPECT_EQ(res.tokens[i].type, TT_KEYWORD) << "Mismatch at index " << i;
        EXPECT_EQ(res.tokens[i].value.keyword, expected_keywords[i]) << "Keyword mismatch at index " << i;
    }

    EXPECT_EQ(res.tokens[14].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_06_ExtensionKeywords)
{
    TokenScanResult res = scan_all("Boolean case class extension for match type");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 8u);

    keyword_t expected_ext_keywords[] = {
        K_BOOLEAN, K_CASE, K_CLASS, K_EXTENSION, K_FOR, K_MATCH, K_TYPE
    };

    for (size_t i = 0; i < 7; i++)
    {
        EXPECT_EQ(res.tokens[i].type, TT_KEYWORD) << "Mismatch at index " << i;
        EXPECT_EQ(res.tokens[i].value.keyword, expected_ext_keywords[i]);
    }

    EXPECT_EQ(res.tokens[7].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_07_CaseSensitivity)
{
    TokenScanResult res = scan_all("Int int Double double Def def");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 7u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[0].value.keyword, K_INT);

    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "int");

    EXPECT_EQ(res.tokens[2].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[2].value.keyword, K_DOUBLE);

    EXPECT_EQ(res.tokens[3].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[3].value.identifier.data, "double");

    EXPECT_EQ(res.tokens[4].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[4].value.identifier.data, "Def");

    EXPECT_EQ(res.tokens[5].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[5].value.keyword, K_DEF);

    EXPECT_EQ(res.tokens[6].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_ID_08_InvalidCharacters)
{
    expect_lexical_error("foo$bar");
    expect_lexical_error("abc#");
    expect_lexical_error("var?");
}

/* ========================================================================== */
/*                       WHOLE NUMBER LITERALS - INT                          */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_INT_01_BasicIntegers)
{
    TokenScanResult res = scan_all("0 42 123456789");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_INT);
    EXPECT_EQ(res.tokens[0].value.literal.integer_val, 0);

    EXPECT_EQ(res.tokens[1].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[1].value.literal.lit_type, LT_INT);
    EXPECT_EQ(res.tokens[1].value.literal.integer_val, 42);

    EXPECT_EQ(res.tokens[2].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[2].value.literal.lit_type, LT_INT);
    EXPECT_EQ(res.tokens[2].value.literal.integer_val, 123456789);

    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_INT_02_IntegersWithUnderscores)
{
    TokenScanResult res = scan_all("1_000_000 1_2_3 4_______2 1__0");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].value.literal.integer_val, 1000000);
    EXPECT_EQ(res.tokens[1].value.literal.integer_val, 123);
    EXPECT_EQ(res.tokens[2].value.literal.integer_val, 42);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 10);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_INT_03_NegativeIntegerUnaryMinus)
{
    TokenScanResult res = scan_all("-42");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 3u);

    EXPECT_EQ(res.tokens[0].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[0].value.op, OP_MINUS);

    EXPECT_EQ(res.tokens[1].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[1].value.literal.lit_type, LT_INT);
    EXPECT_EQ(res.tokens[1].value.literal.integer_val, 42);

    EXPECT_EQ(res.tokens[2].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_INT_04_LeadingZerosError)
{
    expect_lexical_error("01");
    expect_lexical_error("007");
    expect_lexical_error("00");
}

TEST_F(ScannerFixture, TC_INT_05_InvalidUnderscoresError)
{
    expect_lexical_error("123_");
    expect_lexical_error("0_1");
}

TEST_F(ScannerFixture, TC_INT_06_InvalidSuffixAndBasesError)
{
    expect_lexical_error("123L");
    expect_lexical_error("0x1F");
    expect_lexical_error("0b101");
}

/* ========================================================================== */
/*                     FLOATING POINT LITERALS - DOUBLE                       */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_DBL_01_BasicDoubles)
{
    TokenScanResult res = scan_all("0.0 1.25 123.456 .5");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_DOUBLE);
    EXPECT_DOUBLE_EQ(res.tokens[0].value.literal.double_val, 0.0);

    EXPECT_EQ(res.tokens[1].value.literal.lit_type, LT_DOUBLE);
    EXPECT_DOUBLE_EQ(res.tokens[1].value.literal.double_val, 1.25);

    EXPECT_EQ(res.tokens[2].value.literal.lit_type, LT_DOUBLE);
    EXPECT_DOUBLE_EQ(res.tokens[2].value.literal.double_val, 123.456);

    EXPECT_EQ(res.tokens[3].value.literal.lit_type, LT_DOUBLE);
    EXPECT_DOUBLE_EQ(res.tokens[3].value.literal.double_val, 0.5);

    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_DBL_02_DoublesWithExponent)
{
    TokenScanResult res = scan_all("1e5 1.5e-3 0.1E+2 10E2");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_DOUBLE_EQ(res.tokens[0].value.literal.double_val, 100000.0);
    EXPECT_DOUBLE_EQ(res.tokens[1].value.literal.double_val, 0.0015);
    EXPECT_DOUBLE_EQ(res.tokens[2].value.literal.double_val, 10.0);
    EXPECT_DOUBLE_EQ(res.tokens[3].value.literal.double_val, 1000.0);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_DBL_03_DoubleSuffixD)
{
    TokenScanResult res = scan_all("1.0d 2.5D 1e3d");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_DOUBLE_EQ(res.tokens[0].value.literal.double_val, 1.0);
    EXPECT_DOUBLE_EQ(res.tokens[1].value.literal.double_val, 2.5);
    EXPECT_DOUBLE_EQ(res.tokens[2].value.literal.double_val, 1000.0);
    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_DBL_04_DoublesWithUnderscores)
{
    TokenScanResult res = scan_all("1_000.500_2 1_2e3 1.2__3");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_DOUBLE_EQ(res.tokens[0].value.literal.double_val, 1000.5002);
    EXPECT_DOUBLE_EQ(res.tokens[1].value.literal.double_val, 12000.0);
    EXPECT_DOUBLE_EQ(res.tokens[2].value.literal.double_val, 1.23);
    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_DBL_05_LeadingZerosInDouble)
{
    TokenScanResult res = scan_all("01.5 00.25 1.005 0.0001 1e05 1.5e-02 2.0E+003");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 8u);

    EXPECT_DOUBLE_EQ(res.tokens[0].value.literal.double_val, 1.5);
    EXPECT_DOUBLE_EQ(res.tokens[1].value.literal.double_val, 0.25);
    EXPECT_DOUBLE_EQ(res.tokens[2].value.literal.double_val, 1.005);
    EXPECT_DOUBLE_EQ(res.tokens[3].value.literal.double_val, 0.0001);
    EXPECT_DOUBLE_EQ(res.tokens[4].value.literal.double_val, 100000.0);
    EXPECT_DOUBLE_EQ(res.tokens[5].value.literal.double_val, 0.015);
    EXPECT_DOUBLE_EQ(res.tokens[6].value.literal.double_val, 2000.0);
    EXPECT_EQ(res.tokens[7].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_DBL_06_MissingDecimalPartError)
{
    expect_lexical_error("1.0_");
    expect_lexical_error(".5_");
}

TEST_F(ScannerFixture, TC_DBL_07_InvalidExponentError)
{
    expect_lexical_error("1e");
    expect_lexical_error("1.5E+");
    expect_lexical_error("2e-");
}

TEST_F(ScannerFixture, TC_DBL_08_InvalidFloatSuffixError)
{
    expect_lexical_error("1.5f");
    expect_lexical_error("2.0F");
}

/* ========================================================================== */
/*                               STRING LITERALS                              */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_STR_01_BasicStrings)
{
    TokenScanResult res = scan_all("\"\" \"hello\" \"Hello, IFJ26!\"");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_STRING);
    EXPECT_STREQ(res.tokens[0].value.literal.string_val, "");

    EXPECT_EQ(res.tokens[1].value.literal.lit_type, LT_STRING);
    EXPECT_STREQ(res.tokens[1].value.literal.string_val, "hello");

    EXPECT_EQ(res.tokens[2].value.literal.lit_type, LT_STRING);
    EXPECT_STREQ(res.tokens[2].value.literal.string_val, "Hello, IFJ26!");

    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_STR_02_ValidEscapeSequences)
{
    TokenScanResult res = scan_all("\"A\\\\B\\\"C\\nD\\rE\\tF\"");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_STRING);
    EXPECT_STREQ(res.tokens[0].value.literal.string_val, "A\\B\"C\nD\rE\tF");

    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_STR_03_ActualNewlineError)
{
    expect_lexical_error("\"hello\nworld\"");
}

TEST_F(ScannerFixture, TC_STR_04_UnclosedStringError)
{
    expect_lexical_error("\"unclosed string");
}

TEST_F(ScannerFixture, TC_STR_05_InvalidEscapeSequenceError)
{
    expect_lexical_error("\"\\a\"");
    expect_lexical_error("\"\\0\"");
    expect_lexical_error("\"\\x41\"");
    expect_lexical_error("\"\\u0041\"");
}

/* ========================================================================== */
/*                           MULTILINE STRING LITERALS                        */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_MSTR_01_BasicMultilineString)
{
    const std::string code = "\"\"\"line1\nline2\nline3\"\"\"";
    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_STRING);
    EXPECT_STREQ(res.tokens[0].value.literal.string_val, "line1\nline2\nline3");

    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_MSTR_02_VerbatimEscapesInMultiline)
{
    const std::string code = "\"\"\"text\\nwith\\tescapes\"\"\"";
    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_STREQ(res.tokens[0].value.literal.string_val, "text\\nwith\\tescapes");
    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_MSTR_03_QuotesInsideMultiline)
{
    const std::string code = "\"\"\"A \"single\" and \"\"double\"\" quote\"\"\"";
    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_STREQ(res.tokens[0].value.literal.string_val, "A \"single\" and \"\"double\"\" quote");
    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_MSTR_04_UnclosedMultilineError)
{
    expect_lexical_error("\"\"\"unclosed multiline");
}

/* ========================================================================== */
/*                        BRACKETS AND UNIT LITERAL                           */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_UNIT_01_EmptyBracketsUnit)
{
    TokenScanResult res = scan_all("()");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 3u);

    EXPECT_EQ(res.tokens[0].type, TT_BRACKET_OPEN);
    EXPECT_EQ(res.tokens[1].type, TT_BRACKET_CLOSE);
    EXPECT_EQ(res.tokens[2].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_UNIT_02_BracketsWithWhitespace)
{
    TokenScanResult res = scan_all("( )");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 3u);

    EXPECT_EQ(res.tokens[0].type, TT_BRACKET_OPEN);
    EXPECT_EQ(res.tokens[1].type, TT_BRACKET_CLOSE);
    EXPECT_EQ(res.tokens[2].type, TT_EOF);
    free_scan_result(res);
}

/* ========================================================================== */
/*                                COMMENTS                                    */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_COM_01_LineComment)
{
    TokenScanResult res = scan_all("val a = 5 // some comment\nval b = 6");
    ASSERT_FALSE(res.had_lexical_error);
    // val, a, =, 5, val, b, =, 6, TT_EOF
    ASSERT_EQ(res.tokens.size(), 9u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[0].value.keyword, K_VAL);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 5);

    EXPECT_EQ(res.tokens[4].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[4].value.keyword, K_VAL);
    EXPECT_EQ(res.tokens[7].value.literal.integer_val, 6);

    EXPECT_EQ(res.tokens[8].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_COM_02_BlockCommentNoNewlineAsSpace)
{
    TokenScanResult res = scan_all("val /* comment */ x = 5");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "x");
    EXPECT_EQ(res.tokens[2].type, TT_ASSIGNMENT);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 5);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_COM_03_NestedBlockComments)
{
    TokenScanResult res = scan_all("/* outer /* inner */ still comment */ val x = 1");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_EQ(res.tokens[2].type, TT_ASSIGNMENT);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 1);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_COM_04_MultilineBlockCommentWithNewline)
{
    TokenScanResult res = scan_all("/* line1\nline2 */\nval x = 5");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_EQ(res.tokens[2].type, TT_ASSIGNMENT);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 5);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_COM_05_TokenFollowingMultilineBlockCommentError)
{
    expect_lexical_error("/* line1\nline2 */ val x = 5\n");
}

TEST_F(ScannerFixture, TC_COM_06_UnclosedBlockCommentError)
{
    expect_lexical_error("/* unclosed comment");
}

/* ========================================================================== */
/*                    INDENTATION ADN BLOCK STRUCTURE                         */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_IND_01_BlockIndentDedent)
{
    const std::string code =
        "def f(): Unit =\n"
        "    val x = 1\n"
        "val y = 2\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);

    // Expected tokens:
    // def, f, (, ), :, Unit, =, TT_INDENT, val, x, =, 1, TT_DEDENT, val, y, =, 2, TT_EOF
    ASSERT_EQ(res.tokens.size(), 18u);

    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[0].value.keyword, K_DEF);
    EXPECT_EQ(res.tokens[7].type, TT_INDENT);
    EXPECT_EQ(res.tokens[8].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[8].value.keyword, K_VAL);
    EXPECT_EQ(res.tokens[12].type, TT_DEDENT);
    EXPECT_EQ(res.tokens[13].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[17].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IND_02_MultipleDedent)
{
    const std::string code =
        "def f(): Unit =\n"
        "    val a = 1\n"
        "        val b = 2\n"
        "            val c = 3\n"
        "val d = 4\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);

    size_t indents = 0;
    size_t dedents = 0;
    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_INDENT) indents++;
        if (tok.type == TT_DEDENT) dedents++;
    }

    EXPECT_EQ(indents, 3u);
    EXPECT_EQ(dedents, 3u);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IND_03_DedentAtEOF)
{
    const std::string code =
        "def f(): Unit =\n"
        "    val a = 1\n"
        "        val b = 2";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);

    size_t indents = 0;
    size_t dedents = 0;
    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_INDENT) indents++;
        if (tok.type == TT_DEDENT) dedents++;
    }

    EXPECT_EQ(indents, 2u);
    EXPECT_EQ(dedents, 2u);
    EXPECT_EQ(res.tokens.back().type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IND_04_BlankLinesPreserveIndent)
{
    const std::string code =
        "def f(): Unit =\n"
        "    val a = 1\n"
        "\n"
        "    // comment\n"
        "        \n"
        "    val b = 2\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);

    size_t indents = 0;
    size_t dedents = 0;
    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_INDENT) indents++;
        if (tok.type == TT_DEDENT) dedents++;
    }

    EXPECT_EQ(indents, 1u);
    EXPECT_EQ(dedents, 1u);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IND_05_TabIndentationError)
{
    expect_lexical_error("def f(): Unit =\n\tval x = 1\n");
}

TEST_F(ScannerFixture, TC_IND_06_InconsistentDedentError)
{
    // Level 4, then 8, then 2 (does not match 4 or 0)
    const std::string code =
        "def f(): Unit =\n"
        "    val a = 1\n"
        "        val b = 2\n"
        "  val c = 3\n";
    expect_lexical_error(code);
}

TEST_F(ScannerFixture, TC_IND_07_ParenthesesIndentation)
{
    const std::string code =
        "val x = foo(\n"
        "    a,\n"
        "    b\n"
        "    )\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);

    // Parentheses do not trigger indentation
    for (const auto &tok : res.tokens)
    {
        EXPECT_NE(tok.type, TT_INDENT);
        EXPECT_NE(tok.type, TT_DEDENT);
    }
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IND_08_InvalidParenthesesIndentationError)
{
    // Continuation line inside parentheses must be indented more than line starting with val (0 spaces)
    const std::string code =
        "val x = foo(\n"
        "a\n"
        ")\n";
    expect_lexical_error(code);
}

/* ========================================================================== */
/*                        SCAN OPTIONS AND REPORT FLAGS                       */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_OPT_01_NewlineRequiredValid)
{
    FILE *stream = fmemopen(const_cast<char *>("\nval x = 1"), strlen("\nval x = 1"), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    token_t tok;
    memset(&tok, 0, sizeof(tok));
    scan_report_t rep = get_token(&tok, OPT_NEWLINE_REQUIRED | OPT_SEMICOLON_ALLOWED);

    EXPECT_TRUE(REPORT_IS_OK(rep));
    EXPECT_TRUE(REPORT_CONTAINS_FLAG(rep, REPORT_NEWLINE_READ));
    EXPECT_EQ(tok.type, TT_KEYWORD);
    EXPECT_EQ(tok.value.keyword, K_VAL);

    token_destructor(&tok);
    scanner_end();
    fclose(stream);
}

TEST_F(ScannerFixture, TC_OPT_02_NewlineRequiredMissingError)
{
    FILE *stream = fmemopen(const_cast<char *>("val x = 1"), strlen("val x = 1"), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    token_t tok;
    memset(&tok, 0, sizeof(tok));
    scan_report_t rep = get_token(&tok, OPT_NEWLINE_REQUIRED | OPT_SEMICOLON_ALLOWED);

    EXPECT_FALSE(REPORT_IS_OK(rep));

    token_destructor(&tok);
    scanner_end();
    fclose(stream);
}

TEST_F(ScannerFixture, TC_OPT_03_NewlineForbiddenError)
{
    FILE *stream = fmemopen(const_cast<char *>("\nval x = 1"), strlen("\nval x = 1"), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    token_t tok;
    memset(&tok, 0, sizeof(tok));
    scan_report_t rep = get_token(&tok, OPT_NEWLINE_FORBIDDEN | OPT_SEMICOLON_ALLOWED);

    EXPECT_FALSE(REPORT_IS_OK(rep));

    token_destructor(&tok);
    scanner_end();
    fclose(stream);
}

TEST_F(ScannerFixture, TC_OPT_04_SemicolonAllowed)
{
    FILE *stream = fmemopen(const_cast<char *>("val a = 1; val b = 2"), strlen("val a = 1; val b = 2"), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    token_t tok;
    // Read: val, a, =, 1
    for (int i = 0; i < 4; i++)
    {
        memset(&tok, 0, sizeof(tok));
        scan_report_t rep = get_token(&tok, OPT_ALL_ALLOWED);
        EXPECT_TRUE(REPORT_IS_OK(rep));
        token_destructor(&tok);
    }

    // Next token is 'val' preceded by ';'
    memset(&tok, 0, sizeof(tok));
    scan_report_t rep = get_token(&tok, OPT_SEMICOLON_ALLOWED | OPT_NEWLINE_ALLOWED);
    EXPECT_TRUE(REPORT_IS_OK(rep));
    EXPECT_TRUE(REPORT_CONTAINS_FLAG(rep, REPORT_SEMICOLON_READ));
    EXPECT_EQ(tok.type, TT_KEYWORD);
    EXPECT_EQ(tok.value.keyword, K_VAL);
    token_destructor(&tok);

    scanner_end();
    fclose(stream);
}

TEST_F(ScannerFixture, TC_OPT_05_SemicolonForbiddenError)
{
    FILE *stream = fmemopen(const_cast<char *>("val a = 1; val b = 2"), strlen("val a = 1; val b = 2"), "r");
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(scanner_start(stream));

    token_t tok;
    for (int i = 0; i < 4; i++)
    {
        memset(&tok, 0, sizeof(tok));
        get_token(&tok, OPT_ALL_ALLOWED);
        token_destructor(&tok);
    }

    // Try reading next with semicolon forbidden
    memset(&tok, 0, sizeof(tok));
    scan_report_t rep = get_token(&tok, OPT_SEMICOLON_FORBIDDEN | OPT_NEWLINE_ALLOWED);
    EXPECT_FALSE(REPORT_IS_OK(rep));
    token_destructor(&tok);

    scanner_end();
    fclose(stream);
}

/* ========================================================================== */
/*               PUNCTUATION AND OPERATORS AND SPECIAL TOKENS                 */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_OP_01_ArithmeticOperators)
{
    TokenScanResult res = scan_all("+ - * /");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[0].value.op, OP_PLUS);

    EXPECT_EQ(res.tokens[1].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[1].value.op, OP_MINUS);

    EXPECT_EQ(res.tokens[2].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[2].value.op, OP_MUL);

    EXPECT_EQ(res.tokens[3].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[3].value.op, OP_DIV);

    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_OP_02_RelationalOperators)
{
    TokenScanResult res = scan_all("== != < <= > >=");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 7u);

    EXPECT_EQ(res.tokens[0].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[0].value.bool_op, BOP_EQ);

    EXPECT_EQ(res.tokens[1].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[1].value.bool_op, BOP_NE);

    EXPECT_EQ(res.tokens[2].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[2].value.bool_op, BOP_LT);

    EXPECT_EQ(res.tokens[3].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[3].value.bool_op, BOP_LTE);

    EXPECT_EQ(res.tokens[4].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[4].value.bool_op, BOP_GT);

    EXPECT_EQ(res.tokens[5].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[5].value.bool_op, BOP_GTE);

    EXPECT_EQ(res.tokens[6].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_OP_03_PunctuationAndAssignment)
{
    TokenScanResult res = scan_all("= , : .");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 5u);

    EXPECT_EQ(res.tokens[0].type, TT_ASSIGNMENT);
    EXPECT_EQ(res.tokens[1].type, TT_COMMA);
    EXPECT_EQ(res.tokens[2].type, TT_COLON);
    EXPECT_EQ(res.tokens[3].type, TT_MEMBER_DOT);
    EXPECT_EQ(res.tokens[4].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_OP_04_AtMainAnnotation)
{
    TokenScanResult res = scan_all("@main");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 2u);

    EXPECT_EQ(res.tokens[0].type, TT_AT_MAIN);
    EXPECT_EQ(res.tokens[1].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_OP_05_InvalidAtSignError)
{
    expect_lexical_error("@ main");
    expect_lexical_error("@foo");
    expect_lexical_error("@");
}

TEST_F(ScannerFixture, TC_OP_06_ExtensionOperators)
{
    TokenScanResult res = scan_all("! && || <- => |");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 8u);

    EXPECT_EQ(res.tokens[0].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[0].value.bool_op, BOP_NOT);

    EXPECT_EQ(res.tokens[1].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[1].value.bool_op, BOP_AND);

    EXPECT_EQ(res.tokens[2].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[2].value.bool_op, BOP_OR);

    EXPECT_EQ(res.tokens[3].type, TT_BOOL_OPERATOR);
    EXPECT_EQ(res.tokens[3].value.bool_op, BOP_LT);
    EXPECT_EQ(res.tokens[4].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[4].value.op, OP_MINUS);
    EXPECT_EQ(res.tokens[5].type, TT_CASE_ARROW);
    EXPECT_EQ(res.tokens[6].type, TT_UNION_BAR);

    EXPECT_EQ(res.tokens[7].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_OP_07_BooleanLiterals)
{
    TokenScanResult res = scan_all("true false");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 3u);

    EXPECT_EQ(res.tokens[0].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[0].value.literal.lit_type, LT_BOOL);
    EXPECT_TRUE(res.tokens[0].value.literal.bool_val);

    EXPECT_EQ(res.tokens[1].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[1].value.literal.lit_type, LT_BOOL);
    EXPECT_FALSE(res.tokens[1].value.literal.bool_val);

    EXPECT_EQ(res.tokens[2].type, TT_EOF);
    free_scan_result(res);
}

/* ========================================================================== */
/*                           INTERPOLATED STRINGS                             */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_IPS_01_SimpleInterpolation)
{
    TokenScanResult res = scan_all("s\"Hello $name!\"");
    ASSERT_FALSE(res.had_lexical_error);

    // Expected sequence:
    // TT_IPS_START
    // TT_IPS_STRING_LITERAL ("Hello ")
    // TT_IPS_IDENTIFIER ("name")
    // TT_IPS_STRING_LITERAL ("!")
    // TT_IPS_END
    // TT_EOF
    ASSERT_EQ(res.tokens.size(), 6u);

    EXPECT_EQ(res.tokens[0].type, TT_IPS_START);

    EXPECT_EQ(res.tokens[1].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[1].value.interps_str_lit, "Hello ");

    EXPECT_EQ(res.tokens[2].type, TT_IPS_IDENTIFIER);
    EXPECT_STREQ(res.tokens[2].value.identifier.data, "name");

    EXPECT_EQ(res.tokens[3].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[3].value.interps_str_lit, "!");

    EXPECT_EQ(res.tokens[4].type, TT_IPS_END);
    EXPECT_EQ(res.tokens[5].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IPS_02_CompoundExpressionInterpolation)
{
    TokenScanResult res = scan_all("s\"1 + 2 = ${1 + 2}\"");
    ASSERT_FALSE(res.had_lexical_error);

    // Expected sequence:
    // TT_IPS_START
    // TT_IPS_STRING_LITERAL ("1 + 2 = ")
    // TT_IPS_EXPRESSION_START
    // TT_LITERAL (1)
    // OP_PLUS
    // TT_LITERAL (2)
    // TT_IPS_EXPRESSION_END
    // TT_IPS_STRING_LITERAL ("")
    // TT_IPS_END
    // TT_EOF
    ASSERT_EQ(res.tokens.size(), 10u);

    EXPECT_EQ(res.tokens[0].type, TT_IPS_START);
    EXPECT_EQ(res.tokens[1].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[1].value.interps_str_lit, "1 + 2 = ");

    EXPECT_EQ(res.tokens[2].type, TT_IPS_EXPRESSION_START);
    EXPECT_EQ(res.tokens[3].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[3].value.literal.integer_val, 1);

    EXPECT_EQ(res.tokens[4].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[4].value.op, OP_PLUS);

    EXPECT_EQ(res.tokens[5].type, TT_LITERAL);
    EXPECT_EQ(res.tokens[5].value.literal.integer_val, 2);

    EXPECT_EQ(res.tokens[6].type, TT_IPS_EXPRESSION_END);
    EXPECT_EQ(res.tokens[7].type, TT_IPS_STRING_LITERAL);
    EXPECT_EQ(res.tokens[8].type, TT_IPS_END);
    EXPECT_EQ(res.tokens[9].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IPS_03_EscapedDollar)
{
    TokenScanResult res = scan_all("s\"Price: $$100\"");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 4u);

    EXPECT_EQ(res.tokens[0].type, TT_IPS_START);
    EXPECT_EQ(res.tokens[1].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[1].value.interps_str_lit, "Price: $100");
    EXPECT_EQ(res.tokens[2].type, TT_IPS_END);
    EXPECT_EQ(res.tokens[3].type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_IPS_04_MultilineInterpolatedString)
{
    TokenScanResult res = scan_all("s\"\"\"start $val end\"\"\"");
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_EQ(res.tokens.size(), 6u);

    EXPECT_EQ(res.tokens[0].type, TT_IPS_START);
    EXPECT_EQ(res.tokens[1].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[1].value.interps_str_lit, "start ");

    EXPECT_EQ(res.tokens[2].type, TT_IPS_IDENTIFIER);
    EXPECT_STREQ(res.tokens[2].value.identifier.data, "val");

    EXPECT_EQ(res.tokens[3].type, TT_IPS_STRING_LITERAL);
    EXPECT_STREQ(res.tokens[3].value.interps_str_lit, " end");

    EXPECT_EQ(res.tokens[4].type, TT_IPS_END);
    EXPECT_EQ(res.tokens[5].type, TT_EOF);
    free_scan_result(res);
}

/* ========================================================================== */
/*                       COMPLETE AND COMPLEX PROGRAMS                        */
/* ========================================================================== */

TEST_F(ScannerFixture, TC_PROG_01_FactorialWhileAndMain)
{
    const std::string code =
        "import ifj26.*\n"
        "def factorial(n: Int): Int =\n"
        "    var result = 1\n"
        "    var i: Int = n // uvedeni typu je nepovinne\n"
        "    while i > 1 do\n"
        "        result = result * i\n"
        "        i = i - 1\n"
        "    result // posledni vyraz\n"
        "\n"
        "@main def runFoo(): Unit =\n"
        "    val n = readInt()\n"
        "    val result = factorial(n)\n"
        "    print(result)\n"
        "    print(\"\\n\")\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_FALSE(res.had_report_error);
    ASSERT_FALSE(res.tokens.empty());

    // Verify presence of prologue: import, ifj26, ., *
    EXPECT_EQ(res.tokens[0].type, TT_KEYWORD);
    EXPECT_EQ(res.tokens[0].value.keyword, K_IMPORT);
    EXPECT_EQ(res.tokens[1].type, TT_IDENTIFIER);
    EXPECT_STREQ(res.tokens[1].value.identifier.data, "ifj26");
    EXPECT_EQ(res.tokens[2].type, TT_MEMBER_DOT);
    EXPECT_EQ(res.tokens[3].type, TT_OPERATOR);
    EXPECT_EQ(res.tokens[3].value.op, OP_MUL);

    // Verify indentation was generated
    bool has_indent = false;
    bool has_dedent = false;
    bool has_main = false;

    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_INDENT) has_indent = true;
        if (tok.type == TT_DEDENT) has_dedent = true;
        if (tok.type == TT_AT_MAIN) has_main = true;
    }

    EXPECT_TRUE(has_indent);
    EXPECT_TRUE(has_dedent);
    EXPECT_TRUE(has_main);
    EXPECT_EQ(res.tokens.back().type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_PROG_02_NestedIfElseAndComments)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "/* Hlavni modul pro vypocet slevy\n"
        "   /* Vnoreny komentar */\n"
        "   konec komentare */\n"
        "def computeDiscount(price: Double, isVip: Boolean): Double =\n"
        "    val baseRate = 0.05\n"
        "    val discount: Double = if isVip then\n"
        "        val vipBonus = 0.10_000\n"
        "        /* inline komentar */ price * (baseRate + vipBonus)\n"
        "    else\n"
        "        val standardBonus = 0.0\n"
        "        price * baseRate\n"
        "    discount\n"
        "\n"
        "@main def main(): Unit =\n"
        "    val finalPrice = computeDiscount(1_250.50d, true)\n"
        "    print(finalPrice)\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_FALSE(res.had_report_error);

    bool found_true = false;
    bool found_vip_bonus = false;
    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_LITERAL && tok.value.literal.lit_type == LT_BOOL && tok.value.literal.bool_val)
        {
            found_true = true;
        }
        if (tok.type == TT_LITERAL && tok.value.literal.lit_type == LT_DOUBLE &&
            std::abs(tok.value.literal.double_val - 0.10) < 0.0001)
        {
            found_vip_bonus = true;
        }
    }

    EXPECT_TRUE(found_true);
    EXPECT_TRUE(found_vip_bonus);
    EXPECT_EQ(res.tokens.back().type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_PROG_03_MultilineParenthesesAndTrailingComma)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "def complexCalc(a: Int, b: Int, c: Int): Int =\n"
        "    val res = (\n"
        "        a +\n"
        "        b *\n"
        "        c\n"
        "        )\n"
        "    val formatted = foo(\n"
        "        a,\n"
        "        b,\n"
        "        c,\n"
        "        )\n"
        "    res\n"
        "\n"
        "@main def main(): Unit = ()\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_FALSE(res.had_report_error);

    // Verify the unit representation () at the end
    ASSERT_GE(res.tokens.size(), 3u);
    EXPECT_EQ(res.tokens[res.tokens.size() - 3].type, TT_BRACKET_OPEN);
    EXPECT_EQ(res.tokens[res.tokens.size() - 2].type, TT_BRACKET_CLOSE);
    EXPECT_EQ(res.tokens.back().type, TT_EOF);
    free_scan_result(res);
}

TEST_F(ScannerFixture, TC_PROG_04_ExtensionsForValmemInterpolation)
{
    const std::string code =
        "import ifj26.*\n"
        "\n"
        "type NumberOrText = Int | String\n"
        "\n"
        "def processItem(item: Int): String =\n"
        "    for i <- 1 to 5 if i > 2 do\n"
        "        val msg = s\"Hodnota: ${i * 10} text: $$done\"\n"
        "        val len: Int = msg.length\n"
        "        print(msg)\n"
        "    \"ok\"\n"
        "\n"
        "@main def main(): Unit =\n"
        "    val status = processItem(42)\n"
        "    print(status)\n";

    TokenScanResult res = scan_all(code);
    ASSERT_FALSE(res.had_lexical_error);
    ASSERT_FALSE(res.had_report_error);

    bool found_union_bar = false;
    bool found_lt = false;
    bool found_minus = false;
    bool found_ips_start = false;
    bool found_member_dot = false;

    for (const auto &tok : res.tokens)
    {
        if (tok.type == TT_UNION_BAR) found_union_bar = true;
        if (tok.type == TT_BOOL_OPERATOR && tok.value.bool_op == BOP_LT) found_lt = true;
        if (tok.type == TT_OPERATOR && tok.value.op == OP_MINUS) found_minus = true;
        if (tok.type == TT_IPS_START) found_ips_start = true;
        if (tok.type == TT_MEMBER_DOT) found_member_dot = true;
    }

    EXPECT_TRUE(found_union_bar);
    EXPECT_TRUE(found_lt);
    EXPECT_TRUE(found_minus);
    EXPECT_TRUE(found_ips_start);
    EXPECT_TRUE(found_member_dot);
    EXPECT_EQ(res.tokens.back().type, TT_EOF);
    free_scan_result(res);
}
