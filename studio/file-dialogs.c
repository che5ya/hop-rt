/* HOP supplies the document bytes. Only a Windows file dialog can grant a path. */
#define WIN32_LEAN_AND_MEAN
#include "file-dialogs.h"
#include <commdlg.h>
#include <objbase.h>
#include <stdlib.h>
#include <string.h>
#include <strsafe.h>
#include <wchar.h>

typedef struct SelectedFile {
    WCHAR path[MAX_PATH];
    char key[33];
    SRWLOCK writer;
    struct SelectedFile *next;
} SelectedFile;
static SelectedFile *files;
static SRWLOCK files_lock = SRWLOCK_INIT;
static volatile LONG picking;

static BOOL field(const char *p, const char *end, const char *name, char *out, size_t cap) {
    size_t n = strlen(name);
    BOOL found = FALSE;
    while (p < end) {
        const char *next = strstr(p, "\r\n");
        if (!next || next > end)
            return FALSE;
        if ((size_t)(next - p) > n && !_strnicmp(p, name, n) && p[n] == ':') {
            const char *val = p + n + 1;
            while (val < next && (*val == ' ' || *val == '\t'))
                ++val;
            size_t len = (size_t)(next - val);
            if (found || len >= cap)
                return FALSE;
            memcpy(out, val, len);
            out[len] = 0;
            found = TRUE;
        }
        p = next + 2;
    }
    return found;
}

static SelectedFile *remember_file(const WCHAR *path) {
    AcquireSRWLockExclusive(&files_lock);
    SelectedFile *f = files;
    while (f && _wcsicmp(f->path, path))
        f = f->next;
    if (!f) {
        GUID guid;
        if (SUCCEEDED(CoCreateGuid(&guid)))
            f = calloc(1, sizeof(*f));
        if (f) {
            static const char digits[] = "0123456789abcdef";
            const BYTE *bytes = (const BYTE *)&guid;
            for (size_t i = 0; i < sizeof(guid); ++i) {
                f->key[2 * i] = digits[bytes[i] >> 4];
                f->key[2 * i + 1] = digits[bytes[i] & 15];
            }
            StringCchCopyW(f->path, ARRAYSIZE(f->path), path);
            f->next = files;
            files = f;
        }
    }
    ReleaseSRWLockExclusive(&files_lock);
    return f;
}

BOOL remember_launch_path(const WCHAR *path, char key[33]) {
    WCHAR absolute[MAX_PATH];
    DWORD n = GetFullPathNameW(path, ARRAYSIZE(absolute), absolute, NULL);
    SelectedFile *f = n && n < ARRAYSIZE(absolute) ? remember_file(absolute) : NULL;
    return f && SUCCEEDED(StringCchCopyA(key, 33, f->key));
}

static SelectedFile *find_file(const char *key) {
    AcquireSRWLockShared(&files_lock);
    SelectedFile *f = files;
    while (f && strcmp(f->key, key))
        f = f->next;
    ReleaseSRWLockShared(&files_lock);
    return f;
}

