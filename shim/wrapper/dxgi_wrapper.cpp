/*
 * uwpdxgi - a DXGI wrapper DLL for UWP titles under Wine.
 *
 * Installed as dxgi.dll in front of the real DXGI implementation: UWPSHIM_DXGI_REAL if set,
 * else dxgi_real.dll next to it (a launcher can copy Proton's DXVK dxgi.dll there), else the
 * system's own dxgi.dll (system32): DXVK's under Proton from any launcher, Microsoft's on
 * Windows - so the same game folder works everywhere.  CreateDXGIFactory/1/2 call the real ones and hand back a
 * proxy factory (IDXGIFactory .. IDXGIFactory7) that forwards everything to the inner
 * factory except IDXGIFactory2::CreateSwapChainForCoreWindow, which DXVK (and Wine)
 * do not implement: the CoreWindow is asked for ICoreWindowInterop::get_WindowHandle and
 * the swap chain is created with the inner factory's CreateSwapChainForHwnd.
 * EnumAdapters* return proxy adapters whose GetParent returns the proxy factory, so the
 * usual "IDXGIDevice -> GetAdapter -> GetParent(IDXGIFactory2) ->
 * CreateSwapChainForCoreWindow" route of a UWP app ends up here too.
 *
 * The other exports call the real DLL's (functions, not .def forwarders to dxgi_real.dll:
 * a forwarder needs a file of that name, which a game folder on Windows hasn't got).
 *
 * Built with mingw-w64 only (dxgi1_6.h from mingw), no VC runtime dependency.
 * Logging prefix "uwpdxgi:" - errors and the swap-chain attempts always, everything else
 * when UWPSHIM_DEBUG is set in the environment.
 */

#define INITGUID            /* the IID_IDXGI* constants are defined in this object file */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00 /* SRWLOCK */
#endif
#include <windows.h>
#include <dxgi1_6.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* No libstdc++ (the cross compiler needn't have one): the DLL's own new and delete, on the
 * process heap.  Built with -fno-exceptions, so a failed allocation is a null pointer. */
void *operator new(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
void operator delete(void *p) noexcept { if (p) HeapFree(GetProcessHeap(), 0, p); }
void operator delete(void *p, size_t) noexcept { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* ------------------------------------------------------------------------
 * ICoreWindowInterop (COM, not WinRT) - the interface every
 * Windows.UI.Core.CoreWindow implements; same declaration as
 * toolchain/include/uwpshim_extra.h and the DXVK patch (dxvk/corewindow.patch),
 * repeated here so the wrapper depends on nothing but the mingw headers.
 * IID 45D64A29-A63E-4CB6-B498-5781D298CB4F (Windows SDK CoreWindow.h).
 * ------------------------------------------------------------------------ */
DEFINE_GUID(IID_ICoreWindowInterop, 0x45d64a29, 0xa63e, 0x4cb6, 0xb4,0x98, 0x57,0x81,0xd2,0x98,0xcb,0x4f);

MIDL_INTERFACE("45d64a29-a63e-4cb6-b498-5781d298cb4f")
ICoreWindowInterop : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE get_WindowHandle(HWND *hwnd) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MessageHandled(BOOLEAN value) = 0;
};
#ifdef __CRT_UUID_DECL
__CRT_UUID_DECL(ICoreWindowInterop, 0x45d64a29, 0xa63e, 0x4cb6, 0xb4,0x98, 0x57,0x81,0xd2,0x98,0xcb,0x4f)
#endif

/* ------------------------------------------------------------------------
 * Logging
 * ------------------------------------------------------------------------ */
static bool g_trace;                 /* UWPSHIM_DEBUG set */
static HMODULE g_self;

static void uwpdxgi_log(const char *level, const char *fmt, ...)
{
    char buffer[1024];
    va_list args;
    int len = snprintf(buffer, sizeof(buffer), "uwpdxgi:%s: ", level);
    if (len < 0 || len >= (int)sizeof(buffer)) return;
    va_start(args, fmt);
    vsnprintf(buffer + len, sizeof(buffer) - len, fmt, args);
    va_end(args);
    fputs(buffer, stderr);
    fputc('\n', stderr);
    fflush(stderr);
    /* and to the game's log file (uwpshim.log), kept by its vcruntime140_app.dll */
    static void (*log_file)(const char *, UINT32);
    static LONG looked;
    if (!InterlockedCompareExchange(&looked, 1, 0))
    {
        HMODULE early = GetModuleHandleW(L"vcruntime140_app.dll");
        if (early) log_file = (void (*)(const char *, UINT32))(void *)GetProcAddress(early, "uwpshim_log_write");
    }
    if (log_file) log_file(buffer, (UINT32)strlen(buffer));
}

#define ERR(...)   uwpdxgi_log("err", __VA_ARGS__)
#define INFO(...)  uwpdxgi_log("info", __VA_ARGS__)
#define TRACE(...) do { if (g_trace) uwpdxgi_log("trace", __VA_ARGS__); } while (0)

static const char *debugstr_guid(REFGUID g)
{
    /* a few rotating buffers so two GUIDs can appear in one log line */
    static char buffers[8][40];
    static LONG next;
    char *buf = buffers[InterlockedIncrement(&next) & 7];
    snprintf(buf, 40, "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
             (unsigned long)g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2],
             g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    return buf;
}

/* ------------------------------------------------------------------------
 * The real DXGI DLL
 * ------------------------------------------------------------------------ */
typedef HRESULT (WINAPI *PFN_CreateDXGIFactory)(REFIID riid, void **factory);
typedef HRESULT (WINAPI *PFN_CreateDXGIFactory2)(UINT flags, REFIID riid, void **factory);

static SRWLOCK g_lock = SRWLOCK_INIT;      /* protects g_real* and the proxy tables */
static HMODULE g_real;
static bool g_real_failed;
static PFN_CreateDXGIFactory  g_real_CreateDXGIFactory;
static PFN_CreateDXGIFactory  g_real_CreateDXGIFactory1;
static PFN_CreateDXGIFactory2 g_real_CreateDXGIFactory2;

static HMODULE try_load(const WCHAR *path, const char *how)
{
    HMODULE h = LoadLibraryW(path);
    if (!h)
    {
        TRACE("LoadLibraryW(%ls) [%s] failed, error %lu", path, how, GetLastError());
        return NULL;
    }
    if (h == g_self)
    {
        ERR("%s resolves to this wrapper itself (%ls); refusing to recurse", how, path);
        FreeLibrary(h);
        return NULL;
    }
    WCHAR full[MAX_PATH];
    if (!GetModuleFileNameW(h, full, MAX_PATH)) full[0] = 0;
    INFO("real DXGI loaded from %ls (%s)", full, how);
    return h;
}

/* Called with g_lock held. */
static bool load_real_locked(void)
{
    if (g_real) return true;
    if (g_real_failed) return false;

    WCHAR path[MAX_PATH];
    HMODULE h = NULL;

    /* 1. explicit override */
    DWORD n = GetEnvironmentVariableW(L"UWPSHIM_DXGI_REAL", path, MAX_PATH);
    if (n && n < MAX_PATH)
    {
        h = try_load(path, "UWPSHIM_DXGI_REAL");
        if (!h) ERR("UWPSHIM_DXGI_REAL=%ls could not be loaded (error %lu)", path, GetLastError());
    }
    /* 2. dxgi_real.dll next to this DLL */
    DWORD len = h ? 0 : GetModuleFileNameW(g_self, path, MAX_PATH);
    if (!h && len && len < MAX_PATH)
    {
        WCHAR *slash = wcsrchr(path, L'\\');
        if (slash && (size_t)(slash + 1 - path) + wcslen(L"dxgi_real.dll") < MAX_PATH)
        {
            wcscpy(slash + 1, L"dxgi_real.dll");
            if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
                h = try_load(path, "next to the wrapper");
        }
    }
    /* 3. the system's own, by its full path (a module of the same name - this one - is loaded
     *    already, so it can only be asked for that way): DXVK's under Proton, Microsoft's on
     *    Windows */
    if (!h)
    {
        UINT n = GetSystemDirectoryW(path, MAX_PATH - 12);
        if (n && n < MAX_PATH - 12)
        {
            wcscpy(path + n, L"\\dxgi.dll");
            if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
                h = try_load(path, "the system's own");
        }
    }
    /* 4. dxgi_real.dll wherever the loader finds it */
    if (!h) h = try_load(L"dxgi_real.dll", "LoadLibraryW(\"dxgi_real.dll\")");

    if (!h)
    {
        ERR("the real DXGI DLL was not found: set UWPSHIM_DXGI_REAL=<path>, or put dxgi_real.dll next to dxgi.dll");
        g_real_failed = true;
        return false;
    }
    g_real_CreateDXGIFactory  = (PFN_CreateDXGIFactory)(void *)GetProcAddress(h, "CreateDXGIFactory");
    g_real_CreateDXGIFactory1 = (PFN_CreateDXGIFactory)(void *)GetProcAddress(h, "CreateDXGIFactory1");
    g_real_CreateDXGIFactory2 = (PFN_CreateDXGIFactory2)(void *)GetProcAddress(h, "CreateDXGIFactory2");
    if (!g_real_CreateDXGIFactory && !g_real_CreateDXGIFactory1 && !g_real_CreateDXGIFactory2)
    {
        ERR("the real DXGI DLL exports none of CreateDXGIFactory/1/2");
        FreeLibrary(h);
        g_real_failed = true;
        return false;
    }
    TRACE("real exports: CreateDXGIFactory=%p CreateDXGIFactory1=%p CreateDXGIFactory2=%p",
          (void *)g_real_CreateDXGIFactory, (void *)g_real_CreateDXGIFactory1, (void *)g_real_CreateDXGIFactory2);
    g_real = h;
    return true;
}

static bool load_real(void)
{
    AcquireSRWLockExclusive(&g_lock);
    bool ok = load_real_locked();
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

/* ------------------------------------------------------------------------
 * IID classification
 * ------------------------------------------------------------------------ */
/* Returns the IDXGIFactoryN level (0 = IDXGIFactory) an IID asks for, 0 for IUnknown and
 * IDXGIObject (every proxy answers those), -1 for anything else. */
static int factory_iid_level(REFIID riid)
{
    if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, IID_IDXGIObject)) return 0;
    if (IsEqualGUID(riid, IID_IDXGIFactory))  return 0;
    if (IsEqualGUID(riid, IID_IDXGIFactory1)) return 1;
    if (IsEqualGUID(riid, IID_IDXGIFactory2)) return 2;
    if (IsEqualGUID(riid, IID_IDXGIFactory3)) return 3;
    if (IsEqualGUID(riid, IID_IDXGIFactory4)) return 4;
    if (IsEqualGUID(riid, IID_IDXGIFactory5)) return 5;
    if (IsEqualGUID(riid, IID_IDXGIFactory6)) return 6;
    if (IsEqualGUID(riid, IID_IDXGIFactory7)) return 7;
    return -1;
}

