#include "berry.h"
#include "be_bytecode.h"

#if !BE_USE_BYTECODE_SAVER
void be_bytecode_save_to_fs(bvm *vm, void *fp, bproto *proto)
{
    (void)vm;
    (void)fp;
    (void)proto;
}
#endif
