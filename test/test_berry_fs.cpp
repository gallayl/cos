#include "unity.h"
#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
#include "berry.h"
#include "be_exec.h"
#include "be_gc.h"
#include "be_map.h"
#include "be_module.h"
#include "be_vm.h"
#include "filesystem.h"
#include "mock_filesystem.h"
}

#include "berry_internal.h"

extern "C" const char *shell_get_cwd(void)
{
    return "/flash";
}

const char *current_script_path()
{
    return nullptr;
}

extern "C" bool berry_runtime_ensure_json(bvm *vm)
{
    if (be_getglobal(vm, "json") && !be_isnil(vm, -1))
    {
        be_pop(vm, 1);
        return true;
    }
    be_pop(vm, 1);
    if (!be_getmodule(vm, "json"))
    {
        return false;
    }
    be_setglobal(vm, "json");
    be_pop(vm, 1);
    return true;
}

static bvm *s_vm = nullptr;

void setUp(void)
{
    mock_filesystem_reset();
    mock_filesystem_add_directory("/flash/test");
    s_vm = be_vm_new();
    TEST_ASSERT_NOT_NULL(s_vm);
}

void tearDown(void)
{
    if (s_vm != nullptr)
    {
        be_vm_delete(s_vm);
        s_vm = nullptr;
    }
}

static int eval_return(const char *code)
{
    int ret = be_loadstring(s_vm, code);
    if (ret != BE_OK)
    {
        return ret;
    }
    ret = be_pcall(s_vm, 0);
    if (ret != BE_OK)
    {
        return ret;
    }
    return BE_OK;
}

static void assert_berry_bool(const char *code, bool expected)
{
    TEST_ASSERT_EQUAL_INT(BE_OK, eval_return(code));
    TEST_ASSERT_TRUE(be_isbool(s_vm, -1));
    TEST_ASSERT_EQUAL_INT(expected ? 1 : 0, be_tobool(s_vm, -1) ? 1 : 0);
    be_pop(s_vm, 1);
}

static void assert_berry_int(const char *code, int expected)
{
    TEST_ASSERT_EQUAL_INT(BE_OK, eval_return(code));
    if (be_isint(s_vm, -1))
    {
        TEST_ASSERT_EQUAL_INT(expected, static_cast<int>(be_toint(s_vm, -1)));
    }
    else
    {
        TEST_ASSERT_TRUE(be_isreal(s_vm, -1));
        TEST_ASSERT_EQUAL_INT(expected, static_cast<int>(be_toreal(s_vm, -1)));
    }
    be_pop(s_vm, 1);
}

static void assert_berry_string(const char *code, const char *expected)
{
    TEST_ASSERT_EQUAL_INT(BE_OK, eval_return(code));
    TEST_ASSERT_TRUE(be_isstring(s_vm, -1));
    TEST_ASSERT_EQUAL_STRING(expected, be_tostring(s_vm, -1));
    be_pop(s_vm, 1);
}

static void test_fs_list_success(void)
{
    vfs_write_file("/flash/test/a.txt", "hello", 5);
    mock_filesystem_add_directory("/flash/test/sub");

    assert_berry_bool("import fs\nreturn fs.list('/flash/test')['ok']", true);
    assert_berry_int("import fs\nreturn fs.list('/flash/test')['count']", 2);
    assert_berry_bool("import fs\nvar e = fs.list('/flash/test')['entries']\nreturn size(e) == 2", true);
    assert_berry_bool("import fs\nvar e = fs.list('/flash/test')['entries'][0]\nreturn e.contains('name') && e.contains('size') && e.contains('is_dir')", true);
}

static void test_fs_list_error(void)
{
    assert_berry_bool("import fs\nreturn fs.list('/flash/nope')['ok']", false);
    assert_berry_bool("import fs\nvar e = fs.list('/flash/nope')['error']\nreturn type(e) == 'string' && size(e) > 0", true);
}

static void test_fs_write_text_success(void)
{
    assert_berry_bool("import fs\nreturn fs.write_text('/flash/test/hello.txt', 'hi')", true);
    char buf[16] = {0};
    size_t n = 0;
    TEST_ASSERT_EQUAL_INT(ESP_OK, vfs_read_file("/flash/test/hello.txt", buf, sizeof(buf), &n));
    TEST_ASSERT_EQUAL_UINT32(2, (unsigned)n);
    TEST_ASSERT_EQUAL_STRING("hi", buf);
}

static void test_fs_write_text_error(void)
{
    assert_berry_bool(
        "import fs\n"
        "var big = ''\n"
        "for i: 0..4096 big += 'x' end\n"
        "var r = fs.write_text('/flash/test/big.txt', big)\n"
        "return type(r) == 'string' && size(r) > 0",
        true);
}

static void test_fs_read_text_success(void)
{
    vfs_write_file("/flash/test/r.txt", "content", 7);
    assert_berry_bool("import fs\nreturn fs.read_text('/flash/test/r.txt')['ok']", true);
    assert_berry_string("import fs\nreturn fs.read_text('/flash/test/r.txt')['text']", "content");
}

static void test_fs_read_text_error(void)
{
    assert_berry_bool("import fs\nreturn fs.read_text('/flash/test/missing.txt')['ok']", false);
    assert_berry_bool("import fs\nvar e = fs.read_text('/flash/test/missing.txt')['error']\nreturn type(e) == 'string' && size(e) > 0", true);
}

static void test_fs_exists_is_file_is_dir(void)
{
    vfs_write_file("/flash/test/f.txt", "x", 1);
    mock_filesystem_add_directory("/flash/test/d");

    assert_berry_bool("import fs\nreturn fs.exists('/flash/test/f.txt')", true);
    assert_berry_bool("import fs\nreturn fs.exists('/flash/test/nope')", false);
    assert_berry_bool("import fs\nreturn fs.is_file('/flash/test/f.txt')", true);
    assert_berry_bool("import fs\nreturn fs.is_file('/flash/test/d')", false);
    assert_berry_bool("import fs\nreturn fs.is_dir('/flash/test/d')", true);
    assert_berry_bool("import fs\nreturn fs.is_dir('/flash/test/f.txt')", false);
}

static void test_fs_mkdir_success_and_error(void)
{
    assert_berry_bool("import fs\nreturn fs.mkdir('/flash/test/newdir')", true);
    TEST_ASSERT_TRUE(vfs_is_directory("/flash/test/newdir"));
    // error: already exists (mock returns ESP_FAIL)
    assert_berry_bool("import fs\nvar r = fs.mkdir('/flash/test/newdir')\nreturn type(r) == 'string' && size(r) > 0", true);
}

static void test_fs_remove_success_and_error(void)
{
    vfs_write_file("/flash/test/del.txt", "x", 1);
    assert_berry_bool("import fs\nreturn fs.remove('/flash/test/del.txt')", true);
    TEST_ASSERT_FALSE(vfs_exists("/flash/test/del.txt"));
    assert_berry_bool("import fs\nvar r = fs.remove('/flash/test/nope.txt')\nreturn type(r) == 'string' && size(r) > 0", true);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fs_list_success);
    RUN_TEST(test_fs_list_error);
    RUN_TEST(test_fs_write_text_success);
    RUN_TEST(test_fs_write_text_error);
    RUN_TEST(test_fs_read_text_success);
    RUN_TEST(test_fs_read_text_error);
    RUN_TEST(test_fs_exists_is_file_is_dir);
    RUN_TEST(test_fs_mkdir_success_and_error);
    RUN_TEST(test_fs_remove_success_and_error);
    return UNITY_END();
}
