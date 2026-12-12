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