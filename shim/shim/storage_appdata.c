/* uwpshim - Windows.Storage.ApplicationData (IApplicationData/2/3 + statics),
 * ApplicationDataContainer (in-memory settings), SetVersionRequest/Deferral.
 *
 * State folders live where a packaged app would find them under Wine:
 *   <LOCALAPPDATA>\Packages\<family>\{LocalState,RoamingState,TempState,LocalCache,Settings}
 * The package family name ("Name_publisherid") comes from the environment
 * variable UWPSHIM_PACKAGE_FAMILY or from the <Identity> element of the
 * AppxManifest.xml next to the exe (publisher id = storage_pkgid.c). */

#include "storage_private.h"
#include "storage_pkgid.h"

/* FOLDERID_LocalAppData {F1B32785-6FBA-4FCF-9D55-7B8E7F157091} */
static const GUID folderid_local_appdata = { 0xf1b32785, 0x6fba, 0x4fcf, { 0x9d, 0x55, 0x7b, 0x8e, 0x7f, 0x15, 0x70, 0x91 } };
HRESULT WINAPI SHGetKnownFolderPath(REFGUID rfid, DWORD flags, HANDLE token, PWSTR *path); /* shell32 (linked by default) */

/* ------------------------------------------------------------------------
 * Package identity and state folders
 * ------------------------------------------------------------------------ */
static WCHAR exe_dir[MAX_PATH];
static WCHAR family_name[512];
static WCHAR package_root[MAX_PATH]; /* <LOCALAPPDATA>\Packages\<family> */
static BOOL identity_initialized;

static void xml_unescape(WCHAR *text)
{
    static const struct { const WCHAR *entity; WCHAR ch; } entities[] =
    {
        { L"&amp;", '&' }, { L"&quot;", '"' }, { L"&apos;", '\'' }, { L"&lt;", '<' }, { L"&gt;", '>' },
    };
    WCHAR *src = text, *dst = text;
    size_t i, len;

    while (*src)
    {
        if (*src == '&')
        {
            for (i = 0; i < ARRAY_SIZE(entities); i++)
            {
                len = wcslen(entities[i].entity);
                if (!wcsncmp(src, entities[i].entity, len))
                {
                    *dst++ = entities[i].ch;
                    src += len;
                    break;
                }
            }
            if (i < ARRAY_SIZE(entities)) continue;
        }
        *dst++ = *src++;
    }
    *dst = 0;
}

/* Value of attribute `name` inside [start, end), unescaped into out. */
static BOOL xml_attribute(const WCHAR *start, const WCHAR *end, const WCHAR *name, WCHAR *out, size_t out_len)
{
    size_t name_len = wcslen(name);
    const WCHAR *p = start, *value, *close;

    while ((p = wcsstr(p, name)) && p < end)
    {
        const WCHAR *q = p + name_len;
        if (p > start && iswspace(p[-1]) && *q == '=' && (q[1] == '"' || q[1] == '\''))
        {
            value = q + 2;
            close = wcschr(value, q[1]);
            if (!close || close > end || (size_t)(close - value) >= out_len) return FALSE;
            memcpy(out, value, (close - value) * sizeof(WCHAR));
            out[close - value] = 0;
            xml_unescape(out);
            return TRUE;
        }
        p = q;
    }
    return FALSE;
}

/* Reads Name and Publisher from the <Identity> element of an AppxManifest. */
static BOOL manifest_identity(const WCHAR *path, WCHAR *name, size_t name_len, WCHAR *publisher, size_t publisher_len)
{
    BYTE *data;
    UINT32 size;
    WCHAR *text = NULL;
    const WCHAR *start, *end;
    BOOL ok = FALSE;
    int len;

    if (FAILED(storage_read_file(path, &data, &size))) return FALSE;
    if (size >= 2 && data[0] == 0xff && data[1] == 0xfe)
    {
        len = (size - 2) / 2;
        if ((text = malloc((len + 1) * sizeof(WCHAR))))
        {
            memcpy(text, data + 2, len * sizeof(WCHAR));
            text[len] = 0;
        }
    }
    else
    {
        const char *utf8 = (const char *)data;
        if (size >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf)
        {
            utf8 += 3;
            size -= 3;
        }
        len = size ? MultiByteToWideChar(CP_UTF8, 0, utf8, size, NULL, 0) : 0;
        if ((text = malloc((len + 1) * sizeof(WCHAR))))
        {
            if (len) MultiByteToWideChar(CP_UTF8, 0, utf8, size, text, len);
            text[len] = 0;
        }
    }
    free(data);
    if (!text) return FALSE;

    if ((start = wcsstr(text, L"<Identity")) && (end = wcschr(start, '>')))
        ok = xml_attribute(start, end, L"Name", name, name_len) && xml_attribute(start, end, L"Publisher", publisher, publisher_len);
    free(text);
    return ok;
}

