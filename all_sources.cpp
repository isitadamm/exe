// ============================================================================
// all_sources.cpp — Consolidated source bundle
// Split each section into its own file on a Windows machine and build with MSVC.
// Target platform: Windows. Compiler: cl.exe (MSVC).
//
// Section 1: MyEngineTest.cpp   -> cl /MT /O2 /EHsc MyEngineTest.cpp /link /OUT:MyEngineTest.exe
// Section 2: extension.cpp      -> cl /LD /MT /O2 /EHsc extension.cpp /link /OUT:extension.dll
// Section 3: extension.rc       -> rc /fo extension.res extension.rc
// Section 4: host.cpp           -> cl /MT /O2 /EHsc /DUNICODE /D_UNICODE host.cpp extension.res /link /SUBSYSTEM:WINDOWS /OUT:Host.exe
// ============================================================================

// ----------------------------------------------------------------------------
// Section 1: MyEngineTest.cpp
// Stub harness engine. Exports g_luaState and Lua API stubs the extension
// resolves via GetProcAddress. Prints export status and sleeps forever.
// Build: cl /MT /O2 /EHsc MyEngineTest.cpp /link /OUT:MyEngineTest.exe
// ----------------------------------------------------------------------------
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>

extern "C" __declspec(dllexport) void* g_luaState = nullptr;
static int g_dummyState = 0;

extern "C" __declspec(dllexport) void* lua_newthread(void*) {
    printf("lua_newthread\n"); return &g_dummyState;
}
extern "C" __declspec(dllexport) int luaL_loadstring(void*, const char*) {
    printf("luaL_loadstring\n"); return 0;
}
extern "C" __declspec(dllexport) int lua_pcall(void*, int, int, int) {
    printf("lua_pcall\n"); return 0;
}
extern "C" __declspec(dllexport) void lua_setglobal(void*, const char*) {
    printf("lua_setglobal\n");
}
extern "C" __declspec(dllexport) int lua_getglobal(void*, const char*) {
    printf("lua_getglobal\n"); return 0;
}
extern "C" __declspec(dllexport) void lua_createtable(void*, int, int) {
    printf("lua_createtable\n");
}
extern "C" __declspec(dllexport) void lua_setfield(void*, int, const char*) {
    printf("lua_setfield\n");
}
extern "C" __declspec(dllexport) void lua_pushcclosure(void*, int (*)(void*), int) {
    printf("lua_pushcclosure\n");
}
extern "C" __declspec(dllexport) const char* lua_tolstring(void*, int, size_t*) {
    printf("lua_tolstring\n"); return "stub";
}
extern "C" __declspec(dllexport) void lua_pushstring(void*, const char*) {
    printf("lua_pushstring\n");
}

int main() {
    g_luaState = &g_dummyState;
    HMODULE self = GetModuleHandleW(nullptr);
    const char* names[] = {
        "g_luaState","lua_newthread","luaL_loadstring","lua_pcall","lua_setglobal",
        "lua_getglobal","lua_createtable","lua_setfield","lua_pushcclosure",
        "lua_tolstring","lua_pushstring"
    };
    printf("MyEngineTest ready — exports:\n");
    for (auto n : names)
        printf("  %-20s %s\n", n, GetProcAddress(self, n) ? "present" : "MISSING");
    printf("\ng_luaState = %p\nSleeping...\n", g_luaState);
    while (true) Sleep(1000);
    return 0;
}
// ============================================================================
// ----------------------------------------------------------------------------
// Section 2: extension.cpp
// Injected DLL. Resolves the Lua API exports from the target process, installs
// getgenv, then polls F5 and runs a script when pressed.
// Build: cl /LD /MT /O2 /EHsc extension.cpp /link /OUT:extension.dll
// ----------------------------------------------------------------------------
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <string>
#pragma comment(lib, "user32.lib")

struct lua_State;

