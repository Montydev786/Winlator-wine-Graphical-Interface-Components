/* Quick settings: a grid of one-tap tiles YOU choose (Settings > Quick settings): built-in actions,
 * a switch for any on/off setting, and a shortcut to any Settings page. Grid size: Settings (columns 3-8, rows 3-6). */
#include "app.h"
#include <stdio.h>
#include <string.h>

#define CLASS_NAME L"WinShellQuick"
typedef struct { const char *id; const wchar_t *label; int glyph; } Builtin;
static const Builtin BI[] = { { "set", L"Settings", G_GEAR }, { "edit", L"Layout editor", G_PANEL }, { "desk", L"Desktop mode", G_DESK }, { "show", L"Show desktop", G_MIN }, { "win", L"Windows", G_PREVIEW },
    { "task", L"Task manager", G_SYSTEM }, { "run", L"Run", G_RUN }, { "backup", L"Backup", G_FOLDER }, { "fix", L"Fix layout", G_PANEL }, { "about", L"About", G_USER } };
#define NBI ((int)(sizeof BI / sizeof BI[0]))
int quick_builtin_count(void) { return NBI; }
const char *quick_builtin_id(int i) { return BI[i].id; }
const wchar_t *quick_builtin_label(int i) { return BI[i].label; }
static const struct { const char *key; const wchar_t *label; } SHORTN[] = { { "glass", L"Glass" }, { "ui_pills", L"Pill style" }, { "bar_autohide", L"Auto-hide" }, { "liquid_glass", L"Liquid glass" },
    { "animations", L"Animations" }, { "skin_enabled", L"Title bars" }, { "full_desktop", L"Desktop mode" }, { "round_corners", L"Round corners" } };

/* friendly text for a quick_items entry ("a:set", "t:glass", "p:Taskbar") */
void quick_item_label(const char *id, wchar_t *out, int n) {
    if (id[0] == 'a' && id[1] == ':') { for (int i = 0; i < NBI; i++) if (!strcmp(BI[i].id, id + 2)) { _snwprintf(out, n, L"Action: %ls", BI[i].label); return; } }
    else if (id[0] == 't' && id[1] == ':') { const char *lb = settings_key_label(id + 2); wchar_t w[120]; w_from_utf8_buf(lb ? lb : id + 2, w, 120); _snwprintf(out, n, L"Switch: %ls", w); return; }
    else if (id[0] == 'p' && id[1] == ':') { wchar_t w[120]; w_from_utf8_buf(id + 2, w, 120); _snwprintf(out, n, L"Settings page: %ls", w); return; }
    w_from_utf8_buf(id, out, n);
}

typedef struct { wchar_t label[80]; int glyph; char id[100]; } Tile;
static Tile g_t[64]; static int g_nt;
static HWND g_w; static int g_vis, g_hot = -1;

static void build_tiles(void) {
    g_nt = 0; JNode *a = cfg_node("quick_items");
    for (JNode *c = a ? a->child : NULL; c && g_nt < 64; c = c->next) {
        if (!c->s || !c->s[0] || c->s[1] != ':') continue; Tile *t = &g_t[g_nt]; memset(t, 0, sizeof *t); lstrcpynA(t->id, c->s, 100); int ok = 0;
        if (c->s[0] == 'a') { for (int i = 0; i < NBI; i++) if (!strcmp(BI[i].id, c->s + 2)) { lstrcpynW(t->label, BI[i].label, 80); t->glyph = BI[i].glyph; ok = 1; } }
        else if (c->s[0] == 't') { const wchar_t *sh = NULL; for (size_t k = 0; k < sizeof SHORTN / sizeof SHORTN[0]; k++) if (!strcmp(SHORTN[k].key, c->s + 2)) sh = SHORTN[k].label;
            if (sh) lstrcpynW(t->label, sh, 80); else { const char *lb = settings_key_label(c->s + 2); w_from_utf8_buf(lb ? lb : c->s + 2, t->label, 80); } t->glyph = G_SWITCH; ok = 1; }
        else if (c->s[0] == 'p') { w_from_utf8_buf(c->s + 2, t->label, 80); t->glyph = G_PANEL; ok = 1; }
        if (ok) g_nt++;
    }
}
static RECT RC(int l, int t, int r, int b) { RECT x = { l, t, r, b }; return x; }
static int qcols(void) { int c = cfg_int("quick_cols"); return c < 3 ? 3 : (c > 8 ? 8 : c); }
static int qrows(void) { int r = cfg_int("quick_rows"); return r < 3 ? 3 : (r > 6 ? 6 : r); }
static int qcount(void) { int n = qcols() * qrows(); return n < g_nt ? n : g_nt; }
static RECT cell(int i) { int w = px(98), h = px(84), gp = px(8), c = qcols(); int x = gp + (i % c) * (w + gp), y = px(44) + (i / c) * (h + gp); return RC(x, y, x + w, y + h); }
static int size_w(void) { return px(8) + qcols() * (px(98) + px(8)); }
static int size_h(void) { return px(44) + qrows() * (px(84) + px(8)) + px(4); }
static int is_on(const Tile *t) { if (t->id[0] == 't') return cfg_bool(t->id + 2); if (!strcmp(t->id, "a:desk")) return cfg_bool("full_desktop"); return 0; }

