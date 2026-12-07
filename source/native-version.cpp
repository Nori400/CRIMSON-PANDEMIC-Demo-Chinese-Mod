#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdexcept>

DWORD WINAPI InitializeCrimsonChinese(void* module);

namespace {
HMODULE SystemVersion() {
    static HMODULE system = [] {
        wchar_t path[MAX_PATH];
        UINT length = GetSystemDirectoryW(path, MAX_PATH);
        if (!length || length >= MAX_PATH - 13) return HMODULE{};
        lstrcatW(path, L"\\version.dll");
        return LoadLibraryW(path);
    }();
    return system;
}
}

#define FORWARD(result, name, signature, args) \
    extern "C" result WINAPI Crimson_##name signature { \
        using Function = result (WINAPI*) signature; \
        static auto original = reinterpret_cast<Function>(GetProcAddress(SystemVersion(), #name)); \
        if (!original) { SetLastError(ERROR_PROC_NOT_FOUND); return 0; } \
        return original args; \
    }

FORWARD(BOOL, GetFileVersionInfoA, (LPCSTR a,DWORD b,DWORD c,LPVOID d), (a,b,c,d))
FORWARD(BOOL, GetFileVersionInfoW, (LPCWSTR a,DWORD b,DWORD c,LPVOID d), (a,b,c,d))
FORWARD(BOOL, GetFileVersionInfoByHandle, (DWORD a,HANDLE b,DWORD c,LPVOID d), (a,b,c,d))
FORWARD(BOOL, GetFileVersionInfoExA, (DWORD a,LPCSTR b,DWORD c,DWORD d,LPVOID e), (a,b,c,d,e))
FORWARD(BOOL, GetFileVersionInfoExW, (DWORD a,LPCWSTR b,DWORD c,DWORD d,LPVOID e), (a,b,c,d,e))
FORWARD(DWORD, GetFileVersionInfoSizeA, (LPCSTR a,LPDWORD b), (a,b))
FORWARD(DWORD, GetFileVersionInfoSizeW, (LPCWSTR a,LPDWORD b), (a,b))
FORWARD(DWORD, GetFileVersionInfoSizeExA, (DWORD a,LPCSTR b,LPDWORD c), (a,b,c))
FORWARD(DWORD, GetFileVersionInfoSizeExW, (DWORD a,LPCWSTR b,LPDWORD c), (a,b,c))
FORWARD(DWORD, VerFindFileA, (DWORD a,LPCSTR b,LPCSTR c,LPCSTR d,LPSTR e,PUINT f,LPSTR g,PUINT h), (a,b,c,d,e,f,g,h))
FORWARD(DWORD, VerFindFileW, (DWORD a,LPCWSTR b,LPCWSTR c,LPCWSTR d,LPWSTR e,PUINT f,LPWSTR g,PUINT h), (a,b,c,d,e,f,g,h))
FORWARD(DWORD, VerInstallFileA, (DWORD a,LPCSTR b,LPCSTR c,LPCSTR d,LPCSTR e,LPCSTR f,LPSTR g,PUINT h), (a,b,c,d,e,f,g,h))
FORWARD(DWORD, VerInstallFileW, (DWORD a,LPCWSTR b,LPCWSTR c,LPCWSTR d,LPCWSTR e,LPCWSTR f,LPWSTR g,PUINT h), (a,b,c,d,e,f,g,h))
FORWARD(DWORD, VerLanguageNameA, (DWORD a,LPSTR b,DWORD c), (a,b,c))
FORWARD(DWORD, VerLanguageNameW, (DWORD a,LPWSTR b,DWORD c), (a,b,c))
FORWARD(BOOL, VerQueryValueA, (LPCVOID a,LPCSTR b,LPVOID* c,PUINT d), (a,b,c,d))
FORWARD(BOOL, VerQueryValueW, (LPCVOID a,LPCWSTR b,LPVOID* c,PUINT d), (a,b,c,d))

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (auto thread = CreateThread(nullptr, 0, InitializeCrimsonChinese, instance, 0, nullptr)) CloseHandle(thread);
    }
    return TRUE;
}
