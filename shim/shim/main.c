/* uwpshim - DLL entry points, activation factory dispatch and shared helpers. */

#define INITGUID
#include "uwpshim_private.h"

HINSTANCE uwpshim_instance;
DWORD uwpshim_tls_window = TLS_OUT_OF_INDEXES;
BOOL uwpshim_debug;
CRITICAL_SECTION uwpshim_cs;

/* ------------------------------------------------------------------------
 * Logging
 * ------------------------------------------------------------------------ */
/* the log file beside the game (uwpshim.log), which the game's vcruntime140_app.dll - the
 * package-identity proxy, loaded before anything else - keeps for the whole game */
typedef void (*log_write_fn)(const char *line, UINT32 len);
static log_write_fn log_file_write;
static INIT_ONCE log_file_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK log_file_find(INIT_ONCE *once, void *param, void **context)
{
    HMODULE early = GetModuleHandleW(L"vcruntime140_app.dll");
    if (early) log_file_write = (log_write_fn)(void *)GetProcAddress(early, "uwpshim_log_write");
    return TRUE;
}

void uwpshim_log(const char *level, const char *fmt, ...)
{
    char buffer[1024];
    va_list args;
    int len;

    len = snprintf(buffer, sizeof(buffer), "uwpshim:%s:", level);
    va_start(args, fmt);
    vsnprintf(buffer + len, sizeof(buffer) - len, fmt, args);
    va_end(args);
    fputs(buffer, stderr);
    fflush(stderr);
    InitOnceExecuteOnce(&log_file_once, log_file_find, NULL, NULL);
    if (log_file_write)
    {
        size_t n = strlen(buffer);
        log_file_write(buffer, (UINT32)(n < sizeof(buffer) ? n : sizeof(buffer) - 1));
    }
    /* (a game is a GUI program: under Wine its stderr can go nowhere; this shows in the game's
     * log with WINEDEBUG=+debugstr) */
    OutputDebugStringA(buffer);
}

const char *debugstr_guid(const GUID *guid)
{
    static char buffers[16][40];
    static LONG index;
    char *buf = buffers[InterlockedIncrement(&index) & 15];

    if (!guid) return "(null)";
    snprintf(buf, 40, "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
             (unsigned long)guid->Data1, guid->Data2, guid->Data3, guid->Data4[0], guid->Data4[1],
             guid->Data4[2], guid->Data4[3], guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7]);
    return buf;
}

const char *debugstr_hstring(HSTRING str)
{
    static char buffers[8][256];
    static LONG index;
    char *buf = buffers[InterlockedIncrement(&index) & 7];
    const WCHAR *wide = WindowsGetStringRawBuffer(str, NULL);

    if (!wide) return "(null)";
    snprintf(buf, 256, "\"%ls\"", wide);
    return buf;
}

/* ------------------------------------------------------------------------
 * QueryInterface / GetIids helpers
 * ------------------------------------------------------------------------ */
HRESULT uwpshim_qi(void *impl, const struct iface_entry *table, size_t count, REFIID iid, void **out, const char *what)
{
    size_t i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
    {
        IUnknown *unk = (IUnknown *)((char *)impl + table[0].offset);
        IUnknown_AddRef(unk);
        *out = unk;
        return S_OK;
    }

    for (i = 0; i < count; i++)
    {
        if (IsEqualGUID(iid, table[i].iid))
        {
            IUnknown *unk = (IUnknown *)((char *)impl + table[i].offset);
            IUnknown_AddRef(unk);
            *out = unk;
            return S_OK;
        }
    }

    TRACE("%s: %s not supported, returning E_NOINTERFACE\n", what, debugstr_guid(iid));
    return E_NOINTERFACE;
}

