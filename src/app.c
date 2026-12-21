#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ULONGLONG g_mtime;
typedef BOOL (WINAPI *ShellHook_t)(HWND);

ULONGLONG app_config_mtime(void) { return g_mtime; }
void app_save(void) { cfg_save(); g_mtime = cfg_mtime(); }

void app_toggle_desktop(void) { cfg_set_bool("full_desktop", !cfg_bool("full_desktop")); app_save(); app_apply_all(); }

/* ---- FileAngel is the default file manager: explorer.exe and folders are opened in it ---- */
static int file_ok(const wchar_t *p) { return p && p[0] && GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static int reg_fm(HKEY root, wchar_t *out, int n) {
    HKEY k; if (RegOpenKeyExW(root, L"SOFTWARE\\DeskMon", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    DWORD sz = (DWORD)n * sizeof(wchar_t), ty = 0; int ok = RegQueryValueExW(k, L"FileManager", NULL, &ty, (BYTE *)out, &sz) == ERROR_SUCCESS && ty == REG_SZ && file_ok(out); RegCloseKey(k); return ok;
}
int fm_exe(wchar_t *out, int n) {
    wchar_t t[MAX_PATH], d[MAX_PATH]; out[0] = 0;
    w_from_utf8_buf(cfg_str("fm_path"), t, MAX_PATH); if (file_ok(t)) { lstrcpynW(out, t, n); return 1; }
    if (reg_fm(HKEY_LOCAL_MACHINE, t, MAX_PATH) || reg_fm(HKEY_CURRENT_USER, t, MAX_PATH)) { lstrcpynW(out, t, n); return 1; }
    GetModuleFileNameW(NULL, d, MAX_PATH); wchar_t *sl = wcsrchr(d, L'\\'); if (sl) *sl = 0;
    const wchar_t *fmt[] = { L"%ls\\FileAngel\\FileAngel.exe", L"%ls\\FileAngel.exe", L"%ls\\..\\FileAngel\\FileAngel.exe" };
    for (int i = 0; i < 3; i++) { _snwprintf(t, MAX_PATH, fmt[i], d); if (file_ok(t)) { lstrcpynW(out, t, n); return 1; } }
    return 0;
}
int fm_wants(const wchar_t *target) {
    if (!target || !target[0] || !cfg_bool("fm_use")) return 0;
    const wchar_t *b = wcsrchr(target, L'\\'); b = b ? b + 1 : target; if (!_wcsicmp(b, L"explorer.exe") || !_wcsicmp(b, L"explorer")) return 1;
    return path_isdir(target);
}
static void unquote(const wchar_t *s, wchar_t *o, int n) { while (*s == L' ') s++; if (*s == L'"') s++; lstrcpynW(o, s, n); int l = lstrlenW(o); while (l && (o[l - 1] == L'"' || o[l - 1] == L' ')) o[--l] = 0; }
static int fm_launch(const wchar_t *target, const wchar_t *params) {
    wchar_t fm[MAX_PATH], path[MAX_PATH] = L"", arg[MAX_PATH + 16]; if (!fm_exe(fm, MAX_PATH)) return 0;
    if (path_isdir(target)) lstrcpynW(path, target, MAX_PATH);
    else if (params && params[0]) { const wchar_t *p = params; while (*p == L' ') p++;
        if (!_wcsnicmp(p, L"/e,", 3) || !_wcsnicmp(p, L"/n,", 3) || !_wcsnicmp(p, L"/root,", 6)) p += (p[1] == L'r' ? 6 : 3);
        if (!_wcsnicmp(p, L"/select,", 8)) { unquote(p + 8, path, MAX_PATH); wchar_t *sl = wcsrchr(path, L'\\'); if (sl && sl > path + 2) *sl = 0; else if (sl) sl[1] = 0; }   /* show the folder the file is in */
        else if (p[0] == L':' && p[1] == L':') lstrcpyW(path, L"::pc");                                                                                                              /* Computer */
        else unquote(p, path, MAX_PATH); }
    if (path[0]) _snwprintf(arg, MAX_PATH + 16, L"--open \"%ls\"", path); else arg[0] = 0;
    return (INT_PTR)ShellExecuteW(NULL, L"open", fm, arg, NULL, SW_SHOWNORMAL) > 32;
}
void fm_pin_migrate(void) {
    if (!cfg_bool("fm_use")) return; wchar_t fm[MAX_PATH]; if (!fm_exe(fm, MAX_PATH)) return;
    JNode *pins = cfg_node("pinned"); if (!pins || pins->t != J_ARR) return; char *u = utf8_from_w(fm); if (!u) return;
    for (JNode *c = pins->child; c; c = c->next) if (c->t == J_STR && c->s) { const char *b = strrchr(c->s, '\\'); b = b ? b + 1 : c->s; if (!_stricmp(b, "explorer.exe") || !_stricmp(b, "explorer")) { free(c->s); c->s = _strdup(u); } }
    JNode *c = pins->child, *prev = NULL; int seen = 0;                    /* FileAngel only once in the list */
    while (c) { JNode *nx = c->next; if (c->t == J_STR && c->s && !_stricmp(c->s, u) && seen++) { if (prev) prev->next = nx; else pins->child = nx; c->next = NULL; json_free(c); c = nx; continue; } prev = c; c = nx; }
    free(u);
}
void fm_open(const wchar_t *path) { if (!fm_launch(L"explorer.exe", path)) ShellExecuteW(NULL, L"open", L"explorer.exe", path, NULL, SW_SHOWNORMAL); }

void app_run(const wchar_t *target, const wchar_t *params, int show) {
    if (!target || !target[0]) return;
    if (fm_wants(target) && fm_launch(target, params)) return;
    if (!wcsncmp(target, L"winshell:", 9)) {                       /* built-in "apps" */
        const wchar_t *k = target + 9;
        if (!wcsncmp(k, L"settings", 8)) { if (k[8] == L':') { char *u = utf8_from_w(k + 9); settings_open_page(u); free(u); } else settings_open(-1); }
        else if (!wcscmp(k, L"desktop")) app_toggle_desktop(); else if (!wcscmp(k, L"layout")) editor_open(0);
        return;
    }
    if (!wcsncmp(target, L"fake:", 5)) {                           /* icon-only apps: optionally forward to a real target */
        JNode *f = fake_app(target); JNode *t = f ? json_get(f, "target") : NULL;
        if (t && t->s && t->s[0]) { wchar_t w[MAX_PATH]; w_from_utf8_buf(t->s, w, MAX_PATH); if (wcsncmp(w, L"fake:", 5) != 0) app_run(w, params, show); }
        return;
    }
    wchar_t full[MAX_PATH];
    /* resolve bare names like "notepad.exe" the same way the Python app does */
    find_exe(target, full, MAX_PATH);
    HINSTANCE r = ShellExecuteW(NULL, L"open", full, params, NULL, show ? show : SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32 && wcscmp(full, target) != 0) r = ShellExecuteW(NULL, L"open", target, params, NULL, show ? show : SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) log_write("WARN: could not start '%ls' (ShellExecute code %d)", target, (int)(INT_PTR)r);
}

/* ---- themed popup menus: owner-drawn so they follow the selected theme ---- */
typedef struct { wchar_t label[128]; int grayed, checked; } MenuItem;
static MenuItem g_mi[128]; static int g_nmi; static HBRUSH g_menu_brush;

int menu_run(HWND owner, const wchar_t **labels, const int *ids, const int *flags, int n, int x, int y);
int app_popup(HWND owner, const wchar_t **labels, const int *ids, const int *flags, int n, UINT tpm_flags, int x, int y) {
    POINT pt; GetCursorPos(&pt); int cmd = menu_run(owner, labels, ids, flags, n, x == POPUP_CUR ? pt.x : x, y == POPUP_CUR ? pt.y : y);       /* scroll bar + cascading sub-menus */
    if (!(tpm_flags & TPM_RETURNCMD) && cmd > 0) PostMessageW(owner, WM_COMMAND, (WPARAM)cmd, 0);
    return (tpm_flags & TPM_RETURNCMD) ? cmd : 0;
}

LRESULT app_menu_msg(UINT msg, WPARAM wp, LPARAM lp, int *handled) {
    *handled = 0;
    if (msg == WM_MEASUREITEM) {
        MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)lp; MenuItem *it = (MenuItem *)mi->itemData;
        if (mi->CtlType != ODT_MENU || it < g_mi || it >= g_mi + 128) return 0;
        HDC dc = GetDC(NULL); HGDIOBJ o = SelectObject(dc, g_font); SIZE sz = { 0, 0 };
        GetTextExtentPoint32W(dc, it->label, lstrlenW(it->label), &sz); SelectObject(dc, o); ReleaseDC(NULL, dc);
        mi->itemWidth = (UINT)(sz.cx + px(64)); mi->itemHeight = (UINT)px(30); *handled = 1; return TRUE;
    }
    if (msg == WM_DRAWITEM) {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)lp; MenuItem *it = (MenuItem *)d->itemData;
        if (d->CtlType != ODT_MENU || it < g_mi || it >= g_mi + 128) return 0;
        Theme th = app_theme(1); int sel = (d->itemState & ODS_SELECTED) && !it->grayed;
        g_fill(d->hDC, d->rcItem, sel ? c_mix(th.bg, th.accent, 0.38) : th.bg);
        SetBkMode(d->hDC, TRANSPARENT); HGDIOBJ o = SelectObject(d->hDC, g_font);
        RECT t = { d->rcItem.left + px(34), d->rcItem.top, d->rcItem.right - px(10), d->rcItem.bottom };
        g_text(d->hDC, it->label, t, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, it->grayed ? th.dim : th.text);
        if (it->checked) { RECT c = { d->rcItem.left + px(8), d->rcItem.top + px(7), d->rcItem.left + px(24), d->rcItem.bottom - px(7) }; glyph_draw(G_CHEVRON_D, d->hDC, c, th.accent); }
        SelectObject(d->hDC, o); *handled = 1; return TRUE;
    }
    (void)wp; return 0;
}

void apply_alpha(HWND h, int a) {
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (!(ex & WS_EX_LAYERED)) SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_LAYERED);
    if (a < 1) a = 1; if (a > 255) a = 255;
    SetLayeredWindowAttributes(h, 0, (BYTE)a, LWA_ALPHA);
}

