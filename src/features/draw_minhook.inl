#include <MinHook.h>
#include <math.h>
void LogHook(int slot, int variant, void* addr, int status) {
    char line[120]; snprintf(line, sizeof(line), "minhook slot=%d variant=%d status=%d", slot, variant, status); Log(line);
}
volatile LONG g_pos = 0, g_size = 0;
const float kSizes[4] = {1.0f, 0.8f, 0.6f, 0.4f};
bool CfgPath(wchar_t* path) {
    wchar_t dir[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!n || n >= MAX_PATH - 40) return false;
    _snwprintf(path, MAX_PATH - 1, L"%ls\\caldera-addons\\overlay.cfg", dir);
    path[MAX_PATH - 1] = 0;
    return true;
}
DWORD WINAPI Keys(LPVOID) {
    wchar_t path[MAX_PATH]; bool have = CfgPath(path);
    if (have) if (FILE* f = _wfopen(path, L"r")) { int p = 0, s = 0; if (fscanf(f, "%d %d", &p, &s) == 2 && p >= 0 && p <= 9 && s >= 0 && s <= 3) { g_pos = p; g_size = s; } fclose(f); }
    bool downM = false, downS = false;
    for (;;) {
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        bool mods = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
        bool m = mods && (GetAsyncKeyState('M') & 0x8000);
        bool s = mods && (GetAsyncKeyState('S') & 0x8000);
        bool changed = false;
        if (m && !downM) { g_pos = (g_pos + 1) % 10; changed = true; }
        if (s && !downS) { g_size = (g_size + 1) % 4; changed = true; }
        downM = m; downS = s;
        if (changed) {
            char line[80]; snprintf(line, sizeof(line), "layout pos=%ld size=%.2f", g_pos, kSizes[g_size]); Log(line);
            if (have) if (FILE* f = _wfopen(path, L"w")) { fprintf(f, "%ld %ld", g_pos, g_size); fclose(f); }
        }
        Sleep(15);
    }
}
struct Box { float x0, y0, x1, y1; };
void Grow(Box& a, const Box& b) {
    if (b.x0 < a.x0) a.x0 = b.x0;
    if (b.y0 < a.y0) a.y0 = b.y0;
    if (b.x1 > a.x1) a.x1 = b.x1;
    if (b.y1 > a.y1) a.y1 = b.y1;
}
const Box kEmpty = {1e9f, 1e9f, -1e9f, -1e9f};
template <class F> bool ReadBuffer(ID3D11DeviceContext* c, ID3D11Buffer* src, F use) {
    D3D11_BUFFER_DESC d; src->GetDesc(&d);
    UINT bytes = d.ByteWidth;
    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0; d.StructureByteStride = 0;
    ID3D11Device* dev = nullptr; c->GetDevice(&dev);
    ID3D11Buffer* st = nullptr; bool ok = false;
    if (dev && SUCCEEDED(dev->CreateBuffer(&d, nullptr, &st))) {
        c->CopyResource(st, src);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(c->Map(st, 0, D3D11_MAP_READ, 0, &m))) { use((const char*)m.pData, bytes); c->Unmap(st, 0); ok = true; }
        st->Release();
    }
    if (dev) dev->Release();
    return ok;
}
bool RoundRect(ID3D11DeviceContext* c, Box& out) {
    ID3D11Buffer* cb = nullptr; c->VSGetConstantBuffers(0, 1, &cb);
    if (!cb) return false;
    bool found = false;
    ReadBuffer(c, cb, [&](const char* p, UINT bytes) {
        if (bytes < 32) return;
        const float* f = (const float*)p;
        if (f[6] > f[4] && f[7] > f[5]) { out = {f[4], f[5], f[6], f[7]}; found = true; }
    });
    cb->Release();
    return found;
}
bool VertexBox(ID3D11DeviceContext* c, UINT count, UINT start, Box& out) {
    ID3D11Buffer* vb = nullptr; UINT stride = 0, offset = 0; c->IAGetVertexBuffers(0, 1, &vb, &stride, &offset);
    if (!vb) return false;
    Box b = kEmpty;
    D3D11_BUFFER_DESC d; vb->GetDesc(&d);
    unsigned long long first = offset + (unsigned long long)start * stride;
    unsigned long long len = (unsigned long long)count * stride;
    if (stride >= 8 && count && first + len <= d.ByteWidth) {
        D3D11_BUFFER_DESC sd = {};
        sd.ByteWidth = (UINT)len; sd.Usage = D3D11_USAGE_STAGING; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Device* dev = nullptr; c->GetDevice(&dev);
        ID3D11Buffer* st = nullptr;
        if (dev && SUCCEEDED(dev->CreateBuffer(&sd, nullptr, &st))) {
            D3D11_BOX range = {(UINT)first, 0, 0, (UINT)(first + len), 1, 1};
            c->CopySubresourceRegion(st, 0, 0, 0, 0, vb, 0, &range);
            D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(c->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
                for (UINT i = 0; i < count; i++) {
                    const float* v = (const float*)((const char*)m.pData + (size_t)i * stride);
                    Grow(b, {v[0], v[1], v[0], v[1]});
                }
                c->Unmap(st, 0);
            }
            st->Release();
        }
        if (dev) dev->Release();
    }
    vb->Release();
    if (b.x1 < b.x0) return false;
    out = b;
    return true;
}
bool IsOverlay(ID3D11DeviceContext* c) {
    ID3D11PixelShader* ps = nullptr; c->PSGetShader(&ps, nullptr, nullptr);
    if (!ps) return false;
    Tag t; UINT size = sizeof(Tag);
    bool ok = SUCCEEDED(ps->GetPrivateData(kTag, &size, &t)) && size == sizeof(Tag) && t.overlay;
    ps->Release();
    return ok;
}
thread_local int tDepth = 0;
bool Near(const Box& a, const Box& b, float tol) {
    return fabsf(a.x0 - b.x0) <= tol && fabsf(a.y0 - b.y0) <= tol && fabsf(a.x1 - b.x1) <= tol && fabsf(a.y1 - b.y1) <= tol;
}
void Settle(Box& cur, Box& pending, const Box& next, float H) {
    if (next.x1 <= next.x0) return;
    float tol = H * 0.006f;
    if (cur.x1 > cur.x0 && Near(cur, next, tol)) { pending = kEmpty; return; }
    bool big = cur.x1 <= cur.x0 || !Near(cur, next, H * 0.05f);
    if (big || (pending.x1 > pending.x0 && Near(pending, next, tol))) {
        cur = next; pending = kEmpty;
    } else pending = next;
}
struct SizeState { float W, H, seek; Box art, text; };
SizeState g_states[8]; int g_stateNext = 0;
void SaveState(float W, float H, float seek, const Box& art, const Box& text) {
    if (W <= 0 || art.x1 <= art.x0) return;
    for (int i = 0; i < 8; i++) if (g_states[i].W == W && g_states[i].H == H) { g_states[i] = {W, H, seek, art, text}; return; }
    g_states[g_stateNext] = {W, H, seek, art, text};
    g_stateNext = (g_stateNext + 1) % 8;
}
bool LoadState(float W, float H, float& seek, Box& art, Box& text) {
    for (int i = 0; i < 8; i++) if (g_states[i].W == W && g_states[i].H == H) { seek = g_states[i].seek; art = g_states[i].art; text = g_states[i].text; return true; }
    return false;
}
// Not a template: the layout state below must be shared by every hooked draw variant.
void MovedImpl(ID3D11DeviceContext* c, UINT count, UINT start, void (*invoke)(void*), void* arg) {
    D3D11_VIEWPORT old[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]; UINT n = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    bool move = false;
    LONG pos = g_pos;
    if (tDepth == 0 && (pos || g_size) && c->GetType() == D3D11_DEVICE_CONTEXT_IMMEDIATE && IsOverlay(c)) {
        c->RSGetViewports(&n, old);
        if (n) {
            static float W = 0, H = 0, seekFrac = 0.76f;
            static ULONGLONG since = 0, artAt = 0, plateAt = 0;
            static Box art = kEmpty, artNext = kEmpty, text = kEmpty, textNext = kEmpty, plate = kEmpty;
            ULONGLONG now = GetTickCount64();
            if (old[0].Width != W || old[0].Height != H) {  SaveState(W, H, seekFrac, art, text); W = old[0].Width; H = old[0].Height; art = artNext = text = textNext = plate = kEmpty; artAt = plateAt = 0; seekFrac = 0.76f; since = now; if (LoadState(W, H, seekFrac, art, text)) artAt = now; }
            Box b;
            bool round = RoundRect(c, b);
            bool have = round || VertexBox(c, count, start, b);
            if (have && count >= 600) seekFrac = b.y0 / H;
            if (have && count < 600) {
                float w = b.x1 - b.x0, h = b.y1 - b.y0;
                if (round && h > 0.1f * H && w < 0.9f * W && w > 0.95f * h && w < 1.05f * h) {
                    float nh = artNext.y1 - artNext.y0;
                    if (artNext.x1 < artNext.x0 || h > nh * 1.03f || (h > nh * 0.97f && b.y0 < artNext.y0)) artNext = b;
                    artAt = now;
                }
            }
            if (now - since >= (art.x1 > art.x0 ? 600u : 100u)) {
                static Box artPending = kEmpty, textPending = kEmpty;
                Settle(art, artPending, artNext, H);
                Settle(text, textPending, textNext, H);
                artNext = textNext = kEmpty; since = now;
            }
            if (have && count < 600 && art.x1 > art.x0 && now - artAt < 1500) {
                float a = art.y1 - art.y0, aw = art.x1 - art.x0;
                float cx = (art.x0 + art.x1) * 0.5f, cy = (art.y0 + art.y1) * 0.5f;
                float w = b.x1 - b.x0, h = b.y1 - b.y0, my = (b.y0 + b.y1) * 0.5f;
                bool covers = b.x0 <= cx && b.x1 >= cx && b.y0 <= cy && b.y1 >= cy && w < 0.9f * W && h < 1.4f * a;
                bool isPlate = round && covers && w > 2 * h;
                bool isArt = covers && !isPlate;
                bool isText = !covers && my >= art.y0 && my <= art.y1 && b.x0 >= art.x1 - 0.05f * a;
                if (isPlate) { plate = b; plateAt = now; }
                if (isText) Grow(textNext, b);
                if (isPlate || isArt || isText) {
                    bool compact = plateAt && now - plateAt < 1000;
                    bool haveText = text.x1 > text.x0;
                    float tw = haveText ? text.x1 - text.x0 : 0;
                    float g = haveText && text.x0 > art.x1 ? text.x0 - art.x1 : 0;
                    float total = compact ? plate.x1 - plate.x0 : aw + g + tw;
                    float tall = compact ? plate.y1 - plate.y0 : a;
                    float m = H * 0.03f;
                    float limit = compact ? H : H * seekFrac;
                    float k = kSizes[g_size];
                    if (k * total > W - 2 * m) k = (W - 2 * m) / total;
                    if (k * tall > limit - 2 * m) k = (limit - 2 * m) / tall;
                    int col = (pos - 1) % 3, row = (pos - 1) / 3;
                    float srcTop = compact ? plate.y0 : art.y0;
                    float top = pos ? m + (limit - 2 * m - k * tall) * row * 0.5f : srcTop + tall * (1 - k) * 0.5f;
                    float dx;
                    if (compact) {
                        float left = pos ? m + (W - 2 * m - k * total) * col * 0.5f : plate.x0;
                        dx = left - k * plate.x0;
                    } else {
                        float artLeft = !pos ? art.x0 : col == 0 ? m : col == 1 ? (W - k * total) * 0.5f : W - m - k * aw;
                        float textLeft = col == 2 ? artLeft - k * (g + tw) : artLeft + k * (aw + g);
                        dx = isText ? textLeft - k * (haveText ? text.x0 : b.x0) : artLeft - k * art.x0;
                    }
                    if (k > 0 && (!isText || haveText)) {
                        D3D11_VIEWPORT v = old[0];
                        v.TopLeftX += dx;
                        v.TopLeftY += top - k * srcTop;
                        v.Width = W * k; v.Height = H * k;
                        c->RSSetViewports(1, &v);
                        move = true;
                    }
                }
            }
        }
    }
    tDepth++; invoke(arg); tDepth--;
    if (move) c->RSSetViewports(n, old);
}
template <class F> void Moved(ID3D11DeviceContext* c, UINT count, UINT start, F call) {
    MovedImpl(c, count, start, [](void* p) { (*static_cast<F*>(p))(); }, &call);
}
Draw_t vDraw[4]; DrawIndexed_t vIndexed[4]; DrawInstanced_t vInstanced[4]; DrawIndexedInstanced_t vIdxInst[4];
template <int I> void STDMETHODCALLTYPE dDraw(ID3D11DeviceContext* c, UINT n, UINT s) { Moved(c, n, s, [&] { vDraw[I](c, n, s); }); }
template <int I> void STDMETHODCALLTYPE dIndexed(ID3D11DeviceContext* c, UINT n, UINT s, INT b) { vIndexed[I](c, n, s, b); }
template <int I> void STDMETHODCALLTYPE dInstanced(ID3D11DeviceContext* c, UINT n, UINT i, UINT s, UINT si) { vInstanced[I](c, n, i, s, si); }
template <int I> void STDMETHODCALLTYPE dIdxInst(ID3D11DeviceContext* c, UINT n, UINT i, UINT s, INT b, UINT si) { vIdxInst[I](c, n, i, s, b, si); }

