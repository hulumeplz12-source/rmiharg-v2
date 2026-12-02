// language: C++, file: ps4.h, target: PS4 (Orbis) x86-64
// PS4 kernel / system API declarations resolved via sceKernelDlsym
#pragma once

#include "types.h"
#include <sys/types.h>  // off_t

// ---- resolved at runtime via sceKernelDlsym ----
namespace ps4 {

// kernel
extern int (*sceKernelLoadStartModule)(const char* path, size_t argc, const void* argv,
                                        uint32_t flags, void* opt, int* result);
extern int (*sceKernelGetModuleInfo)(SceKernelModule handle, void* info);
extern int (*sceKernelDlsym)(SceKernelModule handle, const char* name, void** addr);
extern uint64_t (*sceKernelGetProcessTime)();
extern void* (*sceKernelMmap)(void* addr, size_t len, int prot, int flags, int fd, off_t offset);
extern int (*sceKernelMprotect)(void* addr, size_t len, int prot);

// pad
extern int (*scePadOpen)(int userId, int type, int index, void* param);
extern int (*scePadReadState)(ScePadHandle handle, ScePadData* data);
extern ScePadHandle (*scePadGetHandle)(int userId, int type, int index);

// net
extern int (*sceNetSocket)(const char* name, int domain, int type, int protocol);
extern int (*sceNetConnect)(int s, const void* addr, int addrlen);
extern int (*sceNetSend)(int s, const void* buf, size_t len, int flags);
extern int (*sceNetRecv)(int s, void* buf, size_t len, int flags);
extern int (*sceNetSocketClose)(int s);

// http
extern int (*sceHttpInit)(int poolSize, int libssl);
extern int (*sceHttpCreateTemplate)(int libhttpCtxId, const char* agent, int httpVer, int autoProxy);
extern int (*sceHttpCreateConnection)(int tmplId, const char* host, const char* scheme,
                                       uint16_t port, int isKeepalive);
extern int (*sceHttpCreateRequest)(int connId, int method, const char* path, uint64_t contentLen);
extern int (*sceHttpSendRequest)(int reqId, const void* postData, size_t size);
extern int (*sceHttpReadData)(int reqId, void* data, size_t size);
extern int (*sceHttpGetStatusCode)(int reqId, int* statusCode);
extern int (*sceHttpDeleteRequest)(int reqId);
extern int (*sceHttpDeleteConnection)(int connId);
extern int (*sceHttpDeleteTemplate)(int tmplId);

// pthread
extern int (*scePthreadCreate)(void** thread, const void* attr,
                                void* (*entry)(void*), void* arg, const char* name);
extern int (*scePthreadJoin)(void* thread, void** retval);

// memory
#define PROT_READ    0x01
#define PROT_WRITE   0x02
#define PROT_EXEC    0x04
#define MAP_PRIVATE  0x0002
#define MAP_ANONYMOUS 0x1000

// ---- init ----
bool resolve_imports();

// ---- helpers ----
uint64_t get_module_base(const char* name);
void*    get_module_text(const char* name, size_t* out_size);

} // namespace ps4
