#include "app.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <wctype.h>
#define towupper_ towupper

HFONT g_font, g_font_big, g_font_small;

static HFONT make_font(const wchar_t *name, int size, int weight) {
    return CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0, 1, 0, 0, 5, 0, name);
}

void apply_fonts(void) {
    if (g_font) DeleteObject(g_font);
    if (g_font_big) DeleteObject(g_font_big);
    if (g_font_small) DeleteObject(g_font_small);
    wchar_t name[64]; w_from_utf8_buf(cfg_str("font"), name, 64);
    if (!name[0]) lstrcpyW(name, L"Segoe UI");
    int size = px(cfg_int("font_size"));
    int wt = cfg_int("text_weight"); if (wt < 300) wt = 300; if (wt > 900) wt = 900;         /* Settings > Text colour and boldness */
    g_font = make_font(name, size, wt);
    g_font_big = make_font(name, size + 2, wt + 200 > 900 ? 900 : wt + 200);
    g_font_small = make_font(name, size - 1 < 9 ? 9 : size - 1, wt);
}

int in_rect(const RECT *r, int x, int y) { return x >= r->left && x < r->right && y >= r->top && y < r->bottom; }

void g_fill(HDC dc, RECT r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b);
}
void g_frame(HDC dc, RECT r, COLORREF c, int t) {
    RECT a = { r.left, r.top, r.right, r.top + t }; g_fill(dc, a, c);
    RECT b = { r.left, r.bottom - t, r.right, r.bottom }; g_fill(dc, b, c);
    RECT l = { r.left, r.top, r.left + t, r.bottom }; g_fill(dc, l, c);
    RECT rr = { r.right - t, r.top, r.right, r.bottom }; g_fill(dc, rr, c);
}
void g_alpha(HDC dc, RECT r, COLORREF c, int alpha) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    HDC mem = CreateCompatibleDC(dc); HBITMAP bmp = CreateCompatibleBitmap(dc, 1, 1);
    HGDIOBJ old = SelectObject(mem, bmp); SetPixel(mem, 0, 0, c);
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE)(alpha & 255), 0 };
    AlphaBlend(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, mem, 0, 0, 1, 1, bf);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
}
void g_vgrad(HDC dc, RECT r, COLORREF c1, COLORREF c2, int step) {
    int h = r.bottom - r.top; if (h <= 0) return;
    if (step < 1) step = 1;
    for (int y = r.top; y < r.bottom; y += step) {
        double f = (double)(y - r.top) / (double)(h - 1 > 1 ? h - 1 : 1); if (f > 1) f = 1;
        RECT s = { r.left, y, r.right, y + step > r.bottom ? r.bottom : y + step };
        g_fill(dc, s, c_mix(c1, c2, f));
    }
}
void g_text(HDC dc, const wchar_t *s, RECT r, UINT flags, COLORREF c) {
    SetTextColor(dc, c); DrawTextW(dc, s, -1, &r, flags);
}

/* Rounded + translucent windows. Winlator / Wine paint the part of a window that lies outside a SetWindowRgn region solid black,
 * so the shape is made with per-pixel alpha instead: the window is drawn into a 32-bit DIB, the corner pixels get alpha 0 (smooth
 * edge), everything else gets the glass opacity, and UpdateLayeredWindow shows it. */
