#include "mod.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void log_line(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    SYSTEMTIME st;
    GetLocalTime(&st);
    char timestamp[32];
    sprintf(timestamp, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    HANDLE f = CreateFileA("vmcoop_sync.log", FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD written;
        SetFilePointer(f, 0, NULL, FILE_END);
        WriteFile(f, timestamp, (DWORD)strlen(timestamp), &written, NULL);
        WriteFile(f, buf, (DWORD)strlen(buf), &written, NULL);
        CloseHandle(f);
    }
}
