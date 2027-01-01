/* Included by stubs.cpp, after the pause menu entries: saving and loading as pages of the game's own pause menu.
 *
 * On the PS3 the system draws the list of saves. The port asked with a Windows box and always wrote over the first save. Here
 * "Save Game" and "Load Game" open a list in the port's overlay, in the style of the PS3's (rsx_ui_saves.h; over_* below). Without the
 * overlay, or with SAVE_MENU=page, the game's "Saved Data" page (ui page 0x19419, a script in core.xpp) shows the saves itself: same rows,
 * highlight and buttons. The rest of this text is about that page.
 *   Save Game: autosave (only shown), New Save, the saves -> Overwrite / Back
 *   Load Game: autosave, the saves -> loads (the game asks first)
 *   Square on a save in either list: deletes it, after a question
 * The page has six rows and builds one per command of its list {save, load, new game}, two text widgets each. The list is made six
 * long (commands = the ids of six texts of the disc installation, which a port never shows), and at the end of building, and after
 * each choice, sm_show gives the rows their texts, hides the ones not used and sets the page's height, up/down and highlight.
 * More than five saves: the rows move along with the highlight, one save at a time, and go round at both ends. Above the rows stands which
 * save of how many is highlighted, and the button that deletes.
 * Script edits (all words checked first): OnCmd's tests for save and load -> room for two calls; its unknown command, back and
 * start go to sm_native_cmd; the end of the build handler goes to sm_native_built.
 * Saving runs on another thread; sm_tick (cellSysutilCheckCallback) shows the list again when ps3_save_done has moved.
 * A save highlighted for a second opens: the details the game wrote with it (reputation, districts, dead drops, blast shards, stunts)
 * appear below it and the rows under it move down.
 * SAVE_MENU=0 disables. Log: "[savemenu] ...". */
