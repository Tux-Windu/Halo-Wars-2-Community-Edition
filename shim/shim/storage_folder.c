/* uwpshim - Windows.Storage.StorageFolder / StorageFile (one object kind over
 * a Win32 path: IStorageFolder or IStorageFile as the primary interface, plus
 * IStorageItem, IStorageItem2, IStorageFolder2, IStorageItemProperties,
 * IInputStreamReference / IRandomAccessStreamReference), the
 * Windows.Storage.FileProperties.BasicProperties object and the two factories
 * with IStorageFolderStatics / IStorageFileStatics.
 *
 * Everything is plain Win32 file I/O done synchronously; the async objects are
 * created already complete (storage_async.c).  Paths are full Win32 paths
 * without a trailing backslash; name comparisons are case-insensitive. */

#include "storage_private.h"

struct storage_item
{
    IStorageFolder IStorageFolder_iface;
    IStorageFile IStorageFile_iface;
    IStorageItem IStorageItem_iface;
    IStorageItem2 IStorageItem2_iface;
    IStorageFolder2 IStorageFolder2_iface;
    IStorageItemProperties IStorageItemProperties_iface;
    IInputStreamReference IInputStreamReference_iface;
    IRandomAccessStreamReference IRandomAccessStreamReference_iface;
    LONG ref;
    BOOL is_folder;
    WCHAR *path;
};

static const struct iface_entry folder_table[] =
{
    IFACE_ENTRY(struct storage_item, IStorageFolder),
    IFACE_ENTRY(struct storage_item, IStorageItem),
    IFACE_ENTRY(struct storage_item, IStorageItem2),
    IFACE_ENTRY(struct storage_item, IStorageFolder2),
    IFACE_ENTRY(struct storage_item, IStorageItemProperties),
};

static const struct iface_entry file_table[] =
{
    IFACE_ENTRY(struct storage_item, IStorageFile),
    IFACE_ENTRY(struct storage_item, IStorageItem),
    IFACE_ENTRY(struct storage_item, IStorageItem2),
    IFACE_ENTRY(struct storage_item, IStorageItemProperties),
    IFACE_ENTRY(struct storage_item, IInputStreamReference),
    IFACE_ENTRY(struct storage_item, IRandomAccessStreamReference),
};

static const WCHAR class_storagefolder[] = L"Windows.Storage.StorageFolder";
static const WCHAR class_storagefile[] = L"Windows.Storage.StorageFile";

/* async-operation class names */
static const WCHAR async_file_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>";
static const WCHAR async_folder_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>";
static const WCHAR async_item_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.IStorageItem>";

static inline IInspectable *item_primary(struct storage_item *item)
{
    return item->is_folder ? (IInspectable *)&item->IStorageFolder_iface : (IInspectable *)&item->IStorageFile_iface;
}

static inline const WCHAR *item_name(struct storage_item *item)
{
    return path_basename(item->path);
}

static void item_destroy(struct storage_item *item)
{
    TRACE("item %p (%ls)\n", item, item->path);
    free(item->path);
    free(item);
}

static HRESULT item_qi(struct storage_item *item, REFIID iid, void **out)
{
    if (item->is_folder) return uwpshim_qi(item, folder_table, ARRAY_SIZE(folder_table), iid, out, "StorageFolder");
    return uwpshim_qi(item, file_table, ARRAY_SIZE(file_table), iid, out, "StorageFile");
}

static ULONG item_addref(struct storage_item *item)
{
    return InterlockedIncrement(&item->ref);
}

static ULONG item_release(struct storage_item *item)
{
    ULONG ref = InterlockedDecrement(&item->ref);
    if (!ref) item_destroy(item);
    return ref;
}

static HRESULT item_get_iids(struct storage_item *item, ULONG *iid_count, IID **iids)
{
    if (item->is_folder) return uwpshim_get_iids(folder_table, ARRAY_SIZE(folder_table), iid_count, iids);
    return uwpshim_get_iids(file_table, ARRAY_SIZE(file_table), iid_count, iids);
}

static HRESULT item_class_name(struct storage_item *item, HSTRING *name)
{
    if (!name) return E_POINTER;
    return hstring_from_wide(item->is_folder ? class_storagefolder : class_storagefile, name);
}

static HRESULT item_trust_level(TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static const IStorageFolderVtbl folder_vtbl;
static const IStorageFileVtbl file_vtbl;
static const IStorageItemVtbl item_si_vtbl;
static const IStorageItem2Vtbl item_si2_vtbl;
static const IStorageFolder2Vtbl item_folder2_vtbl;
static const IStorageItemPropertiesVtbl item_props_vtbl;
static const IInputStreamReferenceVtbl item_isr_vtbl;
static const IRandomAccessStreamReferenceVtbl item_rasr_vtbl;

/* Creates the object for an existing path; the item must be of the requested kind. */
static HRESULT item_create(const WCHAR *path, BOOL is_folder, struct storage_item **out)
{
    struct storage_item *item;
    WCHAR *full;
    DWORD attrs;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = storage_full_path(path, &full))) return hr;
    attrs = GetFileAttributesW(full);
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        hr = hr_from_last_error();
        TRACE("%ls does not exist, hr %#lx\n", full, (unsigned long)hr);
        free(full);
        return hr;
    }
    if (!!(attrs & FILE_ATTRIBUTE_DIRECTORY) != !!is_folder)
    {
        TRACE("%ls is not a %s\n", full, is_folder ? "folder" : "file");
        free(full);
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    if (!(item = calloc(1, sizeof(*item))))
    {
        free(full);
        return E_OUTOFMEMORY;
    }
    item->IStorageFolder_iface.lpVtbl = &folder_vtbl;
    item->IStorageFile_iface.lpVtbl = &file_vtbl;
    item->IStorageItem_iface.lpVtbl = &item_si_vtbl;
    item->IStorageItem2_iface.lpVtbl = &item_si2_vtbl;
    item->IStorageFolder2_iface.lpVtbl = &item_folder2_vtbl;
    item->IStorageItemProperties_iface.lpVtbl = &item_props_vtbl;
    item->IInputStreamReference_iface.lpVtbl = &item_isr_vtbl;
    item->IRandomAccessStreamReference_iface.lpVtbl = &item_rasr_vtbl;
    item->ref = 1;
    item->is_folder = is_folder;
    item->path = full;
    TRACE("created %s %p for %ls\n", is_folder ? "folder" : "file", item, full);
    *out = item;
    return S_OK;
}

HRESULT storage_folder_create(const WCHAR *path, IStorageFolder **out)
{
    struct storage_item *item;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = item_create(path, TRUE, &item))) return hr;
    *out = &item->IStorageFolder_iface;
    return S_OK;
}

HRESULT storage_file_create(const WCHAR *path, IStorageFile **out)
{
    struct storage_item *item;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = item_create(path, FALSE, &item))) return hr;
    *out = &item->IStorageFile_iface;
    return S_OK;
}

/* Completed-async helpers; the item reference is handed over (NULL on failure is fine). */
static HRESULT async_file(HRESULT hr, struct storage_item *item, IAsyncOperation_StorageFile **out)
{
    return storage_async_unknown(&IID_IAsyncOperation_StorageFile, async_file_name, hr,
                                 item ? (IUnknown *)&item->IStorageFile_iface : NULL, (void **)out);
}

