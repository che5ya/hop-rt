#include "objects.h"
#include <stdlib.h>

enum { OBJECT_LIST = 221, OBJECT_TEXT, WIDTH_PT, HEIGHT_PT, REMOVE };
typedef struct {
    App *app;
    unsigned section, paragraph, start, end;
    int count;
} ObjectDialog;

static void select_object(HWND dlg, ObjectDialog *state) {
    int index = (int)SendDlgItemMessageW(dlg, OBJECT_LIST, CB_GETCURSEL, 0, 0);
    if (index < 0 || index >= state->count)
        return;
    HopObjectInfo obj;
    SetDlgItemTextW(dlg, OBJECT_TEXT, hop_object_info(state->app, (unsigned)index, &obj));
    SetDlgItemInt(dlg, WIDTH_PT, obj.width, FALSE);
    SetDlgItemInt(dlg, HEIGHT_PT, obj.height, FALSE);
    SendDlgItemMessageW(dlg, OBJECT_TEXT, EM_SETREADONLY, !obj.editable, 0);
    EnableWindow(GetDlgItem(dlg, OBJECT_TEXT), !obj.shape);
    EnableWindow(GetDlgItem(dlg, WIDTH_PT), obj.editable && obj.shape);
    EnableWindow(GetDlgItem(dlg, HEIGHT_PT), obj.editable && obj.shape);
    EnableWindow(GetDlgItem(dlg, REMOVE), obj.removable);
    EnableWindow(GetDlgItem(dlg, IDOK), obj.editable);
}

static INT_PTR CALLBACK object_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    ObjectDialog *state = (ObjectDialog *)GetWindowLongPtrW(dlg, DWLP_USER);
    if (msg == WM_INITDIALOG) {
        state = (ObjectDialog *)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        for (int i = 0; i < state->count; ++i)
            SendDlgItemMessageW(dlg, OBJECT_LIST, CB_ADDSTRING, 0, (LPARAM)hop_object_label(state->app, i));
        SendDlgItemMessageW(dlg, OBJECT_LIST, CB_SETCURSEL, 0, 0);
        SendDlgItemMessageW(dlg, OBJECT_TEXT, EM_SETLIMITTEXT, 65535, 0);
        select_object(dlg, state);
        return TRUE;
    }
    if (msg != WM_COMMAND || !state)
        return FALSE;
    int id = LOWORD(wp);
    if (id == OBJECT_LIST && HIWORD(wp) == CBN_SELCHANGE) {
        select_object(dlg, state);
        return TRUE;
    }
    if (id == IDCANCEL) {
        EndDialog(dlg, FALSE);
        return TRUE;
    }
    if (id != IDOK && id != REMOVE)
        return FALSE;
    int index = (int)SendDlgItemMessageW(dlg, OBJECT_LIST, CB_GETCURSEL, 0, 0);
    if (index < 0 || index >= state->count)
        return TRUE;
    if (id == REMOVE &&
        MessageBoxW(dlg, L"선택한 개체를 삭제할까요?", L"HOP RT", MB_YESNO | MB_DEFBUTTON2) != IDYES)
        return TRUE;
    int length = GetWindowTextLengthW(GetDlgItem(dlg, OBJECT_TEXT));
    WCHAR *text = calloc((size_t)length + 1, sizeof(WCHAR));
    if (!text)
        return TRUE;
    GetDlgItemTextW(dlg, OBJECT_TEXT, text, length + 1);
    int result = hop_object_change(state->app, index, state->section, state->paragraph, state->start,
                                   state->end, text, GetDlgItemInt(dlg, WIDTH_PT, NULL, FALSE),
                                   GetDlgItemInt(dlg, HEIGHT_PT, NULL, FALSE), id == REMOVE);
    free(text);
    if (result)
        EndDialog(dlg, TRUE);
    else
        MessageBoxW(dlg, hop_error(state->app), L"HOP RT", MB_ICONWARNING);
    return TRUE;
}

BOOL edit_objects(HWND owner, App *app, unsigned section, unsigned paragraph, unsigned start, unsigned end) {
    ObjectDialog state = {app, section, paragraph, start, end, hop_objects(app, section, paragraph)};
    if (state.count <= 0) {
        MessageBoxW(owner, hop_error(app), L"HOP RT", MB_ICONWARNING);
        return FALSE;
    }
    return DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(220), owner, object_proc,
                           (LPARAM)&state) == TRUE;
}
