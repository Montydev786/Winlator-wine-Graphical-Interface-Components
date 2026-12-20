/* Slide / fade / zoom / pop animations (with optional bounce) for the taskbar, the Start panel and
 * other programs' windows: open, close, minimise, maximise, restore. */
#include "app.h"
#include <string.h>
#include <math.h>

#define MAX_ANIM 24
typedef struct { HWND h; RECT from, to, restore; DWORD t0, late; int ms, a_from, a_to, end, on, bounce, added, la, la_set; } Anim;
static Anim g_a[MAX_ANIM];
static HWND g_timer_wnd;
static int g_running;
static LRESULT CALLBACK anim_proc(HWND h, UINT m, WPARAM w, LPARAM l);

static void ensure(void) {
    if (g_timer_wnd) return;
    WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = anim_proc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"WinShellAnim"; RegisterClassW(&wc);
    g_timer_wnd = CreateWindowExW(0, L"WinShellAnim", L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
}
int anim_busy(HWND h) { for (int i = 0; i < MAX_ANIM; i++) if (g_a[i].on && g_a[i].h == h) return 1; return 0; }

static int is_ours(HWND h) { wchar_t c[48]; GetClassNameW(h, c, 48); return is_own_class(c); }
static void layered(Anim *a) {
    LONG_PTR ex = GetWindowLongPtrW(a->h, GWL_EXSTYLE);
    if (!(ex & WS_EX_LAYERED)) { SetWindowLongPtrW(a->h, GWL_EXSTYLE, ex | WS_EX_LAYERED); a->added = !is_ours(a->h); }
}
static void unlayer(Anim *a) {
    if (!a->added || !IsWindow(a->h)) return; LONG_PTR ex = GetWindowLongPtrW(a->h, GWL_EXSTYLE); SetWindowLongPtrW(a->h, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_LAYERED); a->added = 0; InvalidateRect(a->h, NULL, TRUE);
}
static void put(Anim *a, RECT r, int alpha) {
    SetWindowPos(a->h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    if (alpha >= 0) { layered(a); if (!a->la_set || alpha != a->la) { SetLayeredWindowAttributes(a->h, 0, (BYTE)alpha, LWA_ALPHA); a->la = alpha; a->la_set = 1; } }   /* only when it changed */
}
static void finish(Anim *a) {
    a->on = 0; if (!IsWindow(a->h)) return;
    if (a->end == ANIM_END_HIDE) { ShowWindow(a->h, SW_HIDE); put(a, a->restore, a->a_to < 0 ? -1 : a->a_to); }
    else if (a->end == ANIM_END_CLOSE) { PostMessageW(a->h, WM_CLOSE, 0, 0); a->on = 1; a->late = GetTickCount() + 600; if (!a->late) a->late = 1; }   /* snap back if the program refuses to close */
    else if (a->end == ANIM_END_MIN) { ShowWindow(a->h, SW_MINIMIZE); put(a, a->restore, 255); unlayer(a); }
    else if (a->end == ANIM_END_MAX) { ShowWindow(a->h, SW_MAXIMIZE); put(a, a->to, 255); unlayer(a); }
    else { put(a, a->to, a->a_to); if (a->a_to >= 255) unlayer(a); }
}
static double ease_fn(double t, int bounce) {
    if (bounce) { double c1 = 1.70158, c3 = c1 + 1, u = t - 1; return 1 + c3 * u * u * u + c1 * u * u; }          /* ease-out-back: overshoots and settles */
    const char *m = cfg_str("anim_ease");
    if (!strcmp(m, "linear")) return t;
    if (!strcmp(m, "inout")) return t < 0.5 ? 4 * t * t * t : 1 - pow(-2 * t + 2, 3) / 2;
    if (!strcmp(m, "elastic")) { if (t <= 0 || t >= 1) return t; return pow(2, -10 * t) * sin((t * 10 - 0.75) * (2 * 3.14159265 / 3)) + 1; }
    return 1 - (1 - t) * (1 - t) * (1 - t);
}
static double ease(const Anim *a, double t) { return ease_fn(t, a->bounce); }
static UINT frame_ms(void) { int f = cfg_int("anim_fps"); if (f < 10) f = 10; if (f > 144) f = 144; return (UINT)(1000 / f); }          /* Settings > Animations > frames per second */
static int scaled_ms(int ms) { int s = cfg_int("anim_speed"); if (s < 25) s = 25; if (s > 400) s = 400; return ms * s / 100; }
static void tick(void) {
    int any = 0; DWORD now = GetTickCount();
    for (int i = 0; i < MAX_ANIM; i++) {
        Anim *a = &g_a[i]; if (!a->on) continue;
        if (!IsWindow(a->h)) { a->on = 0; continue; }
        if (a->late) { if ((int)(now - a->late) >= 0) { a->late = 0; a->on = 0; put(a, a->restore, 255); unlayer(a); } else any = 1; continue; }
        double t = a->ms > 0 ? (double)(now - a->t0) / a->ms : 1; if (t > 1) t = 1;
        if (t >= 1) { finish(a); if (a->on) any = 1; continue; }
        double e = ease(a, t), ee = e > 1 ? 1 : (e < 0 ? 0 : e);
        RECT r; r.left = a->from.left + (int)((a->to.left - a->from.left) * e); r.top = a->from.top + (int)((a->to.top - a->from.top) * e);
        r.right = a->from.right + (int)((a->to.right - a->from.right) * e); r.bottom = a->from.bottom + (int)((a->to.bottom - a->from.bottom) * e);
        if (r.right - r.left < 20) r.right = r.left + 20; if (r.bottom - r.top < 20) r.bottom = r.top + 20;
        int al = a->a_from < 0 || a->a_to < 0 ? -1 : a->a_from + (int)((a->a_to - a->a_from) * ee);
        put(a, r, al); any = 1;
    }
    if (!any && g_running) { KillTimer(g_timer_wnd, 1); g_running = 0; }
}
static LRESULT CALLBACK anim_proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_TIMER) { tick(); return 0; } return DefWindowProcW(h, m, w, l); }

