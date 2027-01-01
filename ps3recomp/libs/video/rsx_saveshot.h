/* Included by rsx_d3d12_backend.c: the picture of a save, ICON0.PNG in its folder, for the list of saves (rsx_ui_saves.h). The game puts its logo
 * there, the same for every save. Ours comes from the finished picture, before the port's overlay: when Start goes down (saving by hand
 * happens in the pause menu, which is not there yet), and when the game has saved by itself. Only the middle of the picture: without the
 * corners where the HUD is, and Cole is larger. One copy of a picture each time, nothing in between. SAVE_PICS=0 = the logo stays. */
#define SS_W 480
#define SS_H 270
#define SS_PART 0.64f
extern volatile unsigned g_pad_title_digital; extern int (*volatile g_uiov_paused_fn)(void); extern volatile int g_fs_cutscene_open;
void ui_pic_fit(const unsigned char* s, int w, int h, int sp, unsigned char* d, int dw, int dh, int dp);   /* rsx_ui_saves.h */
int stbi_write_png(char const* f, int w, int h, int comp, const void* data, int stride);   /* libs/codec */
static SRWLOCK s_ss_lk = SRWLOCK_INIT;
static u8 s_ss_px[SS_W * SS_H * 4]; static int s_ss_have;   /* the latest one */
static char s_ss_dir[1024]; static volatile ULONGLONG s_ss_t0, s_ss_next;   /* a save that waits for its picture, since when */
static ID3D12Resource* s_ss_buf; static u32 s_ss_w, s_ss_h, s_ss_pitch, s_ss_left; static volatile LONG s_ss_state; static int s_ss_auto;   /* 1 copied, 2 being read, 3 read */

