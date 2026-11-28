/* uwpshim - Windows.Gaming.XboxLive.Storage.GameSaveProvider (+ GameSaveContainer,
 * GameSave*Result, GameSave*InfoQuery, GameSaveBlobInfo, GameSaveContainerInfo).
 *
 * Connected storage backed by plain files: a provider for service
 * configuration id <scid> lives in <LocalState>\GameSaves\<scid>\, every
 * container is a directory below it, every blob a file in that directory and
 * the container display name is kept in the file ".displayname". */

#include "system_private.h"

#define SYS_GAMESAVE_QUOTA ((INT64)256 * 1024 * 1024)
#define SYS_DISPLAYNAME_FILE L".displayname"

static const WCHAR *sys_gamesave_status_name(GameSaveErrorStatus status)
{
    return status == GameSaveErrorStatus_Ok ? L"Ok" : L"error";
}

/* a single component: no separators, not ".", "..", "" and no leading dot */
static BOOL sys_gamesave_valid_name(const WCHAR *name)
{
    if (!name || !*name || *name == '.') return FALSE;
    return wcscspn(name, L"\\/:*?\"<>|") == wcslen(name);
}

/* ------------------------------------------------------------------------
 * Result objects: one struct for GameSaveProviderGetResult, GameSaveOperationResult,
 * GameSaveBlobGetResult, GameSaveBlobInfoGetResult and GameSaveContainerInfoGetResult
 * (all have Status; all but the operation result have Value).
 * ------------------------------------------------------------------------ */
enum sys_gsresult_kind
{
    GSRESULT_PROVIDER,
    GSRESULT_OPERATION,
    GSRESULT_BLOB,
    GSRESULT_BLOBINFO,
    GSRESULT_CONTAINERINFO,
};

struct sys_gsresult
{
    IGameSaveProviderGetResult IGameSaveProviderGetResult_iface;
    IGameSaveOperationResult IGameSaveOperationResult_iface;
    IGameSaveBlobGetResult IGameSaveBlobGetResult_iface;
    IGameSaveBlobInfoGetResult IGameSaveBlobInfoGetResult_iface;
    IGameSaveContainerInfoGetResult IGameSaveContainerInfoGetResult_iface;
    LONG ref;
    enum sys_gsresult_kind kind;
    GameSaveErrorStatus status;
    IUnknown *value;
};

static const struct
{
    const IID *iid;
    const IID *async_iid;
    const IID *handler_iid;
    size_t offset;
    const WCHAR *class_name;
    const WCHAR *async_name;
}
sys_gsresult_kinds[] =
{
    { &IID_IGameSaveProviderGetResult, &IID_IAsyncOperation_GameSaveProviderGetResult, &IID_IAsyncOperationCompletedHandler_GameSaveProviderGetResult,
      offsetof(struct sys_gsresult, IGameSaveProviderGetResult_iface), L"Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult",
      L"Windows.Foundation.IAsyncOperation`1<Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult>" },
    { &IID_IGameSaveOperationResult, &IID_IAsyncOperation_GameSaveOperationResult, &IID_IAsyncOperationCompletedHandler_GameSaveOperationResult,
      offsetof(struct sys_gsresult, IGameSaveOperationResult_iface), L"Windows.Gaming.XboxLive.Storage.GameSaveOperationResult",
      L"Windows.Foundation.IAsyncOperation`1<Windows.Gaming.XboxLive.Storage.GameSaveOperationResult>" },
    { &IID_IGameSaveBlobGetResult, &IID_IAsyncOperation_GameSaveBlobGetResult, &IID_IAsyncOperationCompletedHandler_GameSaveBlobGetResult,
      offsetof(struct sys_gsresult, IGameSaveBlobGetResult_iface), L"Windows.Gaming.XboxLive.Storage.GameSaveBlobGetResult",
      L"Windows.Foundation.IAsyncOperation`1<Windows.Gaming.XboxLive.Storage.GameSaveBlobGetResult>" },
    { &IID_IGameSaveBlobInfoGetResult, &IID_IAsyncOperation_GameSaveBlobInfoGetResult, &IID_IAsyncOperationCompletedHandler_GameSaveBlobInfoGetResult,
      offsetof(struct sys_gsresult, IGameSaveBlobInfoGetResult_iface), L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfoGetResult",
      L"Windows.Foundation.IAsyncOperation`1<Windows.Gaming.XboxLive.Storage.GameSaveBlobInfoGetResult>" },
    { &IID_IGameSaveContainerInfoGetResult, &IID_IAsyncOperation_GameSaveContainerInfoGetResult, &IID_IAsyncOperationCompletedHandler_GameSaveContainerInfoGetResult,
      offsetof(struct sys_gsresult, IGameSaveContainerInfoGetResult_iface), L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfoGetResult",
      L"Windows.Foundation.IAsyncOperation`1<Windows.Gaming.XboxLive.Storage.GameSaveContainerInfoGetResult>" },
};

static inline struct sys_gsresult *impl_from_IGameSaveProviderGetResult(IGameSaveProviderGetResult *iface)
{
    return CONTAINING_RECORD(iface, struct sys_gsresult, IGameSaveProviderGetResult_iface);
}

