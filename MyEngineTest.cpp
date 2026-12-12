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
}