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

/* the photo is embedded in DeskMon.exe (resource 201) when assets\author.png existed at build time */
static int extract_author(const wchar_t *dst) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(201), RT_RCDATA); if (!r) return 0;
    HGLOBAL g = LoadResource(NULL, r); DWORD sz = SizeofResource(NULL, r); const void *p = LockResource(g); if (!p || !sz) return 0;
    CreateDirectoryW(g_config_dir, NULL); FILE *f = _wfopen(dst, L"wb"); if (!f) return 0; size_t n = fwrite(p, 1, sz, f); fclose(f); return n == sz;
}
/* assets\author.png next to the program (or next to the config) */
static int author_path(wchar_t *out) {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH); wchar_t *sl = wcsrchr(exe, L'\\'); if (sl) *sl = 0;
    const wchar_t *fmt[] = { L"%ls\\assets\\author.png", L"%ls\\assets\\Author.png", L"%ls\\author.png", L"%ls\\Author.png", L"%ls\\..\\assets\\author.png" };
    for (int i = 0; i < 5; i++) { _snwprintf(out, MAX_PATH, fmt[i], exe); if (path_exists(out)) return 1; }
    _snwprintf(out, MAX_PATH, L"%ls\\author.png", g_config_dir); if (path_exists(out)) return 1;
    return extract_author(out);                                    /* installed by setup: the photo is inside DeskMon.exe */
}

static HWND g_pic; static RECT g_picr;
/* ---- full-size picture window: click or Esc closes it (same as FileAngel) ---- */
static LRESULT CALLBACK pic_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); g_fill(dc, rc, RGB(16, 16, 20)); wchar_t ap[MAX_PATH];
        RECT box = { px(10), px(10), rc.right - px(10), rc.bottom - px(40) }; if (author_path(ap)) { int iw = 0, ih = 0; if (img_dims(ap, &iw, &ih) && iw > 0 && ih > 0) { double k = (double)(box.right - box.left) / iw; if ((double)(box.bottom - box.top) / ih < k) k = (double)(box.bottom - box.top) / ih;
            int dw = (int)(iw * k), dh = (int)(ih * k); RECT pr = { (box.left + box.right - dw) / 2, (box.top + box.bottom - dh) / 2, 0, 0 }; pr.right = pr.left + dw; pr.bottom = pr.top + dh; img_draw_rect(dc, ap, pr); } }
        SetBkMode(dc, TRANSPARENT); HGDIOBJ o = SelectObject(dc, g_font_small); g_text(dc, L"Monty - developer.   Click anywhere or press Esc to close.", RC(0, rc.bottom - px(34), rc.right, rc.bottom), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, RGB(200, 200, 205)); SelectObject(dc, o);
        g_frame(dc, rc, app_accent(), 1); EndPaint(h, &ps); return 0; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_KEYDOWN: if (m == WM_KEYDOWN && w != VK_ESCAPE && w != VK_RETURN && w != VK_SPACE) break; PostMessageW(h, WM_CLOSE, 0, 0); return 0;
    case WM_MOUSEACTIVATE: return MA_ACTIVATE;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: if (g_pic == h) g_pic = NULL; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void picture_view(void) {
    wchar_t ap[MAX_PATH]; int iw = 0, ih = 0; if (!author_path(ap) || !img_dims(ap, &iw, &ih) || iw <= 0) return;
    static int reg; if (!reg) { reg = 1; WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = pic_proc; wc.hInstance = GetModuleHandleW(NULL); wc.hCursor = LoadCursorW(NULL, IDC_HAND); wc.lpszClassName = L"WinShellAuthorPic"; RegisterClassW(&wc); }
    int sw, sh; screen_size(&sw, &sh); int aw = sw * 92 / 100, ah = sh * 92 / 100; double k = (double)(aw - px(20)) / iw; if ((double)(ah - px(50)) / ih < k) k = (double)(ah - px(50)) / ih; if (k > 1.0) k = 1.0;
    int w = (int)(iw * k) + px(20), h = (int)(ih * k) + px(50); if (w < px(320)) w = px(320); if (h < px(260)) h = px(260);
    if (g_pic && IsWindow(g_pic)) DestroyWindow(g_pic); ReleaseCapture();                       /* the About window still holds the mouse capture of the click */
    g_pic = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"WinShellAuthorPic", L"Developer", WS_POPUP | WS_VISIBLE, (sw - w) / 2, (sh - h) / 2, w, h, g_w, NULL, GetModuleHandleW(NULL), NULL);
    if (g_pic) { SetForegroundWindow(g_pic); SetFocus(g_pic); }
}