static void init_identity(void)
{
    WCHAR *slash, *local_appdata = NULL, manifest[MAX_PATH], name[256], publisher[1024];
    char id[14];
    DWORD len;

    EnterCriticalSection(&uwpshim_cs);
    if (identity_initialized)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return;
    }

    GetModuleFileNameW(NULL, exe_dir, ARRAY_SIZE(exe_dir));
    if ((slash = wcsrchr(exe_dir, '\\'))) *slash = 0;

    if (GetEnvironmentVariableW(L"UWPSHIM_PACKAGE_FAMILY", family_name, ARRAY_SIZE(family_name)) && family_name[0])
    {
        TRACE("package family %ls from UWPSHIM_PACKAGE_FAMILY\n", family_name);
    }
    else if (swprintf(manifest, ARRAY_SIZE(manifest), L"%ls\\AppxManifest.xml", exe_dir) > 0
             && manifest_identity(manifest, name, ARRAY_SIZE(name), publisher, ARRAY_SIZE(publisher)))
    {
        uwpshim_publisher_id((const uint16_t *)publisher, wcslen(publisher), id);
        swprintf(family_name, ARRAY_SIZE(family_name), L"%ls_%hs", name, id);
        TRACE("package family %ls from %ls (publisher %ls)\n", family_name, manifest, publisher);
    }
    else
    {
        const WCHAR *exe = slash ? slash + 1 : L"app";
        WCHAR *dot;
        wcsncpy(name, exe, ARRAY_SIZE(name) - 1);
        name[ARRAY_SIZE(name) - 1] = 0;
        if ((dot = wcsrchr(name, '.'))) *dot = 0;
        uwpshim_publisher_id((const uint16_t *)L"CN=uwpshim", 10, id);
        swprintf(family_name, ARRAY_SIZE(family_name), L"%ls_%hs", name[0] ? name : L"app", id);
        WARN("no AppxManifest.xml in %ls and UWPSHIM_PACKAGE_FAMILY not set, using package family %ls\n", exe_dir, family_name);
    }

    if (SUCCEEDED(SHGetKnownFolderPath(&folderid_local_appdata, 0, NULL, &local_appdata)) && local_appdata)
    {
        swprintf(package_root, ARRAY_SIZE(package_root), L"%ls\\Packages\\%ls", local_appdata, family_name);
        CoTaskMemFree(local_appdata);
    }
    else if ((len = GetEnvironmentVariableW(L"LOCALAPPDATA", manifest, ARRAY_SIZE(manifest))) && len < ARRAY_SIZE(manifest))
        swprintf(package_root, ARRAY_SIZE(package_root), L"%ls\\Packages\\%ls", manifest, family_name);
    else if ((len = GetEnvironmentVariableW(L"USERPROFILE", manifest, ARRAY_SIZE(manifest))) && len < ARRAY_SIZE(manifest))
        swprintf(package_root, ARRAY_SIZE(package_root), L"%ls\\AppData\\Local\\Packages\\%ls", manifest, family_name);
    else
        swprintf(package_root, ARRAY_SIZE(package_root), L"C:\\Packages\\%ls", family_name);
    TRACE("package root %ls\n", package_root);

    identity_initialized = TRUE;
    LeaveCriticalSection(&uwpshim_cs);
}

const WCHAR *appdata_package_family(void)
{
    init_identity();
    return family_name;
}

const WCHAR *appdata_exe_directory(void)
{
    init_identity();
    return exe_dir;
}

static const WCHAR *locality_subdir(ApplicationDataLocality locality)
{
    switch (locality)
    {
    case ApplicationDataLocality_Local: return L"LocalState";
    case ApplicationDataLocality_Roaming: return L"RoamingState";
    case ApplicationDataLocality_Temporary: return L"TempState";
    case ApplicationDataLocality_LocalCache: return L"LocalCache";
    default: return NULL;
    }
}

static HRESULT package_subdir_path(const WCHAR *subdir, WCHAR **path)
{
    HRESULT hr;

    init_identity();
    *path = NULL;
    if (!(*path = path_join(package_root, subdir))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_create_directory_tree(*path)))
    {
        WARN("cannot create %ls, hr %#lx\n", *path, (unsigned long)hr);
        free(*path);
        *path = NULL;
        return hr;
    }
    return S_OK;
}

HRESULT appdata_folder_path(ApplicationDataLocality locality, WCHAR **path)
{
    const WCHAR *subdir = locality_subdir(locality);

    *path = NULL;
    if (!subdir) return E_INVALIDARG;
    return package_subdir_path(subdir, path);
}

