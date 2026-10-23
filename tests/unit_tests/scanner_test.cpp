#include <gtest/gtest.h>

extern "C" {
    #include "scanner.h"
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
        for (size_t j = i+1; j < sizeof(reps) / sizeof(reps[0]); j++)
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
        for (size_t j = 0; j < sizeof(reps)/ sizeof(reps[0]); j++)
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
        for (size_t j = i+1; j < sizeof(opts) / sizeof(opts[0]); j++)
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
        for (size_t j = 0; j < sizeof(opts)/ sizeof(opts[0]); j++)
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