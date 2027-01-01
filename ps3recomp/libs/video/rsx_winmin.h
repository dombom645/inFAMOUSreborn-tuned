/* rsx_winmin.h (part of rsx_d3d12_backend.c) -- the game while its window is minimized or another window is in front.
 * Until 2026-12-31 nothing noticed that: the game went on drawing as fast as it could and sent every picture to a window nobody sees. Now
 * the game and its sound go on, but it draws WIN_MIN_FPS pictures a second (the limiter in infamous_clock_probe.h asks g_win_min) and none
 * is presented; Reflex, which times pictures on the screen, rests. The first picture after the window is back goes to the screen again.
 * The graphics card stopped between two pictures twice (2026-12-28 and, minimized, 2026-12-30; cause not known): so the log also says when
 * the window was minimized, came back, lost the front or the screen changed its mode, with the time of day and the picture's number.
 * render_frame_exec keeps its shape, so it keeps its speed profile: it calls win_min_poll and presents through a pointer; Reflex rests
 * because its two driver calls point to nothing meanwhile (rx_rest, rsx_reflex.h).
 * 2027-01-01: the card stopped a third time, again between two pictures, 1.2 s after another window had come to the front (not minimized).
 * So the same rest counts while another program is in front: WIN_MIN_FPS pictures a second, and none to the screen for the first
 * WIN_HOLD_MS, while Windows changes the way it shows the window. Back in front = full speed at once. It counts only after the window has
 * been in front once: a hidden test run never is, and stays at full speed. WIN_BACK=0 = only the minimized window rests.
 * WIN_MIN=0 = as before 2026-12-31 (the log lines stay). With FSR frame generation the pictures are still presented: its swap chain counts on them. */
#define WIN_MIN_FPS 30
#define WIN_HOLD_MS 2000
volatile int g_win_min = 0;          /* WIN_MIN_FPS while minimized or behind another program, else 0; written by the render thread before each picture */
static int s_win_hold = 0;           /* render thread: no picture to the screen now */
static volatile ULONGLONG s_win_away = 0;   /* window thread: since when another program is in front; 0 = the game is, or never was */
static int s_win_fg = 0;             /* the swap chain is the one of FSR frame generation */
static void win_log(const char* what)
{
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(stderr, "[WINDOW] %02u:%02u:%02u.%03u %s (picture %u)%c", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, what, (unsigned)s_d3d.frame_count, 10); fflush(stderr);
}
static void win_msg(UINT msg, WPARAM wp, LPARAM lp)   /* window thread */
{
    static int min = 0; static ULONGLONG since = 0; char b[96];
    if (msg == WM_SIZE) {
        const int m = wp == SIZE_MINIMIZED; if (m == min) return;
        min = m; if (m) { since = GetTickCount64(); win_log("minimized"); return; }
        snprintf(b, sizeof b, "back after %.1f s minimized", (double)(GetTickCount64() - since) * 1e-3); win_log(b);
    } else if (msg == WM_DISPLAYCHANGE) { snprintf(b, sizeof b, "the screen is now %ux%u", (unsigned)LOWORD(lp), (unsigned)HIWORD(lp)); win_log(b); }
    else if (msg == WM_ACTIVATEAPP) {
        static int was = 0; if (wp) was = 1;
        s_win_away = !wp && was ? GetTickCount64() : 0;
        win_log(wp ? "in front" : "no longer in front");
    }
}
static void rx_rest(int on);         /* rsx_reflex.h */
static __declspec(noinline) void win_min_poll(void)   /* render thread, before each picture that would be presented */
{
    static int on = -1, back = 1, was = 0;
    if (on < 0) { const char* e = getenv("WIN_MIN"); on = !(e && *e == '0'); e = getenv("WIN_BACK"); back = on && !(e && *e == '0'); }
    const ULONGLONG away = back ? s_win_away : 0;
    const int st = on && s_d3d.hwnd && IsIconic(s_d3d.hwnd) ? 1 : !away ? 0 : GetTickCount64() - away < WIN_HOLD_MS ? 2 : 3;   /* minimized, just left, behind */
    const int m = st ? WIN_MIN_FPS : 0;
    s_win_hold = st == 1 || st == 2;
    if (st != was) { was = st; g_win_min = m; win_log(!st ? "full speed again" : s_win_fg || st == 3 ? "30 pictures a second" : "30 pictures a second, none to the screen"); }
    rx_rest(m != 0);
}
static __declspec(noinline) HRESULT win_present_do(UINT sync, UINT flags)
{
    if (s_win_hold && !s_win_fg) return s_d3d.device->lpVtbl->GetDeviceRemovedReason(s_d3d.device);   /* a lost card is still noticed */
    return s_d3d.swap_chain->lpVtbl->Present(s_d3d.swap_chain, sync, flags);
}
static HRESULT (*volatile s_win_present)(UINT, UINT) = win_present_do;
