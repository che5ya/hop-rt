#pragma once
#include <windows.h>
#include <winsock2.h>

BOOL send_all(SOCKET s, const char *data, int length);
BOOL headers(SOCKET s, const char *status, const char *type, DWORD size, const char *extra);
BOOL remember_launch_path(const WCHAR *path, char key[33]);
void serve_file_request(SOCKET s, const char *path, const char *fields, const char *end, const char *body,
                        int received, const char *authority);
