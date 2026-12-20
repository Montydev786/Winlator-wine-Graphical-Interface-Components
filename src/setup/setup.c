/* WinShell Setup - installs WinShell like a normal Windows program (also inside Winlator / Wine).
 * The WinShell exe is embedded as resource 200. Run with /uninstall (or as Uninstall.exe) to remove it again.
 *   - installs to Program Files\WinShell (you can change the folder)
 *   - Programs-list shortcut (Start menu), Wine desktop shortcut, shortcut inside the install folder
 *   - optional: replace Winlator's C:\windows\wfm.exe (the original is kept as wfm_original.exe and restored on uninstall)
 *   - adds an entry to "Programs and Features" (registry Uninstall key) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define RES_PAYLOAD 200
#define UNKEY L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WinShell"

static HWND g_w, g_edit; static HFONT g_f, g_fb, g_fh; static HBRUSH g_eb; static HINSTANCE g_hi;
static int g_dpi = 96, g_page, g_uninst, g_ok = 1, g_step, g_nsteps;
static int g_opt[4] = { 1, 1, 0, 1 };                /* programs list, desktop shortcut, replace wfm.exe, start afterwards */
static RECT g_chk[4], g_btn[3]; static wchar_t g_dir[MAX_PATH], g_rep[1600], g_exe[MAX_PATH], g_un[MAX_PATH];
static const COLORREF BG = RGB(255, 255, 255), BAR = RGB(240, 240, 240), LINE = RGB(200, 200, 200), TXT = RGB(30, 30, 30), DIM = RGB(105, 105, 105), ACC = RGB(0, 120, 215), SIDE = RGB(0, 84, 153);
static const wchar_t *OPT_TXT[4] = { L"Add a shortcut to the Programs list (Start menu)", L"Add a Wine desktop shortcut", L"Replace Winlator's C:\\windows\\wfm.exe with WinShell (the original is kept as wfm_original.exe)", L"Start WinShell when setup finishes" };

