/* Log em texto (UTF-8) ao lado do exe: lsw-online.log. Thread-safe e sem CRT de arquivo. */
#include "mod.h"
#include <stdio.h>
#include <stdarg.h>

static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_cs;

void log_open(const wchar_t *path, int enabled)
{
    InitializeCriticalSection(&g_cs);
    if (!enabled) return;
    g_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
}

void logf_(const char *fmt, ...)
{
    if (g_log == INVALID_HANDLE_VALUE) return;
    char buf[1024];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = snprintf(buf, sizeof buf, "%02d:%02d:%02d.%03d [%5lu] ", t.wHour, t.wMinute,
                     t.wSecond, t.wMilliseconds, GetCurrentThreadId());
    va_list ap; va_start(ap, fmt);
    int m = vsnprintf(buf + n, sizeof buf - n - 2, fmt, ap);
    va_end(ap);
    if (m < 0) m = 0;
    n += m; if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\r'; buf[n++] = '\n';
    EnterCriticalSection(&g_cs);
    DWORD w; WriteFile(g_log, buf, (DWORD)n, &w, NULL);
    FlushFileBuffers(g_log);
    LeaveCriticalSection(&g_cs);
}