static int adapter_iid_level(REFIID riid)
{
    if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, IID_IDXGIObject)) return 0;
    if (IsEqualGUID(riid, IID_IDXGIAdapter))  return 0;
    if (IsEqualGUID(riid, IID_IDXGIAdapter1)) return 1;
    if (IsEqualGUID(riid, IID_IDXGIAdapter2)) return 2;
    if (IsEqualGUID(riid, IID_IDXGIAdapter3)) return 3;
    if (IsEqualGUID(riid, IID_IDXGIAdapter4)) return 4;
    return -1;
}

static const IID *const factory_iids[] = {
    &IID_IDXGIFactory, &IID_IDXGIFactory1, &IID_IDXGIFactory2, &IID_IDXGIFactory3,
    &IID_IDXGIFactory4, &IID_IDXGIFactory5, &IID_IDXGIFactory6, &IID_IDXGIFactory7 };
static const IID *const adapter_iids[] = {
    &IID_IDXGIAdapter, &IID_IDXGIAdapter1, &IID_IDXGIAdapter2, &IID_IDXGIAdapter3, &IID_IDXGIAdapter4 };

/* Probe the highest interface version an inner object supports.  Returns the level and one
 * AddRef'd pointer for that version in *out (-1 / NULL if not even the base interface). */
static int probe_level(IUnknown *inner, const IID *const *iids, int count, void **out)
{
    *out = NULL;
    for (int i = count - 1; i >= 0; i--)
    {
        if (SUCCEEDED(inner->QueryInterface(*iids[i], out)) && *out) return i;
        *out = NULL;
    }
    return -1;
}

static void hook_inner_factory(IDXGIFactory2 *inner);   /* vtable hook, see below */

static IUnknown *identity_of(IUnknown *obj)
{
    IUnknown *id = NULL;
    if (FAILED(obj->QueryInterface(IID_IUnknown, (void **)&id)) || !id) return obj;
    id->Release();             /* only the pointer value is needed as a key */
    return id;
}

/* ------------------------------------------------------------------------
 * Proxy factory
 * ------------------------------------------------------------------------ */
class ProxyAdapter;

class ProxyFactory final : public IDXGIFactory7
{
public:
    /* The inner pointer comes from QueryInterface for the highest IDXGIFactoryN the inner
     * supports; it is used through IDXGIFactory7* because the vtables are prefixes of each
     * other (single-inheritance COM), and every level-N method checks m_level first. */
    ProxyFactory(IDXGIFactory7 *inner, int level, IUnknown *identity)
        : m_ref(1), m_inner(inner), m_identity(identity), m_level(level), m_next(NULL) {}

    static ProxyFactory *wrap(IUnknown *inner);       /* AddRef'd proxy or NULL */
    static HRESULT wrap_result(REFIID riid, void *inner, void **out, const char *where);

