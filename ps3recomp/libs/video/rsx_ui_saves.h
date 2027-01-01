/* Included by rsx_ui_overlay.c: the list of saves, laid out like the PlayStation 3's own, drawn like the settings menu. The highlighted save is
 * large with its details, the others are a column of smaller pictures that runs past it. Cross saves / loads, Circle goes back, Square
 * deletes; overwriting and deleting ask first. Behind it: the game as it was when the pause began, blurred.
 * The light around a save shows its side, blue for good and red for evil; lines and writing have the colour of the player's side now.
 * The pictures (ICON0.PNG of every save) are read by a thread of their own into one large texture with a place for each. */
#include "rsx_ui_saves_api.h"
#define US_W 480
#define US_H 270
#define US_COLS 5
#define US_ROWS 4
#define US_N (US_COLS * US_ROWS)
#define US_AW 2432   /* rows of the upload buffer: a multiple of 256 bytes */
#define US_AH (US_ROWS * US_H)
#define US_TOP 112.0f   /* the two lines */
#define US_BOT 600.0f
enum { US_LOGO, US_BACK, US_NOW, US_SAVES };   /* the first places; then the saves */
enum { US_FREE, US_WANT, US_READING, US_READ, US_THERE, US_NONE };
unsigned char* stbi_load_from_memory(unsigned char const*, int, int*, int*, int*, int); void stbi_image_free(void*);   /* libs/codec */
int rsx_saveshot_latest(unsigned char* px, int w, int h);   /* rsx_saveshot.h */
static SRWLOCK s_us_lk = SRWLOCK_INIT;
static struct { int open, saving, side, busy, n, sel, ask, asel, ev, moved, clear, slot[UI_SAVES_MAX]; char ev_dir[64]; ui_save s[UI_SAVES_MAX]; ULONGLONG t_open, t_close, t_seen, t_busy; } U;
static struct { char key[1200]; volatile int st; ULONGLONG used; } s_us_pl[US_N];
static volatile LONG s_us_run; static int s_us_gfx; static ID3D12DescriptorHeap* s_us_heap; static ID3D12Resource *s_us_tex, *s_us_up; static unsigned char* s_us_map; static int s_us_tex_in;
static float s_us_pos, s_us_a; static BtnRect s_us_row[UI_SAVES_MAX], s_us_hint[3], s_us_br[2]; static int s_us_nbr;
enum { US_PICS = 1, US_CLIP = 2 }; static struct { unsigned from, to; int how; } s_us_rng[8]; static int s_us_nrng;   /* vertices that use the pictures, or are cut off at the two lines */

