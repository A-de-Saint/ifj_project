#include <gtest/gtest.h>
#include <iostream>

extern "C" {
    #include "symtable.h"
    #include "symtable.c"
}

TEST(symtable_basic_tests, init_free)
{
    symtable_t st = symtable_init(257);
    ASSERT_FALSE(st == nullptr);
    symtable_free(st);
}

TEST(symtable_basic_tests, init_values)
{
    symtable_t st = symtable_init(25);
    ASSERT_FALSE(st == nullptr);
    EXPECT_EQ(st->count, 0);
    ASSERT_EQ(st->bucket_count, 25);
    ASSERT_FALSE(st->data == nullptr);
    for (size_t i = 0; i < st->bucket_count; i++)
    {
        struct symtable_slot *slot = &st->data[i];
        EXPECT_FALSE(slot->previously_occupied);
        EXPECT_EQ(slot->data.key, nullptr);
    }
}

TEST(symtable_basic_tests, symtable_size)
{
    symtable_t st = symtable_init(25);
    EXPECT_EQ(st->count, symtable_size(st));
}

TEST(symtable_lookup_add_test, empty_symtable)
{
    symtable_t st = symtable_init(25);
    symtable_key_t k1 = "hello";
    symtable_element_t *k1elem = symtable_lookup_add(&st, k1);
    ASSERT_NE(k1elem, nullptr);
    EXPECT_TRUE(strcmp(k1elem->key, k1) == 0);
    EXPECT_TRUE(k1elem->key != k1);
    EXPECT_EQ(symtable_size(st), 1);
    EXPECT_EQ(st->bucket_count, 25);
}

TEST(symtable_lookup_add_test, multiple_additions)
{
    symtable_t st = symtable_init(10);
    symtable_key_t k1 = "hello";
    symtable_element_t *prev = symtable_lookup_add(&st, k1);
    for (int i = 0; i < 10; i++)
    {
        symtable_element_t *k1elem = symtable_lookup_add(&st, k1);
        ASSERT_NE(k1elem, nullptr);
        EXPECT_TRUE(strcmp(k1elem->key, k1) == 0);
        EXPECT_TRUE(k1elem->key != k1);
        EXPECT_EQ(symtable_size(st), 1);
        EXPECT_EQ(st->bucket_count, 10);

        EXPECT_EQ(prev, k1elem);
        prev = k1elem;
    }
}

TEST(symtable_lookup_add_test, multiple_keys)
{
    symtable_t st = symtable_init(100);
    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul", "hell\no" };
    for (int i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_element_t *k1elem = symtable_lookup_add(&st, keys[i]);
        ASSERT_NE(k1elem, nullptr);
        EXPECT_TRUE(strcmp(k1elem->key, keys[i]) == 0);
        EXPECT_TRUE(k1elem->key != keys[i]);
        EXPECT_EQ(symtable_size(st), i + 1);
        EXPECT_EQ(st->bucket_count, 100);
    }
}

TEST(symtable_lookup_add_test, same_hash_keys)
{
    //according to gemini, these should have the same hash
    symtable_key_t key1 = "az";
    symtable_key_t key2 = "b\x19";

    symtable_t st = symtable_init(10);
    symtable_lookup_add(&st, key1);
    symtable_lookup_add(&st, key2);

    EXPECT_EQ(symtable_size(st), 2);
    EXPECT_EQ(st->bucket_count, 10);
    
    bool k1found = false;
    bool k2found = false;

    for (size_t i = 0; i < st->bucket_count; i++)
    {
        if (st->data[i].data.key != nullptr)
        {
            if (strcmp(key1, st->data[i].data.key) == 0)
                k1found = true;
            if (strcmp(key2, st->data[i].data.key) == 0)
                k2found = true;
        }
    }

    EXPECT_TRUE(k1found);
    EXPECT_TRUE(k2found);
}