int g_round_alpha_on(void) { return strcmp(cfg_str("round_method"), "region") != 0; }
HBITMAP g_dib(HDC dc, int w, int h, void **bits) {
    BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    return CreateDIBSection(dc, &bi, DIB_RGB_COLORS, bits, NULL, 0);
}
void g_present_alpha(HWND hwnd, HDC mem, void *bits, int w, int h, int ew, int opacity) {
    DWORD *px = (DWORD *)bits; int r = ew / 2; if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2; if (r < 0) r = 0; if (opacity > 255) opacity = 255; if (opacity < 1) opacity = 1;
    for (int y = 0; y < h; y++) {
        int cy = y < r ? r : (y >= h - r ? h - 1 - r : -1);
        for (int x = 0; x < w; x++) {
            int a = opacity, cx = x < r ? r : (x >= w - r ? w - 1 - r : -1);
            if (cx >= 0 && cy >= 0) { double dx = x - cx, dy = y - cy, cov = r - sqrt(dx * dx + dy * dy) + 0.5; if (cov <= 0) a = 0; else if (cov < 1) a = (int)(a * cov); }
            DWORD c = px[(size_t)y * w + x];
            if (a >= 255) px[(size_t)y * w + x] = c | 0xFF000000u;
            else if (a <= 0) px[(size_t)y * w + x] = 0;
            else { DWORD rr = ((c >> 16) & 255) * (DWORD)a / 255, gg = ((c >> 8) & 255) * (DWORD)a / 255, bb = (c & 255) * (DWORD)a / 255; px[(size_t)y * w + x] = ((DWORD)a << 24) | (rr << 16) | (gg << 8) | bb; }   /* premultiplied */
        }
    }
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE); if (!(ex & WS_EX_LAYERED)) SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
    HDC scr = GetDC(NULL); POINT p0 = { 0, 0 }; SIZE sz = { w, h }; BLENDFUNCTION bf; bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = 255; bf.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd, scr, NULL, &sz, mem, &p0, 0, &bf, ULW_ALPHA); ReleaseDC(NULL, scr);
}
void apply_glass(HWND h, int on, int pct) {
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (on) {
        SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        if (pct < 30) pct = 30; if (pct > 100) pct = 100;
        SetLayeredWindowAttributes(h, 0, (BYTE)(255 * pct / 100), LWA_ALPHA);
    } else if (ex & WS_EX_LAYERED) {
        SetWindowLongPtrW(h, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_LAYERED);
    }
}

/* ------------------------------------------------- cached glass backdrop */
typedef struct {
    HBITMAP bmp; int w, h, dark, gloss; COLORREF base; char theme[16];
int blur, ox, oy; } GlassEnt;
static GlassEnt g_cache[2];

static void render_glass(HDC mem, int w, int h, COLORREF base, int slot) {
    int dark = app_is_dark();
    int gloss = cfg_int("glass_gloss"); if (gloss < 0) gloss = 0; if (gloss > 100) gloss = 100;
    const char *theme = cfg_str("glass_theme");
    RECT all = { 0, 0, w, h };
    g_vgrad(mem, all, c_mix(base, RGB(255, 255, 255), dark ? 0.12 : 0.0), base, h / 40 > 1 ? h / 40 : 1);
    int sheen = h / 2 > 2 ? h / 2 : 2, steps = sheen < 22 ? sheen : 22;
    int base_alpha = (dark ? 50 : 75) * gloss / 100;
    for (int i = 0; i < steps; i++) {
        int y0 = sheen * i / steps, y1 = sheen * (i + 1) / steps;
        int alpha = (int)(base_alpha * (1.0 - (double)i / steps));
        RECT r = { 0, y0, w, y1 > y0 ? y1 : y0 + 1 };
        g_alpha(mem, r, RGB(255, 255, 255), alpha);
    }
    int hair = dark ? 105 : 170;
    if (!strcmp(theme, "macos")) {
        RECT r = { 0, 0, w, h / 24 > 2 ? h / 24 : 2 }; g_alpha(mem, r, RGB(255, 255, 255), hair / 2);
    } else if (!strcmp(theme, "arch")) {
        RECT r = { 0, 0, w, h / 40 > 2 ? h / 40 : 2 }; g_alpha(mem, r, RGB(255, 255, 255), hair / 2);
        RECT b = { 0, h - 1, w, h }; g_alpha(mem, b, RGB(0, 0, 0), 90);
    } else {
        RECT t = { 0, 0, w, 1 }; g_alpha(mem, t, RGB(255, 255, 255), hair);
        RECT b = { 0, h - 1, w, h }; g_alpha(mem, b, RGB(0, 0, 0), 70);
    }
    if (slot == 1) {
        RECT l = { 0, 0, 1, h }; g_alpha(mem, l, RGB(255, 255, 255), 60);
        RECT r = { w - 1, 0, w, h }; g_alpha(mem, r, RGB(255, 255, 255), 60);
    }
}