void anim_run(HWND h, RECT from, RECT to, int ms, int a_from, int a_to, int end, RECT restore) {
    ensure(); Anim *slot = NULL;
    for (int i = 0; i < MAX_ANIM; i++) if (g_a[i].on && g_a[i].h == h) slot = &g_a[i];
    for (int i = 0; i < MAX_ANIM && !slot; i++) if (!g_a[i].on) slot = &g_a[i];
    if (!slot) return;
    int keep_added = slot->on && slot->h == h ? slot->added : 0; memset(slot, 0, sizeof *slot); slot->added = keep_added;
    slot->h = h; slot->from = from; slot->to = to; slot->restore = restore; slot->t0 = GetTickCount(); slot->ms = scaled_ms(ms) < 20 ? 20 : scaled_ms(ms); slot->a_from = a_from; slot->a_to = a_to; slot->end = end; slot->on = 1; slot->bounce = cfg_bool("anim_bounce");
    put(slot, from, a_from);
    if (!g_running) { SetTimer(g_timer_wnd, 1, frame_ms(), NULL); g_running = 1; }
}
void anim_cancel(HWND h) { for (int i = 0; i < MAX_ANIM; i++) if (g_a[i].on && g_a[i].h == h) { g_a[i].on = 0; unlayer(&g_a[i]); } }

RECT anim_offset(RECT r, const char *dir, int dist) {
    int dx = 0, dy = 0;
    if (!strcmp(dir, "left")) dx = -dist; else if (!strcmp(dir, "right")) dx = dist; else if (!strcmp(dir, "up")) dy = -dist; else if (!strcmp(dir, "down")) dy = dist;
    OffsetRect(&r, dx, dy); return r;
}
const char *anim_edge_dir(const char *pos) { if (!strcmp(pos, "top")) return "up"; if (!strcmp(pos, "left")) return "left"; if (!strcmp(pos, "right")) return "right"; return "down"; }

/* ---------------------------------------------------------- program windows */
enum { K_OPEN, K_CLOSE, K_MIN, K_MAX, K_REST };
static int kind_cfg(int kind, int *ms, const char **eff, const char **dir) {
    switch (kind) {
    case K_OPEN: *ms = cfg_int("anim_app_ms"); *eff = cfg_str("anim_app_effect"); *dir = cfg_str("anim_app_dir"); return cfg_bool("anim_app_on");
    case K_CLOSE: *ms = cfg_int("anim_app_close_ms"); *eff = cfg_str("anim_app_close_effect"); *dir = cfg_str("anim_app_close_dir"); return cfg_bool("anim_app_close_on");
    case K_MIN: *ms = cfg_int("anim_min_ms"); *eff = cfg_str("anim_min_effect"); *dir = "down"; return cfg_bool("anim_min_on");
    case K_MAX: *ms = cfg_int("anim_max_ms"); *eff = cfg_str("anim_max_effect"); *dir = "up"; return cfg_bool("anim_max_on");
    default: *ms = cfg_int("anim_rest_ms"); *eff = cfg_str("anim_rest_effect"); *dir = "up"; return cfg_bool("anim_rest_on");
    }
}
static int usable(HWND h, RECT *r) { return h && IsWindow(h) && !IsIconic(h) && GetWindowRect(h, r) && r->right - r->left > 40; }

