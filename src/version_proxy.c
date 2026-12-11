#include "win32_min.h"

// 系统原生 version.dll 的 17 个导出函数地址
static volatile LONG g_versionInitState = 0; // 0=未加载, 1=加载中, 2=已就绪
static HMODULE g_realVersion = NULL;

static const char* const kExportNames[17] = {
    "GetFileVersionInfoA",
    "GetFileVersionInfoByHandle",
    "GetFileVersionInfoExA",
    "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA",
    "GetFileVersionInfoSizeExA",
    "GetFileVersionInfoSizeExW",
    "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW",
    "VerFindFileA",
    "VerFindFileW",
    "VerInstallFileA",
    "VerInstallFileW",
    "VerLanguageNameA",
    "VerLanguageNameW",
    "VerQueryValueA",
    "VerQueryValueW"
};

FARPROC g_realVersionProcs[17] = { 0 };

// 线程安全地从 System32 加载真正的系统 version.dll（延迟到首次调用时，避免在 DllMain 中触发 Loader Lock）
void EnsureRealVersionLoaded(void) {
    if (InterlockedCompareExchange(&g_versionInitState, 2, 2) == 2) {
        return;
    }
    if (InterlockedCompareExchange(&g_versionInitState, 1, 0) == 0) {
        wchar_t sysDir[MAX_PATH];
        UINT len = GetSystemDirectoryW(sysDir, MAX_PATH - 16);
        if (len > 0 && len < MAX_PATH - 16) {
            const wchar_t suffix[] = L"\\version.dll";
            for (UINT i = 0; i < (sizeof(suffix) / sizeof(wchar_t)); ++i) {
                sysDir[len + i] = suffix[i];
            }
            g_realVersion = LoadLibraryW(sysDir);
            if (g_realVersion) {
                for (int i = 0; i < 17; ++i) {
                    g_realVersionProcs[i] = GetProcAddress(g_realVersion, kExportNames[i]);
                }
            }
        }
        InterlockedExchange(&g_versionInitState, 2);
    } else {
        while (InterlockedCompareExchange(&g_versionInitState, 2, 2) != 2) {
            Sleep(0);
        }
    }
}

// 通用汇编转发宏：严格遵守 Win64 ABI（16字节栈对齐 + 32字节 shadow space），完整保留参数后尾跳转
#define DEFINE_PROXY(name, idx) \
__attribute__((naked)) void Proxy_##name(void) { \
    __asm__ __volatile__ ( \
        "movq g_realVersionProcs+" #idx "*8(%%rip), %%rax\n\t" \
        "testq %%rax, %%rax\n\t" \
        "jnz 1f\n\t" \
        "subq $0x48, %%rsp\n\t" \
        "movq %%rcx, 0x20(%%rsp)\n\t" \
        "movq %%rdx, 0x28(%%rsp)\n\t" \
        "movq %%r8,  0x30(%%rsp)\n\t" \
        "movq %%r9,  0x38(%%rsp)\n\t" \
        "call EnsureRealVersionLoaded\n\t" \
        "movq 0x20(%%rsp), %%rcx\n\t" \
        "movq 0x28(%%rsp), %%rdx\n\t" \
        "movq 0x30(%%rsp), %%r8\n\t" \
        "movq 0x38(%%rsp), %%r9\n\t" \
        "addq $0x48, %%rsp\n\t" \
        "movq g_realVersionProcs+" #idx "*8(%%rip), %%rax\n\t" \
        "testq %%rax, %%rax\n\t" \
        "jz 2f\n\t" \
        "1:\n\t" \
        "jmp *%%rax\n\t" \
        "2:\n\t" \
        "xorl %%eax, %%eax\n\t" \
        "ret\n\t" \
        ::: \
    ); \
}

DEFINE_PROXY(GetFileVersionInfoA, 0)
DEFINE_PROXY(GetFileVersionInfoByHandle, 1)
DEFINE_PROXY(GetFileVersionInfoExA, 2)
DEFINE_PROXY(GetFileVersionInfoExW, 3)
DEFINE_PROXY(GetFileVersionInfoSizeA, 4)
DEFINE_PROXY(GetFileVersionInfoSizeExA, 5)
DEFINE_PROXY(GetFileVersionInfoSizeExW, 6)
DEFINE_PROXY(GetFileVersionInfoSizeW, 7)
DEFINE_PROXY(GetFileVersionInfoW, 8)
DEFINE_PROXY(VerFindFileA, 9)
DEFINE_PROXY(VerFindFileW, 10)
DEFINE_PROXY(VerInstallFileA, 11)
DEFINE_PROXY(VerInstallFileW, 12)
DEFINE_PROXY(VerLanguageNameA, 13)
DEFINE_PROXY(VerLanguageNameW, 14)
DEFINE_PROXY(VerQueryValueA, 15)
DEFINE_PROXY(VerQueryValueW, 16)
