/* uwpshim - "storage" class group: factory lookup, class list and the
 * path / Win32 file helpers shared by the storage_*.c files.
 *
 * main.c forwards unknown classes to uwpshim_storage_get_factory() and
 * classes.txt is extended with storage_classes.txt (see storage_TESTING.md). */

#define INITGUID /* instantiates the IIDs declared in storage_private.h (selectany, duplicates with main.c are fine) */
#include "storage_private.h"

/* ------------------------------------------------------------------------
 * Class table
 * ------------------------------------------------------------------------ */
static const struct
{
    const WCHAR *name;
    IActivationFactory **factory;
}
storage_class_table[] =
{
    { L"Windows.Storage.ApplicationData", &storage_appdata_factory },
    { L"Windows.Storage.StorageFolder", &storage_folder_factory },
    { L"Windows.Storage.StorageFile", &storage_file_factory },
    { L"Windows.Storage.FileIO", &storage_fileio_factory },
    { L"Windows.Storage.Streams.Buffer", &storage_buffer_factory },
    { L"Windows.Storage.Streams.DataReader", &storage_datareader_factory },
    { L"Windows.Storage.Streams.DataWriter", &storage_datawriter_factory },
    { L"Windows.Storage.Streams.InMemoryRandomAccessStream", &storage_memstream_factory },
};

/* Same classes, NULL-terminated, for registration (mirrors storage_classes.txt). */
const WCHAR *uwpshim_storage_classes[] =
{
    L"Windows.Storage.ApplicationData",
    L"Windows.Storage.StorageFolder",
    L"Windows.Storage.StorageFile",
    L"Windows.Storage.FileIO",
    L"Windows.Storage.Streams.Buffer",
    L"Windows.Storage.Streams.DataReader",
    L"Windows.Storage.Streams.DataWriter",
    L"Windows.Storage.Streams.InMemoryRandomAccessStream",
    NULL,
};