/* ---- pictures ---- */
/* any size to any size, RGBA: every new pixel is the mean of what it covers, or lies between its neighbours when enlarged */
static void us_axis(int s, int d, int* at, float* wt, int most)   /* for each of d: the first of `most` source pixels, and their weights */
{
    const float k = (float)s / d, r = k > 1 ? k : 1;
    for (int i = 0; i < d; i++) {
        const float c = (i + 0.5f) * k - 0.5f; int a = (int)ceilf(c - r); float sum = 0; at[i] = a;
        for (int j = 0; j < most; j++) { float w = 1.0f - fabsf(a + j - c) / r; if (w < 0) w = 0; wt[i * most + j] = w; sum += w; }
        for (int j = 0; j < most; j++) wt[i * most + j] /= sum;
    }
}
void ui_pic_fit(const unsigned char* s, int w, int h, int sp, unsigned char* d, int dw, int dh, int dp)
{
    const int mx = (int)(2.0f * (w > dw ? (float)w / dw : 1)) + 2, my = (int)(2.0f * (h > dh ? (float)h / dh : 1)) + 2;
    int *ax = (int*)malloc(sizeof(int) * (dw + dh)), *ay = ax + dw; float *wx = (float*)malloc(sizeof(float) * (dw * mx + dh * my)), *wy = wx + dw * mx, *t = (float*)malloc(sizeof(float) * 4 * dw * h);
    if (ax && wx && t) {
        us_axis(w, dw, ax, wx, mx); us_axis(h, dh, ay, wy, my);
        for (int y = 0; y < h; y++) for (int x = 0; x < dw; x++) {
            float v[4] = { 0, 0, 0, 0 }; const unsigned char* q = s + (size_t)y * sp;
            for (int j = 0; j < mx; j++) { const float k = wx[x * mx + j]; if (k <= 0) continue; int i = ax[x] + j; i = i < 0 ? 0 : i >= w ? w - 1 : i; for (int c = 0; c < 4; c++) v[c] += k * q[i * 4 + c]; }
            memcpy(t + ((size_t)y * dw + x) * 4, v, 16);
        }
        for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
            float v[4] = { 0, 0, 0, 0 };
            for (int j = 0; j < my; j++) { const float k = wy[y * my + j]; if (k <= 0) continue; int i = ay[y] + j; i = i < 0 ? 0 : i >= h ? h - 1 : i; for (int c = 0; c < 4; c++) v[c] += k * t[((size_t)i * dw + x) * 4 + c]; }
            for (int c = 0; c < 4; c++) d[(size_t)y * dp + x * 4 + c] = (unsigned char)(v[c] + 0.5f);
        }
    }
    free(ax); free(wx); free(t);
}
static void us_blur(unsigned char* p, int w, int h, int r)   /* the mean of 2r + 1 pixels, three times in both directions: nearly a bell */
{
    unsigned char* o = (unsigned char*)malloc((size_t)(w > h ? w : h) * 4); if (!o) return;
    for (int k = 0; k < 6; k++) {
        const int along = !(k & 1), n = along ? w : h, m = along ? h : w, st = along ? 4 : w * 4, next = along ? w * 4 : 4;
        for (int l = 0; l < m; l++) {
            unsigned char* q = p + (size_t)l * next; int s[3] = { 0, 0, 0 };
#define US_AT(i) (q + (size_t)((i) < 0 ? 0 : (i) >= n ? n - 1 : (i)) * st)
            for (int i = -r; i <= r; i++) for (int c = 0; c < 3; c++) s[c] += US_AT(i)[c];
            for (int i = 0; i < n; i++) { for (int c = 0; c < 3; c++) { o[i * 4 + c] = (unsigned char)(s[c] / (2 * r + 1)); s[c] += US_AT(i + r + 1)[c] - US_AT(i - r)[c]; } o[i * 4 + 3] = 255; }
#undef US_AT
            for (int i = 0; i < n; i++) memcpy(q + (size_t)i * st, o + i * 4, 4);
        }
    }
    free(o);
}
static int us_read(int slot, const char* key, unsigned char* px)
{
    if (slot == US_BACK || slot == US_NOW) { if (!rsx_saveshot_latest(px, US_W, US_H)) return 0; if (slot == US_BACK) us_blur(px, US_W, US_H, 9); return 1; }
    char path[1200]; snprintf(path, sizeof path, "%s", key); char* bar = strrchr(path, '|'); if (bar) *bar = 0;
    FILE* f = fopen(path, "rb"); unsigned char *b = NULL, *im = NULL; int w = 0, h = 0, c = 0; long n = 0; if (!f) return 0;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n > 0 && n < (8 << 20) && (b = (unsigned char*)malloc((size_t)n)) != NULL && fread(b, 1, (size_t)n, f) == (size_t)n) im = stbi_load_from_memory(b, (int)n, &w, &h, &c, 4);
    fclose(f); free(b); if (!im) return 0;
    const int ok = w > 0 && h > 0 && w <= 4096 && h <= 4096; if (ok) ui_pic_fit(im, w, h, w * 4, px, US_W, US_H, US_W * 4);
    stbi_image_free(im); return ok;
}
static DWORD WINAPI us_reader(void* q)
{
    (void)q; unsigned char* px = (unsigned char*)malloc(US_W * US_H * 4);
    for (;;) {
        int k = -1; char key[1200]; AcquireSRWLockExclusive(&s_us_lk);
        for (int i = 0; px && i < US_N && k < 0; i++) if (s_us_pl[i].st == US_WANT) { k = i; s_us_pl[i].st = US_READING; memcpy(key, s_us_pl[i].key, sizeof key); }
        if (k < 0) s_us_run = 0;
        ReleaseSRWLockExclusive(&s_us_lk); if (k < 0) break;
        const int ok = us_read(k, key, px);
        if (ok) for (int y = 0; y < US_H; y++) memcpy(s_us_map + ((size_t)(k / US_COLS * US_H + y) * US_AW + k % US_COLS * US_W) * 4, px + (size_t)y * US_W * 4, US_W * 4);
        MemoryBarrier(); s_us_pl[k].st = ok ? US_READ : US_NONE;
    }
    free(px); return 0;
}
static int us_place(const char* path)   /* under the lock: the place of this picture; a new one takes that of the save not seen for longest */
{
    char key[1200]; WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a) || !a.nFileSizeLow) return US_LOGO;
    snprintf(key, sizeof key, "%s|%08lx%08lx%lx", path, a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime, a.nFileSizeLow); int best = -1;
    for (int i = US_SAVES; i < US_N; i++) if (s_us_pl[i].st != US_FREE && !strcmp(s_us_pl[i].key, key)) { s_us_pl[i].used = U.t_seen; return i; }
    for (int i = US_SAVES; i < US_N; i++) if (s_us_pl[i].st != US_READING && s_us_pl[i].st != US_WANT && s_us_pl[i].used != U.t_seen && (best < 0 || s_us_pl[i].used < s_us_pl[best].used)) best = i;
    if (best < 0) return US_LOGO;
    strcpy(s_us_pl[best].key, key); s_us_pl[best].used = U.t_seen; s_us_pl[best].st = US_WANT; return best;
}
static void us_gfx(ID3D12Device* dev)
{
    if (s_us_gfx) return; s_us_gfx = -1;
    D3D12_DESCRIPTOR_HEAP_DESC hd = {0}; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; hd.NumDescriptors = 1; hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    D3D12_HEAP_PROPERTIES hp = {0}, hu = {0}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; hu.Type = D3D12_HEAP_TYPE_UPLOAD; D3D12_RESOURCE_DESC td = {0}, bf = {0}; D3D12_RANGE nr = { 0, 0 };
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; td.Width = US_AW; td.Height = US_AH; td.DepthOrArraySize = 1; td.MipLevels = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    bf.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; bf.Width = (UINT64)US_AW * US_AH * 4; bf.Height = 1; bf.DepthOrArraySize = 1; bf.MipLevels = 1; bf.SampleDesc.Count = 1; bf.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(dev->lpVtbl->CreateDescriptorHeap(dev, &hd, &IID_ID3D12DescriptorHeap, (void**)&s_us_heap))
        || FAILED(dev->lpVtbl->CreateCommittedResource(dev, &hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void**)&s_us_tex))
        || FAILED(dev->lpVtbl->CreateCommittedResource(dev, &hu, D3D12_HEAP_FLAG_NONE, &bf, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, &IID_ID3D12Resource, (void**)&s_us_up))
        || FAILED(s_us_up->lpVtbl->Map(s_us_up, 0, &nr, (void**)&s_us_map))) { fprintf(stderr, "[saves] no room for the pictures\n"); return; }
    D3D12_SHADER_RESOURCE_VIEW_DESC sv = {0}; sv.Format = td.Format; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; sv.Texture2D.MipLevels = 1;
    D3D12_CPU_DESCRIPTOR_HANDLE ch; RSX_D3D12_CPU_HEAP_START(s_us_heap)(s_us_heap, &ch); dev->lpVtbl->CreateShaderResourceView(dev, s_us_tex, &sv, ch); s_us_gfx = 1;
}
static void us_upload(ID3D12GraphicsCommandList* cl)   /* the pictures read since the last frame */
{
    if (s_us_gfx < 1) return; int any = 0; D3D12_RESOURCE_BARRIER b = {0}; b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = s_us_tex; b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    for (int i = 0; i < US_N; i++) if (s_us_pl[i].st == US_READ) {
        if (!any++ && s_us_tex_in) { b.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE; b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST; cl->lpVtbl->ResourceBarrier(cl, 1, &b); }
        D3D12_TEXTURE_COPY_LOCATION d = {0}, s = {0}; d.pResource = s_us_tex; d.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; s.pResource = s_us_up; s.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        s.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM; s.PlacedFootprint.Footprint.Width = US_AW; s.PlacedFootprint.Footprint.Height = US_AH; s.PlacedFootprint.Footprint.Depth = 1; s.PlacedFootprint.Footprint.RowPitch = US_AW * 4;
        const UINT x = (UINT)(i % US_COLS) * US_W, y = (UINT)(i / US_COLS) * US_H; const D3D12_BOX bx = { x, y, 0, x + US_W, y + US_H, 1 };
        cl->lpVtbl->CopyTextureRegion(cl, &d, x, y, 0, &s, &bx); s_us_pl[i].st = US_THERE;
    }
    if (any) { s_us_tex_in = 1; b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST; b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE; cl->lpVtbl->ResourceBarrier(cl, 1, &b); }
}