/* ---- blur: a soft copy of the wallpaper behind the window is mixed into the glass; the slider sets how soft ---- */
static int g_gx, g_gy; void g_glass_pos(int x, int y) { g_gx = x; g_gy = y; }
static HBITMAP g_wp; static int g_wpw, g_wph; static wchar_t g_wppath[MAX_PATH];
static HBITMAP wall(int sw, int sh) {
    wchar_t p[MAX_PATH] = L""; if (cfg_str("wallpaper")[0]) w_from_utf8_buf(cfg_str("wallpaper"), p, MAX_PATH); else SystemParametersInfoW(0x0073, MAX_PATH, p, 0);        /* SPI_GETDESKWALLPAPER */
    if (!p[0]) return NULL; if (g_wp && g_wpw == sw && g_wph == sh && !wcscmp(p, g_wppath)) return g_wp;
    if (g_wp) { DeleteObject(g_wp); g_wp = NULL; } HDC s = GetDC(NULL), m = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, sw, sh); HGDIOBJ o = SelectObject(m, b);
    int ok = img_fill(m, p, sw, sh, "fill"); SelectObject(m, o); DeleteDC(m); ReleaseDC(NULL, s); if (!ok) { DeleteObject(b); return NULL; }
    g_wp = b; g_wpw = sw; g_wph = sh; lstrcpynW(g_wppath, p, MAX_PATH); return g_wp;
}
static void frost(HDC mem, int w, int h, int amt) {
    int sw, sh; screen_size(&sw, &sh); HBITMAP wp = wall(sw, sh); if (!wp || w < 8 || h < 8) return;
    HDC s = GetDC(NULL), wd = CreateCompatibleDC(s), t1 = CreateCompatibleDC(s), t2 = CreateCompatibleDC(s), tf = CreateCompatibleDC(s);
    int f1 = 2 + amt / 12, f2 = 2 + amt / 8; int w1 = w / f1 > 4 ? w / f1 : 4, h1 = h / f1 > 4 ? h / f1 : 4, w2 = w1 / f2 > 3 ? w1 / f2 : 3, h2 = h1 / f2 > 3 ? h1 / f2 : 3;
    HBITMAP b1 = CreateCompatibleBitmap(s, w1, h1), b2 = CreateCompatibleBitmap(s, w2, h2), bf_ = CreateCompatibleBitmap(s, w, h);
    HGDIOBJ o0 = SelectObject(wd, wp), o1 = SelectObject(t1, b1), o2 = SelectObject(t2, b2), o3 = SelectObject(tf, bf_);
    SetStretchBltMode(t1, HALFTONE); SetStretchBltMode(t2, HALFTONE); SetStretchBltMode(tf, HALFTONE);
    StretchBlt(t1, 0, 0, w1, h1, wd, g_gx, g_gy, w, h, SRCCOPY);               /* what is behind the window, shrunk */
    StretchBlt(t2, 0, 0, w2, h2, t1, 0, 0, w1, h1, SRCCOPY);                   /* shrunk again ... */
    StretchBlt(t1, 0, 0, w1, h1, t2, 0, 0, w2, h2, SRCCOPY);                   /* ... and back up: soft */
    StretchBlt(tf, 0, 0, w, h, t1, 0, 0, w1, h1, SRCCOPY);
    BLENDFUNCTION bf; bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = (BYTE)(255 * (25 + amt * 55 / 100) / 100); bf.AlphaFormat = 0; AlphaBlend(mem, 0, 0, w, h, tf, 0, 0, w, h, bf);
    SelectObject(wd, o0); SelectObject(t1, o1); SelectObject(t2, o2); SelectObject(tf, o3); DeleteObject(b1); DeleteObject(b2); DeleteObject(bf_); DeleteDC(wd); DeleteDC(t1); DeleteDC(t2); DeleteDC(tf); ReleaseDC(NULL, s);
}

