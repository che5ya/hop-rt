#pragma once
#include "engine.h"

void pages_initialize(App *app);
void pages_refresh(unsigned first_page);
unsigned pages_spread(void);
void pages_layout(unsigned count);
void pages_zoom(int change);
LRESULT CALLBACK pages_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
void edit_at_page(unsigned page, double x, double y);
void draw_print_page(HDC dc, RECT area, const BYTE *buffer, int width, int height);
