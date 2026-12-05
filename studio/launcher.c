#define WIN32_LEAN_AND_MEAN
#define _UNICODE
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <strsafe.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "file-dialogs.h"

/* The Thumb-2 V8 baseline compiler traps while laying out even a one-page
   HWP. The optimizing compiler renders and edits the same document. */
#ifdef HOP_THUMB2_RUNTIME
#define HOP_WASM_OPTIONS L"--js-flags=--no-liftoff "
#else
#define HOP_WASM_OPTIONS L""
#endif

typedef struct {
    const char *path, *mime;
    int id;
} Asset;
#include "studio-assets.h"

static char authority[32], document_route[64], document_name[4096], launch_file_key[33];
static HANDLE document = INVALID_HANDLE_VALUE, slots;
static DWORD document_size;
static volatile LONG document_claimed;

BOOL send_all(SOCKET s, const char *data, int length) {
    while (length > 0) {
        int sent = send(s, data, min(length, 65536), 0);
        if (sent <= 0)
            return FALSE;
        data += sent;
        length -= sent;
    }
    return TRUE;
}

BOOL headers(SOCKET s, const char *status, const char *type, DWORD size, const char *extra) {
    char buf[5500];
    if (FAILED(StringCchPrintfA(
            buf, ARRAYSIZE(buf),
            "HTTP/1.1 %s\r\nConnection: close\r\nContent-Type: %s\r\nContent-Length: %lu\r\n"
            "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
            "Referrer-Policy: no-referrer\r\nX-Frame-Options: SAMEORIGIN\r\n%s\r\n",
            status, type, size, extra)))
        return FALSE;
    return send_all(s, buf, (int)strlen(buf));
}

static void respond(SOCKET s) {
    char buf[12288];
    int length = 0;
    while (length < (int)sizeof(buf) - 1) {
        int n = recv(s, buf + length, (int)sizeof(buf) - 1 - length, 0);
        if (n <= 0)
            return;
        length += n;
        buf[length] = 0;
        if (strstr(buf, "\r\n\r\n"))
            break;
    }
    const char *body = strstr(buf, "\r\n\r\n");
    if (!body)
        return;
    char *method = buf, *path = strchr(buf, ' ');
    if (!path)
        return;
    *path++ = 0;
    char *version = strchr(path, ' ');
    if (!version)
        return;
    *version++ = 0;
    char *line = strstr(version, "\r\n");
    BOOL host = FALSE, head = !strcmp(method, "HEAD");
    while (line && line[2] && line[2] != '\r') {
        line += 2;
        char *end = strstr(line, "\r\n");
        if (!end)
            return;
        if (!_strnicmp(line, "Host:", 5)) {
            char *value = line + 5;
            while (*value == ' ' || *value == '\t')
                ++value;
            host = end - value == (int)strlen(authority) && !strncmp(value, authority, end - value);
        }
        line = end;
    }
    if (host && !strcmp(method, "POST") && !strncmp(path,"/rt-files/",10)) {
        const char *fields = strstr(version,"\r\n") + 2;
        serve_file_request(s,path+10,fields,body+2,body+4,(int)(buf+length-body-4),authority);
        return;
    }
    if (!host || (!head && strcmp(method, "GET"))) {
        headers(s, "403 Forbidden", "text/plain", 0, "");
        return;
    }
    if (document != INVALID_HANDLE_VALUE && !strcmp(path, document_route) && !head &&
        !InterlockedCompareExchange(&document_claimed, 1, 0)) {
        char name_header[4200], chunk[32768];
        StringCchPrintfA(name_header, ARRAYSIZE(name_header), "X-HOP-Filename: %s\r\nX-HOP-File-Key: %s\r\n",
                         document_name, launch_file_key);
        if (headers(s, "200 OK", "application/octet-stream", document_size, name_header)) {
            DWORD bytes;
            while (ReadFile(document, chunk, sizeof(chunk), &bytes, NULL) && bytes)
                if (!send_all(s, chunk, (int)bytes))
                    break;
        }
        CloseHandle(document);
        return;
    }
    char *query = strchr(path, '?');
    if (query)
        *query = 0;
    if (!strcmp(path, "/"))
        path = "/index.html";
    for (size_t i = 0; i < ARRAYSIZE(assets); ++i) {
        if (strcmp(path, assets[i].path))
            continue;
        HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(assets[i].id), RT_RCDATA);
        HGLOBAL mem = res ? LoadResource(NULL, res) : NULL;
        const char *bytes = mem ? LockResource(mem) : NULL;
        if (!bytes)
            break;
        DWORD size = SizeofResource(NULL, res);
        if (headers(s, "200 OK", assets[i].mime, size, "") && !head)
            send_all(s, bytes, (int)size);
        return;
    }
    headers(s, "404 Not Found", "text/plain", 0, "");
}

static DWORD WINAPI request_thread(void *socket_value) {
    SOCKET s = (SOCKET)(UINT_PTR)socket_value;
    DWORD timeout = 6000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&timeout, sizeof(timeout));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char *)&timeout, sizeof(timeout));
    respond(s);
    closesocket(s);
    ReleaseSemaphore(slots, 1, NULL);
    return 0;
}

