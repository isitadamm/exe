# Build Instructions (MSVC on Windows)

These sources target **Windows only** (`Windows.h`, `WinMain`, `__declspec(dllexport)`, `.rc` resources). They must be built with the Microsoft C++ compiler (`cl.exe`) from Visual Studio / Build Tools. This sandbox is Linux-only and has no `cl.exe`, MinGW, Wine, or root access, so Windows PE binaries could not be produced here — run the commands below on a Windows machine.

## Prerequisites
- Visual Studio or Build Tools with the "Desktop development with C++" workload.
- A "x64 Native Tools Command Prompt for VS" (or run `vcvars64.bat`).

## Build order

### 1) Harness target (MyEngineTest.exe)
A stub engine that exports `g_luaState` and the Lua API functions the extension resolves via `GetProcAddress`.

```
cl /MT /O2 /EHsc MyEngineTest.cpp /link /OUT:MyEngineTest.exe
```

### 2) Extension DLL (extension.dll)
The injected DLL. It resolves the Lua API exports from the target process and installs `getgenv`, then polls F5.

```
cl /LD /MT /O2 /EHsc extension.cpp /link /OUT:extension.dll
```

### 3) Host injector (Host.exe)
Drops `extension.dll` from an embedded resource into `%TEMP%`, finds `MyEngineTest.exe`, and injects via `CreateRemoteThread` + `LoadLibraryW`.

First compile the resource script:
```
rc /fo extension.res extension.rc
```
Then link the host:
```
cl /MT /O2 /EHsc /DUNICODE /D_UNICODE host.cpp extension.res /link /SUBSYSTEM:WINDOWS /OUT:Host.exe
```

The combined steps are scripted in `build.bat` and `build_harness.bat` (already present).

## How to run
1. Start `MyEngineTest.exe` (it prints its exports and sleeps).
2. Run `Host.exe` — it will report "Injected. Press F5 in the harness window."
3. Switch to the `MyEngineTest.exe` console window and press **F5**. The extension prints `lua_newthread`, `luaL_loadstring`, `lua_pcall`, `lua_setglobal`, `lua_pushcclosure`, `lua_createtable` etc. to the harness console.

## Notes
- `Host.exe` embeds `extension.dll` as `IDR_EXTENSION_DLL` RCDATA; `extension.res` must be linked in, otherwise injection reports "Embedded DLL missing."
- The DLL targets `RobloxPlayerBeta.exe` first, falling back to `MyEngineTest.exe`; swap `FindGameState()` for a memory scanner when targeting a process without a `g_luaState` export.
- Dropped DLL is deleted from `%TEMP%` ~5 seconds after injection.