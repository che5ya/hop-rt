#pragma once
#include <windows.h>
#define RECENT_FIRST 800
#define RECENT_LIMIT 10
#define RECENT_CLEAR (RECENT_FIRST + RECENT_LIMIT)
void recent_record(const WCHAR *path);
void recent_menu(HMENU menu);
BOOL recent_path(unsigned index, WCHAR *path, size_t capacity);
void recent_clear(void);
void recent_colors_load(COLORREF colors[16]);
void recent_color_record(COLORREF colors[16], COLORREF chosen);