/* The version is persisted in <package root>\Settings\uwpshim.version */
static HRESULT version_file_path(WCHAR **path)
{
    WCHAR *settings;
    HRESULT hr;

    *path = NULL;
    if (FAILED(hr = package_subdir_path(L"Settings", &settings))) return hr;
    *path = path_join(settings, L"uwpshim.version");
    free(settings);
    return *path ? S_OK : E_OUTOFMEMORY;
}

static UINT32 load_version(void)
{
    WCHAR *path;
    BYTE *data;
    UINT32 size, version = 0;

    if (FAILED(version_file_path(&path))) return 0;
    if (SUCCEEDED(storage_read_file(path, &data, &size)))
    {
        version = (UINT32)strtoul((const char *)data, NULL, 10);
        free(data);
    }
    free(path);
    return version;
}

static void save_version(UINT32 version)
{
    WCHAR *path;
    char text[16];

    if (FAILED(version_file_path(&path))) return;
    snprintf(text, sizeof(text), "%u", version);
    if (FAILED(storage_write_file(path, text, (UINT32)strlen(text), FALSE))) WARN("cannot write %ls\n", path);
    free(path);
}

/* ------------------------------------------------------------------------
 * ApplicationDataContainer
 * ------------------------------------------------------------------------ */
struct container
{
    IApplicationDataContainer IApplicationDataContainer_iface;
    LONG ref;
    WCHAR *name;
    ApplicationDataLocality locality;
    IPropertySet *values;
    struct container **children;
    UINT32 count, capacity;
};

static const struct iface_entry container_table[] =
{
    IFACE_ENTRY(struct container, IApplicationDataContainer),
};

static void container_destroy(struct container *container)
{
    UINT32 i;

    TRACE("container %p (%ls)\n", container, container->name);
    for (i = 0; i < container->count; i++)
        IApplicationDataContainer_Release(&container->children[i]->IApplicationDataContainer_iface);
    free(container->children);
    if (container->values) IPropertySet_Release(container->values);
    free(container->name);
    free(container);
}

DEFINE_PRIMARY_IINSPECTABLE(container, IApplicationDataContainer, struct container, container_table,
                            L"Windows.Storage.ApplicationDataContainer", container_destroy)

static const IApplicationDataContainerVtbl container_vtbl;

static HRESULT container_create(const WCHAR *name, ApplicationDataLocality locality, struct container **out)
{
    struct container *container;
    HRESULT hr;

    *out = NULL;
    if (!(container = calloc(1, sizeof(*container)))) return E_OUTOFMEMORY;
    container->IApplicationDataContainer_iface.lpVtbl = &container_vtbl;
    container->ref = 1;
    container->locality = locality;
    if (!(container->name = wide_dup(name)) || FAILED(hr = propertyset_create(&container->values)))
    {
        container_destroy(container);
        return E_OUTOFMEMORY;
    }
    TRACE("created container %p (%ls), locality %d\n", container, name, locality);
    *out = container;
    return S_OK;
}

static struct container *container_find(struct container *container, const WCHAR *name, UINT32 *index)
{
    UINT32 i;
    for (i = 0; i < container->count; i++)
    {
        if (!_wcsicmp(container->children[i]->name, name))
        {
            if (index) *index = i;
            return container->children[i];
        }
    }
    return NULL;
}

