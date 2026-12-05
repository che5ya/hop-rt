#include "pages.h"
#include "objects.h"
#include "recent.h"
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdlib.h>
#include <strsafe.h>

enum {
    NEW = 100,
    OPEN,
    SAVE,
    SAVE_AS,
    PDF,
    PRINT,
    WINDOW_NEW,
    EXIT_APP,
    UNDO_DOC,
    REDO_DOC,
    BOLD,
    ITALIC,
    COLOR,
    APPLY,
    PREV_PAGE,
    NEXT_PAGE,
    SEC,
    PARA,
    EDIT,
    ABOUT,
    PLAIN,
    FONT,
    COPY_EDIT,
    CUT_EDIT,
    PASTE_EDIT,
    CELL,
    TABLE,
    PICTURE,
    SELF_TEST,
    VIEW_ONE,
    VIEW_TWO,
    VIEW_FOUR,
    ZOOM_IN,
    ZOOM_OUT,
    ZOOM_RESET,
    EDIT_OBJECTS,
    FIND_TEXT,
    FIND_NEXT
};
static App *app;
static HWND mainwin, editor, section_box, para_box, cell_box, status, preview, apply_button, page_prev,
    page_next;
static HFONT ui_font;
static HMENU recent_popup;
static unsigned section, paragraph, page, cell;
static BOOL changed, loading;
static WCHAR source[32768];

static const WCHAR docs_filter[] = L"한글 문서 (*.hwp, *.hwpx)\0*.hwp;*.hwpx\0\0";
static const WCHAR save_filter[] = L"한글 문서 (*.hwp)\0*.hwp\0한글 XML 문서 (*.hwpx)\0*.hwpx\0\0";

