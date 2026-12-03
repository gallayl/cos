#include "unity.h"
#include <cstring>
extern "C" {
#include "berry.h"
}

void setUp(void) {}
void tearDown(void) {}

void test_basic_eval(void) {
    bvm *vm = be_vm_new();
    TEST_ASSERT_NOT_NULL(vm);
    int ret = be_loadstring(vm, "var a = 1 + 2;");
    TEST_ASSERT_EQUAL_INT(0, ret);
    ret = be_pcall(vm, 0);
    TEST_ASSERT_EQUAL_INT(0, ret);
    be_vm_delete(vm);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_basic_eval);
    return UNITY_END();
}