static int S(int v) { return v * g_dpi / 96; }
static RECT RC(int l, int t, int r, int b) { RECT x = { l, t, r, b }; return x; }
static void fill(HDC dc, RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
static void text(HDC dc, const wchar_t *t, RECT r, UINT fl, COLORREF c, HFONT f) { HGDIOBJ o = SelectObject(dc, f); SetTextColor(dc, c); DrawTextW(dc, t, -1, &r, fl | DT_NOPREFIX); SelectObject(dc, o); }
static void add(const wchar_t *s) { size_t l = wcslen(g_rep); if (l + wcslen(s) + 3 < 1600) { wcscat(g_rep, s); wcscat(g_rep, L"\n"); } }
static int exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void env_dir(const wchar_t *name, const wchar_t *fallback, wchar_t *out) { DWORD n = GetEnvironmentVariableW(name, out, MAX_PATH); if (!n || n >= MAX_PATH) lstrcpynW(out, fallback, MAX_PATH); }
static int mk_dirs(const wchar_t *dir) {
    wchar_t t[MAX_PATH]; lstrcpynW(t, dir, MAX_PATH); for (wchar_t *p = t + 3; *p; p++) if (*p == L'\\') { *p = 0; CreateDirectoryW(t, NULL); *p = L'\\'; }
    CreateDirectoryW(t, NULL); return exists(dir);
}
static void put32(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
/* minimal .lnk (header + LinkInfo with a local path): read by Windows and Wine */
static int write_lnk(const wchar_t *lnk, const wchar_t *target) {
    char t[MAX_PATH * 2]; WideCharToMultiByte(CP_ACP, 0, target, -1, t, (int)sizeof t, NULL, NULL); size_t tl = strlen(t);
    size_t li = 0x2D + tl + 1 + 1; unsigned char *b = (unsigned char *)calloc(76 + li + 4, 1); if (!b) return 0;
    put32(b, 0x4C); static const unsigned char clsid[16] = { 0x01, 0x14, 0x02, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }; memcpy(b + 4, clsid, 16);
    put32(b + 0x14, 0x80002); put32(b + 0x18, 0x20); put32(b + 0x3C, 1);
    unsigned char *l = b + 76; put32(l, (unsigned)li); put32(l + 4, 0x1C); put32(l + 8, 1); put32(l + 12, 0x1C); put32(l + 16, 0x2D); put32(l + 24, (unsigned)(0x2D + tl + 1));
    put32(l + 0x1C, 0x11); put32(l + 0x20, 3); put32(l + 0x28, 0x10); memcpy(l + 0x2D, t, tl + 1);
    FILE *f = _wfopen(lnk, L"wb"); if (!f) { free(b); return 0; } fwrite(b, 1, 76 + li + 4, f); fclose(f); free(b); return 1;
}
static void self_dir(wchar_t *out) { GetModuleFileNameW(NULL, out, MAX_PATH); wchar_t *sl = wcsrchr(out, L'\\'); if (sl) *sl = 0; }
static void kill_running(void) { ShellExecuteW(NULL, L"open", L"taskkill.exe", L"/f /im WinShell.exe", NULL, SW_HIDE); Sleep(700); }

static int write_payload(const wchar_t *dst) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(RES_PAYLOAD), RT_RCDATA);
    if (r) { HGLOBAL g = LoadResource(NULL, r); DWORD sz = SizeofResource(NULL, r); const void *p = LockResource(g); FILE *f = p ? _wfopen(dst, L"wb") : NULL; if (!f) return 0; size_t w = fwrite(p, 1, sz, f); fclose(f); return w == sz; }
    wchar_t d[MAX_PATH], src[MAX_PATH]; self_dir(d); _snwprintf(src, MAX_PATH, L"%ls\\WinShell.exe", d); return CopyFileW(src, dst, FALSE);          /* no embedded copy: WinShell.exe next to the setup */
}
static void copy_assets(const wchar_t *dir) {
    wchar_t self[MAX_PATH], pat[MAX_PATH], dst[MAX_PATH]; self_dir(self); _snwprintf(pat, MAX_PATH, L"%ls\\assets\\*", self);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd); if (h == INVALID_HANDLE_VALUE) return; _snwprintf(dst, MAX_PATH, L"%ls\\assets", dir); mk_dirs(dst);
    do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; wchar_t a[MAX_PATH], b[MAX_PATH]; _snwprintf(a, MAX_PATH, L"%ls\\assets\\%ls", self, fd.cFileName); _snwprintf(b, MAX_PATH, L"%ls\\%ls", dst, fd.cFileName); CopyFileW(a, b, FALSE); } while (FindNextFileW(h, &fd));
    FindClose(h); add(L"Copied the assets folder (developer photo)");
}
static void regs(HKEY k, const wchar_t *name, const wchar_t *v) { RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t))); }
static void reg_write(const wchar_t *exe, const wchar_t *un) {
    HKEY k; if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, UNKEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != 0) { add(L"Could not write the Programs and Features entry (no permission)."); return; }
    regs(k, L"DisplayName", L"WinShell"); regs(k, L"Publisher", L"Monty"); regs(k, L"DisplayVersion", L"1.0"); regs(k, L"InstallLocation", g_dir); regs(k, L"DisplayIcon", exe); regs(k, L"UninstallString", un); RegCloseKey(k); add(L"Added to Programs and Features");
}
static void programs_dir(wchar_t *out) { wchar_t base[MAX_PATH]; env_dir(L"PROGRAMDATA", L"C:\\ProgramData", base); _snwprintf(out, MAX_PATH, L"%ls\\Microsoft\\Windows\\Start Menu\\Programs", base); }
static void desktop_dir(wchar_t *out) { wchar_t base[MAX_PATH]; env_dir(L"USERPROFILE", L"C:\\users\\Public", base); _snwprintf(out, MAX_PATH, L"%ls\\Desktop", base); }
static void make_shortcuts(const wchar_t *exe, const wchar_t *un) {
    wchar_t dir[MAX_PATH], t[MAX_PATH];
    _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", g_dir); write_lnk(t, exe);
    if (g_opt[0]) { programs_dir(dir); mk_dirs(dir); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", dir); if (write_lnk(t, exe)) add(L"Shortcut added to the Programs list"); _snwprintf(t, MAX_PATH, L"%ls\\Uninstall WinShell.lnk", dir); write_lnk(t, un); }
    if (g_opt[1]) { desktop_dir(dir); mk_dirs(dir); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", dir); if (write_lnk(t, exe)) add(L"Wine desktop shortcut created"); }
}
static void replace_wfm(const wchar_t *exe) {
    wchar_t wd[MAX_PATH], dst[MAX_PATH], orig[MAX_PATH]; env_dir(L"SystemRoot", L"C:\\windows", wd); _snwprintf(dst, MAX_PATH, L"%ls\\wfm.exe", wd); _snwprintf(orig, MAX_PATH, L"%ls\\wfm_original.exe", wd);
    if (exists(dst)) {
        if (exists(orig)) for (int i = 2; i < 50; i++) { _snwprintf(orig, MAX_PATH, L"%ls\\wfm_original_%d.exe", wd, i); if (!exists(orig)) break; }
        if (!MoveFileW(dst, orig)) { add(L"Could not rename the original wfm.exe (is it running?) - it was not replaced."); return; }
        wchar_t mk[MAX_PATH], pd[MAX_PATH], lnk[MAX_PATH]; char ob[MAX_PATH * 2]; _snwprintf(mk, MAX_PATH, L"%ls\\wfm_original.txt", g_dir); WideCharToMultiByte(CP_ACP, 0, orig, -1, ob, (int)sizeof ob, NULL, NULL);
        FILE *f = _wfopen(mk, L"wb"); if (f) { fwrite(ob, 1, strlen(ob), f); fclose(f); }
        programs_dir(pd); mk_dirs(pd); _snwprintf(lnk, MAX_PATH, L"%ls\\Winlator File Manager (original).lnk", pd); write_lnk(lnk, orig);
    }
    if (CopyFileW(exe, dst, FALSE)) add(L"Replaced C:\\windows\\wfm.exe with WinShell (the original is kept)"); else add(L"Could not copy WinShell to C:\\windows\\wfm.exe.");
}

/* ---------------------------------------------------------------- install steps (run one at a time so the progress bar moves) */
typedef struct { const wchar_t *label; int (*fn)(void); } Step;
static int s_dir(void) { GetWindowTextW(g_edit, g_dir, MAX_PATH); if (!mk_dirs(g_dir)) { add(L"Could not create the install folder."); return 0; } _snwprintf(g_exe, MAX_PATH, L"%ls\\WinShell.exe", g_dir); _snwprintf(g_un, MAX_PATH, L"%ls\\Uninstall.exe", g_dir); add(L"Created the install folder"); return 1; }
static int s_exe(void) { if (!write_payload(g_exe)) { kill_running(); if (!write_payload(g_exe)) { add(L"Could not write WinShell.exe. Close WinShell and run setup again."); return 0; } } add(L"Installed WinShell.exe"); return 1; }
static int s_assets(void) { copy_assets(g_dir); return 1; }
static int s_unins(void) { wchar_t self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH); CopyFileW(self, g_un, FALSE); add(L"Created Uninstall.exe"); return 1; }
static int s_reg(void) { reg_write(g_exe, g_un); return 1; }
static int s_links(void) { make_shortcuts(g_exe, g_un); return 1; }
static int s_wfm(void) { if (g_opt[2]) replace_wfm(g_exe); return 1; }
static const Step INSTALL_STEPS[] = { { L"Creating the install folder...", s_dir }, { L"Copying WinShell...", s_exe }, { L"Copying extra files...", s_assets }, { L"Creating the uninstaller...", s_unins },
    { L"Registering the program...", s_reg }, { L"Creating shortcuts...", s_links }, { L"Finishing...", s_wfm } };

static int u_wfm(void) {
    wchar_t mk[MAX_PATH]; _snwprintf(mk, MAX_PATH, L"%ls\\wfm_original.txt", g_dir); FILE *f = _wfopen(mk, L"rb");
    if (f) { char b[700] = ""; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); wchar_t orig[MAX_PATH], wd[MAX_PATH], dst[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, b, -1, orig, MAX_PATH); env_dir(L"SystemRoot", L"C:\\windows", wd); _snwprintf(dst, MAX_PATH, L"%ls\\wfm.exe", wd);
        if (exists(orig)) { DeleteFileW(dst); if (MoveFileW(orig, dst)) add(L"Restored the original C:\\windows\\wfm.exe"); } DeleteFileW(mk); }
    return 1;
}
static int u_links(void) {
    wchar_t pd[MAX_PATH], t[MAX_PATH]; programs_dir(pd); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", pd); DeleteFileW(t); _snwprintf(t, MAX_PATH, L"%ls\\Uninstall WinShell.lnk", pd); DeleteFileW(t); _snwprintf(t, MAX_PATH, L"%ls\\Winlator File Manager (original).lnk", pd); DeleteFileW(t);
    desktop_dir(pd); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", pd); DeleteFileW(t); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.lnk", g_dir); DeleteFileW(t); add(L"Removed the shortcuts"); return 1;
}
static int u_files(void) {
    wchar_t t[MAX_PATH], pat[MAX_PATH]; kill_running(); _snwprintf(t, MAX_PATH, L"%ls\\WinShell.exe", g_dir); if (DeleteFileW(t)) add(L"Removed WinShell.exe"); else add(L"Could not remove WinShell.exe (still running?)");
    _snwprintf(pat, MAX_PATH, L"%ls\\assets\\*", g_dir); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) { do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { _snwprintf(t, MAX_PATH, L"%ls\\assets\\%ls", g_dir, fd.cFileName); DeleteFileW(t); } } while (FindNextFileW(h, &fd)); FindClose(h); }
    _snwprintf(t, MAX_PATH, L"%ls\\assets", g_dir); RemoveDirectoryW(t); return 1;
}
static int u_reg(void) { RegDeleteKeyW(HKEY_LOCAL_MACHINE, UNKEY); add(L"Removed the Programs and Features entry"); return 1; }
static int u_self(void) {
    wchar_t self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH); wchar_t cmd[2 * MAX_PATH + 120];
    _snwprintf(cmd, 2 * MAX_PATH + 120, L"/c ping 127.0.0.1 -n 3 >nul & del /f /q \"%ls\" & rmdir \"%ls\"", self, g_dir); ShellExecuteW(NULL, L"open", L"cmd.exe", cmd, NULL, SW_HIDE);
    add(L"Your settings in ProgramData\\WinShell were kept."); return 1;
}
static const Step UNINSTALL_STEPS[] = { { L"Restoring wfm.exe...", u_wfm }, { L"Removing shortcuts...", u_links }, { L"Removing files...", u_files }, { L"Removing the registry entry...", u_reg }, { L"Cleaning up...", u_self } };
static const Step *g_steps;

