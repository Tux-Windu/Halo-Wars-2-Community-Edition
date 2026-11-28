/* uwpshim - "system" class group: factory lookup, class list and the helpers
 * shared by the system_*.c files (strings, files, IBuffer, completed
 * IAsyncOperation<T>, IVector/IVectorView<T*>, IVector<HSTRING>,
 * IMap<HSTRING,HSTRING>, IMapView<HSTRING,T*>).
 *
 * main.c forwards unknown classes to uwpshim_system_get_factory() and
 * classes.txt is extended with system_classes.txt (see system_TESTING.md). */

#define INITGUID /* instantiates the IIDs declared in system_private.h (selectany, duplicates are fine) */
#include "system_private.h"

/* ------------------------------------------------------------------------
 * Class table
 * ------------------------------------------------------------------------ */
static const struct
{
    const WCHAR *name;
    IActivationFactory **factory;
}
sys_class_table[] =
{
    { L"Windows.System.Threading.ThreadPool", &sys_threadpool_factory },
    { L"Windows.System.Threading.ThreadPoolTimer", &sys_threadpooltimer_factory },
    { L"Windows.ApplicationModel.Package", &sys_package_factory },
    { L"Windows.System.Profile.AnalyticsInfo", &sys_analyticsinfo_factory },
    { L"Windows.System.Profile.HardwareIdentification", &sys_hardwareid_factory },
    { L"Windows.Foundation.Metadata.ApiInformation", &sys_apiinformation_factory },
    { L"Windows.Security.Cryptography.CryptographicBuffer", &sys_cryptobuffer_factory },
    { L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager", &sys_webauthmanager_factory },
    { L"Windows.Security.Authentication.Web.Core.WebTokenRequest", &sys_webtokenrequest_factory },
    { L"Windows.Networking.PushNotifications.PushNotificationChannelManager", &sys_pushchannelmanager_factory },
    { L"Windows.System.User", &sys_user_factory },
    { L"Windows.Services.Store.StoreContext", &sys_storecontext_factory },
    { L"Windows.System.UserProfile.GlobalizationPreferences", &sys_globalizationprefs_factory },
    { L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter", &sys_datetimeformatter_factory },
    { L"Windows.Networking.Connectivity.NetworkInformation", &sys_networkinfo_factory },
    { L"Windows.Networking.HostName", &sys_hostname_factory },
    { L"Windows.Networking.XboxLive.XboxLiveDeviceAddress", &sys_xbldeviceaddress_factory },
    { L"Windows.Networking.Sockets.MessageWebSocket", &sys_messagewebsocket_factory },
    { L"Windows.Media.Devices.MediaDevice", &sys_mediadevice_factory },
    { L"Windows.Media.SpeechSynthesis.SpeechSynthesizer", &sys_speechsynth_factory },
    { L"Windows.Devices.Enumeration.DeviceInformation", &sys_deviceinfo_factory },
    { L"Windows.Gaming.Input.Gamepad", &sys_gamepad_factory },
    { L"Windows.Gaming.Input.RawGameController", &sys_rawgamecontroller_factory },
    { L"Windows.Gaming.Input.ArcadeStick", &sys_arcadestick_factory },
    { L"Windows.Gaming.Input.RacingWheel", &sys_racingwheel_factory },
    { L"Windows.Gaming.Input.FlightStick", &sys_flightstick_factory },
    { L"Windows.Devices.Input.MouseDevice", &sys_mousedevice_factory },
    { L"Windows.Devices.Input.PointerDevice", &sys_pointerdevice_factory },
    { L"Windows.Foundation.Diagnostics.LoggingChannel", &sys_loggingchannel_factory },
    { L"Windows.Foundation.Diagnostics.LoggingFields", &sys_loggingfields_factory },
    { L"Windows.Foundation.Diagnostics.LoggingOptions", &sys_loggingoptions_factory },
    { L"Windows.Foundation.Diagnostics.LoggingChannelOptions", &sys_loggingchanneloptions_factory },
    { L"Windows.Foundation.Diagnostics.LoggingActivity", &sys_loggingactivity_factory },
    { L"Windows.Foundation.Diagnostics.AsyncCausalityTracer", &sys_causalitytracer_factory },
    { L"Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession", &sys_extendedexecution_factory },
    { L"Windows.ApplicationModel.Resources.Core.ResourceContext", &sys_resourcecontext_factory },
    { L"Windows.System.Launcher", &sys_launcher_factory },
    { L"Windows.System.LauncherOptions", &sys_launcheroptions_factory },
    { L"Windows.UI.Core.SystemNavigationManager", &sys_sysnavmanager_factory },
    { L"Windows.UI.Popups.MessageDialog", &sys_messagedialog_factory },
    { L"Windows.UI.Popups.UICommand", &sys_uicommand_factory },
    { L"Windows.Foundation.Uri", &sys_uri_factory },
    { L"Windows.Data.Xml.Dom.XmlDocument", &sys_xmldocument_factory },
    { L"Windows.Data.Json.JsonObject", &sys_jsonobject_factory },
    { L"Windows.Data.Json.JsonArray", &sys_jsonarray_factory },
    { L"Windows.Data.Json.JsonValue", &sys_jsonvalue_factory },
    { L"Windows.Gaming.XboxLive.Storage.GameSaveProvider", &sys_gamesaveprovider_factory },
};

/* Same classes, NULL-terminated, for registration (mirrors system_classes.txt). */
const WCHAR *uwpshim_system_classes[] =
{
    L"Windows.System.Threading.ThreadPool",
    L"Windows.System.Threading.ThreadPoolTimer",
    L"Windows.ApplicationModel.Package",
    L"Windows.System.Profile.AnalyticsInfo",
    L"Windows.System.Profile.HardwareIdentification",
    L"Windows.System.UserProfile.GlobalizationPreferences",
    L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter",
    L"Windows.Networking.Connectivity.NetworkInformation",
    L"Windows.Networking.HostName",
    L"Windows.Networking.XboxLive.XboxLiveDeviceAddress",
    L"Windows.Networking.Sockets.MessageWebSocket",
    L"Windows.Media.Devices.MediaDevice",
    L"Windows.Media.SpeechSynthesis.SpeechSynthesizer",
    L"Windows.Devices.Enumeration.DeviceInformation",
    L"Windows.Gaming.Input.Gamepad",
    L"Windows.Gaming.Input.RawGameController",
    L"Windows.Gaming.Input.ArcadeStick",
    L"Windows.Gaming.Input.RacingWheel",
    L"Windows.Gaming.Input.FlightStick",
    L"Windows.Devices.Input.MouseDevice",
    L"Windows.Devices.Input.PointerDevice",
    L"Windows.Foundation.Diagnostics.LoggingChannel",
    L"Windows.Foundation.Diagnostics.LoggingFields",
    L"Windows.Foundation.Diagnostics.LoggingOptions",
    L"Windows.Foundation.Diagnostics.LoggingChannelOptions",
    L"Windows.Foundation.Diagnostics.LoggingActivity",
    L"Windows.Foundation.Diagnostics.AsyncCausalityTracer",
    L"Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession",
    L"Windows.ApplicationModel.Resources.Core.ResourceContext",
    L"Windows.System.Launcher",
    L"Windows.System.LauncherOptions",
    L"Windows.UI.Core.SystemNavigationManager",
    L"Windows.UI.Popups.MessageDialog",
    L"Windows.UI.Popups.UICommand",
    L"Windows.Foundation.Uri",
    L"Windows.Data.Xml.Dom.XmlDocument",
    L"Windows.Data.Json.JsonObject",
    L"Windows.Data.Json.JsonArray",
    L"Windows.Data.Json.JsonValue",
    L"Windows.Gaming.XboxLive.Storage.GameSaveProvider",
    NULL,
};

HRESULT uwpshim_system_get_factory(const WCHAR *classname, IActivationFactory **out)
{
    size_t i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!classname) return E_INVALIDARG;

    for (i = 0; i < ARRAY_SIZE(sys_class_table); i++)
    {
        if (!wcscmp(classname, sys_class_table[i].name))
        {
            *out = *sys_class_table[i].factory;
            IActivationFactory_AddRef(*out);
            TRACE("class %ls -> factory %p\n", classname, *out);
            return S_OK;
        }
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE sys_factory_no_activate(IActivationFactory *iface, IInspectable **instance)
{
    HSTRING name = NULL;

    if (!instance) return E_POINTER;
    *instance = NULL;
    IActivationFactory_GetRuntimeClassName(iface, &name);
    uwpshim_log("fixme", "%s: class %ls has no default constructor, returning E_NOTIMPL\n", __func__, hstring_wide(name));
    WindowsDeleteString(name);
    return E_NOTIMPL;
}

/* ------------------------------------------------------------------------
 * String / file helpers
 * ------------------------------------------------------------------------ */
WCHAR *sys_wide_dup(const WCHAR *str)
{
    size_t size;
    WCHAR *copy;

    if (!str) str = L"";
    size = (wcslen(str) + 1) * sizeof(WCHAR);
    if ((copy = malloc(size))) memcpy(copy, str, size);
    return copy;
}

WCHAR *sys_wide_concat(const WCHAR *a, const WCHAR *b)
{
    size_t len_a = wcslen(a), len_b = wcslen(b);
    WCHAR *result = malloc((len_a + len_b + 1) * sizeof(WCHAR));

    if (!result) return NULL;
    memcpy(result, a, len_a * sizeof(WCHAR));
    memcpy(result + len_a, b, (len_b + 1) * sizeof(WCHAR));
    return result;
}

WCHAR *sys_path_join(const WCHAR *dir, const WCHAR *name)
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

const WCHAR *sys_exe_directory(void)
{
    static WCHAR dir[MAX_PATH];
    static LONG init;

    if (!init)
    {
        WCHAR buf[MAX_PATH];
        WCHAR *p;
        DWORD len = GetModuleFileNameW(NULL, buf, ARRAY_SIZE(buf));

        if (!len || len >= ARRAY_SIZE(buf)) wcscpy(buf, L"C:\\");
        for (p = buf + wcslen(buf); p > buf && p[-1] != '\\' && p[-1] != '/'; p--) ;
        if (p > buf + 1 && (p[-1] == '\\' || p[-1] == '/') && p[-2] != ':') p--;
        *p = 0;
        EnterCriticalSection(&uwpshim_cs);
        wcscpy(dir, buf);
        init = 1;
        LeaveCriticalSection(&uwpshim_cs);
    }
    return dir;
}

HRESULT sys_create_directory_tree(const WCHAR *path)
{
    WCHAR *copy, *p;
    DWORD attrs;

    attrs = GetFileAttributesW(path);
    if (attrs != INVALID_FILE_ATTRIBUTES)
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? S_OK : HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);

    if (!(copy = sys_wide_dup(path))) return E_OUTOFMEMORY;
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
                HRESULT hr = sys_hr_from_last_error();
                free(copy);
                return hr;
            }
            *p = '\\';
        }
    }
    if (!CreateDirectoryW(copy, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        HRESULT hr = sys_hr_from_last_error();
        free(copy);
        return hr;
    }
    free(copy);
    return S_OK;
}

HRESULT sys_read_file(const WCHAR *path, BYTE **data, UINT32 *size)
{
    HANDLE file;
    LARGE_INTEGER file_size;
    BYTE *buffer;
    DWORD total = 0, read;

    *data = NULL;
    *size = 0;
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return sys_hr_from_last_error();
    if (!GetFileSizeEx(file, &file_size))
    {
        HRESULT hr = sys_hr_from_last_error();
        CloseHandle(file);
        return hr;
    }
    if (file_size.QuadPart > 0x7fffffff)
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
            HRESULT hr = sys_hr_from_last_error();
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

HRESULT sys_write_file(const WCHAR *path, const void *data, UINT32 size)
{
    HANDLE file;
    DWORD written, total = 0;

    file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return sys_hr_from_last_error();
    while (total < size)
    {
        if (!WriteFile(file, (const BYTE *)data + total, size - total, &written, NULL))
        {
            HRESULT hr = sys_hr_from_last_error();
            CloseHandle(file);
            return hr;
        }
        total += written;
    }
    CloseHandle(file);
    return S_OK;
}

WCHAR *sys_utf8_to_wide(const char *utf8, int len)
{
    int wlen;
    WCHAR *wide;

    if (!utf8) utf8 = "";
    if (len < 0) len = (int)strlen(utf8);
    wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, len, NULL, 0);
    if (!(wide = malloc((wlen + 1) * sizeof(WCHAR)))) return NULL;
    if (wlen) MultiByteToWideChar(CP_UTF8, 0, utf8, len, wide, wlen);
    wide[wlen] = 0;
    return wide;
}

char *sys_wide_to_utf8(const WCHAR *wide, int len)
{
    int ulen;
    char *utf8;

    if (!wide) wide = L"";
    if (len < 0) len = (int)wcslen(wide);
    ulen = WideCharToMultiByte(CP_UTF8, 0, wide, len, NULL, 0, NULL, NULL);
    if (!(utf8 = malloc(ulen + 1))) return NULL;
    if (ulen) WideCharToMultiByte(CP_UTF8, 0, wide, len, utf8, ulen, NULL, NULL);
    utf8[ulen] = 0;
    return utf8;
}

