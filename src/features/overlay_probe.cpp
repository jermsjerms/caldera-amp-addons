#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include "../core/known_hash.h"

bool Sha256File(const wchar_t* path, char out[65], unsigned long* err);

namespace {
SRWLOCK g_lock = SRWLOCK_INIT;
void Log(const char* text) {
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!n || n >= MAX_PATH - 40) return;
    wcscat(dir, L"\\caldera-addons");
    CreateDirectoryW(dir, nullptr);
    _snwprintf(path, MAX_PATH - 1, L"%ls\\addon.log", dir);
    path[MAX_PATH - 1] = 0;
    AcquireSRWLockExclusive(&g_lock);
    if (FILE* f = _wfopen(path, L"a")) { fprintf(f, "%s\n", text); fclose(f); }
    ReleaseSRWLockExclusive(&g_lock);
}
bool Verified() {
    static const bool ok = [] {
        wchar_t exe[MAX_PATH]; char hex[65] = {0}; unsigned long e = 0;
        DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        return n && n < MAX_PATH && Sha256File(exe, hex, &e) && strcmp(hex, KNOWN_EXE_SHA256) == 0;
    }();
    return ok;
}
unsigned long long Fnv(const void* p, size_t n) {
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) h = (h ^ ((const unsigned char*)p)[i]) * 1099511628211ULL;
    return h;
}
struct Tag { unsigned long long hash; int id; bool overlay; char entry[24]; };
Tag g_tags[512]; volatile LONG g_tagCount = 0;
const GUID kTag = {0x6b1d2c31, 0x52aa, 0x4f0e, {0x9a, 0x11, 0x3c, 0x77, 0x10, 0x2e, 0x8d, 0x41}};

bool Has(const void* src, size_t len, const char* word) {
    size_t w = strlen(word);
    for (size_t i = 0; src && i + w <= len; i++) if (memcmp((const char*)src + i, word, w) == 0) return true;
    return false;
}

decltype(&D3DCompile) oCompile = nullptr;
HRESULT WINAPI hCompile(LPCVOID src, SIZE_T len, LPCSTR name, const D3D_SHADER_MACRO* defs, ID3DInclude* inc, LPCSTR entry, LPCSTR target, UINT f1, UINT f2, ID3DBlob** code, ID3DBlob** errs) {
    HRESULT hr = oCompile(src, len, name, defs, inc, entry, target, f1, f2, code, errs);
    if (SUCCEEDED(hr) && code && *code && Verified()) {
        bool overlay = Has(src, len, "rect") && Has(src, len, "params");
        LONG i = InterlockedIncrement(&g_tagCount) - 1;
        if (i < 512) {
            Tag& t = g_tags[i];
            t.id = i; t.overlay = overlay;
            strncpy(t.entry, entry ? entry : "?", sizeof(t.entry) - 1);
            t.hash = Fnv((*code)->GetBufferPointer(), (*code)->GetBufferSize());
        }
    }
    return hr;
}

void TagShader(ID3D11DeviceChild* s, const void* code, SIZE_T n) {
    unsigned long long h = Fnv(code, n);
    LONG count = g_tagCount < 512 ? g_tagCount : 512;
    for (LONG i = 0; i < count; i++)
        if (g_tags[i].hash == h) {
            s->SetPrivateData(kTag, sizeof(Tag), &g_tags[i]);
            return;
        }
}

typedef HRESULT(STDMETHODCALLTYPE* CreateVS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11VertexShader**);
typedef HRESULT(STDMETHODCALLTYPE* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
typedef void(STDMETHODCALLTYPE* Draw_t)(ID3D11DeviceContext*, UINT, UINT);
typedef void(STDMETHODCALLTYPE* DrawIndexed_t)(ID3D11DeviceContext*, UINT, UINT, INT);
typedef void(STDMETHODCALLTYPE* DrawInstanced_t)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
typedef void(STDMETHODCALLTYPE* DrawIndexedInstanced_t)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
CreateVS_t oVS; CreatePS_t oPS;

HRESULT STDMETHODCALLTYPE hVS(ID3D11Device* d, const void* c, SIZE_T n, ID3D11ClassLinkage* l, ID3D11VertexShader** out) {
    HRESULT hr = oVS(d, c, n, l, out);
    if (SUCCEEDED(hr) && out && *out) TagShader(*out, c, n);
    return hr;
}
HRESULT STDMETHODCALLTYPE hPS(ID3D11Device* d, const void* c, SIZE_T n, ID3D11ClassLinkage* l, ID3D11PixelShader** out) {
    HRESULT hr = oPS(d, c, n, l, out);
    if (SUCCEEDED(hr) && out && *out) TagShader(*out, c, n);
    return hr;
}

template <class T> void Swap(void* obj, int index, T hook, T& original) {
    void** vt = *(void***)obj;
    if (vt[index] == (void*)hook) return;
    DWORD old;
    if (!VirtualProtect(&vt[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) return;
    original = (T)vt[index];
    vt[index] = (void*)hook;
    VirtualProtect(&vt[index], sizeof(void*), old, &old);
}

#include "draw_minhook.inl"
PFN_D3D11_CREATE_DEVICE oCreateDevice = nullptr;
HRESULT WINAPI hCreateDevice(IDXGIAdapter* a, D3D_DRIVER_TYPE t, HMODULE sw, UINT flags, const D3D_FEATURE_LEVEL* lv, UINT n, UINT sdk, ID3D11Device** dev, D3D_FEATURE_LEVEL* got, ID3D11DeviceContext** ctx) {
    HRESULT hr = oCreateDevice(a, t, sw, flags, lv, n, sdk, dev, got, ctx);
    if (SUCCEEDED(hr) && dev && *dev && Verified()) {
        ID3D11DeviceContext* c = nullptr; (*dev)->GetImmediateContext(&c);
        Swap(*dev, 12, (CreateVS_t)hVS, oVS);
        Swap(*dev, 15, (CreatePS_t)hPS, oPS);
        if (c) { c->AddRef(); CloseHandle(CreateThread(nullptr, 0, MonitorDraws, c, 0, nullptr)); }
        Log("device hooked");
    }
    return hr;
}

bool PatchImport(const char* func, void* hook, void** original) {
    BYTE* base = (BYTE*)GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; imp++) {
        if (!imp->OriginalFirstThunk) continue;
        auto names = (IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk);
        auto addrs = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, addrs++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto by = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((const char*)by->Name, func) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&addrs->u1.Function, sizeof(void*), PAGE_READWRITE, &old)) return false;
            *original = (void*)addrs->u1.Function;
            addrs->u1.Function = (ULONG_PTR)hook;
            VirtualProtect(&addrs->u1.Function, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}
}

void InstallOverlayProbe() {
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    const wchar_t* base = wcsrchr(exe, L'\\');
    if (!base || _wcsicmp(base + 1, L"caldera-amp.exe") != 0) return;
    PatchImport("D3D11CreateDevice", (void*)hCreateDevice, (void**)&oCreateDevice);
    PatchImport("D3DCompile", (void*)hCompile, (void**)&oCompile);
}