HRESULT uwpshim_get_iids(const struct iface_entry *table, size_t count, ULONG *iid_count, IID **iids)
{
    size_t i;

    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    for (i = 0; i < count; i++) (*iids)[i] = *table[i].iid;
    *iid_count = (ULONG)count;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Event handler tables
 * ------------------------------------------------------------------------ */
static LONG64 next_token;

HRESULT event_list_add(struct event_list *list, IUnknown *handler, EventRegistrationToken *token)
{
    struct event_entry *entry;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    EnterCriticalSection(&uwpshim_cs);
    if (list->count == list->capacity)
    {
        unsigned int capacity = list->capacity ? list->capacity * 2 : 4;
        struct event_entry *entries = realloc(list->entries, capacity * sizeof(*entries));
        if (!entries)
        {
            LeaveCriticalSection(&uwpshim_cs);
            return E_OUTOFMEMORY;
        }
        list->entries = entries;
        list->capacity = capacity;
    }
    entry = &list->entries[list->count++];
    entry->token.value = InterlockedIncrement64(&next_token);
    entry->handler = handler;
    IUnknown_AddRef(handler);
    *token = entry->token;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

HRESULT event_list_remove(struct event_list *list, EventRegistrationToken token)
{
    IUnknown *handler = NULL;
    unsigned int i;

    EnterCriticalSection(&uwpshim_cs);
    for (i = 0; i < list->count; i++)
    {
        if (list->entries[i].token.value == token.value)
        {
            handler = list->entries[i].handler;
            memmove(&list->entries[i], &list->entries[i + 1], (list->count - i - 1) * sizeof(*list->entries));
            list->count--;
            break;
        }
    }
    LeaveCriticalSection(&uwpshim_cs);

    if (handler) IUnknown_Release(handler);
    return S_OK;
}

void event_list_clear(struct event_list *list)
{
    struct event_entry *entries;
    unsigned int i, count;

    EnterCriticalSection(&uwpshim_cs);
    entries = list->entries;
    count = list->count;
    list->entries = NULL;
    list->count = list->capacity = 0;
    LeaveCriticalSection(&uwpshim_cs);

    for (i = 0; i < count; i++) IUnknown_Release(entries[i].handler);
    free(entries);
}

unsigned int event_list_snapshot(struct event_list *list, IUnknown ***handlers)
{
    unsigned int i, count;

    *handlers = NULL;
    EnterCriticalSection(&uwpshim_cs);
    count = list->count;
    if (count)
    {
        *handlers = malloc(count * sizeof(**handlers));
        if (!*handlers) count = 0;
        for (i = 0; i < count; i++)
        {
            (*handlers)[i] = list->entries[i].handler;
            IUnknown_AddRef((*handlers)[i]);
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    return count;
}

void event_list_release_snapshot(IUnknown **handlers, unsigned int count)
{
    unsigned int i;
    for (i = 0; i < count; i++) IUnknown_Release(handlers[i]);
    free(handlers);
}

/* ------------------------------------------------------------------------
 * DLL entry points
 * ------------------------------------------------------------------------ */
void uwpshim_invites_start(void);   /* net_invites.c */
void uwpshim_context_fix_start(void);   /* com_context.c */
void uwpshim_relayport_start(void);     /* net_relayport.c */
void uwpshim_keystore_start(void);      /* net_keystore.c */
void uwpshim_hw2diag_start(void);       /* game_hw2diag.c */
void uwpshim_d3d12diag_start(void);     /* game_d3d12diag.c */

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        uwpshim_instance = instance;
        DisableThreadLibraryCalls(instance);
        InitializeCriticalSection(&uwpshim_cs);
        uwpshim_tls_window = TlsAlloc();
        uwpshim_debug = GetEnvironmentVariableW(L"UWPSHIM_DEBUG", NULL, 0) != 0;
        TRACE("uwpshim.dll loaded, instance %p\n", instance);
        uwpshim_invites_start();   /* (net_invites.c: the game's invite window, invites from your server) */
        uwpshim_context_fix_start();   /* (com_context.c: Wine's stub ContextCallback, which ends C++/CX tasks) */
        uwpshim_relayport_start();     /* (net_relayport.c: a second copy of the game on this computer gets its own relay port) */
        uwpshim_keystore_start();      /* (net_keystore.c: Halo Wars 2's relay key flaw, mended) */
        uwpshim_hw2diag_start();       /* (game_hw2diag.c: Halo Wars 2: why a match won't start, logged) */
        uwpshim_d3d12diag_start();     /* (game_d3d12diag.c: the game's DirectX 12 device request, logged) */
        break;
    case DLL_PROCESS_DETACH:
        if (reserved) break;
        if (uwpshim_tls_window != TLS_OUT_OF_INDEXES) TlsFree(uwpshim_tls_window);
        DeleteCriticalSection(&uwpshim_cs);
        break;
    }
    return TRUE;
}

static const struct
{
    const WCHAR *name;
    IActivationFactory **factory;
}
class_table[] =
{
    { L"Windows.ApplicationModel.Core.CoreApplication", &coreapp_factory },
    { L"Windows.UI.Core.CoreWindow", &corewindow_factory },
    { L"Windows.UI.Core.CoreCursor", &corecursor_factory },
    { L"Windows.Graphics.Display.DisplayInformation", &display_factory },
    { L"Windows.UI.ViewManagement.ApplicationView", &appview_factory },
};

HRESULT uwpshim_storage_get_factory(const WCHAR *classname, IActivationFactory **out);
HRESULT uwpshim_foundation_get_factory(const WCHAR *classname, IActivationFactory **out);
HRESULT uwpshim_system_get_factory(const WCHAR *classname, IActivationFactory **out);

/* NAME's factory if it's one of uwpshim's classes, else CLASS_E_CLASSNOTAVAILABLE (quietly) */
HRESULT uwpshim_own_factory(const WCHAR *name, IActivationFactory **factory)
{
    size_t i;

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!name) return E_INVALIDARG;
    for (i = 0; i < ARRAY_SIZE(class_table); i++)
    {
        if (!wcscmp(name, class_table[i].name))
        {
            *factory = *class_table[i].factory;
            IActivationFactory_AddRef(*factory);
            return S_OK;
        }
    }
    {
        HRESULT hr = uwpshim_storage_get_factory(name, factory);
        if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
        hr = uwpshim_foundation_get_factory(name, factory);
        if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
        return uwpshim_system_get_factory(name, factory);
    }
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;
    size_t i;

    if (!factory) return E_POINTER;
    *factory = NULL;
    name = WindowsGetStringRawBuffer(classid, NULL);
    if (!name) return E_INVALIDARG;

    TRACE("activation request for class %ls\n", name);
    /* (reached only through a registry entry - a launcher's - when something asked Windows / Wine
     * directly: the game's own requests come through com_activation.c) */
    {
        static LONG said;
        if (InterlockedIncrement(&said) <= 3)
            uwpshim_log("activation", "%ls came through the registry, not through the game's own imports\n", name);
    }

    for (i = 0; i < ARRAY_SIZE(class_table); i++)
    {
        if (!wcscmp(name, class_table[i].name))
        {
            *factory = *class_table[i].factory;
            IActivationFactory_AddRef(*factory);
            return S_OK;
        }
    }

    {
        HRESULT hr = uwpshim_storage_get_factory(name, factory);
        if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
        hr = uwpshim_foundation_get_factory(name, factory);
        if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
        hr = uwpshim_system_get_factory(name, factory);
        if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
    }

    uwpshim_log("fixme", "DllGetActivationFactory: class %ls not provided by uwpshim\n", name);
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* system_apiinfo.c (ApiInformation.IsTypePresent): is this runtime class provided by the shim?
 * Only runtime classes are known; interfaces, enums, structs and delegates answer FALSE. */
BOOL uwpshim_class_is_known(const WCHAR *name)
{
    IActivationFactory *factory = NULL;
    size_t i;

    if (!name) return FALSE;
    for (i = 0; i < ARRAY_SIZE(class_table); i++)
        if (!wcscmp(name, class_table[i].name)) return TRUE;
    if (uwpshim_storage_get_factory(name, &factory) == S_OK
        || uwpshim_foundation_get_factory(name, &factory) == S_OK
        || uwpshim_system_get_factory(name, &factory) == S_OK)
    {
        IActivationFactory_Release(factory);
        return TRUE;
    }
    return FALSE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}
