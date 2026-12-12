/* Save / apply named setting files: whole looks (.wstheme) and Wine control themes (.wsctrl).
 * Files live in D:\Games\WinTaskbarByMonty (fallback: the config folder). */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *LOOK_KEYS[] = { "os_theme", "theme", "accent", "bar_color", "skin_theme", "skin_color", "skin_title_align", "skin_icon_pos", "skin_buttons_side",
    "ctrl_preset", "ctrl_enabled", "ctrl_colors", "custom_themes", "skin_custom_themes", "icon_shape", "icon_fill_color", "pill_seed", "ui_pills",
    "start_style", "start_size", "start_theme", "glass", "glass_opacity", "round_corners", "corner_radius", "icon_shape_on", "letter_on", "pills_on",
    "glass_on", "corner_on", "tile_color_mode", "tile_colors", "icon_letter", "font", "font_size" };
static const char *CTRL_KEYS[] = { "ctrl_preset", "ctrl_enabled", "ctrl_colors" };

static void themes_dir(wchar_t *out) {
    CreateDirectoryW(L"D:\\Games", NULL); CreateDirectoryW(L"D:\\Games\\WinTaskbarByMonty", NULL);
    if (GetFileAttributesW(L"D:\\Games\\WinTaskbarByMonty") != INVALID_FILE_ATTRIBUTES) { lstrcpyW(out, L"D:\\Games\\WinTaskbarByMonty"); return; }
    CreateDirectoryW(g_config_dir, NULL); _snwprintf(out, MAX_PATH, L"%ls\\themes", g_config_dir); CreateDirectoryW(out, NULL);          /* no D: drive */
}
static void make_safe(wchar_t *s) { for (wchar_t *p = s; *p; p++) if (wcschr(L"\\/:*?\"<>|", *p)) *p = L'_'; }

static void save_keys(HWND owner, const char *const *keys, int nk, const wchar_t *ext, const wchar_t *what) {
    wchar_t name[80] = L"My theme", title[120]; _snwprintf(title, 120, L"Name of this %ls", what);
    if (!ui_input(owner, title, name, 80)) return;
    make_safe(name); if (!name[0]) return;
    JNode *o = json_new(J_OBJ);
    for (int i = 0; i < nk; i++) { JNode *v = json_get(g_cfg, keys[i]); if (v) json_put(o, keys[i], json_clone(v)); }
    char *txt = json_dump(o); json_free(o);
    wchar_t d[MAX_PATH], path[MAX_PATH]; themes_dir(d); _snwprintf(path, MAX_PATH, L"%ls\\%ls.%ls", d, name, ext);
    FILE *f = _wfopen(path, L"wb"); int ok = f && txt; if (ok) fwrite(txt, 1, strlen(txt), f); if (f) fclose(f); free(txt);
    if (!ok) log_write("ERROR: could not write %ls", path);
    wchar_t msg[MAX_PATH + 80]; _snwprintf(msg, MAX_PATH + 80, ok ? L"Saved:\n%ls" : L"Could not write:\n%ls", path); MessageBoxW(owner, msg, L"Save", MB_OKCANCEL | MB_TOPMOST);
}
static void apply_keys(HWND owner, const wchar_t *ext) {
    wchar_t d[MAX_PATH], pat[MAX_PATH]; themes_dir(d); _snwprintf(pat, MAX_PATH, L"%ls\\*.%ls", d, ext);
    static wchar_t names[40][80]; static const wchar_t *lab[40]; static int ids[40], fl[40]; int n = 0; size_t el = wcslen(ext) + 1;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (n >= 40) break; lstrcpynW(names[n], fd.cFileName, 80); size_t l = wcslen(names[n]); if (l > el) names[n][l - el] = 0; lab[n] = names[n]; ids[n] = n + 1; fl[n] = 0; n++; } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (!n) { MessageBoxW(owner, L"No saved files yet. Save one first.", L"Load", MB_OKCANCEL | MB_TOPMOST); return; }
    POINT pt; GetCursorPos(&pt); int cmd = app_popup(owner, lab, ids, fl, n, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y);
    if (cmd < 1 || cmd > n) return;
    wchar_t path[MAX_PATH]; _snwprintf(path, MAX_PATH, L"%ls\\%ls.%ls", d, names[cmd - 1], ext);
    FILE *f = _wfopen(path, L"rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 4 * 1024 * 1024) { fclose(f); return; }
    char *buf = (char *)malloc((size_t)sz + 1); if (!buf) { fclose(f); return; }
    size_t got = fread(buf, 1, (size_t)sz, f); buf[got] = 0; fclose(f);
    JNode *o = json_parse(buf); free(buf);
    if (!o || o->t != J_OBJ) { json_free(o); return; }
    for (JNode *c = o->child; c; c = c->next) if (c->key) json_put(g_cfg, c->key, json_clone(c));
    json_free(o);
}
void look_save(HWND owner) { save_keys(owner, LOOK_KEYS, (int)(sizeof LOOK_KEYS / sizeof LOOK_KEYS[0]), L"wstheme", L"theme"); }
void look_apply(HWND owner) { apply_keys(owner, L"wstheme"); }
void ctrl_save(HWND owner) { save_keys(owner, CTRL_KEYS, 3, L"wsctrl", L"Wine control theme"); }
void ctrl_load(HWND owner) { apply_keys(owner, L"wsctrl"); }