/* ------------------------------------------------------------------ ghost animations
 * Minimise / maximise / restore animate a SNAPSHOT of the window: a small topmost layered window that scales
 * smoothly, while the real window changes state at once. The real window is never resized step by step, so it
 * keeps its size and position (restore returns to where it was) and there is no glitchy re-layout. */
typedef struct { HWND w, target; HBITMAP bmp; int bw, bh, a_from, a_to, ms, bounce, hid, added, active, own; RECT from, to; DWORD t0; } Ghost;
static Ghost g_g; static int g_greg;
static struct { HWND h; HBITMAP b; int w, hh; } g_gc[8]; static int g_gcn, g_gcr;       /* last picture of each window (also used by the previews) */

static void gc_put(HWND h, HBITMAP b, int w, int hh) {
    for (int i = 0; i < g_gcn; i++) if (g_gc[i].h == h) { if (g_gc[i].b && g_gc[i].b != g_g.bmp) DeleteObject(g_gc[i].b); g_gc[i].b = b; g_gc[i].w = w; g_gc[i].hh = hh; return; }
    int i = g_gcn < 8 ? g_gcn++ : (g_gcr++ % 8); if (g_gc[i].b && g_gc[i].b != g_g.bmp) DeleteObject(g_gc[i].b); g_gc[i].h = h; g_gc[i].b = b; g_gc[i].w = w; g_gc[i].hh = hh;
}
HBITMAP anim_cached_bitmap(HWND h, int *w, int *hh) { for (int i = 0; i < g_gcn; i++) if (g_gc[i].h == h && g_gc[i].b) { *w = g_gc[i].w; *hh = g_gc[i].hh; return g_gc[i].b; } return NULL; }
static HBITMAP capture_win(HWND h, int *bw, int *bh) {
    RECT r; if (!GetWindowRect(h, &r)) return NULL; int w = r.right - r.left, hh = r.bottom - r.top; if (w < 8 || hh < 8 || w > 4000 || hh > 4000) return NULL;
    HDC dc = GetDC(NULL), mem = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, w, hh); HGDIOBJ o = SelectObject(mem, b);
    BOOL ok = PrintWindow(h, mem, 0) || PrintWindow(h, mem, 1); SelectObject(mem, o); DeleteDC(mem); ReleaseDC(NULL, dc);
    if (!ok) { DeleteObject(b); return NULL; } *bw = w; *bh = hh; return b;
}
void thumb_note(HWND h) {                     /* remember what the window looked like, for minimised previews */
    RECT r; if (!GetWindowRect(h, &r) || (long)(r.right - r.left) * (r.bottom - r.top) > 2600000L) return; int w, hh; HBITMAP b = capture_win(h, &w, &hh); if (b) gc_put(h, b, w, hh);
}
static HWND g_pre_h;                                   /* a window that was hidden (alpha 0) ahead of its animation */
static void pre_hide(HWND h) {
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); if (ex & WS_EX_LAYERED) { g_pre_h = NULL; return; }
    SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_LAYERED); SetLayeredWindowAttributes(h, 0, 0, LWA_ALPHA); g_pre_h = h;
}
static void pre_unhide(HWND h) {
    if (g_pre_h != h || !IsWindow(h)) return; LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA); SetWindowLongPtrW(h, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_LAYERED); InvalidateRect(h, NULL, TRUE); g_pre_h = NULL;
}
static void ghost_end(void) {
    if (!g_g.active) return; g_g.active = 0;
    if (g_g.w) { KillTimer(g_g.w, 1); DestroyWindow(g_g.w); }
    if (g_g.target && g_g.hid && IsWindow(g_g.target)) {
        SetLayeredWindowAttributes(g_g.target, 0, 255, LWA_ALPHA);
        if (g_g.added) { LONG_PTR ex = GetWindowLongPtrW(g_g.target, GWL_EXSTYLE); SetWindowLongPtrW(g_g.target, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_LAYERED); } InvalidateRect(g_g.target, NULL, TRUE);
    }
    if (g_g.own && g_g.bmp) DeleteObject(g_g.bmp); memset(&g_g, 0, sizeof g_g);
}
static void ghost_frame(double e) {
    RECT a = g_g.from, b = g_g.to, r; r.left = a.left + (int)((b.left - a.left) * e); r.top = a.top + (int)((b.top - a.top) * e); r.right = a.right + (int)((b.right - a.right) * e); r.bottom = a.bottom + (int)((b.bottom - a.bottom) * e);
    if (r.right - r.left < 24) r.right = r.left + 24; if (r.bottom - r.top < 24) r.bottom = r.top + 24; double ee = e < 0 ? 0 : (e > 1 ? 1 : e); int w = r.right - r.left, h = r.bottom - r.top;
    HDC scr = GetDC(NULL), mem = CreateCompatibleDC(scr), src = CreateCompatibleDC(scr); HBITMAP fb = CreateCompatibleBitmap(scr, w, h);
    HGDIOBJ of = SelectObject(mem, fb), os = SelectObject(src, g_g.bmp); SetStretchBltMode(mem, COLORONCOLOR); StretchBlt(mem, 0, 0, w, h, src, 0, 0, g_g.bw, g_g.bh, SRCCOPY);
    POINT pd = { r.left, r.top }, p0 = { 0, 0 }; SIZE sz = { w, h }; BLENDFUNCTION bf; bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = (BYTE)(g_g.a_from + (int)((g_g.a_to - g_g.a_from) * ee)); bf.AlphaFormat = 0;
    UpdateLayeredWindow(g_g.w, scr, &pd, &sz, mem, &p0, 0, &bf, ULW_ALPHA);
    SelectObject(src, os); SelectObject(mem, of); DeleteObject(fb); DeleteDC(src); DeleteDC(mem); ReleaseDC(NULL, scr);
}
static LRESULT CALLBACK ghost_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) {
        double t = g_g.ms > 0 ? (double)(GetTickCount() - g_g.t0) / g_g.ms : 1; if (t >= 1) { ghost_end(); return 0; }
        double e = ease_fn(t, g_g.bounce);
        ghost_frame(e); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static void ghost_start(HWND target, HBITMAP bmp, int bw, int bh, RECT from, RECT to, int ms, int af, int at, int bounce, int hide, int own) {
    ghost_end(); if (!bmp) return;
    if (!g_greg) { WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = ghost_proc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"WinShellGhost"; RegisterClassW(&wc); g_greg = 1; }
    g_g.target = target; g_g.bmp = bmp; g_g.bw = bw; g_g.bh = bh; g_g.from = from; g_g.to = to; g_g.ms = scaled_ms(ms) < 40 ? 40 : scaled_ms(ms); g_g.a_from = af; g_g.a_to = at; g_g.bounce = bounce; g_g.t0 = GetTickCount(); g_g.active = 1; g_g.own = own;
    g_g.w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"WinShellGhost", L"", WS_POPUP, from.left, from.top, from.right - from.left, from.bottom - from.top, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_g.w) { log_write("WARN: could not create the animation snapshot window"); pre_unhide(target); if (own) DeleteObject(bmp); memset(&g_g, 0, sizeof g_g); return; }
    if (hide && target && IsWindow(target)) {
        if (g_pre_h == target) { g_g.hid = 1; g_g.added = 1; g_pre_h = NULL; }                            /* already hidden by the caller: no blink */
        else { LONG_PTR ex = GetWindowLongPtrW(target, GWL_EXSTYLE); if (!(ex & WS_EX_LAYERED)) { SetWindowLongPtrW(target, GWL_EXSTYLE, ex | WS_EX_LAYERED); SetLayeredWindowAttributes(target, 0, 0, LWA_ALPHA); g_g.added = 1; g_g.hid = 1; } }
    }
    ghost_frame(0);                                   /* first picture before the window is shown: no blank flash */
    ShowWindow(g_g.w, SW_SHOWNA); SetTimer(g_g.w, 1, (UINT)((long)bw * bh > 1500000L ? (frame_ms() < 24 ? 24 : frame_ms()) : frame_ms()), NULL);
}
static int ghost_cfg(int kind, int *ms, const char **eff) { const char *d; return cfg_bool("animations") && kind_cfg(kind, ms, eff, &d); }
static int want_bounce(const char *e) { return !strcmp(e, "pop") || cfg_bool("anim_bounce"); }
static RECT bar_slot(HWND h) { RECT tb; if (!bar_entry_rect(h, &tb)) tb = bar_rect(); if (tb.right - tb.left < 24) tb.right = tb.left + 24; if (tb.bottom - tb.top < 24) tb.bottom = tb.top + 24; return tb; }

