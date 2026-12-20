/* About / support window. Shown on the first run and then every 15 days. */
#include "app.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CLASS_NAME L"WinShellAbout"
static HWND g_w; static RECT g_btn[4];
static const wchar_t *URL_MAIN = L"https://github.com/monty786-dev/Winlator-Wine-Look-changer-Win4Wine-Android-";
static const wchar_t *URL_FILES = L"https://github.com/monty786-dev/Winlator-Files-Application";

static RECT RC(int l, int t, int r, int b) { RECT x = { l, t, r, b }; return x; }

/* the photo is embedded in WinShell.exe (resource 201) when assets\author.png existed at build time */
static int extract_author(const wchar_t *dst) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(201), RT_RCDATA); if (!r) return 0;
    HGLOBAL g = LoadResource(NULL, r); DWORD sz = SizeofResource(NULL, r); const void *p = LockResource(g); if (!p || !sz) return 0;
    CreateDirectoryW(g_config_dir, NULL); FILE *f = _wfopen(dst, L"wb"); if (!f) return 0; size_t n = fwrite(p, 1, sz, f); fclose(f); return n == sz;
}
/* assets\author.png next to the program (or next to the config) */
static int author_path(wchar_t *out) {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH); wchar_t *sl = wcsrchr(exe, L'\\'); if (sl) *sl = 0;
    const wchar_t *fmt[] = { L"%ls\\assets\\author.png", L"%ls\\author.png", L"%ls\\..\\assets\\author.png" };
    for (int i = 0; i < 3; i++) { _snwprintf(out, MAX_PATH, fmt[i], exe); if (path_exists(out)) return 1; }
    _snwprintf(out, MAX_PATH, L"%ls\\author.png", g_config_dir); if (path_exists(out)) return 1;
    return extract_author(out);                                    /* installed by setup: the photo is inside WinShell.exe */
}

