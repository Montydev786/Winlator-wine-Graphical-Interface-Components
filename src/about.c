/* About: DeskMon has no About panel of its own. FileAngel's About/info panel is shown for both programs (FileAngel.exe --about).
 * It opens on the first start of DeskMon and then every 15 days (never on the first start of FileAngel). Without FileAngel the project page is opened. */
#include "app.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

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

void about_open(void) {
    wchar_t fm[MAX_PATH]; if (fm_exe(fm, MAX_PATH)) { if ((INT_PTR)ShellExecuteW(NULL, L"open", fm, L"--about", NULL, SW_SHOWNORMAL) > 32) return; }
    ShellExecuteW(NULL, L"open", URL_MAIN, NULL, NULL, SW_SHOWNORMAL);
}

/* first run, then every 15 days */
void about_check_startup(void) {
    int day = (int)(time(NULL) / 86400), last = cfg_int("about_day");
    if (last <= 0 || day - last >= 15) { about_open(); cfg_set_int("about_day", day); app_save(); log_write("About window shown (day %d, last %d)", day, last); }
}
int about_author_path(wchar_t *out) { return author_path(out); }
void about_destroy(void) { }