    IUnknown *identity() const { return m_identity; }
    int level() const { return m_level; }

    /* IUnknown */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&m_ref); }
    ULONG   STDMETHODCALLTYPE Release() override;

    /* IDXGIObject */
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID guid, UINT size, const void *data) override
    { return m_inner->SetPrivateData(guid, size, data); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID guid, const IUnknown *obj) override
    { return m_inner->SetPrivateDataInterface(guid, obj); }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID guid, UINT *size, void *data) override
    { return m_inner->GetPrivateData(guid, size, data); }
    HRESULT STDMETHODCALLTYPE GetParent(REFIID riid, void **parent) override
    { return m_inner->GetParent(riid, parent); }

    /* IDXGIFactory */
    HRESULT STDMETHODCALLTYPE EnumAdapters(UINT idx, IDXGIAdapter **adapter) override;
    HRESULT STDMETHODCALLTYPE MakeWindowAssociation(HWND window, UINT flags) override
    { return m_inner->MakeWindowAssociation(window, flags); }
    HRESULT STDMETHODCALLTYPE GetWindowAssociation(HWND *window) override
    { return m_inner->GetWindowAssociation(window); }
    HRESULT STDMETHODCALLTYPE CreateSwapChain(IUnknown *device, DXGI_SWAP_CHAIN_DESC *desc, IDXGISwapChain **sc) override
    { return m_inner->CreateSwapChain(device, desc, sc); }
    HRESULT STDMETHODCALLTYPE CreateSoftwareAdapter(HMODULE swrast, IDXGIAdapter **adapter) override;

    /* IDXGIFactory1 */
    HRESULT STDMETHODCALLTYPE EnumAdapters1(UINT idx, IDXGIAdapter1 **adapter) override;
    WINBOOL STDMETHODCALLTYPE IsCurrent() override
    { return m_level >= 1 ? m_inner->IsCurrent() : TRUE; }

    /* IDXGIFactory2 */
    WINBOOL STDMETHODCALLTYPE IsWindowedStereoEnabled() override
    { return m_level >= 2 ? m_inner->IsWindowedStereoEnabled() : FALSE; }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForHwnd(IUnknown *device, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1 *desc,
            const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *fsdesc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->CreateSwapChainForHwnd(device, hwnd, desc, fsdesc, restrict_out, sc); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForCoreWindow(IUnknown *device, IUnknown *window,
            const DXGI_SWAP_CHAIN_DESC1 *desc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc) override;
    HRESULT STDMETHODCALLTYPE GetSharedResourceAdapterLuid(HANDLE resource, LUID *luid) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->GetSharedResourceAdapterLuid(resource, luid); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusWindow(HWND hwnd, UINT msg, DWORD *cookie) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->RegisterStereoStatusWindow(hwnd, msg, cookie); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusEvent(HANDLE event, DWORD *cookie) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->RegisterStereoStatusEvent(event, cookie); }
    void    STDMETHODCALLTYPE UnregisterStereoStatus(DWORD cookie) override
    { if (m_level >= 2) m_inner->UnregisterStereoStatus(cookie); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusWindow(HWND hwnd, UINT msg, DWORD *cookie) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->RegisterOcclusionStatusWindow(hwnd, msg, cookie); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusEvent(HANDLE event, DWORD *cookie) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->RegisterOcclusionStatusEvent(event, cookie); }
    void    STDMETHODCALLTYPE UnregisterOcclusionStatus(DWORD cookie) override
    { if (m_level >= 2) m_inner->UnregisterOcclusionStatus(cookie); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForComposition(IUnknown *device, const DXGI_SWAP_CHAIN_DESC1 *desc,
            IDXGIOutput *restrict_out, IDXGISwapChain1 **sc) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->CreateSwapChainForComposition(device, desc, restrict_out, sc); }

    /* IDXGIFactory3 */
    UINT STDMETHODCALLTYPE GetCreationFlags() override
    { return m_level >= 3 ? m_inner->GetCreationFlags() : 0; }

    /* IDXGIFactory4 */
    HRESULT STDMETHODCALLTYPE EnumAdapterByLuid(LUID luid, REFIID riid, void **adapter) override;
    HRESULT STDMETHODCALLTYPE EnumWarpAdapter(REFIID riid, void **adapter) override;

    /* IDXGIFactory5 */
    HRESULT STDMETHODCALLTYPE CheckFeatureSupport(DXGI_FEATURE feature, void *data, UINT size) override
    { if (m_level < 5) return E_NOINTERFACE; return m_inner->CheckFeatureSupport(feature, data, size); }

    /* IDXGIFactory6 */
    HRESULT STDMETHODCALLTYPE EnumAdapterByGpuPreference(UINT idx, DXGI_GPU_PREFERENCE pref, REFIID riid, void **adapter) override;

    /* IDXGIFactory7 */
    HRESULT STDMETHODCALLTYPE RegisterAdaptersChangedEvent(HANDLE event, DWORD *cookie) override
    { if (m_level < 7) return E_NOINTERFACE; return m_inner->RegisterAdaptersChangedEvent(event, cookie); }
    HRESULT STDMETHODCALLTYPE UnregisterAdaptersChangedEvent(DWORD cookie) override
    { if (m_level < 7) return E_NOINTERFACE; return m_inner->UnregisterAdaptersChangedEvent(cookie); }

private:
    ~ProxyFactory() { m_inner->Release(); }
    HRESULT wrap_adapter_result(REFIID riid, HRESULT hr, void **adapter, const char *where);

    LONG m_ref;
    IDXGIFactory7 *m_inner;     /* one reference on the inner factory */
    IUnknown *m_identity;       /* the inner's IUnknown pointer, table key (not referenced) */
    int m_level;                /* highest IDXGIFactoryN the inner supports */
    ProxyFactory *m_next;       /* table link */

    static ProxyFactory *s_list;
};

ProxyFactory *ProxyFactory::s_list;

/* ------------------------------------------------------------------------
 * Proxy adapter
 * ------------------------------------------------------------------------ */
class ProxyAdapter final : public IDXGIAdapter4
{
public:
    ProxyAdapter(IDXGIAdapter4 *inner, int level, IUnknown *identity, ProxyFactory *parent)
        : m_ref(1), m_inner(inner), m_identity(identity), m_level(level), m_parent(parent), m_next(NULL)
    { m_parent->AddRef(); }

    static ProxyAdapter *wrap(IUnknown *inner, ProxyFactory *parent);   /* AddRef'd proxy or NULL */

