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