/* ---- 3D liquid glass: curved top gloss, light bending at the bottom, specular line, bevelled rim ---- */
static void vfade(HDC dc, RECT r, COLORREF c, int a0, int a1) {
    int h = r.bottom - r.top; if (h < 2) return; int n = h < 24 ? h / 2 : 12; if (n < 1) n = 1;
    for (int i = 0; i < n; i++) { RECT s = { r.left, r.top + h * i / n, r.right, r.top + h * (i + 1) / n }; if (s.bottom > s.top) g_alpha(dc, s, c, a0 + (a1 - a0) * i / (n > 1 ? n - 1 : 1)); }
}
void g_liquid(HDC dc, RECT r, int radius, int strength) {
    int w = r.right - r.left, h = r.bottom - r.top; if (w < 8 || h < 8 || strength <= 0) return; int k = strength > 100 ? 100 : strength;
    HRGN rgn = radius > 0 ? CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, radius * 2, radius * 2) : CreateRectRgn(r.left, r.top, r.right + 1, r.bottom + 1);
    int sv = SaveDC(dc); ExtSelectClipRgn(dc, rgn, RGN_AND);
    RECT top = { r.left, r.top, r.right, r.top + h * 52 / 100 }, low = { r.left, r.bottom - h * 38 / 100, r.right, r.bottom };
    vfade(dc, top, RGB(255, 255, 255), 70 * k / 100, 6 * k / 100);                                  /* gloss */
    vfade(dc, low, RGB(190, 225, 255), 4 * k / 100, 44 * k / 100);                                  /* light bending */
    { RECT sp = { r.left + w / 10, r.top + 1, r.right - w / 10, r.top + 2 }; g_alpha(dc, sp, RGB(255, 255, 255), 130 * k / 100); }        /* specular line */
    { RECT e1 = { r.left, r.top, r.right, r.top + 1 }, e2 = { r.left, r.top, r.left + 1, r.bottom }, e3 = { r.left, r.bottom - 1, r.right, r.bottom }, e4 = { r.right - 1, r.top, r.right, r.bottom };
      g_alpha(dc, e1, RGB(255, 255, 255), 110 * k / 100); g_alpha(dc, e2, RGB(255, 255, 255), 60 * k / 100); g_alpha(dc, e3, RGB(0, 0, 0), 90 * k / 100); g_alpha(dc, e4, RGB(0, 0, 0), 40 * k / 100); }
    RestoreDC(dc, sv); DeleteObject(rgn);
}

void g_glass_blit(HDC dc, int slot, int w, int h, COLORREF base) {
    if (w < 1) w = 1; if (h < 1) h = 1;
    GlassEnt *e = &g_cache[slot];
    int dark = app_is_dark(), gloss = cfg_int("glass_gloss"), blur = cfg_int("glass_blur_amt");
    if (!e->bmp || e->w != w || e->h != h || e->dark != dark || e->gloss != gloss ||
        e->base != base || e->blur != blur || (blur > 0 && (e->ox != g_gx || e->oy != g_gy)) || strncmp(e->theme, cfg_str("glass_theme"), 15) != 0) {
        if (e->bmp) DeleteObject(e->bmp);
        HDC screen = GetDC(NULL); HDC mem = CreateCompatibleDC(screen);
        e->bmp = CreateCompatibleBitmap(screen, w, h);
        HGDIOBJ old = SelectObject(mem, e->bmp);
        render_glass(mem, w, h, base, slot);
        if (blur > 0) frost(mem, w, h, blur);
        SelectObject(mem, old); DeleteDC(mem); ReleaseDC(NULL, screen);
        e->w = w; e->h = h; e->dark = dark; e->gloss = gloss; e->base = base; e->blur = blur; e->ox = g_gx; e->oy = g_gy;
        lstrcpynA(e->theme, cfg_str("glass_theme"), 16);
    }
    HDC src = CreateCompatibleDC(dc); HGDIOBJ old = SelectObject(src, e->bmp);
    BitBlt(dc, 0, 0, w, h, src, 0, 0, SRCCOPY);
    SelectObject(src, old); DeleteDC(src);
}

void g_glass_clear(void) {
    for (int i = 0; i < 2; i++) { if (g_cache[i].bmp) DeleteObject(g_cache[i].bmp); memset(&g_cache[i], 0, sizeof g_cache[i]); }
}