    /* IUnknown */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&m_ref); }
    ULONG   STDMETHODCALLTYPE Release() override;

    /* IDXGIObject */
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID guid, UINT size, const void *data) override
    { return m_inner->SetPrivateData(guid, size, data); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID guid, const IUnknown *obj) override
    { return m_inner->SetPrivateDataInterface(guid, obj); }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID guid, UINT *size, void *data) override
    { return m_inner->GetPrivateData(guid, size, data); }
    HRESULT STDMETHODCALLTYPE GetParent(REFIID riid, void **parent) override;

    /* IDXGIAdapter */
    HRESULT STDMETHODCALLTYPE EnumOutputs(UINT idx, IDXGIOutput **output) override
    { return m_inner->EnumOutputs(idx, output); }           /* outputs are not proxied */
    HRESULT STDMETHODCALLTYPE GetDesc(DXGI_ADAPTER_DESC *desc) override
    { return m_inner->GetDesc(desc); }
    HRESULT STDMETHODCALLTYPE CheckInterfaceSupport(REFGUID guid, LARGE_INTEGER *umd) override
    { return m_inner->CheckInterfaceSupport(guid, umd); }

    /* IDXGIAdapter1 */
    HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_ADAPTER_DESC1 *desc) override
    { if (m_level < 1) return E_NOINTERFACE; return m_inner->GetDesc1(desc); }

    /* IDXGIAdapter2 */
    HRESULT STDMETHODCALLTYPE GetDesc2(DXGI_ADAPTER_DESC2 *desc) override
    { if (m_level < 2) return E_NOINTERFACE; return m_inner->GetDesc2(desc); }

    /* IDXGIAdapter3 */
    HRESULT STDMETHODCALLTYPE RegisterHardwareContentProtectionTeardownStatusEvent(HANDLE event, DWORD *cookie) override
    { if (m_level < 3) return E_NOINTERFACE; return m_inner->RegisterHardwareContentProtectionTeardownStatusEvent(event, cookie); }
    void    STDMETHODCALLTYPE UnregisterHardwareContentProtectionTeardownStatus(DWORD cookie) override
    { if (m_level >= 3) m_inner->UnregisterHardwareContentProtectionTeardownStatus(cookie); }
    HRESULT STDMETHODCALLTYPE QueryVideoMemoryInfo(UINT node, DXGI_MEMORY_SEGMENT_GROUP group, DXGI_QUERY_VIDEO_MEMORY_INFO *info) override
    { if (m_level < 3) return E_NOINTERFACE; return m_inner->QueryVideoMemoryInfo(node, group, info); }
    HRESULT STDMETHODCALLTYPE SetVideoMemoryReservation(UINT node, DXGI_MEMORY_SEGMENT_GROUP group, UINT64 reservation) override
    { if (m_level < 3) return E_NOINTERFACE; return m_inner->SetVideoMemoryReservation(node, group, reservation); }
    HRESULT STDMETHODCALLTYPE RegisterVideoMemoryBudgetChangeNotificationEvent(HANDLE event, DWORD *cookie) override
    { if (m_level < 3) return E_NOINTERFACE; return m_inner->RegisterVideoMemoryBudgetChangeNotificationEvent(event, cookie); }
    void    STDMETHODCALLTYPE UnregisterVideoMemoryBudgetChangeNotification(DWORD cookie) override
    { if (m_level >= 3) m_inner->UnregisterVideoMemoryBudgetChangeNotification(cookie); }

    /* IDXGIAdapter4 */
    HRESULT STDMETHODCALLTYPE GetDesc3(DXGI_ADAPTER_DESC3 *desc) override
    { if (m_level < 4) return E_NOINTERFACE; return m_inner->GetDesc3(desc); }

private:
    ~ProxyAdapter() { m_inner->Release(); m_parent->Release(); }

    LONG m_ref;
    IDXGIAdapter4 *m_inner;     /* one reference on the inner adapter */
    IUnknown *m_identity;
    int m_level;                /* highest IDXGIAdapterN the inner supports */
    ProxyFactory *m_parent;     /* the proxy factory GetParent returns (referenced) */
    ProxyAdapter *m_next;

    static ProxyAdapter *s_list;
};

ProxyAdapter *ProxyAdapter::s_list;

/* ------------------------------------------------------------------------
 * Proxy tables: the same inner object always maps to the same proxy while that proxy is
 * alive.  Lookups AddRef under g_lock and the final Release unlinks under g_lock, so a
 * proxy cannot be found and destroyed at the same time.
 * ------------------------------------------------------------------------ */
ProxyFactory *ProxyFactory::wrap(IUnknown *inner)
{
    IUnknown *identity = identity_of(inner);

    AcquireSRWLockExclusive(&g_lock);
    for (ProxyFactory *p = s_list; p; p = p->m_next)
    {
        if (p->m_identity == identity)
        {
            InterlockedIncrement(&p->m_ref);
            ReleaseSRWLockExclusive(&g_lock);
            TRACE("factory %p -> existing proxy %p", (void *)identity, (void *)p);
            return p;
        }
    }
    void *ptr = NULL;
    int level = probe_level(inner, factory_iids, 8, &ptr);
    if (level < 0)
    {
        ReleaseSRWLockExclusive(&g_lock);
        ERR("object %p does not implement IDXGIFactory", (void *)identity);
        return NULL;
    }
    ProxyFactory *p = new ProxyFactory((IDXGIFactory7 *)ptr, level, identity);
    p->m_next = s_list;
    s_list = p;
    if (level >= 2) hook_inner_factory((IDXGIFactory2 *)ptr);
    ReleaseSRWLockExclusive(&g_lock);
    TRACE("factory %p (IDXGIFactory%d) -> new proxy %p", (void *)identity, level, (void *)p);
    return p;
}

ULONG STDMETHODCALLTYPE ProxyFactory::Release()
{
    AcquireSRWLockExclusive(&g_lock);
    LONG ref = InterlockedDecrement(&m_ref);
    if (ref == 0)
    {
        for (ProxyFactory **pp = &s_list; *pp; pp = &(*pp)->m_next)
            if (*pp == this) { *pp = m_next; break; }
    }
    ReleaseSRWLockExclusive(&g_lock);
    if (ref == 0)
    {
        TRACE("proxy factory %p destroyed", (void *)this);
        delete this;
    }
    return (ULONG)ref;
}

ProxyAdapter *ProxyAdapter::wrap(IUnknown *inner, ProxyFactory *parent)
{
    IUnknown *identity = identity_of(inner);

    AcquireSRWLockExclusive(&g_lock);
    for (ProxyAdapter *p = s_list; p; p = p->m_next)
    {
        if (p->m_identity == identity)
        {
            InterlockedIncrement(&p->m_ref);
            ReleaseSRWLockExclusive(&g_lock);
            if (p->m_parent != parent)
                TRACE("adapter %p -> existing proxy %p keeps its parent %p (asked through %p)",
                      (void *)identity, (void *)p, (void *)p->m_parent, (void *)parent);
            else
                TRACE("adapter %p -> existing proxy %p", (void *)identity, (void *)p);
            return p;
        }
    }
    void *ptr = NULL;
    int level = probe_level(inner, adapter_iids, 5, &ptr);
    if (level < 0)
    {
        ReleaseSRWLockExclusive(&g_lock);
        ERR("object %p does not implement IDXGIAdapter", (void *)identity);
        return NULL;
    }
    ProxyAdapter *p = new ProxyAdapter((IDXGIAdapter4 *)ptr, level, identity, parent);
    p->m_next = s_list;
    s_list = p;
    ReleaseSRWLockExclusive(&g_lock);
    TRACE("adapter %p (IDXGIAdapter%d) -> new proxy %p, parent proxy %p", (void *)identity, level, (void *)p, (void *)parent);
    return p;
}

