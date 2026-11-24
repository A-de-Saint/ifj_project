#include <gtest/gtest.h>

extern "C" {
#include "util.h"
}

TEST(DynamicBuffer, Init)
{
    dynamic_buffer_t db;
    size_t capacity = 5;

    ASSERT_TRUE(dynamic_buffer_init(&db, capacity));
    ASSERT_TRUE(db.size == 0);
    ASSERT_TRUE(db.capacity == capacity);
    ASSERT_TRUE(db.data[0] == '\0');

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Realloc)
{
    size_t capacity = 5;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    EXPECT_TRUE(dynamic_buffer_realloc(&db, capacity * 2));
    ASSERT_TRUE(db.capacity == capacity * 2);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Putchar)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    EXPECT_TRUE(dynamic_buffer_putchar(&db, 'a'));
    ASSERT_TRUE(db.data[0] == 'a');
    ASSERT_TRUE(db.data[1] == '\0');
    ASSERT_TRUE(db.size == 1);

    EXPECT_TRUE(dynamic_buffer_putchar(&db, 'b'));
    ASSERT_TRUE(db.data[1] == 'b');
    ASSERT_TRUE(db.data[2] == '\0');
    ASSERT_TRUE(db.size == 2);

    // increased capacity
    EXPECT_TRUE(dynamic_buffer_putchar(&db, 'c'));
    ASSERT_TRUE(db.data[2] == 'c');
    ASSERT_TRUE(db.data[3] == '\0');
    ASSERT_TRUE(db.size == 3);
    ASSERT_TRUE(db.capacity > capacity);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, EmptyBufferConcat)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    char string[4] = {'x', 'y', 'z', '\0'};

    EXPECT_TRUE(dynamic_buffer_concat(&db, string));
    ASSERT_TRUE(db.data[0] == 'x');
    ASSERT_TRUE(db.data[1] == 'y');
    ASSERT_TRUE(db.data[2] == 'z');
    ASSERT_TRUE(db.data[3] == '\0');

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, NonEmptyBufferConcat)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    dynamic_buffer_putchar(&db, 'a');
    dynamic_buffer_putchar(&db, 'b');
    dynamic_buffer_putchar(&db, 'c');

    char string[4] = {'x', 'y', 'z', '\0'};

    EXPECT_TRUE(dynamic_buffer_concat(&db, string));
    ASSERT_TRUE(db.data[0] == 'a');
    ASSERT_TRUE(db.data[1] == 'b');
    ASSERT_TRUE(db.data[2] == 'c');
    ASSERT_TRUE(db.data[3] == 'x');
    ASSERT_TRUE(db.data[4] == 'y');
    ASSERT_TRUE(db.data[5] == 'z');
    ASSERT_TRUE(db.data[6] == '\0');

    ASSERT_TRUE(db.size == 6);
    ASSERT_TRUE(db.capacity > 6);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, EmptyBufferStrcmp)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    char string[3] = {'a', 'b', 'c'};

    ASSERT_TRUE(dynamic_buffer_strcmp(&db, string) < 0);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, EmptyStringStrcmp)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    char string[3] = {'a', 'b', 'c'};
    dynamic_buffer_concat(&db, string);

    ASSERT_TRUE(dynamic_buffer_strcmp(&db, "\0") > 0);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, IdenticalStrcmp)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    char string[3] = {'a', 'b', 'c'};
    dynamic_buffer_concat(&db, string);

    ASSERT_TRUE(dynamic_buffer_strcmp(&db, string) == 0);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Strcmp)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    char string[3] = {'a', 'b', 'c'};
    dynamic_buffer_concat(&db, string);

    ASSERT_TRUE(dynamic_buffer_strcmp(&db, "xyz") < 0);

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Export) 
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    dynamic_buffer_putchar(&db, 'a');
    dynamic_buffer_putchar(&db, 'b');
    dynamic_buffer_putchar(&db, 'c');

    char *string = dynamic_buffer_export(&db);

    EXPECT_TRUE(string != NULL);
    ASSERT_TRUE(string[0] == 'a');
    ASSERT_TRUE(string[1] == 'b');
    ASSERT_TRUE(string[2] == 'c');
    ASSERT_TRUE(string[3] == '\0');

    free(string);
    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Reset)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    dynamic_buffer_putchar(&db, 'a');
    dynamic_buffer_putchar(&db, 'b');
    dynamic_buffer_putchar(&db, 'c');

    dynamic_buffer_reset(&db);

    ASSERT_TRUE(db.size == 0);
    ASSERT_TRUE(db.data[0] == '\0');

    dynamic_buffer_free(&db);
}