int app_confirm(HWND owner, const wchar_t *title, const wchar_t *text) {
    g_menu_depth++;
    int r = MessageBoxW(owner, text, title, MB_OKCANCEL | MB_ICONQUESTION | MB_TOPMOST);
    g_menu_depth--;
    return r == IDOK;
}

void app_record_use(const char *path) {
    JNode *usage = cfg_node("app_usage"), *recent = cfg_node("app_recent");
    if (usage && usage->t == J_OBJ) {
        JNode *cur = json_get(usage, path);
        json_put(usage, path, json_num((cur ? cur->n : 0) + 1, 1));
    }
    if (recent && recent->t == J_ARR) {
        const char *list[11]; int n = 0; list[n++] = path;
        for (JNode *c = recent->child; c && n < 10; c = c->next) if (c->s && strcmp(c->s, path) != 0) list[n++] = c->s;
        char *copy[11]; for (int i = 0; i < n; i++) copy[i] = _strdup(list[i]);   /* list points into the node we replace */
        cfg_list_set("app_recent", (const char **)copy, n);
        for (int i = 0; i < n; i++) free(copy[i]);
    }
    app_save();
}

static void set_autostart(void) {
    static int last = -1; int want = cfg_bool("autostart"); if (want == last) return; last = want;
    HKEY k; wchar_t exe[MAX_PATH], cmd[MAX_PATH + 4];
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (cfg_bool("autostart")) {
        GetModuleFileNameW(NULL, exe, MAX_PATH); _snwprintf(cmd, MAX_PATH + 4, L"\"%ls\"", exe);
        RegSetValueExW(k, L"WinShell", 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
    } else RegDeleteValueW(k, L"WinShell");
    RegCloseKey(k);
}

void app_apply_all(void) {
    apply_fonts();
    bar_apply(); start_apply(); skin_apply(); reveal_apply(); desktop_apply(); sys_apply(); set_autostart(); settings_refresh(); if (editor_hwnd() && IsWindowVisible(editor_hwnd())) InvalidateRect(editor_hwnd(), NULL, FALSE);
}

void app_reload(void) {
    cfg_load(); g_mtime = cfg_mtime(); app_apply_all();
}

void app_restart(void) {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH);
    ShellExecuteW(NULL, L"open", exe, L"--restart", NULL, SW_SHOWNORMAL);
    PostMessageW(g_bar_hwnd, WM_CLOSE, 0, 0);
}

void app_shutdown(void) {
    ShellHook_t dereg = (ShellHook_t)GetProcAddress(GetModuleHandleW(L"user32.dll"), "DeregisterShellHookWindow");
    if (dereg && g_bar_hwnd) dereg(g_bar_hwnd);
    bar_restore_work_area();
    HWND wine = FindWindowW(L"Shell_TrayWnd", NULL);
    if (wine) ShowWindow(wine, SW_SHOW);
    skin_shutdown(); reveal_destroy(); desktop_destroy(); preview_destroy(); quick_destroy(); about_destroy(); editor_destroy(); settings_destroy(); start_destroy(); tray_close(); g_glass_clear(); icons_close();
    if (g_font) DeleteObject(g_font);
    if (g_font_big) DeleteObject(g_font_big);
    if (g_font_small) DeleteObject(g_font_small);
    PostQuitMessage(0);
}