/* ---- the title's side ---- */
int ui_saves_ready(void) { return uiov_dialog_available(); }
int ui_saves_open(void) { return U.open; }
void ui_saves_hide(void)
{
    AcquireSRWLockExclusive(&s_us_lk); if (U.open) { U.open = 0; U.t_close = GetTickCount64(); U.clear = 1; g_uiov_menu_open = 0; } ReleaseSRWLockExclusive(&s_us_lk);
}
void ui_saves_show(const ui_save* s, int n, int sel, int saving, int side, const char* logo)
{
    AcquireSRWLockExclusive(&s_us_lk); const ULONGLONG now = GetTickCount64(); const int fresh = !U.open;
    U.t_seen = now > U.t_seen ? now : U.t_seen + 1; U.n = n < 0 ? 0 : n > UI_SAVES_MAX ? UI_SAVES_MAX : n; memcpy(U.s, s, sizeof *s * (size_t)U.n); U.sel = sel < 0 || !U.n ? 0 : sel >= U.n ? U.n - 1 : sel;
    U.saving = saving; U.side = side; U.busy = U.ask = U.ev = U.moved = 0;
    if (s_us_pl[US_LOGO].st == US_FREE) { snprintf(s_us_pl[US_LOGO].key, sizeof s_us_pl[0].key, "%s", logo); s_us_pl[US_LOGO].st = US_WANT; }
    if (fresh) { for (int i = US_BACK; i <= US_NOW; i++) if (s_us_pl[i].st != US_READING) s_us_pl[i].st = US_WANT; s_us_pos = (float)U.sel; U.t_open = now; }
    for (int i = 0; i < U.n; i++) U.slot[i] = !strcmp(U.s[i].dir, "*") ? US_NOW : us_place(U.s[i].pic);
    U.open = 1; g_uiov_menu_open = 1; ReleaseSRWLockExclusive(&s_us_lk);
    if (fresh) fprintf(stderr, "[saves] list open: %d\n", n);
}
int ui_saves_ask(char dir[64])
{
    AcquireSRWLockExclusive(&s_us_lk); U.t_seen = GetTickCount64() > U.t_seen ? GetTickCount64() : U.t_seen; int e = U.ev; if (e) { memcpy(dir, U.ev_dir, 64); U.ev = 0; } else if (U.moved) { e = U.moved; U.moved = 0; } ReleaseSRWLockExclusive(&s_us_lk);
    return e;
}
static int us_gate(void)   /* as the other menus: see uiov_pad_gate */
{
    if (U.open) return 1;
    if (U.t_close && GetTickCount64() - U.t_close < 250) return 1;
    if (U.clear) { U.clear = 0; return 2; }
    return 0;
}