static HRESULT STDMETHODCALLTYPE sys_gsresult_QueryInterface(IGameSaveProviderGetResult *iface, REFIID iid, void **out)
{
    struct sys_gsresult *result = impl_from_IGameSaveProviderGetResult(iface);
    void *primary = (char *)result + sys_gsresult_kinds[result->kind].offset;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, sys_gsresult_kinds[result->kind].iid))
    {
        *out = primary;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    TRACE("gsresult (kind %d): %s not supported, returning E_NOINTERFACE\n", result->kind, debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE sys_gsresult_AddRef(IGameSaveProviderGetResult *iface)
{
    return InterlockedIncrement(&impl_from_IGameSaveProviderGetResult(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_gsresult_Release(IGameSaveProviderGetResult *iface)
{
    struct sys_gsresult *result = impl_from_IGameSaveProviderGetResult(iface);
    ULONG ref = InterlockedDecrement(&result->ref);
    if (!ref)
    {
        if (result->value) IUnknown_Release(result->value);
        free(result);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_gsresult_GetIids(IGameSaveProviderGetResult *iface, ULONG *iid_count, IID **iids)
{
    struct sys_gsresult *result = impl_from_IGameSaveProviderGetResult(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = *sys_gsresult_kinds[result->kind].iid;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gsresult_GetRuntimeClassName(IGameSaveProviderGetResult *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(sys_gsresult_kinds[impl_from_IGameSaveProviderGetResult(iface)->kind].class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_gsresult_GetTrustLevel(IGameSaveProviderGetResult *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gsresult_get_Status(IGameSaveProviderGetResult *iface, GameSaveErrorStatus *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IGameSaveProviderGetResult(iface)->status;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gsresult_get_Value(IGameSaveProviderGetResult *iface, void **value)
{
    struct sys_gsresult *result = impl_from_IGameSaveProviderGetResult(iface);
    if (!value) return E_POINTER;
    *value = result->value;
    if (result->value) IUnknown_AddRef(result->value);
    return S_OK;
}

/* every result interface has the same {IInspectable, get_Status[, get_Value]} shape; the
 * secondary interface members forward to the primary one through fixed offsets */
#define SYS_GSRESULT_FORWARD(pfx, iface_type, member)                                                              \
    static inline IGameSaveProviderGetResult *pfx##_primary(iface_type *iface)                                    \
    {                                                                                                             \
        return &CONTAINING_RECORD(iface, struct sys_gsresult, member)->IGameSaveProviderGetResult_iface;          \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)              \
    {                                                                                                             \
        return sys_gsresult_QueryInterface(pfx##_primary(iface), iid, out);                                       \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                                \
    {                                                                                                             \
        return sys_gsresult_AddRef(pfx##_primary(iface));                                                         \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                               \
    {                                                                                                             \
        return sys_gsresult_Release(pfx##_primary(iface));                                                        \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)               \
    {                                                                                                             \
        return sys_gsresult_GetIids(pfx##_primary(iface), iid_count, iids);                                       \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)            \
    {                                                                                                             \
        return sys_gsresult_GetRuntimeClassName(pfx##_primary(iface), class_name);                                \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)              \
    {                                                                                                             \
        return sys_gsresult_GetTrustLevel(pfx##_primary(iface), trust_level);                                     \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_get_Status(iface_type *iface, GameSaveErrorStatus *value)              \
    {                                                                                                             \
        return sys_gsresult_get_Status(pfx##_primary(iface), value);                                              \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE __attribute__((unused)) pfx##_get_Value(iface_type *iface, void **value)       \
    {                                                                                                             \
        return sys_gsresult_get_Value(pfx##_primary(iface), value);                                               \
    }

SYS_GSRESULT_FORWARD(sys_gsop, IGameSaveOperationResult, IGameSaveOperationResult_iface)
SYS_GSRESULT_FORWARD(sys_gsblob, IGameSaveBlobGetResult, IGameSaveBlobGetResult_iface)
SYS_GSRESULT_FORWARD(sys_gsblobinfo, IGameSaveBlobInfoGetResult, IGameSaveBlobInfoGetResult_iface)
SYS_GSRESULT_FORWARD(sys_gscontinfo, IGameSaveContainerInfoGetResult, IGameSaveContainerInfoGetResult_iface)

static const IGameSaveProviderGetResultVtbl sys_gsresult_vtbl =
{
    sys_gsresult_QueryInterface,
    sys_gsresult_AddRef,
    sys_gsresult_Release,
    sys_gsresult_GetIids,
    sys_gsresult_GetRuntimeClassName,
    sys_gsresult_GetTrustLevel,
    sys_gsresult_get_Status,
    sys_gsresult_get_Value,
};
static const IGameSaveOperationResultVtbl sys_gsop_vtbl =
{
    sys_gsop_QueryInterface,
    sys_gsop_AddRef,
    sys_gsop_Release,
    sys_gsop_GetIids,
    sys_gsop_GetRuntimeClassName,
    sys_gsop_GetTrustLevel,
    sys_gsop_get_Status,
};
static const IGameSaveBlobGetResultVtbl sys_gsblob_vtbl =
{
    sys_gsblob_QueryInterface,
    sys_gsblob_AddRef,
    sys_gsblob_Release,
    sys_gsblob_GetIids,
    sys_gsblob_GetRuntimeClassName,
    sys_gsblob_GetTrustLevel,
    sys_gsblob_get_Status,
    sys_gsblob_get_Value,
};
static const IGameSaveBlobInfoGetResultVtbl sys_gsblobinfo_vtbl =
{
    sys_gsblobinfo_QueryInterface,
    sys_gsblobinfo_AddRef,
    sys_gsblobinfo_Release,
    sys_gsblobinfo_GetIids,
    sys_gsblobinfo_GetRuntimeClassName,
    sys_gsblobinfo_GetTrustLevel,
    sys_gsblobinfo_get_Status,
    sys_gsblobinfo_get_Value,
};
static const IGameSaveContainerInfoGetResultVtbl sys_gscontinfo_vtbl =
{
    sys_gscontinfo_QueryInterface,
    sys_gscontinfo_AddRef,
    sys_gscontinfo_Release,
    sys_gscontinfo_GetIids,
    sys_gscontinfo_GetRuntimeClassName,
    sys_gscontinfo_GetTrustLevel,
    sys_gscontinfo_get_Status,
    sys_gscontinfo_get_Value,
};

/* Creates the result (taking over `value`) wrapped in a completed IAsyncOperation. */
static HRESULT sys_gsresult_async(enum sys_gsresult_kind kind, GameSaveErrorStatus status, IUnknown *value, void **out)
{
    struct sys_gsresult *result;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(result = calloc(1, sizeof(*result))))
    {
        if (value) IUnknown_Release(value);
        return E_OUTOFMEMORY;
    }
    result->IGameSaveProviderGetResult_iface.lpVtbl = &sys_gsresult_vtbl;
    result->IGameSaveOperationResult_iface.lpVtbl = &sys_gsop_vtbl;
    result->IGameSaveBlobGetResult_iface.lpVtbl = &sys_gsblob_vtbl;
    result->IGameSaveBlobInfoGetResult_iface.lpVtbl = &sys_gsblobinfo_vtbl;
    result->IGameSaveContainerInfoGetResult_iface.lpVtbl = &sys_gscontinfo_vtbl;
    result->ref = 1;
    result->kind = kind;
    result->status = status;
    result->value = value;
    TRACE("kind %d, status %ls, value %p\n", kind, sys_gamesave_status_name(status), value);
    return sys_async_unknown(sys_gsresult_kinds[kind].async_iid, sys_gsresult_kinds[kind].async_name, S_OK,
                             (IUnknown *)((char *)result + sys_gsresult_kinds[kind].offset), out);
}

/* ------------------------------------------------------------------------
 * GameSaveBlobInfo / GameSaveContainerInfo
 * ------------------------------------------------------------------------ */
struct sys_gsblobinfo_obj
{
    IGameSaveBlobInfo IGameSaveBlobInfo_iface;
    LONG ref;
    HSTRING name;
    UINT32 size;
};

static const struct iface_entry sys_gsblobinfo_obj_ifaces[] =
{
    IFACE_ENTRY(struct sys_gsblobinfo_obj, IGameSaveBlobInfo),
};

static void sys_gsblobinfo_obj_destroy(struct sys_gsblobinfo_obj *info)
{
    WindowsDeleteString(info->name);
    free(info);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_gsblobinfo_obj, IGameSaveBlobInfo, struct sys_gsblobinfo_obj, sys_gsblobinfo_obj_ifaces,
                            L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfo", sys_gsblobinfo_obj_destroy)

static HRESULT STDMETHODCALLTYPE sys_gsblobinfo_obj_get_Name(IGameSaveBlobInfo *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IGameSaveBlobInfo(iface)->name, value);
}
static HRESULT STDMETHODCALLTYPE sys_gsblobinfo_obj_get_Size(IGameSaveBlobInfo *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IGameSaveBlobInfo(iface)->size;
    return S_OK;
}

static const IGameSaveBlobInfoVtbl sys_gsblobinfo_obj_vtbl =
{
    sys_gsblobinfo_obj_QueryInterface,
    sys_gsblobinfo_obj_AddRef,
    sys_gsblobinfo_obj_Release,
    sys_gsblobinfo_obj_GetIids,
    sys_gsblobinfo_obj_GetRuntimeClassName,
    sys_gsblobinfo_obj_GetTrustLevel,
    sys_gsblobinfo_obj_get_Name,
    sys_gsblobinfo_obj_get_Size,
};

struct sys_gscontinfo_obj
{
    IGameSaveContainerInfo IGameSaveContainerInfo_iface;
    LONG ref;
    HSTRING name;
    HSTRING display_name;
    UINT64 total_size;
    DateTime modified;
};

static const struct iface_entry sys_gscontinfo_obj_ifaces[] =
{
    IFACE_ENTRY(struct sys_gscontinfo_obj, IGameSaveContainerInfo),
};

static void sys_gscontinfo_obj_destroy(struct sys_gscontinfo_obj *info)
{
    WindowsDeleteString(info->name);
    WindowsDeleteString(info->display_name);
    free(info);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_gscontinfo_obj, IGameSaveContainerInfo, struct sys_gscontinfo_obj, sys_gscontinfo_obj_ifaces,
                            L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfo", sys_gscontinfo_obj_destroy)

static HRESULT STDMETHODCALLTYPE sys_gscontinfo_obj_get_Name(IGameSaveContainerInfo *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IGameSaveContainerInfo(iface)->name, value);
}
static HRESULT STDMETHODCALLTYPE sys_gscontinfo_obj_TotalSize(IGameSaveContainerInfo *iface, UINT64 *result)
{
    if (!result) return E_POINTER;
    *result = impl_from_IGameSaveContainerInfo(iface)->total_size;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gscontinfo_obj_get_DisplayName(IGameSaveContainerInfo *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IGameSaveContainerInfo(iface)->display_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_gscontinfo_obj_get_LastModifiedTime(IGameSaveContainerInfo *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IGameSaveContainerInfo(iface)->modified;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gscontinfo_obj_get_NeedsSync(IGameSaveContainerInfo *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IGameSaveContainerInfoVtbl sys_gscontinfo_obj_vtbl =
{
    sys_gscontinfo_obj_QueryInterface,
    sys_gscontinfo_obj_AddRef,
    sys_gscontinfo_obj_Release,
    sys_gscontinfo_obj_GetIids,
    sys_gscontinfo_obj_GetRuntimeClassName,
    sys_gscontinfo_obj_GetTrustLevel,
    sys_gscontinfo_obj_get_Name,
    sys_gscontinfo_obj_TotalSize,
    sys_gscontinfo_obj_get_DisplayName,
    sys_gscontinfo_obj_get_LastModifiedTime,
    sys_gscontinfo_obj_get_NeedsSync,
};

/* ------------------------------------------------------------------------
 * Directory helpers
 * ------------------------------------------------------------------------ */
static HRESULT sys_gamesave_read_displayname(const WCHAR *dir, HSTRING *out)
{
    WCHAR *path = sys_path_join(dir, SYS_DISPLAYNAME_FILE);
    BYTE *data;
    UINT32 size;
    HRESULT hr;

    *out = NULL;
    if (!path) return E_OUTOFMEMORY;
    hr = sys_read_file(path, &data, &size);
    free(path);
    if (FAILED(hr)) return WindowsCreateString(L"", 0, out);
    hr = WindowsCreateString((const WCHAR *)data, size / sizeof(WCHAR), out);
    free(data);
    return hr;
}

/* blob infos of a container directory (files not starting with '.') */
static HRESULT sys_gamesave_list_blobs(const WCHAR *dir, const WCHAR *prefix, IUnknown ***items, UINT32 *count, UINT64 *total_size,
                                       FILETIME *latest)
{
    WCHAR *pattern = sys_path_join(dir, L"*");
    WIN32_FIND_DATAW data;
    HANDLE find;
    IUnknown **list = NULL;
    UINT32 n = 0, capacity = 0;
    HRESULT hr = S_OK;

    *items = NULL;
    *count = 0;
    if (total_size) *total_size = 0;
    if (latest) memset(latest, 0, sizeof(*latest));
    if (!pattern) return E_OUTOFMEMORY;
    find = FindFirstFileW(pattern, &data);
    free(pattern);
    if (find == INVALID_HANDLE_VALUE) return S_OK;
    do
    {
        struct sys_gsblobinfo_obj *info;
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (data.cFileName[0] == '.') continue;
        if (prefix && *prefix && _wcsnicmp(data.cFileName, prefix, wcslen(prefix))) continue;
        if (total_size) *total_size += ((UINT64)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        if (latest && CompareFileTime(&data.ftLastWriteTime, latest) > 0) *latest = data.ftLastWriteTime;
        if (!items) continue;
        if (n == capacity)
        {
            IUnknown **grown = realloc(list, (capacity ? capacity * 2 : 8) * sizeof(*list));
            if (!grown)
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            list = grown;
            capacity = capacity ? capacity * 2 : 8;
        }
        if (!(info = calloc(1, sizeof(*info))))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        info->IGameSaveBlobInfo_iface.lpVtbl = &sys_gsblobinfo_obj_vtbl;
        info->ref = 1;
        hstring_from_wide(data.cFileName, &info->name);
        info->size = data.nFileSizeLow;
        list[n++] = (IUnknown *)&info->IGameSaveBlobInfo_iface;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    if (FAILED(hr))
    {
        UINT32 i;
        for (i = 0; i < n; i++) IUnknown_Release(list[i]);
        free(list);
        return hr;
    }
    *items = list;
    *count = n;
    return S_OK;
}

static void sys_gamesave_free_items(IUnknown **items, UINT32 count)
{
    UINT32 i;
    for (i = 0; i < count; i++) IUnknown_Release(items[i]);
    free(items);
}

/* ------------------------------------------------------------------------
 * Provider / container objects
 * ------------------------------------------------------------------------ */
struct sys_gsprovider
{
    IGameSaveProvider IGameSaveProvider_iface;
    LONG ref;
    IUser *user;
    HSTRING scid;
    WCHAR *dir;
};

struct sys_gscontainer
{
    IGameSaveContainer IGameSaveContainer_iface;
    LONG ref;
    struct sys_gsprovider *provider;
    HSTRING name;
    WCHAR *dir;
};

struct sys_gsquery
{
    IGameSaveBlobInfoQuery IGameSaveBlobInfoQuery_iface;
    IGameSaveContainerInfoQuery IGameSaveContainerInfoQuery_iface;
    LONG ref;
    BOOL containers;             /* container query (provider) or blob query (container) */
    struct sys_gsprovider *provider;
    struct sys_gscontainer *container;
    WCHAR *prefix;
};

static const struct iface_entry sys_gsprovider_ifaces[] =
{
    IFACE_ENTRY(struct sys_gsprovider, IGameSaveProvider),
};
static const struct iface_entry sys_gscontainer_ifaces[] =
{
    IFACE_ENTRY(struct sys_gscontainer, IGameSaveContainer),
};

static void sys_gsprovider_destroy(struct sys_gsprovider *provider)
{
    if (provider->user) IUser_Release(provider->user);
    WindowsDeleteString(provider->scid);
    free(provider->dir);
    free(provider);
}
static void sys_gscontainer_destroy(struct sys_gscontainer *container)
{
    if (container->provider) IGameSaveProvider_Release(&container->provider->IGameSaveProvider_iface);
    WindowsDeleteString(container->name);
    free(container->dir);
    free(container);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_gsprovider, IGameSaveProvider, struct sys_gsprovider, sys_gsprovider_ifaces,
                            L"Windows.Gaming.XboxLive.Storage.GameSaveProvider", sys_gsprovider_destroy)
DEFINE_PRIMARY_IINSPECTABLE(sys_gscontainer, IGameSaveContainer, struct sys_gscontainer, sys_gscontainer_ifaces,
                            L"Windows.Gaming.XboxLive.Storage.GameSaveContainer", sys_gscontainer_destroy)

/* --- queries --- */
static const IGameSaveBlobInfoQueryVtbl sys_gsblobquery_vtbl;
static const IGameSaveContainerInfoQueryVtbl sys_gscontquery_vtbl;

static inline struct sys_gsquery *impl_from_IGameSaveBlobInfoQuery(IGameSaveBlobInfoQuery *iface)
{
    return CONTAINING_RECORD(iface, struct sys_gsquery, IGameSaveBlobInfoQuery_iface);
}
static inline struct sys_gsquery *impl_from_IGameSaveContainerInfoQuery(IGameSaveContainerInfoQuery *iface)
{
    return CONTAINING_RECORD(iface, struct sys_gsquery, IGameSaveContainerInfoQuery_iface);
}

static void sys_gsquery_destroy(struct sys_gsquery *query)
{
    if (query->provider) IGameSaveProvider_Release(&query->provider->IGameSaveProvider_iface);
    if (query->container) IGameSaveContainer_Release(&query->container->IGameSaveContainer_iface);
    free(query->prefix);
    free(query);
}

static HRESULT sys_gsquery_qi(struct sys_gsquery *query, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = query->containers ? (void *)&query->IGameSaveContainerInfoQuery_iface : (void *)&query->IGameSaveBlobInfoQuery_iface;
    else if (query->containers && IsEqualGUID(iid, &IID_IGameSaveContainerInfoQuery)) *out = &query->IGameSaveContainerInfoQuery_iface;
    else if (!query->containers && IsEqualGUID(iid, &IID_IGameSaveBlobInfoQuery)) *out = &query->IGameSaveBlobInfoQuery_iface;
    else return E_NOINTERFACE;
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG sys_gsquery_release(struct sys_gsquery *query)
{
    ULONG ref = InterlockedDecrement(&query->ref);
    if (!ref) sys_gsquery_destroy(query);
    return ref;
}

#define SYS_GSQUERY_INSPECTABLE(pfx, iface_type, classname)                                                       \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)              \
    {                                                                                                             \
        return sys_gsquery_qi(impl_from_##iface_type(iface), iid, out);                                           \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                                \
    {                                                                                                             \
        return InterlockedIncrement(&impl_from_##iface_type(iface)->ref);                                         \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                               \
    {                                                                                                             \
        return sys_gsquery_release(impl_from_##iface_type(iface));                                                \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)               \
    {                                                                                                             \
        if (!iid_count || !iids) return E_POINTER;                                                                \
        *iids = CoTaskMemAlloc(sizeof(IID));                                                                      \
        if (!*iids) return E_OUTOFMEMORY;                                                                         \
        (*iids)[0] = IID_##iface_type;                                                                            \
        *iid_count = 1;                                                                                           \
        return S_OK;                                                                                              \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)            \
    {                                                                                                             \
        if (!class_name) return E_POINTER;                                                                        \
        return hstring_from_wide(classname, class_name);                                                          \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)              \
    {                                                                                                             \
        if (!trust_level) return E_POINTER;                                                                       \
        *trust_level = BaseTrust;                                                                                 \
        return S_OK;                                                                                              \
    }

SYS_GSQUERY_INSPECTABLE(sys_gsblobquery, IGameSaveBlobInfoQuery, L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfoQuery")
SYS_GSQUERY_INSPECTABLE(sys_gscontquery, IGameSaveContainerInfoQuery, L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfoQuery")

static HRESULT sys_gsquery_create(struct sys_gsprovider *provider, struct sys_gscontainer *container, HSTRING prefix, void **out)
{
    struct sys_gsquery *query;

    *out = NULL;
    if (!(query = calloc(1, sizeof(*query)))) return E_OUTOFMEMORY;
    query->IGameSaveBlobInfoQuery_iface.lpVtbl = &sys_gsblobquery_vtbl;
    query->IGameSaveContainerInfoQuery_iface.lpVtbl = &sys_gscontquery_vtbl;
    query->ref = 1;
    query->containers = container == NULL;
    if ((query->provider = provider)) IGameSaveProvider_AddRef(&provider->IGameSaveProvider_iface);
    if ((query->container = container)) IGameSaveContainer_AddRef(&container->IGameSaveContainer_iface);
    query->prefix = sys_wide_dup(hstring_wide(prefix));
    *out = query->containers ? (void *)&query->IGameSaveContainerInfoQuery_iface : (void *)&query->IGameSaveBlobInfoQuery_iface;
    return S_OK;
}

/* blob infos of the query's container, [start, start+max) */
static HRESULT sys_gsblobquery_run(struct sys_gsquery *query, UINT32 start, UINT32 max, BOOL count_only, void **result)
{
    IUnknown **items;
    UINT32 count;
    ISysVector *vector;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = sys_gamesave_list_blobs(query->container->dir, query->prefix, &items, &count, NULL, NULL))) return hr;
    if (count_only)
    {
        sys_gamesave_free_items(items, count);
        return sys_async_uint32(&IID_IAsyncOperation_UINT32, L"Windows.Foundation.IAsyncOperation`1<UInt32>", S_OK, count, result);
    }
    if (start > count) start = count;
    if (max > count - start) max = count - start;
    hr = sys_vector_create(&sys_vector_type_gamesaveblobinfo, items + start, max, &vector);
    sys_gamesave_free_items(items, count);
    if (FAILED(hr)) return hr;
    return sys_gsresult_async(GSRESULT_BLOBINFO, GameSaveErrorStatus_Ok, (IUnknown *)vector, result);
}

static HRESULT STDMETHODCALLTYPE sys_gsblobquery_GetBlobInfoAsync(IGameSaveBlobInfoQuery *iface, void **result)
{
    return sys_gsblobquery_run(impl_from_IGameSaveBlobInfoQuery(iface), 0, ~0u, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_gsblobquery_GetBlobInfoWithIndexAndMaxAsync(IGameSaveBlobInfoQuery *iface, UINT32 start, UINT32 max, void **result)
{
    return sys_gsblobquery_run(impl_from_IGameSaveBlobInfoQuery(iface), start, max, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_gsblobquery_GetItemCountAsync(IGameSaveBlobInfoQuery *iface, void **result)
{
    return sys_gsblobquery_run(impl_from_IGameSaveBlobInfoQuery(iface), 0, 0, TRUE, result);
}

static const IGameSaveBlobInfoQueryVtbl sys_gsblobquery_vtbl =
{
    sys_gsblobquery_QueryInterface,
    sys_gsblobquery_AddRef,
    sys_gsblobquery_Release,
    sys_gsblobquery_GetIids,
    sys_gsblobquery_GetRuntimeClassName,
    sys_gsblobquery_GetTrustLevel,
    sys_gsblobquery_GetBlobInfoAsync,
    sys_gsblobquery_GetBlobInfoWithIndexAndMaxAsync,
    sys_gsblobquery_GetItemCountAsync,
};

/* container infos of the query's provider */
static HRESULT sys_gscontquery_run(struct sys_gsquery *query, UINT32 start, UINT32 max, BOOL count_only, void **result)
{
    WCHAR *pattern = sys_path_join(query->provider->dir, L"*");
    WIN32_FIND_DATAW data;
    HANDLE find;
    IUnknown **items = NULL;
    UINT32 n = 0, capacity = 0;
    ISysVector *vector;
    HRESULT hr = S_OK;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!pattern) return E_OUTOFMEMORY;
    find = FindFirstFileW(pattern, &data);
    free(pattern);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            struct sys_gscontinfo_obj *info;
            WCHAR *dir;
            UINT64 total = 0;
            FILETIME latest;
            IUnknown **blobs;
            UINT32 blob_count;

            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || data.cFileName[0] == '.') continue;
            if (query->prefix && *query->prefix && _wcsnicmp(data.cFileName, query->prefix, wcslen(query->prefix))) continue;
            if (n == capacity)
            {
                IUnknown **grown = realloc(items, (capacity ? capacity * 2 : 8) * sizeof(*items));
                if (!grown)
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                items = grown;
                capacity = capacity ? capacity * 2 : 8;
            }
            if (!(info = calloc(1, sizeof(*info))) || !(dir = sys_path_join(query->provider->dir, data.cFileName)))
            {
                free(info);
                hr = E_OUTOFMEMORY;
                break;
            }
            info->IGameSaveContainerInfo_iface.lpVtbl = &sys_gscontinfo_obj_vtbl;
            info->ref = 1;
            hstring_from_wide(data.cFileName, &info->name);
            sys_gamesave_read_displayname(dir, &info->display_name);
            if (SUCCEEDED(sys_gamesave_list_blobs(dir, NULL, &blobs, &blob_count, &total, &latest)))
                sys_gamesave_free_items(blobs, blob_count);
            if (!latest.dwLowDateTime && !latest.dwHighDateTime) latest = data.ftLastWriteTime;
            info->total_size = total;
            info->modified.UniversalTime = ((INT64)latest.dwHighDateTime << 32) | latest.dwLowDateTime;
            free(dir);
            items[n++] = (IUnknown *)&info->IGameSaveContainerInfo_iface;
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    if (FAILED(hr))
    {
        sys_gamesave_free_items(items, n);
        return hr;
    }
    if (count_only)
    {
        sys_gamesave_free_items(items, n);
        return sys_async_uint32(&IID_IAsyncOperation_UINT32, L"Windows.Foundation.IAsyncOperation`1<UInt32>", S_OK, n, result);
    }
    if (start > n) start = n;
    if (max > n - start) max = n - start;
    hr = sys_vector_create(&sys_vector_type_gamesavecontainerinfo, items + start, max, &vector);
    sys_gamesave_free_items(items, n);
    if (FAILED(hr)) return hr;
    return sys_gsresult_async(GSRESULT_CONTAINERINFO, GameSaveErrorStatus_Ok, (IUnknown *)vector, result);
}

static HRESULT STDMETHODCALLTYPE sys_gscontquery_GetContainerInfoAsync(IGameSaveContainerInfoQuery *iface, void **result)
{
    return sys_gscontquery_run(impl_from_IGameSaveContainerInfoQuery(iface), 0, ~0u, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_gscontquery_GetContainerInfoWithIndexAndMaxAsync(IGameSaveContainerInfoQuery *iface, UINT32 start,
                                                                                      UINT32 max, void **result)
{
    return sys_gscontquery_run(impl_from_IGameSaveContainerInfoQuery(iface), start, max, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_gscontquery_GetItemCountAsync(IGameSaveContainerInfoQuery *iface, void **result)
{
    return sys_gscontquery_run(impl_from_IGameSaveContainerInfoQuery(iface), 0, 0, TRUE, result);
}

static const IGameSaveContainerInfoQueryVtbl sys_gscontquery_vtbl =
{
    sys_gscontquery_QueryInterface,
    sys_gscontquery_AddRef,
    sys_gscontquery_Release,
    sys_gscontquery_GetIids,
    sys_gscontquery_GetRuntimeClassName,
    sys_gscontquery_GetTrustLevel,
    sys_gscontquery_GetContainerInfoAsync,
    sys_gscontquery_GetContainerInfoWithIndexAndMaxAsync,
    sys_gscontquery_GetItemCountAsync,
};

/* --- IGameSaveContainer --- */
static HRESULT STDMETHODCALLTYPE sys_gscontainer_get_Name(IGameSaveContainer *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IGameSaveContainer(iface)->name, value);
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_get_Provider(IGameSaveContainer *iface, IGameSaveProvider **value)
{
    struct sys_gscontainer *container = impl_from_IGameSaveContainer(iface);
    if (!value) return E_POINTER;
    *value = &container->provider->IGameSaveProvider_iface;
    IGameSaveProvider_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_SubmitUpdatesAsync(IGameSaveContainer *iface, IUnknown *blobs_to_write,
                                                                    IIterable_HSTRING *blobs_to_delete, HSTRING display_name, void **result)
{
    struct sys_gscontainer *container = impl_from_IGameSaveContainer(iface);
    HSTRING *keys = NULL, *names = NULL;
    IUnknown **values = NULL;
    UINT32 i, count = 0, delete_count = 0;
    GameSaveErrorStatus status = GameSaveErrorStatus_Ok;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    TRACE("container %ls (%ls)\n", hstring_wide(container->name), container->dir);
    if (FAILED(hr = sys_create_directory_tree(container->dir)))
    {
        WARN("cannot create %ls (hr %#lx)\n", container->dir, (unsigned long)hr);
        return sys_gsresult_async(GSRESULT_OPERATION, GameSaveErrorStatus_NoAccess, NULL, result);
    }
    if (blobs_to_write && FAILED(hr = sys_mapview_entries(blobs_to_write, &IID_IIterable_IKeyValuePair_HSTRING_IBuffer, &keys, &values, &count)))
    {
        WARN("cannot iterate blobsToWrite (hr %#lx)\n", (unsigned long)hr);
        return hr;
    }
    for (i = 0; i < count && status == GameSaveErrorStatus_Ok; i++)
    {
        const WCHAR *name = hstring_wide(keys[i]);
        BYTE *data = NULL;
        UINT32 length = 0;
        WCHAR *path;

        if (!sys_gamesave_valid_name(name) || !values[i] || FAILED(sys_buffer_bytes((IBuffer *)values[i], &data, &length, NULL)))
        {
            WARN("invalid blob %ls\n", name);
            status = GameSaveErrorStatus_InvalidContainerName;
            break;
        }
        if (!(path = sys_path_join(container->dir, name)))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        hr = sys_write_file(path, data, length);
        TRACE("wrote %ls (%u bytes), hr %#lx\n", path, length, (unsigned long)hr);
        free(path);
        if (FAILED(hr)) status = GameSaveErrorStatus_NoAccess;
    }
    sys_mapview_free_entries(keys, values, count);
    if (status == GameSaveErrorStatus_Ok && blobs_to_delete && SUCCEEDED(sys_iterable_strings(blobs_to_delete, &names, &delete_count)))
    {
        for (i = 0; i < delete_count; i++)
        {
            const WCHAR *name = hstring_wide(names[i]);
            WCHAR *path;
            if (!sys_gamesave_valid_name(name) || !(path = sys_path_join(container->dir, name))) continue;
            if (!DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND) WARN("cannot delete %ls\n", path);
            else TRACE("deleted %ls\n", path);
            free(path);
        }
        sys_strings_free(names, delete_count);
    }
    if (status == GameSaveErrorStatus_Ok && display_name && WindowsGetStringLen(display_name))
    {
        WCHAR *path = sys_path_join(container->dir, SYS_DISPLAYNAME_FILE);
        if (path)
        {
            sys_write_file(path, hstring_wide(display_name), WindowsGetStringLen(display_name) * sizeof(WCHAR));
            free(path);
        }
    }
    if (FAILED(hr)) return hr;
    return sys_gsresult_async(GSRESULT_OPERATION, status, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_ReadAsync(IGameSaveContainer *iface, IUnknown *blobs_to_read, void **result)
{
    struct sys_gscontainer *container = impl_from_IGameSaveContainer(iface);
    HSTRING *keys = NULL;
    IUnknown **values = NULL;
    UINT32 i, count = 0;
    GameSaveErrorStatus status = GameSaveErrorStatus_Ok;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = sys_mapview_entries(blobs_to_read, &IID_IIterable_IKeyValuePair_HSTRING_IBuffer, &keys, &values, &count))) return hr;
    for (i = 0; i < count && status == GameSaveErrorStatus_Ok; i++)
    {
        const WCHAR *name = hstring_wide(keys[i]);
        BYTE *dest = NULL, *data = NULL;
        UINT32 capacity = 0, size = 0;
        WCHAR *path;

        if (!sys_gamesave_valid_name(name) || !values[i] || FAILED(sys_buffer_bytes((IBuffer *)values[i], &dest, NULL, &capacity)))
        {
            status = GameSaveErrorStatus_InvalidContainerName;
            break;
        }
        if (!(path = sys_path_join(container->dir, name)))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        hr = sys_read_file(path, &data, &size);
        TRACE("read %ls -> %u bytes, hr %#lx (capacity %u)\n", path, size, (unsigned long)hr, capacity);
        free(path);
        if (FAILED(hr))
        {
            status = GameSaveErrorStatus_BlobNotFound;
            hr = S_OK;
            break;
        }
        if (size > capacity) status = GameSaveErrorStatus_ProvidedBufferTooSmall;
        else
        {
            memcpy(dest, data, size);
            IBuffer_put_Length((IBuffer *)values[i], size);
        }
        free(data);
    }
    sys_mapview_free_entries(keys, values, count);
    if (FAILED(hr)) return hr;
    return sys_gsresult_async(GSRESULT_OPERATION, status, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_GetAsync(IGameSaveContainer *iface, IIterable_HSTRING *blobs_to_read, void **result)
{
    struct sys_gscontainer *container = impl_from_IGameSaveContainer(iface);
    HSTRING *names = NULL;
    IUnknown **buffers = NULL;
    UINT32 i, count = 0, n = 0;
    GameSaveErrorStatus status = GameSaveErrorStatus_Ok;
    ISysMapView *map = NULL;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = sys_iterable_strings(blobs_to_read, &names, &count))) return hr;
    if (count && !(buffers = calloc(count, sizeof(*buffers))))
    {
        sys_strings_free(names, count);
        return E_OUTOFMEMORY;
    }
    for (i = 0; i < count; i++)
    {
        const WCHAR *name = hstring_wide(names[i]);
        BYTE *data = NULL;
        UINT32 size = 0;
        WCHAR *path;
        IBuffer *buffer;

        if (!sys_gamesave_valid_name(name) || !(path = sys_path_join(container->dir, name)))
        {
            status = GameSaveErrorStatus_InvalidContainerName;
            break;
        }
        hr = sys_read_file(path, &data, &size);
        TRACE("read %ls -> %u bytes, hr %#lx\n", path, size, (unsigned long)hr);
        free(path);
        if (FAILED(hr))
        {
            status = GameSaveErrorStatus_BlobNotFound;
            hr = S_OK;
            break;
        }
        hr = sys_buffer_create(data, size, &buffer);
        free(data);
        if (FAILED(hr)) break;
        buffers[n++] = (IUnknown *)buffer;
    }
    if (SUCCEEDED(hr) && status == GameSaveErrorStatus_Ok)
        hr = sys_mapview_create(&sys_mapview_type_buffer, names, buffers, n, &map);
    for (i = 0; i < n; i++) IUnknown_Release(buffers[i]);
    free(buffers);
    sys_strings_free(names, count);
    if (FAILED(hr)) return hr;
    return sys_gsresult_async(GSRESULT_BLOB, status, (IUnknown *)map, result);
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_SubmitPropertySetUpdatesAsync(IGameSaveContainer *iface, IPropertySet *blobs_to_write,
                                                                               IIterable_HSTRING *blobs_to_delete, HSTRING display_name,
                                                                               void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_gscontainer_CreateBlobInfoQuery(IGameSaveContainer *iface, HSTRING prefix, IGameSaveBlobInfoQuery **result)
{
    struct sys_gscontainer *container = impl_from_IGameSaveContainer(iface);
    if (!result) return E_POINTER;
    return sys_gsquery_create(container->provider, container, prefix, (void **)result);
}

static const IGameSaveContainerVtbl sys_gscontainer_vtbl =
{
    sys_gscontainer_QueryInterface,
    sys_gscontainer_AddRef,
    sys_gscontainer_Release,
    sys_gscontainer_GetIids,
    sys_gscontainer_GetRuntimeClassName,
    sys_gscontainer_GetTrustLevel,
    sys_gscontainer_get_Name,
    sys_gscontainer_get_Provider,
    sys_gscontainer_SubmitUpdatesAsync,
    sys_gscontainer_ReadAsync,
    sys_gscontainer_GetAsync,
    sys_gscontainer_SubmitPropertySetUpdatesAsync,
    sys_gscontainer_CreateBlobInfoQuery,
};

/* --- IGameSaveProvider --- */
static HRESULT STDMETHODCALLTYPE sys_gsprovider_get_User(IGameSaveProvider *iface, IUser **value)
{
    struct sys_gsprovider *provider = impl_from_IGameSaveProvider(iface);
    if (!value) return E_POINTER;
    *value = provider->user;
    if (*value) IUser_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_CreateContainer(IGameSaveProvider *iface, HSTRING name, IGameSaveContainer **result)
{
    struct sys_gsprovider *provider = impl_from_IGameSaveProvider(iface);
    struct sys_gscontainer *container;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!sys_gamesave_valid_name(hstring_wide(name)))
    {
        WARN("invalid container name %s\n", debugstr_hstring(name));
        return E_INVALIDARG;
    }
    if (!(container = calloc(1, sizeof(*container)))) return E_OUTOFMEMORY;
    container->IGameSaveContainer_iface.lpVtbl = &sys_gscontainer_vtbl;
    container->ref = 1;
    container->provider = provider;
    IGameSaveProvider_AddRef(iface);
    if (FAILED(hr = WindowsDuplicateString(name, &container->name)) || !(container->dir = sys_path_join(provider->dir, hstring_wide(name))))
    {
        sys_gscontainer_destroy(container);
        return FAILED(hr) ? hr : E_OUTOFMEMORY;
    }
    TRACE("%s -> %p (%ls)\n", debugstr_hstring(name), container, container->dir);
    *result = &container->IGameSaveContainer_iface;
    return S_OK;
}
static HRESULT sys_gamesave_delete_tree(const WCHAR *path)
{
    DWORD attrs = GetFileAttributesW(path);
    WIN32_FIND_DATAW data;
    HANDLE find;
    WCHAR *pattern;
    HRESULT hr = S_OK;

    if (attrs == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(path) ? S_OK : sys_hr_from_last_error();
    if (!(pattern = sys_path_join(path, L"*"))) return E_OUTOFMEMORY;
    find = FindFirstFileW(pattern, &data);
    free(pattern);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            WCHAR *child;
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            if (!(child = sys_path_join(path, data.cFileName)))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            hr = sys_gamesave_delete_tree(child);
            free(child);
            if (FAILED(hr)) break;
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    if (FAILED(hr)) return hr;
    return RemoveDirectoryW(path) ? S_OK : sys_hr_from_last_error();
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_DeleteContainerAsync(IGameSaveProvider *iface, HSTRING name, void **result)
{
    struct sys_gsprovider *provider = impl_from_IGameSaveProvider(iface);
    WCHAR *dir;
    HRESULT hr;
    GameSaveErrorStatus status = GameSaveErrorStatus_Ok;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!sys_gamesave_valid_name(hstring_wide(name))) return sys_gsresult_async(GSRESULT_OPERATION, GameSaveErrorStatus_InvalidContainerName, NULL, result);
    if (!(dir = sys_path_join(provider->dir, hstring_wide(name)))) return E_OUTOFMEMORY;
    hr = sys_gamesave_delete_tree(dir);
    TRACE("%ls -> hr %#lx\n", dir, (unsigned long)hr);
    free(dir);
    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && hr != HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND))
        status = GameSaveErrorStatus_NoAccess;
    return sys_gsresult_async(GSRESULT_OPERATION, status, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_CreateContainerInfoQuery(IGameSaveProvider *iface, IGameSaveContainerInfoQuery **result)
{
    if (!result) return E_POINTER;
    return sys_gsquery_create(impl_from_IGameSaveProvider(iface), NULL, NULL, (void **)result);
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_CreateContainerInfoQueryWithName(IGameSaveProvider *iface, HSTRING prefix,
                                                                                 IGameSaveContainerInfoQuery **result)
{
    if (!result) return E_POINTER;
    return sys_gsquery_create(impl_from_IGameSaveProvider(iface), NULL, prefix, (void **)result);
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_GetRemainingBytesInQuotaAsync(IGameSaveProvider *iface, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return sys_async_int64(&IID_IAsyncOperation_INT64, L"Windows.Foundation.IAsyncOperation`1<Int64>", S_OK, SYS_GAMESAVE_QUOTA, result);
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_get_ContainersChangedSinceLastSync(IGameSaveProvider *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_string_vector_create(NULL, 0, FALSE, (IVector_HSTRING **)value);
}

static const IGameSaveProviderVtbl sys_gsprovider_vtbl =
{
    sys_gsprovider_QueryInterface,
    sys_gsprovider_AddRef,
    sys_gsprovider_Release,
    sys_gsprovider_GetIids,
    sys_gsprovider_GetRuntimeClassName,
    sys_gsprovider_GetTrustLevel,
    sys_gsprovider_get_User,
    sys_gsprovider_CreateContainer,
    sys_gsprovider_DeleteContainerAsync,
    sys_gsprovider_CreateContainerInfoQuery,
    sys_gsprovider_CreateContainerInfoQueryWithName,
    sys_gsprovider_GetRemainingBytesInQuotaAsync,
    sys_gsprovider_get_ContainersChangedSinceLastSync,
};

/* ------------------------------------------------------------------------
 * GameSaveProvider statics
 * ------------------------------------------------------------------------ */
struct sys_gsprovider_factory
{
    IActivationFactory IActivationFactory_iface;
    IGameSaveProviderStatics IGameSaveProviderStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_gsprovider_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_gsprovider_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_gsprovider_factory, IGameSaveProviderStatics),
};

SYS_DEFINE_FACTORY(sys_gsprovider, struct sys_gsprovider_factory, sys_gsprovider_factory_ifaces,
                   L"Windows.Gaming.XboxLive.Storage.GameSaveProvider", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_gsprovider_statics, IGameSaveProviderStatics, struct sys_gsprovider_factory)

static HRESULT sys_gsprovider_get(IUser *user, HSTRING scid, void **result)
{
    struct sys_gsprovider *provider;
    const WCHAR *local_state = sys_package_local_state();
    WCHAR *safe_scid, *p, *base;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!local_state) return sys_gsresult_async(GSRESULT_PROVIDER, GameSaveErrorStatus_NoAccess, NULL, result);
    if (!(provider = calloc(1, sizeof(*provider)))) return E_OUTOFMEMORY;
    provider->IGameSaveProvider_iface.lpVtbl = &sys_gsprovider_vtbl;
    provider->ref = 1;
    if ((provider->user = user)) IUser_AddRef(user);
    WindowsDuplicateString(scid, &provider->scid);
    /* the service configuration id as a directory name */
    safe_scid = sys_wide_dup(WindowsGetStringLen(scid) ? hstring_wide(scid) : L"default");
    if (safe_scid)
        for (p = safe_scid; *p; p++)
            if (wcschr(L"\\/:*?\"<>|", *p)) *p = '_';
    base = sys_path_join(local_state, L"GameSaves");
    provider->dir = (safe_scid && base) ? sys_path_join(base, safe_scid) : NULL;
    free(safe_scid);
    free(base);
    if (!provider->dir)
    {
        sys_gsprovider_destroy(provider);
        return E_OUTOFMEMORY;
    }
    if (FAILED(hr = sys_create_directory_tree(provider->dir)))
    {
        WARN("cannot create %ls (hr %#lx)\n", provider->dir, (unsigned long)hr);
        sys_gsprovider_destroy(provider);
        return sys_gsresult_async(GSRESULT_PROVIDER, GameSaveErrorStatus_NoAccess, NULL, result);
    }
    TRACE("user %p, scid %s -> provider %p (%ls)\n", user, debugstr_hstring(scid), provider, provider->dir);
    return sys_gsresult_async(GSRESULT_PROVIDER, GameSaveErrorStatus_Ok, (IUnknown *)&provider->IGameSaveProvider_iface, result);
}

static HRESULT STDMETHODCALLTYPE sys_gsprovider_statics_GetForUserAsync(IGameSaveProviderStatics *iface, IUser *user, HSTRING scid, void **result)
{
    return sys_gsprovider_get(user, scid, result);
}
static HRESULT STDMETHODCALLTYPE sys_gsprovider_statics_GetSyncOnDemandForUserAsync(IGameSaveProviderStatics *iface, IUser *user, HSTRING scid,
                                                                                    void **result)
{
    return sys_gsprovider_get(user, scid, result);
}

static const IGameSaveProviderStaticsVtbl sys_gsprovider_statics_vtbl =
{
    sys_gsprovider_statics_QueryInterface,
    sys_gsprovider_statics_AddRef,
    sys_gsprovider_statics_Release,
    sys_gsprovider_statics_GetIids,
    sys_gsprovider_statics_GetRuntimeClassName,
    sys_gsprovider_statics_GetTrustLevel,
    sys_gsprovider_statics_GetForUserAsync,
    sys_gsprovider_statics_GetSyncOnDemandForUserAsync,
};

static struct sys_gsprovider_factory sys_gsprovider_factory_object =
{
    { &sys_gsprovider_factory_vtbl },
    { &sys_gsprovider_statics_vtbl },
    1,
};
IActivationFactory *sys_gamesaveprovider_factory = &sys_gsprovider_factory_object.IActivationFactory_iface;
