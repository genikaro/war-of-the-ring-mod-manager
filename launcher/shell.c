/* Windows shell pieces: the Explorer folder and file pickers, reading shortcuts, opening folders. */
#define COBJMACROS
#include "launcher.h"
#include <shobjidl.h>
#include <shellapi.h>

/* Own copies of the GUIDs, so no uuid library is needed. */
static const GUID clsid_file_open_dialog = {0xDC1C5A9C, 0xE88A, 0x4DDE, {0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7}};
static const GUID iid_file_open_dialog = {0xD57C7288, 0xD4AD, 0x4768, {0xBE, 0x02, 0x9D, 0x96, 0x95, 0x32, 0xD9, 0x60}};
static const GUID clsid_file_save_dialog = {0xC0B4E2F3, 0xBA21, 0x4773, {0x8D, 0xBA, 0x33, 0x5E, 0xC9, 0x46, 0xEB, 0x8B}};
static const GUID iid_file_save_dialog = {0x84BCCD23, 0x5FDE, 0x4CDB, {0xAE, 0xA4, 0xAF, 0x64, 0xB8, 0x3D, 0x78, 0xAB}};
static const GUID iid_shell_item = {0x43826D1E, 0xE718, 0x42EE, {0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE}};
static const GUID clsid_shell_link = {0x00021401, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_shell_link = {0x000214F9, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_persist_file = {0x0000010B, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

int shell_pick_folder(HWND owner, const WCHAR *title, const WCHAR *start, WCHAR *out)
{
    IFileOpenDialog *dialog = NULL;
    int picked = 0;
    if (FAILED(CoCreateInstance(&clsid_file_open_dialog, NULL, CLSCTX_INPROC_SERVER,
                                &iid_file_open_dialog, (void **)&dialog)))
        return 0;
    FILEOPENDIALOGOPTIONS options = 0;
    IFileOpenDialog_GetOptions(dialog, &options);
    IFileOpenDialog_SetOptions(dialog, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    IFileOpenDialog_SetTitle(dialog, title);
    IShellItem *folder = NULL;
    if (start && start[0] && path_is_dir(start) &&
        SUCCEEDED(SHCreateItemFromParsingName(start, NULL, &iid_shell_item, (void **)&folder))) {
        IFileOpenDialog_SetFolder(dialog, folder);
        IShellItem_Release(folder);
    }
    IShellItem *result = NULL;
    if (SUCCEEDED(IFileOpenDialog_Show(dialog, owner)) &&
        SUCCEEDED(IFileOpenDialog_GetResult(dialog, &result))) {
        WCHAR *path = NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(result, SIGDN_FILESYSPATH, &path))) {
            str_copy(out, path, MAX_PATH);
            CoTaskMemFree(path);
            picked = 1;
        }
        IShellItem_Release(result);
    }
    IFileOpenDialog_Release(dialog);
    return picked;
}

/* The open and save dialogs are both an IFileDialog, which their own interfaces begin with. */
int shell_pick_file(HWND owner, int save, const WCHAR *type, const WCHAR *ext, const WCHAR *name, WCHAR *out)
{
    IFileDialog *dialog = NULL;
    int picked = 0;
    if (FAILED(CoCreateInstance(save ? &clsid_file_save_dialog : &clsid_file_open_dialog, NULL, CLSCTX_INPROC_SERVER,
                                save ? &iid_file_save_dialog : &iid_file_open_dialog, (void **)&dialog)))
        return 0;
    WCHAR pattern[16] = L"*.";
    str_append(pattern, ext, 16);
    COMDLG_FILTERSPEC types[1] = {{type, pattern}};
    IFileDialog_SetFileTypes(dialog, 1, types);
    IFileDialog_SetDefaultExtension(dialog, ext);
    FILEOPENDIALOGOPTIONS options = 0;
    IFileDialog_GetOptions(dialog, &options);
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST);
    IFileDialog_SetOptions(dialog, options);
    if (save && name && name[0])
        IFileDialog_SetFileName(dialog, name);
    IShellItem *result = NULL;
    if (SUCCEEDED(IFileDialog_Show(dialog, owner)) && SUCCEEDED(IFileDialog_GetResult(dialog, &result))) {
        WCHAR *path = NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(result, SIGDN_FILESYSPATH, &path))) {
            str_copy(out, path, MAX_PATH);
            CoTaskMemFree(path);
            picked = 1;
        }
        IShellItem_Release(result);
    }
    IFileDialog_Release(dialog);
    return picked;
}

int shell_resolve_link(const WCHAR *link, WCHAR *out)
{
    IShellLinkW *shortcut = NULL;
    IPersistFile *file = NULL;
    int ok = 0;
    out[0] = 0;
    if (FAILED(CoCreateInstance(&clsid_shell_link, NULL, CLSCTX_INPROC_SERVER, &iid_shell_link,
                                (void **)&shortcut)))
        return 0;
    if (SUCCEEDED(IShellLinkW_QueryInterface(shortcut, &iid_persist_file, (void **)&file))) {
        if (SUCCEEDED(IPersistFile_Load(file, link, STGM_READ)) &&
            SUCCEEDED(IShellLinkW_GetPath(shortcut, out, MAX_PATH, NULL, 0)) && out[0])
            ok = 1;
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(shortcut);
    return ok;
}

void shell_open(const WCHAR *path)
{
    ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}