/* ---------------------------------------------------------------- the wizard window: Welcome -> Options -> Installing -> Finish */
enum { P_WELCOME, P_OPTIONS, P_READY, P_PROGRESS, P_DONE };
static int payload_mb(void) { HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(RES_PAYLOAD), RT_RCDATA); DWORD sz = r ? SizeofResource(NULL, r) : 0; return (int)((sz + 1024 * 1024 - 1) / (1024 * 1024)) + 1; }
static void header(HDC dc, int W, const wchar_t *title, const wchar_t *sub) {
    fill(dc, RC(0, 0, W, S(64)), BG); fill(dc, RC(0, S(64), W, S(65)), LINE);
    text(dc, title, RC(S(20), S(10), W - S(90), S(36)), DT_SINGLELINE | DT_VCENTER, TXT, g_fb); text(dc, sub, RC(S(36), S(34), W - S(90), S(58)), DT_SINGLELINE | DT_VCENTER, DIM, g_f);
    HICON ic = LoadIconW(g_hi, MAKEINTRESOURCEW(100)); if (ic) DrawIconEx(dc, W - S(62), S(8), ic, S(48), S(48), 0, NULL, DI_NORMAL);
}
static void side_panel(HDC dc, int H) {
    RECT r = RC(0, 0, S(190), H - S(52)); fill(dc, r, SIDE); HICON ic = LoadIconW(g_hi, MAKEINTRESOURCEW(100)); if (ic) DrawIconEx(dc, S(48), S(60), ic, S(94), S(94), 0, NULL, DI_NORMAL);
    text(dc, L"WinShell", RC(S(10), S(176), S(180), S(210)), DT_CENTER | DT_SINGLELINE | DT_VCENTER, RGB(255, 255, 255), g_fh); text(dc, L"A desktop interface for Winlator and Wine", RC(S(18), S(214), S(172), S(270)), DT_CENTER | DT_WORDBREAK, RGB(205, 225, 245), g_f);
}
static void button(HDC dc, RECT r, const wchar_t *t, int primary, int enabled) {
    fill(dc, r, enabled ? (primary ? RGB(225, 238, 252) : RGB(235, 235, 235)) : RGB(244, 244, 244)); HBRUSH b = CreateSolidBrush(primary && enabled ? ACC : LINE); FrameRect(dc, &r, b); DeleteObject(b);
    text(dc, t, r, DT_CENTER | DT_SINGLELINE | DT_VCENTER, enabled ? TXT : RGB(160, 160, 160), g_f);
}
static void checkbox(HDC dc, RECT row, int on, const wchar_t *label) {
    RECT bx = RC(row.left, row.top + S(9), row.left + S(18), row.top + S(27)); fill(dc, bx, RGB(255, 255, 255)); HBRUSH b = CreateSolidBrush(on ? ACC : DIM); FrameRect(dc, &bx, b); DeleteObject(b);
    if (on) { HPEN wp = CreatePen(PS_SOLID, 2, ACC); HGDIOBJ op = SelectObject(dc, wp); MoveToEx(dc, bx.left + S(4), bx.top + S(9), NULL); LineTo(dc, bx.left + S(7), bx.top + S(13)); LineTo(dc, bx.left + S(14), bx.top + S(4)); SelectObject(dc, op); DeleteObject(wp); }
    text(dc, label, RC(row.left + S(28), row.top, row.right, row.bottom), DT_VCENTER | DT_WORDBREAK, TXT, g_f);
}
static void paint(HDC dc, int W, int H) {
    SetBkMode(dc, TRANSPARENT); fill(dc, RC(0, 0, W, H), BG); memset(g_btn, 0, sizeof g_btn); memset(g_chk, 0, sizeof g_chk);
    fill(dc, RC(0, H - S(52), W, H), BAR); fill(dc, RC(0, H - S(52), W, H - S(51)), LINE);                         /* button bar */
    int by = H - S(40), bh = S(28); RECT bBack = RC(W - S(300), by, W - S(214), by + bh), bNext = RC(W - S(206), by, W - S(120), by + bh), bCancel = RC(W - S(106), by, W - S(20), by + bh);
    if (g_page == P_WELCOME) {
        side_panel(dc, H); int x = S(214), w = W - x - S(24);
        text(dc, g_uninst ? L"Remove WinShell" : L"Welcome to the WinShell Setup Wizard", RC(x, S(24), x + w, S(84)), DT_WORDBREAK, TXT, g_fh);
        text(dc, g_uninst ? L"This removes WinShell, its shortcuts and its Programs and Features entry. If setup replaced wfm.exe, the original is put back. Your settings are kept.\n\nClick Uninstall to continue."
                          : L"This wizard installs WinShell, a desktop interface for Winlator and Wine, on your computer.\n\nIt is a normal Windows-style installation: program files, Programs-list and desktop shortcuts, and an uninstaller.\n\nClick Next to continue.", RC(x, S(100), x + w, H - S(70)), DT_WORDBREAK, TXT, g_f);
        if (!g_uninst) { g_btn[0] = bBack; button(dc, bBack, L"< Back", 0, 0); }
        g_btn[1] = bNext; button(dc, bNext, g_uninst ? L"Uninstall" : L"Next >", 1, 1); g_btn[2] = bCancel; button(dc, bCancel, L"Cancel", 0, 1);
    } else if (g_page == P_OPTIONS) {
        header(dc, W, L"Choose install options", L"Where to install WinShell and what to add.");
        text(dc, L"Install folder", RC(S(24), S(84), W - S(24), S(106)), DT_SINGLELINE | DT_VCENTER, DIM, g_f);
        for (int i = 0; i < 4; i++) { RECT row = RC(S(30), S(166) + i * S(46), W - S(24), S(166) + i * S(46) + S(40)); g_chk[i] = row; checkbox(dc, row, g_opt[i], OPT_TXT[i]); }
        { wchar_t sz[80]; _snwprintf(sz, 80, L"Disk space needed: about %d MB", payload_mb()); text(dc, sz, RC(S(30), S(166) + 4 * S(46) + S(4), W - S(30), S(166) + 4 * S(46) + S(30)), DT_SINGLELINE | DT_VCENTER, DIM, g_f); }
        g_btn[0] = bBack; button(dc, bBack, L"< Back", 0, 1); g_btn[1] = bNext; button(dc, bNext, L"Next >", 1, 1); g_btn[2] = bCancel; button(dc, bCancel, L"Cancel", 0, 1);
    } else if (g_page == P_READY) {
        header(dc, W, L"Ready to install", L"Review your choices, then click Install.");
        GetWindowTextW(g_edit, g_dir, MAX_PATH); text(dc, L"Install folder", RC(S(30), S(84), W - S(30), S(106)), DT_SINGLELINE | DT_VCENTER, DIM, g_f); text(dc, g_dir, RC(S(30), S(106), W - S(30), S(132)), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_PATH_ELLIPSIS, TXT, g_fb);
        for (int i = 0; i < 3; i++) { wchar_t ln[200]; _snwprintf(ln, 200, L"%ls   %ls", g_opt[i] ? L"[x]" : L"[  ]", OPT_TXT[i]); text(dc, ln, RC(S(30), S(150) + i * S(44), W - S(30), S(150) + i * S(44) + S(40)), DT_VCENTER | DT_WORDBREAK, g_opt[i] ? TXT : DIM, g_f); }
        text(dc, g_opt[3] ? L"[x]   WinShell starts when setup finishes" : L"[  ]   WinShell does not start automatically", RC(S(30), S(150) + 3 * S(44), W - S(30), S(150) + 3 * S(44) + S(30)), DT_VCENTER | DT_SINGLELINE, g_opt[3] ? TXT : DIM, g_f);
        g_btn[0] = bBack; button(dc, bBack, L"< Back", 0, 1); g_btn[1] = bNext; button(dc, bNext, L"Install", 1, 1); g_btn[2] = bCancel; button(dc, bCancel, L"Cancel", 0, 1);
    } else if (g_page == P_PROGRESS) {
        header(dc, W, g_uninst ? L"Removing WinShell" : L"Installing", L"Please wait while setup works.");
        const Step *st = g_steps; text(dc, g_step < g_nsteps ? st[g_step].label : L"Done", RC(S(30), S(100), W - S(30), S(126)), DT_SINGLELINE | DT_VCENTER, TXT, g_f);
        RECT tr = RC(S(30), S(134), W - S(30), S(158)); fill(dc, tr, RGB(228, 228, 228)); RECT fl = tr; fl.right = tr.left + (tr.right - tr.left) * g_step / (g_nsteps ? g_nsteps : 1); fill(dc, fl, ACC); HBRUSH fb = CreateSolidBrush(LINE); FrameRect(dc, &tr, fb); DeleteObject(fb);
        { int pct = g_nsteps ? g_step * 100 / g_nsteps : 0; wchar_t pc[16]; _snwprintf(pc, 16, L"%d%%", pct); text(dc, pc, tr, DT_CENTER | DT_SINGLELINE | DT_VCENTER, pct > 50 ? RGB(255, 255, 255) : TXT, g_f); }
        text(dc, g_rep, RC(S(30), S(176), W - S(30), H - S(66)), DT_WORDBREAK, DIM, g_f);
        g_btn[0] = bBack; button(dc, bBack, L"< Back", 0, 0); g_btn[1] = bNext; button(dc, bNext, L"Next >", 1, 0); g_btn[2] = bCancel; button(dc, bCancel, L"Cancel", 0, 0);
    } else {
        side_panel(dc, H); int x = S(214), w = W - x - S(24);
        text(dc, g_ok ? (g_uninst ? L"WinShell was removed" : L"Completing the WinShell Setup Wizard") : L"Setup could not finish", RC(x, S(24), x + w, S(84)), DT_WORDBREAK, g_ok ? TXT : RGB(190, 40, 30), g_fh);
        text(dc, g_rep, RC(x, S(96), x + w, H - S(110)), DT_WORDBREAK, DIM, g_f);
        if (!g_uninst && g_ok) { RECT row = RC(x, H - S(96), x + w, H - S(60)); g_chk[3] = row; checkbox(dc, row, g_opt[3], OPT_TXT[3]); }
        g_btn[1] = bNext; button(dc, bNext, L"Finish", 1, 1);
    }
}
static void run_step(void) {
    if (g_step >= g_nsteps) { KillTimer(g_w, 1); g_page = P_DONE; InvalidateRect(g_w, NULL, FALSE); return; }
    int ok = g_steps[g_step].fn(); g_step++;
    if (!ok) { g_ok = 0; KillTimer(g_w, 1); g_page = P_DONE; }
    InvalidateRect(g_w, NULL, FALSE);
}
static void start_work(void) {
    g_rep[0] = 0; g_ok = 1; g_step = 0; g_steps = g_uninst ? UNINSTALL_STEPS : INSTALL_STEPS; g_nsteps = g_uninst ? (int)(sizeof UNINSTALL_STEPS / sizeof UNINSTALL_STEPS[0]) : (int)(sizeof INSTALL_STEPS / sizeof INSTALL_STEPS[0]);
    if (!g_uninst) GetWindowTextW(g_edit, g_dir, MAX_PATH); ShowWindow(g_edit, SW_HIDE); g_page = P_PROGRESS; SetTimer(g_w, 1, 380, NULL); InvalidateRect(g_w, NULL, FALSE);
}
static void show_page(int p) { g_page = p; ShowWindow(g_edit, p == P_OPTIONS ? SW_SHOW : SW_HIDE); InvalidateRect(g_w, NULL, FALSE); }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); HDC mem = CreateCompatibleDC(hdc); HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem, rc.right, rc.bottom); BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: if (w == 1) run_step(); return 0;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, TXT); SetBkColor((HDC)w, RGB(255, 255, 255)); return (LRESULT)g_eb;
    case WM_SIZE: { int W = LOWORD(l); if (g_edit) MoveWindow(g_edit, S(30), S(110), W - S(60), S(28), TRUE); return 0; }
    case WM_CLOSE: if (g_page == P_PROGRESS) return 0; DestroyWindow(h); return 0;
    case WM_LBUTTONUP: {
        int x = (short)LOWORD(l), y = (short)HIWORD(l); POINT pt = { x, y };
        if (g_page == P_OPTIONS) for (int i = 0; i < 4; i++) if (PtInRect(&g_chk[i], pt)) { g_opt[i] = !g_opt[i]; InvalidateRect(h, NULL, FALSE); return 0; }
        if (g_page == P_DONE && PtInRect(&g_chk[3], pt)) { g_opt[3] = !g_opt[3]; InvalidateRect(h, NULL, FALSE); return 0; }
        if (g_page == P_WELCOME) { if (PtInRect(&g_btn[1], pt)) { if (g_uninst) start_work(); else show_page(P_OPTIONS); } else if (PtInRect(&g_btn[2], pt)) DestroyWindow(h); }
        else if (g_page == P_OPTIONS) { if (PtInRect(&g_btn[0], pt)) show_page(P_WELCOME); else if (PtInRect(&g_btn[1], pt)) { GetWindowTextW(g_edit, g_dir, MAX_PATH); show_page(P_READY); } else if (PtInRect(&g_btn[2], pt)) DestroyWindow(h); }
        else if (g_page == P_READY) { if (PtInRect(&g_btn[0], pt)) show_page(P_OPTIONS); else if (PtInRect(&g_btn[1], pt)) start_work(); else if (PtInRect(&g_btn[2], pt)) DestroyWindow(h); }
        else if (g_page == P_DONE && PtInRect(&g_btn[1], pt)) { if (!g_uninst && g_ok && g_opt[3]) ShellExecuteW(NULL, L"open", g_exe, NULL, NULL, SW_SHOWNORMAL); DestroyWindow(h); }
        return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show; g_hi = hi; HDC sd = GetDC(NULL); g_dpi = GetDeviceCaps(sd, LOGPIXELSX); ReleaseDC(NULL, sd); if (g_dpi < 96) g_dpi = 96;
    wchar_t self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH); const wchar_t *base = wcsrchr(self, L'\\'); base = base ? base + 1 : self;
    g_uninst = wcsstr(GetCommandLineW(), L"/uninstall") != NULL || !_wcsicmp(base, L"Uninstall.exe");
    g_f = CreateFontW(-S(15), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, L"Segoe UI"); g_fb = CreateFontW(-S(17), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, L"Segoe UI"); g_fh = CreateFontW(-S(21), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, L"Segoe UI"); g_eb = CreateSolidBrush(RGB(255, 255, 255));
    WNDCLASSW wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = hi; wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(100)); wc.lpszClassName = L"WinShellSetup"; RegisterClassW(&wc);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN), w = S(640), hh = S(500); if (w > sw - 20) w = sw - 20; if (hh > sh - 40) hh = sh - 40;
    g_w = CreateWindowExW(0, L"WinShellSetup", g_uninst ? L"Remove WinShell" : L"WinShell Setup", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, (sw - w) / 2, (sh - hh) / 2, w, hh, NULL, NULL, hi, NULL); if (!g_w) return 1;
    wchar_t pf[MAX_PATH]; env_dir(L"ProgramFiles", L"C:\\Program Files", pf); _snwprintf(g_dir, MAX_PATH, L"%ls\\WinShell", pf);
    if (g_uninst) { lstrcpynW(g_dir, self, MAX_PATH); wchar_t *sl = wcsrchr(g_dir, L'\\'); if (sl) *sl = 0; _snwprintf(g_exe, MAX_PATH, L"%ls\\WinShell.exe", g_dir); }
    g_edit = CreateWindowExW(0, L"EDIT", g_dir, WS_CHILD | ES_AUTOHSCROLL | WS_BORDER, S(30), S(110), w - S(76), S(28), g_w, NULL, hi, NULL); SendMessageW(g_edit, WM_SETFONT, (WPARAM)g_f, TRUE);
    ShowWindow(g_w, SW_SHOW); UpdateWindow(g_w); MSG msg; while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