struct LuaApi {
    lua_State* (__cdecl* lua_newthread)(lua_State*);
    int (__cdecl* luaL_loadstring)(lua_State*, const char*);
    int (__cdecl* lua_pcall)(lua_State*, int, int, int);
    void (__cdecl* lua_setglobal)(lua_State*, const char*);
    int (__cdecl* lua_getglobal)(lua_State*, const char*);
    void (__cdecl* lua_createtable)(lua_State*, int, int);
    void (__cdecl* lua_setfield)(lua_State*, int, const char*);
    void (__cdecl* lua_pushcclosure)(lua_State*, int (__cdecl*)(lua_State*), int);
    const char* (__cdecl* lua_tolstring)(lua_State*, int, size_t*);
    void (__cdecl* lua_pushstring)(lua_State*, const char*);
};

static LuaApi g_api{};
static HMODULE g_engine = nullptr;
static HANDLE g_pollThread = nullptr;
static volatile LONG g_stopping = 0;

static bool ResolveApi(HMODULE module) {
    if (!module) return false;
#define RESOLVE(name) do { \
    g_api.name = reinterpret_cast<decltype(g_api.name)>(GetProcAddress(module, #name)); \
    if (!g_api.name) return false; \
} while (0)
    RESOLVE(lua_newthread);
    RESOLVE(luaL_loadstring);
    RESOLVE(lua_pcall);
    RESOLVE(lua_setglobal);
    RESOLVE(lua_getglobal);
    RESOLVE(lua_createtable);
    RESOLVE(lua_setfield);
    RESOLVE(lua_pushcclosure);
    RESOLVE(lua_tolstring);
    RESOLVE(lua_pushstring);
#undef RESOLVE
    return true;
}

// HARNESS PATH: reads g_luaState export. Swap this body for the scan stub
// when targeting live Roblox (no g_luaState export there).
static lua_State* FindGameState() {
    if (!g_engine) return nullptr;
    auto slot = reinterpret_cast<void**>(GetProcAddress(g_engine, "g_luaState"));
    return slot ? reinterpret_cast<lua_State*>(*slot) : nullptr;
}

static int __cdecl GetGenv(lua_State* state) {
    if (!state) return 0;
    g_api.lua_createtable(state, 0, 0);
    return 1;
}

static bool RunScript(const std::string& source) {
    lua_State* root = FindGameState();
    if (!root) return false;

    lua_State* thread = g_api.lua_newthread(root);
    if (!thread) return false;

    if (g_api.luaL_loadstring(thread, source.c_str()) != 0 ||
        g_api.lua_pcall(thread, 0, 0, 0) != 0) {
        size_t length = 0;
        const char* error = g_api.lua_tolstring(thread, -1, &length);
        const std::wstring wideError = error
            ? std::wstring(error, error + length)
            : L"Unknown Lua error";
        MessageBoxW(nullptr, wideError.c_str(), L"Extension error", MB_OK | MB_ICONERROR);
        return false;
    }
    return true;
}

static DWORD WINAPI PollF5(void*) {
    bool wasDown = false;
    while (InterlockedCompareExchange(&g_stopping, 0, 0) == 0) {
        const bool isDown = (GetAsyncKeyState(VK_F5) & 0x8000) != 0;
        if (isDown && !wasDown)
            RunScript("print('extension loaded')");
        wasDown = isDown;
        Sleep(25);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_engine = GetModuleHandleW(L"RobloxPlayerBeta.exe");
        if (!g_engine) g_engine = GetModuleHandleW(L"MyEngineTest.exe");
        if (!g_engine || !ResolveApi(g_engine)) return FALSE;

        lua_State* state = FindGameState();
        if (!state) return FALSE;

        g_api.lua_pushcclosure(state, &GetGenv, 0);
        g_api.lua_setglobal(state, "getgenv");

        g_pollThread = CreateThread(nullptr, 0, &PollF5, nullptr, 0, nullptr);
        if (!g_pollThread) return FALSE;
    } else if (reason == DLL_PROCESS_DETACH) {
        InterlockedExchange(&g_stopping, 1);
        if (g_pollThread) CloseHandle(g_pollThread);
    }
    return TRUE;
}
// ============================================================================
// End of Section 2 (extension.cpp)
// ============================================================================
// ----------------------------------------------------------------------------
// Section 3: extension.rc
// Resource script embedding extension.dll as IDR_EXTENSION_DLL RCDATA.
// Build: rc /fo extension.res extension.rc
// ----------------------------------------------------------------------------
// IDR_EXTENSION_DLL RCDATA "extension.dll"
// (write this line to a file named extension.rc)
// ============================================================================
// End of Section 3 (extension.rc)
// ============================================================================

// ----------------------------------------------------------------------------
// Section 4: host.cpp
// Injector. Drops extension.dll from an embedded resource into %TEMP%, finds
// MyEngineTest.exe, and injects via CreateRemoteThread + LoadLibraryW.
// Build: cl /MT /O2 /EHsc /DUNICODE /D_UNICODE host.cpp extension.res /link /SUBSYSTEM:WINDOWS /OUT:Host.exe
// ----------------------------------------------------------------------------
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <string>
#include <vector>
#pragma comment(lib, "user32.lib")

#define IDR_EXTENSION_DLL 101

static std::vector<BYTE> LoadEmbeddedDll() {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_EXTENSION_DLL), RT_RCDATA);
    if (!res) return {};
    DWORD size = SizeofResource(nullptr, res);
    HGLOBAL data = LoadResource(nullptr, res);
    if (!data || !size) return {};
    BYTE* ptr = (BYTE*)LockResource(data);
    return std::vector<BYTE>(ptr, ptr + size);
}