HRESULT uwpshim_storage_get_factory(const WCHAR *classname, IActivationFactory **out)
{
    size_t i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!classname) return E_INVALIDARG;

    for (i = 0; i < ARRAY_SIZE(storage_class_table); i++)
    {
        if (!wcscmp(classname, storage_class_table[i].name))
        {
            *out = *storage_class_table[i].factory;
            IActivationFactory_AddRef(*out);
            TRACE("class %ls -> factory %p\n", classname, *out);
            return S_OK;
        }
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* ------------------------------------------------------------------------
 * String / path helpers
 * ------------------------------------------------------------------------ */
WCHAR *wide_dup(const WCHAR *str)
{
    size_t size;
    WCHAR *copy;

    if (!str) str = L"";
    size = (wcslen(str) + 1) * sizeof(WCHAR);
    if ((copy = malloc(size))) memcpy(copy, str, size);
    return copy;
}

WCHAR *wide_concat(const WCHAR *a, const WCHAR *b)
{
    size_t len_a = wcslen(a), len_b = wcslen(b);
    WCHAR *result = malloc((len_a + len_b + 1) * sizeof(WCHAR));

    if (!result) return NULL;
    memcpy(result, a, len_a * sizeof(WCHAR));
    memcpy(result + len_a, b, (len_b + 1) * sizeof(WCHAR));
    return result;
}

WCHAR *path_join(const WCHAR *dir, const WCHAR *name)
{
    size_t len_dir = wcslen(dir), len_name = wcslen(name);
    BOOL need_sep = len_dir && dir[len_dir - 1] != '\\' && dir[len_dir - 1] != '/';
    WCHAR *result = malloc((len_dir + need_sep + len_name + 1) * sizeof(WCHAR));

    if (!result) return NULL;
    memcpy(result, dir, len_dir * sizeof(WCHAR));
    if (need_sep) result[len_dir] = '\\';
    memcpy(result + len_dir + need_sep, name, (len_name + 1) * sizeof(WCHAR));
    return result;
}

const WCHAR *path_basename(const WCHAR *path)
{
    const WCHAR *p, *base = path;
    for (p = path; *p; p++)
        if (*p == '\\' || *p == '/') base = p + 1;
    return base;
}

BOOL storage_name_valid(const WCHAR *name)
{
    if (!name || !*name) return FALSE;
    if (!wcscmp(name, L".") || !wcscmp(name, L"..")) return FALSE;
    return wcscspn(name, L"\\/:*?\"<>|") == wcslen(name);
}

HRESULT storage_full_path(const WCHAR *path, WCHAR **out)
{
    DWORD len, ret;
    WCHAR *full;

    *out = NULL;
    if (!path || !*path) return E_INVALIDARG;
    len = GetFullPathNameW(path, 0, NULL, NULL);
    if (!len) return hr_from_last_error();
    if (!(full = malloc((len + 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    ret = GetFullPathNameW(path, len + 1, full, NULL);
    if (!ret || ret > len)
    {
        free(full);
        return E_FAIL;
    }
    /* strip trailing separators, keep "C:\" */
    while (ret > 3 && (full[ret - 1] == '\\' || full[ret - 1] == '/')) full[--ret] = 0;
    *out = full;
    return S_OK;
}

DWORD storage_file_attributes(const WCHAR *path)
{
    return GetFileAttributesW(path);
}

HRESULT storage_create_directory_tree(const WCHAR *path)
{
    WCHAR *copy, *p;
    DWORD attrs;

    attrs = GetFileAttributesW(path);
    if (attrs != INVALID_FILE_ATTRIBUTES)
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? S_OK : HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);

    if (!(copy = wide_dup(path))) return E_OUTOFMEMORY;
    /* skip the drive / UNC root */
    p = copy;
    if (p[0] && p[1] == ':') p += 2;
    else if (p[0] == '\\' && p[1] == '\\')
    {
        int seps = 0;
        for (p += 2; *p && seps < 2; p++)
            if (*p == '\\') seps++;
    }
    for (; *p; p++)
    {
        if ((*p == '\\' || *p == '/') && p > copy)
        {
            *p = 0;
            if (GetFileAttributesW(copy) == INVALID_FILE_ATTRIBUTES && !CreateDirectoryW(copy, NULL)
                && GetLastError() != ERROR_ALREADY_EXISTS)
            {
                HRESULT hr = hr_from_last_error();
                free(copy);
                return hr;
            }
            *p = '\\';
        }
    }
    if (!CreateDirectoryW(copy, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        HRESULT hr = hr_from_last_error();
        free(copy);
        return hr;
    }
    free(copy);
    return S_OK;
}

HRESULT storage_delete_tree(const WCHAR *path)
{
    DWORD attrs = GetFileAttributesW(path);
    WIN32_FIND_DATAW data;
    HANDLE find;
    WCHAR *pattern;
    HRESULT hr = S_OK;

    if (attrs == INVALID_FILE_ATTRIBUTES) return hr_from_last_error();
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY))
    {
        if (attrs & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(path, attrs & ~FILE_ATTRIBUTE_READONLY);
        return DeleteFileW(path) ? S_OK : hr_from_last_error();
    }

    if (!(pattern = path_join(path, L"*"))) return E_OUTOFMEMORY;
    find = FindFirstFileW(pattern, &data);
    free(pattern);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            WCHAR *child;
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            if (!(child = path_join(path, data.cFileName)))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            hr = storage_delete_tree(child);
            free(child);
            if (FAILED(hr)) break;
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    if (FAILED(hr)) return hr;
    return RemoveDirectoryW(path) ? S_OK : hr_from_last_error();
}

HRESULT storage_read_file(const WCHAR *path, BYTE **data, UINT32 *size)
{
    HANDLE file;
    LARGE_INTEGER file_size;
    BYTE *buffer;
    DWORD total = 0, read;

    *data = NULL;
    *size = 0;
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return hr_from_last_error();
    if (!GetFileSizeEx(file, &file_size))
    {
        HRESULT hr = hr_from_last_error();
        CloseHandle(file);
        return hr;
    }
    if (file_size.QuadPart > 0xffffffffu)
    {
        CloseHandle(file);
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    if (!(buffer = malloc((size_t)file_size.QuadPart + 1)))
    {
        CloseHandle(file);
        return E_OUTOFMEMORY;
    }
    while (total < file_size.QuadPart)
    {
        if (!ReadFile(file, buffer + total, (DWORD)(file_size.QuadPart - total), &read, NULL))
        {
            HRESULT hr = hr_from_last_error();
            free(buffer);
            CloseHandle(file);
            return hr;
        }
        if (!read) break;
        total += read;
    }
    CloseHandle(file);
    buffer[total] = 0;
    *data = buffer;
    *size = total;
    return S_OK;
}

HRESULT storage_write_file(const WCHAR *path, const void *data, UINT32 size, BOOL append)
{
    HANDLE file;
    DWORD written, total = 0;

    file = CreateFileW(path, append ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, NULL,
                       append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return hr_from_last_error();
    while (total < size)
    {
        if (!WriteFile(file, (const BYTE *)data + total, size - total, &written, NULL))
        {
            HRESULT hr = hr_from_last_error();
            CloseHandle(file);
            return hr;
        }
        total += written;
    }
    CloseHandle(file);
    return S_OK;
}

HRESULT storage_content_type(const WCHAR *path, WCHAR **type)
{
    static const struct { const WCHAR *ext, *type; } fallback[] =
    {
        { L".txt", L"text/plain" }, { L".log", L"text/plain" }, { L".ini", L"text/plain" },
        { L".xml", L"text/xml" }, { L".json", L"application/json" }, { L".htm", L"text/html" },
        { L".html", L"text/html" }, { L".png", L"image/png" }, { L".jpg", L"image/jpeg" },
        { L".jpeg", L"image/jpeg" }, { L".bmp", L"image/bmp" }, { L".gif", L"image/gif" },
        { L".wav", L"audio/wav" }, { L".mp3", L"audio/mpeg" }, { L".mp4", L"video/mp4" },
        { L".zip", L"application/x-zip-compressed" }, { L".pdf", L"application/pdf" },
    };
    const WCHAR *name = path_basename(path), *ext = wcsrchr(name, '.');
    WCHAR value[256];
    DWORD size = sizeof(value), reg_type;
    size_t i;

    *type = NULL;
    if (ext && ext[1])
    {
        if (RegGetValueW(HKEY_CLASSES_ROOT, ext, L"Content Type", RRF_RT_REG_SZ, &reg_type, value, &size) == ERROR_SUCCESS
            && value[0])
        {
            *type = wide_dup(value);
            return *type ? S_OK : E_OUTOFMEMORY;
        }
        for (i = 0; i < ARRAY_SIZE(fallback); i++)
        {
            if (!_wcsicmp(ext, fallback[i].ext))
            {
                *type = wide_dup(fallback[i].type);
                return *type ? S_OK : E_OUTOFMEMORY;
            }
        }
    }
    *type = wide_dup(L"application/octet-stream");
    return *type ? S_OK : E_OUTOFMEMORY;
}

/* "name.ext" -> "name (2).ext", "name (3).ext", ... (CreationCollisionOption_GenerateUniqueName) */
HRESULT storage_unique_path(const WCHAR *dir, const WCHAR *name, WCHAR **path)
{
    const WCHAR *ext = wcsrchr(name, '.');
    size_t stem_len = ext ? (size_t)(ext - name) : wcslen(name);
    WCHAR *candidate, *full;
    unsigned int n;

    *path = NULL;
    if (!(full = path_join(dir, name))) return E_OUTOFMEMORY;
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
    {
        *path = full;
        return S_OK;
    }
    free(full);
    if (!(candidate = malloc((wcslen(name) + 16) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    for (n = 2; n < 100000; n++)
    {
        swprintf(candidate, wcslen(name) + 16, L"%.*ls (%u)%ls", (int)stem_len, name, n, ext ? ext : L"");
        if (!(full = path_join(dir, candidate)))
        {
            free(candidate);
            return E_OUTOFMEMORY;
        }
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            free(candidate);
            *path = full;
            return S_OK;
        }
        free(full);
    }
    free(candidate);
    return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
}

HRESULT storage_item_path(IUnknown *item, WCHAR **path)
{
    IStorageItem *storage_item;
    HSTRING str = NULL;
    HRESULT hr;

    *path = NULL;
    if (!item) return E_INVALIDARG;
    hr = IUnknown_QueryInterface(item, &IID_IStorageItem, (void **)&storage_item);
    if (FAILED(hr)) return hr;
    hr = IStorageItem_get_Path(storage_item, &str);
    IStorageItem_Release(storage_item);
    if (FAILED(hr)) return hr;
    *path = wide_dup(hstring_wide(str));
    WindowsDeleteString(str);
    return *path ? S_OK : E_OUTOFMEMORY;
}

/* Entry point for the system group (Package.InstalledLocation): a StorageFolder for an existing directory. */
HRESULT uwpshim_storage_create_folder(const WCHAR *path, IStorageFolder **out)
{
    return storage_folder_create(path, out);
}
