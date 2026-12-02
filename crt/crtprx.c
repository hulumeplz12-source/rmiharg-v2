// Minimal PRX CRT for PS4 GoldHEN — provides sce_module_param and dso_handle.
// module_start / module_stop are defined in the main source.
#include <stdint.h>

// sce_module_param — required by PS4 loader
__asm__(
".intel_syntax noprefix \n"
".align 0x8 \n"
".section \".data.sce_module_param\" \n"
"_sceModuleParam: \n"
"   .quad   0x18 \n"          // size
"   .quad   0x13C13F4BF \n"   // magic
"   .quad   0x4508101 \n"     // SDK version 4.508 (FW ~14.02 era)
".att_syntax prefix \n"
);

// data globals the linker expects
__asm__(
".intel_syntax noprefix \n"
".align 0x8 \n"
".data \n"
"__dso_handle: \n"
"   .quad   0 \n"
"_sceLibc: \n"
"   .quad   0 \n"
".att_syntax prefix \n"
);

// stubs — linker may reference these
int32_t _init(void) { return 0; }
int32_t _fini(void) { return 0; }