/* Draw an icon at reduced opacity: blend (background + icon) over the background. */
void g_icon_a(HDC dc, HICON ic, int x, int y, int size, int alpha_pct) {
    if (!ic) return;
    if (alpha_pct >= 100) { DrawIconEx(dc, x, y, ic, size, size, 0, NULL, DI_NORMAL); return; }
    if (alpha_pct <= 0) return;
    HDC mem = CreateCompatibleDC(dc); HBITMAP bmp = CreateCompatibleBitmap(dc, size, size); HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, size, size, dc, x, y, SRCCOPY); DrawIconEx(mem, 0, 0, ic, size, size, 0, NULL, DI_NORMAL);
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE)(255 * alpha_pct / 100), 0 };
    AlphaBlend(dc, x, y, size, size, mem, 0, 0, size, size, bf);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
}
COLORREF g_mixa(COLORREF bg, COLORREF fg, int alpha_pct) { if (alpha_pct >= 100) return fg; if (alpha_pct < 0) alpha_pct = 0; return c_mix(bg, fg, alpha_pct / 100.0); }

/* ---- no-icon apps: first letter on a colour-filled shape ---- */
int icon_is_generic(HICON ic) { return !ic || ic == LoadIconW(NULL, IDI_APPLICATION); }
static unsigned hash_w(const wchar_t *s) { unsigned h = 5381; for (; s && *s; s++) h = h * 33 + (unsigned)(*s | 0x20); return h; }
static COLORREF palette_col(unsigned h) {
    static const COLORREF P[] = { RGB(0,120,215), RGB(16,137,62), RGB(218,59,1), RGB(142,100,216), RGB(0,153,188), RGB(194,57,179), RGB(209,52,56), RGB(255,140,0), RGB(0,178,148), RGB(104,118,138), RGB(116,77,169), RGB(231,72,86) };
    return P[h % (sizeof P / sizeof P[0])];
}
void g_badge(HDC dc, const wchar_t *name, RECT r, COLORREF fill) {
    const char *shape = cfg_str("icon_shape"); int w = r.right - r.left, h = r.bottom - r.top; COLORREF f = fill;
    HBRUSH b = CreateSolidBrush(f); HPEN p = CreatePen(PS_SOLID, 1, f); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    if (!strcmp(shape, "square") || !strcmp(shape, "rect")) Rectangle(dc, r.left, r.top, r.right, r.bottom);
    else if (!strcmp(shape, "rounded")) RoundRect(dc, r.left, r.top, r.right, r.bottom, w / 4, h / 4);
    else Ellipse(dc, r.left, r.top, r.right, r.bottom);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
    wchar_t ch[2] = { name && name[0] ? (wchar_t)towupper_(name[0]) : L'?', 0 }; HFONT fnt = CreateFontW(-(h * 55 / 100), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, L"Segoe UI"); HGDIOBJ o = SelectObject(dc, fnt); int bk = SetBkMode(dc, TRANSPARENT);
    g_text(dc, ch, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE, c_luminance(f) > 150 ? RGB(20, 20, 20) : RGB(255, 255, 255)); SetBkMode(dc, bk); SelectObject(dc, o); DeleteObject(fnt);
}
void g_icon_name(HDC dc, HICON ic, const wchar_t *name, int x, int y, int size, int alpha_pct) {
    if (letter_active() && icon_is_generic(ic) && name && name[0]) {
        COLORREF f = cfg_str("icon_fill_color")[0] ? c_hex(cfg_str("icon_fill_color"), RGB(0, 120, 215)) : palette_col(hash_w(name) + (unsigned)cfg_int("letter_seed") * 11u);
        RECT r = { x, y, x + size, y + size }; if (alpha_pct >= 100) g_badge(dc, name, r, f); else { HDC mem = CreateCompatibleDC(dc); HBITMAP bmp = CreateCompatibleBitmap(dc, size, size); HGDIOBJ old = SelectObject(mem, bmp); BitBlt(mem, 0, 0, size, size, dc, x, y, SRCCOPY);
            RECT z = { 0, 0, size, size }; g_badge(mem, name, z, f); BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE)(255 * alpha_pct / 100), 0 }; AlphaBlend(dc, x, y, size, size, mem, 0, 0, size, size, bf); SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); }
        return;
    }
    g_icon_a(dc, ic, x, y, size, alpha_pct);
}
/* ---- "pill" UI style: every control becomes a colour-filled shape sized to its text ---- */
COLORREF pill_color(const wchar_t *text) { return palette_col(hash_w(text) + (unsigned)cfg_int("pill_seed") * 7u); }
RECT g_pill(HDC dc, RECT slot, const wchar_t *text, int align, int active) {
    SIZE sz = { 0, 0 }; GetTextExtentPoint32W(dc, text, lstrlenW(text), &sz); int h = slot.bottom - slot.top; int w = sz.cx + h; if (w > slot.right - slot.left) w = slot.right - slot.left;
    int x = align == 0 ? slot.left : (align == 2 ? slot.right - w : (slot.left + slot.right - w) / 2); RECT r = { x, slot.top, x + w, slot.bottom };
    COLORREF f = pill_color(text); if (active) f = c_shade(f, 1.2);
    HBRUSH b = CreateSolidBrush(f); HPEN p = CreatePen(PS_SOLID, 1, f); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p); RoundRect(dc, r.left, r.top, r.right, r.bottom, h, h); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
    g_text(dc, text, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, c_luminance(f) > 150 ? RGB(20, 20, 20) : RGB(255, 255, 255)); return r;
}