ULONG STDMETHODCALLTYPE ProxyAdapter::Release()
{
    AcquireSRWLockExclusive(&g_lock);
    LONG ref = InterlockedDecrement(&m_ref);
    if (ref == 0)
    {
        for (ProxyAdapter **pp = &s_list; *pp; pp = &(*pp)->m_next)
            if (*pp == this) { *pp = m_next; break; }
    }
    ReleaseSRWLockExclusive(&g_lock);
    if (ref == 0)
    {
        TRACE("proxy adapter %p destroyed", (void *)this);
        delete this;
    }
    return (ULONG)ref;
}

/* ------------------------------------------------------------------------
 * Proxy factory methods
 * ------------------------------------------------------------------------ */
HRESULT STDMETHODCALLTYPE ProxyFactory::QueryInterface(REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    int level = factory_iid_level(riid);
    if (level >= 0)
    {
        if (level > m_level)
        {
            TRACE("factory proxy %p: IDXGIFactory%d not supported by the inner factory (IDXGIFactory%d)",
                  (void *)this, level, m_level);
            *ppv = NULL;
            return E_NOINTERFACE;
        }
        *ppv = static_cast<IDXGIFactory7 *>(this);     /* same pointer for every level */
        AddRef();
        return S_OK;
    }
    /* IDXGIVkInteropFactory (vkd3d-proton), IWineDXGIFactory, IDXGIFactoryMedia, ...:
     * hand out the inner object's own pointer. */
    HRESULT hr = m_inner->QueryInterface(riid, ppv);
    TRACE("factory proxy %p: QueryInterface(%s) forwarded to inner -> hr=0x%08lx %p",
          (void *)this, debugstr_guid(riid), (unsigned long)hr, ppv ? *ppv : NULL);
    return hr;
}

/* Turn the (AddRef'd) inner adapter a forwarded Enum* call produced into a proxy. */
HRESULT ProxyFactory::wrap_adapter_result(REFIID riid, HRESULT hr, void **adapter, const char *where)
{
    if (FAILED(hr) || !adapter || !*adapter) return hr;
    if (adapter_iid_level(riid) < 0)
    {
        TRACE("%s: non-adapter IID %s requested, returning the inner object", where, debugstr_guid(riid));
        return hr;
    }
    IUnknown *inner = (IUnknown *)*adapter;
    ProxyAdapter *proxy = ProxyAdapter::wrap(inner, this);
    inner->Release();
    *adapter = NULL;
    if (!proxy) return E_FAIL;
    hr = proxy->QueryInterface(riid, adapter);
    proxy->Release();
    return hr;
}

HRESULT STDMETHODCALLTYPE ProxyFactory::EnumAdapters(UINT idx, IDXGIAdapter **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    HRESULT hr = m_inner->EnumAdapters(idx, adapter);
    TRACE("EnumAdapters(%u) -> hr=0x%08lx", idx, (unsigned long)hr);
    return wrap_adapter_result(IID_IDXGIAdapter, hr, (void **)adapter, "EnumAdapters");
}

HRESULT STDMETHODCALLTYPE ProxyFactory::CreateSoftwareAdapter(HMODULE swrast, IDXGIAdapter **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    HRESULT hr = m_inner->CreateSoftwareAdapter(swrast, adapter);
    TRACE("CreateSoftwareAdapter -> hr=0x%08lx", (unsigned long)hr);
    return wrap_adapter_result(IID_IDXGIAdapter, hr, (void **)adapter, "CreateSoftwareAdapter");
}

HRESULT STDMETHODCALLTYPE ProxyFactory::EnumAdapters1(UINT idx, IDXGIAdapter1 **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    if (m_level < 1) return E_NOINTERFACE;
    HRESULT hr = m_inner->EnumAdapters1(idx, adapter);
    TRACE("EnumAdapters1(%u) -> hr=0x%08lx", idx, (unsigned long)hr);
    return wrap_adapter_result(IID_IDXGIAdapter1, hr, (void **)adapter, "EnumAdapters1");
}

HRESULT STDMETHODCALLTYPE ProxyFactory::EnumAdapterByLuid(LUID luid, REFIID riid, void **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    if (m_level < 4) return E_NOINTERFACE;
    HRESULT hr = m_inner->EnumAdapterByLuid(luid, riid, adapter);
    TRACE("EnumAdapterByLuid(%08lx:%08lx, %s) -> hr=0x%08lx", (unsigned long)luid.HighPart,
          (unsigned long)luid.LowPart, debugstr_guid(riid), (unsigned long)hr);
    return wrap_adapter_result(riid, hr, adapter, "EnumAdapterByLuid");
}

HRESULT STDMETHODCALLTYPE ProxyFactory::EnumWarpAdapter(REFIID riid, void **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    if (m_level < 4) return E_NOINTERFACE;
    HRESULT hr = m_inner->EnumWarpAdapter(riid, adapter);
    TRACE("EnumWarpAdapter(%s) -> hr=0x%08lx", debugstr_guid(riid), (unsigned long)hr);
    return wrap_adapter_result(riid, hr, adapter, "EnumWarpAdapter");
}

HRESULT STDMETHODCALLTYPE ProxyFactory::EnumAdapterByGpuPreference(UINT idx, DXGI_GPU_PREFERENCE pref, REFIID riid, void **adapter)
{
    if (!adapter) return DXGI_ERROR_INVALID_CALL;
    if (m_level < 6) return E_NOINTERFACE;
    HRESULT hr = m_inner->EnumAdapterByGpuPreference(idx, pref, riid, adapter);
    TRACE("EnumAdapterByGpuPreference(%u, %d, %s) -> hr=0x%08lx", idx, (int)pref, debugstr_guid(riid), (unsigned long)hr);
    return wrap_adapter_result(riid, hr, adapter, "EnumAdapterByGpuPreference");
}

static void log_swapchain_attempt(const char *what, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1 *d)
{
    INFO("CreateSwapChainForCoreWindow: %s CreateSwapChainForHwnd(hwnd=%p) %ux%u format=%u stereo=%d "
         "samples=%u/%u usage=0x%x buffers=%u scaling=%d swapeffect=%d alphamode=%d flags=0x%x",
         what, (void *)hwnd, d->Width, d->Height, (unsigned)d->Format, (int)d->Stereo,
         d->SampleDesc.Count, d->SampleDesc.Quality, (unsigned)d->BufferUsage, d->BufferCount,
         (int)d->Scaling, (int)d->SwapEffect, (int)d->AlphaMode, (unsigned)d->Flags);
}

