/* Themed popup menus: a scroll bar + mouse wheel when the menu is taller than the screen, and cascading sub-menus.
 * app_popup() builds its menus from arrays: an id <= -100 is a sub-menu title and (-100 - id) items follow it. */
#include "app.h"
#include <string.h>
#include <stdlib.h>

#define CLS L"WinShellMenu"
typedef struct { wchar_t text[128]; int id, flags, nch; } MI;
typedef struct { HWND w; int cnt, list[200], x, y, wd, ht, content, scroll, hot; } Lvl;
static MI g_it[260]; static int g_nit, g_top[260], g_ntop;
static Lvl g_lv[2]; static int g_nlv, g_done, g_result, g_sbdrag, g_sbd_lvl, g_active_once; static HWND g_root;

static int rowh(const MI *m) { return m->text[0] ? px(30) : px(9); }
static int sbw(const Lvl *L) { return L->content + px(8) > L->ht ? px(12) : 0; }
static int maxscroll(const Lvl *L) { int m = L->content + px(8) - L->ht; return m > 0 ? m : 0; }
static int selectable(const MI *m) { return m->text[0] && !(m->flags & MF_GRAYED); }

static void level_size(Lvl *L) {
    HDC dc = GetDC(NULL); HGDIOBJ o = SelectObject(dc, g_font); int maxw = 0, content = 0; int sw, sh; screen_size(&sw, &sh);
    for (int k = 0; k < L->cnt; k++) { const MI *m = &g_it[L->list[k]]; content += rowh(m); if (m->text[0]) { SIZE sz = { 0, 0 }; GetTextExtentPoint32W(dc, m->text, lstrlenW(m->text), &sz); if (sz.cx > maxw) maxw = sz.cx; } }
    SelectObject(dc, o); ReleaseDC(NULL, dc); L->content = content; int maxh = sh - px(24); L->ht = content + px(8) > maxh ? maxh : content + px(8);
    L->wd = maxw + px(64); if (L->wd < px(190)) L->wd = px(190); if (L->wd > px(400)) L->wd = px(400); L->wd += sbw(L);
    if (L->scroll > maxscroll(L)) L->scroll = maxscroll(L); if (L->scroll < 0) L->scroll = 0;
}
static int row_at(const Lvl *L, int cy) {                         /* client y -> index in the list, or -1 */
    int y = px(4) - L->scroll; for (int k = 0; k < L->cnt; k++) { int h = rowh(&g_it[L->list[k]]); if (cy >= y && cy < y + h) return k; y += h; } return -1;
}
static int row_top(const Lvl *L, int idx) { int y = px(4) - L->scroll; for (int k = 0; k < idx; k++) y += rowh(&g_it[L->list[k]]); return y; }

