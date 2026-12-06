/* String and path helpers; there is no C runtime. */
#include "launcher.h"

void str_copy(WCHAR *dst, const WCHAR *src, int cap)
{
    lstrcpynW(dst, src ? src : L"", cap);
}

void str_append(WCHAR *dst, const WCHAR *src, int cap)
{
    int used = lstrlenW(dst);
    if (used < cap - 1)
        lstrcpynW(dst + used, src, cap - used);
}

static void lower_copy(WCHAR *dst, const WCHAR *src, int cap)
{
    str_copy(dst, src, cap);
    CharLowerBuffW(dst, lstrlenW(dst));
}

int str_contains_i(const WCHAR *haystack, const WCHAR *needle)
{
    WCHAR h[1024], n[256];
    lower_copy(h, haystack, 1024);
    lower_copy(n, needle, 256);
    int hl = lstrlenW(h), nl = lstrlenW(n);
    for (int i = 0; i + nl <= hl; i++) {
        int j = 0;
        while (j < nl && h[i + j] == n[j])
            j++;
        if (j == nl)
            return 1;
    }
    return 0;
}

int str_ends_with_i(const WCHAR *s, const WCHAR *suffix)
{
    int sl = lstrlenW(s), xl = lstrlenW(suffix);
    return sl >= xl && lstrcmpiW(s + sl - xl, suffix) == 0;
}

int str_same_i(const WCHAR *a, const WCHAR *b)
{
    return lstrcmpiW(a, b) == 0;
}

void path_join(WCHAR *dst, const WCHAR *dir, const WCHAR *name)
{
    WCHAR joined[MAX_PATH];
    str_copy(joined, dir, MAX_PATH);
    int length = lstrlenW(joined);
    if (length && joined[length - 1] != '\\')
        str_append(joined, L"\\", MAX_PATH);
    str_append(joined, name, MAX_PATH);
    str_copy(dst, joined, MAX_PATH);
}

/* "D:\Games\War" -> "D:\Games"; "D:\Games" -> "D:\"; 0 at "D:\". */
int path_parent(WCHAR *path)
{
    path_trim(path);
    int i = lstrlenW(path) - 1;
    while (i >= 0 && path[i] != '\\')
        i--;
    if (i < 0 || (i == 2 && path[1] == ':' && path[3] == 0))
        return 0;
    if (i == 2 && path[1] == ':')
        path[3] = 0;
    else
        path[i] = 0;
    return 1;
}

void path_trim(WCHAR *path)
{
    int length = lstrlenW(path);
    while (length > 3 && path[length - 1] == '\\')
        path[--length] = 0;
}

int path_is_dir(const WCHAR *path)
{
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

int path_is_file(const WCHAR *path)
{
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

int read_file(const WCHAR *path, char *buffer, int cap)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return -1;
    DWORD size = GetFileSize(file, NULL), got = 0;
    int ok = size != INVALID_FILE_SIZE && size < (DWORD)cap && ReadFile(file, buffer, size, &got, NULL);
    CloseHandle(file);
    if (!ok)
        return -1;
    buffer[got] = 0;
    return (int)got;
}

int file_replace(const WCHAR *path, const void *data, int size)
{
    WCHAR temp[MAX_PATH];
    if (lstrlenW(path) + 4 >= MAX_PATH)
        return 0;
    str_copy(temp, path, MAX_PATH);
    str_append(temp, L".tmp", MAX_PATH);
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    DWORD written = 0;
    int ok = WriteFile(file, data, size, &written, NULL) && written == (DWORD)size && FlushFileBuffers(file);
    CloseHandle(file);
    ok = ok && MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok)
        DeleteFileW(temp);
    return ok;
}

void utf8_to_wide(const char *text, WCHAR *out, int cap)
{
    if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, out, cap))
        out[0] = 0;
    out[cap - 1] = 0;
}