/* CoreWindow -> HWND through ICoreWindowInterop.  S_OK with *hwnd set; E_NOINTERFACE when the
 * object is not a CoreWindow (logged at trace level only: the caller decides whether that is an
 * error); otherwise the failure of get_WindowHandle (E_FAIL for a NULL handle), logged. */
static HRESULT corewindow_hwnd(IUnknown *window, HWND *hwnd)
{
    *hwnd = NULL;
    ICoreWindowInterop *interop = NULL;
    HRESULT hr = window->QueryInterface(IID_ICoreWindowInterop, (void **)&interop);
    if (FAILED(hr) || !interop)
    {
        TRACE("CreateSwapChainForCoreWindow: window %p does not implement ICoreWindowInterop (hr=0x%08lx)",
              (void *)window, (unsigned long)hr);
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }
    hr = interop->get_WindowHandle(hwnd);
    interop->Release();
    if (FAILED(hr) || !*hwnd)
    {
        ERR("CreateSwapChainForCoreWindow: ICoreWindowInterop::get_WindowHandle failed (hr=0x%08lx, hwnd=%p)",
            (unsigned long)hr, (void *)*hwnd);
        *hwnd = NULL;
        return FAILED(hr) ? hr : E_FAIL;
    }
    return S_OK;
}

/* The CoreWindow swap chain itself, shared by the proxy factory (target = the inner factory)
 * and the vtable hook (target = the real factory the call arrived on): size from the client
 * rect when 0x0, CreateSwapChainForHwnd, one retry with AlphaMode UNSPECIFIED / Scaling STRETCH
 * on DXGI_ERROR_INVALID_CALL.  Both attempts are logged. */
static HRESULT swapchain_for_corewindow(IDXGIFactory2 *target, const char *via, IUnknown *device, HWND hwnd,
        const DXGI_SWAP_CHAIN_DESC1 *pdesc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc)
{
    DXGI_SWAP_CHAIN_DESC1 desc = *pdesc;
    if (!desc.Width || !desc.Height)
    {
        RECT rc;
        if (GetClientRect(hwnd, &rc))
        {
            if (!desc.Width)  desc.Width  = (UINT)(rc.right - rc.left);
            if (!desc.Height) desc.Height = (UINT)(rc.bottom - rc.top);
            TRACE("CreateSwapChainForCoreWindow: size taken from the client rect: %ux%u", desc.Width, desc.Height);
        }
        else
            ERR("CreateSwapChainForCoreWindow: GetClientRect(%p) failed, error %lu", (void *)hwnd, GetLastError());
    }

    TRACE("CreateSwapChainForCoreWindow via %s on factory %p", via, (void *)target);
    log_swapchain_attempt("attempt 1:", hwnd, &desc);
    HRESULT hr = target->CreateSwapChainForHwnd(device, hwnd, &desc, NULL, restrict_out, sc);
    INFO("CreateSwapChainForCoreWindow: attempt 1 -> hr=0x%08lx swapchain=%p", (unsigned long)hr, sc ? (void *)*sc : NULL);
    if (hr == DXGI_ERROR_INVALID_CALL)
    {
        desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
        desc.Scaling   = DXGI_SCALING_STRETCH;
        log_swapchain_attempt("attempt 2 (AlphaMode UNSPECIFIED, Scaling STRETCH):", hwnd, &desc);
        hr = target->CreateSwapChainForHwnd(device, hwnd, &desc, NULL, restrict_out, sc);
        INFO("CreateSwapChainForCoreWindow: attempt 2 -> hr=0x%08lx swapchain=%p", (unsigned long)hr, sc ? (void *)*sc : NULL);
    }
    if (FAILED(hr))
        ERR("CreateSwapChainForCoreWindow: failed, hr=0x%08lx", (unsigned long)hr);
    return hr;
}

HRESULT STDMETHODCALLTYPE ProxyFactory::CreateSwapChainForCoreWindow(IUnknown *device, IUnknown *window,
        const DXGI_SWAP_CHAIN_DESC1 *pdesc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc)
{
    if (sc) *sc = NULL;
    if (m_level < 2)
    {
        ERR("CreateSwapChainForCoreWindow: the inner factory does not implement IDXGIFactory2");
        return E_NOINTERFACE;
    }
    if (!device || !window || !pdesc || !sc)
    {
        ERR("CreateSwapChainForCoreWindow: invalid argument (device=%p window=%p desc=%p ppSwapChain=%p)",
            (void *)device, (void *)window, (const void *)pdesc, (void *)sc);
        return DXGI_ERROR_INVALID_CALL;
    }
    HWND hwnd = NULL;
    HRESULT hr = corewindow_hwnd(window, &hwnd);
    if (FAILED(hr))
    {
        ERR("CreateSwapChainForCoreWindow: window %p is not a CoreWindow with an HWND (hr=0x%08lx)",
            (void *)window, (unsigned long)hr);
        return DXGI_ERROR_INVALID_CALL;
    }
    return swapchain_for_corewindow(m_inner, "the proxy factory", device, hwnd, pdesc, restrict_out, sc);
}

/* ------------------------------------------------------------------------
 * Vtable hook on the real factory
 *
 * The proxies cover every factory handed out by CreateDXGIFactory*, but a D3D runtime can
 * hand the application a path to the REAL factory that never touches a proxy: Wine's d3d11
 * (wined3d) keeps the inner adapter it reached through the forwarded IWineDXGIAdapter query,
 * so "IDXGIDevice::GetAdapter -> IDXGIAdapter::GetParent(IDXGIFactory2)" yields Wine's own
 * factory and CreateSwapChainForCoreWindow on it returned E_NOTIMPL.  To cover that route
 * too, the IDXGIFactory2::CreateSwapChainForCoreWindow slot of the inner factory's vtable is
 * redirected to hooked_CreateSwapChainForCoreWindow the first time a factory with that vtable
 * is wrapped (one vtable per DXGI implementation; the table has room for a few).  The hook
 * does the same ICoreWindowInterop translation and calls the real CreateSwapChainForHwnd of
 * the factory the call arrived on; an object that is not a CoreWindow is passed to the real
 * CreateSwapChainForCoreWindow.  UWPSHIM_DXGI_NOHOOK=1 disables the hook.
 * ------------------------------------------------------------------------ */
typedef HRESULT (STDMETHODCALLTYPE *PFN_CreateSwapChainForCoreWindow)(IDXGIFactory2 *self, IUnknown *device,
        IUnknown *window, const DXGI_SWAP_CHAIN_DESC1 *desc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc);

struct VtableHook
{
    void **vtbl;                                    /* the hooked vtable */
    PFN_CreateSwapChainForCoreWindow original;      /* what the slot held before */
};
static VtableHook g_hooks[8];
static LONG g_hook_count;          /* entries are appended (under g_lock) and never removed */
static bool g_nohook;              /* UWPSHIM_DXGI_NOHOOK set */