static HRESULT async_folder(HRESULT hr, struct storage_item *item, IAsyncOperation_StorageFolder **out)
{
    return storage_async_unknown(&IID_IAsyncOperation_StorageFolder, async_folder_name, hr,
                                 item ? (IUnknown *)&item->IStorageFolder_iface : NULL, (void **)out);
}

static HRESULT async_item(HRESULT hr, struct storage_item *item, IAsyncOperation_IStorageItem **out)
{
    return storage_async_unknown(&IID_IAsyncOperation_IStorageItem, async_item_name, hr,
                                 item ? (IUnknown *)&item->IStorageItem_iface : NULL, (void **)out);
}

static HRESULT win32_exists_error(DWORD error)
{
    if (error == ERROR_FILE_EXISTS) error = ERROR_ALREADY_EXISTS;
    return HRESULT_FROM_WIN32(error);
}

/* Parent directory of a full path (malloc'd), or NULL for a root. */
static WCHAR *path_parent(const WCHAR *path)
{
    const WCHAR *base = path_basename(path);
    size_t len;
    WCHAR *parent;

    if (base == path || base[-1] != '\\' || base[-1] == 0) return NULL;
    len = base - path - 1;
    if (len == 2 && path[1] == ':') len = 3; /* "C:\" */
    if (!len) return NULL;
    if (!(parent = malloc((len + 1) * sizeof(WCHAR)))) return NULL;
    memcpy(parent, path, len * sizeof(WCHAR));
    parent[len] = 0;
    return parent;
}

/* ------------------------------------------------------------------------
 * BasicProperties
 * ------------------------------------------------------------------------ */
struct basicprops
{
    IBasicProperties IBasicProperties_iface;
    LONG ref;
    UINT64 size;
    DateTime modified;
    DateTime item_date;
};

static const struct iface_entry basicprops_table[] =
{
    IFACE_ENTRY(struct basicprops, IBasicProperties),
};

static void basicprops_destroy(struct basicprops *props)
{
    free(props);
}

DEFINE_PRIMARY_IINSPECTABLE(basicprops, IBasicProperties, struct basicprops, basicprops_table,
                            L"Windows.Storage.FileProperties.BasicProperties", basicprops_destroy)