#include <algorithm>
#include <ctime>
extern "C" {
#include "../ps3recomp/libs/system/cellSaveData.h"
#include "../ps3recomp/libs/video/rsx_ui_saves_api.h"
extern const char* ppu_vfs_root;
extern void (*g_ps3_sysutil_tick)(void);   /* cellSysutil.c: every sysutil poll */
extern __declspec(dllimport) int __stdcall GetDateFormatA(unsigned long, unsigned long, const void*, const char*, char*, int);
extern __declspec(dllimport) int __stdcall GetTimeFormatA(unsigned long, unsigned long, const void*, const char*, char*, int);
extern __declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
extern volatile unsigned g_pad_title_digital;   /* cellPad.c: the buttons as the game got them */
}
#include "ps3emu/guest_call.h"
extern "C" { extern PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*); void ps3_indirect_call(ppu_context* ctx); }
void func_00021378(ppu_context*); void func_00020EA8(ppu_context*); void func_0016DEB0(ppu_context*); void func_0016DF50(ppu_context*);
void func_001769A8(ppu_context*); void func_00177E20(ppu_context*); void func_002D8800(ppu_context*); void func_004E1DA0(ppu_context*);
void func_00051BE0(ppu_context*); void func_0038EDD0(ppu_context*); void func_0038ED98(ppu_context*); void func_0038ED60(ppu_context*);
void func_00394670(ppu_context*);
namespace save_menu {
enum Mode { ROOT, SAVE, LOAD, OVERWRITE, DEL, OVER /* the list in the overlay is open, the page behind it shows ROOT */ };
enum { ROWS = 6, LIST = 5 /* rows of a list: the sixth one's text shows the details */, MEM = 0x024FF000 };   /* 4 KB of guest memory left free by cellSaveData.c */
const uint32_t FN_BUILT = 0x00FF0030u, FN_CMD = 0x00FF0040u, FN_TICK = 0x00FF0050u;
const uint32_t O_BUILT = MEM, O_CMD = MEM + 8, O_TICK = MEM + 0x10, CMDS = MEM + 0x40, SND = MEM + 0x80, TXT = MEM + 0x100, TXT_LEN = 0x200;
const uint32_t ROW_CMD[ROWS] = { OID(0x226u), OID(0x227u), OID(0x228u), OID(0x229u), OID(0x2094Cu), OID(0x20945u) };   /* texts of the installation, kiosk start, leaving the game */
const uint32_t ROW_OID[ROWS] = { OID(0x19F2Fu), OID(0x19F30u), OID(0x19F31u), OID(0x19F32u), OID(0x19F33u), OID(0x19F34u) };
const uint32_t TXT_A[ROWS] = { OID(0x19F24u), OID(0x19F2Du), OID(0x19F2Bu), OID(0x19F29u), OID(0x19F28u), OID(0x19F25u) };
const uint32_t TXT_B[ROWS] = { OID(0x19F23u), OID(0x19F2Eu), OID(0x19F2Cu), OID(0x19F2Au), OID(0x19F27u), OID(0x19F26u) };
const uint32_t LAYOUT[ROWS] = { OID(0x0B848u), OID(0x19F40u), OID(0x19F3Fu), OID(0x19F3Eu), OID(0x19F3Du), OID(0x19F3Cu) };   /* the page for 1..6 rows */
const uint32_t C_BACK = OID(0x6B3u), C_START = OID(0x18BDCu), T_SAVE = OID(0x1BDDDu), T_LOAD = OID(0x1BDDEu), T_NEW = OID(0x1BDDFu),
               T_AUTO = OID(0x21Cu), T_HINT = OID(0x225u) /* ask for the disc: a text of the installation too */, S_OPEN = OID(0x18859u), S_BACK = OID(0x1885Eu);
struct Row { uint32_t oid; std::string s; int what; };   /* oid: a text of the game, 0: s. what: index into s_saves or one of these */
enum { W_NEW = -1, W_ASK = -2 /* a question, cannot be chosen */, W_YES = -3, W_NO = -4 };
struct Save { ps3_save_info i; bool autosave; };
uint32_t s_page, s_vt, s_block, s_thread; bool s_text_ok; Mode s_mode; std::vector<Save> s_saves; std::vector<Row> s_all, s_rows; Save s_sel; Mode s_from = LOAD; long s_wait = -1;
int s_first, s_cur;   /* of a list: the save in the first row, the highlighted one */
int s_open = -1; uint32_t s_focus; std::chrono::steady_clock::time_point s_since;   /* the row that is open; the highlighted one, and since when */

void call(ppu_context* c, void (*f)(ppu_context*), uint32_t a, uint32_t b = 0, uint32_t d = 0, uint32_t e = 0)
{
    const uint64_t lr = c->lr; c->gpr[3] = a; c->gpr[4] = b; c->gpr[5] = d; c->gpr[6] = e; f(c);
    while (g_trampoline_fn) { void (*t)(void*) = g_trampoline_fn; g_trampoline_fn = nullptr; t(c); }
    c->lr = lr;
}
void sound(ppu_context* c, uint32_t oid) { vm_write32(SND + 4, oid); call(c, func_00394670, 0, SND, 1); }
uint32_t text_entry(uint32_t oid);
std::string text(uint32_t oid)   /* a text of the game in its language */
{
    const uint32_t e = text_entry(oid); if (!e) return "";
    const char* k = (const char*)vm_base + vm_read32(e + 4); return k + std::strlen(k) + 1;
}
std::string label(const Save& v)
{
    std::string r = v.i.sub[0] ? v.i.sub : v.autosave ? text(T_AUTO) : v.i.dir;   /* the game itself writes "(Autosave) 6. ..." */
    if (const char* p = std::strchr(v.i.detail, '%')) { const char* q = p; while (q > v.i.detail && q[-1] >= '0' && q[-1] <= '9') q--; if (q < p) r += "  " + std::string(q, p + 1); }
    return r;
}
std::string when(long long t, size_t room)   /* as Windows writes it here; letters the game's font may not have are left out */
{
    const time_t tt = (time_t)t; const std::tm* m = std::localtime(&tt); if (!t || !m) return "";
    const unsigned short st[8] = { (unsigned short)(m->tm_year + 1900), (unsigned short)(m->tm_mon + 1), (unsigned short)m->tm_wday, (unsigned short)m->tm_mday,
                                   (unsigned short)m->tm_hour, (unsigned short)m->tm_min, 0, 0 };
    char d[64] = "", h[64] = ""; GetDateFormatA(0x400, 1, st, nullptr, d, sizeof d); GetTimeFormatA(0x400, 2, st, nullptr, h, sizeof h);
    std::string y = std::to_string(st[0]), q = d; const size_t at = q.find(y);   /* without the year: the line is short */
    if (at != std::string::npos) { if (at == 0) q.erase(0, y.size() + 1); else q.erase(at - (q[at - 1] == '.' ? 0 : 1), y.size() + (q[at - 1] == '.' ? 0 : 1)); }
    std::string r = "  " + q + (q.size() + std::strlen(h) + 3 > room ? "" : std::string(" ") + h); r.erase(std::remove_if(r.begin(), r.end(), [](char c) { return (unsigned char)c > 126 || c < 32; }), r.end()); return r;
}
std::string line(const Save& v) { const std::string l = label(v); return l + when(v.i.time, l.size() < 48 ? 48 - l.size() : 0); }   /* longer ones would run into the picture of Cole */
void read_saves()
{
    static ps3_save_info f[64]; const int n = ps3_save_list(f, 64); s_saves.clear();
    for (int i = 0; i < n; i++) { const char* u = std::strrchr(f[i].dir, '_'); s_saves.push_back({ f[i], u && !std::strcmp(u, "_0") }); }   /* number 0 = the game's own */
    std::stable_sort(s_saves.begin(), s_saves.end(), [](const Save& a, const Save& b) { return a.autosave != b.autosave ? a.autosave : a.i.time > b.i.time; });
}
int first_for(int cur, int n)   /* the rows move so that one more save stays in sight above and below the highlighted one */
{
    int f = s_first; if (cur <= f) f = cur - 1; if (cur >= f + LIST - 1) f = cur - LIST + 2;
    return std::max(0, std::min(f, n - LIST));
}
void window()
{
    const int n = (int)s_all.size(); s_cur = std::max(0, std::min(s_cur, n - 1)); s_first = first_for(s_cur, n);
    s_rows.assign(s_all.begin() + s_first, s_all.begin() + std::min(n, s_first + LIST));
}
bool list() { return s_mode == SAVE || s_mode == LOAD; }
void rows()
{
    s_rows.clear(); s_all.clear();
    if (s_mode == ROOT || s_mode == OVER) { s_rows = { { T_SAVE, "", 0 }, { T_LOAD, "", 1 }, { T_NEW, "", 2 } }; return; }
    if (s_mode == OVERWRITE) { s_rows = { { 0, "Overwrite:  " + label(s_sel), W_YES }, { 0, "Back", W_NO } }; return; }
    if (s_mode == DEL) { s_rows = { { 0, "Do you really want to delete this save?", W_ASK }, { 0, "Delete:  " + label(s_sel), W_YES }, { 0, "Back", W_NO } }; return; }
    read_saves(); std::vector<Row>& all = s_all; size_t own = 0;
    for (size_t i = 0; i < s_saves.size(); i++) if (s_saves[i].autosave) all.push_back({ 0, line(s_saves[i]), (int)i }); else own++;
    if (s_mode == SAVE && own < 9) all.push_back({ 0, "New Save", W_NEW });   /* the game knows the numbers 1 to 9 */
    for (size_t i = 0; i < s_saves.size(); i++) if (!s_saves[i].autosave) all.push_back({ 0, line(s_saves[i]), (int)i });
    window();
}
uint32_t find(ppu_context* c, uint32_t oid) { call(c, func_00051BE0, vm_read32(vm_read32((uint32_t)c->gpr[2] - 0x79E4) - 0x8000), oid, s_page, 0); return (uint32_t)c->gpr[3]; }
void put(int i, const std::string& s)
{
    const uint32_t t = TXT + i * TXT_LEN; const size_t n = std::min(s.size(), (size_t)TXT_LEN - 4);
    vm_write8(t, 'x'); vm_write8(t + 1, 0); for (size_t k = 0; k < n; k++) vm_write8(t + 2 + (uint32_t)k, (uint8_t)s[k]); vm_write8(t + 2 + (uint32_t)n, 0);
}
std::string details(const Save& v, int most, int* lines)   /* the game's lines, two together where they fit; the percentage is in the row already */
{
    std::string r, cur; *lines = 0; const char* p = v.i.detail;
    auto flush = [&] { if (!cur.empty() && *lines < most) { r += (r.empty() ? "" : "\n") + cur; ++*lines; } cur.clear(); };
    while (*p) {
        const char* e = std::strchr(p, '\n'); std::string l = e ? std::string(p, e) : std::string(p); p = e ? e + 1 : p + std::strlen(p);
        while (!l.empty() && (unsigned char)l.back() <= 32) l.pop_back();
        if (l.empty() || l.find('%') != std::string::npos) continue;
        if (!cur.empty() && cur.size() + 3 + l.size() <= 48) { cur += "   " + l; flush(); } else { flush(); cur = l; }
    }
    flush(); return r;
}
void hint(ppu_context* c)   /* the line above a list: the sixth row's normal text, hung on the first row */
{
    const uint32_t w = find(c, TXT_A[ROWS - 1]); if (!w || !list() || s_rows.empty()) return;
    const int what = s_all[s_cur].what; std::string s = what >= 0 ? "\xEF\x82\x81 Delete" : "";   /* the game's sign for Square */
    if ((int)s_all.size() > LIST) s += (s.empty() ? "" : "      ") + std::to_string(s_cur + 1) + " / " + std::to_string(s_all.size());
    put(ROWS, s); vm_write32(w + 0x60, 4); vm_write32(w + 0x94, 0x42640000u);   /* 57 up: a row is 55 */
    call(c, func_004E1DA0, w, T_HINT); call(c, func_002D8800, w); call(c, s.empty() ? func_0016DEB0 : func_0016DF50, w);
}
void open_row(ppu_context* c, int i)   /* -1: close the open one */
{
    int lines = 0; std::string d; const int n = (int)s_rows.size();
    if (i >= 0 && n <= LIST) d = details(s_saves[s_rows[i].what], n >= LIST ? 4 : 5, &lines);
    s_open = i;
    const uint32_t down = [&] { const float y = lines ? -42.0f * (float)lines - 20.0f : 0.0f; uint32_t u; std::memcpy(&u, &y, 4); return u; }();   /* 20: clear of the highlight */
    for (int k = 0; k < n; k++) for (uint32_t w : { find(c, TXT_A[k]), find(c, TXT_B[k]) }) if (w) vm_write32(w + 0x94, k > i ? down : 0);
    const uint32_t w = find(c, TXT_B[ROWS - 1]), at = i >= 0 ? find(c, TXT_B[i]) : 0; if (!w) return;
    if (lines && at) {   /* the sixth row's highlighted text, hung on the place of row i; text grows upwards from there */
        put(ROWS - 1, d); vm_write32(w + 0x60, vm_read32(at + 0x60)); vm_write32(w + 0x90, vm_read32(at + 0x90)); vm_write32(w + 0x94, down);
        call(c, func_004E1DA0, w, ROW_CMD[ROWS - 1]); call(c, func_002D8800, w); call(c, func_0016DF50, w);
    }
    else if (n < ROWS) call(c, func_0016DEB0, w);
}
void show(ppu_context* c, int focus)
{
    s_open = -1; s_focus = 0;
    rows(); const int n = (int)s_rows.size(); if (!n) return;
    if (list()) focus = s_cur - s_first;
    for (int i = 0; i < ROWS; i++) {
        uint32_t oid = 0xFFFFFFFFu;
        if (i < n) {
            oid = s_rows[i].oid;
            if (!oid) { oid = ROW_CMD[i]; put(i, s_rows[i].s); }
        }
        for (uint32_t w : { find(c, TXT_A[i]), find(c, TXT_B[i]) }) {
            if (!w) continue;
            if (vm_read32(w + 0x90) == 0x42E20000u) vm_write32(w + 0x90, 0x4385C3D6u);   /* their middle, 113 -> 267.5: they start where they did */
            vm_write32(w + 0x94, 0); vm_write32(w + 0x60, w == find(c, TXT_B[i]) ? 4 * i + 5 : 4 * i + 4);   /* its place on the page */
            call(c, func_004E1DA0, w, oid); call(c, func_002D8800, w);   /* the text, and measure it again */
            call(c, i < n ? func_0016DF50 : func_0016DEB0, w);
        }
    }
    const uint32_t a = vm_read32(s_page + 0x2D4), k = vm_read32(s_page + 0x2D8);   /* what the page's buttons do: {kind 0 = go, 1 up / 2 down, from, to} */
    if (a >= 0x10000u && k < 200) for (uint32_t e = a; e < a + k * 16; e += 16) {
        const uint32_t d = vm_read32(e + 4); if (vm_read32(e) != 0 || (d != 1 && d != 2)) continue;
        for (int i = 0; i < n; i++) if (vm_read32(e + 8) == ROW_OID[i]) {
            int to = i; do to = (to + (d == 1 ? n - 1 : 1)) % n; while (s_rows[to].what == W_ASK && to != i);
            vm_write32(e + 12, ROW_OID[to]);
        }
    }
    if (s_block) { call(c, func_00021378, s_block, LAYOUT[n - 1]); call(c, func_00020EA8, s_block, LAYOUT[n - 1]); }
    hint(c);
    call(c, func_001769A8, s_page, ROW_OID[focus < 0 || focus >= n ? 0 : focus]);
}
void go(ppu_context* c, Mode m, int focus = 0) { s_mode = m; show(c, focus); }   /* a list: at s_cur */

/* ---- the list in the overlay ---- */
bool s_over_save, s_page_only; int s_over_ev; char s_over_dir[64];
std::string date(long long t)   /* as Windows writes it here, with the year */
{
    const time_t tt = (time_t)t; const std::tm* m = std::localtime(&tt); if (!t || !m) return "";
    const unsigned short st[8] = { (unsigned short)(m->tm_year + 1900), (unsigned short)(m->tm_mon + 1), (unsigned short)m->tm_wday, (unsigned short)m->tm_mday,
                                   (unsigned short)m->tm_hour, (unsigned short)m->tm_min, 0, 0 };
    char d[64] = "", h[64] = ""; GetDateFormatA(0x400, 1, st, nullptr, d, sizeof d); GetTimeFormatA(0x400, 2, st, nullptr, h, sizeof h);
    std::string r = std::string(d) + "   " + h; r.erase(std::remove_if(r.begin(), r.end(), [](char c) { return (unsigned char)c > 126 || c < 32; }), r.end()); return r;
}
int side(float karma) { return karma < 0 && karma >= -2000 ? -1 : karma > 0 && karma <= 2000 ? 1 : 0; }   /* the game's ranks: -800 to 800, and only exactly 0 is neutral (func_0010A8B8) */
int side_of(const char* dir)   /* of a save: the third word of its STATE is the karma */
{
    char p[1100]; ps3_save_folder(dir, p, sizeof p - 8); std::strcat(p, "/STATE"); unsigned char b[12]; FILE* f = std::fopen(p, "rb"); if (!f) return 0;
    const bool ok = std::fread(b, 1, 12, f) == 12; std::fclose(f); const uint32_t u = (uint32_t)b[8] << 24 | b[9] << 16 | b[10] << 8 | b[11]; float k; std::memcpy(&k, &u, 4); return ok ? side(k) : 0;
}
int side_now() { const uint32_t u = vm_read32(0x007D5F98u); float k; std::memcpy(&k, &u, 4); return side(k); }   /* of the player; the same place on the European and the USA disc (trainer.cpp: kKarma) */
int over_show(const char* dir, int at)   /* the saves as they are now; highlighted: this one, else the one at this place. Returns how many */
{
    static ui_save u[UI_SAVES_MAX]; int n = 0, sel = -1; read_saves(); size_t own = 0; for (const Save& v : s_saves) own += !v.autosave;
    if (s_over_save && own < 9) { std::memset(&u[0], 0, sizeof u[0]); std::strcpy(u[0].dir, "*"); std::strcpy(u[0].title, "New Save"); u[0].side = side_now(); n = 1; }   /* the game knows the numbers 1 to 9 */
    for (const Save& v : s_saves) {
        if (n >= UI_SAVES_MAX) break; if (s_over_save && v.autosave) continue;   /* the game writes that one itself */
        ui_save& o = u[n]; std::memset(&o, 0, sizeof o); std::snprintf(o.dir, sizeof o.dir, "%s", v.i.dir); std::snprintf(o.detail, sizeof o.detail, "%s", v.i.detail); std::snprintf(o.when, sizeof o.when, "%s   %u KB", date(v.i.time).c_str(), v.i.kb); o.side = side_of(v.i.dir);
        const std::string t = v.i.sub[0] ? v.i.sub : v.autosave ? text(T_AUTO) : v.i.dir; std::snprintf(o.title, sizeof o.title, "%s", t.c_str());
        ps3_save_folder(v.i.dir, o.pic, sizeof o.pic - 12); std::strcat(o.pic, "/ICON0.PNG");
        if (dir && !std::strcmp(dir, o.dir)) sel = n; n++;
    }
    std::string logo = std::string(ppu_vfs_root ? ppu_vfs_root : ".") + "/PS3_GAME/USRDIR/ui/xmb/savedata/icon.png"; if (FILE* f = std::fopen(logo.c_str(), "rb")) std::fclose(f); else logo = std::string(ppu_vfs_root ? ppu_vfs_root : ".") + "/USRDIR/ui/xmb/savedata/icon.png";
    ui_saves_show(u, n, sel >= 0 ? sel : at, s_over_save, side_now(), logo.c_str()); return n;
}
int over_at(const char* dir) { int n = s_over_save && !s_saves.empty() && (size_t)std::count_if(s_saves.begin(), s_saves.end(), [](const Save& v) { return !v.autosave; }) < 9 ? 1 : 0; for (const Save& v : s_saves) { if (s_over_save && v.autosave) continue; if (!std::strcmp(v.i.dir, dir)) return n; n++; } return 0; }
void over_do(ppu_context* c)
{
    const int e = s_over_ev; s_over_ev = 0;
    if (e == UIS_OPEN) { sound(c, S_OPEN); return; }
    if (e == UIS_MOVE) { const uint32_t o = s_page ? vm_read32(s_page + 0x2FC) : 0; if (o) sound(c, o); return; }   /* the sound this page makes when its highlight moves (func_00176FB0) */
    if (e == UIS_BACK) { sound(c, S_BACK); if (s_over_dir[0] == 1) { ui_saves_hide(); s_mode = ROOT; } return; }
    std::fprintf(stderr, "[savemenu] overlay: %s %s\n", e == UIS_DELETE ? "delete" : s_over_save ? "save" : "load", s_over_dir);
    if (e == UIS_DELETE) { const int at = over_at(s_over_dir); ps3_save_delete(s_over_dir); sound(c, S_BACK); if (!over_show(nullptr, at)) { ui_saves_hide(); s_mode = ROOT; } return; }
    if (e != UIS_TAKE) return;
    if (s_over_save) { ps3_save_pick(s_over_dir, 1); s_wait = ps3_save_done(); s_since = std::chrono::steady_clock::now(); call(c, func_0038EDD0, 0); return; }
    ui_saves_hide(); s_mode = ROOT; ps3_save_pick(s_over_dir, 0); call(c, func_0038ED98, 0);   /* the game asks first; the page stays when the answer is no */
}

void native_built(ppu_context* c)   /* the page is there: {page, the block of rows} */
{
    const uint32_t a = (uint32_t)c->gpr[4]; s_page = vm_read32(a); s_block = vm_read32(a + 4); s_vt = s_page ? vm_read32(s_page) : 0; s_wait = -1; s_thread = GetCurrentThreadId();
    ps3_save_pick(nullptr, 0);   /* a load that was cancelled leaves none behind */
    if (s_page) go(c, ROOT); std::fprintf(stderr, "[savemenu] page %08X rows %08X\n", s_page, s_block); c->gpr[3] = 0;
}
void close(ppu_context* c)   /* the whole menu */
{
    const uint32_t p = s_page, o = vm_read32(vm_read32(p) + 0xF8), f = vm_read32(o); s_page = 0; const uint64_t toc = c->gpr[2], lr = c->lr;
    c->gpr[3] = p; c->gpr[2] = vm_read32(o + 4); c->ctr = f; ps3_indirect_call(c);
    while (g_trampoline_fn) { void (*t)(void*) = g_trampoline_fn; g_trampoline_fn = nullptr; t(c); }
    c->gpr[2] = toc; c->lr = lr;
}
void choose(ppu_context* c, int i)
{
    if (i >= (int)s_rows.size()) return;
    const int w = s_rows[i].what; const bool save = s_mode == SAVE || s_mode == OVERWRITE;
    std::fprintf(stderr, "[savemenu] mode %d row %d (%d)\n", s_mode, i, w);
    if (s_wait >= 0) return;   /* still saving */
    if (s_mode == ROOT) {
        if (w == 2) { call(c, func_0038ED60, 0); return; }   /* asks first; the page stays when the answer is no */
        if (!s_page_only && ui_saves_ready()) { s_over_save = w == 0; s_over_ev = 0; sound(c, S_OPEN); if (over_show(nullptr, 0)) s_mode = OVER; else ui_saves_hide(); return; }
        sound(c, S_OPEN); s_first = s_cur = 0; go(c, w == 0 ? SAVE : LOAD); if (s_rows.empty()) { go(c, ROOT, w); return; }
        if (w == 0 && s_rows.size() > 1 && s_rows[1].what == W_NEW) { s_cur = 1; show(c, 1); } return;   /* not on the autosave */
    }
    if (w == W_ASK) return;
    if (w == W_NO) { sound(c, S_BACK); go(c, s_from); return; }   /* where the list was left */
    if (w == W_NEW || (w == W_YES && s_mode == OVERWRITE)) { ps3_save_pick(w == W_NEW ? "*" : s_sel.i.dir, 1); s_wait = ps3_save_done(); s_since = std::chrono::steady_clock::now(); call(c, func_0038EDD0, 0); return; }
    if (w == W_YES) { ps3_save_delete(s_sel.i.dir); sound(c, S_BACK); go(c, s_from); if (s_rows.empty()) go(c, ROOT, 1); return; }
    if (w < 0 || w >= (int)s_saves.size()) return;
    if (save && s_saves[w].autosave) return;   /* the game writes this one itself */
    s_sel = s_saves[w]; s_from = s_mode;
    if (save) { sound(c, S_OPEN); go(c, OVERWRITE); return; }
    ps3_save_pick(s_sel.i.dir, 0); call(c, func_0038ED98, 0);   /* the game asks first; the list stays when the answer is no */
}
void ask_delete(ppu_context* c)
{
    const int w = s_all[s_cur].what; if (w < 0 || w >= (int)s_saves.size()) return;
    std::fprintf(stderr, "[savemenu] delete? %s\n", s_saves[w].i.dir); s_sel = s_saves[w]; s_from = s_mode; sound(c, S_OPEN); go(c, DEL, 2);
}
void moved(ppu_context* c)   /* another row of the list is highlighted */
{
    const int n = (int)s_all.size(), was = s_cur - s_first; int i = 0; while (i < (int)s_rows.size() && ROW_OID[i] != s_focus) i++;
    if (i == (int)s_rows.size()) return;
    const int cur = n > LIST && was == LIST - 1 && i == 0 ? 0 : n > LIST && was == 0 && i == LIST - 1 ? n - 1 : s_first + i;   /* round the ends */
    if (cur == s_cur) { if (s_open >= 0) open_row(c, -1); return; }
    s_cur = cur; if (first_for(cur, n) != s_first) { const auto t = s_since; show(c, 0); s_focus = ROW_OID[s_cur - s_first]; s_since = t; return; }
    if (s_open >= 0) open_row(c, -1); hint(c);
}
void native_cmd(ppu_context* c)
{
    const uint32_t cmd = vm_read32((uint32_t)c->gpr[4]);
    std::fprintf(stderr, "[savemenu] command %05X in mode %d\n", cmd, s_mode);
    if (s_page && vm_read32(s_page) == s_vt && s_mode != OVER) {
        if (cmd == C_START) close(c);
        else if (cmd == C_BACK) {
            if (s_mode == ROOT) { const uint32_t p = s_page; s_page = 0; call(c, func_00177E20, p); }
            else if (s_wait < 0) go(c, list() ? ROOT : s_from, s_mode == LOAD ? 1 : 0);
        }
        else for (int i = 0; i < ROWS; i++) if (cmd == ROW_CMD[i]) { choose(c, i); break; }
    }
    c->gpr[3] = 0;
}
/* what tick() has to do now: 1 the saving is over, 2 another row is highlighted, 3 it has been for a second, 4 delete this save?, 5 something happened in the overlay */
int due()
{
    if (!s_page || GetCurrentThreadId() != s_thread) return 0;
    static unsigned pad; static bool square; const unsigned p = g_pad_title_digital; if (p & ~pad & 0x8000) square = true; pad = p;   /* kept while the highlight moves */
    if (s_mode == OVER) {
        if (!ui_saves_open()) { s_mode = ROOT; s_wait = -1; square = false; return 0; }
        char d[64] = ""; const int e = ui_saves_ask(d); if (e && s_wait < 0) { s_over_ev = e; std::memcpy(s_over_dir, d, sizeof d); if (e == UIS_BACK && d[0]) s_over_dir[0] = 1; square = false; return 5; }   /* 1: out of the list, not only out of its question */
    }
    if (s_wait >= 0) { square = false; return ps3_save_done() != s_wait || std::chrono::steady_clock::now() - s_since > std::chrono::seconds(10) ? 1 : 0; }   /* 10 s: the game did not save after all */
    if (!list() || s_rows.empty() || vm_read32(s_page) != s_vt) { square = false; return 0; }
    const auto now = std::chrono::steady_clock::now(); const uint32_t f = vm_read32(s_page + 0x2E4);
    if (f != s_focus) { s_focus = f; s_since = now; return 2; }
    if (square) { square = false; return 4; }
    return s_open < 0 && now - s_since > std::chrono::seconds(1) ? 3 : 0;
}
int s_due;
void native_tick(ppu_context* c)
{
    if (s_due == 1) {
        s_wait = -1; if (s_mode == OVER) { read_saves(); const Save* v = nullptr; for (const Save& s : s_saves) if (!s.autosave && (!v || s.i.time > v->i.time)) v = &s; const std::string d = v ? v->i.dir : ""; over_show(d.c_str(), 0); }   /* on the save just made */
        else if (vm_read32(s_page) == s_vt) { go(c, SAVE); for (size_t i = 0; i < s_all.size(); i++) if (s_all[i].what >= 0 && !s_saves[s_all[i].what].autosave) { s_cur = (int)i; show(c, 0); break; } }   /* on the save just made */
        std::fprintf(stderr, "[savemenu] saved, list again\n");
    }
    else if (s_due == 5) over_do(c);
    else if (s_due == 2) moved(c);
    else if (s_due == 4) ask_delete(c);
    else if (s_due == 3) for (size_t i = 0; i < s_rows.size(); i++) if (ROW_OID[i] == s_focus && s_rows[i].what >= 0) { open_row(c, (int)i); std::fprintf(stderr, "[savemenu] row %d open\n", (int)i); }
    if (s_due == 3 && s_open < 0) s_since += std::chrono::hours(1);   /* a row without details */
    c->gpr[3] = 0;
}
void tick() { if ((s_due = due()) != 0) g_ps3_guest_caller(O_TICK, 0, 0, 0, 0, 0, 0, 0, 0); }

uint32_t s_table, s_table_n;   /* the game's texts: {id, name + 0 + text, 0}, sorted by id nowhere, so searched once */
uint32_t text_entry(uint32_t oid) { for (uint32_t i = 0; i < s_table_n; i++) if (vm_read32(s_table + i * 12) == oid) return s_table + i * 12; return 0; }
bool is_entry(uint32_t e) { const uint32_t k = vm_read32(e + 4); return vm_read32(e + 8) == 0 && vm_read32(e) - 1 < 0x3FFFF && k >= 0x40000000u && k < 0x60000000u; }
bool patch_text(uint32_t e)   /* e: the entry of "Save Game" */
{
    if (!pm_readable(e - 12 * 2000, 12 * 4000) && !pm_readable(e - 12, 24)) return false;
    uint32_t a = e, b = e; while (pm_readable(a - 12, 12) && is_entry(a - 12)) a -= 12; while (pm_readable(b, 12) && is_entry(b)) b += 12;
    s_table = a; s_table_n = (b - a) / 12;
    for (int i = 0; i < ROWS; i++) if (!text_entry(ROW_CMD[i]) || !text_entry(T_HINT)) { s_table_n = 0; return false; }
    vm_write8(TXT + ROWS * TXT_LEN, 'x'); vm_write32(text_entry(T_HINT) + 4, TXT + ROWS * TXT_LEN);
    for (int i = 0; i < ROWS; i++) { vm_write8(TXT + i * TXT_LEN, 'x'); vm_write32(text_entry(ROW_CMD[i]) + 4, TXT + i * TXT_LEN); }
    std::fprintf(stderr, "[savemenu] texts: %u at %08X\n", s_table_n, s_table); return s_text_ok = true;
}
uint32_t jmp(int d) { return 0x42000000u | (uint32_t)(d & 0xFFFF); }
bool patch_script(uint32_t L)   /* L: the list {save, load, new game} */
{
    const uint32_t S = L - 0x56F8;
    static const uint32_t test[] = { 0x3B010000u, 0x3B070000u, 0x1C040004u, 0, 0x01040400u, W_, 0x980C0007u, 0x3A0B0000u, 0x43000014u, 0x38000000u, 0, W_, 0x42000180u,
                                     0x3B010000u, 0x3B070000u, 0x1C040004u, 0, 0x01040400u, W_, 0x980C0007u, 0x3A0B0000u, 0x43000014u, 0x38000000u, 0, W_, 0x4200014Cu };
    static const uint32_t up[] = { 0x3B040000u, 0x3D040000u, 0x3B040000u, 0x1C040104u, 0, 0x22000403u, 0x34082029u, 0, W_, 0x3A040000u, 0x3A040000u };
    static const uint32_t out[] = { 0x3B040000u, 0x1C040104u, 0, 0x22000403u, 0x34040000u, 0, W_, 0x3A040000u };
    static const uint32_t other[] = { 0x3B040000u, 0x1C040004u, 0, 0xA2040005u, W_, 0x3A040000u, 0x40080000u };
    static const uint32_t end[] = { 0x3A080000u, 0x40000000u, 0x1D000000u };
    const char* bad = !pm_match(S + 0x1C, test, 26) ? "tests" : !pm_match(S + 0xDC, up, 11) ? "back" : !pm_match(S + 0x160, out, 8) ? "start" : !pm_match(S + 0x1B4, other, 7) ? "other"
                    : !pm_match(S + 0xBC8, end, 3) ? "end" : vm_read32(S + 0x56A8) != L || vm_read32(S + 0x56AC) != 3 || vm_read32(S + 0x5688) != 5 ? "lists" : nullptr;
    if (bad) { std::fprintf(stderr, "[savemenu] script at %08X differs (%s) -- not patched\n", S, bad); return false; }
    for (uint32_t e = S - 0x5060, i = 0; i < 12; i++, e += 0xC0) if (pm_readable(e - 0x30, 0x34) && vm_read32(e) == 0x440B2667u) vm_write32(e, 0x44610000u);   /* the text boxes: 900 wide, not 556.6, or the lines break */
    const uint32_t opd[6] = { FN_BUILT, PM_TOC, FN_CMD, PM_TOC, FN_TICK, PM_TOC }; pm_write(O_BUILT, opd, 6);
    pm_write(CMDS, ROW_CMD, ROWS); vm_write32(CMDS + 24, C_BACK); vm_write32(CMDS + 28, C_START);
    const uint32_t cmd[8] = { 0x3B040000u, 0x1C040004u, 0, 0x38040000u, 1, O_CMD, 0x3A040000u, jmp(0x1CC - 0x3C) };
    const uint32_t built[12] = { 0x3B040000u, 0x1C040104u, 0, 0x22000403u, 0x3B040000u, 0xB0000000u, 0x22000403u, 0x38080000u, 3, O_BUILT, 0x3A080000u, 0x40000000u };
    pm_write(S + 0x20, cmd, 8); pm_write(S + 0x40, built, 12); vm_write32(S + 0x1C, jmp(0x68));
    vm_write32(S + 0x1B4, jmp(0x20 - 0x1B4));
    uint32_t b[8]; std::memcpy(b, cmd, sizeof b); b[7] = jmp(4); pm_write(S + 0x160, b, 8); b[7] = jmp(0x10); pm_write(S + 0xDC, b, 8);
    vm_write32(S + 0xBCC, jmp(0x40 - 0xBCC));
    vm_write32(S + 0x5688, 8); vm_write32(S + 0x5684, CMDS); vm_write32(S + 0x56AC, ROWS); vm_write32(S + 0x56A8, CMDS);
    std::fprintf(stderr, "[savemenu] script patched at %08X\n", S); return true;
}
void search()   /* a thread of its own: the page and the texts are loaded a while after the start */
{
    using namespace std::chrono; std::this_thread::sleep_for(seconds(3)); bool script = false; uint32_t entry = 0;
    uint8_t k[16]; for (int i = 0; i < 4; i++) { const uint32_t v = i < 3 ? T_SAVE + (i == 1 ? T_LOAD - T_SAVE : i == 2 ? T_NEW - T_SAVE : 0) : ROW_OID[0]; for (int j = 0; j < 4; j++) k[i * 4 + j] = (uint8_t)(v >> (24 - 8 * j)); }
    for (int pass = 0; pass < 300 && !(script && entry); pass++) {
        uint8_t* hi = vm_base + 0x60000000ull;
        for (uint8_t* p = vm_base + 0x40000000ull; p < hi && !(script && entry);) {
            inf_mbi m; if (!VirtualQuery(p, &m, sizeof m)) break;
            uint8_t* rb = (uint8_t*)m.base; uint8_t* re = rb + m.size; if (re > hi) re = hi;
            if (m.state == 0x1000 && m.prot && !(m.prot & 0x101)) for (uint8_t* q = rb < p ? p : rb; q + 32 < re; q += 4) {
                if (std::memcmp(q, k, 4)) continue;
                const uint32_t ea = (uint32_t)(q - vm_base);
                if (!entry && is_entry(ea) && pm_readable(vm_read32(ea + 4), 32) && !std::memcmp(vm_base + vm_read32(ea + 4), "u_menu_save_game", 17)) entry = ea;
                if (!script && !std::memcmp(q, k, 16)) script = pm_readable(ea - 0x56F8, 0x5800) && (vm_read32(ea - 0x50) == ea) && (s_text_ok || (entry && patch_text(entry))) && patch_script(ea);
            }
            p = rb + m.size;
        }
        if (!(script && entry)) std::this_thread::sleep_for(seconds(1));
    }
    std::fprintf(stderr, "[savemenu] done: page %s, texts %s\n", script ? "ok" : "NOT FOUND", entry ? "ok" : "NOT FOUND");
}
void start()
{
    const char* e = std::getenv("SAVE_MENU"); if (e && *e == '0') return; s_page_only = e && !std::strcmp(e, "page");
    ppu_register_function(FN_BUILT, native_built); ppu_register_function(FN_CMD, native_cmd); ppu_register_function(FN_TICK, native_tick);
    g_ps3_sysutil_tick = tick; std::thread(search).detach();
}
}