static PFN_CreateSwapChainForCoreWindow hook_original(IDXGIFactory2 *self)
{
    void **vtbl = *(void ***)self;
    LONG count = g_hook_count;
    for (LONG i = 0; i < count; i++)
        if (g_hooks[i].vtbl == vtbl) return g_hooks[i].original;
    return NULL;
}

static HRESULT STDMETHODCALLTYPE hooked_CreateSwapChainForCoreWindow(IDXGIFactory2 *self, IUnknown *device,
        IUnknown *window, const DXGI_SWAP_CHAIN_DESC1 *pdesc, IDXGIOutput *restrict_out, IDXGISwapChain1 **sc)
{
    PFN_CreateSwapChainForCoreWindow original = hook_original(self);
    TRACE("CreateSwapChainForCoreWindow on the real factory %p reached through the vtable hook (original %p)",
          (void *)self, (void *)original);
    if (sc) *sc = NULL;
    HWND hwnd = NULL;
    HRESULT hr = (device && window && pdesc && sc) ? corewindow_hwnd(window, &hwnd) : DXGI_ERROR_INVALID_CALL;
    if (FAILED(hr))
    {
        if (!original)
        {
            ERR("vtable hook: window %p is not a CoreWindow with an HWND (hr=0x%08lx) and the original slot is unknown",
                (void *)window, (unsigned long)hr);
            return DXGI_ERROR_INVALID_CALL;
        }
        TRACE("vtable hook: window %p is not a CoreWindow with an HWND (hr=0x%08lx), calling the real CreateSwapChainForCoreWindow",
              (void *)window, (unsigned long)hr);
        return original(self, device, window, pdesc, restrict_out, sc);
    }
    return swapchain_for_corewindow(self, "the vtable hook", device, hwnd, pdesc, restrict_out, sc);
}

/* Index of IDXGIFactory2::CreateSwapChainForCoreWindow in the vtable, taken from the compiler's
 * own view of the mingw header (GCC encodes a pointer to a virtual member function as
 * 1 + the byte offset of its vtable slot) and checked against the expected value 16
 * (3 IUnknown + 4 IDXGIObject + 5 IDXGIFactory + 2 IDXGIFactory1 + IsWindowedStereoEnabled +
 * CreateSwapChainForHwnd).  -1 if the two disagree. */
static int corewindow_slot(void)
{
    typedef HRESULT (STDMETHODCALLTYPE IDXGIFactory2::*Method)(IUnknown *, IUnknown *, const DXGI_SWAP_CHAIN_DESC1 *,
                                                              IDXGIOutput *, IDXGISwapChain1 **);
    union { Method pmf; struct { UINT_PTR ptr; INT_PTR adj; } raw; } u;
    memset(&u, 0, sizeof(u));
    u.pmf = &IDXGIFactory2::CreateSwapChainForCoreWindow;
    const int expected = 16;
    if (!(u.raw.ptr & 1) || u.raw.adj != 0)
    {
        ERR("cannot determine the CreateSwapChainForCoreWindow vtable slot (member pointer %p/%p)",
            (void *)u.raw.ptr, (void *)u.raw.adj);
        return -1;
    }
    int slot = (int)((u.raw.ptr - 1) / sizeof(void *));
    if (slot != expected)
    {
        ERR("CreateSwapChainForCoreWindow vtable slot is %d, expected %d; not hooking", slot, expected);
        return -1;
    }
    return slot;
}

/* Called with g_lock held, for an inner factory that implements IDXGIFactory2. */
static void hook_inner_factory(IDXGIFactory2 *inner)
{
    if (g_nohook) return;
    void **vtbl = *(void ***)inner;
    for (LONG i = 0; i < g_hook_count; i++)
        if (g_hooks[i].vtbl == vtbl) return;
    if (g_hook_count >= (LONG)(sizeof(g_hooks) / sizeof(g_hooks[0])))
    {
        ERR("vtable hook table full, not hooking vtable %p", (void *)vtbl);
        return;
    }
    int slot = corewindow_slot();
    if (slot < 0) return;
    void **entry = &vtbl[slot];
    if (*entry == (void *)hooked_CreateSwapChainForCoreWindow) return;
    DWORD old_protect = 0;
    if (!VirtualProtect(entry, sizeof(void *), PAGE_READWRITE, &old_protect))
    {
        ERR("VirtualProtect(%p) failed, error %lu; CreateSwapChainForCoreWindow on the real factory stays unhooked",
            (void *)entry, GetLastError());
        return;
    }
    g_hooks[g_hook_count].vtbl = vtbl;
    g_hooks[g_hook_count].original = (PFN_CreateSwapChainForCoreWindow)*entry;
    *entry = (void *)hooked_CreateSwapChainForCoreWindow;
    InterlockedIncrement(&g_hook_count);
    DWORD dummy;
    VirtualProtect(entry, sizeof(void *), old_protect, &dummy);
    INFO("hooked IDXGIFactory2::CreateSwapChainForCoreWindow (vtable %p slot %d, was %p) of the real factory %p",
         (void *)vtbl, slot, (void *)g_hooks[g_hook_count - 1].original, (void *)inner);
}

/* ------------------------------------------------------------------------
 * Proxy adapter methods
 * ------------------------------------------------------------------------ */
HRESULT STDMETHODCALLTYPE ProxyAdapter::QueryInterface(REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    int level = adapter_iid_level(riid);
    if (level >= 0)
    {
        if (level > m_level)
        {
            TRACE("adapter proxy %p: IDXGIAdapter%d not supported by the inner adapter (IDXGIAdapter%d)",
                  (void *)this, level, m_level);
            *ppv = NULL;
            return E_NOINTERFACE;
        }
        *ppv = static_cast<IDXGIAdapter4 *>(this);
        AddRef();
        return S_OK;
    }
    /* IDXGIDXVKAdapter (DXVK's d3d11), IDXGIVkInteropAdapter (vkd3d-proton), IWineDXGIAdapter ... */
    HRESULT hr = m_inner->QueryInterface(riid, ppv);
    TRACE("adapter proxy %p: QueryInterface(%s) forwarded to inner -> hr=0x%08lx %p",
          (void *)this, debugstr_guid(riid), (unsigned long)hr, ppv ? *ppv : NULL);
    return hr;
}

HRESULT STDMETHODCALLTYPE ProxyAdapter::GetParent(REFIID riid, void **parent)
{
    if (!parent) return E_POINTER;
    if (factory_iid_level(riid) >= 0)
    {
        HRESULT hr = m_parent->QueryInterface(riid, parent);
        TRACE("adapter proxy %p: GetParent(%s) -> proxy factory %p hr=0x%08lx", (void *)this,
              debugstr_guid(riid), (void *)m_parent, (unsigned long)hr);
        return hr;
    }
    HRESULT hr = m_inner->GetParent(riid, parent);
    TRACE("adapter proxy %p: GetParent(%s) forwarded to inner -> hr=0x%08lx", (void *)this,
          debugstr_guid(riid), (unsigned long)hr);
    return hr;
}

