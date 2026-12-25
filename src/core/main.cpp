#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include "known_hash.h"

static FILE* OpenLog() {
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!n || n >= MAX_PATH - 40) return nullptr;
    wcscat(dir, L"\\caldera-addons");
    CreateDirectoryW(dir, nullptr);
    _snwprintf(path, MAX_PATH - 1, L"%ls\\addon.log", dir);
    path[MAX_PATH - 1] = 0;
    return _wfopen(path, L"a");
}

bool Sha256File(const wchar_t* path, char out[65], unsigned long* err) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) { *err = GetLastError(); return false; }
    BCRYPT_HASH_HANDLE h = nullptr;
    NTSTATUS s = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, nullptr, 0, nullptr, 0, 0);
    static unsigned char buf[65536];
    DWORD got = 0;
    BOOL read = TRUE;
    while (s >= 0 && (read = ReadFile(f, buf, sizeof(buf), &got, nullptr)) && got)
        s = BCryptHashData(h, buf, got, 0);
    if (!read) *err = GetLastError();
    unsigned char d[32];
    if (s >= 0 && read) s = BCryptFinishHash(h, d, sizeof(d), 0);
    if (s < 0) *err = (unsigned long)s;
    if (h) BCryptDestroyHash(h);
    CloseHandle(f);
    if (s < 0 || !read) return false;
    for (int i = 0; i < 32; i++) sprintf(out + i * 2, "%02x", d[i]);
    return true;
}

static DWORD WINAPI Worker(LPVOID) {
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) return 0;
    const wchar_t* base = wcsrchr(exe, L'\\');
    if (!base || _wcsicmp(base + 1, L"caldera-amp.exe") != 0) return 0;
    FILE* log = OpenLog();
    if (!log) return 0;
    char utf8[MAX_PATH * 3] = {0};
    WideCharToMultiByte(CP_UTF8, 0, exe, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(log, "%04d-%02d-%02d %02d:%02d:%02d start pid=%lu exe=%s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, GetCurrentProcessId(), utf8);
    fflush(log);
    char hex[65] = {0};
    unsigned long err = 0;
    if (Sha256File(exe, hex, &err))
        fprintf(log, "sha256=%s known=%s\n", hex, strcmp(hex, KNOWN_EXE_SHA256) == 0 ? "match" : "MISMATCH");
    else
        fprintf(log, "sha256 failed error=0x%08lx\n", err);
    fclose(log);
    return 0;
}

void InstallOverlayProbe();
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        InstallOverlayProbe();
        HANDLE th = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (th) CloseHandle(th);
    }
    return TRUE;
}