static HWND g_fs_h; static DWORD g_fs_until;
void anim_fs_tick(void) {
    if (!g_fs_h) return; if (!IsWindow(g_fs_h) || !IsZoomed(g_fs_h) || (int)(GetTickCount() - g_fs_until) > 0) { g_fs_h = NULL; return; }
    RECT r, want; int sw, sh; screen_size(&sw, &sh); if (!skin_max_rect(g_fs_h, &want)) want = (RECT){ 0, 0, sw, sh };
    if (GetWindowRect(g_fs_h, &r) && !EqualRect(&r, &want)) SetWindowPos(g_fs_h, NULL, want.left, want.top, want.right - want.left, want.bottom - want.top, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void do_maximize(HWND h) {
    RECT sr; ShowWindow(h, SW_MAXIMIZE);
    if (skin_max_rect(h, &sr)) { g_fs_h = h; g_fs_until = GetTickCount() + 1500; SetWindowPos(h, NULL, sr.left, sr.top, sr.right - sr.left, sr.bottom - sr.top, SWP_NOZORDER | SWP_NOACTIVATE); return; }     /* custom title bar replaces Wine's: stop at the taskbar */
    if (cfg_bool("reveal_auto")) { g_fs_h = h; g_fs_until = GetTickCount() + 1500; }
    if (cfg_bool("reveal_auto")) { int sw, sh; screen_size(&sw, &sh); SetWindowPos(h, NULL, 0, 0, sw, sh, SWP_NOZORDER | SWP_NOACTIVATE); }       /* reveal bar on: maximise covers the whole screen */
}
void anim_minimize(HWND h) {
    RECT r; int ms, bw, bh; const char *e;
    if (!ghost_cfg(K_MIN, &ms, &e) || !usable(h, &r)) { ShowWindow(h, SW_MINIMIZE); return; }
    HBITMAP b = capture_win(h, &bw, &bh); if (!b) { ShowWindow(h, SW_MINIMIZE); return; }
    gc_put(h, b, bw, bh); int fade = !strcmp(e, "fade");
    ghost_start(h, b, bw, bh, r, fade ? r : bar_slot(h), ms, 255, fade ? 0 : 70, want_bounce(e), 0, 0);       /* the snapshot is already there ... */
    ShowWindow(h, SW_MINIMIZE);                                                                              /* ... when the real window leaves (it keeps its size) */
}
void anim_maximize(HWND h) {
    RECT r, wk = work_rect(); int ms, bw, bh; const char *e;
    if (cfg_bool("reveal_auto")) { int sw_, sh_; screen_size(&sw_, &sh_); wk.left = wk.top = 0; wk.right = sw_; wk.bottom = sh_; }
    { RECT sr; if (skin_max_rect(h, &sr)) wk = sr; }
    if (!ghost_cfg(K_MAX, &ms, &e) || !usable(h, &r) || IsZoomed(h)) { do_maximize(h); return; }
    HBITMAP b = capture_win(h, &bw, &bh); if (!b) { do_maximize(h); return; }
    gc_put(h, b, bw, bh); int fade = !strcmp(e, "fade");
    ghost_start(h, b, bw, bh, r, fade ? r : wk, ms, 255, fade ? 0 : 255, want_bounce(e), !fade, 0);
    do_maximize(h);                                   /* normal position is stored = where the button was clicked */
}
void anim_restore(HWND h) {
    int ms, bw, bh; const char *e; RECT r, from; int on = ghost_cfg(K_REST, &ms, &e);
    if (IsIconic(h)) {
        HBITMAP b = on ? anim_cached_bitmap(h, &bw, &bh) : NULL; if (b) pre_hide(h); ShowWindow(h, SW_RESTORE);          /* hidden first: no flash of the final window */
        if (!b) return; if (!GetWindowRect(h, &r) || r.right - r.left < 40) { pre_unhide(h); return; } int fade = !strcmp(e, "fade");
        ghost_start(h, b, bw, bh, fade ? r : bar_slot(h), r, ms, fade ? 0 : 70, 255, want_bounce(e), 1, 0);
    } else if (IsZoomed(h)) {
        if (!on || !GetWindowRect(h, &from)) { ShowWindow(h, SW_RESTORE); return; }
        HBITMAP b = capture_win(h, &bw, &bh); if (b) pre_hide(h); ShowWindow(h, SW_RESTORE);
        if (!b || !GetWindowRect(h, &r)) { if (b) { pre_unhide(h); DeleteObject(b); } return; } int fade = !strcmp(e, "fade");
        ghost_start(h, b, bw, bh, fade ? r : from, r, ms, 255, fade ? 0 : 255, want_bounce(e), 1, 1);
    } else ShowWindow(h, SW_RESTORE);
}

static struct { HWND h; DWORD t, vt; } g_ph[16]; static int g_nph;
static void ph_release(int i) {
    HWND h = g_ph[i].h; if (IsWindow(h)) { SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA); LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); SetWindowLongPtrW(h, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_LAYERED); InvalidateRect(h, NULL, TRUE); }
    g_ph[i] = g_ph[--g_nph];
}
void anim_prehide(HWND h) {                           /* HSHELL_WINDOWCREATED: hide a new program window before it can flash on screen */
    int ms; const char *e, *d; if (!cfg_bool("animations") || !kind_cfg(K_OPEN, &ms, &e, &d) || !h || !IsWindow(h) || g_nph >= 16) return;
    LONG_PTR st = GetWindowLongPtrW(h, GWL_STYLE), ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (GetWindow(h, GW_OWNER) || (ex & (WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT)) || !((st & WS_CAPTION) == WS_CAPTION || (st & WS_THICKFRAME)) || is_ours(h)) return;
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (pid == GetCurrentProcessId()) return;
    SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_LAYERED); SetLayeredWindowAttributes(h, 0, 0, LWA_ALPHA); g_ph[g_nph].h = h; g_ph[g_nph].t = GetTickCount(); g_ph[g_nph++].vt = 0;
}
void anim_prehide_tick(void) {                        /* never leave a window hidden: give it back if it was not animated */
    DWORD now = GetTickCount(); for (int i = g_nph - 1; i >= 0; i--) { if (!IsWindow(g_ph[i].h)) { g_ph[i] = g_ph[--g_nph]; continue; }
        if (!g_ph[i].vt && IsWindowVisible(g_ph[i].h)) g_ph[i].vt = now; if (now - g_ph[i].t > 5000 || (g_ph[i].vt && now - g_ph[i].vt > 600)) ph_release(i); }
}
static int ph_take(HWND h) { for (int i = 0; i < g_nph; i++) if (g_ph[i].h == h) { g_ph[i] = g_ph[--g_nph]; return 1; } return 0; }
static void ph_give_back(HWND h) { g_ph[g_nph].h = h; g_ph[g_nph++].t = 0; ph_release(g_nph - 1); }
void anim_window(HWND h, int closing) {
    RECT r; int ms, bw, bh; const char *e, *d; int on = kind_cfg(closing ? K_CLOSE : K_OPEN, &ms, &e, &d); int pre = !closing && ph_take(h);
    if (!cfg_bool("animations") || !on || !usable(h, &r) || IsZoomed(h)) { if (pre) ph_give_back(h); if (closing) PostMessageW(h, WM_CLOSE, 0, 0); return; }
    HBITMAP b = capture_win(h, &bw, &bh); if (!b) { if (pre) ph_give_back(h); if (closing) PostMessageW(h, WM_CLOSE, 0, 0); return; }
    if (pre) g_pre_h = h;                                                       /* already hidden: the snapshot takes over without a blink */
    RECT other = r; int slide = !strcmp(e, "slide"), fade = !strcmp(e, "fade");
    if (slide) { int sw, sh; screen_size(&sw, &sh); int dist = (!strcmp(d, "left") || !strcmp(d, "right")) ? (sw < 480 ? sw : 480) : (sh < 360 ? sh : 360); other = anim_offset(r, d, dist * 2 / 3); }
    else if (!fade) { int dx = (r.right - r.left) * 22 / 200, dy = (r.bottom - r.top) * 22 / 200; InflateRect(&other, -dx, -dy); }          /* zoom / pop: from 78 % */
    int fa = slide ? 255 : 0;                                                      /* slide only moves; fade, zoom and pop also fade */
    if (closing) { ghost_start(h, b, bw, bh, r, other, ms, 255, fa, want_bounce(e), 1, 1); PostMessageW(h, WM_CLOSE, 0, 0); }
    else ghost_start(h, b, bw, bh, other, r, ms, fa, 255, want_bounce(e), 1, 1);
}