TEST(symtable_lookup_add_test, rehash)
{
    symtable_t st = symtable_init(10);
    symtable_t st_copy = st;
    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul"};

    size_t i = 0;
    for (; i < (size_t)(((float)sizeof(keys) / (float)sizeof(symtable_key_t)) * MAX_LOAD_FACTOR); i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    EXPECT_EQ(st, st_copy);
    EXPECT_EQ(symtable_size(st), (size_t)(((float)sizeof(keys) / (float)sizeof(symtable_key_t)) * MAX_LOAD_FACTOR));
    EXPECT_EQ(st->bucket_count, 10);

    for (; i < 10; i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    EXPECT_NE(st, st_copy);
    EXPECT_EQ(symtable_size(st), 10);
    EXPECT_GE(st->bucket_count, 20);    // >= for possible +1 (might be a prime number)

    bool contains[10] = {false};

    for (size_t j = 0; j < st->bucket_count; j++)
    {
        if (st->data[j].data.key != nullptr)
        {
            for (size_t k = 0; k < 10; k++)
            {
                if (strcmp(keys[k], st->data[j].data.key) == 0)
                {
                    contains[k] = true;
                    break;
                }
            }
        }
    }

    for (size_t j = 0; j < 10; j++)
    {
        EXPECT_TRUE(contains[j]);
    }
}

TEST(symtable_lookup_add_test, previously_occupied)
{
    symtable_t st = symtable_init(5);
    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul"};

    for (int i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    unsigned count = 0;
    for (int i = 0; i < st->bucket_count; i++)
    {
        if (st->data[i].previously_occupied)
            count++;
    }

    EXPECT_EQ(count, sizeof(keys) / sizeof(symtable_key_t));
}

TEST(symtable_find_test, empty_symtable)
{
    symtable_t st = symtable_init(5);

    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "\0"};
    
    for (int i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        EXPECT_EQ(symtable_find(st, keys[i]), nullptr);
    }
}

TEST(symtable_find_test, existing_values)
{
    symtable_t st = symtable_init(5);
    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul"};

    for (int i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    for (int i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_element_t *elem = symtable_find(st, keys[i]);
        ASSERT_NE(elem, nullptr);
        EXPECT_EQ(strcmp(elem->key, keys[i]), 0);
    }
}

TEST(symtable_remove_key_test, remove_inexistent)
{
    symtable_t st = symtable_init(5);

    EXPECT_FALSE(symtable_remove_key(st, "hello"));
    EXPECT_EQ(symtable_size(st), 0);
    EXPECT_FALSE(symtable_remove_key(st, "h"));
    EXPECT_EQ(symtable_size(st), 0);
    EXPECT_FALSE(symtable_remove_key(st, "\0"));
    EXPECT_EQ(symtable_size(st), 0);
}

TEST(symtable_remove_key_test, remove_existing)
{
    symtable_t st = symtable_init(5);

    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul"};

    for (size_t i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    for (int i = sizeof(keys) / sizeof(symtable_key_t); i > 0; i--)
    {
        EXPECT_TRUE(symtable_remove_key(st, keys[i-1]));
        EXPECT_EQ(symtable_size(st), i-1);
    }
}

TEST(symtable_remove_key_test, keep_previously_occupied)
{
    symtable_t st = symtable_init(5);

    symtable_key_t keys[] = { "hello", "world", "a", "b", "c", "d", "ef", "gh", "something", "loooooongul"};

    for (size_t i = 0; i < sizeof(keys) / sizeof(symtable_key_t); i++)
    {
        symtable_lookup_add(&st, keys[i]);
    }

    for (int i = sizeof(keys) / sizeof(symtable_key_t); i >= 0; i--)
    {
        symtable_remove_key(st, keys[i]);
    }

    unsigned count = 0;
    for (int i = 0; i < st->bucket_count; i++)
    {
        if (st->data[i].previously_occupied)
            count++;
    }

    EXPECT_EQ(count, sizeof(keys) / sizeof(symtable_key_t));
}