/* ---- custom text elements: texts.<id>.{text,font,size,bold,color}; ids tx1..tx3 (taskbar), stx1..stx2 (Start) ---- */
typedef struct { char sig[320]; HFONT f; int w; wchar_t text[160]; } TxC;
static TxC g_tx[5];
static JNode *tx_node(const char *id) { JNode *o = cfg_node("texts"); return o ? json_get(o, id) : NULL; }
static const char *tx_s(const char *id, const char *k) { JNode *n = tx_node(id), *v = n ? json_get(n, k) : NULL; return v && v->t == J_STR && v->s ? v->s : ""; }
static int tx_n(const char *id, const char *k, int d) { JNode *n = tx_node(id), *v = n ? json_get(n, k) : NULL; return v && v->t == J_NUM ? (int)v->n : (v && v->t == J_STR && v->s && v->s[0] ? atoi(v->s) : d); }
static TxC *tx_get(const char *id) {
    int i = !strcmp(id, "tx1") ? 0 : !strcmp(id, "tx2") ? 1 : !strcmp(id, "tx3") ? 2 : !strcmp(id, "stx1") ? 3 : 4; TxC *t = &g_tx[i]; char sig[320];
    int size = tx_n(id, "size", 0); if (size <= 0) size = cfg_int("font_size"); snprintf(sig, sizeof sig, "%s|%s|%d|%s|%d", tx_s(id, "text"), tx_s(id, "font"), size, tx_s(id, "bold"), px(size));
    if (strcmp(sig, t->sig) != 0) {
        lstrcpynA(t->sig, sig, 320); if (t->f) DeleteObject(t->f); wchar_t fn[64]; w_from_utf8_buf(tx_s(id, "font")[0] ? tx_s(id, "font") : cfg_str("font"), fn, 64); if (!fn[0]) lstrcpyW(fn, L"Segoe UI");
        t->f = CreateFontW(-px(size), 0, 0, 0, !strcmp(tx_s(id, "bold"), "bold") ? 700 : 400, 0, 0, 0, 1, 0, 0, 5, 0, fn); w_from_utf8_buf(tx_s(id, "text"), t->text, 160);
        HDC dc = GetDC(NULL); HGDIOBJ o = SelectObject(dc, t->f); SIZE sz = { 0, 0 }; GetTextExtentPoint32W(dc, t->text, lstrlenW(t->text), &sz); t->w = sz.cx + px(16); SelectObject(dc, o); ReleaseDC(NULL, dc);
    }
    return t;
}
const wchar_t *g_text_str(const char *id) { return tx_get(id)->text; }
HFONT g_text_font(const char *id) { return tx_get(id)->f; }
int g_text_w(const char *id) { TxC *t = tx_get(id); return t->text[0] ? t->w : 0; }
COLORREF g_text_color(const char *id, COLORREF def) { return c_hex(tx_s(id, "color"), def); }