static HRESULT STDMETHODCALLTYPE basicprops_get_Size(IBasicProperties *iface, UINT64 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IBasicProperties(iface)->size;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE basicprops_get_DateModified(IBasicProperties *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IBasicProperties(iface)->modified;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE basicprops_get_ItemDate(IBasicProperties *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IBasicProperties(iface)->item_date;
    return S_OK;
}

static const IBasicPropertiesVtbl basicprops_vtbl =
{
    basicprops_QueryInterface,
    basicprops_AddRef,
    basicprops_Release,
    basicprops_GetIids,
    basicprops_GetRuntimeClassName,
    basicprops_GetTrustLevel,
    basicprops_get_Size,
    basicprops_get_DateModified,
    basicprops_get_ItemDate,
};

static HRESULT basicprops_create(const WCHAR *path, IBasicProperties **out)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    struct basicprops *props;

    *out = NULL;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data)) return hr_from_last_error();
    if (!(props = calloc(1, sizeof(*props)))) return E_OUTOFMEMORY;
    props->IBasicProperties_iface.lpVtbl = &basicprops_vtbl;
    props->ref = 1;
    if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        props->size = ((UINT64)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    filetime_to_datetime(&data.ftLastWriteTime, &props->modified);
    props->item_date = props->modified;
    *out = &props->IBasicProperties_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * IStorageFolder (primary interface of folders)
 * ------------------------------------------------------------------------ */
static inline struct storage_item *impl_from_IStorageFolder(IStorageFolder *iface)
{
    return CONTAINING_RECORD(iface, struct storage_item, IStorageFolder_iface);
}

static HRESULT STDMETHODCALLTYPE folder_QueryInterface(IStorageFolder *iface, REFIID iid, void **out)
{
    return item_qi(impl_from_IStorageFolder(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE folder_AddRef(IStorageFolder *iface)
{
    return item_addref(impl_from_IStorageFolder(iface));
}
static ULONG STDMETHODCALLTYPE folder_Release(IStorageFolder *iface)
{
    return item_release(impl_from_IStorageFolder(iface));
}
static HRESULT STDMETHODCALLTYPE folder_GetIids(IStorageFolder *iface, ULONG *iid_count, IID **iids)
{
    return item_get_iids(impl_from_IStorageFolder(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE folder_GetRuntimeClassName(IStorageFolder *iface, HSTRING *class_name)
{
    return item_class_name(impl_from_IStorageFolder(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE folder_GetTrustLevel(IStorageFolder *iface, TrustLevel *trust_level)
{
    return item_trust_level(trust_level);
}

static HRESULT folder_create_file(struct storage_item *folder, HSTRING name, CreationCollisionOption options,
                                  struct storage_item **out)
{
    const WCHAR *name_w = hstring_wide(name);
    WCHAR *path = NULL;
    DWORD disposition;
    HANDLE file;
    HRESULT hr;

    *out = NULL;
    if (!storage_name_valid(name_w)) return E_INVALIDARG;
    switch (options)
    {
    case CreationCollisionOption_GenerateUniqueName:
        if (FAILED(hr = storage_unique_path(folder->path, name_w, &path))) return hr;
        disposition = CREATE_NEW;
        break;
    case CreationCollisionOption_ReplaceExisting:
        disposition = CREATE_ALWAYS;
        break;
    case CreationCollisionOption_FailIfExists:
        disposition = CREATE_NEW;
        break;
    case CreationCollisionOption_OpenIfExists:
        disposition = OPEN_ALWAYS;
        break;
    default:
        return E_INVALIDARG;
    }
    if (!path && !(path = path_join(folder->path, name_w))) return E_OUTOFMEMORY;

    file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, disposition,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = win32_exists_error(GetLastError());
        WARN("CreateFileW(%ls, disposition %lu) failed, hr %#lx\n", path, (unsigned long)disposition, (unsigned long)hr);
        free(path);
        return hr;
    }
    CloseHandle(file);
    hr = item_create(path, FALSE, out);
    free(path);
    return hr;
}

static HRESULT folder_create_folder(struct storage_item *folder, HSTRING name, CreationCollisionOption options,
                                    struct storage_item **out)
{
    const WCHAR *name_w = hstring_wide(name);
    WCHAR *path = NULL;
    DWORD attrs;
    HRESULT hr;

    *out = NULL;
    if (!storage_name_valid(name_w)) return E_INVALIDARG;
    if (options == CreationCollisionOption_GenerateUniqueName)
    {
        if (FAILED(hr = storage_unique_path(folder->path, name_w, &path))) return hr;
    }
    else if (!(path = path_join(folder->path, name_w))) return E_OUTOFMEMORY;

    attrs = GetFileAttributesW(path);
    if (attrs != INVALID_FILE_ATTRIBUTES)
    {
        switch (options)
        {
        case CreationCollisionOption_ReplaceExisting:
            if (FAILED(hr = storage_delete_tree(path)))
            {
                free(path);
                return hr;
            }
            break;
        case CreationCollisionOption_OpenIfExists:
            if (attrs & FILE_ATTRIBUTE_DIRECTORY)
            {
                hr = item_create(path, TRUE, out);
                free(path);
                return hr;
            }
            /* fall through: a file of that name is in the way */
        default:
            free(path);
            return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
        }
    }
    if (!CreateDirectoryW(path, NULL))
    {
        hr = win32_exists_error(GetLastError());
        WARN("CreateDirectoryW(%ls) failed, hr %#lx\n", path, (unsigned long)hr);
        free(path);
        return hr;
    }
    hr = item_create(path, TRUE, out);
    free(path);
    return hr;
}

/* Looks up a child; kind: 1 file, 2 folder, 3 either. */
static HRESULT folder_get_child(struct storage_item *folder, HSTRING name, unsigned int kind, struct storage_item **out)
{
    const WCHAR *name_w = hstring_wide(name);
    WCHAR *path;
    DWORD attrs;
    HRESULT hr;

    *out = NULL;
    if (!storage_name_valid(name_w)) return E_INVALIDARG;
    if (!(path = path_join(folder->path, name_w))) return E_OUTOFMEMORY;
    attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        hr = hr_from_last_error();
        TRACE("%ls not found, hr %#lx\n", path, (unsigned long)hr);
        free(path);
        return hr;
    }
    if (!((attrs & FILE_ATTRIBUTE_DIRECTORY) ? (kind & 2) : (kind & 1)))
    {
        TRACE("%ls has the wrong type for kind %u\n", path, kind);
        free(path);
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    hr = item_create(path, !!(attrs & FILE_ATTRIBUTE_DIRECTORY), out);
    free(path);
    return hr;
}

static int compare_names(const void *a, const void *b)
{
    return _wcsicmp(*(WCHAR *const *)a, *(WCHAR *const *)b);
}

/* Enumerates the children of a folder (kind as above) into a vector view. */
static HRESULT folder_enumerate(struct storage_item *folder, unsigned int kind, enum item_vector_kind vector_kind,
                                IVectorViewGeneric **out)
{
    WIN32_FIND_DATAW data;
    HANDLE find;
    WCHAR *pattern, **names = NULL;
    IUnknown **items = NULL;
    UINT32 count = 0, capacity = 0, i;
    HRESULT hr = S_OK;

    *out = NULL;
    if (!(pattern = path_join(folder->path, L"*"))) return E_OUTOFMEMORY;
    find = FindFirstFileW(pattern, &data);
    free(pattern);
    if (find == INVALID_HANDLE_VALUE)
    {
        hr = hr_from_last_error();
        if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) hr = S_OK; /* empty folder */
        else return hr;
    }
    else
    {
        do
        {
            BOOL is_dir = !!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            if (!(is_dir ? (kind & 2) : (kind & 1))) continue;
            if (count == capacity)
            {
                WCHAR **grown = realloc(names, (capacity = capacity ? capacity * 2 : 32) * sizeof(*names));
                if (!grown)
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                names = grown;
            }
            if (!(names[count] = wide_dup(data.cFileName)))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            count++;
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }

    if (SUCCEEDED(hr) && count)
    {
        qsort(names, count, sizeof(*names), compare_names);
        if (!(items = calloc(count, sizeof(*items)))) hr = E_OUTOFMEMORY;
    }
    for (i = 0; SUCCEEDED(hr) && i < count; i++)
    {
        struct storage_item *item;
        WCHAR *path = path_join(folder->path, names[i]);
        if (!path)
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        hr = item_create(path, GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY, &item);
        free(path);
        if (FAILED(hr)) break;
        items[i] = vector_kind == ITEM_VECTOR_ISTORAGEITEM ? (IUnknown *)&item->IStorageItem_iface
                                                           : (IUnknown *)item_primary(item);
    }
    if (SUCCEEDED(hr)) hr = item_vector_create(vector_kind, items, count, out);

    for (i = 0; i < count; i++)
    {
        free(names[i]);
        if (items && items[i]) IUnknown_Release(items[i]);
    }
    free(names);
    free(items);
    TRACE("folder %p (%ls), kind %u: %u items, hr %#lx\n", folder, folder->path, kind, count, (unsigned long)hr);
    return hr;
}

static HRESULT STDMETHODCALLTYPE folder_CreateFileAsyncOverloadDefaultOptions(IStorageFolder *iface, HSTRING name,
                                                                             IAsyncOperation_StorageFile **operation)
{
    return IStorageFolder_CreateFileAsync(iface, name, CreationCollisionOption_FailIfExists, operation);
}

static HRESULT STDMETHODCALLTYPE folder_CreateFileAsync(IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
                                                        IAsyncOperation_StorageFile **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface), *file;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s, options %d\n", folder, folder->path, debugstr_hstring(name), options);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_create_file(folder, name, options, &file);
    if (hr == E_INVALIDARG) return hr;
    return async_file(hr, file, operation);
}

static HRESULT STDMETHODCALLTYPE folder_CreateFolderAsyncOverloadDefaultOptions(IStorageFolder *iface, HSTRING name,
                                                                               IAsyncOperation_StorageFolder **operation)
{
    return IStorageFolder_CreateFolderAsync(iface, name, CreationCollisionOption_FailIfExists, operation);
}

static HRESULT STDMETHODCALLTYPE folder_CreateFolderAsync(IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
                                                          IAsyncOperation_StorageFolder **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface), *child;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s, options %d\n", folder, folder->path, debugstr_hstring(name), options);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_create_folder(folder, name, options, &child);
    if (hr == E_INVALIDARG) return hr;
    return async_folder(hr, child, operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetFileAsync(IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFile **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface), *file;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s\n", folder, folder->path, debugstr_hstring(name));
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_get_child(folder, name, 1, &file);
    if (hr == E_INVALIDARG) return hr;
    return async_file(hr, file, operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetFolderAsync(IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFolder **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface), *child;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s\n", folder, folder->path, debugstr_hstring(name));
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_get_child(folder, name, 2, &child);
    if (hr == E_INVALIDARG) return hr;
    return async_folder(hr, child, operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetItemAsync(IStorageFolder *iface, HSTRING name, IAsyncOperation_IStorageItem **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface), *child;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s\n", folder, folder->path, debugstr_hstring(name));
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_get_child(folder, name, 3, &child);
    if (hr == E_INVALIDARG) return hr;
    return async_item(hr, child, operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetFilesAsyncOverloadDefaultOptionsStartAndCount(IStorageFolder *iface,
                                                                                        IAsyncOperation_IVectorView_StorageFile **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface);
    IVectorViewGeneric *vector = NULL;
    HRESULT hr;

    TRACE("folder %p (%ls)\n", folder, folder->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_enumerate(folder, 1, ITEM_VECTOR_STORAGEFILE, &vector);
    return storage_async_unknown(&IID_IAsyncOperation_IVectorView_StorageFile,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFile>>",
                                 hr, (IUnknown *)vector, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount(IStorageFolder *iface,
                                                                                          IAsyncOperation_IVectorView_StorageFolder **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface);
    IVectorViewGeneric *vector = NULL;
    HRESULT hr;

    TRACE("folder %p (%ls)\n", folder, folder->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_enumerate(folder, 2, ITEM_VECTOR_STORAGEFOLDER, &vector);
    return storage_async_unknown(&IID_IAsyncOperation_IVectorView_StorageFolder,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFolder>>",
                                 hr, (IUnknown *)vector, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE folder_GetItemsAsyncOverloadDefaultStartAndCount(IStorageFolder *iface,
                                                                                 IAsyncOperation_IVectorView_IStorageItem **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder(iface);
    IVectorViewGeneric *vector = NULL;
    HRESULT hr;

    TRACE("folder %p (%ls)\n", folder, folder->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_enumerate(folder, 3, ITEM_VECTOR_ISTORAGEITEM, &vector);
    return storage_async_unknown(&IID_IAsyncOperation_IVectorView_IStorageItem,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>>",
                                 hr, (IUnknown *)vector, (void **)operation);
}

static const IStorageFolderVtbl folder_vtbl =
{
    folder_QueryInterface,
    folder_AddRef,
    folder_Release,
    folder_GetIids,
    folder_GetRuntimeClassName,
    folder_GetTrustLevel,
    folder_CreateFileAsyncOverloadDefaultOptions,
    folder_CreateFileAsync,
    folder_CreateFolderAsyncOverloadDefaultOptions,
    folder_CreateFolderAsync,
    folder_GetFileAsync,
    folder_GetFolderAsync,
    folder_GetItemAsync,
    folder_GetFilesAsyncOverloadDefaultOptionsStartAndCount,
    folder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount,
    folder_GetItemsAsyncOverloadDefaultStartAndCount,
};

/* ------------------------------------------------------------------------
 * IStorageFolder2
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE_(item_folder2, IStorageFolder2, struct storage_item, impl_from_IStorageFolder2, IStorageFolder2_iface,
                     item_primary(impl))

static HRESULT STDMETHODCALLTYPE item_folder2_TryGetItemAsync(IStorageFolder2 *iface, HSTRING name,
                                                             IAsyncOperation_IStorageItem **operation)
{
    struct storage_item *folder = impl_from_IStorageFolder2(iface), *child = NULL;
    HRESULT hr;

    TRACE("folder %p (%ls), name %s\n", folder, folder->path, debugstr_hstring(name));
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = folder_get_child(folder, name, 3, &child);
    if (hr == E_INVALIDARG) return hr;
    /* a missing item is a NULL result, not an error */
    return async_item(S_OK, SUCCEEDED(hr) ? child : NULL, operation);
}

static const IStorageFolder2Vtbl item_folder2_vtbl =
{
    item_folder2_QueryInterface,
    item_folder2_AddRef,
    item_folder2_Release,
    item_folder2_GetIids,
    item_folder2_GetRuntimeClassName,
    item_folder2_GetTrustLevel,
    item_folder2_TryGetItemAsync,
};

/* ------------------------------------------------------------------------
 * IStorageItem (folders and files)
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE_(item_si, IStorageItem, struct storage_item, impl_from_IStorageItem, IStorageItem_iface, item_primary(impl))

/* Moves/renames the item to dir\name honouring the collision option and updates item->path. */
static HRESULT item_move(struct storage_item *item, const WCHAR *dir, const WCHAR *name, NameCollisionOption option)
{
    WCHAR *dest = NULL;
    DWORD flags = MOVEFILE_COPY_ALLOWED, attrs;
    HRESULT hr;

    if (!storage_name_valid(name)) return E_INVALIDARG;
    switch (option)
    {
    case NameCollisionOption_GenerateUniqueName:
        if (FAILED(hr = storage_unique_path(dir, name, &dest))) return hr;
        break;
    case NameCollisionOption_ReplaceExisting:
        flags |= MOVEFILE_REPLACE_EXISTING;
        break;
    case NameCollisionOption_FailIfExists:
        break;
    default:
        return E_INVALIDARG;
    }
    if (!dest && !(dest = path_join(dir, name))) return E_OUTOFMEMORY;

    if (!_wcsicmp(dest, item->path) && option != NameCollisionOption_GenerateUniqueName)
    {
        /* same name, possibly a case change: MoveFileEx handles it */
    }
    else if ((attrs = GetFileAttributesW(dest)) != INVALID_FILE_ATTRIBUTES)
    {
        if (option != NameCollisionOption_ReplaceExisting)
        {
            free(dest);
            return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
        }
        /* MOVEFILE_REPLACE_EXISTING cannot replace directories */
        if ((attrs & FILE_ATTRIBUTE_DIRECTORY) && FAILED(hr = storage_delete_tree(dest)))
        {
            free(dest);
            return hr;
        }
    }
    if (!MoveFileExW(item->path, dest, flags))
    {
        hr = hr_from_last_error();
        WARN("MoveFileExW(%ls -> %ls) failed, hr %#lx\n", item->path, dest, (unsigned long)hr);
        free(dest);
        return hr;
    }
    TRACE("item %p: %ls -> %ls\n", item, item->path, dest);
    EnterCriticalSection(&uwpshim_cs);
    free(item->path);
    item->path = dest;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE item_si_RenameAsyncOverloadDefaultOptions(IStorageItem *iface, HSTRING name, IAsyncAction **operation)
{
    return IStorageItem_RenameAsync(iface, name, NameCollisionOption_FailIfExists, operation);
}

static HRESULT STDMETHODCALLTYPE item_si_RenameAsync(IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    WCHAR *parent;
    HRESULT hr;

    TRACE("item %p (%ls), name %s, option %d\n", item, item->path, debugstr_hstring(name), option);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!(parent = path_parent(item->path))) return E_ACCESSDENIED;
    hr = item_move(item, parent, hstring_wide(name), option);
    free(parent);
    if (hr == E_INVALIDARG) return hr;
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE item_si_DeleteAsyncOverloadDefaultOptions(IStorageItem *iface, IAsyncAction **operation)
{
    return IStorageItem_DeleteAsync(iface, StorageDeleteOption_Default, operation);
}

static HRESULT STDMETHODCALLTYPE item_si_DeleteAsync(IStorageItem *iface, StorageDeleteOption option, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    HRESULT hr;

    TRACE("item %p (%ls), option %d\n", item, item->path, option);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = storage_delete_tree(item->path);
    if (FAILED(hr)) WARN("deleting %ls failed, hr %#lx\n", item->path, (unsigned long)hr);
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE item_si_GetBasicPropertiesAsync(IStorageItem *iface, IAsyncOperation_BasicProperties **operation)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    IBasicProperties *props = NULL;
    HRESULT hr;

    TRACE("item %p (%ls)\n", item, item->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = basicprops_create(item->path, &props);
    return storage_async_unknown(&IID_IAsyncOperation_BasicProperties,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.BasicProperties>", hr,
                                 (IUnknown *)props, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE item_si_get_Name(IStorageItem *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(item_name(item), value);
}

static HRESULT STDMETHODCALLTYPE item_si_get_Path(IStorageItem *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(item->path, value);
}

static HRESULT STDMETHODCALLTYPE item_si_get_Attributes(IStorageItem *iface, FileAttributes *value)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    DWORD attrs;

    if (!value) return E_POINTER;
    *value = FileAttributes_Normal;
    attrs = GetFileAttributesW(item->path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return hr_from_last_error();
    /* the WinRT values equal the Win32 FILE_ATTRIBUTE_* bits */
    *value = attrs & (FileAttributes_ReadOnly | FileAttributes_Directory | FileAttributes_Archive | FileAttributes_Temporary);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE item_si_get_DateCreated(IStorageItem *iface, DateTime *value)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    WIN32_FILE_ATTRIBUTE_DATA data;

    if (!value) return E_POINTER;
    value->UniversalTime = 0;
    if (!GetFileAttributesExW(item->path, GetFileExInfoStandard, &data)) return hr_from_last_error();
    filetime_to_datetime(&data.ftCreationTime, value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE item_si_IsOfType(IStorageItem *iface, StorageItemTypes type, boolean *value)
{
    struct storage_item *item = impl_from_IStorageItem(iface);
    if (!value) return E_POINTER;
    *value = !!(type & (item->is_folder ? StorageItemTypes_Folder : StorageItemTypes_File));
    return S_OK;
}

static const IStorageItemVtbl item_si_vtbl =
{
    item_si_QueryInterface,
    item_si_AddRef,
    item_si_Release,
    item_si_GetIids,
    item_si_GetRuntimeClassName,
    item_si_GetTrustLevel,
    item_si_RenameAsyncOverloadDefaultOptions,
    item_si_RenameAsync,
    item_si_DeleteAsyncOverloadDefaultOptions,
    item_si_DeleteAsync,
    item_si_GetBasicPropertiesAsync,
    item_si_get_Name,
    item_si_get_Path,
    item_si_get_Attributes,
    item_si_get_DateCreated,
    item_si_IsOfType,
};

/* ------------------------------------------------------------------------
 * IStorageItem2
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE_(item_si2, IStorageItem2, struct storage_item, impl_from_IStorageItem2, IStorageItem2_iface, item_primary(impl))

static HRESULT STDMETHODCALLTYPE item_si2_GetParentAsync(IStorageItem2 *iface, IAsyncOperation_StorageFolder **operation)
{
    struct storage_item *item = impl_from_IStorageItem2(iface), *parent_item = NULL;
    WCHAR *parent;
    HRESULT hr = S_OK;

    TRACE("item %p (%ls)\n", item, item->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if ((parent = path_parent(item->path)))
    {
        hr = item_create(parent, TRUE, &parent_item);
        free(parent);
    }
    return async_folder(hr, parent_item, operation);
}

static HRESULT STDMETHODCALLTYPE item_si2_IsEqual(IStorageItem2 *iface, IStorageItem *other, boolean *value)
{
    struct storage_item *item = impl_from_IStorageItem2(iface);
    WCHAR *other_path;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = FALSE;
    if (!other) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)other, &other_path))) return hr;
    *value = !_wcsicmp(item->path, other_path);
    TRACE("item %p (%ls) vs %ls: %d\n", item, item->path, other_path, *value);
    free(other_path);
    return S_OK;
}

static const IStorageItem2Vtbl item_si2_vtbl =
{
    item_si2_QueryInterface,
    item_si2_AddRef,
    item_si2_Release,
    item_si2_GetIids,
    item_si2_GetRuntimeClassName,
    item_si2_GetTrustLevel,
    item_si2_GetParentAsync,
    item_si2_IsEqual,
};

/* ------------------------------------------------------------------------
 * IStorageItemProperties
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE_(item_props, IStorageItemProperties, struct storage_item, impl_from_IStorageItemProperties,
                     IStorageItemProperties_iface, item_primary(impl))

static HRESULT STDMETHODCALLTYPE item_props_GetThumbnailAsyncOverloadDefaultSizeDefaultOptions(IStorageItemProperties *iface,
                                                                                              INT32 mode, void **operation)
{
    FIXME("mode %d: thumbnails are not supported, returning E_NOTIMPL\n", mode);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE item_props_GetThumbnailAsyncOverloadDefaultOptions(IStorageItemProperties *iface, INT32 mode,
                                                                                   UINT32 size, void **operation)
{
    FIXME("mode %d, size %u: thumbnails are not supported, returning E_NOTIMPL\n", mode, size);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE item_props_GetThumbnailAsync(IStorageItemProperties *iface, INT32 mode, UINT32 size,
                                                             UINT32 options, void **operation)
{
    FIXME("mode %d, size %u, options %#x: thumbnails are not supported, returning E_NOTIMPL\n", mode, size, options);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE item_props_get_DisplayName(IStorageItemProperties *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageItemProperties(iface);
    const WCHAR *name = item_name(item), *ext = item->is_folder ? NULL : wcsrchr(name, '.');

    if (!value) return E_POINTER;
    *value = NULL;
    /* files: the name without its extension (as Explorer shows it) */
    return WindowsCreateString(name, ext && ext != name ? (UINT32)(ext - name) : (UINT32)wcslen(name), value);
}
static HRESULT STDMETHODCALLTYPE item_props_get_DisplayType(IStorageItemProperties *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageItemProperties(iface);
    const WCHAR *ext = item->is_folder ? NULL : wcsrchr(item_name(item), '.');
    WCHAR type[64];
    size_t i;

    if (!value) return E_POINTER;
    *value = NULL;
    if (item->is_folder) return hstring_from_wide(L"File folder", value);
    if (!ext || !ext[1]) return hstring_from_wide(L"File", value);
    swprintf(type, ARRAY_SIZE(type), L"%.20ls File", ext + 1);
    for (i = 0; type[i] && type[i] != ' '; i++) type[i] = towupper(type[i]);
    return hstring_from_wide(type, value);
}
static HRESULT STDMETHODCALLTYPE item_props_get_FolderRelativeId(IStorageItemProperties *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsCreateString(NULL, 0, value);
}
static HRESULT STDMETHODCALLTYPE item_props_get_Properties(IStorageItemProperties *iface, IStorageItemContentProperties **value)
{
    FIXME("StorageItemContentProperties is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IStorageItemPropertiesVtbl item_props_vtbl =
{
    item_props_QueryInterface,
    item_props_AddRef,
    item_props_Release,
    item_props_GetIids,
    item_props_GetRuntimeClassName,
    item_props_GetTrustLevel,
    item_props_GetThumbnailAsyncOverloadDefaultSizeDefaultOptions,
    item_props_GetThumbnailAsyncOverloadDefaultOptions,
    item_props_GetThumbnailAsync,
    item_props_get_DisplayName,
    item_props_get_DisplayType,
    item_props_get_FolderRelativeId,
    item_props_get_Properties,
};

/* ------------------------------------------------------------------------
 * IStorageFile (primary interface of files)
 * ------------------------------------------------------------------------ */
static inline struct storage_item *impl_from_IStorageFile(IStorageFile *iface)
{
    return CONTAINING_RECORD(iface, struct storage_item, IStorageFile_iface);
}

static HRESULT STDMETHODCALLTYPE file_QueryInterface(IStorageFile *iface, REFIID iid, void **out)
{
    return item_qi(impl_from_IStorageFile(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE file_AddRef(IStorageFile *iface)
{
    return item_addref(impl_from_IStorageFile(iface));
}
static ULONG STDMETHODCALLTYPE file_Release(IStorageFile *iface)
{
    return item_release(impl_from_IStorageFile(iface));
}
static HRESULT STDMETHODCALLTYPE file_GetIids(IStorageFile *iface, ULONG *iid_count, IID **iids)
{
    return item_get_iids(impl_from_IStorageFile(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE file_GetRuntimeClassName(IStorageFile *iface, HSTRING *class_name)
{
    return item_class_name(impl_from_IStorageFile(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE file_GetTrustLevel(IStorageFile *iface, TrustLevel *trust_level)
{
    return item_trust_level(trust_level);
}

static HRESULT STDMETHODCALLTYPE file_get_FileType(IStorageFile *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    const WCHAR *ext = wcsrchr(item_name(item), '.');

    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(ext ? ext : L"", value);
}

static HRESULT STDMETHODCALLTYPE file_get_ContentType(IStorageFile *iface, HSTRING *value)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    WCHAR *type;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = storage_content_type(item->path, &type))) return hr;
    hr = hstring_from_wide(type, value);
    free(type);
    return hr;
}

static HRESULT STDMETHODCALLTYPE file_OpenAsync(IStorageFile *iface, FileAccessMode mode, IAsyncOperation_IRandomAccessStream **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    IRandomAccessStream *stream = NULL;
    HRESULT hr;

    TRACE("file %p (%ls), mode %d\n", item, item->path, mode);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = stream_open_file(item->path, mode, &stream);
    return storage_async_unknown(&IID_IAsyncOperation_IRandomAccessStream,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStream>", hr,
                                 (IUnknown *)stream, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE file_OpenTransactedWriteAsync(IStorageFile *iface, IAsyncOperation_StorageStreamTransaction **operation)
{
    FIXME("StorageStreamTransaction is not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

/* Copies the file to dir\name honouring the collision option; returns the new file object. */
static HRESULT file_copy(struct storage_item *item, IStorageFolder *folder, const WCHAR *name, NameCollisionOption option,
                         struct storage_item **out)
{
    WCHAR *dir, *dest = NULL;
    BOOL fail_if_exists = TRUE;
    HRESULT hr;

    *out = NULL;
    if (!folder) return E_INVALIDARG;
    if (!storage_name_valid(name)) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)folder, &dir))) return hr;
    switch (option)
    {
    case NameCollisionOption_GenerateUniqueName:
        hr = storage_unique_path(dir, name, &dest);
        break;
    case NameCollisionOption_ReplaceExisting:
        fail_if_exists = FALSE;
        break;
    case NameCollisionOption_FailIfExists:
        break;
    default:
        hr = E_INVALIDARG;
        break;
    }
    if (SUCCEEDED(hr) && !dest && !(dest = path_join(dir, name))) hr = E_OUTOFMEMORY;
    free(dir);
    if (FAILED(hr)) return hr;

    if (!CopyFileW(item->path, dest, fail_if_exists))
    {
        hr = win32_exists_error(GetLastError());
        WARN("CopyFileW(%ls -> %ls) failed, hr %#lx\n", item->path, dest, (unsigned long)hr);
        free(dest);
        return hr;
    }
    TRACE("copied %ls -> %ls\n", item->path, dest);
    hr = item_create(dest, FALSE, out);
    free(dest);
    return hr;
}

static HRESULT STDMETHODCALLTYPE file_CopyOverloadDefaultNameAndOptions(IStorageFile *iface, IStorageFolder *folder,
                                                                       IAsyncOperation_StorageFile **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface), *copy;
    HRESULT hr;

    TRACE("file %p (%ls), folder %p\n", item, item->path, folder);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = file_copy(item, folder, item_name(item), NameCollisionOption_FailIfExists, &copy);
    if (hr == E_INVALIDARG) return hr;
    return async_file(hr, copy, operation);
}

static HRESULT STDMETHODCALLTYPE file_CopyOverloadDefaultOptions(IStorageFile *iface, IStorageFolder *folder, HSTRING name,
                                                                IAsyncOperation_StorageFile **operation)
{
    return IStorageFile_CopyOverload(iface, folder, name, NameCollisionOption_FailIfExists, operation);
}

static HRESULT STDMETHODCALLTYPE file_CopyOverload(IStorageFile *iface, IStorageFolder *folder, HSTRING name,
                                                  NameCollisionOption option, IAsyncOperation_StorageFile **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface), *copy;
    HRESULT hr;

    TRACE("file %p (%ls), folder %p, name %s, option %d\n", item, item->path, folder, debugstr_hstring(name), option);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = file_copy(item, folder, hstring_wide(name), option, &copy);
    if (hr == E_INVALIDARG) return hr;
    return async_file(hr, copy, operation);
}

static HRESULT STDMETHODCALLTYPE file_CopyAndReplaceAsync(IStorageFile *iface, IStorageFile *target, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    WCHAR *dest;
    HRESULT hr;

    TRACE("file %p (%ls), target %p\n", item, item->path, target);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!target) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)target, &dest))) return hr;
    if (!CopyFileW(item->path, dest, FALSE))
    {
        hr = hr_from_last_error();
        WARN("CopyFileW(%ls -> %ls) failed, hr %#lx\n", item->path, dest, (unsigned long)hr);
    }
    free(dest);
    return storage_async_action(hr, operation);
}

static HRESULT file_move_to(struct storage_item *item, IStorageFolder *folder, const WCHAR *name, NameCollisionOption option)
{
    WCHAR *dir;
    HRESULT hr;

    if (!folder) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)folder, &dir))) return hr;
    hr = item_move(item, dir, name, option);
    free(dir);
    return hr;
}

static HRESULT STDMETHODCALLTYPE file_MoveOverloadDefaultNameAndOptions(IStorageFile *iface, IStorageFolder *folder, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    WCHAR *name;
    HRESULT hr;

    TRACE("file %p (%ls), folder %p\n", item, item->path, folder);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!(name = wide_dup(item_name(item)))) return E_OUTOFMEMORY;
    hr = file_move_to(item, folder, name, NameCollisionOption_FailIfExists);
    free(name);
    if (hr == E_INVALIDARG) return hr;
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE file_MoveOverloadDefaultOptions(IStorageFile *iface, IStorageFolder *folder, HSTRING name,
                                                                IAsyncAction **operation)
{
    return IStorageFile_MoveOverload(iface, folder, name, NameCollisionOption_FailIfExists, operation);
}

static HRESULT STDMETHODCALLTYPE file_MoveOverload(IStorageFile *iface, IStorageFolder *folder, HSTRING name,
                                                  NameCollisionOption option, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    HRESULT hr;

    TRACE("file %p (%ls), folder %p, name %s, option %d\n", item, item->path, folder, debugstr_hstring(name), option);
    if (!operation) return E_POINTER;
    *operation = NULL;
    hr = file_move_to(item, folder, hstring_wide(name), option);
    if (hr == E_INVALIDARG) return hr;
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE file_MoveAndReplaceAsync(IStorageFile *iface, IStorageFile *target, IAsyncAction **operation)
{
    struct storage_item *item = impl_from_IStorageFile(iface);
    WCHAR *dest, *dir;
    HRESULT hr;

    TRACE("file %p (%ls), target %p\n", item, item->path, target);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!target) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)target, &dest))) return hr;
    if (!(dir = path_parent(dest)))
    {
        free(dest);
        return E_INVALIDARG;
    }
    hr = item_move(item, dir, path_basename(dest), NameCollisionOption_ReplaceExisting);
    free(dir);
    free(dest);
    return storage_async_action(hr, operation);
}

static const IStorageFileVtbl file_vtbl =
{
    file_QueryInterface,
    file_AddRef,
    file_Release,
    file_GetIids,
    file_GetRuntimeClassName,
    file_GetTrustLevel,
    file_get_FileType,
    file_get_ContentType,
    file_OpenAsync,
    file_OpenTransactedWriteAsync,
    file_CopyOverloadDefaultNameAndOptions,
    file_CopyOverloadDefaultOptions,
    file_CopyOverload,
    file_CopyAndReplaceAsync,
    file_MoveOverloadDefaultNameAndOptions,
    file_MoveOverloadDefaultOptions,
    file_MoveOverload,
    file_MoveAndReplaceAsync,
};

/* ------------------------------------------------------------------------
 * IInputStreamReference / IRandomAccessStreamReference (files)
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE_(item_isr, IInputStreamReference, struct storage_item, impl_from_IInputStreamReference,
                     IInputStreamReference_iface, item_primary(impl))

static HRESULT STDMETHODCALLTYPE item_isr_OpenSequentialReadAsync(IInputStreamReference *iface, IAsyncOperation_IInputStream **operation)
{
    struct storage_item *item = impl_from_IInputStreamReference(iface);
    IRandomAccessStream *stream;
    IInputStream *input = NULL;
    HRESULT hr;

    TRACE("file %p (%ls)\n", item, item->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (SUCCEEDED(hr = stream_open_file(item->path, FileAccessMode_Read, &stream)))
    {
        hr = IRandomAccessStream_QueryInterface(stream, &IID_IInputStream, (void **)&input);
        IRandomAccessStream_Release(stream);
    }
    return storage_async_unknown(&IID_IAsyncOperation_IInputStream,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IInputStream>", hr,
                                 (IUnknown *)input, (void **)operation);
}

static const IInputStreamReferenceVtbl item_isr_vtbl =
{
    item_isr_QueryInterface,
    item_isr_AddRef,
    item_isr_Release,
    item_isr_GetIids,
    item_isr_GetRuntimeClassName,
    item_isr_GetTrustLevel,
    item_isr_OpenSequentialReadAsync,
};

DEFINE_IINSPECTABLE_(item_rasr, IRandomAccessStreamReference, struct storage_item, impl_from_IRandomAccessStreamReference,
                     IRandomAccessStreamReference_iface, item_primary(impl))

static HRESULT STDMETHODCALLTYPE item_rasr_OpenReadAsync(IRandomAccessStreamReference *iface,
                                                        IAsyncOperation_IRandomAccessStreamWithContentType **operation)
{
    struct storage_item *item = impl_from_IRandomAccessStreamReference(iface);
    IRandomAccessStream *stream;
    IRandomAccessStreamWithContentType *typed = NULL;
    HRESULT hr;

    TRACE("file %p (%ls)\n", item, item->path);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (SUCCEEDED(hr = stream_open_file(item->path, FileAccessMode_Read, &stream)))
    {
        hr = IRandomAccessStream_QueryInterface(stream, &IID_IRandomAccessStreamWithContentType, (void **)&typed);
        IRandomAccessStream_Release(stream);
    }
    return storage_async_unknown(&IID_IAsyncOperation_IRandomAccessStreamWithContentType,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
                                 hr, (IUnknown *)typed, (void **)operation);
}

static const IRandomAccessStreamReferenceVtbl item_rasr_vtbl =
{
    item_rasr_QueryInterface,
    item_rasr_AddRef,
    item_rasr_Release,
    item_rasr_GetIids,
    item_rasr_GetRuntimeClassName,
    item_rasr_GetTrustLevel,
    item_rasr_OpenReadAsync,
};

/* ------------------------------------------------------------------------
 * StorageFolder factory: IActivationFactory + IStorageFolderStatics
 * ------------------------------------------------------------------------ */
struct folder_factory
{
    IActivationFactory IActivationFactory_iface;
    IStorageFolderStatics IStorageFolderStatics_iface;
    LONG ref;
};

static const struct iface_entry folder_factory_table[] =
{
    IFACE_ENTRY(struct folder_factory, IActivationFactory),
    IFACE_ENTRY(struct folder_factory, IStorageFolderStatics),
};

DEFINE_PRIMARY_IINSPECTABLE_(folder_factory, IActivationFactory, struct folder_factory, folder_factory_from_IActivationFactory,
                             folder_factory_table, class_storagefolder, STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE folder_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("StorageFolder cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl folder_factory_vtbl =
{
    folder_factory_QueryInterface,
    folder_factory_AddRef,
    folder_factory_Release,
    folder_factory_GetIids,
    folder_factory_GetRuntimeClassName,
    folder_factory_GetTrustLevel,
    folder_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_(folder_statics, IStorageFolderStatics, struct folder_factory, folder_factory_from_IStorageFolderStatics,
                     IStorageFolderStatics_iface, &impl->IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE folder_statics_GetFolderFromPathAsync(IStorageFolderStatics *iface, HSTRING path,
                                                                      IAsyncOperation_StorageFolder **operation)
{
    struct storage_item *item = NULL;
    HRESULT hr;

    TRACE("path %s\n", debugstr_hstring(path));
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (WindowsIsStringEmpty(path)) return E_INVALIDARG;
    hr = item_create(hstring_wide(path), TRUE, &item);
    return async_folder(hr, item, operation);
}

static const IStorageFolderStaticsVtbl folder_statics_vtbl =
{
    folder_statics_QueryInterface,
    folder_statics_AddRef,
    folder_statics_Release,
    folder_statics_GetIids,
    folder_statics_GetRuntimeClassName,
    folder_statics_GetTrustLevel,
    folder_statics_GetFolderFromPathAsync,
};

static struct folder_factory folder_factory_object =
{
    {&folder_factory_vtbl},
    {&folder_statics_vtbl},
    1,
};

IActivationFactory *storage_folder_factory = &folder_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * StorageFile factory: IActivationFactory + IStorageFileStatics
 * ------------------------------------------------------------------------ */
struct file_factory
{
    IActivationFactory IActivationFactory_iface;
    IStorageFileStatics IStorageFileStatics_iface;
    LONG ref;
};

static const struct iface_entry file_factory_table[] =
{
    IFACE_ENTRY(struct file_factory, IActivationFactory),
    IFACE_ENTRY(struct file_factory, IStorageFileStatics),
};

DEFINE_PRIMARY_IINSPECTABLE_(file_factory, IActivationFactory, struct file_factory, file_factory_from_IActivationFactory,
                             file_factory_table, class_storagefile, STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE file_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("StorageFile cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl file_factory_vtbl =
{
    file_factory_QueryInterface,
    file_factory_AddRef,
    file_factory_Release,
    file_factory_GetIids,
    file_factory_GetRuntimeClassName,
    file_factory_GetTrustLevel,
    file_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_(file_statics, IStorageFileStatics, struct file_factory, file_factory_from_IStorageFileStatics,
                     IStorageFileStatics_iface, &impl->IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE file_statics_GetFileFromPathAsync(IStorageFileStatics *iface, HSTRING path,
                                                                  IAsyncOperation_StorageFile **operation)
{
    struct storage_item *item = NULL;
    HRESULT hr;

    TRACE("path %s\n", debugstr_hstring(path));
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (WindowsIsStringEmpty(path)) return E_INVALIDARG;
    hr = item_create(hstring_wide(path), FALSE, &item);
    return async_file(hr, item, operation);
}

/* Decodes %XX escapes and turns '/' into '\' (in place). */
static void uri_path_to_win32(WCHAR *path)
{
    WCHAR *src = path, *dst = path;

    while (*src)
    {
        if (*src == '%' && iswxdigit(src[1]) && iswxdigit(src[2]))
        {
            WCHAR hex[3] = { src[1], src[2], 0 };
            *dst++ = (WCHAR)wcstoul(hex, NULL, 16);
            src += 3;
        }
        else if (*src == '/')
        {
            *dst++ = '\\';
            src++;
        }
        else *dst++ = *src++;
    }
    *dst = 0;
}

/* ms-appx:///rel -> <exe dir>\rel; ms-appdata:///local|roaming|temp/rel -> state folder\rel */
static HRESULT application_uri_to_path(IUriRuntimeClass *uri, WCHAR **out)
{
    HSTRING raw = NULL;
    const WCHAR *text, *rest, *rel;
    WCHAR *base = NULL, *path, *result = NULL;
    HRESULT hr;

    *out = NULL;
    if (!uri) return E_INVALIDARG;
    if (FAILED(hr = IUriRuntimeClass_get_RawUri(uri, &raw))) return hr;
    text = hstring_wide(raw);
    TRACE("uri %ls\n", text);

    if (!_wcsnicmp(text, L"ms-appx:///", 11) || !_wcsnicmp(text, L"ms-appx-web:///", 15))
    {
        rel = text + (towlower(text[7]) == 'w' ? 15 : 11);
        base = wide_dup(appdata_exe_directory());
    }
    else if (!_wcsnicmp(text, L"ms-appdata:///", 14))
    {
        rest = text + 14;
        if (!_wcsnicmp(rest, L"local/", 6))
        {
            rel = rest + 6;
            hr = appdata_folder_path(ApplicationDataLocality_Local, &base);
        }
        else if (!_wcsnicmp(rest, L"roaming/", 8))
        {
            rel = rest + 8;
            hr = appdata_folder_path(ApplicationDataLocality_Roaming, &base);
        }
        else if (!_wcsnicmp(rest, L"temp/", 5))
        {
            rel = rest + 5;
            hr = appdata_folder_path(ApplicationDataLocality_Temporary, &base);
        }
        else
        {
            WARN("unsupported ms-appdata folder in %ls\n", text);
            hr = E_INVALIDARG;
        }
    }
    else
    {
        WARN("unsupported application uri %ls\n", text);
        hr = E_INVALIDARG;
    }
    if (SUCCEEDED(hr) && !base) hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr))
    {
        if (!(path = wide_dup(rel))) hr = E_OUTOFMEMORY;
        else
        {
            WCHAR *query = wcspbrk(path, L"?#");
            if (query) *query = 0;
            uri_path_to_win32(path);
            if (!(result = path_join(base, path))) hr = E_OUTOFMEMORY;
            free(path);
        }
    }
    free(base);
    WindowsDeleteString(raw);
    if (SUCCEEDED(hr)) TRACE("-> %ls\n", result);
    *out = result;
    return hr;
}

static HRESULT STDMETHODCALLTYPE file_statics_GetFileFromApplicationUriAsync(IStorageFileStatics *iface, IUriRuntimeClass *uri,
                                                                            IAsyncOperation_StorageFile **operation)
{
    struct storage_item *item = NULL;
    WCHAR *path;
    HRESULT hr;

    TRACE("uri %p\n", uri);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (FAILED(hr = application_uri_to_path(uri, &path))) return hr;
    hr = item_create(path, FALSE, &item);
    free(path);
    return async_file(hr, item, operation);
}

static HRESULT STDMETHODCALLTYPE file_statics_CreateStreamedFileAsync(IStorageFileStatics *iface, HSTRING name, IUnknown *handler,
                                                                     IRandomAccessStreamReference *thumbnail,
                                                                     IAsyncOperation_StorageFile **operation)
{
    FIXME("name %s: streamed files are not supported, returning E_NOTIMPL\n", debugstr_hstring(name));
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE file_statics_ReplaceWithStreamedFileAsync(IStorageFileStatics *iface, IStorageFile *file,
                                                                          IUnknown *handler, IRandomAccessStreamReference *thumbnail,
                                                                          IAsyncOperation_StorageFile **operation)
{
    FIXME("file %p: streamed files are not supported, returning E_NOTIMPL\n", file);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE file_statics_CreateStreamedFileFromUriAsync(IStorageFileStatics *iface, HSTRING name,
                                                                            IUriRuntimeClass *uri, IRandomAccessStreamReference *thumbnail,
                                                                            IAsyncOperation_StorageFile **operation)
{
    FIXME("name %s: streamed files are not supported, returning E_NOTIMPL\n", debugstr_hstring(name));
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE file_statics_ReplaceWithStreamedFileFromUriAsync(IStorageFileStatics *iface, IStorageFile *file,
                                                                                 IUriRuntimeClass *uri, IRandomAccessStreamReference *thumbnail,
                                                                                 IAsyncOperation_StorageFile **operation)
{
    FIXME("file %p: streamed files are not supported, returning E_NOTIMPL\n", file);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static const IStorageFileStaticsVtbl file_statics_vtbl =
{
    file_statics_QueryInterface,
    file_statics_AddRef,
    file_statics_Release,
    file_statics_GetIids,
    file_statics_GetRuntimeClassName,
    file_statics_GetTrustLevel,
    file_statics_GetFileFromPathAsync,
    file_statics_GetFileFromApplicationUriAsync,
    file_statics_CreateStreamedFileAsync,
    file_statics_ReplaceWithStreamedFileAsync,
    file_statics_CreateStreamedFileFromUriAsync,
    file_statics_ReplaceWithStreamedFileFromUriAsync,
};

static struct file_factory file_factory_object =
{
    {&file_factory_vtbl},
    {&file_statics_vtbl},
    1,
};

IActivationFactory *storage_file_factory = &file_factory_object.IActivationFactory_iface;