static LRESULT CALLBACK lvl_proc(HWND h, UINT m, WPARAM w, LPARAM l);
static void make_window(int li) {
    static int reg; if (!reg) { WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = lvl_proc; wc.hInstance = GetModuleHandleW(NULL); wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.lpszClassName = CLS; RegisterClassW(&wc); reg = 1; }
    g_lv[li].w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLS, L"", WS_POPUP, g_lv[li].x, g_lv[li].y, g_lv[li].wd, g_lv[li].ht, NULL, NULL, GetModuleHandleW(NULL), NULL);
    SetWindowLongPtrW(g_lv[li].w, GWLP_USERDATA, (LONG_PTR)li);
}
static void place(int li) { SetWindowPos(g_lv[li].w, HWND_TOPMOST, g_lv[li].x, g_lv[li].y, g_lv[li].wd, g_lv[li].ht, SWP_NOACTIVATE | SWP_SHOWWINDOW); InvalidateRect(g_lv[li].w, NULL, FALSE); }
static void close_sub(void) { if (g_nlv == 2) { DestroyWindow(g_lv[1].w); g_lv[1].w = NULL; g_nlv = 1; } }
static void open_sub(int row) {                                    /* the sub-menu of row `row` in level 0, to the right (or left) of it */
    const MI *hd = &g_it[g_lv[0].list[row]]; if (hd->nch <= 0) return; int first = g_lv[0].list[row] + 1;
    if (g_nlv == 2 && g_lv[1].cnt > 0 && g_lv[1].list[0] == first) return; close_sub();
    Lvl *S = &g_lv[1]; memset(S, 0, sizeof *S); S->cnt = hd->nch > 200 ? 200 : hd->nch; for (int k = 0; k < S->cnt; k++) S->list[k] = first + k; S->hot = -1; level_size(S);
    int sw, sh; screen_size(&sw, &sh); Lvl *P = &g_lv[0]; int ty = P->y + row_top(P, row) - px(4);
    S->x = P->x + P->wd - px(3); if (S->x + S->wd > sw) S->x = P->x - S->wd + px(3); if (S->x < 0) S->x = 0;
    S->y = ty; if (S->y + S->ht > sh) S->y = sh - S->ht - px(4); if (S->y < 0) S->y = 0;
    g_nlv = 2; make_window(1); place(1);
}
static void paint_level(HDC dc, int li, int W, int H) {
    Lvl *L = &g_lv[li]; ui_target("taskbar"); Theme th = app_theme(1); COLORREF dim = c_mix(th.bg, th.text, 0.45), line = c_mix(th.bg, th.text, 0.25);
    g_fill(dc, (RECT){ 0, 0, W, H }, th.bg); SetBkMode(dc, TRANSPARENT); HGDIOBJ of = SelectObject(dc, g_font); int bar = sbw(L), right = W - bar;
    int y = px(4) - L->scroll;
    for (int k = 0; k < L->cnt; k++) {
        const MI *m = &g_it[L->list[k]]; int h = rowh(m); RECT r = { px(3), y, right - px(3), y + h }; y += h; if (r.bottom < 0 || r.top > H) continue;
        if (!m->text[0]) { g_fill(dc, (RECT){ px(10), r.top + h / 2, right - px(10), r.top + h / 2 + 1 }, line); continue; }
        int gray = m->flags & MF_GRAYED, hot = k == L->hot && !gray; if (hot) g_fill(dc, r, th.accent);
        COLORREF fg = gray ? dim : (hot ? RGB(255, 255, 255) : th.text);
        if (m->flags & MF_CHECKED) { HPEN p = CreatePen(PS_SOLID, 2, fg); HGDIOBJ op = SelectObject(dc, p); int cx = r.left + px(12), cy = (r.top + r.bottom) / 2; MoveToEx(dc, cx - px(4), cy, NULL); LineTo(dc, cx - px(1), cy + px(4)); LineTo(dc, cx + px(5), cy - px(4)); SelectObject(dc, op); DeleteObject(p); }
        g_text(dc, m->text, (RECT){ r.left + px(28), r.top, r.right - px(24), r.bottom }, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, fg);
        if (m->nch > 0) g_text(dc, L">", (RECT){ r.right - px(22), r.top, r.right - px(6), r.bottom }, DT_CENTER | DT_VCENTER | DT_SINGLELINE, fg);
    }
    if (bar) {                                                     /* scroll bar */
        RECT tr = { W - bar, 0, W, H }; g_fill(dc, tr, c_mix(th.bg, th.text, 0.10)); int total = L->content + px(8), th_ = H * H / total; if (th_ < px(28)) th_ = px(28);
        int top = maxscroll(L) ? (H - th_) * L->scroll / maxscroll(L) : 0; RECT thumb = { W - bar + px(2), top + 1, W - px(2), top + th_ - 1 }; g_fill(dc, thumb, g_sbdrag && g_sbd_lvl == li ? th.accent : c_mix(th.bg, th.text, 0.45));
    }
    g_frame(dc, (RECT){ 0, 0, W, H }, th.active, 1); SelectObject(dc, of);
}
static LRESULT CALLBACK lvl_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int li = (int)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); HDC mem = CreateCompatibleDC(hdc); HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); HGDIOBJ old = SelectObject(mem, bmp);
        paint_level(mem, li, rc.right, rc.bottom); BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    }
    (void)w; (void)l; return DefWindowProcW(h, m, w, l);
}