template <class T> void HookVariant(void** vt, int slot, T (&orig)[4], T const (&det)[4], void* (&seen)[4], int& count) {
    void* p = vt[slot];
    for (int i = 0; i < count; i++) if (seen[i] == p) return;
    if (count >= 4) return;
    int i = count++;
    seen[i] = p;
    MH_STATUS s = MH_CreateHook(p, (void*)det[i], (void**)&orig[i]);
    if (s == MH_OK) s = MH_EnableHook(p);
    LogHook(slot, i, p, (int)s);
}
DWORD WINAPI MonitorDraws(LPVOID param) {
    void** vt = *(void***)param;
    CloseHandle(CreateThread(nullptr, 0, Keys, nullptr, 0, nullptr));
    if (MH_Initialize() != MH_OK) { Log("minhook init failed"); return 0; }
    static const Draw_t a[4] = {dDraw<0>, dDraw<1>, dDraw<2>, dDraw<3>};
    static const DrawIndexed_t b[4] = {dIndexed<0>, dIndexed<1>, dIndexed<2>, dIndexed<3>};
    static const DrawInstanced_t c[4] = {dInstanced<0>, dInstanced<1>, dInstanced<2>, dInstanced<3>};
    static const DrawIndexedInstanced_t d[4] = {dIdxInst<0>, dIdxInst<1>, dIdxInst<2>, dIdxInst<3>};
    static void* sa[4]; static void* sb[4]; static void* sc[4]; static void* sd[4];
    static int na, nb, nc, nd;
    for (;;) {
        HookVariant(vt, 13, vDraw, a, sa, na);
        HookVariant(vt, 12, vIndexed, b, sb, nb);
        HookVariant(vt, 21, vInstanced, c, sc, nc);
        HookVariant(vt, 20, vIdxInst, d, sd, nd);
        Sleep(100);
    }
}