static std::wstring DropDll(const std::vector<BYTE>& bytes) {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%sanon_%08X.dll", tmp, GetTickCount());
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"";
    DWORD written = 0;
    WriteFile(f, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    CloseHandle(f);
    return path;
}

static DWORD FindTarget() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (!_wcsicmp(pe.szExeFile, L"MyEngineTest.exe")) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

static bool Inject(DWORD pid, const std::wstring& dllPath) {
    HANDLE proc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!proc) return false;
    size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    void* remote = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) { CloseHandle(proc); return false; }
    if (!WriteProcessMemory(proc, remote, dllPath.c_str(), bytes, nullptr)) {
        VirtualFreeEx(proc, remote, 0, MEM_RELEASE); CloseHandle(proc); return false;
    }
    auto loadLib = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(proc, nullptr, 0, loadLib, remote, 0, nullptr);
    if (!th) { VirtualFreeEx(proc, remote, 0, MEM_RELEASE); CloseHandle(proc); return false; }
    WaitForSingleObject(th, 10000);
    CloseHandle(th);
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    CloseHandle(proc);
    return true;
}

static void CleanupLater(const std::wstring& path) {
    CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        Sleep(5000); DeleteFileW((const wchar_t*)p); return 0;
    }, (LPVOID)path.c_str(), 0, nullptr);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    DWORD pid = FindTarget();
    if (!pid) { MessageBoxA(nullptr, "MyEngineTest.exe not running. Start the harness first.", "Host", MB_ICONERROR); return 1; }
    auto dll = LoadEmbeddedDll();
    if (dll.empty()) { MessageBoxA(nullptr, "Embedded DLL missing. Link with extension.res.", "Host", MB_ICONERROR); return 2; }
    std::wstring dropped = DropDll(dll);
    if (dropped.empty()) { MessageBoxA(nullptr, "Failed to drop DLL to %TEMP%.", "Host", MB_ICONERROR); return 3; }
    if (!Inject(pid, dropped)) {
        MessageBoxA(nullptr, "Injection failed.", "Host", MB_ICONERROR);
        DeleteFileW(dropped.c_str()); return 4;
    }
    CleanupLater(dropped);
    MessageBoxA(nullptr, "Injected. Press F5 in the harness window.", "Host", MB_ICONINFORMATION);
    return 0;
}
// ============================================================================
// End of Section 4 (host.cpp)
// End of all_sources.cpp
// ============================================================================
// End of Section 1 (MyEngineTest.cpp)
// ============================================================================