static HRESULT STDMETHODCALLTYPE container_get_Name(IApplicationDataContainer *iface, HSTRING *value)
{
    struct container *container = impl_from_IApplicationDataContainer(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(container->name, value);
}

static HRESULT STDMETHODCALLTYPE container_get_Locality(IApplicationDataContainer *iface, ApplicationDataLocality *value)
{
    struct container *container = impl_from_IApplicationDataContainer(iface);
    if (!value) return E_POINTER;
    *value = container->locality;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE container_get_Values(IApplicationDataContainer *iface, IPropertySet **value)
{
    struct container *container = impl_from_IApplicationDataContainer(iface);
    TRACE("container %p (%ls)\n", container, container->name);
    if (!value) return E_POINTER;
    *value = container->values;
    IPropertySet_AddRef(*value);
    return S_OK;
}

/* --- IMapView<HSTRING, ApplicationDataContainer*> snapshot of the child containers --- */
struct container_map
{
    IMapView_HSTRING_ApplicationDataContainer IMapView_HSTRING_ApplicationDataContainer_iface;
    IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer_iface;
    LONG ref;
    struct container **entries;
    UINT32 count;
};

static const struct iface_entry cmap_table[] =
{
    IFACE_ENTRY(struct container_map, IMapView_HSTRING_ApplicationDataContainer),
    IFACE_ENTRY(struct container_map, IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer),
};

static void cmap_destroy(struct container_map *map)
{
    UINT32 i;
    for (i = 0; i < map->count; i++) IApplicationDataContainer_Release(&map->entries[i]->IApplicationDataContainer_iface);
    free(map->entries);
    free(map);
}

DEFINE_PRIMARY_IINSPECTABLE(cmap, IMapView_HSTRING_ApplicationDataContainer, struct container_map, cmap_table,
                            L"Windows.Foundation.Collections.IMapView`2<String,Windows.Storage.ApplicationDataContainer>", cmap_destroy)

static HRESULT STDMETHODCALLTYPE cmap_Lookup(IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key,
                                             IApplicationDataContainer **value)
{
    struct container_map *map = impl_from_IMapView_HSTRING_ApplicationDataContainer(iface);
    UINT32 i;

    if (!value) return E_POINTER;
    *value = NULL;
    for (i = 0; i < map->count; i++)
    {
        if (!_wcsicmp(map->entries[i]->name, hstring_wide(key)))
        {
            *value = &map->entries[i]->IApplicationDataContainer_iface;
            IApplicationDataContainer_AddRef(*value);
            return S_OK;
        }
    }
    return E_BOUNDS;
}
static HRESULT STDMETHODCALLTYPE cmap_get_Size(IMapView_HSTRING_ApplicationDataContainer *iface, unsigned int *size)
{
    if (!size) return E_POINTER;
    *size = impl_from_IMapView_HSTRING_ApplicationDataContainer(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cmap_HasKey(IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key, boolean *found)
{
    struct container_map *map = impl_from_IMapView_HSTRING_ApplicationDataContainer(iface);
    UINT32 i;

    if (!found) return E_POINTER;
    *found = FALSE;
    for (i = 0; i < map->count; i++)
        if (!_wcsicmp(map->entries[i]->name, hstring_wide(key))) *found = TRUE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cmap_Split(IMapView_HSTRING_ApplicationDataContainer *iface,
                                            IMapView_HSTRING_ApplicationDataContainer **first,
                                            IMapView_HSTRING_ApplicationDataContainer **second)
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const IMapView_HSTRING_ApplicationDataContainerVtbl cmap_vtbl =
{
    cmap_QueryInterface,
    cmap_AddRef,
    cmap_Release,
    cmap_GetIids,
    cmap_GetRuntimeClassName,
    cmap_GetTrustLevel,
    cmap_Lookup,
    cmap_get_Size,
    cmap_HasKey,
    cmap_Split,
};

DEFINE_IINSPECTABLE(cmap_iter, IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer, struct container_map,
                    IMapView_HSTRING_ApplicationDataContainer_iface)

static HRESULT STDMETHODCALLTYPE cmap_iter_First(IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
                                                 IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer **value)
{
    FIXME("iterating the Containers map is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IIterable_IKeyValuePair_HSTRING_ApplicationDataContainerVtbl cmap_iter_vtbl =
{
    cmap_iter_QueryInterface,
    cmap_iter_AddRef,
    cmap_iter_Release,
    cmap_iter_GetIids,
    cmap_iter_GetRuntimeClassName,
    cmap_iter_GetTrustLevel,
    cmap_iter_First,
};

static HRESULT STDMETHODCALLTYPE container_get_Containers(IApplicationDataContainer *iface,
                                                          IMapView_HSTRING_ApplicationDataContainer **value)
{
    struct container *container = impl_from_IApplicationDataContainer(iface);
    struct container_map *map;
    UINT32 i;

    TRACE("container %p (%ls)\n", container, container->name);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(map = calloc(1, sizeof(*map)))) return E_OUTOFMEMORY;
    map->IMapView_HSTRING_ApplicationDataContainer_iface.lpVtbl = &cmap_vtbl;
    map->IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer_iface.lpVtbl = &cmap_iter_vtbl;
    map->ref = 1;
    EnterCriticalSection(&uwpshim_cs);
    if (container->count && !(map->entries = calloc(container->count, sizeof(*map->entries))))
    {
        LeaveCriticalSection(&uwpshim_cs);
        free(map);
        return E_OUTOFMEMORY;
    }
    for (i = 0; i < container->count; i++)
    {
        map->entries[i] = container->children[i];
        IApplicationDataContainer_AddRef(&map->entries[i]->IApplicationDataContainer_iface);
    }
    map->count = container->count;
    LeaveCriticalSection(&uwpshim_cs);
    *value = &map->IMapView_HSTRING_ApplicationDataContainer_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE container_CreateContainer(IApplicationDataContainer *iface, HSTRING name,
                                                           ApplicationDataCreateDisposition disposition,
                                                           IApplicationDataContainer **out)
{
    struct container *container = impl_from_IApplicationDataContainer(iface), *child;
    const WCHAR *name_w = hstring_wide(name);
    HRESULT hr = S_OK;

    TRACE("container %p (%ls), name %s, disposition %d\n", container, container->name, debugstr_hstring(name), disposition);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!*name_w) return E_INVALIDARG;

    EnterCriticalSection(&uwpshim_cs);
    if (!(child = container_find(container, name_w, NULL)))
    {
        if (disposition == ApplicationDataCreateDisposition_Existing) hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        else if (disposition != ApplicationDataCreateDisposition_Always) hr = E_INVALIDARG;
        else
        {
            if (container->count == container->capacity)
            {
                UINT32 capacity = container->capacity ? container->capacity * 2 : 4;
                struct container **children = realloc(container->children, capacity * sizeof(*children));
                if (!children) hr = E_OUTOFMEMORY;
                else
                {
                    container->children = children;
                    container->capacity = capacity;
                }
            }
            if (SUCCEEDED(hr) && SUCCEEDED(hr = container_create(name_w, container->locality, &child)))
                container->children[container->count++] = child;
        }
    }
    if (child)
    {
        *out = &child->IApplicationDataContainer_iface;
        IApplicationDataContainer_AddRef(*out);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE container_DeleteContainer(IApplicationDataContainer *iface, HSTRING name)
{
    struct container *container = impl_from_IApplicationDataContainer(iface), *child;
    UINT32 index = 0;

    TRACE("container %p (%ls), name %s\n", container, container->name, debugstr_hstring(name));
    EnterCriticalSection(&uwpshim_cs);
    if (!(child = container_find(container, hstring_wide(name), &index)))
    {
        LeaveCriticalSection(&uwpshim_cs);
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    memmove(&container->children[index], &container->children[index + 1], (container->count - index - 1) * sizeof(*container->children));
    container->count--;
    LeaveCriticalSection(&uwpshim_cs);
    IApplicationDataContainer_Release(&child->IApplicationDataContainer_iface);
    return S_OK;
}

static const IApplicationDataContainerVtbl container_vtbl =
{
    container_QueryInterface,
    container_AddRef,
    container_Release,
    container_GetIids,
    container_GetRuntimeClassName,
    container_GetTrustLevel,
    container_get_Name,
    container_get_Locality,
    container_get_Values,
    container_get_Containers,
    container_CreateContainer,
    container_DeleteContainer,
};

/* ------------------------------------------------------------------------
 * ApplicationData (singleton)
 * ------------------------------------------------------------------------ */
struct appdata
{
    IApplicationData IApplicationData_iface;
    IApplicationData2 IApplicationData2_iface;
    IApplicationData3 IApplicationData3_iface;
    LONG ref;
    UINT32 version;
    BOOL version_loaded;
    struct event_list ev_data_changed;
    struct container *local_settings;
    struct container *roaming_settings;
};

static const struct iface_entry appdata_table[] =
{
    IFACE_ENTRY(struct appdata, IApplicationData),
    IFACE_ENTRY(struct appdata, IApplicationData2),
    IFACE_ENTRY(struct appdata, IApplicationData3),
};

DEFINE_PRIMARY_IINSPECTABLE(appdata, IApplicationData, struct appdata, appdata_table,
                            L"Windows.Storage.ApplicationData", STATIC_OBJECT_DESTROY)

static UINT32 appdata_get_version(struct appdata *appdata)
{
    UINT32 version;

    EnterCriticalSection(&uwpshim_cs);
    if (!appdata->version_loaded)
    {
        appdata->version = load_version();
        appdata->version_loaded = TRUE;
    }
    version = appdata->version;
    LeaveCriticalSection(&uwpshim_cs);
    return version;
}

static void appdata_set_version(struct appdata *appdata, UINT32 version)
{
    EnterCriticalSection(&uwpshim_cs);
    appdata->version = version;
    appdata->version_loaded = TRUE;
    LeaveCriticalSection(&uwpshim_cs);
    save_version(version);
}

static HRESULT STDMETHODCALLTYPE appdata_get_Version(IApplicationData *iface, UINT32 *value)
{
    struct appdata *appdata = impl_from_IApplicationData(iface);
    if (!value) return E_POINTER;
    *value = appdata_get_version(appdata);
    TRACE("version %u\n", *value);
    return S_OK;
}

/* --- SetVersionRequest / SetVersionDeferral --- */
struct setversion
{
    ISetVersionRequest ISetVersionRequest_iface;
    ISetVersionDeferral ISetVersionDeferral_iface;
    LONG ref;
    struct appdata *appdata;
    UINT32 current, desired;
    struct async_object *async; /* the IAsyncAction returned by SetVersionAsync */
    LONG deferral_taken;
    LONG finished;
};

static const struct iface_entry setversion_table[] =
{
    IFACE_ENTRY(struct setversion, ISetVersionRequest),
    IFACE_ENTRY(struct setversion, ISetVersionDeferral),
};

static void setversion_destroy(struct setversion *request)
{
    TRACE("request %p\n", request);
    async_release(request->async);
    free(request);
}

DEFINE_PRIMARY_IINSPECTABLE(svreq, ISetVersionRequest, struct setversion, setversion_table,
                            L"Windows.Storage.SetVersionRequest", setversion_destroy)

/* Stores the new version and completes the action (once). */
static void setversion_finish(struct setversion *request, HRESULT hr)
{
    if (InterlockedExchange(&request->finished, 1)) return;
    if (SUCCEEDED(hr)) appdata_set_version(request->appdata, request->desired);
    TRACE("request %p: version %u -> %u, hr %#lx\n", request, request->current, request->desired, (unsigned long)hr);
    async_complete(request->async, hr, FALSE);
}

static HRESULT STDMETHODCALLTYPE svreq_get_CurrentVersion(ISetVersionRequest *iface, UINT32 *version)
{
    if (!version) return E_POINTER;
    *version = impl_from_ISetVersionRequest(iface)->current;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE svreq_get_DesiredVersion(ISetVersionRequest *iface, UINT32 *version)
{
    if (!version) return E_POINTER;
    *version = impl_from_ISetVersionRequest(iface)->desired;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE svreq_GetDeferral(ISetVersionRequest *iface, ISetVersionDeferral **deferral)
{
    struct setversion *request = impl_from_ISetVersionRequest(iface);
    TRACE("request %p\n", request);
    if (!deferral) return E_POINTER;
    InterlockedExchange(&request->deferral_taken, 1);
    *deferral = &request->ISetVersionDeferral_iface;
    ISetVersionDeferral_AddRef(*deferral);
    return S_OK;
}

static const ISetVersionRequestVtbl svreq_vtbl =
{
    svreq_QueryInterface,
    svreq_AddRef,
    svreq_Release,
    svreq_GetIids,
    svreq_GetRuntimeClassName,
    svreq_GetTrustLevel,
    svreq_get_CurrentVersion,
    svreq_get_DesiredVersion,
    svreq_GetDeferral,
};

DEFINE_IINSPECTABLE(svdef, ISetVersionDeferral, struct setversion, ISetVersionRequest_iface)

static HRESULT STDMETHODCALLTYPE svdef_Complete(ISetVersionDeferral *iface)
{
    struct setversion *request = impl_from_ISetVersionDeferral(iface);
    TRACE("request %p\n", request);
    setversion_finish(request, S_OK);
    return S_OK;
}

static const ISetVersionDeferralVtbl svdef_vtbl =
{
    svdef_QueryInterface,
    svdef_AddRef,
    svdef_Release,
    svdef_GetIids,
    svdef_GetRuntimeClassName,
    svdef_GetTrustLevel,
    svdef_Complete,
};

static HRESULT STDMETHODCALLTYPE appdata_SetVersionAsync(IApplicationData *iface, UINT32 version,
                                                         IApplicationDataSetVersionHandler *handler, IAsyncAction **operation)
{
    struct appdata *appdata = impl_from_IApplicationData(iface);
    struct setversion *request;
    HRESULT hr;

    TRACE("version %u, handler %p\n", version, handler);
    if (!operation) return E_POINTER;
    *operation = NULL;

    if (!(request = calloc(1, sizeof(*request)))) return E_OUTOFMEMORY;
    if (FAILED(hr = async_create(ASYNC_ACTION, &request->async)))
    {
        free(request);
        return hr;
    }
    request->ISetVersionRequest_iface.lpVtbl = &svreq_vtbl;
    request->ISetVersionDeferral_iface.lpVtbl = &svdef_vtbl;
    request->ref = 1;
    request->appdata = appdata;
    request->current = appdata_get_version(appdata);
    request->desired = version;

    if (handler)
    {
        hr = IApplicationDataSetVersionHandler_Invoke(handler, &request->ISetVersionRequest_iface);
        if (FAILED(hr))
        {
            WARN("SetVersion handler failed, hr %#lx\n", (unsigned long)hr);
            setversion_finish(request, hr);
        }
        else if (!request->deferral_taken)
            setversion_finish(request, S_OK);
        /* with a deferral the action completes in ISetVersionDeferral::Complete */
    }
    else setversion_finish(request, S_OK);

    async_addref(request->async);
    *operation = async_action_iface(request->async);
    ISetVersionRequest_Release(&request->ISetVersionRequest_iface);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appdata_ClearAllAsync(IApplicationData *iface, IAsyncAction **operation)
{
    TRACE("(no-op)\n");
    if (!operation) return E_POINTER;
    return storage_async_action(S_OK, operation);
}

static HRESULT STDMETHODCALLTYPE appdata_ClearAsync(IApplicationData *iface, ApplicationDataLocality locality, IAsyncAction **operation)
{
    TRACE("locality %d (no-op)\n", locality);
    if (!operation) return E_POINTER;
    return storage_async_action(S_OK, operation);
}

static HRESULT appdata_get_settings(struct appdata *appdata, struct container **slot, const WCHAR *name,
                                    ApplicationDataLocality locality, IApplicationDataContainer **value)
{
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if (!*slot) hr = container_create(name, locality, slot);
    if (*slot)
    {
        *value = &(*slot)->IApplicationDataContainer_iface;
        IApplicationDataContainer_AddRef(*value);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE appdata_get_LocalSettings(IApplicationData *iface, IApplicationDataContainer **value)
{
    struct appdata *appdata = impl_from_IApplicationData(iface);
    TRACE("value %p\n", value);
    return appdata_get_settings(appdata, &appdata->local_settings, L"LocalSettings", ApplicationDataLocality_Local, value);
}

static HRESULT STDMETHODCALLTYPE appdata_get_RoamingSettings(IApplicationData *iface, IApplicationDataContainer **value)
{
    struct appdata *appdata = impl_from_IApplicationData(iface);
    TRACE("value %p\n", value);
    return appdata_get_settings(appdata, &appdata->roaming_settings, L"RoamingSettings", ApplicationDataLocality_Roaming, value);
}

static HRESULT appdata_get_folder(ApplicationDataLocality locality, IStorageFolder **value)
{
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = appdata_folder_path(locality, &path))) return hr;
    hr = storage_folder_create(path, value);
    TRACE("locality %d -> %ls, folder %p, hr %#lx\n", locality, path, *value, (unsigned long)hr);
    free(path);
    return hr;
}

static HRESULT STDMETHODCALLTYPE appdata_get_LocalFolder(IApplicationData *iface, IStorageFolder **value)
{
    return appdata_get_folder(ApplicationDataLocality_Local, value);
}

static HRESULT STDMETHODCALLTYPE appdata_get_RoamingFolder(IApplicationData *iface, IStorageFolder **value)
{
    return appdata_get_folder(ApplicationDataLocality_Roaming, value);
}

static HRESULT STDMETHODCALLTYPE appdata_get_TemporaryFolder(IApplicationData *iface, IStorageFolder **value)
{
    return appdata_get_folder(ApplicationDataLocality_Temporary, value);
}

DEFINE_EVENT_ADD_REMOVE(appdata, IApplicationData, struct appdata, DataChanged, ITypedEventHandler_ApplicationData_IInspectable, ev_data_changed)

static HRESULT STDMETHODCALLTYPE appdata_SignalDataChanged(IApplicationData *iface)
{
    TRACE("(no-op)\n");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appdata_get_RoamingStorageQuota(IApplicationData *iface, UINT64 *value)
{
    if (!value) return E_POINTER;
    *value = 100;
    return S_OK;
}

static const IApplicationDataVtbl appdata_vtbl =
{
    appdata_QueryInterface,
    appdata_AddRef,
    appdata_Release,
    appdata_GetIids,
    appdata_GetRuntimeClassName,
    appdata_GetTrustLevel,
    appdata_get_Version,
    appdata_SetVersionAsync,
    appdata_ClearAllAsync,
    appdata_ClearAsync,
    appdata_get_LocalSettings,
    appdata_get_RoamingSettings,
    appdata_get_LocalFolder,
    appdata_get_RoamingFolder,
    appdata_get_TemporaryFolder,
    appdata_add_DataChanged,
    appdata_remove_DataChanged,
    appdata_SignalDataChanged,
    appdata_get_RoamingStorageQuota,
};

/* --- IApplicationData2 --- */
DEFINE_IINSPECTABLE(appdata2, IApplicationData2, struct appdata, IApplicationData_iface)

static HRESULT STDMETHODCALLTYPE appdata2_get_LocalCacheFolder(IApplicationData2 *iface, IStorageFolder **value)
{
    return appdata_get_folder(ApplicationDataLocality_LocalCache, value);
}

static const IApplicationData2Vtbl appdata2_vtbl =
{
    appdata2_QueryInterface,
    appdata2_AddRef,
    appdata2_Release,
    appdata2_GetIids,
    appdata2_GetRuntimeClassName,
    appdata2_GetTrustLevel,
    appdata2_get_LocalCacheFolder,
};

/* --- IApplicationData3 --- */
DEFINE_IINSPECTABLE(appdata3, IApplicationData3, struct appdata, IApplicationData_iface)

static HRESULT STDMETHODCALLTYPE appdata3_GetPublisherCacheFolder(IApplicationData3 *iface, HSTRING folder_name, IStorageFolder **value)
{
    FIXME("folder %s: publisher cache folders are not supported, returning E_NOTIMPL\n", debugstr_hstring(folder_name));
    if (value) *value = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE appdata3_ClearPublisherCacheFolderAsync(IApplicationData3 *iface, HSTRING folder_name, IAsyncAction **operation)
{
    FIXME("folder %s: publisher cache folders are not supported, returning E_NOTIMPL\n", debugstr_hstring(folder_name));
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE appdata3_get_SharedLocalFolder(IApplicationData3 *iface, IStorageFolder **value)
{
    FIXME("shared local folder is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IApplicationData3Vtbl appdata3_vtbl =
{
    appdata3_QueryInterface,
    appdata3_AddRef,
    appdata3_Release,
    appdata3_GetIids,
    appdata3_GetRuntimeClassName,
    appdata3_GetTrustLevel,
    appdata3_GetPublisherCacheFolder,
    appdata3_ClearPublisherCacheFolderAsync,
    appdata3_get_SharedLocalFolder,
};

static struct appdata appdata_object =
{
    {&appdata_vtbl},
    {&appdata2_vtbl},
    {&appdata3_vtbl},
    1,
};

/* ------------------------------------------------------------------------
 * Factory: IActivationFactory + IApplicationDataStatics + IApplicationDataStatics2
 * ------------------------------------------------------------------------ */
struct appdata_factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationDataStatics IApplicationDataStatics_iface;
    IApplicationDataStatics2 IApplicationDataStatics2_iface;
    LONG ref;
};

static const struct iface_entry appdata_factory_table[] =
{
    IFACE_ENTRY(struct appdata_factory, IActivationFactory),
    IFACE_ENTRY(struct appdata_factory, IApplicationDataStatics),
    IFACE_ENTRY(struct appdata_factory, IApplicationDataStatics2),
};

DEFINE_PRIMARY_IINSPECTABLE(appdata_factory, IActivationFactory, struct appdata_factory, appdata_factory_table,
                            L"Windows.Storage.ApplicationData", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE appdata_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("ApplicationData cannot be activated directly (use ApplicationData.Current), returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl appdata_factory_vtbl =
{
    appdata_factory_QueryInterface,
    appdata_factory_AddRef,
    appdata_factory_Release,
    appdata_factory_GetIids,
    appdata_factory_GetRuntimeClassName,
    appdata_factory_GetTrustLevel,
    appdata_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(appdata_statics, IApplicationDataStatics, struct appdata_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE appdata_statics_get_Current(IApplicationDataStatics *iface, IApplicationData **value)
{
    TRACE("value %p\n", value);
    if (!value) return E_POINTER;
    init_identity();
    *value = &appdata_object.IApplicationData_iface;
    IApplicationData_AddRef(*value);
    return S_OK;
}

static const IApplicationDataStaticsVtbl appdata_statics_vtbl =
{
    appdata_statics_QueryInterface,
    appdata_statics_AddRef,
    appdata_statics_Release,
    appdata_statics_GetIids,
    appdata_statics_GetRuntimeClassName,
    appdata_statics_GetTrustLevel,
    appdata_statics_get_Current,
};

DEFINE_IINSPECTABLE(appdata_statics2, IApplicationDataStatics2, struct appdata_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE appdata_statics2_GetForUserAsync(IApplicationDataStatics2 *iface, IUser *user,
                                                                 IAsyncOperation_ApplicationData **operation)
{
    FIXME("user %p: per-user application data is not supported, returning E_NOTIMPL\n", user);
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static const IApplicationDataStatics2Vtbl appdata_statics2_vtbl =
{
    appdata_statics2_QueryInterface,
    appdata_statics2_AddRef,
    appdata_statics2_Release,
    appdata_statics2_GetIids,
    appdata_statics2_GetRuntimeClassName,
    appdata_statics2_GetTrustLevel,
    appdata_statics2_GetForUserAsync,
};

static struct appdata_factory appdata_factory_object =
{
    {&appdata_factory_vtbl},
    {&appdata_statics_vtbl},
    {&appdata_statics2_vtbl},
    1,
};

IActivationFactory *storage_appdata_factory = &appdata_factory_object.IActivationFactory_iface;