static void paint(HDC dc, int W, int H) {
    Spec sp; app_spec(&sp); COLORREF acc = app_accent(), dim = c_mix(sp.text, sp.bg, 0.45), border = c_mix(sp.bg, sp.text, 0.32);
    g_fill(dc, RC(0, 0, W, H), sp.bg); g_fill(dc, RC(0, 0, W, px(6)), acc); SetBkMode(dc, TRANSPARENT); HGDIOBJ of = SelectObject(dc, g_font);
    wchar_t ap[MAX_PATH]; int has = author_path(ap), iw = 0, ih = 0, boxw = px(150), boxh = px(215), bx0 = px(24), by0 = px(56), dw = boxw, dh = boxw;
    if (has && img_dims(ap, &iw, &ih)) { double k = (double)boxw / iw < (double)boxh / ih ? (double)boxw / iw : (double)boxh / ih; dw = (int)(iw * k); dh = (int)(ih * k); }     /* the frame follows the picture's own ratio: nothing is cropped */
    RECT pr = RC(bx0 + (boxw - dw) / 2, by0, bx0 + (boxw - dw) / 2 + dw, by0 + dh); g_fill(dc, pr, c_mix(sp.bg, acc, 0.35));
    if (!(has && img_draw_rect(dc, ap, pr))) g_text(dc, L"M", pr, DT_CENTER | DT_VCENTER | DT_SINGLELINE, RGB(255, 255, 255));
    { RECT fr = pr; InflateRect(&fr, 2, 2); HPEN pen = CreatePen(PS_SOLID, 3, acc); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH)); RoundRect(dc, fr.left, fr.top, fr.right, fr.bottom, px(10), px(10)); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen); }
    int x = px(190), y = px(20), w = W - x - px(24);
    HGDIOBJ o2 = SelectObject(dc, g_font_big); g_text(dc, L"Support me on GitHub.", RC(x, y, x + w, y + px(34)), DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, acc); SelectObject(dc, o2); y += px(50);
    struct { const wchar_t *t; int bold; int gap; } L_[] = {
        { L"APPLICATION - DESKMON", 1, 2 }, { L"A DESKTOP INTERFACE FOR WINLATOR & WINE.", 0, 12 }, { L"CREATOR - MADE AND DEVELOPED BY MONTY.", 0, 20 },
        { L"DEVELOPED APPLICATION:", 1, 2 }, { L"FILES BY MONTY", 1, 2 }, { L"A FILE MANAGER APPLICATION FOR WINE & WINLATOR.", 0, 0 } };
    { RECT card = RC(x - px(14), y - px(10), W - px(18), y + px(262)); g_fill(dc, card, c_mix(sp.bg, sp.text, 0.06)); g_frame(dc, card, border, 1); g_fill(dc, RC(card.left, card.top, card.left + px(4), card.bottom), acc); }       /* the text sits on a card */
    for (int i = 0; i < 6; i++) { HGDIOBJ o3 = SelectObject(dc, L_[i].bold ? g_font_big : g_font); g_text(dc, L_[i].t, RC(x, y, x + w, y + px(26)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, sp.text); SelectObject(dc, o3); y += px(26) + px(L_[i].gap); }
    { HGDIOBJ o5 = SelectObject(dc, g_font_small); g_text(dc, L"Taskbar  -  Start panel  -  Desktop  -  Title bars  -  Quick settings  -  Wine controls  -  Themes and backups", RC(x, y + px(10), W - px(30), y + px(32)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, acc); SelectObject(dc, o5); }
    wchar_t lp[MAX_PATH], wi[300]; log_path(lp); w_from_utf8_buf(build_info(), wi, 300);
    HGDIOBJ o4 = SelectObject(dc, g_font_small); g_text(dc, wi, RC(px(190), H - px(112), W - px(24), H - px(92)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, dim);
    wchar_t ll[MAX_PATH + 20]; _snwprintf(ll, MAX_PATH + 20, L"Log file: %ls", lp); g_text(dc, ll, RC(px(190), H - px(92), W - px(24), H - px(72)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, dim); SelectObject(dc, o4);
    static const wchar_t *lab[4] = { L"Open GitHub", L"GitHub (Files app)", L"Settings", L"Close" }; int bw[4] = { px(140), px(190), px(110), px(100) }, bx = px(30), by = H - px(60), bh = px(38);
    for (int i = 0; i < 4; i++) { g_btn[i] = RC(bx, by, bx + bw[i], by + bh); g_fill(dc, g_btn[i], i >= 2 ? c_mix(sp.bg, sp.text, 0.12) : acc); g_frame(dc, g_btn[i], i >= 2 ? border : acc, 1);
        g_text(dc, lab[i], g_btn[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, i >= 2 ? sp.text : RGB(255, 255, 255)); bx += bw[i] + px(12); }
    g_frame(dc, RC(0, 0, W, H), border, 1); SelectObject(dc, of);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); HDC mem = CreateCompatibleDC(hdc); HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem, rc.right, rc.bottom); BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: { POINT pt = { (short)LOWORD(l), (short)HIWORD(l) }; ScreenToClient(h, &pt); return pt.y < px(44) ? HTCAPTION : HTCLIENT; }
    case WM_KEYDOWN: if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE); return 0;
    case WM_LBUTTONUP: { int x = (short)LOWORD(l), y = (short)HIWORD(l); for (int i = 0; i < 4; i++) if (in_rect(&g_btn[i], x, y)) { if (i == 0) app_run(URL_MAIN, NULL, SW_SHOWNORMAL); else if (i == 1) app_run(URL_FILES, NULL, SW_SHOWNORMAL); else if (i == 2) { ShowWindow(h, SW_HIDE); settings_open(-1); } else ShowWindow(h, SW_HIDE); return 0; } return 0; }
    case WM_CLOSE: ShowWindow(h, SW_HIDE); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void about_open(void) {
    if (!g_w) {
        WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(NULL); wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(100)); wc.lpszClassName = CLASS_NAME; RegisterClassW(&wc);
        int sw, sh; screen_size(&sw, &sh); int w = px(760), h = px(450); if (w > sw - 20) w = sw - 20; if (h > sh - 40) h = sh - 40;
        g_w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLASS_NAME, L"About DESKMON", WS_POPUP, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, wc.hInstance, NULL); if (!g_w) { log_write("ERROR: could not create the About window"); return; }
    }
    ShowWindow(g_w, SW_SHOW); SetForegroundWindow(g_w); InvalidateRect(g_w, NULL, FALSE);
}

/* first run, then every 15 days */
void about_check_startup(void) {
    int day = (int)(time(NULL) / 86400), last = cfg_int("about_day");
    if (last <= 0 || day - last >= 15) { about_open(); cfg_set_int("about_day", day); app_save(); log_write("About window shown (day %d, last %d)", day, last); }
}
int about_author_path(wchar_t *out) { return author_path(out); }
void about_destroy(void) { if (g_w) { DestroyWindow(g_w); g_w = NULL; } }