static BOOL check(int ok) {
    if (!ok)
        MessageBoxW(mainwin, hop_error(app), L"HOP RT", MB_ICONWARNING);
    return ok != 0;
}
static BOOL ask_content_loss(void) {
    return MessageBoxW(mainwin, L"이 형식으로 저장하면 일부 문서 요소가 손실될 수 있습니다. 저장할까요?",
                       L"HOP RT", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
}
static BOOL pending(void) { return (BOOL)SendMessageW(editor, EM_GETMODIFY, 0, 0); }
static void title(void) {
    WCHAR name[512];
    const WCHAR *base = wcsrchr(source, L'\\');
    StringCchPrintfW(name, 512, L"%ls%ls — HOP RT", (changed || pending()) ? L"* " : L"",
                     *source ? (base ? base + 1 : source) : L"새 문서");
    SetWindowTextW(mainwin, name);
}
static void select_number(HWND box, unsigned count, unsigned selected, const WCHAR *label) {
    SendMessageW(box, WM_SETREDRAW, FALSE, 0);
    SendMessageW(box, CB_RESETCONTENT, 0, 0);
    for (unsigned i = 0; i < count; ++i) {
        WCHAR item[40];
        StringCchPrintfW(item, 40, L"%ls %u", label, i + 1);
        SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)item);
    }
    SendMessageW(box, CB_SETCURSEL, selected, 0);
    SendMessageW(box, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(box, NULL, TRUE);
}
static void refresh(void) {
    unsigned count = hop_sections(app);
    if (section >= count)
        section = count ? count - 1 : 0;
    count = hop_paragraphs(app, section);
    if (paragraph >= count)
        paragraph = count ? count - 1 : 0;
    loading = TRUE;
    select_number(section_box, hop_sections(app), section, L"구역");
    select_number(para_box, count, paragraph, L"문단");
    count = hop_targets(app, section, paragraph);
    if (cell >= count)
        cell = 0;
    SendMessageW(cell_box, CB_RESETCONTENT, 0, 0);
    for (unsigned i = 0; i < count; i++)
        SendMessageW(cell_box, CB_ADDSTRING, 0, (LPARAM)hop_target_label(app, i));
    SendMessageW(cell_box, CB_SETCURSEL, cell, 0);
    hop_select_target(app, cell);
    SetWindowTextW(editor, hop_text(app, section, paragraph));
    SendMessageW(editor, EM_SETMODIFY, FALSE, 0);
    loading = FALSE;
    unsigned pages = hop_pages(app);
    if (page >= pages)
        page = pages ? pages - 1 : 0;
    WCHAR info[80];
    StringCchPrintfW(info, 80, L"%u / %u쪽", pages ? page + 1 : 0, pages);
    SetWindowTextW(status, info);
    EnableWindow(page_prev, page > 0);
    EnableWindow(page_next, page + pages_spread() < pages);
    pages_refresh(page);
    title();
}
static BOOL apply(void) {
    if (!pending())
        return TRUE;
    int n = GetWindowTextLengthW(editor);
    WCHAR *text = calloc((size_t)n + 1, sizeof(WCHAR));
    if (!text)
        return FALSE;
    GetWindowTextW(editor, text, n + 1);
    BOOL ok = check(hop_replace(app, section, paragraph, text));
    free(text);
    if (ok) {
        changed = TRUE;
        refresh();
    }
    return ok;
}
static BOOL file_dialog(WCHAR *path, BOOL save, BOOL pdf) {
    OPENFILENAMEW of = {.lStructSize = sizeof(of),
                        .hwndOwner = mainwin,
                        .lpstrFile = path,
                        .nMaxFile = 32768,
                        .nFilterIndex = 1,
                        .lpstrFilter = pdf ? L"PDF (*.pdf)\0*.pdf\0\0" : (save ? save_filter : docs_filter),
                        .lpstrDefExt = pdf ? L"pdf" : L"hwp",
                        .Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR};
    if (save) {
        of.Flags |= OFN_OVERWRITEPROMPT;
        return GetSaveFileNameW(&of);
    }
    of.Flags |= OFN_FILEMUSTEXIST;
    return GetOpenFileNameW(&of);
}
static BOOL save_file(BOOL choose) {
    if (!apply())
        return FALSE;
    WCHAR path[32768];
    StringCchCopyW(path, 32768, source);
    if ((choose || !*path) && !file_dialog(path, TRUE, FALSE))
        return FALSE;
    int result = hop_file(app, 3, path);
    if (result == -1) {
        if (!ask_content_loss())
            return FALSE;
        result = hop_file(app, 5, path);
    }
    if (!check(result))
        return FALSE;
    StringCchCopyW(source, 32768, path);
    SHAddToRecentDocs(SHARD_PATHW, source);
    recent_record(source);
    changed = FALSE;
    title();
    return TRUE;
}
static BOOL before_replace(void) {
    if (!changed && !pending())
        return TRUE;
    int result =
        MessageBoxW(mainwin, L"변경 내용을 저장할까요?", L"HOP RT", MB_YESNOCANCEL | MB_ICONQUESTION);
    return result == IDNO || (result == IDYES && save_file(FALSE));
}
static INT_PTR CALLBACK password_dialog(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        SendDlgItemMessageW(dlg, 211, EM_SETLIMITTEXT, 1023, 0);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    if (LOWORD(wp) == IDOK) {
        WCHAR *value = (WCHAR *)GetWindowLongPtrW(dlg, DWLP_USER);
        GetDlgItemTextW(dlg, 211, value, 1024);
        EndDialog(dlg, IDOK);
        return TRUE;
    }
    if (LOWORD(wp) == IDCANCEL) {
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
static void open_file(const WCHAR *path) {
    if (!before_replace())
        return;
    WCHAR absolute[32768];
    DWORD size = GetFullPathNameW(path, 32768, absolute, NULL);
    if (!size || size >= 32768) {
        MessageBoxW(mainwin, L"문서 경로를 확인할 수 없습니다.", L"HOP RT", MB_ICONWARNING);
        return;
    }
    path = absolute;
    int result = hop_file(app, 2, path);
    if (result == -2) {
        WCHAR password[1024] = {0};
        INT_PTR action = DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(210), mainwin,
                                         password_dialog, (LPARAM)password);
        if (action == IDOK)
            result = hop_unlock(app, path, password);
        SecureZeroMemory(password, sizeof(password));
        if (action != IDOK)
            return;
    }
    if (!check(result))
        return;
    StringCchCopyW(source, 32768, path);
    SHAddToRecentDocs(SHARD_PATHW, source);
    recent_record(source);
    changed = FALSE;
    section = paragraph = page = cell = 0;
    refresh();
}
void edit_at_page(unsigned hit_page, double x, double y) {
    if (!apply())
        return;
    HopCaret caret;
    if (hop_hit(app, hit_page, x, y, &caret)) {
        section = caret.section;
        paragraph = caret.paragraph;
        cell = caret.cell;
        refresh();
        SetFocus(editor);
        SendMessageW(editor, EM_SETSEL, caret.utf16, caret.utf16);
    }
}
static void print_document(void) {
    if (!apply())
        return;
    unsigned pages = hop_pages(app);
    PRINTDLGW pd = {.lStructSize = sizeof(pd),
                    .hwndOwner = mainwin,
                    .nMinPage = 1,
                    .nMaxPage = (WORD)min(pages, 65535),
                    .nFromPage = 1,
                    .nToPage = (WORD)min(pages, 65535),
                    .nCopies = 1,
                    .Flags = PD_RETURNDC | PD_NOSELECTION | PD_USEDEVMODECOPIESANDCOLLATE};
    if (PrintDlgW(&pd)) {
        DOCINFOW info = {.cbSize = sizeof(info), .lpszDocName = *source ? source : L"HOP RT"};
        BOOL started = StartDocW(pd.hDC, &info) > 0, ok = started;
        RECT r = {0, 0, GetDeviceCaps(pd.hDC, HORZRES), GetDeviceCaps(pd.hDC, VERTRES)};
        unsigned first = pd.Flags & PD_PAGENUMS ? pd.nFromPage - 1 : 0;
        unsigned end = pd.Flags & PD_PAGENUMS ? pd.nToPage : pages;
        for (unsigned i = first; ok && i < end; ++i) {
            int w, h;
            const BYTE *buf = hop_bitmap(app, i, 2400, &w, &h);
            ok = buf && StartPage(pd.hDC) > 0;
            if (ok) {
                draw_print_page(pd.hDC, r, buf, w, h);
                ok = EndPage(pd.hDC) > 0;
            }
        }
        if (ok)
            ok = EndDoc(pd.hDC) > 0;
        else if (started)
            AbortDoc(pd.hDC);
        if (!ok)
            MessageBoxW(mainwin, L"인쇄를 완료하지 못했습니다.", L"HOP RT", MB_ICONERROR);
        DeleteDC(pd.hDC);
        InvalidateRect(preview, NULL, TRUE);
    }
    if (pd.hDevMode)
        GlobalFree(pd.hDevMode);
    if (pd.hDevNames)
        GlobalFree(pd.hDevNames);
}
static unsigned scalar_offset(const WCHAR *s, DWORD units) {
    unsigned n = 0;
    for (DWORD i = 0; i < units && s[i]; ++i) {
        if (s[i] >= 0xd800 && s[i] <= 0xdbff && i + 1 < units && s[i + 1] >= 0xdc00 && s[i + 1] <= 0xdfff)
            ++i;
        ++n;
    }
    return n;
}
static void formatting(int cmd) {
    DWORD a, b;
    SendMessageW(editor, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
    if (a == b) {
        MessageBoxW(mainwin, L"편집할 문단에서 글자를 선택하세요.", L"HOP RT", MB_OK);
        return;
    }
    if (pending()) {
        int n = GetWindowTextLengthW(editor);
        WCHAR *text = calloc((size_t)n + 1, sizeof(WCHAR));
        if (!text)
            return;
        GetWindowTextW(editor, text, n + 1);
        BOOL multiline = wcschr(text, L'\n') != NULL;
        free(text);
        if (!apply())
            return;
        if (multiline) {
            MessageBoxW(mainwin, L"새 문단을 선택한 다음 서식을 적용하세요.", L"HOP RT", MB_OK);
            return;
        }
    }
    const WCHAR *s = hop_text(app, section, paragraph);
    unsigned start = scalar_offset(s, a), end = scalar_offset(s, b);
    char props[512];
    if (cmd == COLOR) {
        COLORREF recent[16];
        recent_colors_load(recent);
        CHOOSECOLORW c = {.lStructSize = sizeof(c),
                          .hwndOwner = mainwin,
                          .lpCustColors = recent,
                          .Flags = CC_FULLOPEN | CC_RGBINIT};
        if (!ChooseColorW(&c))
            return;
        recent_color_record(recent, c.rgbResult);
        StringCchPrintfA(props, 512, "{\"textColor\":\"#%02x%02x%02x\"}", GetRValue(c.rgbResult),
                         GetGValue(c.rgbResult), GetBValue(c.rgbResult));
    } else if (cmd == FONT) {
        LOGFONTW lf = {0};
        CHOOSEFONTW f = {.lStructSize = sizeof(f),
                         .hwndOwner = mainwin,
                         .lpLogFont = &lf,
                         .Flags = CF_SCREENFONTS | CF_FORCEFONTEXIST};
        if (!ChooseFontW(&f))
            return;
        char name[160];
        if (!WideCharToMultiByte(CP_UTF8, 0, lf.lfFaceName, -1, name, sizeof(name), NULL, NULL))
            return;
        if (strpbrk(name, "\\\""))
            return;
        StringCchPrintfA(props, 512, "{\"fontName\":\"%s\",\"fontSize\":%d,\"bold\":%s,\"italic\":%s}", name,
                         f.iPointSize * 10, lf.lfWeight >= FW_BOLD ? "true" : "false",
                         lf.lfItalic ? "true" : "false");
    } else {
        StringCchCopyA(props, 512,
                       cmd == BOLD     ? "{\"bold\":true}"
                       : cmd == ITALIC ? "{\"italic\":true}"
                                       : "{\"bold\":false,\"italic\":false}");
    }
    if (check(hop_format(app, section, paragraph, start, end, props))) {
        changed = TRUE;
        refresh();
        SendMessageW(editor, EM_SETSEL, a, b);
    }
}
static HMENU build_menu(void) {
    HMENU bar = CreateMenu(), file = CreatePopupMenu(), edit = CreatePopupMenu(), format = CreatePopupMenu();
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"파일(&F)");
    AppendMenuW(file, 0, NEW, L"새 문서\tCtrl+N");
    AppendMenuW(file, 0, WINDOW_NEW, L"새 창\tCtrl+Shift+N");
    AppendMenuW(file, 0, OPEN, L"열기…\tCtrl+O");
    AppendMenuW(file, 0, SAVE, L"저장\tCtrl+S");
    AppendMenuW(file, 0, SAVE_AS, L"다른 이름으로 저장…\tCtrl+Shift+S");
    AppendMenuW(file, 0, PDF, L"PDF로 내보내기…");
    AppendMenuW(file, 0, PRINT, L"인쇄…\tCtrl+P");
    recent_popup = CreatePopupMenu();
    recent_menu(recent_popup);
    AppendMenuW(file, MF_POPUP, (UINT_PTR)recent_popup, L"최근 문서");
    AppendMenuW(file, 0, EXIT_APP, L"닫기");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)edit, L"편집(&E)");
    AppendMenuW(edit, 0, UNDO_DOC, L"실행 취소\tCtrl+Z");
    AppendMenuW(edit, 0, FIND_TEXT, L"찾기와 바꾸기…\tCtrl+F");
    AppendMenuW(edit, 0, FIND_NEXT, L"다음 찾기\tF3");
    AppendMenuW(edit, 0, REDO_DOC, L"다시 실행\tCtrl+Y");
    AppendMenuW(edit, 0, CUT_EDIT, L"잘라내기\tCtrl+X");
    AppendMenuW(edit, 0, COPY_EDIT, L"복사\tCtrl+C");
    AppendMenuW(edit, 0, PASTE_EDIT, L"붙여넣기\tCtrl+V");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)format, L"서식(&T)");
    AppendMenuW(format, 0, FONT, L"글꼴과 크기…");
    AppendMenuW(format, 0, BOLD, L"굵게\tCtrl+B");
    AppendMenuW(format, 0, ITALIC, L"기울임\tCtrl+I");
    AppendMenuW(format, 0, PLAIN, L"굵게 및 기울임 해제");
    AppendMenuW(format, 0, COLOR, L"글자색…");
    HMENU insert = CreatePopupMenu();
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)insert, L"삽입(&A)");
    AppendMenuW(insert, 0, TABLE, L"표…");
    AppendMenuW(insert, 0, PICTURE, L"그림…");
    AppendMenuW(insert, 0, EDIT_OBJECTS, L"수식 · 도형 · 메모…");
    HMENU view = CreatePopupMenu();
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)view, L"보기(&V)");
    AppendMenuW(view, 0, VIEW_ONE, L"한 쪽");
    AppendMenuW(view, 0, VIEW_TWO, L"두 쪽");
    AppendMenuW(view, 0, VIEW_FOUR, L"네 쪽");
    AppendMenuW(view, 0, ZOOM_IN, L"확대");
    AppendMenuW(view, 0, ZOOM_OUT, L"축소");
    AppendMenuW(view, 0, ZOOM_RESET, L"창에 맞추기");
    HMENU help = CreatePopupMenu();
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"도움말(&H)");
    AppendMenuW(help, 0, SELF_TEST, L"문서 엔진 자체 검사");
    AppendMenuW(help, 0, ABOUT, L"HOP RT 정보");
    return bar;
}
static HWND control(const WCHAR *cls, const WCHAR *label, DWORD style, int id) {
    HWND h = CreateWindowExW(0, cls, label, WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, mainwin,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)ui_font, TRUE);
    return h;
}
static void layout(int w, int h) {
    int split = w * 59 / 100, right = w - split - 16, half = right / 2;
    MoveWindow(preview, 0, 0, split, h - 46, TRUE);
    MoveWindow(page_prev, 8, h - 38, 80, 30, TRUE);
    MoveWindow(status, 94, h - 32, 100, 25, TRUE);
    MoveWindow(page_next, 200, h - 38, 80, 30, TRUE);
    MoveWindow(section_box, split + 8, 8, half - 2, 240, TRUE);
    MoveWindow(para_box, split + 8 + half, 8, half, 240, TRUE);
    MoveWindow(cell_box, split + 8, 42, right, 240, TRUE);
    MoveWindow(editor, split + 8, 80, right, h - 131, TRUE);
    MoveWindow(apply_button, split + 8, h - 43, right, 34, TRUE);
}
static INT_PTR CALLBACK table_dialog(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    if (msg == WM_INITDIALOG) {
        SetDlgItemInt(dlg, 201, 2, FALSE);
        SetDlgItemInt(dlg, 202, 2, FALSE);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    if (LOWORD(wp) == IDCANCEL) {
        EndDialog(dlg, 0);
        return TRUE;
    }
    if (LOWORD(wp) != IDOK)
        return FALSE;
    unsigned rows = GetDlgItemInt(dlg, 201, NULL, FALSE), cols = GetDlgItemInt(dlg, 202, NULL, FALSE);
    if (!rows || !cols || rows > 100 || cols > 100) {
        MessageBoxW(dlg, L"행과 열은 각각 1~100 사이여야 합니다.", L"HOP RT", MB_ICONWARNING);
        return TRUE;
    }
    EndDialog(dlg, (INT_PTR)MAKELONG(rows, cols));
    return TRUE;
}
static void insert_object(int id) {
    DWORD units = 0;
    SendMessageW(editor, EM_GETSEL, (WPARAM)&units, 0);
    if (!apply())
        return;
    unsigned offset = scalar_offset(hop_text(app, section, paragraph), units);
    int ok = 0;
    if (id == TABLE) {
        INT_PTR size = DialogBoxW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(200), mainwin, table_dialog);
        if (size <= 0)
            return;
        ok = hop_table(app, section, paragraph, offset, LOWORD(size), HIWORD(size), &paragraph);
        if (ok)
            cell = 1;
    } else {
        WCHAR path[32768] = {0};
        OPENFILENAMEW of = {.lStructSize = sizeof(of),
                            .hwndOwner = mainwin,
                            .lpstrFile = path,
                            .nMaxFile = 32768,
                            .lpstrFilter = L"PNG / JPEG\0*.png;*.jpg;*.jpeg\0\0",
                            .Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR};
        if (!GetOpenFileNameW(&of))
            return;
        ok = hop_picture(app, section, paragraph, offset, path);
    }
    if (check(ok)) {
        changed = TRUE;
        refresh();
    }
}
static WCHAR query[1024], replacement[1024];
static BOOL match_case;
static unsigned ordinal;
static INT_PTR CALLBACK search_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    if (msg == WM_INITDIALOG) {
        SetDlgItemTextW(dlg, 231, query);
        SetDlgItemTextW(dlg, 232, replacement);
        SendDlgItemMessageW(dlg, 231, EM_SETLIMITTEXT, 1023, 0);
        SendDlgItemMessageW(dlg, 232, EM_SETLIMITTEXT, 1023, 0);
        CheckDlgButton(dlg, 233, match_case ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int id = LOWORD(wp);
    if (id == IDCANCEL) { EndDialog(dlg, IDCANCEL); return TRUE; }
    if (id != IDOK && id != 234)
        return FALSE;
    WCHAR new_query[1024];
    if (!GetDlgItemTextW(dlg, 231, new_query, 1024))
        return TRUE;
    BOOL sensitive = IsDlgButtonChecked(dlg, 233) == BST_CHECKED;
    if (wcscmp(new_query, query) || sensitive != match_case)
        ordinal = 0;
    StringCchCopyW(query, 1024, new_query);
    match_case = sensitive;
    GetDlgItemTextW(dlg, 232, replacement, 1024);
    EndDialog(dlg, id);
    return TRUE;
}
static void search_document(BOOL show_dialog) {
    if (!apply())
        return;
    INT_PTR action = IDOK;
    if (show_dialog || !*query)
        action = DialogBoxW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(230), mainwin, search_proc);
    if (action == 234) {
        int count = hop_replace_all(app, query, replacement, match_case);
        if (count < 0) { check(0); return; }
        if (count) { changed = TRUE; refresh(); }
        ordinal = 0;
        WCHAR summary[64];
        StringCchPrintfW(summary, 64, L"%d곳을 바꿨습니다.", count);
        MessageBoxW(mainwin, summary, L"HOP RT", MB_OK);
    } else if (action == IDOK) {
        HopMatch result;
        int found = hop_find(app, query, match_case, ordinal, &result);
        if (found < 0) { check(0); return; }
        if (!found) {
            MessageBoxW(mainwin, L"본문과 표에서 일치하는 내용을 찾을 수 없습니다.", L"HOP RT", MB_OK);
            return;
        }
        ++ordinal;
        section = result.section;
        paragraph = result.paragraph;
        page = result.page;
        cell = result.cell;
        refresh();
        SetFocus(editor);
        SendMessageW(editor, EM_SETSEL, result.start, result.end);
    }
}
static void command(int id, int notify) {
    WCHAR path[32768] = {0};
    if (id >= RECENT_FIRST && id < RECENT_CLEAR) {
        if (recent_path(id - RECENT_FIRST, path, 32768))
            open_file(path);
        return;
    }
    switch (id) {
    case RECENT_CLEAR:
        recent_clear();
        break;
    case NEW:
        if (before_replace() && check(hop_file(app, 1, L""))) {
            *source = 0;
            section = paragraph = page = cell = 0;
            changed = FALSE;
            refresh();
        }
        break;
    case WINDOW_NEW: {
        GetModuleFileNameW(NULL, path, 32768);
        if ((INT_PTR)ShellExecuteW(mainwin, L"open", path, NULL, NULL, SW_SHOWNORMAL) <= 32)
            MessageBoxW(mainwin, L"새 창을 열 수 없습니다.", L"HOP RT", MB_ICONERROR);
        break;
    }
    case OPEN:
        if (file_dialog(path, FALSE, FALSE))
            open_file(path);
        break;
    case SAVE:
    case SAVE_AS:
        save_file(id == SAVE_AS);
        break;
    case PDF:
        if (apply() && file_dialog(path, TRUE, TRUE))
            check(hop_file(app, 4, path));
        break;
    case PRINT:
        print_document();
        break;
    case EXIT_APP:
        SendMessageW(mainwin, WM_CLOSE, 0, 0);
        break;
    case APPLY:
        apply();
        break;
    case FIND_TEXT:
    case FIND_NEXT:
        search_document(id == FIND_TEXT);
        break;
    case EDIT_OBJECTS: {
        DWORD a, b;
        SendMessageW(editor, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
        if (apply()) {
            const WCHAR *text = hop_text(app, section, paragraph);
            if (edit_objects(mainwin, app, section, paragraph, scalar_offset(text, a), scalar_offset(text, b))) {
                changed = TRUE;
                refresh();
            }
        }
        break;
    }
    case TABLE:
    case PICTURE:
        insert_object(id);
        break;
    case EDIT:
        if (notify == EN_CHANGE && !loading)
            title();
        break;
    case SEC:
    case PARA:
    case CELL:
        if (notify == CBN_SELCHANGE && !loading) {
            LRESULT sel = SendMessageW(id == SEC    ? section_box
                                       : id == PARA ? para_box
                                                    : cell_box,
                                       CB_GETCURSEL, 0, 0);
            if (!apply()) {
                SendMessageW(id == SEC    ? section_box
                             : id == PARA ? para_box
                                          : cell_box,
                             CB_SETCURSEL,
                             id == SEC    ? section
                             : id == PARA ? paragraph
                                          : cell,
                             0);
                break;
            }
            if (sel < 0)
                break;
            if (id == SEC) {
                section = (unsigned)sel;
                paragraph = cell = 0;
            } else if (id == PARA) {
                paragraph = (unsigned)sel;
                cell = 0;
            } else
                cell = (unsigned)sel;
            refresh();
        }
        break;
    case ZOOM_IN:
    case ZOOM_OUT:
    case ZOOM_RESET:
        pages_zoom(id == ZOOM_IN ? 25 : id == ZOOM_OUT ? -25 : 0);
        break;
    case VIEW_ONE:
    case VIEW_TWO:
    case VIEW_FOUR:
        if (apply()) {
            pages_layout(id == VIEW_ONE ? 1 : id == VIEW_TWO ? 2 : 4);
            refresh();
        }
        break;
    case PREV_PAGE:
    case NEXT_PAGE:
        if (!apply())
            break;
        if (id == PREV_PAGE)
            page = page >= pages_spread() ? page - pages_spread() : 0;
        if (id == NEXT_PAGE && page + pages_spread() < hop_pages(app))
            page += pages_spread();
        refresh();
        break;
    case UNDO_DOC:
    case REDO_DOC:
        if (pending() && id == UNDO_DOC && SendMessageW(editor, EM_CANUNDO, 0, 0)) {
            SendMessageW(editor, WM_UNDO, 0, 0);
            break;
        }
        if (apply() && check(hop_history(app, id == REDO_DOC))) {
            changed = TRUE;
            refresh();
        }
        break;
    case COPY_EDIT:
    case CUT_EDIT:
    case PASTE_EDIT:
        SendMessageW(editor, id == COPY_EDIT ? WM_COPY : id == CUT_EDIT ? WM_CUT : WM_PASTE, 0, 0);
        break;
    case FONT:
    case BOLD:
    case ITALIC:
    case COLOR:
    case PLAIN:
        formatting(id);
        break;
    case SELF_TEST:
        if (check(hop_smoke(app)))
            MessageBoxW(mainwin, L"HWP/HWPX, 표 편집, 렌더링, PDF, 수식, 도형, 메모 검사를 통과했습니다.", L"HOP RT", MB_OK);
        break;
    case ABOUT:
        MessageBoxW(mainwin, L"HOP RT 0.1.0\nHOP 0.5.6 / rhwp 0.9.1\nWindows ARM32", L"HOP RT", MB_OK);
        break;
    }
}
static LRESULT CALLBACK main_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        mainwin = hwnd;
        NONCLIENTMETRICSW metrics = {.cbSize = sizeof(metrics)};
        if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0))
            ui_font = CreateFontIndirectW(&metrics.lfMessageFont);
        section_box = control(L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, SEC);
        para_box = control(L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, PARA);
        cell_box = control(L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, CELL);
        editor = control(L"EDIT", NULL,
                         WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL |
                             ES_WANTRETURN,
                         EDIT);
        SendMessageW(editor, EM_SETLIMITTEXT, 8000000, 0);
        preview = control(L"HopRtPage", NULL, WS_VSCROLL | WS_HSCROLL, 0);
        apply_button = control(L"BUTTON", L"문단 편집 적용", WS_TABSTOP, APPLY);
        page_prev = control(L"BUTTON", L"이전 쪽", WS_TABSTOP, PREV_PAGE);
        page_next = control(L"BUTTON", L"다음 쪽", WS_TABSTOP, NEXT_PAGE);
        status = control(L"STATIC", NULL, SS_CENTER, 0);
        DragAcceptFiles(hwnd, TRUE);
        refresh();
        return 0;
    }
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){600, 380};
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED)
            layout(LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_COMMAND:
        command(LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_INITMENUPOPUP:
        if ((HMENU)wp == recent_popup)
            recent_menu(recent_popup);
        return 0;
    case WM_DROPFILES: {
        WCHAR path[32768];
        if (DragQueryFileW((HDROP)wp, 0, path, 32768))
            open_file(path);
        DragFinish((HDROP)wp);
        return 0;
    }
    case WM_CLOSE:
        if (before_replace())
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
int editor_run(App *state, const WCHAR *argument) {
    app = state;
    pages_initialize(state);
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW page_class = {.lpfnWndProc = pages_proc,
                            .hInstance = inst,
                            .lpszClassName = L"HopRtPage",
                            .hCursor = LoadCursorW(NULL, IDC_ARROW)};
    WNDCLASSW main_class = {.lpfnWndProc = main_proc,
                            .hInstance = inst,
                            .lpszClassName = L"HopRtEditor",
                            .hCursor = LoadCursorW(NULL, IDC_ARROW),
                            .hbrBackground = GetSysColorBrush(COLOR_BTNFACE),
                            .hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1))};
    if (!RegisterClassW(&page_class) || !RegisterClassW(&main_class))
        return 1;
    HWND hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, main_class.lpszClassName, L"HOP RT",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1000,
                                680, NULL, build_menu(), inst, NULL);
    if (!hwnd)
        return 1;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    if (*argument)
        open_file(argument);
    ACCEL keys[] = {{FCONTROL | FVIRTKEY, 'F', FIND_TEXT},
                    {FCONTROL | FVIRTKEY, 'H', FIND_TEXT},
                    {FVIRTKEY, VK_F3, FIND_NEXT},{FCONTROL | FVIRTKEY, 'N', NEW},
                    {FCONTROL | FSHIFT | FVIRTKEY, 'N', WINDOW_NEW},
                    {FCONTROL | FVIRTKEY, 'O', OPEN},
                    {FCONTROL | FVIRTKEY, 'S', SAVE},
                    {FCONTROL | FSHIFT | FVIRTKEY, 'S', SAVE_AS},
                    {FCONTROL | FVIRTKEY, 'P', PRINT},
                    {FCONTROL | FVIRTKEY, 'Z', UNDO_DOC},
                    {FCONTROL | FVIRTKEY, 'Y', REDO_DOC},
                    {FCONTROL | FVIRTKEY, 'B', BOLD},
                    {FCONTROL | FVIRTKEY, 'I', ITALIC}};
    HACCEL accel = CreateAcceleratorTableW(keys, sizeof(keys) / sizeof(*keys));
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (TranslateAcceleratorW(hwnd, accel, &m))
            continue;
        if (m.message == WM_KEYDOWN && m.wParam == VK_TAB) {
            HWND next = GetNextDlgTabItem(hwnd, GetFocus(), GetKeyState(VK_SHIFT) < 0);
            if (next)
                SetFocus(next);
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    DestroyAcceleratorTable(accel);
    if (ui_font)
        DeleteObject(ui_font);
    return (int)m.wParam;
}
