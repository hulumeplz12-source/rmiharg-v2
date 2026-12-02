// language: C++, file: ps4.cpp, target: PS4 (Orbis) x86-64
// PS4 kernel API resolution — dlsym everything from libkernel + libs
#include "../include/ps4.h"
#include "../include/config.h"
#include <string.h>

namespace ps4 {

// ---- function pointers ----
int (*sceKernelLoadStartModule)(const char*, size_t, const void*, uint32_t, void*, int*) = nullptr;
int (*sceKernelGetModuleInfo)(SceKernelModule, void*) = nullptr;
int (*sceKernelDlsym)(SceKernelModule, const char*, void**) = nullptr;
uint64_t (*sceKernelGetProcessTime)() = nullptr;
void* (*sceKernelMmap)(void*, size_t, int, int, int, off_t) = nullptr;
int (*sceKernelMprotect)(void*, size_t, int) = nullptr;

int (*scePadOpen)(int, int, int, void*) = nullptr;
int (*scePadReadState)(ScePadHandle, ScePadData*) = nullptr;
ScePadHandle (*scePadGetHandle)(int, int, int) = nullptr;

int (*sceNetSocket)(const char*, int, int, int) = nullptr;
int (*sceNetConnect)(int, const void*, int) = nullptr;
int (*sceNetSend)(int, const void*, size_t, int) = nullptr;
int (*sceNetRecv)(int, void*, size_t, int) = nullptr;
int (*sceNetSocketClose)(int) = nullptr;

int (*sceHttpInit)(int, int) = nullptr;
int (*sceHttpCreateTemplate)(int, const char*, int, int) = nullptr;
int (*sceHttpCreateConnection)(int, const char*, const char*, uint16_t, int) = nullptr;
int (*sceHttpCreateRequest)(int, int, const char*, uint64_t) = nullptr;
int (*sceHttpSendRequest)(int, const void*, size_t) = nullptr;
int (*sceHttpReadData)(int, void*, size_t) = nullptr;
int (*sceHttpGetStatusCode)(int, int*) = nullptr;
int (*sceHttpDeleteRequest)(int) = nullptr;
int (*sceHttpDeleteConnection)(int) = nullptr;
int (*sceHttpDeleteTemplate)(int) = nullptr;

int (*scePthreadCreate)(void**, const void*, void*(*)(void*), void*, const char*) = nullptr;
int (*scePthreadJoin)(void*, void**) = nullptr;

// ---- module handle cache ----
static SceKernelModule s_libkernel = 0;
static SceKernelModule s_libpad    = 0;
static SceKernelModule s_libnet    = 0;
static SceKernelModule s_libhttp   = 0;

// resolve a symbol from a module handle
static bool dlsym_safe(SceKernelModule mod, const char* name, void** out) {
    if (!sceKernelDlsym) return false;
    return sceKernelDlsym(mod, name, out) == 0 && *out != nullptr;
}

// GoldHEN provides sceKernelDlsym in the SPRX entry environment
// We bootstrap from there
extern "C" int sceKernelDlsym_bootstrap(SceKernelModule, const char*, void**);

bool resolve_imports() {
    // step 1: bootstrap dlsym (provided by GoldHEN loader)
    // The SPRX loader passes libkernel handle as module 0x0
    // We use the linker-resolved sceKernelDlsym directly

    // resolve libkernel functions
    s_libkernel = 0x0; // libkernel is always module 0

    // sceKernelDlsym is already available via dynamic linking
    // resolve everything else through it

    #define RESOLVE(mod, name) dlsym_safe(mod, #name, (void**)&name)

    // kernel
    RESOLVE(s_libkernel, sceKernelLoadStartModule);
    RESOLVE(s_libkernel, sceKernelGetModuleInfo);
    RESOLVE(s_libkernel, sceKernelGetProcessTime);
    RESOLVE(s_libkernel, sceKernelMmap);
    RESOLVE(s_libkernel, sceKernelMprotect);
    RESOLVE(s_libkernel, scePthreadCreate);
    RESOLVE(s_libkernel, scePthreadJoin);

    // load pad library
    if (sceKernelLoadStartModule) {
        int res = 0;
        s_libpad = sceKernelLoadStartModule("libScePad.sprx", 0, nullptr, 0, nullptr, &res);
        if (s_libpad > 0) {
            RESOLVE(s_libpad, scePadOpen);
            RESOLVE(s_libpad, scePadReadState);
            RESOLVE(s_libpad, scePadGetHandle);
        }

        // load net library
        s_libnet = sceKernelLoadStartModule("libSceNet.so", 0, nullptr, 0, nullptr, &res);
        if (s_libnet > 0) {
            RESOLVE(s_libnet, sceNetSocket);
            RESOLVE(s_libnet, sceNetConnect);
            RESOLVE(s_libnet, sceNetSend);
            RESOLVE(s_libnet, sceNetRecv);
            RESOLVE(s_libnet, sceNetSocketClose);
        }

        // load http library
        s_libhttp = sceKernelLoadStartModule("libSceHttp.so", 0, nullptr, 0, nullptr, &res);
        if (s_libhttp > 0) {
            RESOLVE(s_libhttp, sceHttpInit);
            RESOLVE(s_libhttp, sceHttpCreateTemplate);
            RESOLVE(s_libhttp, sceHttpCreateConnection);
            RESOLVE(s_libhttp, sceHttpCreateRequest);
            RESOLVE(s_libhttp, sceHttpSendRequest);
            RESOLVE(s_libhttp, sceHttpReadData);
            RESOLVE(s_libhttp, sceHttpGetStatusCode);
            RESOLVE(s_libhttp, sceHttpDeleteRequest);
            RESOLVE(s_libhttp, sceHttpDeleteConnection);
            RESOLVE(s_libhttp, sceHttpDeleteTemplate);
        }
    }

    #undef RESOLVE

    config::log("ps4: imports resolved (pad=%d net=%d http=%d)",
                scePadReadState != nullptr,
                sceNetSocket != nullptr,
                sceHttpInit != nullptr);

    return scePadReadState != nullptr; // pad is minimum requirement
}

// ---- module base address ----
// PS4 module info structure
struct SceKernelModuleInfo {
    size_t   size;
    char     name[256];
    struct {
        uintptr_t addr;
        uint32_t  size;
        uint32_t  prot;
    } segments[4];
    uint32_t numSegments;
    uint8_t  fingerprint[20];
};

uint64_t get_module_base(const char* name) {
    // For the main executable (eboot.bin), use module handle 0
    // For libraries, need to iterate
    SceKernelModuleInfo info;
    info.size = sizeof(info);

    // Module 0 is always the main executable
    if (sceKernelGetModuleInfo && strcmp(name, "eboot.bin") == 0) {
        if (sceKernelGetModuleInfo(0, &info) == 0) {
            return info.segments[0].addr;
        }
    }

    // For other modules, iterate handles 1..256
    if (sceKernelGetModuleInfo) {
        for (int i = 0; i < 256; i++) {
            info.size = sizeof(info);
            if (sceKernelGetModuleInfo(i, &info) == 0) {
                if (strstr(info.name, name)) {
                    return info.segments[0].addr;
                }
            }
        }
    }

    return 0;
}

void* get_module_text(const char* name, size_t* out_size) {
    SceKernelModuleInfo info;
    info.size = sizeof(info);

    if (!sceKernelGetModuleInfo) return nullptr;

    if (strcmp(name, "eboot.bin") == 0) {
        if (sceKernelGetModuleInfo(0, &info) == 0 && info.numSegments > 0) {
            if (out_size) *out_size = info.segments[0].size;
            return (void*)info.segments[0].addr;
        }
    }

    for (int i = 0; i < 256; i++) {
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(i, &info) == 0) {
            if (strstr(info.name, name)) {
                if (out_size) *out_size = info.segments[0].size;
                return (void*)info.segments[0].addr;
            }
        }
    }

    return nullptr;
}

} // namespace ps4
