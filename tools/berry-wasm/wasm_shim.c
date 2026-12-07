#include "berry.h"
#include "be_vm.h"
#include "be_exec.h"

#include <emscripten/emscripten.h>
#include <string.h>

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
    /* shortcut: on error we return the code only; detailed exception dump omitted (be_dumpstack not declared in this pinned Berry). */
    be_vm_delete(vm);
    return r;
}