static void pick(SOCKET s, BOOL pdf, const WCHAR *extension, const char *body, DWORD length) {
    WCHAR path[MAX_PATH] = {0};
    if (extension && length) {
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, body, (int)length, path,
                                 ARRAYSIZE(path) - 1) ||
            wcslen(path) == 0 || wcspbrk(path, L"\\/:*?\"<>|") || memchr(body, 0, length)) {
            headers(s, "400 Bad Request", "text/plain", 0, "");
            return;
        }
    }
    if (InterlockedCompareExchange(&picking, 1, 0)) {
        headers(s, "409 Conflict", "text/plain", 0, "");
        return;
    }
    HRESULT initialized = OleInitialize(NULL);
    OPENFILENAMEW dialog = {.lStructSize = sizeof(dialog),
                            .lpstrFile = path,
                            .nMaxFile = ARRAYSIZE(path),
                            .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY};
    WCHAR owner_class[64];
    HWND active = GetForegroundWindow();
    if (active && GetClassNameW(active, owner_class, ARRAYSIZE(owner_class)) &&
        !wcscmp(owner_class, L"Chrome_WidgetWin_1"))
        dialog.hwndOwner = active;
    WCHAR filter[64] = {0};
    if (extension) {
        dialog.lpstrDefExt = extension;
        dialog.Flags |= OFN_OVERWRITEPROMPT;
        StringCchPrintfW(filter, ARRAYSIZE(filter), L"*.%ls", extension);
        WCHAR *pattern = filter + wcslen(filter) + 1;
        StringCchCopyW(pattern, ARRAYSIZE(filter) - (pattern - filter), filter);
        dialog.lpstrFilter = filter;
    } else {
        dialog.Flags |= OFN_FILEMUSTEXIST;
        dialog.lpstrFilter = pdf ? L"HWP / HWPX / HML / PDF\0*.hwp;*.hwpx;*.hml;*.pdf\0"
                                 : L"HWP / HWPX / HML\0*.hwp;*.hwpx;*.hml\0";
    }
    BOOL ok = extension ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    DWORD error = ok ? 0 : CommDlgExtendedError();
    if (SUCCEEDED(initialized))
        OleUninitialize();
    InterlockedExchange(&picking, 0);
    if (!ok) {
        headers(s, error ? "500 Dialog Error" : "204 No Content", "text/plain", 0, "");
        return;
    }
    const WCHAR *dot = wcsrchr(path, L'.');
    if (!dot || (extension ? _wcsicmp(dot + 1, extension) != 0
                           : (_wcsicmp(dot, L".hwp") && _wcsicmp(dot, L".hwpx") && _wcsicmp(dot, L".hml") &&
                              (!pdf || _wcsicmp(dot, L".pdf"))))) {
        headers(s, "422 Invalid Extension", "text/plain", 0, "");
        return;
    }
    SelectedFile *f = remember_file(path);
    const WCHAR *base = wcsrchr(path, L'\\');
    char utf8[1024], response[1080];
    if (!f || !WideCharToMultiByte(CP_UTF8, 0, base ? base + 1 : path, -1, utf8, sizeof(utf8), NULL, NULL) ||
        FAILED(StringCchPrintfA(response, ARRAYSIZE(response), "%s\n%s", f->key, utf8))) {
        headers(s, "500 File Error", "text/plain", 0, "");
        return;
    }
    DWORD n = (DWORD)strlen(response);
    if (headers(s, "200 OK", "text/plain; charset=utf-8", n, ""))
        send_all(s, response, (int)n);
}

