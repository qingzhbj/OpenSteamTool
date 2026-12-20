#include <windows.h>
#include <stdio.h>

// dwmapi.dll hijack - PURE PROXY ONLY.
// SteamUI.dll imports exactly one symbol: DwmSetWindowAttribute.
//
// This DLL does NOT inject OpenSteamTool.dll. Injection is handled solely by
// xinput1_4.dll, which Steam maps after steamui.dll has finished loading and
// relocating. Injecting from dwmapi.dll happens too early: Steam's loader maps
// dwmapi during steamui.dll's own import resolution, so a hook installed from
// that thread lands on instructions that get overwritten when steamui.dll is
// finalized, causing 0xc0000005 in steamui.dll_unloaded ("VGUI_Setup failed").
//
// Forwarding the call to the real system dwmapi.dll is done lazily to avoid
// holding the loader lock, but no OpenSteamTool load ever happens here.

static HMODULE g_real = nullptr;
typedef HRESULT (WINAPI* FnDwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
static FnDwmSetWindowAttribute pDwmSetWindowAttribute = nullptr;

static void LoadReal() {
    if (g_real) return;
    char sysdir[MAX_PATH];
    GetSystemDirectoryA(sysdir, MAX_PATH);
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\dwmapi.dll", sysdir);
    g_real = LoadLibraryA(path);
    if (g_real)
        pDwmSetWindowAttribute =
            (FnDwmSetWindowAttribute)GetProcAddress(g_real, "DwmSetWindowAttribute");
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, PVOID) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h);
    return TRUE;
}

extern "C" __declspec(dllexport)
HRESULT WINAPI DwmSetWindowAttribute(HWND hwnd, DWORD attr, LPCVOID pv, DWORD cb) {
    LoadReal();
    if (pDwmSetWindowAttribute)
        return pDwmSetWindowAttribute(hwnd, attr, pv, cb);
    return E_FAIL;
}
