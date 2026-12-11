#ifndef WIN32_MIN_H
#define WIN32_MIN_H

#include <stdint.h>
#include <stddef.h>

typedef int            BOOL;
typedef unsigned int   UINT;
typedef unsigned long  DWORD;
typedef long           LONG;
typedef unsigned short WORD;
typedef void*          HANDLE;
typedef void*          HMODULE;
typedef void*          HINSTANCE;
typedef void*          HWND;
typedef void*          LPVOID;
typedef const void*    LPCVOID;
typedef const char*    LPCSTR;
typedef char*          LPSTR;
typedef const wchar_t* LPCWSTR;
typedef wchar_t*       LPWSTR;
typedef intptr_t (__stdcall *FARPROC)(void);

#define WINAPI   __stdcall
#define TRUE     1
#define FALSE    0
#define MAX_PATH 260

#define DLL_PROCESS_ATTACH 1
#define DLL_PROCESS_DETACH 0

#define PAGE_READWRITE         0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define MEM_COMMIT             0x1000
#define MEM_RESERVE            0x2000
#define MEM_RELEASE            0x8000

// Virtual-Key 常量
#define VK_TAB        0x09
#define VK_PAUSE      0x13
#define VK_CAPITAL    0x14
#define VK_SPACE      0x20
#define VK_PRIOR      0x21
#define VK_NEXT       0x22
#define VK_END        0x23
#define VK_HOME       0x24
#define VK_INSERT     0x2D
#define VK_DELETE     0x2E
#define VK_NUMPAD0    0x60
#define VK_F1         0x70
#define VK_F8         0x77
#define VK_NUMLOCK    0x90
#define VK_SCROLL     0x91
#define VK_OEM_PLUS   0xBB
#define VK_OEM_MINUS  0xBD
#define VK_OEM_3      0xC0

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

#define DLLIMP __declspec(dllimport)

#define GENERIC_WRITE          0x40000000UL
#define FILE_SHARE_READ        0x00000001UL
#define FILE_SHARE_WRITE       0x00000002UL
#define CREATE_ALWAYS          2UL
#define OPEN_ALWAYS            4UL
#define FILE_ATTRIBUTE_NORMAL  0x00000080UL
#define FILE_END               2UL
#define INVALID_HANDLE_VALUE   ((HANDLE)(intptr_t)-1)

// kernel32.dll
DLLIMP UINT    WINAPI GetSystemDirectoryW(LPWSTR lpBuffer, UINT uSize);
DLLIMP HMODULE WINAPI LoadLibraryW(LPCWSTR lpLibFileName);
DLLIMP FARPROC WINAPI GetProcAddress(HMODULE hModule, LPCSTR lpProcName);
DLLIMP HMODULE WINAPI GetModuleHandleA(LPCSTR lpModuleName);
DLLIMP DWORD   WINAPI GetModuleFileNameA(HMODULE hModule, LPSTR lpFilename, DWORD nSize);
DLLIMP BOOL    WINAPI DisableThreadLibraryCalls(HMODULE hLibModule);
DLLIMP HANDLE  WINAPI GetCurrentProcess(void);
DLLIMP DWORD   WINAPI GetCurrentProcessId(void);
DLLIMP DWORD   WINAPI GetLastError(void);
DLLIMP void    WINAPI Sleep(DWORD dwMilliseconds);
DLLIMP void    WINAPI GetLocalTime(SYSTEMTIME* lpSystemTime);
DLLIMP BOOL    WINAPI Beep(DWORD dwFreq, DWORD dwDuration);
DLLIMP BOOL    WINAPI VirtualProtect(LPVOID lpAddress, size_t dwSize, DWORD flNewProtect, DWORD* lpflOldProtect);
DLLIMP LPVOID  WINAPI VirtualAlloc(LPVOID lpAddress, size_t dwSize, DWORD flAllocationType, DWORD flProtect);
DLLIMP BOOL    WINAPI VirtualFree(LPVOID lpAddress, size_t dwSize, DWORD dwFreeType);
DLLIMP BOOL    WINAPI FlushInstructionCache(HANDLE hProcess, LPCVOID lpBaseAddress, size_t dwSize);
DLLIMP UINT    WINAPI GetPrivateProfileIntA(LPCSTR lpAppName, LPCSTR lpKeyName, int nDefault, LPCSTR lpFileName);
DLLIMP DWORD   WINAPI GetPrivateProfileStringA(LPCSTR lpAppName, LPCSTR lpKeyName, LPCSTR lpDefault,
                                               LPSTR lpReturnedString, DWORD nSize, LPCSTR lpFileName);
DLLIMP HANDLE  WINAPI CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                                  LPVOID lpSecurityAttributes, DWORD dwCreationDisposition,
                                  DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
DLLIMP DWORD   WINAPI SetFilePointer(HANDLE hFile, LONG lDistanceToMove, LONG* lpDistanceToMoveHigh, DWORD dwMoveMethod);
DLLIMP BOOL    WINAPI WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
                                DWORD* lpNumberOfBytesWritten, LPVOID lpOverlapped);
DLLIMP BOOL    WINAPI CloseHandle(HANDLE hObject);

// user32.dll
DLLIMP short   WINAPI GetAsyncKeyState(int vKey);
DLLIMP HWND    WINAPI GetForegroundWindow(void);
DLLIMP DWORD   WINAPI GetWindowThreadProcessId(HWND hWnd, DWORD* lpdwProcessId);
DLLIMP int     __cdecl wsprintfA(LPSTR lpOut, LPCSTR lpFmt, ...);
DLLIMP int     WINAPI wvsprintfA(LPSTR lpOut, LPCSTR lpFmt, char* arglist);

// 原子操作封装
static inline LONG InterlockedCompareExchange(volatile LONG* dst, LONG exch, LONG cmp) {
    return __sync_val_compare_and_swap(dst, cmp, exch);
}

static inline LONG InterlockedExchange(volatile LONG* dst, LONG val) {
    return __atomic_exchange_n(dst, val, __ATOMIC_SEQ_CST);
}

#endif // WIN32_MIN_H
