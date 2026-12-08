/* Build + error log. Everything goes to <config dir>\winshell.log (rotated at 512 KB).
 * Records the build, start-up, program-launch failures and unhandled crashes (code + address). */
#include "app.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static wchar_t g_log_path[MAX_PATH];

const char *build_info(void) {
    static char b[200];
    snprintf(b, sizeof b, "WinShell build %s %s, %s", __DATE__, __TIME__, sizeof(void *) == 8 ? "64-bit" : "32-bit");
    return b;
}
void log_path(wchar_t *out) { lstrcpynW(out, g_log_path, MAX_PATH); }

void log_write(const char *fmt, ...) {
    if (!g_log_path[0]) return;
    FILE *f = _wfopen(g_log_path, L"ab"); if (!f) return;
    time_t t = time(NULL); struct tm *tp = localtime(&t); char ts[32] = "";
    if (tp) strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", tp);
    fprintf(f, "[%s] ", ts);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
    if (ep && ep->ExceptionRecord) log_write("CRASH: exception code 0x%08lX at address %p", (unsigned long)ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
    return 0;                                   /* EXCEPTION_CONTINUE_SEARCH: let the system handle it as before */
}

void log_init(void) {
    _snwprintf(g_log_path, MAX_PATH, L"%ls\\winshell.log", g_config_dir);
    WIN32_FILE_ATTRIBUTE_DATA fa;                                  /* rotate big logs */
    if (GetFileAttributesExW(g_log_path, GetFileExInfoStandard, &fa) && fa.nFileSizeLow > 512 * 1024) {
        wchar_t old[MAX_PATH]; _snwprintf(old, MAX_PATH, L"%ls\\winshell.old.log", g_config_dir); DeleteFileW(old); MoveFileW(g_log_path, old);
    }
    SetUnhandledExceptionFilter(crash_filter);
    log_write("---- start: %s", build_info());
}
