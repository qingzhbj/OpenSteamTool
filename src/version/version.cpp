// version.dll hijack - primary loader DLL placed alongside Steam.
//
// steam.exe imports VerQueryValueW from VERSION.dll, so this DLL is mapped
// into the process very early and reliably — before steamui.dll is loaded and
// relocated. That makes it the correct injection point.
//
// The old dwmapi.dll hijack is NOT usable: SteamUI.dll imports
// DwmSetWindowAttribute from dwmapi.dll, and injecting from there lands inside
// steamui.dll's own import-resolution window. The hook gets overwritten when
// steamui.dll is finalized/reloaded, producing 0xc0000005 in
// steamui.dll_unloaded ("VGUI_Setup failed"). dwmapi.dll is therefore a pure
// proxy with no injection, and version.dll is the sole injection point.

#include <windows.h>
#include <cstring>
#include <stdio.h>

// Real version.dll function pointers (forwarded via .def exports below).
static HMODULE g_hRealVersion = nullptr;

typedef BOOL    (WINAPI* GetFileVersionInfoA_t)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL    (WINAPI* GetFileVersionInfoW_t)(LPCWSTR, DWORD, DWORD, LPVOID);
typedef DWORD   (WINAPI* GetFileVersionInfoSizeA_t)(LPCSTR, LPDWORD);
typedef DWORD   (WINAPI* GetFileVersionInfoSizeW_t)(LPCWSTR, LPDWORD);
typedef BOOL    (WINAPI* VerQueryValueA_t)(LPCVOID, LPCSTR, LPVOID*, PUINT);
typedef BOOL    (WINAPI* VerQueryValueW_t)(LPCVOID, LPCWSTR, LPVOID*, PUINT);

static GetFileVersionInfoA_t     p_GetFileVersionInfoA = nullptr;
static GetFileVersionInfoW_t     p_GetFileVersionInfoW = nullptr;
static GetFileVersionInfoSizeA_t p_GetFileVersionInfoSizeA = nullptr;
static GetFileVersionInfoSizeW_t p_GetFileVersionInfoSizeW = nullptr;
static VerQueryValueA_t          p_VerQueryValueA = nullptr;
static VerQueryValueW_t          p_VerQueryValueW = nullptr;

static void LoadReal() {
    if (g_hRealVersion) return;
    char sysdir[MAX_PATH];
    GetSystemDirectoryA(sysdir, MAX_PATH);
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\version.dll", sysdir);
    g_hRealVersion = LoadLibraryA(path);
    if (!g_hRealVersion) return;
    p_GetFileVersionInfoA     = (GetFileVersionInfoA_t)GetProcAddress(g_hRealVersion, "GetFileVersionInfoA");
    p_GetFileVersionInfoW     = (GetFileVersionInfoW_t)GetProcAddress(g_hRealVersion, "GetFileVersionInfoW");
    p_GetFileVersionInfoSizeA = (GetFileVersionInfoSizeA_t)GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeA");
    p_GetFileVersionInfoSizeW = (GetFileVersionInfoSizeW_t)GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeW");
    p_VerQueryValueA          = (VerQueryValueA_t)GetProcAddress(g_hRealVersion, "VerQueryValueA");
    p_VerQueryValueW          = (VerQueryValueW_t)GetProcAddress(g_hRealVersion, "VerQueryValueW");
}

// Forwarders — resolved to the real system version.dll on first call.
extern "C" {

BOOL WINAPI GetFileVersionInfoA(LPCSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    LoadReal();
    return p_GetFileVersionInfoA ? p_GetFileVersionInfoA(lptstrFilename, dwHandle, dwLen, lpData) : FALSE;
}
BOOL WINAPI GetFileVersionInfoW(LPCWSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    LoadReal();
    return p_GetFileVersionInfoW ? p_GetFileVersionInfoW(lptstrFilename, dwHandle, dwLen, lpData) : FALSE;
}
DWORD WINAPI GetFileVersionInfoSizeA(LPCSTR lptstrFilename, LPDWORD lpdwHandle) {
    LoadReal();
    return p_GetFileVersionInfoSizeA ? p_GetFileVersionInfoSizeA(lptstrFilename, lpdwHandle) : 0;
}
DWORD WINAPI GetFileVersionInfoSizeW(LPCWSTR lptstrFilename, LPDWORD lpdwHandle) {
    LoadReal();
    return p_GetFileVersionInfoSizeW ? p_GetFileVersionInfoSizeW(lptstrFilename, lpdwHandle) : 0;
}
BOOL WINAPI VerQueryValueA(LPCVOID pBlock, LPCSTR lpSubBlock, LPVOID* lplpBuffer, PUINT puLen) {
    LoadReal();
    return p_VerQueryValueA ? p_VerQueryValueA(pBlock, lpSubBlock, lplpBuffer, puLen) : FALSE;
}
BOOL WINAPI VerQueryValueW(LPCVOID pBlock, LPCWSTR lpSubBlock, LPVOID* lplpBuffer, PUINT puLen) {
    LoadReal();
    return p_VerQueryValueW ? p_VerQueryValueW(pBlock, lpSubBlock, lplpBuffer, puLen) : FALSE;
}

} // extern "C"

// Deferred injection to avoid holding the loader lock during PROCESS_ATTACH.
static DWORD WINAPI InjectToolThread(LPVOID) {
    char exe[MAX_PATH];
    if (GetModuleFileNameA(NULL, exe, MAX_PATH)) {
        const char* n = strrchr(exe, '\\');
        n = n ? n + 1 : exe;
        if (_stricmp(n, "steam.exe") != 0) return 0;
    }
    LoadLibraryA("OpenSteamTool.dll");
    return 0;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        HANDLE th = CreateThread(nullptr, 0, InjectToolThread, nullptr, 0, nullptr);
        if (th) CloseHandle(th);
    }
    return TRUE;
}
