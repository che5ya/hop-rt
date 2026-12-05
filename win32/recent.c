#include "recent.h"
#include <stdlib.h>
#include <strsafe.h>
static const WCHAR key[] = L"Software\\HOP RT\\Recent";
static WCHAR *read_recent(void) {
    DWORD bytes = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"Paths", RRF_RT_REG_MULTI_SZ, NULL, NULL, &bytes) !=
            ERROR_SUCCESS ||
        bytes > 700000)
        return NULL;
    WCHAR *data = calloc(1, bytes + 2 * sizeof(WCHAR));
    if (!data)
        return NULL;
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"Paths", RRF_RT_REG_MULTI_SZ, NULL, data, &bytes) !=
        ERROR_SUCCESS) {
        free(data);
        return NULL;
    }
    return data;
}
void recent_record(const WCHAR *path) {
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\HopRtRecentList");
    if (!lock)
        return;
    DWORD wait = WaitForSingleObject(lock, 500);
    if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
        CloseHandle(lock);
        return;
    }
    WCHAR *old = read_recent();
    size_t units = wcslen(path) + 2;
    for (WCHAR *p = old; p && *p; p += wcslen(p) + 1)
        units += wcslen(p) + 1;
    WCHAR *data = calloc(units, sizeof(WCHAR));
    if (data) {
        WCHAR *end = data;
        wcscpy(end, path);
        end += wcslen(end) + 1;
        unsigned count = 1;
        for (WCHAR *p = old; p && *p && count < RECENT_LIMIT; p += wcslen(p) + 1) {
            if (CompareStringOrdinal(p, -1, path, -1, TRUE) == CSTR_EQUAL)
                continue;
            wcscpy(end, p);
            end += wcslen(p) + 1;
            ++count;
        }
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Paths", REG_MULTI_SZ, data,
                        (DWORD)((end - data + 1) * sizeof(WCHAR)));
        free(data);
    }
    free(old);
    ReleaseMutex(lock);
    CloseHandle(lock);
}
void recent_menu(HMENU menu) {
    while (GetMenuItemCount(menu) > 0)
        DeleteMenu(menu, 0, MF_BYPOSITION);
    WCHAR *data = read_recent();
    unsigned i = 0;
    for (WCHAR *p = data; p && *p && i < RECENT_LIMIT; p += wcslen(p) + 1, ++i) {
        WCHAR label[1024];
        size_t j = 0;
        for (const WCHAR *c = p; *c && j < 1021; c++) {
            if (*c == L'&')
                label[j++] = L'&';
            label[j++] = *c;
        }
        label[j] = 0;
        AppendMenuW(menu, 0, RECENT_FIRST + i, label);
    }
    if (i)
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, i ? MF_ENABLED : MF_GRAYED, RECENT_CLEAR, L"목록 지우기");
    free(data);
}
BOOL recent_path(unsigned index, WCHAR *path, size_t size) {
    WCHAR *data = read_recent();
    BOOL found = FALSE;
    for (WCHAR *p = data; p && *p; p += wcslen(p) + 1) {
        if (index-- == 0) {
            found = SUCCEEDED(StringCchCopyW(path, size, p));
            break;
        }
    }
    free(data);
    return found;
}
void recent_clear(void) { RegDeleteKeyValueW(HKEY_CURRENT_USER, key, L"Paths"); }

void recent_colors_load(COLORREF colors[16]) {
    DWORD bytes = 16 * sizeof(COLORREF);
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"Colors", RRF_RT_REG_BINARY, NULL, colors, &bytes) ==
            ERROR_SUCCESS && bytes == 16 * sizeof(COLORREF))
        return;
    for (int i = 0; i < 16; ++i)
        colors[i] = RGB(255, 255, 255);
}

void recent_color_record(COLORREF colors[16], COLORREF chosen) {
    int slot = 0;
    while (slot < 15 && colors[slot] != chosen)
        ++slot;
    memmove(colors + 1, colors, slot * sizeof(COLORREF));
    colors[0] = chosen;
    RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Colors", REG_BINARY, colors, 16 * sizeof(COLORREF));
}