/* ---- input ---- */
static void us_tell(int ev, int busy) { U.ev = ev; memcpy(U.ev_dir, U.s[U.sel].dir, 64); U.busy = busy; U.t_busy = GetTickCount64(); }
static void us_take(void)
{
    if (!U.n) return;
    if (U.saving && strcmp(U.s[U.sel].dir, "*")) { U.ask = UIS_TAKE; U.asel = 0; U.moved = UIS_OPEN; } else us_tell(UIS_TAKE, 1);
}
static void us_del(void) { if (U.n && strcmp(U.s[U.sel].dir, "*")) { U.ask = UIS_DELETE; U.asel = 1; U.moved = UIS_OPEN; } }   /* on "Back" */
static int us_in(const BtnRect* r, float x, float y) { return r->x1 > r->x0 && x >= r->x0 && x <= r->x1 && y >= r->y0 && y <= r->y1; }
static int us_tick(HWND hwnd, unsigned bbw, unsigned bbh, ID3D12Device* dev)   /* render thread, once per frame: 1 = something to draw */
{
    static ULONGLONG t0, rep; static unsigned prev = ~0u; static int lb_was; const ULONGLONG now = GetTickCount64(); float dt = (float)(now - t0); t0 = now; if (dt > 100.0f) dt = 100.0f;
    if (!U.open && s_us_a <= 0.0f) { prev = ~0u; return 0; }
    if (U.open && now > U.t_seen + 5000) { fprintf(stderr, "[saves] the game does not answer, list closed\n"); ui_saves_hide(); }
    s_us_a += (U.open ? dt / 160.0f : -dt / 130.0f); if (s_us_a > 1.0f) s_us_a = 1.0f; if (s_us_a <= 0.0f) { s_us_a = 0.0f; if (!U.open) return 0; }
    if (!U.open) return 1;
    us_gfx(dev);
    AcquireSRWLockExclusive(&s_us_lk);
    if (s_us_gfx > 0 && !s_us_run) for (int i = 0; i < US_N; i++) if (s_us_pl[i].st == US_WANT) { s_us_run = 1; const HANDLE t = CreateThread(NULL, 0, us_reader, NULL, 0, NULL); if (t) CloseHandle(t); else s_us_run = 0; break; }
    const unsigned in = read_input(hwnd); if (prev == ~0u) prev = in; unsigned dn = in & ~prev; prev = in; if (now < U.t_open + 150) dn = 0;
    const int lb = hwnd && GetForegroundWindow() == hwnd && (GetAsyncKeyState(VK_LBUTTON) & 0x8000); float mx = 0, my = 0; const int m = mouse_virt(hwnd, bbw, bbh, &mx, &my), click = m && lb && !lb_was; lb_was = lb;
    static float mx0, my0; const int moved = m && (mx != mx0 || my != my0); mx0 = mx; my0 = my;
    if (U.busy) { if (now > U.t_busy + 12000) U.busy = 0; }
    else if (U.ask) {
        if (dn & (IN_LEFT | IN_RIGHT | IN_UP | IN_DOWN | IN_TAB)) { U.asel ^= 1; U.moved = UIS_MOVE; }
        int yes = (dn & IN_OK) && !U.asel, no = (dn & IN_BACK) || ((dn & IN_OK) && U.asel);
        for (int i = 0; i < s_us_nbr; i++) if (m && us_in(&s_us_br[i], mx, my)) { if (moved) U.asel = i; if (click) { if (i) no = 1; else yes = 1; } }
        if (yes) { const int a = U.ask; U.ask = 0; us_tell(a, a == UIS_TAKE ? 1 : 2); } else if (no) { U.ask = 0; U.moved = UIS_BACK; }
    } else {
        int step = (dn & IN_DOWN ? 1 : 0) - (dn & IN_UP ? 1 : 0), held = 0;
        if (step) rep = now + 380; else if ((in & (IN_UP | IN_DOWN)) && now >= rep && rep) { step = in & IN_DOWN ? 1 : -1; rep = now + 110; held = 1; }   /* held: goes on, but stops at the ends */
        if (!(in & (IN_UP | IN_DOWN))) rep = 0;
        if (step && U.n > 1) { int k = U.sel + step; if (k < 0 || k >= U.n) k = held ? U.sel : k < 0 ? U.n - 1 : 0; if (k != U.sel) { U.sel = k; U.moved = UIS_MOVE; } }
        int act = dn & IN_OK ? 1 : dn & IN_BACK ? 2 : dn & IN_DEL ? 3 : 0;
        if (click) { for (int i = 0; i < 3; i++) if (us_in(&s_us_hint[i], mx, my)) act = i + 1; if (!act) for (int i = 0; i < U.n; i++) if (us_in(&s_us_row[i], mx, my)) { if (i == U.sel) act = 1; else { U.sel = i; U.moved = UIS_MOVE; } break; } }
        if (act == 1) us_take(); else if (act == 2) us_tell(UIS_BACK, 2); else if (act == 3) us_del();
    }
    s_us_pos += ((float)U.sel - s_us_pos) * (1.0f - expf(-dt / 55.0f)); if (fabsf(s_us_pos - U.sel) < 0.002f) s_us_pos = (float)U.sel;
    ReleaseSRWLockExclusive(&s_us_lk); return 1;
}

