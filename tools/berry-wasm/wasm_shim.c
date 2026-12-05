#include "berry.h"
#include "be_vm.h"
#include "be_exec.h"

#include <emscripten/emscripten.h>

/*
 * Minimal Stage 0 entrypoint for the Berry WASM parity spike.
 * Runs a Berry source string in a fresh VM and returns the Berry status code.
 * 0 (BE_OK) means the snippet compiled and executed successfully.
 */
EMSCRIPTEN_KEEPALIVE
int berry_eval(const char *code)
{
    int r;
    bvm *vm = be_vm_new();
    if (!vm) {
        return -1;
    }
    r = be_loadstring(vm, code);
    if (r == BE_OK) {
        r = be_pcall(vm, 0);
    }
    if (r != BE_OK) {
        /* Print exception/compile error to stdout via Berry's normal output hook. */
        if (be_top(vm) > 0) {
            be_dumpstack(vm);
        }
    }
    be_vm_delete(vm);
    return r;
}