/* Serve only packaged resources and the one HWP/HWPX explicitly passed by Explorer. */
static BOOL open_document(const WCHAR *file) {
    const WCHAR *ext = wcsrchr(file, L'.');
    if (!ext || (_wcsicmp(ext, L".hwp") && _wcsicmp(ext, L".hwpx")))
        return FALSE;
    document = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size;
    if (document == INVALID_HANDLE_VALUE || GetFileType(document) != FILE_TYPE_DISK ||
        !GetFileSizeEx(document, &size) || size.QuadPart > (128LL << 20))
        return FALSE;
    document_size = (DWORD)size.QuadPart;
    remember_launch_path(file, launch_file_key);
    const WCHAR *base = file;
    for (const WCHAR *p = file; *p; ++p)
        if (*p == L'\\' || *p == L'/')
            base = p + 1;
    char utf8[1024];
    int n = WideCharToMultiByte(CP_UTF8, 0, base, -1, utf8, sizeof(utf8), NULL, NULL);
    if (n <= 1)
        return FALSE;
    const char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < n - 1; ++i) {
        unsigned b = (unsigned char)utf8[i];
        document_name[i * 3] = '%';
        document_name[i * 3 + 1] = hex[b >> 4];
        document_name[i * 3 + 2] = hex[b & 15];
    }
    GUID key;
    if (FAILED(CoCreateGuid(&key)))
        return FALSE;
    StringCchCopyA(document_route, ARRAYSIZE(document_route), "/open/");
    const BYTE *id = (const BYTE *)&key;
    for (unsigned i = 0; i < sizeof(key); ++i) {
        document_route[6 + 2 * i] = hex[id[i] >> 4];
        document_route[7 + 2 * i] = hex[id[i] & 15];
    }
    return TRUE;
}

static int fail(const WCHAR *message) {
    MessageBoxW(NULL, message, L"HOP Studio RT", MB_OK | MB_ICONERROR);
    return 1;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR args, int show) {
    (void)inst;
    (void)prev;
    (void)args;
    (void)show;
    int argc = 0;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc > 2 || (argc == 2 && !open_document(argv[1])))
        return fail(L"열 수 있는 HWP 또는 HWPX 파일 하나를 선택하세요 (최대 128 MiB).");
    LocalFree(argv);

    WCHAR exe[32768], local[MAX_PATH], cmd[32768];
    DWORD chars = GetModuleFileNameW(NULL, exe, ARRAYSIZE(exe));
    if (!chars || chars >= ARRAYSIZE(exe) || !wcsrchr(exe, L'\\'))
        return 1;
    *wcsrchr(exe, L'\\') = 0;
    if (FAILED(StringCchCatW(exe, ARRAYSIZE(exe), L"\\runtime\\venetium.exe")) ||
        GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES)
        return fail(
            L"실행 폴더의 runtime\\venetium.exe를 찾을 수 없습니다. HOP Studio RT를 다시 설치하세요.");
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, local)))
        return 1;
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data))
        return fail(L"로컬 문서 창을 열 수 없습니다.");
    SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    BOOL exclusive = TRUE;
    if (server == INVALID_SOCKET ||
        setsockopt(server, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&exclusive, sizeof(exclusive)))
        return fail(L"로컬 문서 창을 준비할 수 없습니다.");
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    unsigned port;
    for (port = 37920; port < 37952; ++port) {
        addr.sin_port = htons((u_short)port);
        if (!bind(server, (struct sockaddr *)&addr, sizeof(addr)))
            break;
    }
    if (port == 37952 || listen(server, 16) || !(slots = CreateSemaphoreW(NULL, 16, 16, NULL)))
        return fail(L"사용할 수 있는 로컬 문서 창이 없습니다.");
    StringCchPrintfA(authority, ARRAYSIZE(authority), "127.0.0.1:%u", port);
    WCHAR token[48] = {0};
    if (*document_route)
        MultiByteToWideChar(CP_UTF8, 0, document_route + 6, -1, token, ARRAYSIZE(token));
    if (FAILED(StringCchPrintfW(cmd, ARRAYSIZE(cmd),
                                L"\"%ls\" --no-first-run --no-default-browser-check "
                                L"--disable-background-mode --disable-venetium-update-check "
                                HOP_WASM_OPTIONS
                                L"--user-data-dir=\"%ls\\HOP Studio RT\\Profile-%u\" "
                                L"--app=\"http://127.0.0.1:%u/?rt=1%ls%ls\"",
                                exe, local, port, port, *token ? L"#open=" : L"", token)))
        return 1;
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION proc;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &proc))
        return fail(L"ARM32 런타임을 실행할 수 없습니다. 설치 파일의 대상 Windows 버전을 확인하세요.");
    CloseHandle(proc.hThread);
    while (WaitForSingleObject(proc.hProcess, 0) == WAIT_TIMEOUT) {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(server, &read_set);
        struct timeval tick = {0, 250000};
        if (select(0, &read_set, NULL, NULL, &tick) <= 0)
            continue;
        SOCKET s = accept(server, NULL, NULL);
        if (s == INVALID_SOCKET)
            continue;
        if (WaitForSingleObject(slots, 0) != WAIT_OBJECT_0) {
            closesocket(s);
            continue;
        }
        HANDLE thread = CreateThread(NULL, 0, request_thread, (void *)(UINT_PTR)s, 0, NULL);
        if (thread)
            CloseHandle(thread);
        else {
            closesocket(s);
            ReleaseSemaphore(slots, 1, NULL);
        }
    }
    DWORD result = 1;
    GetExitCodeProcess(proc.hProcess, &result);
    closesocket(server);
    CloseHandle(proc.hProcess);
    if (result) {
        WCHAR message[240];
        StringCchPrintfW(message, ARRAYSIZE(message),
                         L"문서 창을 실행하던 ARM32 런타임이 종료되었습니다 (코드 %lu). 설치 파일의 대상 "
                         L"Windows 버전을 확인하세요.",
                         result);
        fail(message);
    }
    return (int)result;
}