/* ---- drawing ---- */
static void us_pic(int slot, float x0, float y0, float x1, float y1, float bright, float a)   /* only in a range with US_PICS */
{
    if (s_us_gfx < 1) return; if (s_us_pl[slot].st != US_THERE) { slot = US_LOGO; if (s_us_pl[slot].st != US_THERE) return; }
    const float u0 = (slot % US_COLS * US_W + 0.5f) / US_AW, v0 = (slot / US_COLS * US_H + 0.5f) / US_AH, u1 = u0 + (US_W - 1.0f) / US_AW, v1 = v0 + (US_H - 1.0f) / US_AH; float c[4]; rgba(c, bright, bright, bright, a); quad_uv(x0, y0, x1, y1, u0, v0, u1, v1, c, c, 0);
}
static void us_from(int how) { s_us_rng[s_us_nrng].from = s_nv; s_us_rng[s_us_nrng].how = how; }
static void us_to(void) { s_us_rng[s_us_nrng].to = s_nv; if (s_nv > s_us_rng[s_us_nrng].from && s_us_nrng < 7) s_us_nrng++; }
static void us_side(float c[4], int side, float a)   /* good: the blue of the other menus */
{
    if (side > 0) rgba(c, 0.36f, 0.72f, 1.0f, a); else if (side < 0) rgba(c, 1.0f, 0.25f, 0.20f, a); else rgba(c, 0.90f, 0.92f, 0.95f, a);
}
static void us_glow(float x0, float y0, float x1, float y1, float r, int side, float a)   /* light around a picture, r wide */
{
    float c[4], o[4]; us_side(c, side, a); us_side(o, side, 0);
    rect(x0, y0 - r, x1, y0, o, c, 0); rect(x0, y1, x1, y1 + r, c, o, 0); rect(x0 - r, y0, x0, y1, o, c, 1); rect(x1, y0, x1 + r, y1, c, o, 1);
    const float u = (s_wx + 0.5f) / s_aw, v = (s_wy + 0.5f) / s_ah, px[4] = { x1, x0, x0, x1 }, py[4] = { y1, y1, y0, y0 };
    for (int k = 0; k < 4; k++) for (int i = 0; i < 6 && s_nv + 3 <= UIOV_MAX_VERTS; i++) {   /* the corners: a quarter of a circle each */
        const float w = (k + i / 6.0f) * 1.5707963f, e = w + 0.2617994f; const UVert m = { px[k], py[k], u, v, c[0], c[1], c[2], c[3] }, p = { px[k] + r * cosf(w), py[k] + r * sinf(w), u, v, o[0], o[1], o[2], 0 }, q = { px[k] + r * cosf(e), py[k] + r * sinf(e), u, v, o[0], o[1], o[2], 0 };
        s_v[s_nv++] = m; s_v[s_nv++] = p; s_v[s_nv++] = q;
    }
}
static void us_line(float y, int side, float a)   /* across the whole screen, weaker at both ends */
{
    float o[4], c[4]; const float l = s_vw * 0.22f;
    for (int k = 0; k < 2; k++) { const float h = k ? 2.0f : 9.0f, t = y - (h - 2.0f) * 0.5f; us_side(c, side, (k ? 0.95f : 0.13f) * a); us_side(o, side, (k ? 0.22f : 0.0f) * a); rect(0, t, l, t + h, o, c, 1); rect(l, t, s_vw - l, t + h, c, c, 0); rect(s_vw - l, t, s_vw, t + h, c, o, 1); }
}
static void us_text(const char* s, float x, float y, float size, float most, float r, float g, float b, float a, float glow)
{
    const int n = (int)strlen(s); const float w = text_width(s, n, size); if (w > most) { y += size * 0.3f * (1.0f - most / w); size *= most / w; } float c[4];
    if (glow > 0) for (int i = 0; i < 12; i++) { const float q = i * 0.5236f, d = i & 1 ? 3.2f : 1.6f; rgba(c, r, g, b, glow * (i & 1 ? 0.05f : 0.08f) * a); text_draw(s, n, x + cosf(q) * d, y + sinf(q) * d, size, c); }
    rgba(c, r, g, b, a); text_draw(s, n, x, y, size, c);
}
static float us_mid(const char* s, float size)   /* from text_draw's y to the middle of the first letter as it is seen */
{
    const UGlyph* g = glyph((unsigned char)s[0], 0); return g ? (g->yo + g->h * 0.5f) * size / s_tline : size * 0.5f;
}
static void us_centre(const char* s, float cx, float cy, float size, const float c[4])   /* a word of plain letters, its visible shape around this point: what is free left and right of it does not count */
{
    const int n = (int)strlen(s); const UGlyph *f = glyph((unsigned char)s[0], 0), *l = glyph((unsigned char)s[n - 1], 0); const float off = f && l ? (l->adv - l->xo - l->w - f->xo) * 0.5f * size / s_tline : 0;
    text_draw(s, n, cx - text_width(s, n, size) * 0.5f + off, cy - us_mid(s, size), size, c);
}
static float us_button(int what, float x, float y, float size, float a)   /* 0 Cross, 1 Circle, 2 Square, as the keyboard or the chosen controller icons call them; returns its width */
{
    extern volatile int g_ui_pad_shown; const int kind = g_ui_pad_shown; static const unsigned ps[3] = { 0xF083u, 0xF080u, 0xF081u }; static const char* const key[3] = { "Enter", "Esc", "Del" };
    static const char* const let[3] = { "A", "B", "X" }; static const char* const nin[3] = { "B", "A", "Y" }; static const float col[3][3] = { { 0.45f, 0.85f, 0.35f }, { 0.95f, 0.38f, 0.33f }, { 0.36f, 0.62f, 1.0f } }; float c[4];
    static int tk = -1; if (tk < 0) tk = getenv("UIS_KEYS") != NULL;   /* test: as if the keyboard was in use */
    if (s_in_keys || tk) {
        const float h = size * 0.86f, ts = size * 0.58f, w = text_width(key[what], (int)strlen(key[what]), ts) + 14.0f, y0 = y + (size - h) * 0.5f;
        rgba(c, 0.92f, 0.92f, 0.92f, a); rect(x, y0, x + w, y0 + h, c, c, 0); rgba(c, 0.10f, 0.11f, 0.13f, a); rect(x + 1.5f, y0 + 1.5f, x + w - 1.5f, y0 + h - 1.5f, c, c, 0);
        rgba(c, 0.95f, 0.95f, 0.95f, a); us_centre(key[what], x + w * 0.5f, y + size * 0.5f, ts, c); return w;
    }
    if (kind >= 4 && kind <= 7) {   /* PAD_KIND_X360 .. PAD_KIND_SWPRO */
        const int sw = kind == 7; const char* l = sw ? nin[what] : let[what]; LPt p[33]; const float r = size * 0.44f, cx = x + size * 0.5f, cy = y + size * 0.5f, ts = size * 0.66f; if (sw) rgba(c, 0.95f, 0.95f, 0.95f, a); else rgba(c, col[what][0], col[what][1], col[what][2], a);
        for (int i = 0; i < 33; i++) { p[i].x = cx + r * cosf(i * 0.19634954f); p[i].y = cy + r * sinf(i * 0.19634954f); memcpy(p[i].c, c, sizeof c); } line_strip(p, 33, 1.8f);
        us_centre(l, cx, cy, ts, c); return size;
    }
    { const UGlyph* g = glyph(ps[what], 1); const float k = size / s_iline; if (g) icon_draw(ps[what], x + (size - g->w * k) * 0.5f, y + (size - g->h * k) * 0.5f, size, a); } return size;
}
static void us_question(const char* q, const char* of, const char* yes, int side, float a)   /* as "Quit the game?" in the settings menu; yes NULL: only says so */
{
    const float qx = s_vw * 0.5f, lx0 = qx - 520.0f, lx1 = qx + 520.0f, h = yes ? 92.0f : 44.0f, by0 = UIOV_VW_H * 0.5f - h, by1 = UIOV_VW_H * 0.5f + h; float c[4], bl[4];
    rgba(c, 0, 0, 0, 0.6f * a); rect(0, 0, s_vw, UIOV_VW_H, c, c, 0); rgba(c, 0.02f, 0.02f, 0.03f, 0.985f * a); rect(0, by0, s_vw, by1, c, c, 0);
    us_side(bl, side, a); rect(lx0, by0, lx1, by0 + 2, bl, bl, 0); rect(lx0, by1 - 2, lx1, by1, bl, bl, 0);
    us_text(q, qx - text_width(q, (int)strlen(q), 28.0f) * 0.5f, by0 + 26.0f, 28.0f, 1200.0f, 0.97f, 0.97f, 0.97f, a, 0); if (!yes) return;
    { const float w = text_width(of, (int)strlen(of), 23.0f); us_text(of, qx - (w > 1000.0f ? 500.0f : w * 0.5f), by0 + 64.0f, 23.0f, 1000.0f, bl[0], bl[1], bl[2], a, 0); }
    const char* yn[2] = { yes, "Back" };
    for (int i = 0; i < 2; i++) {
        const float w = text_width(yn[i], (int)strlen(yn[i]), 28.0f), x = qx + (i ? 60.0f : -60.0f - w), g = i == U.asel ? 0.97f : 0.60f; us_text(yn[i], x, by1 - 62.0f, 28.0f, 400.0f, g, g, g, a, 0);
        const BtnRect r = { x - 16.0f, by1 - 70.0f, x + w + 16.0f, by1 - 18.0f }; s_us_br[i] = r; if (i == U.asel) rect(x - 10.0f, by1 - 26.0f, x + w + 10.0f, by1 - 24.0f, bl, bl, 0);
    }
    s_us_nbr = 2;
}
static void us_build(void)
{
    if (s_us_a <= 0.0f) return; AcquireSRWLockShared(&s_us_lk);
    const float a = 1.0f - (1.0f - s_us_a) * (1.0f - s_us_a), L = 72.0f, R = s_vw - 72.0f, pulse = 0.72f + 0.28f * sinf((float)(GetTickCount64() % 2400) * 0.0026180f); float c0[4], c1[4], sd[4]; us_side(sd, U.side, a);
    /* behind: the game as it was, blurred, and dark like the other menus; without a picture of it the pause menu shines through a little */
    if (s_us_pl[US_BACK].st == US_THERE) { const float h = s_vw * 9.0f / 16.0f, y = (UIOV_VW_H - h) * 0.5f; rgba(c0, 0, 0, 0, a); rect(0, 0, s_vw, UIOV_VW_H, c0, c0, 0); us_from(US_PICS); us_pic(US_BACK, 0, y, s_vw, y + h, 0.62f, a); us_to(); }
    else { rgba(c0, 0, 0, 0, 0.80f * a); rect(0, 0, s_vw, UIOV_VW_H, c0, c0, 0); }
    rgba(c0, 0, 0, 0, 0.45f * a); rect(0, US_TOP, s_vw, US_BOT, c0, c0, 0); rgba(c0, 0, 0, 0, 0.80f * a); rgba(c1, 0, 0, 0, 0.45f * a); rect(0, 0, s_vw, US_TOP, c0, c1, 0); rect(0, US_BOT, s_vw, UIOV_VW_H, c1, c0, 0);
    /* the column: light, edge and picture of every save, cut off at the lines */
    const float cx = s_vw * 0.37f, C = 318.0f; struct { float x, y, w, h, g; int in; } q[UI_SAVES_MAX];
    us_from(US_CLIP);
    for (int i = 0; i < U.n; i++) {
        const float d = i - s_us_pos, e = fabsf(d), t = e < 1.0f ? 1.0f - e : 0.0f; q[i].g = t * t * (3.0f - 2.0f * t); q[i].w = 128.0f + 128.0f * q[i].g; q[i].h = q[i].w * 0.5625f;
        const float y = C + (d < 0 ? -1.0f : 1.0f) * (e < 1.0f ? 126.0f * e : 126.0f + 86.0f * (e - 1.0f)); q[i].x = cx - q[i].w * 0.5f; q[i].y = y - q[i].h * 0.5f; q[i].in = q[i].y < US_BOT && q[i].y + q[i].h > US_TOP;
        const BtnRect r = { q[i].x, q[i].y < US_TOP ? US_TOP : q[i].y, q[i].x + q[i].w, q[i].y + q[i].h > US_BOT ? US_BOT : q[i].y + q[i].h }, none = { 0, 0, 0, 0 }; s_us_row[i] = q[i].in ? r : none; if (!q[i].in) continue;
        const float x0 = q[i].x, y0 = q[i].y, x1 = x0 + q[i].w, y1 = y0 + q[i].h, g = q[i].g, f = (0.66f + 0.16f * g * pulse) * a;
        us_glow(x0, y0, x1, y1, 11.0f + 11.0f * g, U.s[i].side, f * 0.80f); us_glow(x0, y0, x1, y1, 4.0f + 3.0f * g, U.s[i].side, f);
        const float k = 0.62f + 0.33f * g, o = 1.5f + 0.5f * g; rgba(c0, k, k, k, a); rect(x0 - o, y0 - o, x1 + o, y1 + o, c0, c0, 0); rgba(c0, 0, 0, 0, a); rect(x0, y0, x1, y1, c0, c0, 0);
    }
    us_to(); us_from(US_PICS | US_CLIP); for (int i = 0; i < U.n; i++) if (q[i].in) us_pic(U.slot[i], q[i].x, q[i].y, q[i].x + q[i].w, q[i].y + q[i].h, 0.60f + 0.40f * q[i].g, a); us_to();
    us_line(US_TOP, U.side, a); us_line(US_BOT - 2.0f, U.side, a);
    us_text(U.saving ? "Save" : "Load", L, US_TOP - 66.0f, 54.0f, 500.0f, sd[0], sd[1], sd[2], a, 0.5f);
    /* the highlighted save: name, date and size, and everything the game wrote with it */
    for (int i = 0; i < U.n; i++) {
        const float t = (2.0f * q[i].g - 1.0f) * a; if (t <= 0) continue; const ui_save* s = &U.s[i]; const float x = cx + 128.0f + 28.0f, most = R - x; float y = q[i].y - 3.0f; if (!s->when[0]) y = q[i].y + q[i].h * 0.5f - 21.0f;
        us_text(s->title, x, y, 33.0f, most, sd[0], sd[1], sd[2], t, pulse); us_text(s->when, x + 14.0f, y + 40.0f, 20.0f, most, sd[0], sd[1], sd[2], t, 0); y += 72.0f;
        int nl = 0; for (const char* p = s->detail; *p && nl < 9;) {
            const char* e = strchr(p, '\n'); const int n = e ? (int)(e - p) : (int)strlen(p); char l[96]; snprintf(l, sizeof l, "%.*s", n > 95 ? 95 : n, p); p += n + (e != NULL);
            if (l[0]) us_text(l, x + 14.0f, y + 24.0f * nl++, 19.0f, most, 0.84f, 0.86f, 0.89f, t, 0);
        }
    }
    if (!U.n) us_text("No saves", cx - 50.0f, C - 15.0f, 24.0f, 400.0f, 0.8f, 0.8f, 0.8f, a, 0);
    /* what the buttons do */
    const int own = U.n && strcmp(U.s[U.sel].dir, "*"); const char* lab[3] = { U.saving ? "Save" : "Load", "Back", "Delete" }; const int on[3] = { U.n > 0, 1, own }; float wd[3], tot = 0; const float isz = 28.0f, lsz = 22.0f, by = US_BOT + 30.0f;
    { const unsigned keep = s_nv; for (int i = 0; i < 3; i++) { wd[i] = on[i] ? us_button(i, 0, 0, isz, 0) + 9.0f + text_width(lab[i], (int)strlen(lab[i]), lsz) : 0; tot += on[i] ? wd[i] + 48.0f : 0; } s_nv = keep; }
    float x = (s_vw - tot + 48.0f) * 0.5f; const float ha = a * (U.busy || U.ask ? 0.35f : 1.0f);
    for (int i = 0; i < 3; i++) { const BtnRect r = { x - 10.0f, by - 6.0f, x + wd[i] + 10.0f, by + isz + 6.0f }, none = { 0, 0, 0, 0 }; s_us_hint[i] = on[i] ? r : none; if (!on[i]) continue;
        const float w = us_button(i, x, by, isz, ha); us_text(lab[i], x + w + 9.0f, by + isz * 0.5f - us_mid(lab[i], lsz), lsz, 300.0f, 0.95f, 0.95f, 0.95f, ha, 0); x += wd[i] + 48.0f; }
    if (U.n > 1) { char l[32]; snprintf(l, sizeof l, "%d / %d", U.sel + 1, U.n); us_text(l, R - text_width(l, (int)strlen(l), 19.0f), US_TOP - 32.0f, 19.0f, 100.0f, 0.60f, 0.62f, 0.66f, a, 0); }
    /* the question, or that it is being saved */
    s_us_nbr = 0;
    if (U.ask && U.open) us_question(U.ask == UIS_DELETE ? "Do you really want to delete this save?" : "Overwrite this save?", U.s[U.sel].title, U.ask == UIS_DELETE ? "Delete" : "Overwrite", U.side, a);
    else if (U.busy == 1 && U.saving && U.open) us_question("Saving...", "", NULL, U.side, a);
    ReleaseSRWLockShared(&s_us_lk);
}