static int level_at(POINT pt) { for (int i = g_nlv - 1; i >= 0; i--) { RECT r = { g_lv[i].x, g_lv[i].y, g_lv[i].x + g_lv[i].wd, g_lv[i].y + g_lv[i].ht }; if (in_rect(&r, pt.x, pt.y)) return i; } return -1; }
static void set_hot(int li, int idx) { if (g_lv[li].hot != idx) { g_lv[li].hot = idx; InvalidateRect(g_lv[li].w, NULL, FALSE); } }
static void set_scroll(int li, int s) { Lvl *L = &g_lv[li]; if (s > maxscroll(L)) s = maxscroll(L); if (s < 0) s = 0; if (s != L->scroll) { L->scroll = s; InvalidateRect(L->w, NULL, FALSE); } }
static void choose(int li, int row) {
    const MI *m = &g_it[g_lv[li].list[row]]; if (!selectable(m)) return;
    if (m->nch > 0) { if (li == 0) open_sub(row); return; }
    g_result = m->id; g_done = 1;
}
static void scroll_thumb(int li, int cy) {                         /* drag the thumb: client y -> scroll */
    Lvl *L = &g_lv[li]; int total = L->content + px(8), th_ = L->ht * L->ht / total; if (th_ < px(28)) th_ = px(28); int span = L->ht - th_; if (span < 1) return;
    set_scroll(li, (cy - th_ / 2) * maxscroll(L) / span);
}
static void step_hot(int li, int dir) {
    Lvl *L = &g_lv[li]; int k = L->hot; for (int tries = 0; tries < L->cnt; tries++) { k += dir; if (k < 0) k = L->cnt - 1; if (k >= L->cnt) k = 0; if (selectable(&g_it[L->list[k]])) break; }
    set_hot(li, k); int top = row_top(L, k), h = rowh(&g_it[L->list[k]]); if (top < 0) set_scroll(li, L->scroll + top - px(4)); else if (top + h > L->ht) set_scroll(li, L->scroll + top + h - L->ht + px(4));
}
static LRESULT CALLBACK root_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEMOVE: { POINT pt; GetCursorPos(&pt); int li = level_at(pt);
        if (g_sbdrag) { scroll_thumb(g_sbd_lvl, pt.y - g_lv[g_sbd_lvl].y); return 0; }
        if (li < 0) return 0; Lvl *L = &g_lv[li]; int cx = pt.x - L->x, cy = pt.y - L->y; if (cx >= L->wd - sbw(L) && sbw(L)) return 0;
        int row = row_at(L, cy); if (row >= 0 && !g_it[L->list[row]].text[0]) row = -1; set_hot(li, row);
        if (li == 0) { if (row >= 0 && g_it[L->list[row]].nch > 0 && selectable(&g_it[L->list[row]])) open_sub(row); else if (row >= 0) close_sub(); }
        return 0; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: { POINT pt; GetCursorPos(&pt); int li = level_at(pt); if (li < 0) { g_result = 0; g_done = 1; return 0; }
        Lvl *L = &g_lv[li]; if (sbw(L) && pt.x - L->x >= L->wd - sbw(L)) { g_sbdrag = 1; g_sbd_lvl = li; scroll_thumb(li, pt.y - L->y); InvalidateRect(L->w, NULL, FALSE); } return 0; }
    case WM_LBUTTONUP: case WM_RBUTTONUP: { POINT pt; GetCursorPos(&pt); if (g_sbdrag) { g_sbdrag = 0; InvalidateRect(g_lv[g_sbd_lvl].w, NULL, FALSE); return 0; }
        int li = level_at(pt); if (li < 0) return 0; Lvl *L = &g_lv[li]; if (sbw(L) && pt.x - L->x >= L->wd - sbw(L)) return 0; int row = row_at(L, pt.y - L->y); if (row >= 0) choose(li, row); return 0; }
    case WM_MOUSEWHEEL: { POINT pt; GetCursorPos(&pt); int li = level_at(pt); if (li < 0) li = g_nlv - 1; set_scroll(li, g_lv[li].scroll - (short)HIWORD(w) / WHEEL_DELTA * px(60)); return 0; }
    case WM_KEYDOWN: { int li = g_nlv - 1;
        if (w == VK_ESCAPE) { if (g_nlv == 2) close_sub(); else { g_result = 0; g_done = 1; } }
        else if (w == VK_DOWN) step_hot(li, 1); else if (w == VK_UP) step_hot(li, -1);
        else if (w == VK_RIGHT && g_nlv == 1 && g_lv[0].hot >= 0) open_sub(g_lv[0].hot); else if (w == VK_LEFT) close_sub();
        else if (w == VK_RETURN && g_lv[li].hot >= 0) choose(li, g_lv[li].hot);
        return 0; }
    case WM_ACTIVATE: if (LOWORD(w) != WA_INACTIVE) g_active_once = 1; else if (g_active_once && !g_done) { g_result = 0; g_done = 1; } return 0;
    case WM_CAPTURECHANGED: return 0;
    }
    return lvl_proc(h, m, w, l);
}

int menu_run(HWND owner, const wchar_t **labels, const int *ids, const int *flags, int n, int x, int y) {
    (void)owner; g_nit = 0; g_ntop = 0;
    for (int i = 0; i < n && g_nit < 260; i++) { MI *m = &g_it[g_nit]; memset(m, 0, sizeof *m); if (labels[i]) lstrcpynW(m->text, labels[i], 128); m->id = ids[i]; m->flags = flags ? flags[i] : 0; if (m->id <= -100 && labels[i]) m->nch = -100 - m->id; g_nit++; }
    for (int i = 0; i < g_nit; ) { g_top[g_ntop++] = i; i += g_it[i].nch > 0 ? 1 + g_it[i].nch : 1; }
    if (g_ntop == 0) return 0;
    memset(g_lv, 0, sizeof g_lv); g_nlv = 1; g_done = 0; g_result = 0; g_sbdrag = 0; g_active_once = 0;
    Lvl *L = &g_lv[0]; L->cnt = g_ntop > 200 ? 200 : g_ntop; for (int k = 0; k < L->cnt; k++) L->list[k] = g_top[k]; L->hot = -1; level_size(L);
    int sw, sh; screen_size(&sw, &sh); L->x = x; L->y = y; if (L->x + L->wd > sw - 2) L->x = sw - L->wd - 2; if (L->x < 0) L->x = 0;
    if (L->y + L->ht > sh - 2) { int up = y - L->ht; L->y = up >= 0 ? up : sh - L->ht - 2; } if (L->y < 0) L->y = 0;
    make_window(0); g_root = L->w; SetWindowLongPtrW(g_root, GWLP_WNDPROC, (LONG_PTR)root_proc); place(0);
    g_menu_depth++; SetForegroundWindow(g_root); SetCapture(g_root);
    MSG msg; while (!g_done && GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    ReleaseCapture(); for (int i = g_nlv - 1; i >= 0; i--) if (g_lv[i].w) DestroyWindow(g_lv[i].w); g_nlv = 0; g_menu_depth--; return g_result;
}