BOOL sys_env_set(const WCHAR *name)
{
    WCHAR buf[8];
    DWORD len = GetEnvironmentVariableW(name, buf, ARRAY_SIZE(buf));
    if (!len) return FALSE;
    if (len < ARRAY_SIZE(buf) && !wcscmp(buf, L"0")) return FALSE;
    return TRUE;
}

/* ------------------------------------------------------------------------
 * IBuffer
 * ------------------------------------------------------------------------ */
struct sys_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
};

static const struct iface_entry sys_buffer_ifaces[] =
{
    IFACE_ENTRY(struct sys_buffer, IBuffer),
    IFACE_ENTRY(struct sys_buffer, IBufferByteAccess),
};

static void sys_buffer_destroy(struct sys_buffer *buffer)
{
    free(buffer->data);
    free(buffer);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_buffer, IBuffer, struct sys_buffer, sys_buffer_ifaces,
                            L"Windows.Storage.Streams.Buffer", sys_buffer_destroy)

static HRESULT STDMETHODCALLTYPE sys_buffer_get_Capacity(IBuffer *iface, UINT32 *value)
{
    struct sys_buffer *buffer = impl_from_IBuffer(iface);
    if (!value) return E_POINTER;
    *value = buffer->capacity;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_buffer_get_Length(IBuffer *iface, UINT32 *value)
{
    struct sys_buffer *buffer = impl_from_IBuffer(iface);
    if (!value) return E_POINTER;
    *value = buffer->length;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_buffer_put_Length(IBuffer *iface, UINT32 value)
{
    struct sys_buffer *buffer = impl_from_IBuffer(iface);
    if (value > buffer->capacity) return E_INVALIDARG;
    buffer->length = value;
    return S_OK;
}

static const IBufferVtbl sys_buffer_vtbl =
{
    sys_buffer_QueryInterface,
    sys_buffer_AddRef,
    sys_buffer_Release,
    sys_buffer_GetIids,
    sys_buffer_GetRuntimeClassName,
    sys_buffer_GetTrustLevel,
    sys_buffer_get_Capacity,
    sys_buffer_get_Length,
    sys_buffer_put_Length,
};

static inline struct sys_buffer *impl_from_IBufferByteAccess(IBufferByteAccess *iface)
{
    return CONTAINING_RECORD(iface, struct sys_buffer, IBufferByteAccess_iface);
}
static HRESULT STDMETHODCALLTYPE sys_bytes_QueryInterface(IBufferByteAccess *iface, REFIID iid, void **out)
{
    return IBuffer_QueryInterface(&impl_from_IBufferByteAccess(iface)->IBuffer_iface, iid, out);
}
static ULONG STDMETHODCALLTYPE sys_bytes_AddRef(IBufferByteAccess *iface)
{
    return IBuffer_AddRef(&impl_from_IBufferByteAccess(iface)->IBuffer_iface);
}
static ULONG STDMETHODCALLTYPE sys_bytes_Release(IBufferByteAccess *iface)
{
    return IBuffer_Release(&impl_from_IBufferByteAccess(iface)->IBuffer_iface);
}
static HRESULT STDMETHODCALLTYPE sys_bytes_Buffer(IBufferByteAccess *iface, BYTE **value)
{
    struct sys_buffer *buffer = impl_from_IBufferByteAccess(iface);
    if (!value) return E_POINTER;
    *value = buffer->data;
    return S_OK;
}

static const IBufferByteAccessVtbl sys_bytes_vtbl =
{
    sys_bytes_QueryInterface,
    sys_bytes_AddRef,
    sys_bytes_Release,
    sys_bytes_Buffer,
};

HRESULT sys_buffer_create(const BYTE *data, UINT32 length, IBuffer **out)
{
    struct sys_buffer *buffer;

    *out = NULL;
    if (!(buffer = calloc(1, sizeof(*buffer)))) return E_OUTOFMEMORY;
    if (!(buffer->data = malloc(length ? length : 1)))
    {
        free(buffer);
        return E_OUTOFMEMORY;
    }
    if (data) memcpy(buffer->data, data, length);
    else memset(buffer->data, 0, length);
    buffer->IBuffer_iface.lpVtbl = &sys_buffer_vtbl;
    buffer->IBufferByteAccess_iface.lpVtbl = &sys_bytes_vtbl;
    buffer->ref = 1;
    buffer->capacity = buffer->length = length;
    *out = &buffer->IBuffer_iface;
    return S_OK;
}

HRESULT sys_buffer_bytes(IBuffer *buffer, BYTE **data, UINT32 *length, UINT32 *capacity)
{
    IBufferByteAccess *access;
    HRESULT hr;

    *data = NULL;
    if (length) *length = 0;
    if (capacity) *capacity = 0;
    if (!buffer) return E_INVALIDARG;
    hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access);
    if (FAILED(hr)) return hr;
    hr = IBufferByteAccess_Buffer(access, data);
    IBufferByteAccess_Release(access);
    if (FAILED(hr)) return hr;
    if (length && FAILED(hr = IBuffer_get_Length(buffer, length))) return hr;
    if (capacity && FAILED(hr = IBuffer_get_Capacity(buffer, capacity))) return hr;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Completed IAsyncOperation<T>
 * ------------------------------------------------------------------------ */
struct sys_async
{
    ISysAsyncOperation ISysAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IID iid;
    const WCHAR *class_name;
    enum sys_async_kind kind;
    UINT32 id;
    AsyncStatus status;
    HRESULT error;
    union sys_async_result result;
    IUnknown *completed;
};

static LONG sys_next_async_id;

static inline struct sys_async *impl_from_ISysAsyncOperation(ISysAsyncOperation *iface)
{
    return CONTAINING_RECORD(iface, struct sys_async, ISysAsyncOperation_iface);
}
static inline struct sys_async *impl_from_async_IAsyncInfo(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct sys_async, IAsyncInfo_iface);
}

static void sys_async_destroy(struct sys_async *async)
{
    if (async->completed) IUnknown_Release(async->completed);
    switch (async->kind)
    {
    case SYS_ASYNC_UNKNOWN:
        if (async->result.unknown) IUnknown_Release(async->result.unknown);
        break;
    case SYS_ASYNC_HSTRING:
        WindowsDeleteString(async->result.string);
        break;
    default:
        break;
    }
    free(async);
}

static HRESULT sys_async_qi(struct sys_async *async, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &async->iid))
        *out = &async->ISysAsyncOperation_iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo))
        *out = &async->IAsyncInfo_iface;
    else
    {
        TRACE("sys_async (%ls): %s not supported, returning E_NOINTERFACE\n", async->class_name, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sys_async_QueryInterface(ISysAsyncOperation *iface, REFIID iid, void **out)
{
    return sys_async_qi(impl_from_ISysAsyncOperation(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_async_AddRef(ISysAsyncOperation *iface)
{
    return InterlockedIncrement(&impl_from_ISysAsyncOperation(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_async_Release(ISysAsyncOperation *iface)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);
    ULONG ref = InterlockedDecrement(&async->ref);
    if (!ref) sys_async_destroy(async);
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_async_GetIids(ISysAsyncOperation *iface, ULONG *iid_count, IID **iids)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = async->iid;
    (*iids)[1] = IID_IAsyncInfo;
    *iid_count = 2;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_async_GetRuntimeClassName(ISysAsyncOperation *iface, HSTRING *class_name)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);
    if (!class_name) return E_POINTER;
    return hstring_from_wide(async->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_async_GetTrustLevel(ISysAsyncOperation *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_async_put_Completed(ISysAsyncOperation *iface, IUnknown *handler)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);
    BOOL invoke = FALSE;

    TRACE("async %p (%ls), handler %p\n", async, async->class_name, handler);
    EnterCriticalSection(&uwpshim_cs);
    if (async->completed)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    if (handler)
    {
        async->completed = handler;
        IUnknown_AddRef(handler);
        invoke = async->status != Started;
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (invoke)
        ((ISysAsyncCompletedHandler *)handler)->lpVtbl->Invoke((ISysAsyncCompletedHandler *)handler, iface, async->status);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_async_get_Completed(ISysAsyncOperation *iface, IUnknown **handler)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);
    if (!handler) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *handler = async->completed;
    if (*handler) IUnknown_AddRef(*handler);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_async_GetResults(ISysAsyncOperation *iface, void *results)
{
    struct sys_async *async = impl_from_ISysAsyncOperation(iface);

    if (!results) return E_POINTER;
    switch (async->kind)
    {
    case SYS_ASYNC_UNKNOWN: *(IUnknown **)results = NULL; break;
    case SYS_ASYNC_HSTRING: *(HSTRING *)results = NULL; break;
    case SYS_ASYNC_UINT32: *(UINT32 *)results = 0; break;
    case SYS_ASYNC_INT64: *(INT64 *)results = 0; break;
    case SYS_ASYNC_BOOLEAN: *(boolean *)results = FALSE; break;
    case SYS_ASYNC_ENUM: *(INT32 *)results = 0; break;
    }
    if (async->status == Error) return async->error;
    if (async->status == Canceled) return E_ABORT;
    if (async->status != Completed) return E_ILLEGAL_METHOD_CALL;
    switch (async->kind)
    {
    case SYS_ASYNC_UNKNOWN:
        *(IUnknown **)results = async->result.unknown;
        if (async->result.unknown) IUnknown_AddRef(async->result.unknown);
        break;
    case SYS_ASYNC_HSTRING: return WindowsDuplicateString(async->result.string, (HSTRING *)results);
    case SYS_ASYNC_UINT32: *(UINT32 *)results = async->result.u32; break;
    case SYS_ASYNC_INT64: *(INT64 *)results = async->result.i64; break;
    case SYS_ASYNC_BOOLEAN: *(boolean *)results = async->result.b; break;
    case SYS_ASYNC_ENUM: *(INT32 *)results = async->result.e; break;
    }
    return S_OK;
}

static const ISysAsyncOperationVtbl sys_async_vtbl =
{
    sys_async_QueryInterface,
    sys_async_AddRef,
    sys_async_Release,
    sys_async_GetIids,
    sys_async_GetRuntimeClassName,
    sys_async_GetTrustLevel,
    sys_async_put_Completed,
    sys_async_get_Completed,
    sys_async_GetResults,
};

static HRESULT STDMETHODCALLTYPE sys_asyncinfo_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    return sys_async_qi(impl_from_async_IAsyncInfo(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_asyncinfo_AddRef(IAsyncInfo *iface)
{
    return sys_async_AddRef(&impl_from_async_IAsyncInfo(iface)->ISysAsyncOperation_iface);
}
static ULONG STDMETHODCALLTYPE sys_asyncinfo_Release(IAsyncInfo *iface)
{
    return sys_async_Release(&impl_from_async_IAsyncInfo(iface)->ISysAsyncOperation_iface);
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_GetIids(IAsyncInfo *iface, ULONG *iid_count, IID **iids)
{
    return sys_async_GetIids(&impl_from_async_IAsyncInfo(iface)->ISysAsyncOperation_iface, iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *class_name)
{
    return sys_async_GetRuntimeClassName(&impl_from_async_IAsyncInfo(iface)->ISysAsyncOperation_iface, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_GetTrustLevel(IAsyncInfo *iface, TrustLevel *trust_level)
{
    return sys_async_GetTrustLevel(&impl_from_async_IAsyncInfo(iface)->ISysAsyncOperation_iface, trust_level);
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    if (!id) return E_POINTER;
    *id = impl_from_async_IAsyncInfo(iface)->id;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    if (!status) return E_POINTER;
    *status = impl_from_async_IAsyncInfo(iface)->status;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    if (!error_code) return E_POINTER;
    *error_code = impl_from_async_IAsyncInfo(iface)->error;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_Cancel(IAsyncInfo *iface)
{
    TRACE("async %p (already completed, no-op)\n", iface);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_asyncinfo_Close(IAsyncInfo *iface)
{
    TRACE("async %p\n", iface);
    return S_OK;
}

static const IAsyncInfoVtbl sys_asyncinfo_vtbl =
{
    sys_asyncinfo_QueryInterface,
    sys_asyncinfo_AddRef,
    sys_asyncinfo_Release,
    sys_asyncinfo_GetIids,
    sys_asyncinfo_GetRuntimeClassName,
    sys_asyncinfo_GetTrustLevel,
    sys_asyncinfo_get_Id,
    sys_asyncinfo_get_Status,
    sys_asyncinfo_get_ErrorCode,
    sys_asyncinfo_Cancel,
    sys_asyncinfo_Close,
};

HRESULT sys_async_completed(REFIID iid, const WCHAR *class_name, enum sys_async_kind kind, HRESULT error,
                            const union sys_async_result *result, void **out)
{
    struct sys_async *async;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(async = calloc(1, sizeof(*async)))) return E_OUTOFMEMORY;
    async->ISysAsyncOperation_iface.lpVtbl = &sys_async_vtbl;
    async->IAsyncInfo_iface.lpVtbl = &sys_asyncinfo_vtbl;
    async->ref = 1;
    async->iid = *iid;
    async->class_name = class_name;
    async->kind = kind;
    async->id = (UINT32)InterlockedIncrement(&sys_next_async_id);
    async->error = error;
    async->status = FAILED(error) ? Error : Completed;
    if (SUCCEEDED(error) && result) async->result = *result;
    TRACE("created completed async %p (%ls), id %u, hr %#lx\n", async, class_name, async->id, (unsigned long)error);
    *out = &async->ISysAsyncOperation_iface;
    return S_OK;
}

HRESULT sys_async_unknown(REFIID iid, const WCHAR *class_name, HRESULT error, IUnknown *result, void **out)
{
    union sys_async_result r;
    HRESULT hr;
    r.unknown = result;
    hr = sys_async_completed(iid, class_name, SYS_ASYNC_UNKNOWN, error, &r, out);
    if (FAILED(hr) || FAILED(error)) { if (result) IUnknown_Release(result); }
    return hr;
}

HRESULT sys_async_hstring(REFIID iid, const WCHAR *class_name, HRESULT error, HSTRING result, void **out)
{
    union sys_async_result r;
    HRESULT hr;
    r.string = result;
    hr = sys_async_completed(iid, class_name, SYS_ASYNC_HSTRING, error, &r, out);
    if (FAILED(hr) || FAILED(error)) WindowsDeleteString(result);
    return hr;
}

HRESULT sys_async_boolean(REFIID iid, const WCHAR *class_name, HRESULT error, boolean result, void **out)
{
    union sys_async_result r;
    r.b = result;
    return sys_async_completed(iid, class_name, SYS_ASYNC_BOOLEAN, error, &r, out);
}

HRESULT sys_async_enum(REFIID iid, const WCHAR *class_name, HRESULT error, INT32 result, void **out)
{
    union sys_async_result r;
    r.e = result;
    return sys_async_completed(iid, class_name, SYS_ASYNC_ENUM, error, &r, out);
}

HRESULT sys_async_uint32(REFIID iid, const WCHAR *class_name, HRESULT error, UINT32 result, void **out)
{
    union sys_async_result r;
    r.u32 = result;
    return sys_async_completed(iid, class_name, SYS_ASYNC_UINT32, error, &r, out);
}

HRESULT sys_async_int64(REFIID iid, const WCHAR *class_name, HRESULT error, INT64 result, void **out)
{
    union sys_async_result r;
    r.i64 = result;
    return sys_async_completed(iid, class_name, SYS_ASYNC_INT64, error, &r, out);
}

HRESULT sys_async_action(HRESULT error, IAsyncAction **out)
{
    struct async_object *async;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = async_create(ASYNC_ACTION, &async))) return hr;
    async_complete(async, error, FALSE);
    *out = async_action_iface(async);
    return S_OK;
}

/* ------------------------------------------------------------------------
 * IVector<T*> / IVectorView<T*> / IIterable<T*> / IIterator<T*>
 * ------------------------------------------------------------------------ */
struct sys_vector
{
    ISysVector ISysVector_iface;
    ISysVectorView ISysVectorView_iface;
    ISysIterable ISysIterable_iface;
    LONG ref;
    const struct sys_vector_type *type;
    BOOL is_view;
    IUnknown **items;
    UINT32 count;
    UINT32 capacity;
};

struct sys_iterator
{
    ISysIterator ISysIterator_iface;
    LONG ref;
    struct sys_vector *vector;
    UINT32 index;
};

static inline struct sys_vector *impl_from_ISysVector(ISysVector *iface)
{
    return CONTAINING_RECORD(iface, struct sys_vector, ISysVector_iface);
}
static inline struct sys_vector *impl_from_ISysVectorView(ISysVectorView *iface)
{
    return CONTAINING_RECORD(iface, struct sys_vector, ISysVectorView_iface);
}
static inline struct sys_vector *impl_from_ISysIterable(ISysIterable *iface)
{
    return CONTAINING_RECORD(iface, struct sys_vector, ISysIterable_iface);
}
static inline struct sys_iterator *impl_from_ISysIterator(ISysIterator *iface)
{
    return CONTAINING_RECORD(iface, struct sys_iterator, ISysIterator_iface);
}

static void sys_vector_destroy(struct sys_vector *vector)
{
    UINT32 i;
    for (i = 0; i < vector->count; i++)
        if (vector->items[i]) IUnknown_Release(vector->items[i]);
    free(vector->items);
    free(vector);
}

static HRESULT sys_vector_qi(struct sys_vector *vector, REFIID iid, void **out)
{
    const struct sys_vector_type *type = vector->type;
    BOOL has_vector = type->vector && !vector->is_view;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = has_vector ? (void *)&vector->ISysVector_iface : (void *)&vector->ISysVectorView_iface;
    else if (has_vector && IsEqualGUID(iid, type->vector))
        *out = &vector->ISysVector_iface;
    else if (type->view && IsEqualGUID(iid, type->view))
        *out = &vector->ISysVectorView_iface;
    else if (type->iterable && IsEqualGUID(iid, type->iterable))
        *out = &vector->ISysIterable_iface;
    else
    {
        TRACE("sys_vector (%ls): %s not supported, returning E_NOINTERFACE\n", type->class_name, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG sys_vector_addref(struct sys_vector *vector)
{
    return InterlockedIncrement(&vector->ref);
}
static ULONG sys_vector_release(struct sys_vector *vector)
{
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) sys_vector_destroy(vector);
    return ref;
}
static HRESULT sys_vector_get_iids(struct sys_vector *vector, ULONG *iid_count, IID **iids)
{
    const struct sys_vector_type *type = vector->type;
    ULONG n = 0;

    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(3 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (type->vector && !vector->is_view) (*iids)[n++] = *type->vector;
    if (type->view) (*iids)[n++] = *type->view;
    if (type->iterable) (*iids)[n++] = *type->iterable;
    *iid_count = n;
    return S_OK;
}
static HRESULT sys_vector_get_at(struct sys_vector *vector, UINT32 index, IUnknown **value)
{
    HRESULT hr = S_OK;
    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= vector->count) hr = E_BOUNDS;
    else if ((*value = vector->items[index])) IUnknown_AddRef(*value);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}
static HRESULT sys_vector_index_of(struct sys_vector *vector, IUnknown *element, UINT32 *index, BOOLEAN *found)
{
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    EnterCriticalSection(&uwpshim_cs);
    for (i = 0; i < vector->count; i++)
    {
        if (vector->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT sys_vector_get_many(struct sys_vector *vector, UINT32 start, UINT32 size, IUnknown **items, UINT32 *count)
{
    UINT32 i, n = 0;
    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    if (start > vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    for (i = start; i < vector->count && n < size; i++, n++)
    {
        items[n] = vector->items[i];
        if (items[n]) IUnknown_AddRef(items[n]);
    }
    LeaveCriticalSection(&uwpshim_cs);
    *count = n;
    return S_OK;
}
static HRESULT sys_vector_reserve(struct sys_vector *vector, UINT32 count)
{
    IUnknown **items;
    UINT32 capacity;

    if (count <= vector->capacity) return S_OK;
    capacity = vector->capacity ? vector->capacity * 2 : 4;
    if (capacity < count) capacity = count;
    if (!(items = realloc(vector->items, capacity * sizeof(*items)))) return E_OUTOFMEMORY;
    vector->items = items;
    vector->capacity = capacity;
    return S_OK;
}

/* --- ISysVector (IVector<T*>) --- */
static HRESULT STDMETHODCALLTYPE sys_vec_QueryInterface(ISysVector *iface, REFIID iid, void **out)
{
    return sys_vector_qi(impl_from_ISysVector(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_vec_AddRef(ISysVector *iface)
{
    return sys_vector_addref(impl_from_ISysVector(iface));
}
static ULONG STDMETHODCALLTYPE sys_vec_Release(ISysVector *iface)
{
    return sys_vector_release(impl_from_ISysVector(iface));
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetIids(ISysVector *iface, ULONG *iid_count, IID **iids)
{
    return sys_vector_get_iids(impl_from_ISysVector(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetRuntimeClassName(ISysVector *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_ISysVector(iface)->type->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetTrustLevel(ISysVector *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetAt(ISysVector *iface, UINT32 index, IUnknown **value)
{
    return sys_vector_get_at(impl_from_ISysVector(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE sys_vec_get_Size(ISysVector *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ISysVector(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetView(ISysVector *iface, ISysVector **value)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    ISysVector *view;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    hr = sys_vector_create(vector->type, vector->items, vector->count, &view);
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr)) return hr;
    impl_from_ISysVector(view)->is_view = TRUE;
    *value = (ISysVector *)&impl_from_ISysVector(view)->ISysVectorView_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_IndexOf(ISysVector *iface, IUnknown *element, UINT32 *index, BOOLEAN *value)
{
    return sys_vector_index_of(impl_from_ISysVector(iface), element, index, value);
}
static HRESULT STDMETHODCALLTYPE sys_vec_SetAt(ISysVector *iface, UINT32 index, IUnknown *value)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    IUnknown *old;

    EnterCriticalSection(&uwpshim_cs);
    if (index >= vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    old = vector->items[index];
    vector->items[index] = value;
    if (value) IUnknown_AddRef(value);
    LeaveCriticalSection(&uwpshim_cs);
    if (old) IUnknown_Release(old);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_InsertAt(ISysVector *iface, UINT32 index, IUnknown *value)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    HRESULT hr;

    EnterCriticalSection(&uwpshim_cs);
    if (index > vector->count) hr = E_BOUNDS;
    else if (SUCCEEDED(hr = sys_vector_reserve(vector, vector->count + 1)))
    {
        memmove(&vector->items[index + 1], &vector->items[index], (vector->count - index) * sizeof(*vector->items));
        vector->items[index] = value;
        if (value) IUnknown_AddRef(value);
        vector->count++;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_vec_RemoveAt(ISysVector *iface, UINT32 index)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    IUnknown *old;

    EnterCriticalSection(&uwpshim_cs);
    if (index >= vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    old = vector->items[index];
    memmove(&vector->items[index], &vector->items[index + 1], (vector->count - index - 1) * sizeof(*vector->items));
    vector->count--;
    LeaveCriticalSection(&uwpshim_cs);
    if (old) IUnknown_Release(old);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_Append(ISysVector *iface, IUnknown *value)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    HRESULT hr;

    EnterCriticalSection(&uwpshim_cs);
    if (SUCCEEDED(hr = sys_vector_reserve(vector, vector->count + 1)))
    {
        vector->items[vector->count++] = value;
        if (value) IUnknown_AddRef(value);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_vec_RemoveAtEnd(ISysVector *iface)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    UINT32 count;

    EnterCriticalSection(&uwpshim_cs);
    count = vector->count;
    LeaveCriticalSection(&uwpshim_cs);
    if (!count) return E_BOUNDS;
    return sys_vec_RemoveAt(iface, count - 1);
}
static HRESULT STDMETHODCALLTYPE sys_vec_Clear(ISysVector *iface)
{
    struct sys_vector *vector = impl_from_ISysVector(iface);
    IUnknown **items;
    UINT32 i, count;

    EnterCriticalSection(&uwpshim_cs);
    items = vector->items;
    count = vector->count;
    vector->items = NULL;
    vector->count = vector->capacity = 0;
    LeaveCriticalSection(&uwpshim_cs);
    for (i = 0; i < count; i++)
        if (items[i]) IUnknown_Release(items[i]);
    free(items);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_vec_GetMany(ISysVector *iface, UINT32 start, UINT32 size, IUnknown **items, UINT32 *count)
{
    return sys_vector_get_many(impl_from_ISysVector(iface), start, size, items, count);
}
static HRESULT STDMETHODCALLTYPE sys_vec_ReplaceAll(ISysVector *iface, UINT32 count, IUnknown **items)
{
    UINT32 i;
    HRESULT hr;

    if (count && !items) return E_POINTER;
    if (FAILED(hr = sys_vec_Clear(iface))) return hr;
    for (i = 0; i < count; i++)
        if (FAILED(hr = sys_vec_Append(iface, items[i]))) return hr;
    return S_OK;
}

static const ISysVectorVtbl sys_vec_vtbl =
{
    sys_vec_QueryInterface,
    sys_vec_AddRef,
    sys_vec_Release,
    sys_vec_GetIids,
    sys_vec_GetRuntimeClassName,
    sys_vec_GetTrustLevel,
    sys_vec_GetAt,
    sys_vec_get_Size,
    sys_vec_GetView,
    sys_vec_IndexOf,
    sys_vec_SetAt,
    sys_vec_InsertAt,
    sys_vec_RemoveAt,
    sys_vec_Append,
    sys_vec_RemoveAtEnd,
    sys_vec_Clear,
    sys_vec_GetMany,
    sys_vec_ReplaceAll,
};

/* --- ISysVectorView --- */
static HRESULT STDMETHODCALLTYPE sys_view_QueryInterface(ISysVectorView *iface, REFIID iid, void **out)
{
    return sys_vector_qi(impl_from_ISysVectorView(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_view_AddRef(ISysVectorView *iface)
{
    return sys_vector_addref(impl_from_ISysVectorView(iface));
}
static ULONG STDMETHODCALLTYPE sys_view_Release(ISysVectorView *iface)
{
    return sys_vector_release(impl_from_ISysVectorView(iface));
}
static HRESULT STDMETHODCALLTYPE sys_view_GetIids(ISysVectorView *iface, ULONG *iid_count, IID **iids)
{
    return sys_vector_get_iids(impl_from_ISysVectorView(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sys_view_GetRuntimeClassName(ISysVectorView *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_ISysVectorView(iface)->type->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_view_GetTrustLevel(ISysVectorView *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_view_GetAt(ISysVectorView *iface, UINT32 index, IUnknown **value)
{
    return sys_vector_get_at(impl_from_ISysVectorView(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE sys_view_get_Size(ISysVectorView *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ISysVectorView(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_view_IndexOf(ISysVectorView *iface, IUnknown *element, UINT32 *index, BOOLEAN *value)
{
    return sys_vector_index_of(impl_from_ISysVectorView(iface), element, index, value);
}
static HRESULT STDMETHODCALLTYPE sys_view_GetMany(ISysVectorView *iface, UINT32 start, UINT32 size, IUnknown **items, UINT32 *count)
{
    return sys_vector_get_many(impl_from_ISysVectorView(iface), start, size, items, count);
}

static const ISysVectorViewVtbl sys_view_vtbl =
{
    sys_view_QueryInterface,
    sys_view_AddRef,
    sys_view_Release,
    sys_view_GetIids,
    sys_view_GetRuntimeClassName,
    sys_view_GetTrustLevel,
    sys_view_GetAt,
    sys_view_get_Size,
    sys_view_IndexOf,
    sys_view_GetMany,
};

/* --- ISysIterator --- */
static HRESULT STDMETHODCALLTYPE sys_iter_QueryInterface(ISysIterator *iface, REFIID iid, void **out)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    const IID *iterator = iter->vector->type->iterator;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || (iterator && IsEqualGUID(iid, iterator)))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    TRACE("sys_iterator: %s not supported, returning E_NOINTERFACE\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE sys_iter_AddRef(ISysIterator *iface)
{
    return InterlockedIncrement(&impl_from_ISysIterator(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_iter_Release(ISysIterator *iface)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    ULONG ref = InterlockedDecrement(&iter->ref);
    if (!ref)
    {
        sys_vector_release(iter->vector);
        free(iter);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_iter_GetIids(ISysIterator *iface, ULONG *iid_count, IID **iids)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (iter->vector->type->iterator)
    {
        (*iids)[0] = *iter->vector->type->iterator;
        *iid_count = 1;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_iter_GetRuntimeClassName(ISysIterator *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IIterator`1", class_name);
}
static HRESULT STDMETHODCALLTYPE sys_iter_GetTrustLevel(ISysIterator *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_iter_get_Current(ISysIterator *iface, IUnknown **value)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    return sys_vector_get_at(iter->vector, iter->index, value);
}
static HRESULT STDMETHODCALLTYPE sys_iter_get_HasCurrent(ISysIterator *iface, boolean *value)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    if (!value) return E_POINTER;
    *value = iter->index < iter->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_iter_MoveNext(ISysIterator *iface, boolean *value)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    if (!value) return E_POINTER;
    if (iter->index < iter->vector->count) iter->index++;
    *value = iter->index < iter->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_iter_GetMany(ISysIterator *iface, UINT32 size, IUnknown **items, UINT32 *count)
{
    struct sys_iterator *iter = impl_from_ISysIterator(iface);
    HRESULT hr = sys_vector_get_many(iter->vector, iter->index, size, items, count);
    if (SUCCEEDED(hr)) iter->index += *count;
    return hr;
}

static const ISysIteratorVtbl sys_iter_vtbl =
{
    sys_iter_QueryInterface,
    sys_iter_AddRef,
    sys_iter_Release,
    sys_iter_GetIids,
    sys_iter_GetRuntimeClassName,
    sys_iter_GetTrustLevel,
    sys_iter_get_Current,
    sys_iter_get_HasCurrent,
    sys_iter_MoveNext,
    sys_iter_GetMany,
};

/* --- ISysIterable --- */
static HRESULT STDMETHODCALLTYPE sys_iterable_QueryInterface(ISysIterable *iface, REFIID iid, void **out)
{
    return sys_vector_qi(impl_from_ISysIterable(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_iterable_AddRef(ISysIterable *iface)
{
    return sys_vector_addref(impl_from_ISysIterable(iface));
}
static ULONG STDMETHODCALLTYPE sys_iterable_Release(ISysIterable *iface)
{
    return sys_vector_release(impl_from_ISysIterable(iface));
}
static HRESULT STDMETHODCALLTYPE sys_iterable_GetIids(ISysIterable *iface, ULONG *iid_count, IID **iids)
{
    return sys_vector_get_iids(impl_from_ISysIterable(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sys_iterable_GetRuntimeClassName(ISysIterable *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_ISysIterable(iface)->type->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_iterable_GetTrustLevel(ISysIterable *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_iterable_First(ISysIterable *iface, void **value)
{
    struct sys_vector *vector = impl_from_ISysIterable(iface);
    struct sys_iterator *iter;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->ISysIterator_iface.lpVtbl = &sys_iter_vtbl;
    iter->ref = 1;
    iter->vector = vector;
    sys_vector_addref(vector);
    *value = &iter->ISysIterator_iface;
    return S_OK;
}

static const ISysIterableVtbl sys_iterable_vtbl =
{
    sys_iterable_QueryInterface,
    sys_iterable_AddRef,
    sys_iterable_Release,
    sys_iterable_GetIids,
    sys_iterable_GetRuntimeClassName,
    sys_iterable_GetTrustLevel,
    sys_iterable_First,
};

HRESULT sys_vector_create(const struct sys_vector_type *type, IUnknown **items, UINT32 count, ISysVector **out)
{
    struct sys_vector *vector;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    vector->ISysVector_iface.lpVtbl = &sys_vec_vtbl;
    vector->ISysVectorView_iface.lpVtbl = &sys_view_vtbl;
    vector->ISysIterable_iface.lpVtbl = &sys_iterable_vtbl;
    vector->ref = 1;
    vector->type = type;
    vector->is_view = !type->vector;
    if (count)
    {
        if (!(vector->items = calloc(count, sizeof(*vector->items))))
        {
            free(vector);
            return E_OUTOFMEMORY;
        }
        vector->capacity = count;
        for (i = 0; i < count; i++)
        {
            vector->items[i] = items[i];
            if (items[i]) IUnknown_AddRef(items[i]);
        }
        vector->count = count;
    }
    *out = &vector->ISysVector_iface;
    return S_OK;
}

/* Shared instantiations */
const struct sys_vector_type sys_vector_type_uicommand =
{
    &IID_IVector_IUICommand, &IID_IVectorView_IUICommand, &IID_IIterable_IUICommand, &IID_IIterator_IUICommand,
    L"Windows.Foundation.Collections.IVector`1<Windows.UI.Popups.IUICommand>",
};
const struct sys_vector_type sys_vector_type_deviceinformation =
{
    NULL, &IID_IVectorView_DeviceInformation, &IID_IIterable_DeviceInformation, &IID_IIterator_DeviceInformation,
    L"Windows.Devices.Enumeration.DeviceInformationCollection",
};
const struct sys_vector_type sys_vector_type_package =
{
    NULL, &IID_IVectorView_Package, &IID_IIterable_Package, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Package>",
};
const struct sys_vector_type sys_vector_type_pointerdevice =
{
    NULL, &IID_IVectorView_PointerDevice, NULL, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Devices.Input.PointerDevice>",
};
const struct sys_vector_type sys_vector_type_connectionprofile =
{
    NULL, &IID_IVectorView_ConnectionProfile, &IID_IIterable_ConnectionProfile, &IID_IIterator_ConnectionProfile,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Networking.Connectivity.ConnectionProfile>",
};
const struct sys_vector_type sys_vector_type_hostname =
{
    NULL, &IID_IVectorView_HostName, &IID_IIterable_HostName, &IID_IIterator_HostName,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Networking.HostName>",
};
const struct sys_vector_type sys_vector_type_voiceinformation =
{
    NULL, &IID_IVectorView_VoiceInformation, &IID_IIterable_VoiceInformation, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Media.SpeechSynthesis.VoiceInformation>",
};
const struct sys_vector_type sys_vector_type_language =
{
    NULL, &IID_IVectorView_Language, &IID_IIterable_Language, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Globalization.Language>",
};
const struct sys_vector_type sys_vector_type_gamesaveblobinfo =
{
    NULL, &IID_IVectorView_GameSaveBlobInfo, &IID_IIterable_GameSaveBlobInfo, &IID_IIterator_GameSaveBlobInfo,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.XboxLive.Storage.GameSaveBlobInfo>",
};
const struct sys_vector_type sys_vector_type_gamesavecontainerinfo =
{
    NULL, &IID_IVectorView_GameSaveContainerInfo, &IID_IIterable_GameSaveContainerInfo, &IID_IIterator_GameSaveContainerInfo,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.XboxLive.Storage.GameSaveContainerInfo>",
};

/* ------------------------------------------------------------------------
 * IVector<HSTRING> / IVectorView<HSTRING> / IIterable<HSTRING> / IIterator<HSTRING>
 * ------------------------------------------------------------------------ */
struct sys_strvec
{
    IVector_HSTRING IVector_HSTRING_iface;
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    LONG ref;
    BOOL mutable;
    HSTRING *items;
    UINT32 count;
    UINT32 capacity;
};

struct sys_striter
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    LONG ref;
    struct sys_strvec *vector;
    UINT32 index;
};

static inline struct sys_strvec *impl_from_IVector_HSTRING(IVector_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_strvec, IVector_HSTRING_iface);
}
static inline struct sys_strvec *impl_from_IVectorView_HSTRING(IVectorView_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_strvec, IVectorView_HSTRING_iface);
}
static inline struct sys_strvec *impl_from_IIterable_HSTRING(IIterable_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_strvec, IIterable_HSTRING_iface);
}
static inline struct sys_striter *impl_from_IIterator_HSTRING(IIterator_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_striter, IIterator_HSTRING_iface);
}

static void sys_strvec_destroy(struct sys_strvec *vector)
{
    UINT32 i;
    for (i = 0; i < vector->count; i++) WindowsDeleteString(vector->items[i]);
    free(vector->items);
    free(vector);
}

static HRESULT sys_strvec_qi(struct sys_strvec *vector, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = vector->mutable ? (void *)&vector->IVector_HSTRING_iface : (void *)&vector->IVectorView_HSTRING_iface;
    else if (vector->mutable && IsEqualGUID(iid, &IID_IVector_HSTRING))
        *out = &vector->IVector_HSTRING_iface;
    else if (IsEqualGUID(iid, &IID_IVectorView_HSTRING))
        *out = &vector->IVectorView_HSTRING_iface;
    else if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
        *out = &vector->IIterable_HSTRING_iface;
    else
    {
        TRACE("sys_strvec: %s not supported, returning E_NOINTERFACE\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG sys_strvec_addref(struct sys_strvec *vector)
{
    return InterlockedIncrement(&vector->ref);
}
static ULONG sys_strvec_release(struct sys_strvec *vector)
{
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) sys_strvec_destroy(vector);
    return ref;
}
static HRESULT sys_strvec_get_iids(struct sys_strvec *vector, ULONG *iid_count, IID **iids)
{
    ULONG n = 0;
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(3 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (vector->mutable) (*iids)[n++] = IID_IVector_HSTRING;
    (*iids)[n++] = IID_IVectorView_HSTRING;
    (*iids)[n++] = IID_IIterable_HSTRING;
    *iid_count = n;
    return S_OK;
}
static HRESULT sys_strvec_class_name(struct sys_strvec *vector, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(vector->mutable ? L"Windows.Foundation.Collections.IVector`1<String>"
                                             : L"Windows.Foundation.Collections.IVectorView`1<String>", class_name);
}
static HRESULT sys_strvec_get_at(struct sys_strvec *vector, UINT32 index, HSTRING *value)
{
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    hr = index < vector->count ? WindowsDuplicateString(vector->items[index], value) : E_BOUNDS;
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}
static HRESULT sys_strvec_index_of(struct sys_strvec *vector, HSTRING element, UINT32 *index, BOOLEAN *found)
{
    UINT32 i;
    INT32 order;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    EnterCriticalSection(&uwpshim_cs);
    for (i = 0; i < vector->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(vector->items[i], element, &order)) && !order)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT sys_strvec_get_many(struct sys_strvec *vector, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    UINT32 i, n = 0;
    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    if (start > vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    for (i = start; i < vector->count && n < size; i++, n++)
        WindowsDuplicateString(vector->items[i], &items[n]);
    LeaveCriticalSection(&uwpshim_cs);
    *count = n;
    return S_OK;
}
static HRESULT sys_strvec_insert(struct sys_strvec *vector, UINT32 index, HSTRING value)
{
    HSTRING copy;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    EnterCriticalSection(&uwpshim_cs);
    if (index > vector->count) hr = E_BOUNDS;
    else if (vector->count == vector->capacity)
    {
        UINT32 capacity = vector->capacity ? vector->capacity * 2 : 4;
        HSTRING *items = realloc(vector->items, capacity * sizeof(*items));
        if (!items) hr = E_OUTOFMEMORY;
        else
        {
            vector->items = items;
            vector->capacity = capacity;
        }
    }
    if (SUCCEEDED(hr))
    {
        memmove(&vector->items[index + 1], &vector->items[index], (vector->count - index) * sizeof(*vector->items));
        vector->items[index] = copy;
        vector->count++;
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr)) WindowsDeleteString(copy);
    return hr;
}
static HRESULT sys_strvec_remove(struct sys_strvec *vector, UINT32 index)
{
    HSTRING old;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    old = vector->items[index];
    memmove(&vector->items[index], &vector->items[index + 1], (vector->count - index - 1) * sizeof(*vector->items));
    vector->count--;
    LeaveCriticalSection(&uwpshim_cs);
    WindowsDeleteString(old);
    return S_OK;
}

/* --- IVector<HSTRING> --- */
static HRESULT STDMETHODCALLTYPE strvec_QueryInterface(IVector_HSTRING *iface, REFIID iid, void **out)
{
    return sys_strvec_qi(impl_from_IVector_HSTRING(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE strvec_AddRef(IVector_HSTRING *iface)
{
    return sys_strvec_addref(impl_from_IVector_HSTRING(iface));
}
static ULONG STDMETHODCALLTYPE strvec_Release(IVector_HSTRING *iface)
{
    return sys_strvec_release(impl_from_IVector_HSTRING(iface));
}
static HRESULT STDMETHODCALLTYPE strvec_GetIids(IVector_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    return sys_strvec_get_iids(impl_from_IVector_HSTRING(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE strvec_GetRuntimeClassName(IVector_HSTRING *iface, HSTRING *class_name)
{
    return sys_strvec_class_name(impl_from_IVector_HSTRING(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE strvec_GetTrustLevel(IVector_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strvec_GetAt(IVector_HSTRING *iface, UINT32 index, HSTRING *value)
{
    return sys_strvec_get_at(impl_from_IVector_HSTRING(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE strvec_get_Size(IVector_HSTRING *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVector_HSTRING(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strvec_GetView(IVector_HSTRING *iface, IVectorView_HSTRING **value)
{
    struct sys_strvec *vector = impl_from_IVector_HSTRING(iface);
    IVector_HSTRING *view;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    {
        UINT32 i;
        const WCHAR **items = calloc(vector->count ? vector->count : 1, sizeof(*items));
        if (!items) hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < vector->count; i++) items[i] = hstring_wide(vector->items[i]);
            hr = sys_string_vector_create(items, vector->count, FALSE, &view);
            free(items);
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr)) return hr;
    *value = &impl_from_IVector_HSTRING(view)->IVectorView_HSTRING_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strvec_IndexOf(IVector_HSTRING *iface, HSTRING element, UINT32 *index, BOOLEAN *value)
{
    return sys_strvec_index_of(impl_from_IVector_HSTRING(iface), element, index, value);
}
static HRESULT STDMETHODCALLTYPE strvec_SetAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    struct sys_strvec *vector = impl_from_IVector_HSTRING(iface);
    HSTRING copy, old;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= vector->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        WindowsDeleteString(copy);
        return E_BOUNDS;
    }
    old = vector->items[index];
    vector->items[index] = copy;
    LeaveCriticalSection(&uwpshim_cs);
    WindowsDeleteString(old);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strvec_InsertAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    return sys_strvec_insert(impl_from_IVector_HSTRING(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE strvec_RemoveAt(IVector_HSTRING *iface, UINT32 index)
{
    return sys_strvec_remove(impl_from_IVector_HSTRING(iface), index);
}
static HRESULT STDMETHODCALLTYPE strvec_Append(IVector_HSTRING *iface, HSTRING value)
{
    struct sys_strvec *vector = impl_from_IVector_HSTRING(iface);
    return sys_strvec_insert(vector, vector->count, value);
}
static HRESULT STDMETHODCALLTYPE strvec_RemoveAtEnd(IVector_HSTRING *iface)
{
    struct sys_strvec *vector = impl_from_IVector_HSTRING(iface);
    if (!vector->count) return E_BOUNDS;
    return sys_strvec_remove(vector, vector->count - 1);
}
static HRESULT STDMETHODCALLTYPE strvec_Clear(IVector_HSTRING *iface)
{
    struct sys_strvec *vector = impl_from_IVector_HSTRING(iface);
    HSTRING *items;
    UINT32 i, count;

    EnterCriticalSection(&uwpshim_cs);
    items = vector->items;
    count = vector->count;
    vector->items = NULL;
    vector->count = vector->capacity = 0;
    LeaveCriticalSection(&uwpshim_cs);
    for (i = 0; i < count; i++) WindowsDeleteString(items[i]);
    free(items);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strvec_GetMany(IVector_HSTRING *iface, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    return sys_strvec_get_many(impl_from_IVector_HSTRING(iface), start, size, items, count);
}
static HRESULT STDMETHODCALLTYPE strvec_ReplaceAll(IVector_HSTRING *iface, UINT32 count, HSTRING *items)
{
    UINT32 i;
    HRESULT hr;

    if (count && !items) return E_POINTER;
    if (FAILED(hr = strvec_Clear(iface))) return hr;
    for (i = 0; i < count; i++)
        if (FAILED(hr = strvec_Append(iface, items[i]))) return hr;
    return S_OK;
}

static const IVector_HSTRINGVtbl strvec_vtbl =
{
    strvec_QueryInterface,
    strvec_AddRef,
    strvec_Release,
    strvec_GetIids,
    strvec_GetRuntimeClassName,
    strvec_GetTrustLevel,
    strvec_GetAt,
    strvec_get_Size,
    strvec_GetView,
    strvec_IndexOf,
    strvec_SetAt,
    strvec_InsertAt,
    strvec_RemoveAt,
    strvec_Append,
    strvec_RemoveAtEnd,
    strvec_Clear,
    strvec_GetMany,
    strvec_ReplaceAll,
};

/* --- IVectorView<HSTRING> --- */
static HRESULT STDMETHODCALLTYPE strview_QueryInterface(IVectorView_HSTRING *iface, REFIID iid, void **out)
{
    return sys_strvec_qi(impl_from_IVectorView_HSTRING(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE strview_AddRef(IVectorView_HSTRING *iface)
{
    return sys_strvec_addref(impl_from_IVectorView_HSTRING(iface));
}
static ULONG STDMETHODCALLTYPE strview_Release(IVectorView_HSTRING *iface)
{
    return sys_strvec_release(impl_from_IVectorView_HSTRING(iface));
}
static HRESULT STDMETHODCALLTYPE strview_GetIids(IVectorView_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    return sys_strvec_get_iids(impl_from_IVectorView_HSTRING(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE strview_GetRuntimeClassName(IVectorView_HSTRING *iface, HSTRING *class_name)
{
    return sys_strvec_class_name(impl_from_IVectorView_HSTRING(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE strview_GetTrustLevel(IVectorView_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strview_GetAt(IVectorView_HSTRING *iface, UINT32 index, HSTRING *value)
{
    return sys_strvec_get_at(impl_from_IVectorView_HSTRING(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE strview_get_Size(IVectorView_HSTRING *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVectorView_HSTRING(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strview_IndexOf(IVectorView_HSTRING *iface, HSTRING element, UINT32 *index, BOOLEAN *value)
{
    return sys_strvec_index_of(impl_from_IVectorView_HSTRING(iface), element, index, value);
}
static HRESULT STDMETHODCALLTYPE strview_GetMany(IVectorView_HSTRING *iface, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    return sys_strvec_get_many(impl_from_IVectorView_HSTRING(iface), start, size, items, count);
}

static const IVectorView_HSTRINGVtbl strview_vtbl =
{
    strview_QueryInterface,
    strview_AddRef,
    strview_Release,
    strview_GetIids,
    strview_GetRuntimeClassName,
    strview_GetTrustLevel,
    strview_GetAt,
    strview_get_Size,
    strview_IndexOf,
    strview_GetMany,
};

/* --- IIterator<HSTRING> --- */
static HRESULT STDMETHODCALLTYPE striter_QueryInterface(IIterator_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IIterator_HSTRING))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    TRACE("sys_striter: %s not supported, returning E_NOINTERFACE\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE striter_AddRef(IIterator_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_HSTRING(iface)->ref);
}
static ULONG STDMETHODCALLTYPE striter_Release(IIterator_HSTRING *iface)
{
    struct sys_striter *iter = impl_from_IIterator_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&iter->ref);
    if (!ref)
    {
        sys_strvec_release(iter->vector);
        free(iter);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE striter_GetIids(IIterator_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IIterator_HSTRING;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE striter_GetRuntimeClassName(IIterator_HSTRING *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IIterator`1<String>", class_name);
}
static HRESULT STDMETHODCALLTYPE striter_GetTrustLevel(IIterator_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE striter_get_Current(IIterator_HSTRING *iface, HSTRING *value)
{
    struct sys_striter *iter = impl_from_IIterator_HSTRING(iface);
    return sys_strvec_get_at(iter->vector, iter->index, value);
}
static HRESULT STDMETHODCALLTYPE striter_get_HasCurrent(IIterator_HSTRING *iface, boolean *value)
{
    struct sys_striter *iter = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_POINTER;
    *value = iter->index < iter->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE striter_MoveNext(IIterator_HSTRING *iface, boolean *value)
{
    struct sys_striter *iter = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_POINTER;
    if (iter->index < iter->vector->count) iter->index++;
    *value = iter->index < iter->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE striter_GetMany(IIterator_HSTRING *iface, UINT32 size, HSTRING *items, UINT32 *count)
{
    struct sys_striter *iter = impl_from_IIterator_HSTRING(iface);
    HRESULT hr = sys_strvec_get_many(iter->vector, iter->index, size, items, count);
    if (SUCCEEDED(hr)) iter->index += *count;
    return hr;
}

static const IIterator_HSTRINGVtbl striter_vtbl =
{
    striter_QueryInterface,
    striter_AddRef,
    striter_Release,
    striter_GetIids,
    striter_GetRuntimeClassName,
    striter_GetTrustLevel,
    striter_get_Current,
    striter_get_HasCurrent,
    striter_MoveNext,
    striter_GetMany,
};

/* --- IIterable<HSTRING> --- */
static HRESULT STDMETHODCALLTYPE striterable_QueryInterface(IIterable_HSTRING *iface, REFIID iid, void **out)
{
    return sys_strvec_qi(impl_from_IIterable_HSTRING(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE striterable_AddRef(IIterable_HSTRING *iface)
{
    return sys_strvec_addref(impl_from_IIterable_HSTRING(iface));
}
static ULONG STDMETHODCALLTYPE striterable_Release(IIterable_HSTRING *iface)
{
    return sys_strvec_release(impl_from_IIterable_HSTRING(iface));
}
static HRESULT STDMETHODCALLTYPE striterable_GetIids(IIterable_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    return sys_strvec_get_iids(impl_from_IIterable_HSTRING(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE striterable_GetRuntimeClassName(IIterable_HSTRING *iface, HSTRING *class_name)
{
    return sys_strvec_class_name(impl_from_IIterable_HSTRING(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE striterable_GetTrustLevel(IIterable_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE striterable_First(IIterable_HSTRING *iface, IIterator_HSTRING **value)
{
    struct sys_strvec *vector = impl_from_IIterable_HSTRING(iface);
    struct sys_striter *iter;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_HSTRING_iface.lpVtbl = &striter_vtbl;
    iter->ref = 1;
    iter->vector = vector;
    sys_strvec_addref(vector);
    *value = &iter->IIterator_HSTRING_iface;
    return S_OK;
}

static const IIterable_HSTRINGVtbl striterable_vtbl =
{
    striterable_QueryInterface,
    striterable_AddRef,
    striterable_Release,
    striterable_GetIids,
    striterable_GetRuntimeClassName,
    striterable_GetTrustLevel,
    striterable_First,
};

HRESULT sys_string_vector_create(const WCHAR *const *items, UINT32 count, BOOL mutable, IVector_HSTRING **out)
{
    struct sys_strvec *vector;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    vector->IVector_HSTRING_iface.lpVtbl = &strvec_vtbl;
    vector->IVectorView_HSTRING_iface.lpVtbl = &strview_vtbl;
    vector->IIterable_HSTRING_iface.lpVtbl = &striterable_vtbl;
    vector->ref = 1;
    vector->mutable = mutable;
    if (count)
    {
        if (!(vector->items = calloc(count, sizeof(*vector->items))))
        {
            free(vector);
            return E_OUTOFMEMORY;
        }
        vector->capacity = count;
        for (i = 0; i < count; i++)
        {
            if (FAILED(hr = hstring_from_wide(items[i], &vector->items[i])))
            {
                sys_strvec_destroy(vector);
                return hr;
            }
            vector->count++;
        }
    }
    *out = &vector->IVector_HSTRING_iface;
    return S_OK;
}

HRESULT sys_iterable_strings(IIterable_HSTRING *iterable, HSTRING **strings, UINT32 *count)
{
    IIterator_HSTRING *iter;
    HSTRING *items = NULL;
    UINT32 n = 0, capacity = 0;
    boolean has;
    HRESULT hr;

    *strings = NULL;
    *count = 0;
    if (!iterable) return S_OK;
    if (FAILED(hr = IIterable_HSTRING_First(iterable, &iter))) return hr;
    for (hr = IIterator_HSTRING_get_HasCurrent(iter, &has); SUCCEEDED(hr) && has; hr = IIterator_HSTRING_MoveNext(iter, &has))
    {
        HSTRING str;
        if (FAILED(hr = IIterator_HSTRING_get_Current(iter, &str))) break;
        if (n == capacity)
        {
            HSTRING *grown = realloc(items, (capacity ? capacity * 2 : 8) * sizeof(*items));
            if (!grown)
            {
                WindowsDeleteString(str);
                hr = E_OUTOFMEMORY;
                break;
            }
            items = grown;
            capacity = capacity ? capacity * 2 : 8;
        }
        items[n++] = str;
    }
    IIterator_HSTRING_Release(iter);
    if (FAILED(hr))
    {
        sys_strings_free(items, n);
        return hr;
    }
    *strings = items;
    *count = n;
    return S_OK;
}

void sys_strings_free(HSTRING *strings, UINT32 count)
{
    UINT32 i;
    for (i = 0; i < count; i++) WindowsDeleteString(strings[i]);
    free(strings);
}

/* ------------------------------------------------------------------------
 * IMap<HSTRING,HSTRING> (+ view, observable, iterable of pairs)
 * ------------------------------------------------------------------------ */
struct sys_strmap_entry
{
    HSTRING key;
    HSTRING value;
};

struct sys_strmap
{
    IMap_HSTRING_HSTRING IMap_HSTRING_HSTRING_iface;
    IMapView_HSTRING_HSTRING IMapView_HSTRING_HSTRING_iface;
    IObservableMap_HSTRING_HSTRING IObservableMap_HSTRING_HSTRING_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    struct sys_strmap_entry *entries;
    UINT32 count;
    UINT32 capacity;
    struct event_list changed;
};

struct sys_strpair
{
    IKeyValuePair_HSTRING_HSTRING IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    HSTRING key;
    HSTRING value;
};

struct sys_strmap_iter
{
    IIterator_IKeyValuePair_HSTRING_HSTRING IIterator_IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    struct sys_strmap *map;
    UINT32 index;
};

struct sys_mapchanged_args
{
    IMapChangedEventArgs_HSTRING IMapChangedEventArgs_HSTRING_iface;
    LONG ref;
    CollectionChange change;
    HSTRING key;
};

static const struct iface_entry sys_strmap_ifaces[] =
{
    IFACE_ENTRY(struct sys_strmap, IMap_HSTRING_HSTRING),
    IFACE_ENTRY(struct sys_strmap, IMapView_HSTRING_HSTRING),
    IFACE_ENTRY(struct sys_strmap, IObservableMap_HSTRING_HSTRING),
    IFACE_ENTRY(struct sys_strmap, IIterable_IKeyValuePair_HSTRING_HSTRING),
};

static void sys_strmap_destroy(struct sys_strmap *map)
{
    UINT32 i;
    for (i = 0; i < map->count; i++)
    {
        WindowsDeleteString(map->entries[i].key);
        WindowsDeleteString(map->entries[i].value);
    }
    free(map->entries);
    event_list_clear(&map->changed);
    free(map);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_strmap, IMap_HSTRING_HSTRING, struct sys_strmap, sys_strmap_ifaces,
                            L"Windows.Foundation.Collections.IMap`2<String,String>", sys_strmap_destroy)
DEFINE_IINSPECTABLE(sys_strmapview, IMapView_HSTRING_HSTRING, struct sys_strmap, IMap_HSTRING_HSTRING_iface)
DEFINE_IINSPECTABLE(sys_strmapobs, IObservableMap_HSTRING_HSTRING, struct sys_strmap, IMap_HSTRING_HSTRING_iface)
DEFINE_IINSPECTABLE(sys_strmapiterable, IIterable_IKeyValuePair_HSTRING_HSTRING, struct sys_strmap, IMap_HSTRING_HSTRING_iface)

static LONG sys_strmap_find(struct sys_strmap *map, HSTRING key)
{
    UINT32 i;
    INT32 order;
    for (i = 0; i < map->count; i++)
        if (SUCCEEDED(WindowsCompareStringOrdinal(map->entries[i].key, key, &order)) && !order) return (LONG)i;
    return -1;
}

/* --- IMapChangedEventArgs<HSTRING> --- */
static inline struct sys_mapchanged_args *impl_from_IMapChangedEventArgs_HSTRING(IMapChangedEventArgs_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_mapchanged_args, IMapChangedEventArgs_HSTRING_iface);
}
static HRESULT STDMETHODCALLTYPE mapargs_QueryInterface(IMapChangedEventArgs_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IMapChangedEventArgs_HSTRING))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE mapargs_AddRef(IMapChangedEventArgs_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IMapChangedEventArgs_HSTRING(iface)->ref);
}
static ULONG STDMETHODCALLTYPE mapargs_Release(IMapChangedEventArgs_HSTRING *iface)
{
    struct sys_mapchanged_args *args = impl_from_IMapChangedEventArgs_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref)
    {
        WindowsDeleteString(args->key);
        free(args);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE mapargs_GetIids(IMapChangedEventArgs_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IMapChangedEventArgs_HSTRING;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mapargs_GetRuntimeClassName(IMapChangedEventArgs_HSTRING *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IMapChangedEventArgs`1<String>", class_name);
}
static HRESULT STDMETHODCALLTYPE mapargs_GetTrustLevel(IMapChangedEventArgs_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mapargs_get_CollectionChange(IMapChangedEventArgs_HSTRING *iface, CollectionChange *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMapChangedEventArgs_HSTRING(iface)->change;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mapargs_get_Key(IMapChangedEventArgs_HSTRING *iface, HSTRING *key)
{
    if (!key) return E_POINTER;
    return WindowsDuplicateString(impl_from_IMapChangedEventArgs_HSTRING(iface)->key, key);
}

static const IMapChangedEventArgs_HSTRINGVtbl mapargs_vtbl =
{
    mapargs_QueryInterface,
    mapargs_AddRef,
    mapargs_Release,
    mapargs_GetIids,
    mapargs_GetRuntimeClassName,
    mapargs_GetTrustLevel,
    mapargs_get_CollectionChange,
    mapargs_get_Key,
};

static void sys_strmap_notify(struct sys_strmap *map, CollectionChange change, HSTRING key)
{
    struct sys_mapchanged_args *args;
    IUnknown **handlers;
    unsigned int i, count;

    count = event_list_snapshot(&map->changed, &handlers);
    if (!count) return;
    if ((args = calloc(1, sizeof(*args))))
    {
        args->IMapChangedEventArgs_HSTRING_iface.lpVtbl = &mapargs_vtbl;
        args->ref = 1;
        args->change = change;
        WindowsDuplicateString(key, &args->key);
        for (i = 0; i < count; i++)
            IMapChangedEventHandler_HSTRING_HSTRING_Invoke((IMapChangedEventHandler_HSTRING_HSTRING *)handlers[i],
                                                          &map->IObservableMap_HSTRING_HSTRING_iface,
                                                          &args->IMapChangedEventArgs_HSTRING_iface);
        mapargs_Release(&args->IMapChangedEventArgs_HSTRING_iface);
    }
    event_list_release_snapshot(handlers, count);
}

/* --- IMap<HSTRING,HSTRING> --- */
static HRESULT STDMETHODCALLTYPE sys_strmap_Lookup(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    LONG i;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    i = sys_strmap_find(map, key);
    hr = i < 0 ? E_BOUNDS : WindowsDuplicateString(map->entries[i].value, value);
    LeaveCriticalSection(&uwpshim_cs);
    TRACE("key %s -> hr %#lx\n", debugstr_hstring(key), (unsigned long)hr);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_get_Size(IMap_HSTRING_HSTRING *iface, unsigned int *size)
{
    if (!size) return E_POINTER;
    *size = impl_from_IMap_HSTRING_HSTRING(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_HasKey(IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    if (!found) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *found = sys_strmap_find(map, key) >= 0;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_GetView(IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **view)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    if (!view) return E_POINTER;
    *view = &map->IMapView_HSTRING_HSTRING_iface;
    IMapView_HSTRING_HSTRING_AddRef(*view);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_Insert(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    HSTRING key_copy = NULL, value_copy = NULL, old = NULL;
    LONG i;
    HRESULT hr;
    BOOL was_replaced = FALSE;

    if (!replaced) return E_POINTER;
    *replaced = FALSE;
    if (FAILED(hr = WindowsDuplicateString(key, &key_copy))) return hr;
    if (FAILED(hr = WindowsDuplicateString(value, &value_copy)))
    {
        WindowsDeleteString(key_copy);
        return hr;
    }
    EnterCriticalSection(&uwpshim_cs);
    if ((i = sys_strmap_find(map, key)) >= 0)
    {
        old = map->entries[i].value;
        map->entries[i].value = value_copy;
        WindowsDeleteString(key_copy);
        was_replaced = TRUE;
    }
    else
    {
        if (map->count == map->capacity)
        {
            UINT32 capacity = map->capacity ? map->capacity * 2 : 8;
            struct sys_strmap_entry *entries = realloc(map->entries, capacity * sizeof(*entries));
            if (!entries) hr = E_OUTOFMEMORY;
            else
            {
                map->entries = entries;
                map->capacity = capacity;
            }
        }
        if (SUCCEEDED(hr))
        {
            map->entries[map->count].key = key_copy;
            map->entries[map->count].value = value_copy;
            map->count++;
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr))
    {
        WindowsDeleteString(key_copy);
        WindowsDeleteString(value_copy);
        return hr;
    }
    WindowsDeleteString(old);
    *replaced = was_replaced;
    TRACE("key %s, value %s, replaced %d\n", debugstr_hstring(key), debugstr_hstring(value), was_replaced);
    sys_strmap_notify(map, was_replaced ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, key);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_Remove(IMap_HSTRING_HSTRING *iface, HSTRING key)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    HSTRING old_key = NULL, old_value = NULL;
    LONG i;

    EnterCriticalSection(&uwpshim_cs);
    if ((i = sys_strmap_find(map, key)) >= 0)
    {
        old_key = map->entries[i].key;
        old_value = map->entries[i].value;
        memmove(&map->entries[i], &map->entries[i + 1], (map->count - i - 1) * sizeof(*map->entries));
        map->count--;
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (i < 0) return E_BOUNDS;
    sys_strmap_notify(map, CollectionChange_ItemRemoved, key);
    WindowsDeleteString(old_key);
    WindowsDeleteString(old_value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_strmap_Clear(IMap_HSTRING_HSTRING *iface)
{
    struct sys_strmap *map = impl_from_IMap_HSTRING_HSTRING(iface);
    struct sys_strmap_entry *entries;
    UINT32 i, count;

    EnterCriticalSection(&uwpshim_cs);
    entries = map->entries;
    count = map->count;
    map->entries = NULL;
    map->count = map->capacity = 0;
    LeaveCriticalSection(&uwpshim_cs);
    for (i = 0; i < count; i++)
    {
        WindowsDeleteString(entries[i].key);
        WindowsDeleteString(entries[i].value);
    }
    free(entries);
    sys_strmap_notify(map, CollectionChange_Reset, NULL);
    return S_OK;
}

static const IMap_HSTRING_HSTRINGVtbl sys_strmap_vtbl =
{
    sys_strmap_QueryInterface,
    sys_strmap_AddRef,
    sys_strmap_Release,
    sys_strmap_GetIids,
    sys_strmap_GetRuntimeClassName,
    sys_strmap_GetTrustLevel,
    sys_strmap_Lookup,
    sys_strmap_get_Size,
    sys_strmap_HasKey,
    sys_strmap_GetView,
    sys_strmap_Insert,
    sys_strmap_Remove,
    sys_strmap_Clear,
};

/* --- IMapView<HSTRING,HSTRING> --- */
static HRESULT STDMETHODCALLTYPE sys_strmapview_Lookup(IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value)
{
    return sys_strmap_Lookup(&impl_from_IMapView_HSTRING_HSTRING(iface)->IMap_HSTRING_HSTRING_iface, key, value);
}
static HRESULT STDMETHODCALLTYPE sys_strmapview_get_Size(IMapView_HSTRING_HSTRING *iface, unsigned int *size)
{
    return sys_strmap_get_Size(&impl_from_IMapView_HSTRING_HSTRING(iface)->IMap_HSTRING_HSTRING_iface, size);
}
static HRESULT STDMETHODCALLTYPE sys_strmapview_HasKey(IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found)
{
    return sys_strmap_HasKey(&impl_from_IMapView_HSTRING_HSTRING(iface)->IMap_HSTRING_HSTRING_iface, key, found);
}
static HRESULT STDMETHODCALLTYPE sys_strmapview_Split(IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first,
                                                      IMapView_HSTRING_HSTRING **second)
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK; /* not splittable */
}

static const IMapView_HSTRING_HSTRINGVtbl sys_strmapview_vtbl =
{
    sys_strmapview_QueryInterface,
    sys_strmapview_AddRef,
    sys_strmapview_Release,
    sys_strmapview_GetIids,
    sys_strmapview_GetRuntimeClassName,
    sys_strmapview_GetTrustLevel,
    sys_strmapview_Lookup,
    sys_strmapview_get_Size,
    sys_strmapview_HasKey,
    sys_strmapview_Split,
};

/* --- IObservableMap<HSTRING,HSTRING> --- */
static HRESULT STDMETHODCALLTYPE sys_strmapobs_add_MapChanged(IObservableMap_HSTRING_HSTRING *iface,
                                                              IMapChangedEventHandler_HSTRING_HSTRING *handler,
                                                              EventRegistrationToken *token)
{
    struct sys_strmap *map = impl_from_IObservableMap_HSTRING_HSTRING(iface);
    TRACE("map %p, handler %p\n", map, handler);
    return event_list_add(&map->changed, (IUnknown *)handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_strmapobs_remove_MapChanged(IObservableMap_HSTRING_HSTRING *iface, EventRegistrationToken token)
{
    struct sys_strmap *map = impl_from_IObservableMap_HSTRING_HSTRING(iface);
    return event_list_remove(&map->changed, token);
}

static const IObservableMap_HSTRING_HSTRINGVtbl sys_strmapobs_vtbl =
{
    sys_strmapobs_QueryInterface,
    sys_strmapobs_AddRef,
    sys_strmapobs_Release,
    sys_strmapobs_GetIids,
    sys_strmapobs_GetRuntimeClassName,
    sys_strmapobs_GetTrustLevel,
    sys_strmapobs_add_MapChanged,
    sys_strmapobs_remove_MapChanged,
};

/* --- IKeyValuePair<HSTRING,HSTRING> --- */
static inline struct sys_strpair *impl_from_IKeyValuePair_HSTRING_HSTRING(IKeyValuePair_HSTRING_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_strpair, IKeyValuePair_HSTRING_HSTRING_iface);
}
static HRESULT STDMETHODCALLTYPE strpair_QueryInterface(IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_HSTRING))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE strpair_AddRef(IKeyValuePair_HSTRING_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IKeyValuePair_HSTRING_HSTRING(iface)->ref);
}
static ULONG STDMETHODCALLTYPE strpair_Release(IKeyValuePair_HSTRING_HSTRING *iface)
{
    struct sys_strpair *pair = impl_from_IKeyValuePair_HSTRING_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&pair->ref);
    if (!ref)
    {
        WindowsDeleteString(pair->key);
        WindowsDeleteString(pair->value);
        free(pair);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE strpair_GetIids(IKeyValuePair_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IKeyValuePair_HSTRING_HSTRING;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strpair_GetRuntimeClassName(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IKeyValuePair`2<String,String>", class_name);
}
static HRESULT STDMETHODCALLTYPE strpair_GetTrustLevel(IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strpair_get_Key(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *key)
{
    if (!key) return E_POINTER;
    return WindowsDuplicateString(impl_from_IKeyValuePair_HSTRING_HSTRING(iface)->key, key);
}
static HRESULT STDMETHODCALLTYPE strpair_get_Value(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl_from_IKeyValuePair_HSTRING_HSTRING(iface)->value, value);
}

static const IKeyValuePair_HSTRING_HSTRINGVtbl strpair_vtbl =
{
    strpair_QueryInterface,
    strpair_AddRef,
    strpair_Release,
    strpair_GetIids,
    strpair_GetRuntimeClassName,
    strpair_GetTrustLevel,
    strpair_get_Key,
    strpair_get_Value,
};

static HRESULT sys_strmap_pair_at(struct sys_strmap *map, UINT32 index, IKeyValuePair_HSTRING_HSTRING **out)
{
    struct sys_strpair *pair;
    HRESULT hr = S_OK;

    *out = NULL;
    if (!(pair = calloc(1, sizeof(*pair)))) return E_OUTOFMEMORY;
    pair->IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &strpair_vtbl;
    pair->ref = 1;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= map->count) hr = E_BOUNDS;
    else
    {
        WindowsDuplicateString(map->entries[index].key, &pair->key);
        WindowsDuplicateString(map->entries[index].value, &pair->value);
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr))
    {
        free(pair);
        return hr;
    }
    *out = &pair->IKeyValuePair_HSTRING_HSTRING_iface;
    return S_OK;
}

/* --- IIterator<IKeyValuePair<HSTRING,HSTRING>> --- */
static inline struct sys_strmap_iter *impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(IIterator_IKeyValuePair_HSTRING_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct sys_strmap_iter, IIterator_IKeyValuePair_HSTRING_HSTRING_iface);
}
static HRESULT STDMETHODCALLTYPE strmapiter_QueryInterface(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE strmapiter_AddRef(IIterator_IKeyValuePair_HSTRING_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface)->ref);
}
static ULONG STDMETHODCALLTYPE strmapiter_Release(IIterator_IKeyValuePair_HSTRING_HSTRING *iface)
{
    struct sys_strmap_iter *iter = impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&iter->ref);
    if (!ref)
    {
        IMap_HSTRING_HSTRING_Release(&iter->map->IMap_HSTRING_HSTRING_iface);
        free(iter);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE strmapiter_GetIids(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IIterator_IKeyValuePair_HSTRING_HSTRING;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strmapiter_GetRuntimeClassName(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String,String>>", class_name);
}
static HRESULT STDMETHODCALLTYPE strmapiter_GetTrustLevel(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strmapiter_get_Current(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **value)
{
    struct sys_strmap_iter *iter = impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface);
    if (!value) return E_POINTER;
    return sys_strmap_pair_at(iter->map, iter->index, value);
}
static HRESULT STDMETHODCALLTYPE strmapiter_get_HasCurrent(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *value)
{
    struct sys_strmap_iter *iter = impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface);
    if (!value) return E_POINTER;
    *value = iter->index < iter->map->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strmapiter_MoveNext(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *value)
{
    struct sys_strmap_iter *iter = impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface);
    if (!value) return E_POINTER;
    if (iter->index < iter->map->count) iter->index++;
    *value = iter->index < iter->map->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE strmapiter_GetMany(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 size,
                                                    IKeyValuePair_HSTRING_HSTRING **items, UINT32 *count)
{
    struct sys_strmap_iter *iter = impl_from_IIterator_IKeyValuePair_HSTRING_HSTRING(iface);
    UINT32 n = 0;

    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    while (n < size && iter->index < iter->map->count)
    {
        if (FAILED(sys_strmap_pair_at(iter->map, iter->index, &items[n]))) break;
        n++;
        iter->index++;
    }
    *count = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl strmapiter_vtbl =
{
    strmapiter_QueryInterface,
    strmapiter_AddRef,
    strmapiter_Release,
    strmapiter_GetIids,
    strmapiter_GetRuntimeClassName,
    strmapiter_GetTrustLevel,
    strmapiter_get_Current,
    strmapiter_get_HasCurrent,
    strmapiter_MoveNext,
    strmapiter_GetMany,
};

/* --- IIterable<IKeyValuePair<HSTRING,HSTRING>> --- */
static HRESULT STDMETHODCALLTYPE sys_strmapiterable_First(IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                                          IIterator_IKeyValuePair_HSTRING_HSTRING **value)
{
    struct sys_strmap *map = impl_from_IIterable_IKeyValuePair_HSTRING_HSTRING(iface);
    struct sys_strmap_iter *iter;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &strmapiter_vtbl;
    iter->ref = 1;
    iter->map = map;
    IMap_HSTRING_HSTRING_AddRef(&map->IMap_HSTRING_HSTRING_iface);
    *value = &iter->IIterator_IKeyValuePair_HSTRING_HSTRING_iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl sys_strmapiterable_vtbl =
{
    sys_strmapiterable_QueryInterface,
    sys_strmapiterable_AddRef,
    sys_strmapiterable_Release,
    sys_strmapiterable_GetIids,
    sys_strmapiterable_GetRuntimeClassName,
    sys_strmapiterable_GetTrustLevel,
    sys_strmapiterable_First,
};

HRESULT sys_string_map_create(IMap_HSTRING_HSTRING **out)
{
    struct sys_strmap *map;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(map = calloc(1, sizeof(*map)))) return E_OUTOFMEMORY;
    map->IMap_HSTRING_HSTRING_iface.lpVtbl = &sys_strmap_vtbl;
    map->IMapView_HSTRING_HSTRING_iface.lpVtbl = &sys_strmapview_vtbl;
    map->IObservableMap_HSTRING_HSTRING_iface.lpVtbl = &sys_strmapobs_vtbl;
    map->IIterable_IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &sys_strmapiterable_vtbl;
    map->ref = 1;
    *out = &map->IMap_HSTRING_HSTRING_iface;
    return S_OK;
}

HRESULT sys_string_map_set(IMap_HSTRING_HSTRING *map, const WCHAR *key, const WCHAR *value)
{
    HSTRING hkey, hvalue;
    boolean replaced;
    HRESULT hr;

    if (FAILED(hr = hstring_from_wide(key, &hkey))) return hr;
    if (FAILED(hr = hstring_from_wide(value, &hvalue)))
    {
        WindowsDeleteString(hkey);
        return hr;
    }
    hr = IMap_HSTRING_HSTRING_Insert(map, hkey, hvalue, &replaced);
    WindowsDeleteString(hkey);
    WindowsDeleteString(hvalue);
    return hr;
}

/* ------------------------------------------------------------------------
 * IMapView<HSTRING,T*> (+ IIterable<IKeyValuePair<HSTRING,T*>>, iterator, pairs)
 * ------------------------------------------------------------------------ */
#define SYS_MAPVIEW_ALIASES 2
struct sys_mapview
{
    ISysMapView ISysMapView_iface;
    ISysIterable ISysIterable_iface;
    LONG ref;
    const struct sys_mapview_type *type;
    HSTRING *keys;
    IUnknown **values;
    UINT32 count;
    WCHAR **aliases;      /* SYS_MAPVIEW_ALIASES extra lookup keys per entry, or NULL */
};

struct sys_objpair
{
    ISysKeyValuePair ISysKeyValuePair_iface;
    LONG ref;
    const struct sys_mapview_type *type;
    HSTRING key;
    IUnknown *value;
};

struct sys_mapview_iter
{
    ISysIterator ISysIterator_iface;
    LONG ref;
    struct sys_mapview *map;
    UINT32 index;
};

static inline struct sys_mapview *impl_from_ISysMapView(ISysMapView *iface)
{
    return CONTAINING_RECORD(iface, struct sys_mapview, ISysMapView_iface);
}
static inline struct sys_mapview *impl_from_mapview_ISysIterable(ISysIterable *iface)
{
    return CONTAINING_RECORD(iface, struct sys_mapview, ISysIterable_iface);
}
static inline struct sys_objpair *impl_from_ISysKeyValuePair(ISysKeyValuePair *iface)
{
    return CONTAINING_RECORD(iface, struct sys_objpair, ISysKeyValuePair_iface);
}
static inline struct sys_mapview_iter *impl_from_mapview_ISysIterator(ISysIterator *iface)
{
    return CONTAINING_RECORD(iface, struct sys_mapview_iter, ISysIterator_iface);
}

static void sys_mapview_destroy(struct sys_mapview *map)
{
    if (map->aliases)
    {
        UINT32 a;
        for (a = 0; a < map->count * SYS_MAPVIEW_ALIASES; a++) free(map->aliases[a]);
        free(map->aliases);
    }
    UINT32 i;
    for (i = 0; i < map->count; i++)
    {
        WindowsDeleteString(map->keys[i]);
        if (map->values[i]) IUnknown_Release(map->values[i]);
    }
    free(map->keys);
    free(map->values);
    free(map);
}

static HRESULT sys_mapview_qi(struct sys_mapview *map, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || (map->type->view && IsEqualGUID(iid, map->type->view)))
        *out = &map->ISysMapView_iface;
    else if (map->type->iterable && IsEqualGUID(iid, map->type->iterable))
        *out = &map->ISysIterable_iface;
    else
    {
        TRACE("sys_mapview (%ls): %s not supported, returning E_NOINTERFACE\n", map->type->class_name, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG sys_mapview_addref(struct sys_mapview *map)
{
    return InterlockedIncrement(&map->ref);
}
static ULONG sys_mapview_release(struct sys_mapview *map)
{
    ULONG ref = InterlockedDecrement(&map->ref);
    if (!ref) sys_mapview_destroy(map);
    return ref;
}
static HRESULT sys_mapview_get_iids(struct sys_mapview *map, ULONG *iid_count, IID **iids)
{
    ULONG n = 0;
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (map->type->view) (*iids)[n++] = *map->type->view;
    if (map->type->iterable) (*iids)[n++] = *map->type->iterable;
    *iid_count = n;
    return S_OK;
}
static LONG sys_mapview_find(struct sys_mapview *map, HSTRING key)
{
    UINT32 i, j;
    INT32 order;
    for (i = 0; i < map->count; i++)
        if (SUCCEEDED(WindowsCompareStringOrdinal(map->keys[i], key, &order)) && !order) return (LONG)i;
    /* alias keys (sys_mapview_set_aliases): matched case-insensitively */
    if (map->aliases)
        for (i = 0; i < map->count; i++)
            for (j = 0; j < SYS_MAPVIEW_ALIASES; j++)
                if (map->aliases[i * SYS_MAPVIEW_ALIASES + j] && !_wcsicmp(map->aliases[i * SYS_MAPVIEW_ALIASES + j], hstring_wide(key)))
                    return (LONG)i;
    return -1;
}

HRESULT sys_mapview_set_aliases(ISysMapView *iface, UINT32 index, const WCHAR *alias1, const WCHAR *alias2)
{
    struct sys_mapview *map = CONTAINING_RECORD(iface, struct sys_mapview, ISysMapView_iface);
    if (index >= map->count) return E_INVALIDARG;
    if (!map->aliases && !(map->aliases = calloc(map->count * SYS_MAPVIEW_ALIASES, sizeof(*map->aliases)))) return E_OUTOFMEMORY;
    free(map->aliases[index * SYS_MAPVIEW_ALIASES]);
    free(map->aliases[index * SYS_MAPVIEW_ALIASES + 1]);
    map->aliases[index * SYS_MAPVIEW_ALIASES] = alias1 ? _wcsdup(alias1) : NULL;
    map->aliases[index * SYS_MAPVIEW_ALIASES + 1] = alias2 ? _wcsdup(alias2) : NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sys_mv_QueryInterface(ISysMapView *iface, REFIID iid, void **out)
{
    return sys_mapview_qi(impl_from_ISysMapView(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sys_mv_AddRef(ISysMapView *iface)
{
    return sys_mapview_addref(impl_from_ISysMapView(iface));
}
static ULONG STDMETHODCALLTYPE sys_mv_Release(ISysMapView *iface)
{
    return sys_mapview_release(impl_from_ISysMapView(iface));
}
static HRESULT STDMETHODCALLTYPE sys_mv_GetIids(ISysMapView *iface, ULONG *iid_count, IID **iids)
{
    return sys_mapview_get_iids(impl_from_ISysMapView(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sys_mv_GetRuntimeClassName(ISysMapView *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_ISysMapView(iface)->type->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE sys_mv_GetTrustLevel(ISysMapView *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_mv_Lookup(ISysMapView *iface, HSTRING key, IUnknown **value)
{
    struct sys_mapview *map = impl_from_ISysMapView(iface);
    LONG i;
    if (!value) return E_POINTER;
    *value = NULL;
    i = sys_mapview_find(map, key);
    TRACE("%ls: key %s -> %s\n", map->type->class_name, debugstr_hstring(key), i < 0 ? "not found (E_BOUNDS)" : "found");
    if (i < 0) return E_BOUNDS;
    *value = map->values[i];
    if (*value) IUnknown_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_mv_get_Size(ISysMapView *iface, UINT32 *size)
{
    if (!size) return E_POINTER;
    *size = impl_from_ISysMapView(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_mv_HasKey(ISysMapView *iface, HSTRING key, boolean *found)
{
    if (!found) return E_POINTER;
    *found = sys_mapview_find(impl_from_ISysMapView(iface), key) >= 0;
    TRACE("%ls: key %s -> %d\n", impl_from_ISysMapView(iface)->type->class_name, debugstr_hstring(key), *found);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_mv_Split(ISysMapView *iface, ISysMapView **first, ISysMapView **second)
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const ISysMapViewVtbl sys_mv_vtbl =
{
    sys_mv_QueryInterface,
    sys_mv_AddRef,
    sys_mv_Release,
    sys_mv_GetIids,
    sys_mv_GetRuntimeClassName,
    sys_mv_GetTrustLevel,
    sys_mv_Lookup,
    sys_mv_get_Size,
    sys_mv_HasKey,
    sys_mv_Split,
};

/* --- IKeyValuePair<HSTRING,T*> --- */
static HRESULT STDMETHODCALLTYPE objpair_QueryInterface(ISysKeyValuePair *iface, REFIID iid, void **out)
{
    struct sys_objpair *pair = impl_from_ISysKeyValuePair(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || (pair->type->pair && IsEqualGUID(iid, pair->type->pair)))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE objpair_AddRef(ISysKeyValuePair *iface)
{
    return InterlockedIncrement(&impl_from_ISysKeyValuePair(iface)->ref);
}
static ULONG STDMETHODCALLTYPE objpair_Release(ISysKeyValuePair *iface)
{
    struct sys_objpair *pair = impl_from_ISysKeyValuePair(iface);
    ULONG ref = InterlockedDecrement(&pair->ref);
    if (!ref)
    {
        WindowsDeleteString(pair->key);
        if (pair->value) IUnknown_Release(pair->value);
        free(pair);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE objpair_GetIids(ISysKeyValuePair *iface, ULONG *iid_count, IID **iids)
{
    struct sys_objpair *pair = impl_from_ISysKeyValuePair(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (pair->type->pair)
    {
        (*iids)[0] = *pair->type->pair;
        *iid_count = 1;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE objpair_GetRuntimeClassName(ISysKeyValuePair *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IKeyValuePair`2", class_name);
}
static HRESULT STDMETHODCALLTYPE objpair_GetTrustLevel(ISysKeyValuePair *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE objpair_get_Key(ISysKeyValuePair *iface, HSTRING *key)
{
    if (!key) return E_POINTER;
    return WindowsDuplicateString(impl_from_ISysKeyValuePair(iface)->key, key);
}
static HRESULT STDMETHODCALLTYPE objpair_get_Value(ISysKeyValuePair *iface, IUnknown **value)
{
    struct sys_objpair *pair = impl_from_ISysKeyValuePair(iface);
    if (!value) return E_POINTER;
    *value = pair->value;
    if (*value) IUnknown_AddRef(*value);
    return S_OK;
}

static const ISysKeyValuePairVtbl objpair_vtbl =
{
    objpair_QueryInterface,
    objpair_AddRef,
    objpair_Release,
    objpair_GetIids,
    objpair_GetRuntimeClassName,
    objpair_GetTrustLevel,
    objpair_get_Key,
    objpair_get_Value,
};

static HRESULT sys_mapview_pair_at(struct sys_mapview *map, UINT32 index, IUnknown **out)
{
    struct sys_objpair *pair;

    *out = NULL;
    if (index >= map->count) return E_BOUNDS;
    if (!(pair = calloc(1, sizeof(*pair)))) return E_OUTOFMEMORY;
    pair->ISysKeyValuePair_iface.lpVtbl = &objpair_vtbl;
    pair->ref = 1;
    pair->type = map->type;
    WindowsDuplicateString(map->keys[index], &pair->key);
    pair->value = map->values[index];
    if (pair->value) IUnknown_AddRef(pair->value);
    *out = (IUnknown *)&pair->ISysKeyValuePair_iface;
    return S_OK;
}

/* --- IIterator<IKeyValuePair<HSTRING,T*>> --- */
static HRESULT STDMETHODCALLTYPE mviter_QueryInterface(ISysIterator *iface, REFIID iid, void **out)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || (iter->map->type->iterator && IsEqualGUID(iid, iter->map->type->iterator)))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE mviter_AddRef(ISysIterator *iface)
{
    return InterlockedIncrement(&impl_from_mapview_ISysIterator(iface)->ref);
}
static ULONG STDMETHODCALLTYPE mviter_Release(ISysIterator *iface)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    ULONG ref = InterlockedDecrement(&iter->ref);
    if (!ref)
    {
        sys_mapview_release(iter->map);
        free(iter);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE mviter_GetIids(ISysIterator *iface, ULONG *iid_count, IID **iids)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    if (iter->map->type->iterator)
    {
        (*iids)[0] = *iter->map->type->iterator;
        *iid_count = 1;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mviter_GetRuntimeClassName(ISysIterator *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IIterator`1", class_name);
}
static HRESULT STDMETHODCALLTYPE mviter_GetTrustLevel(ISysIterator *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mviter_get_Current(ISysIterator *iface, IUnknown **value)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    if (!value) return E_POINTER;
    return sys_mapview_pair_at(iter->map, iter->index, value);
}
static HRESULT STDMETHODCALLTYPE mviter_get_HasCurrent(ISysIterator *iface, boolean *value)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    if (!value) return E_POINTER;
    *value = iter->index < iter->map->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mviter_MoveNext(ISysIterator *iface, boolean *value)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    if (!value) return E_POINTER;
    if (iter->index < iter->map->count) iter->index++;
    *value = iter->index < iter->map->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mviter_GetMany(ISysIterator *iface, UINT32 size, IUnknown **items, UINT32 *count)
{
    struct sys_mapview_iter *iter = impl_from_mapview_ISysIterator(iface);
    UINT32 n = 0;

    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    while (n < size && iter->index < iter->map->count)
    {
        if (FAILED(sys_mapview_pair_at(iter->map, iter->index, &items[n]))) break;
        n++;
        iter->index++;
    }
    *count = n;
    return S_OK;
}

static const ISysIteratorVtbl mviter_vtbl =
{
    mviter_QueryInterface,
    mviter_AddRef,
    mviter_Release,
    mviter_GetIids,
    mviter_GetRuntimeClassName,
    mviter_GetTrustLevel,
    mviter_get_Current,
    mviter_get_HasCurrent,
    mviter_MoveNext,
    mviter_GetMany,
};

/* --- IIterable<IKeyValuePair<HSTRING,T*>> --- */
static HRESULT STDMETHODCALLTYPE mvit_QueryInterface(ISysIterable *iface, REFIID iid, void **out)
{
    return sys_mapview_qi(impl_from_mapview_ISysIterable(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE mvit_AddRef(ISysIterable *iface)
{
    return sys_mapview_addref(impl_from_mapview_ISysIterable(iface));
}
static ULONG STDMETHODCALLTYPE mvit_Release(ISysIterable *iface)
{
    return sys_mapview_release(impl_from_mapview_ISysIterable(iface));
}
static HRESULT STDMETHODCALLTYPE mvit_GetIids(ISysIterable *iface, ULONG *iid_count, IID **iids)
{
    return sys_mapview_get_iids(impl_from_mapview_ISysIterable(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE mvit_GetRuntimeClassName(ISysIterable *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_mapview_ISysIterable(iface)->type->class_name, class_name);
}
static HRESULT STDMETHODCALLTYPE mvit_GetTrustLevel(ISysIterable *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE mvit_First(ISysIterable *iface, void **value)
{
    struct sys_mapview *map = impl_from_mapview_ISysIterable(iface);
    struct sys_mapview_iter *iter;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->ISysIterator_iface.lpVtbl = &mviter_vtbl;
    iter->ref = 1;
    iter->map = map;
    sys_mapview_addref(map);
    *value = &iter->ISysIterator_iface;
    return S_OK;
}

static const ISysIterableVtbl mvit_vtbl =
{
    mvit_QueryInterface,
    mvit_AddRef,
    mvit_Release,
    mvit_GetIids,
    mvit_GetRuntimeClassName,
    mvit_GetTrustLevel,
    mvit_First,
};

HRESULT sys_mapview_create(const struct sys_mapview_type *type, const HSTRING *keys, IUnknown **values, UINT32 count, ISysMapView **out)
{
    struct sys_mapview *map;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(map = calloc(1, sizeof(*map)))) return E_OUTOFMEMORY;
    map->ISysMapView_iface.lpVtbl = &sys_mv_vtbl;
    map->ISysIterable_iface.lpVtbl = &mvit_vtbl;
    map->ref = 1;
    map->type = type;
    if (count)
    {
        map->keys = calloc(count, sizeof(*map->keys));
        map->values = calloc(count, sizeof(*map->values));
        if (!map->keys || !map->values)
        {
            sys_mapview_destroy(map);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            WindowsDuplicateString(keys[i], &map->keys[i]);
            map->values[i] = values[i];
            if (values[i]) IUnknown_AddRef(values[i]);
            map->count++;
        }
    }
    *out = &map->ISysMapView_iface;
    return S_OK;
}

const struct sys_mapview_type sys_mapview_type_buffer =
{
    &IID_IMapView_HSTRING_IBuffer, &IID_IIterable_IKeyValuePair_HSTRING_IBuffer, &IID_IIterator_IKeyValuePair_HSTRING_IBuffer,
    &IID_IKeyValuePair_HSTRING_IBuffer,
    L"Windows.Foundation.Collections.IMapView`2<String,Windows.Storage.Streams.IBuffer>",
};

HRESULT sys_mapview_entries(IUnknown *mapview, REFIID iterable_iid, HSTRING **keys, IUnknown ***values, UINT32 *count)
{
    ISysIterable *iterable;
    ISysIterator *iter;
    HSTRING *k = NULL;
    IUnknown **v = NULL;
    UINT32 n = 0, capacity = 0;
    boolean has;
    HRESULT hr;

    *keys = NULL;
    *values = NULL;
    *count = 0;
    if (!mapview) return S_OK;
    if (FAILED(hr = IUnknown_QueryInterface(mapview, iterable_iid, (void **)&iterable))) return hr;
    hr = iterable->lpVtbl->First(iterable, (void **)&iter);
    iterable->lpVtbl->Release(iterable);
    if (FAILED(hr)) return hr;
    for (hr = iter->lpVtbl->get_HasCurrent(iter, &has); SUCCEEDED(hr) && has; hr = iter->lpVtbl->MoveNext(iter, &has))
    {
        ISysKeyValuePair *pair;
        HSTRING key = NULL;
        IUnknown *value = NULL;

        if (FAILED(hr = iter->lpVtbl->get_Current(iter, (IUnknown **)&pair))) break;
        hr = pair->lpVtbl->get_Key(pair, &key);
        if (SUCCEEDED(hr)) hr = pair->lpVtbl->get_Value(pair, &value);
        pair->lpVtbl->Release(pair);
        if (FAILED(hr))
        {
            WindowsDeleteString(key);
            break;
        }
        if (n == capacity)
        {
            UINT32 cap = capacity ? capacity * 2 : 8;
            HSTRING *gk = realloc(k, cap * sizeof(*gk));
            IUnknown **gv = gk ? realloc(v, cap * sizeof(*gv)) : NULL;
            if (gk) k = gk;
            if (!gk || !gv)
            {
                WindowsDeleteString(key);
                if (value) IUnknown_Release(value);
                hr = E_OUTOFMEMORY;
                break;
            }
            v = gv;
            capacity = cap;
        }
        k[n] = key;
        v[n] = value;
        n++;
    }
    iter->lpVtbl->Release(iter);
    if (FAILED(hr))
    {
        sys_mapview_free_entries(k, v, n);
        return hr;
    }
    *keys = k;
    *values = v;
    *count = n;
    return S_OK;
}

void sys_mapview_free_entries(HSTRING *keys, IUnknown **values, UINT32 count)
{
    UINT32 i;
    for (i = 0; i < count; i++)
    {
        WindowsDeleteString(keys[i]);
        if (values[i]) IUnknown_Release(values[i]);
    }
    free(keys);
    free(values);
}
