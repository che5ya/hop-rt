// Run in a scratch directory on the target with HOP.exe and a copy of
// rhwp's saved/blank2010.hwp. The input file stays untouched.
#define UNICODE
#define _UNICODE
#include <stdio.h>
#include <wchar.h>
#include <windows.h>

static HWND editor_window(DWORD pid) {
    HWND w = NULL;
    while ((w = FindWindowExW(NULL, w, L"HopRtEditor", NULL))) {
        DWORD owner = 0;
        GetWindowThreadProcessId(w, &owner);
        if (owner == pid)
            return w;
    }
    return NULL;
}
static BOOL launch(const WCHAR *file, PROCESS_INFORMATION *proc, HWND *window) {
    STARTUPINFOW si = {.cb = sizeof(si)};
    WCHAR cmd[512];
    swprintf(cmd, 512, L"\"HOP.exe\" \"%ls\"", file);
    if (!CreateProcessW(L"HOP.exe", cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, proc))
        return FALSE;
    for (int i = 0; i < 1200; ++i) {
        if (WaitForSingleObject(proc->hProcess, 0) != WAIT_TIMEOUT)
            return FALSE;
        HWND w = editor_window(proc->dwProcessId);
        WCHAR title[512] = {0};
        if (w && GetWindowTextW(w, title, 512) && wcsstr(title, file)) {
            *window = w;
            return TRUE;
        }
        Sleep(250);
    }
    return FALSE;
}
static BOOL close_editor(PROCESS_INFORMATION *proc, HWND w) {
    PostMessageW(w, WM_CLOSE, 0, 0);
    BOOL ok = WaitForSingleObject(proc->hProcess, 60000) == WAIT_OBJECT_0;
    CloseHandle(proc->hThread);
    CloseHandle(proc->hProcess);
    return ok;
}
static BOOL shortcut(HWND w, WORD modifier, WORD key) {
    SetForegroundWindow(w);
    INPUT keys[4] = {0};
    WORD codes[] = {modifier, key, key, modifier};
    for (int i = 0; i < 4; ++i) {
        keys[i].type = INPUT_KEYBOARD;
        keys[i].ki.wVk = codes[i];
        keys[i].ki.dwFlags = i >= 2 ? KEYEVENTF_KEYUP : 0;
    }
    return GetForegroundWindow() == w && SendInput(4, keys, sizeof(INPUT)) == 4;
}

static BOOL find_korean(HWND window, HWND editor) {
    if (!shortcut(window, VK_CONTROL, 'F'))
        return FALSE;
    HWND dialog = NULL;
    for (int i = 0; i < 240 && !dialog; ++i) {
        HWND candidate = FindWindowW(L"#32770", L"찾기와 바꾸기");
        if (candidate && GetWindow(candidate, GW_OWNER) == window)
            dialog = candidate;
        else
            Sleep(250);
    }
    if (!dialog)
        return FALSE;
    SendMessageW(GetDlgItem(dialog, 231), WM_SETTEXT, 0, (LPARAM)L"한글");
    PostMessageW(dialog, WM_COMMAND, IDOK, 0);
    for (int i = 0; i < 240; ++i) {
        DWORD result = (DWORD)SendMessageW(editor, EM_GETSEL, 0, 0);
        if (LOWORD(result) == wcslen(L"Surface RT ") && HIWORD(result) == wcslen(L"Surface RT 한글"))
            return TRUE;
        Sleep(250);
    }
    return FALSE;
}
int main(void) {
    const WCHAR *fixture = L"blank2010.hwp", *copy = L"gui-test.hwp";
    const WCHAR *text = L"Surface RT 한글 \U0001F408";
    if (!CopyFileW(fixture, copy, TRUE)) {
        puts("FAIL: use a fresh scratch directory with blank2010.hwp");
        return 1;
    }
    PROCESS_INFORMATION proc;
    HWND w;
    if (!launch(copy, &proc, &w)) {
        puts("FAIL: open document from command line");
        return 2;
    }
    HWND edit = FindWindowExW(w, NULL, L"Edit", NULL);
    if (!edit) {
        puts("FAIL: missing paragraph editor");
        return 3;
    }
    SendMessageW(edit, EM_SETSEL, 0, -1);
    SendMessageW(edit, EM_REPLACESEL, TRUE, (LPARAM)text);
    if (!shortcut(w, VK_CONTROL, 'S')) {
        puts("FAIL: send Ctrl+S to the editor");
        return 4;
    }
    BOOL saved = FALSE;
    for (int i = 0; i < 240; ++i) {
        WCHAR title[512];
        if (GetWindowTextW(w, title, 512) && title[0] != L'*') {
            saved = TRUE;
            break;
        }
        Sleep(250);
    }
    if (!saved) {
        puts("FAIL: save did not clear the modified indicator");
        return 4;
    }
    if (!close_editor(&proc, w)) {
        puts("FAIL: save and close");
        return 4;
    }
    if (!launch(copy, &proc, &w)) {
        puts("FAIL: reopen saved HWP");
        return 5;
    }
    WCHAR actual[200] = {0};
    edit = FindWindowExW(w, NULL, L"Edit", NULL);
    SendMessageW(edit, WM_GETTEXT, 200, (LPARAM)actual);
    if (wcscmp(text, actual)) {
        puts("FAIL: reopened text differs");
        return 6;
    }
    if (!find_korean(w, edit)) {
        puts("FAIL: Ctrl+F did not select the Korean text");
        return 7;
    }
    if (!close_editor(&proc, w))
        return 8;
    puts("PASS: Win32 open, Unicode edit, Save, close, reopen, Ctrl+F");
    return 0;
}