int rsx_saveshot_latest(unsigned char* px, int w, int h)   /* SS_W x SS_H, RGBA */
{
    AcquireSRWLockShared(&s_ss_lk); const int ok = s_ss_have && w == SS_W && h == SS_H; if (ok) memcpy(px, s_ss_px, sizeof s_ss_px); ReleaseSRWLockShared(&s_ss_lk); return ok;
}
static void ss_store(const char* dir, const u8* px)   /* into the folder, if it is still there */
{
    char a[1100], t[1100]; snprintf(a, sizeof a, "%s/ICON0.PNG", dir); snprintf(t, sizeof t, "%s/ICON0.TMP", dir);
    const int ok = stbi_write_png(t, SS_W, SS_H, 4, px, SS_W * 4) && MoveFileExA(t, a, MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileA(t);
    fprintf(stderr, "[saveshot] %s %s\n", a, ok ? "written" : "NOT written");
}
static int ss_on(void) { static int on = -1; if (on < 0) { const char* e = getenv("SAVE_PICS"); on = !(e && *e == '0'); } return on; }
void rsx_saveshot_saved(const char* dir, int by_hand)   /* cellSaveData.c: a save is complete; dir NULL: one was loaded */
{
    if (!ss_on()) return;
    if (!dir) { AcquireSRWLockExclusive(&s_ss_lk); s_ss_t0 = 0; ReleaseSRWLockExclusive(&s_ss_lk); return; }   /* a picture still to come would show another game */
    if (getenv("SAVE_PICS_TEST")) by_hand = 0;   /* test: every save as if the game had made it */
    if (!by_hand) { AcquireSRWLockExclusive(&s_ss_lk); snprintf(s_ss_dir, sizeof s_ss_dir, "%s", dir); s_ss_t0 = GetTickCount64(); s_ss_next = s_ss_t0; ReleaseSRWLockExclusive(&s_ss_lk); return; }
    u8* p = (u8*)malloc(sizeof s_ss_px); if (p && rsx_saveshot_latest(p, SS_W, SS_H)) ss_store(dir, p);   /* at once, on the game's saving thread: the list is read right after */
    free(p);
}
static DWORD WINAPI ss_read(void* q)
{
    (void)q; static u8 px[SS_W * SS_H * 4]; void* m = NULL; D3D12_RANGE none = { 0, 0 };
    if (SUCCEEDED(s_ss_buf->lpVtbl->Map(s_ss_buf, 0, NULL, &m))) {
        u64 sum = 0; ui_pic_fit((const u8*)m, (int)s_ss_w, (int)s_ss_h, (int)s_ss_pitch, px, SS_W, SS_H, SS_W * 4); s_ss_buf->lpVtbl->Unmap(s_ss_buf, 0, &none);
        for (u32 i = 0; i < SS_W * SS_H; i++) { sum += px[i * 4] + px[i * 4 + 1] + px[i * 4 + 2]; px[i * 4 + 3] = 255; }
        const int dark = sum < (u64)SS_W * SS_H * 3 * 5; char dir[1024] = "";   /* black: the game fades or loads; try again */
        AcquireSRWLockExclusive(&s_ss_lk);
        if (!dark) { memcpy(s_ss_px, px, sizeof px); s_ss_have = 1; }
        if (s_ss_auto && s_ss_t0) { if (!dark) { memcpy(dir, s_ss_dir, sizeof dir); s_ss_t0 = 0; } else if (GetTickCount64() - s_ss_t0 > 30000) s_ss_t0 = 0; else s_ss_next = GetTickCount64() + 700; }
        ReleaseSRWLockExclusive(&s_ss_lk);
        if (dir[0]) ss_store(dir, px);
    }
    InterlockedExchange(&s_ss_state, 3); return 0;
}
static void ss_frame(u32 fi, u32 bw, u32 bh)   /* render thread, once per shown picture; the back buffer is a render target */
{
    static unsigned was; const unsigned pad = g_pad_title_digital, start = pad & ~was & 0x0008u; was = pad;
    if (s_ss_state == 1 && !--s_ss_left) { s_ss_state = 2; const HANDLE t = CreateThread(NULL, 0, ss_read, NULL, 0, NULL); if (t) { SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(t); } else s_ss_state = 3; }
    if (s_ss_state == 3) { s_ss_buf->lpVtbl->Release(s_ss_buf); s_ss_buf = NULL; s_ss_state = 0; }
    const int menu = (g_uiov_paused_fn && g_uiov_paused_fn()) || g_fs_cutscene_open; const ULONGLONG now = GetTickCount64(); static ULONGLONG clear; if (menu || start) clear = now + 1500;   /* the pause menu is seen a little longer than the game's clock stands */
    const int want = start ? 1 : s_ss_t0 && now >= s_ss_next && now >= clear ? 2 : 0;
    if (!want || s_ss_state || !ss_on() || menu) return;
    u32 h = (u32)(bh * SS_PART), w = h * 16 / 9; if (w > (u32)(bw * SS_PART)) { w = (u32)(bw * SS_PART); h = w * 9 / 16; }
    const u32 pitch = (w * 4 + 255) & ~255u; if (w < 64 || h < 36) return;
    D3D12_HEAP_PROPERTIES hp = {0}; hp.Type = D3D12_HEAP_TYPE_READBACK; D3D12_RESOURCE_DESC rd = {0};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; rd.Width = (u64)pitch * h; rd.Height = 1; rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.SampleDesc.Count = 1; rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(s_d3d.device->lpVtbl->CreateCommittedResource(s_d3d.device, &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void**)&s_ss_buf))) { s_ss_buf = NULL; return; }
    D3D12_RESOURCE_BARRIER b = {0}; b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = s_d3d.render_targets[fi]; b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET; b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE; cl_barrier(__LINE__, 1, &b);
    D3D12_TEXTURE_COPY_LOCATION d = {0}, s = {0}; d.pResource = s_ss_buf; d.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    d.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.PlacedFootprint.Footprint.Width = w; d.PlacedFootprint.Footprint.Height = h; d.PlacedFootprint.Footprint.Depth = 1; d.PlacedFootprint.Footprint.RowPitch = pitch;
    s.pResource = s_d3d.render_targets[fi]; s.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    const u32 x0 = (bw - w) / 2, y0 = (bh - h) / 2; const D3D12_BOX bx = { x0, y0, 0, x0 + w, y0 + h, 1 }; cl_copy_tex(__LINE__, &d, 0, 0, 0, &s, &bx);
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE; b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET; cl_barrier(__LINE__, 1, &b);
    s_ss_w = w; s_ss_h = h; s_ss_pitch = pitch; s_ss_auto = want == 2; s_ss_left = 6; s_ss_state = 1;   /* six pictures later the graphics card has long done it */
}