void quick_close(void) { if (!g_vis) return; g_vis = 0; ShowWindow(g_w, SW_HIDE); }
static void act(int i) {
    char id[100]; lstrcpynA(id, g_t[i].id, 100); quick_close();
    if (id[0] == 't') { cfg_set_bool(id + 2, !cfg_bool(id + 2)); app_save(); app_apply_all(); }
    else if (id[0] == 'p') settings_open_page(id + 2);
    else if (!strcmp(id, "a:set")) settings_open(-1); else if (!strcmp(id, "a:edit")) editor_open(0); else if (!strcmp(id, "a:desk")) app_toggle_desktop();
    else if (!strcmp(id, "a:show")) bar_show_desktop(); else if (!strcmp(id, "a:win")) preview_toggle(); else if (!strcmp(id, "a:task")) app_run(L"taskmgr.exe", NULL, SW_SHOWNORMAL);
    else if (!strcmp(id, "a:run")) app_run(L"cmd.exe", NULL, SW_SHOWNORMAL); else if (!strcmp(id, "a:backup")) app_backup_save(NULL); else if (!strcmp(id, "a:fix")) layout_fix(); else if (!strcmp(id, "a:about")) about_open();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); ui_target("taskbar"); Theme th = app_theme(1); g_fill(dc, rc, th.bg); if (liquid_on("quick")) g_liquid(dc, rc, px(8), cfg_int("liquid_strength"));
        SetBkMode(dc, TRANSPARENT); HGDIOBJ of = SelectObject(dc, g_font_big); g_text(dc, L"Quick settings", RC(px(14), 0, rc.right, px(42)), DT_VCENTER | DT_SINGLELINE, th.text); SelectObject(dc, g_font_small);
        for (int i = 0; i < qcount(); i++) {
            RECT c = cell(i); int on = is_on(&g_t[i]); g_fill(dc, c, on ? th.accent : c_mix(th.bg, th.text, i == g_hot ? 0.18 : 0.09)); if (i == g_hot) g_frame(dc, c, th.accent, 1);
            COLORREF fg = on ? RGB(255, 255, 255) : th.text; int s = px(28); glyph_draw(g_t[i].glyph, dc, RC((c.left + c.right) / 2 - s / 2, c.top + px(8), (c.left + c.right) / 2 + s / 2, c.top + px(8) + s), fg);
            g_text(dc, g_t[i].label, RC(c.left + 3, c.top + px(40), c.right - 3, c.bottom - 3), DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX, fg); }
        if (!g_nt) g_text(dc, L"No tiles yet: Settings > Quick settings", RC(px(14), px(50), rc.right - px(14), px(120)), DT_WORDBREAK, th.text);
        g_frame(dc, rc, th.active, 1); SelectObject(dc, of); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && g_vis && g_menu_depth == 0) quick_close(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) quick_close(); return 0;
    case WM_MOUSEMOVE: { int x = (short)LOWORD(l), y = (short)HIWORD(l), hot = -1; for (int i = 0; i < qcount(); i++) { RECT c = cell(i); if (in_rect(&c, x, y)) hot = i; } if (hot != g_hot) { g_hot = hot; InvalidateRect(h, NULL, FALSE); } return 0; }
    case WM_LBUTTONUP: { int x = (short)LOWORD(l), y = (short)HIWORD(l); for (int i = 0; i < qcount(); i++) { RECT c = cell(i); if (in_rect(&c, x, y)) { act(i); return 0; } } return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
void quick_toggle(void) {
    if (g_vis) { quick_close(); return; }
    build_tiles();
    if (!g_w) { WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(NULL); wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.lpszClassName = CLASS_NAME; RegisterClassW(&wc);
        g_w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLASS_NAME, L"WinShell Quick Settings", WS_POPUP, 0, 0, 100, 100, NULL, NULL, wc.hInstance, NULL); if (!g_w) return; }
    int W = size_w(), H = size_h(), sw, sh; screen_size(&sw, &sh); RECT b = bar_rect(); POINT pt; GetCursorPos(&pt); int x, y; const char *pos = cfg_str("position");
    if (bar_vertical()) { x = !strcmp(pos, "left") ? b.right + px(8) : b.left - W - px(8); y = pt.y - H / 2; } else { x = pt.x - W / 2; y = !strcmp(pos, "top") ? b.bottom + px(8) : b.top - H - px(8); }
    if (x + W > sw - 4) x = sw - W - 4; if (x < 4) x = 4; if (y + H > sh - 4) y = sh - H - 4; if (y < 4) y = 4;
    apply_glass(g_w, glass_on("taskbar"), cfg_int("glass_opacity")); SetWindowPos(g_w, HWND_TOPMOST, x, y, W, H, 0); g_vis = 1; ShowWindow(g_w, SW_SHOW); SetForegroundWindow(g_w); InvalidateRect(g_w, NULL, FALSE);
}
void quick_destroy(void) { if (g_w) { DestroyWindow(g_w); g_w = NULL; } }
