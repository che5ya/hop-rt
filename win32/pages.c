#include "pages.h"
#include <stdlib.h>

typedef struct {
    BYTE *image;
    int width, height;
    RECT bounds;
} PageTile;
static App *app;
static HWND view;
static PageTile tiles[4];
static unsigned first, spread = 1;
static int zoom = 100, x_scroll, y_scroll;
static void discard(void) {
    for (unsigned i = 0; i < 4; i++) {
        free(tiles[i].image);
        tiles[i] = (PageTile){0};
    }
}
void pages_initialize(App *state) { app = state; }
void pages_refresh(unsigned page) {
    first = page;
    discard();
    if (view)
        InvalidateRect(view, NULL, TRUE);
}
unsigned pages_spread(void) { return spread; }
void pages_layout(unsigned count) {
    spread = count;
    x_scroll = y_scroll = 0;
    pages_refresh(first);
}
void pages_zoom(int change) {
    zoom = change ? max(100, min(300, zoom + change)) : 100;
    if (zoom == 100)
        x_scroll = y_scroll = 0;
    pages_refresh(first);
}
static RECT fit(RECT area, int w, int h) {
    int cw = area.right - area.left, ch = area.bottom - area.top;
    int dw = cw, dh = MulDiv(cw, h, w);
    if (dh > ch) {
        dh = ch;
        dw = MulDiv(ch, w, h);
    }
    int x = area.left + (cw - dw) / 2, y = area.top + (ch - dh) / 2;
    return (RECT){x, y, x + dw, y + dh};
}
static void blit(HDC dc, RECT rect, const BYTE *buffer, int w, int h) {
    BITMAPINFO bi = {0};
    bi.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER),
                                      .biWidth = w,
                                      .biHeight = -h,
                                      .biPlanes = 1,
                                      .biBitCount = 32,
                                      .biCompression = BI_RGB};
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchDIBits(dc, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, 0, 0, w, h, buffer,
                  &bi, DIB_RGB_COLORS, SRCCOPY);
}
void draw_print_page(HDC dc, RECT area, const BYTE *buf, int w, int h) {
    blit(dc, fit(area, w, h), buf, w, h);
}
static void scroll_range(int bar, int extent, int display, int *position) {
    *position = max(0, min(*position, extent - display));
    SCROLLINFO si = {.cbSize = sizeof(si),
                     .fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
                     .nMin = 0,
                     .nMax = extent - 1,
                     .nPage = (UINT)display,
                     .nPos = *position};
    SetScrollInfo(view, bar, &si, TRUE);
}
static void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rect;
    GetClientRect(hwnd, &rect);
    FillRect(dc, &rect, GetSysColorBrush(COLOR_APPWORKSPACE));
    int w = rect.right * zoom / 100, h = rect.bottom * zoom / 100;
    scroll_range(SB_HORZ, w, rect.right, &x_scroll);
    scroll_range(SB_VERT, h, rect.bottom, &y_scroll);
    int columns = spread == 1 ? 1 : 2, rows = spread == 4 ? 2 : 1;
    for (unsigned i = 0; i < spread && first + i < hop_pages(app); i++) {
        int x = (i % columns) * (w / columns) - x_scroll, y = (i / columns) * (h / rows) - y_scroll;
        RECT area = {x + 6, y + 6, x + w / columns - 6, y + h / rows - 6};
        if (area.right <= area.left || area.bottom <= area.top)
            continue;
        PageTile *tile = &tiles[i];
        if (!tile->image) {
            unsigned side = (unsigned)max(area.right - area.left, area.bottom - area.top);
            const BYTE *buf = hop_bitmap(app, first + i, min(side, 1800), &tile->width, &tile->height);
            if (!buf) {
                DrawTextW(dc, hop_error(app), -1, &area, DT_WORDBREAK | DT_NOPREFIX);
                continue;
            }
            size_t len = (size_t)tile->width * tile->height * 4;
            tile->image = malloc(len);
            if (tile->image)
                memcpy(tile->image, buf, len);
        }
        if (tile->image) {
            tile->bounds = fit(area, tile->width, tile->height);
            blit(dc, tile->bounds, tile->image, tile->width, tile->height);
        }
    }
    EndPaint(hwnd, &ps);
}
static void scroll(UINT msg, WPARAM wp) {
    BOOL vertical = msg == WM_VSCROLL;
    int *pos = vertical ? &y_scroll : &x_scroll;
    SCROLLINFO si = {.cbSize = sizeof(si), .fMask = SIF_ALL};
    GetScrollInfo(view, vertical ? SB_VERT : SB_HORZ, &si);
    switch (LOWORD(wp)) {
    case SB_LINEUP:
        *pos -= 32;
        break;
    case SB_LINEDOWN:
        *pos += 32;
        break;
    case SB_PAGEUP:
        *pos -= (int)si.nPage;
        break;
    case SB_PAGEDOWN:
        *pos += (int)si.nPage;
        break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        *pos = si.nTrackPos;
        break;
    }
    InvalidateRect(view, NULL, FALSE);
}
LRESULT CALLBACK pages_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        view = hwnd;
        return 0;
    case WM_SIZE:
        discard();
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL:
        scroll(msg, wp);
        return 0;
    case WM_MOUSEWHEEL:
        if (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL)
            pages_zoom(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 25 : -25);
        else {
            y_scroll -= GET_WHEEL_DELTA_WPARAM(wp);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
        for (unsigned i = 0; i < spread; i++) {
            RECT r = tiles[i].bounds;
            if (PtInRect(&r, p)) {
                edit_at_page(first + i, (double)(p.x - r.left) / (r.right - r.left),
                             (double)(p.y - r.top) / (r.bottom - r.top));
                break;
            }
        }
        return 0;
    }
    case WM_DESTROY:
        discard();
        view = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