TEST(DynamicBuffer, Free)
{
    size_t capacity = 3;
    dynamic_buffer_t db;
    dynamic_buffer_init(&db, capacity);

    dynamic_buffer_putchar(&db, 'a');
    dynamic_buffer_putchar(&db, 'b');
    dynamic_buffer_putchar(&db, 'c');

    dynamic_buffer_free(&db);

    ASSERT_TRUE(db.size == 0);
    ASSERT_TRUE(db.capacity == 0);
    ASSERT_TRUE(db.data == NULL);
}

TEST(adt_vector_test, init_free_simple)
{
    vector_t v;
    ASSERT_TRUE(vector_init(&v, sizeof(char), 20));
    vector_free(&v);
}

TEST(adt_vector_test, init_different_datatypes)
{
    vector_t v0;
    vector_t v1;
    vector_t v2;

    ASSERT_TRUE(vector_init(&v0, sizeof(char *), 20));
    EXPECT_EQ(v0.capacity, 20);
    EXPECT_EQ(v0.count, 0);
    EXPECT_EQ(v0.member_size, sizeof(char *));

    ASSERT_TRUE(vector_init(&v1, sizeof(size_t), 20));
    EXPECT_EQ(v1.capacity, 20);
    EXPECT_EQ(v1.count, 0);
    EXPECT_EQ(v1.member_size, sizeof(size_t));

    ASSERT_TRUE(vector_init(&v2, sizeof(vector_t[10]), 20));
    EXPECT_EQ(v2.capacity, 20);
    EXPECT_EQ(v2.count, 0);
    EXPECT_EQ(v2.member_size, sizeof(vector_t[10]));

    vector_free(&v0);
    vector_free(&v1);
    vector_free(&v2);
}

TEST(adt_vector_test, add)
{
    vector_t v0;
    ASSERT_TRUE(vector_init(&v0, sizeof(unsigned long long), 8));
    for (unsigned long long i = 0; i < 8; i++)
    {
        ASSERT_TRUE(vector_add(&v0, (void *)(&i)));
        EXPECT_EQ(v0.count, i + 1);
    }
    EXPECT_EQ(v0.capacity, 8);

    for (unsigned long long i = 0; i < 8; i++)
    {
        unsigned long long data_at = ((unsigned long long *)(v0.data))[i];
        EXPECT_EQ(i, data_at);
    }

    vector_free(&v0);
}

TEST(adt_vector_test, remove_at)
{
    vector_t v0;
    ASSERT_TRUE(vector_init(&v0, sizeof(unsigned long long), 8));
    for (unsigned long long i = 0; i < 8; i++)
    {
        ASSERT_TRUE(vector_add(&v0, (void *)(&i)));
        EXPECT_EQ(v0.count, i + 1);
    }
    EXPECT_EQ(v0.capacity, 8);

    vector_remove_at(&v0, 4);

    for (unsigned long long i = 0; i < 4; i++)
    {
        unsigned long long data_at = ((unsigned long long *)(v0.data))[i];
        EXPECT_EQ(i, data_at);
    }

    EXPECT_EQ(((unsigned long long *)(v0.data))[4], 7);

    for (unsigned long long i = 5; i < 8; i++)
    {
        unsigned long long data_at = ((unsigned long long *)(v0.data))[i];
        EXPECT_EQ(i, data_at);
    }

    vector_free(&v0);
}


TEST(adt_vector_test, add_realloc)
{
    vector_t v0;
    ASSERT_TRUE(vector_init(&v0, sizeof(unsigned long long), 8));
    for (unsigned long long i = 0; i < 16; i++)
    {
        ASSERT_TRUE(vector_add(&v0, (void *)(&i)));
        EXPECT_EQ(v0.count, i + 1);
    }
    EXPECT_EQ(v0.capacity, 16);

    for (unsigned long long i = 0; i < 16; i++)
    {
        unsigned long long data_at = ((unsigned long long *)(v0.data))[i];
        EXPECT_EQ(i, data_at);
    }

    vector_free(&v0);
}

TEST(adt_vector_test, get_data)
{
    vector_t v0;
    ASSERT_TRUE(vector_init(&v0, sizeof(unsigned long long), 8));
    for (unsigned long long i = 0; i < 16; i++)
    {
        ASSERT_TRUE(vector_add(&v0, (void *)(&i)));
        EXPECT_EQ(v0.count, i + 1);
    }
    EXPECT_EQ(v0.capacity, 16);

    for (unsigned long long i = 0; i < 16; i++)
    {
        unsigned long long data_at = ((unsigned long long *)(v0.data))[i];
        EXPECT_EQ(i, data_at);
        EXPECT_EQ(i, *(unsigned long long *)(vector_get_data(&v0, i)));
    }

    vector_free(&v0);
}