/* ---- layout like FileAngel's About: developer picture, "Support me on GitHub.", application cards with link rows, three buttons ---- */
static void card(HDC dc, const Spec *sp, COLORREF acc, COLORREF border, int x, int *y, int W, const wchar_t *head, const wchar_t *l1, const wchar_t *l2, const wchar_t *l3, const wchar_t *link) {
    int top = *y, lines = (l1 ? 1 : 0) + (l2 ? 1 : 0) + (l3 ? 1 : 0), hh = px(30) + lines * px(24) + px(30) + px(10); RECT c = RC(x, top, W - px(24), top + hh);
    g_fill(dc, c, c_mix(sp->bg, sp->text, 0.06)); g_frame(dc, c, border, 1); g_fill(dc, RC(c.left, c.top, c.left + px(4), c.bottom), acc);
    HGDIOBJ o = SelectObject(dc, g_font_big); g_text(dc, head, RC(x + px(14), top + px(4), c.right - px(8), top + px(30)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, sp->text); SelectObject(dc, o);
    int yy = top + px(32); const wchar_t *ls[3] = { l1, l2, l3 };
    for (int i = 0; i < 3; i++) if (ls[i]) { g_text(dc, ls[i], RC(x + px(14), yy, c.right - px(8), yy + px(24)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, sp->text); yy += px(24); }
    HGDIOBJ o2 = SelectObject(dc, g_font_small); g_text(dc, L"GITHUB LINK", RC(x + px(14), yy + px(2), x + px(110), yy + px(26)), DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, c_mix(sp->text, sp->bg, 0.45));
    g_text(dc, link, RC(x + px(112), yy + px(2), c.right - px(8), yy + px(26)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, acc); SelectObject(dc, o2);
    *y = top + hh + px(10);
}
static void paint(HDC dc, int W, int H) {
    Spec sp; app_spec(&sp); COLORREF acc = app_accent(), dim = c_mix(sp.text, sp.bg, 0.45), border = c_mix(sp.bg, sp.text, 0.32);
    g_fill(dc, RC(0, 0, W, H), sp.bg); g_fill(dc, RC(0, 0, W, px(6)), acc); SetBkMode(dc, TRANSPARENT); HGDIOBJ of = SelectObject(dc, g_font);
    HGDIOBJ oh = SelectObject(dc, g_font_big); g_text(dc, L"About", RC(px(24), px(12), W - px(24), px(40)), DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, sp.text); SelectObject(dc, oh);
    wchar_t ap[MAX_PATH]; int has = author_path(ap), iw = 0, ih = 0, boxw = px(120), boxh = px(120), bx0 = px(24), by0 = px(52), dw = boxw, dh = boxw;
    if (has && img_dims(ap, &iw, &ih) && iw > 0 && ih > 0) { double k = (double)boxw / iw < (double)boxh / ih ? (double)boxw / iw : (double)boxh / ih; dw = (int)(iw * k); dh = (int)(ih * k); }      /* the frame follows the picture's own ratio: nothing is cropped */
    RECT pr = RC(bx0, by0, bx0 + dw, by0 + dh); g_picr = pr; g_fill(dc, pr, c_mix(sp.bg, acc, 0.35));
    if (!(has && img_draw_rect(dc, ap, pr))) g_text(dc, L"M", pr, DT_CENTER | DT_VCENTER | DT_SINGLELINE, RGB(255, 255, 255));
    { RECT fr = pr; InflateRect(&fr, 2, 2); HPEN pen = CreatePen(PS_SOLID, 3, acc); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH)); RoundRect(dc, fr.left, fr.top, fr.right, fr.bottom, px(10), px(10)); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen); }
    HGDIOBJ o4 = SelectObject(dc, g_font_small); g_text(dc, L"Developer - click to enlarge", RC(bx0 - 4, pr.bottom + px(8), bx0 + px(170), pr.bottom + px(28)), DT_SINGLELINE | DT_NOPREFIX, dim); SelectObject(dc, o4);
    int x = px(170), y = px(48);
    HGDIOBJ o2 = SelectObject(dc, g_font_big); g_text(dc, L"Support me on GitHub.", RC(x, y, W - px(24), y + px(34)), DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, acc); SelectObject(dc, o2); y += px(44);
    card(dc, &sp, acc, border, x, &y, W, L"APPLICATION - DESKMON", L"A DESKTOP INTERFACE FOR WINLATOR & WINE.", L"CREATOR - MADE AND DEVELOPED BY MONTY.", NULL, URL_MAIN);
    card(dc, &sp, acc, border, x, &y, W, L"DEVELOPED APPLICATION: FILEANGEL BY MONTY", L"A FILE MANAGER APPLICATION FOR WINE & WINLATOR.", L"THE DEFAULT FILE MANAGER OF DESKMON.", NULL, URL_FILES);
    { HGDIOBJ o5 = SelectObject(dc, g_font_small); g_text(dc, L"Taskbar  -  Start panel  -  Desktop  -  Title bars  -  Quick settings  -  Wine controls  -  Themes and backups", RC(x, y, W - px(24), y + px(22)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, acc);
      wchar_t lp[MAX_PATH], wi[300]; log_path(lp); w_from_utf8_buf(build_info(), wi, 300); g_text(dc, wi, RC(x, y + px(24), W - px(24), y + px(44)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, dim);
      wchar_t ll[MAX_PATH + 20]; _snwprintf(ll, MAX_PATH + 20, L"Log file: %ls", lp); g_text(dc, ll, RC(x, y + px(44), W - px(24), y + px(64)), DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, dim); SelectObject(dc, o5); }
    static const wchar_t *lab[4] = { L"\x2B50 Support DeskMon on GitHub", L"FileAngel on GitHub", L"Settings", L"Close" }; int bw[4] = { px(230), px(170), px(110), px(100) }, bx = px(24), by = H - px(56), bh = px(38);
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
    case WM_LBUTTONUP: { int x = (short)LOWORD(l), y = (short)HIWORD(l); if (in_rect(&g_picr, x, y)) { picture_view(); return 0; }
        for (int i = 0; i < 4; i++) if (in_rect(&g_btn[i], x, y)) { if (i == 0) app_run(URL_MAIN, NULL, SW_SHOWNORMAL); else if (i == 1) app_run(URL_FILES, NULL, SW_SHOWNORMAL); else if (i == 2) { ShowWindow(h, SW_HIDE); settings_open(-1); } else ShowWindow(h, SW_HIDE); return 0; } return 0; }
    case WM_CLOSE: ShowWindow(h, SW_HIDE); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void about_open(void) {
    if (!g_w) {
        WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(NULL); wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(100)); wc.lpszClassName = CLASS_NAME; RegisterClassW(&wc);
        int sw, sh; screen_size(&sw, &sh); int w = px(720), h = px(560); if (w > sw - 20) w = sw - 20; if (h > sh - 40) h = sh - 40;
        g_w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLASS_NAME, L"About DeskMon", WS_POPUP, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, wc.hInstance, NULL); if (!g_w) { log_write("ERROR: could not create the About window"); return; }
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
