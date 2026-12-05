#include "unity.h"

#include "berry_bytecode_cache.h"

#include <string.h>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_cache_path_replaces_be_suffix(void)
{
    char out[64];
    TEST_ASSERT_TRUE(berry_bytecode_cache_path("/flash/apps/demo.be", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("/flash/apps/demo.bec", out);
}

static void test_cache_path_appends_when_no_be_suffix(void)
{
    char out[64];
    TEST_ASSERT_TRUE(berry_bytecode_cache_path("/flash/scripts/tool", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("/flash/scripts/tool.bec", out);
}

static void test_cache_path_rejects_overflow(void)
{
    char out[8];
    TEST_ASSERT_FALSE(berry_bytecode_cache_path("/flash/a.be", out, sizeof(out)));
}

static void test_cache_path_rejects_bad_input(void)
{
    char out[8];
    TEST_ASSERT_FALSE(berry_bytecode_cache_path(NULL, out, sizeof(out)));
    TEST_ASSERT_FALSE(berry_bytecode_cache_path("/flash/a.be", NULL, 0));
}

static void test_cache_is_fresh_only_when_both_ok_and_bec_not_older(void)
{
    TEST_ASSERT_TRUE(berry_bytecode_cache_is_fresh(100, true, 100, true));
    TEST_ASSERT_TRUE(berry_bytecode_cache_is_fresh(100, true, 200, true));
    TEST_ASSERT_FALSE(berry_bytecode_cache_is_fresh(200, true, 100, true));
}

static void test_cache_is_not_fresh_when_stat_missing(void)
{
    TEST_ASSERT_FALSE(berry_bytecode_cache_is_fresh(100, false, 100, true));
    TEST_ASSERT_FALSE(berry_bytecode_cache_is_fresh(100, true, 100, false));
    TEST_ASSERT_FALSE(berry_bytecode_cache_is_fresh(0, false, 0, false));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_cache_path_replaces_be_suffix);
    RUN_TEST(test_cache_path_appends_when_no_be_suffix);
    RUN_TEST(test_cache_path_rejects_overflow);
    RUN_TEST(test_cache_path_rejects_bad_input);
    RUN_TEST(test_cache_is_fresh_only_when_both_ok_and_bec_not_older);
    RUN_TEST(test_cache_is_not_fresh_when_stat_missing);
    return UNITY_END();
}