static void read_file(SOCKET s, const SelectedFile *f) {
    HANDLE h = CreateFileW(f->path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER bytes;
    if (h == INVALID_HANDLE_VALUE || GetFileType(h) != FILE_TYPE_DISK || !GetFileSizeEx(h, &bytes) ||
        bytes.QuadPart > 0x7fffffff) {
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        headers(s, "409 Cannot Read", "text/plain", 0, "");
        return;
    }
    if (headers(s, "200 OK", "application/octet-stream", (DWORD)bytes.QuadPart, "")) {
        char block[32768];
        DWORD n;
        while (ReadFile(h, block, sizeof(block), &n, NULL) && n && send_all(s, block, (int)n)) {
        }
    }
    CloseHandle(h);
}

/* Stage beside the selected file. A short body or full disk leaves the original intact. */
static BOOL write_file(SOCKET s, const SelectedFile *f, DWORD length, const char *initial, int count) {
    WCHAR dir[MAX_PATH], temp[MAX_PATH];
    StringCchCopyW(dir, ARRAYSIZE(dir), f->path);
    WCHAR *slash = wcsrchr(dir, L'\\');
    if (!slash || !length || (DWORD)count > length)
        return FALSE;
    slash[1] = 0;
    if (!GetTempFileNameW(dir, L"hop", 0, temp))
        return FALSE;
    HANDLE out = CreateFileW(temp, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    BOOL ok = out != INVALID_HANDLE_VALUE;
    DWORD seen = 0;
    char block[32768];
    const char *data = initial;
    while (ok && seen < length) {
        if (!count) {
            count = recv(s, block, (int)min(sizeof(block), length - seen), 0);
            if (count <= 0) {
                ok = FALSE;
                break;
            }
            data = block;
        }
        DWORD written = 0;
        ok = WriteFile(out, data, (DWORD)count, &written, NULL) && written == (DWORD)count;
        seen += written;
        count = 0;
    }
    if (ok)
        ok = FlushFileBuffers(out);
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    if (ok) {
        if (GetFileAttributesW(f->path) != INVALID_FILE_ATTRIBUTES)
            ok = ReplaceFileW(f->path, temp, NULL, 0, NULL, NULL);
        else
            ok = MoveFileExW(temp, f->path, MOVEFILE_WRITE_THROUGH);
    }
    if (!ok)
        DeleteFileW(temp);
    return ok;
}

void serve_file_request(SOCKET s, const char *path, const char *fields, const char *end, const char *body,
                        int received, const char *authority) {
    char origin[96], expected[80], marker[8], size[16];
    StringCchPrintfA(expected, ARRAYSIZE(expected), "http://%s", authority);
    if (!field(fields, end, "Origin", origin, sizeof(origin)) || strcmp(origin, expected) ||
        !field(fields, end, "X-HOP-RT", marker, sizeof(marker)) || strcmp(marker, "1")) {
        headers(s, "403 Forbidden", "text/plain", 0, "");
        return;
    }
    if (!field(fields, end, "Content-Length", size, sizeof(size)) || !*size ||
        strspn(size, "0123456789") != strlen(size) || strlen(size) > 10 ||
        strtoull(size, NULL, 10) > 0x7fffffff) {
        headers(s, "400 Bad Request", "text/plain", 0, "");
        return;
    }
    DWORD length = (DWORD)strtoul(size, NULL, 10);
    if (!strncmp(path, "pick/", 5)) {
        const WCHAR *ext = NULL;
        if (!strcmp(path, "pick/hwp"))
            ext = L"hwp";
        else if (!strcmp(path, "pick/hwpx"))
            ext = L"hwpx";
        else if (!strcmp(path, "pick/hml"))
            ext = L"hml";
        else if (strcmp(path, "pick/open") && strcmp(path, "pick/open-pdf")) {
            headers(s, "404 Not Found", "text/plain", 0, "");
            return;
        }
        char name[1024];
        if (length >= sizeof(name) || (DWORD)received > length) {
            headers(s, "400 Bad Request", "text/plain", 0, "");
            return;
        }
        memcpy(name, body, received);
        while ((DWORD)received < length) {
            int n = recv(s, name + received, (int)length - received, 0);
            if (n <= 0)
                return;
            received += n;
        }
        pick(s, !strcmp(path, "pick/open-pdf"), ext, name, length);
        return;
    }
    BOOL write = !strncmp(path, "write/", 6);
    if (!write && strncmp(path, "read/", 5)) {
        headers(s, "404 Not Found", "text/plain", 0, "");
        return;
    }
    SelectedFile *f = find_file(path + (write ? 6 : 5));
    if (!f) {
        headers(s, "404 Not Found", "text/plain", 0, "");
        return;
    }
    if (!write) {
        read_file(s, f);
        return;
    }
    if (!TryAcquireSRWLockExclusive(&f->writer)) {
        headers(s, "409 Busy", "text/plain", 0, "");
        return;
    }
    BOOL ok = write_file(s, f, length, body, received);
    ReleaseSRWLockExclusive(&f->writer);
    headers(s, ok ? "200 OK" : "409 Cannot Save", "text/plain", 0, "");
}