/* ------------------------------------------------------------------------
 * Exports
 * ------------------------------------------------------------------------ */
HRESULT ProxyFactory::wrap_result(REFIID riid, void *inner, void **out, const char *where)
{
    if (factory_iid_level(riid) < 0)
    {
        TRACE("%s: non-factory IID %s requested, returning the inner object %p", where, debugstr_guid(riid), inner);
        *out = inner;
        return S_OK;
    }
    ProxyFactory *proxy = ProxyFactory::wrap((IUnknown *)inner);
    ((IUnknown *)inner)->Release();
    if (!proxy) return E_FAIL;
    int level = proxy->level();
    HRESULT hr = proxy->QueryInterface(riid, out);
    proxy->Release();                 /* *out keeps the proxy alive on success */
    TRACE("%s(%s) -> proxy factory %p (inner IDXGIFactory%d) hr=0x%08lx", where, debugstr_guid(riid),
          (void *)proxy, level, (unsigned long)hr);
    return hr;
}

extern "C" HRESULT WINAPI CreateDXGIFactory(REFIID riid, void **factory)
{
    if (!factory) return DXGI_ERROR_INVALID_CALL;
    *factory = NULL;
    if (!load_real()) return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    void *inner = NULL;
    HRESULT hr;
    if (g_real_CreateDXGIFactory) hr = g_real_CreateDXGIFactory(riid, &inner);
    else                          hr = g_real_CreateDXGIFactory1(riid, &inner);
    if (FAILED(hr) || !inner)
    {
        ERR("CreateDXGIFactory(%s): real call failed, hr=0x%08lx", debugstr_guid(riid), (unsigned long)hr);
        return FAILED(hr) ? hr : E_FAIL;
    }
    return ProxyFactory::wrap_result(riid, inner, factory, "CreateDXGIFactory");
}

extern "C" HRESULT WINAPI CreateDXGIFactory1(REFIID riid, void **factory)
{
    if (!factory) return DXGI_ERROR_INVALID_CALL;
    *factory = NULL;
    if (!load_real()) return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    void *inner = NULL;
    HRESULT hr;
    if (g_real_CreateDXGIFactory1) hr = g_real_CreateDXGIFactory1(riid, &inner);
    else                           hr = g_real_CreateDXGIFactory(riid, &inner);
    if (FAILED(hr) || !inner)
    {
        ERR("CreateDXGIFactory1(%s): real call failed, hr=0x%08lx", debugstr_guid(riid), (unsigned long)hr);
        return FAILED(hr) ? hr : E_FAIL;
    }
    return ProxyFactory::wrap_result(riid, inner, factory, "CreateDXGIFactory1");
}

extern "C" HRESULT WINAPI CreateDXGIFactory2(UINT flags, REFIID riid, void **factory)
{
    if (!factory) return DXGI_ERROR_INVALID_CALL;
    *factory = NULL;
    if (!load_real()) return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    void *inner = NULL;
    HRESULT hr;
    if (g_real_CreateDXGIFactory2)
        hr = g_real_CreateDXGIFactory2(flags, riid, &inner);
    else
    {
        TRACE("CreateDXGIFactory2: the real DLL has no CreateDXGIFactory2, using CreateDXGIFactory1 (flags 0x%x dropped)", flags);
        hr = g_real_CreateDXGIFactory1 ? g_real_CreateDXGIFactory1(riid, &inner) : g_real_CreateDXGIFactory(riid, &inner);
    }
    if (FAILED(hr) || !inner)
    {
        ERR("CreateDXGIFactory2(0x%x, %s): real call failed, hr=0x%08lx", flags, debugstr_guid(riid), (unsigned long)hr);
        return FAILED(hr) ? hr : E_FAIL;
    }
    return ProxyFactory::wrap_result(riid, inner, factory, "CreateDXGIFactory2");
}

/* ------------------------------------------------------------------------
 * The other exports: the real DLL's, called (by name, once it's loaded)
 * ------------------------------------------------------------------------ */
static FARPROC real_proc(const char *name)
{
    if (!load_real()) return NULL;
    FARPROC fn = GetProcAddress(g_real, name);
    if (!fn) TRACE("the real DXGI DLL has no %s", name);
    return fn;
}

extern "C" HRESULT WINAPI DXGIGetDebugInterface1(UINT flags, REFIID riid, void **debug)
{
    typedef HRESULT (WINAPI *fn_t)(UINT, REFIID, void **);
    fn_t fn = (fn_t)(void *)real_proc("DXGIGetDebugInterface1");
    if (!fn)
    {
        if (debug) *debug = NULL;
        return E_NOINTERFACE;
    }
    return fn(flags, riid, debug);
}

extern "C" HRESULT WINAPI DXGIDeclareAdapterRemovalSupport(void)
{
    typedef HRESULT (WINAPI *fn_t)(void);
    fn_t fn = (fn_t)(void *)real_proc("DXGIDeclareAdapterRemovalSupport");
    return fn ? fn() : S_OK;
}

/* Wine's own dxgi.dll's, which Wine's own d3d11.dll imports from dxgi.dll (only when Wine's
 * DXGI is the real one) */
extern "C" HRESULT WINAPI DXGID3D10CreateDevice(HMODULE d3d10core, IDXGIFactory *factory, IDXGIAdapter *adapter,
                                                UINT flags, const void *levels, UINT count, void **device)
{
    typedef HRESULT (WINAPI *fn_t)(HMODULE, IDXGIFactory *, IDXGIAdapter *, UINT, const void *, UINT, void **);
    fn_t fn = (fn_t)(void *)real_proc("DXGID3D10CreateDevice");
    if (!fn)
    {
        if (device) *device = NULL;
        return E_NOTIMPL;
    }
    return fn(d3d10core, factory, adapter, flags, levels, count, device);
}

extern "C" HRESULT WINAPI DXGID3D10RegisterLayers(const void *layers, UINT count)
{
    typedef HRESULT (WINAPI *fn_t)(const void *, UINT);
    fn_t fn = (fn_t)(void *)real_proc("DXGID3D10RegisterLayers");
    return fn ? fn(layers, count) : E_NOTIMPL;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = instance;
        DisableThreadLibraryCalls(instance);
        g_trace = GetEnvironmentVariableW(L"UWPSHIM_DEBUG", NULL, 0) != 0;
        g_nohook = GetEnvironmentVariableW(L"UWPSHIM_DXGI_NOHOOK", NULL, 0) != 0;
        TRACE("dxgi.dll wrapper (uwpdxgi) loaded, instance %p%s", (void *)instance,
              g_nohook ? " (UWPSHIM_DXGI_NOHOOK: real-factory vtable hook disabled)" : "");
    }
    return TRUE;
}
