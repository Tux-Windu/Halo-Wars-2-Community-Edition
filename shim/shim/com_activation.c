/* uwpshim - the game's requests for classes, answered without a registry.
 *
 * The game's vcruntime140_app.dll (the package-identity proxy, early/activation.c) catches its
 * calls to RoGetActivationFactory, RoActivateInstance, CoCreateInstance(Ex/FromApp) and
 * CoGetClassObject and hands each one here, with the real function. Each is answered as
 * registry entries for the game's package would have Wine answer it:
 *
 *   1. uwpshim's own classes (classes.txt) and its COM class (FreeThreadedXMLHTTP60): here
 *   2. the game's own WinRT classes - the InProcessServer DLLs of its AppxManifest.xml
 *      (Halo Wars 2: Microsoft.Xbox.ChatAudio.dll, Microsoft.Xbox.GameChat.dll) - from those
 *      DLLs, beside the game, which Windows would only find for an installed package
 *   3. anything else: the real function - Windows' or Wine's own classes, as before
 *
 * So the same files work in any game folder: on Windows, and under Proton from any launcher,
 * with no registry entries needed.
 */

#include "system_private.h"

typedef HRESULT (WINAPI *factory_fn)(HSTRING cls, REFIID iid, void **out);
typedef HRESULT (WINAPI *activate_fn)(HSTRING cls, IInspectable **out);
typedef HRESULT (WINAPI *create_fn)(REFCLSID clsid, IUnknown *outer, DWORD ctx, REFIID iid, void **out);
typedef HRESULT (WINAPI *create_ex_fn)(REFCLSID clsid, IUnknown *outer, DWORD ctx, void *server, DWORD n, MULTI_QI *results);
typedef HRESULT (WINAPI *class_fn)(REFCLSID clsid, DWORD ctx, COSERVERINFO *server, REFIID iid, void **out);

HRESULT uwpshim_own_factory(const WCHAR *name, IActivationFactory **factory);   /* main.c */

/* ------------------------------------------------------------------------
 * the game's own classes (AppxManifest.xml: <InProcessServer><Path>..</Path>
 * <ActivatableClass ActivatableClassId=".."/>..</InProcessServer>)
 * ------------------------------------------------------------------------ */
struct package_class
{
    WCHAR *name;
    WCHAR *dll;              /* full path */
};

static struct package_class *package_classes;
static size_t package_class_count;
static INIT_ONCE package_once = INIT_ONCE_STATIC_INIT;

static WCHAR *utf8_span(const char *s, size_t n)
{
    int len = MultiByteToWideChar(CP_UTF8, 0, s, (int)n, NULL, 0);
    WCHAR *out;
    if (len <= 0 || !(out = malloc((len + 1) * sizeof(WCHAR)))) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, (int)n, out, len);
    out[len] = 0;
    return out;
}

/* the manifest's folder, and the manifest (UWPSHIM_MANIFEST, else beside the game) */
static BOOL manifest_path(WCHAR *path, size_t cap, WCHAR *dir, size_t dir_cap)
{
    WCHAR *slash;
    DWORD n = GetEnvironmentVariableW(L"UWPSHIM_MANIFEST", path, (DWORD)cap);
    if (!n || n >= cap) swprintf(path, cap, L"%ls\\AppxManifest.xml", sys_exe_directory());
    lstrcpynW(dir, path, (int)dir_cap);
    if (!(slash = wcsrchr(dir, '\\'))) return FALSE;
    *slash = 0;
    return TRUE;
}

static void package_add(const WCHAR *dir, const char *dll, size_t dll_len, const char *cls, size_t cls_len)
{
    struct package_class *grown;
    WCHAR *rel = utf8_span(dll, dll_len), *name = utf8_span(cls, cls_len), *full;
    size_t len;

    if (!rel || !name) goto fail;
    len = wcslen(dir) + 1 + wcslen(rel) + 1;
    if (!(full = malloc(len * sizeof(WCHAR)))) goto fail;
    swprintf(full, len, L"%ls\\%ls", dir, rel);
    for (WCHAR *p = full; *p; p++) if (*p == '/') *p = '\\';
    if (!(grown = realloc(package_classes, (package_class_count + 1) * sizeof(*grown)))) { free(full); goto fail; }
    package_classes = grown;
    package_classes[package_class_count].name = name;
    package_classes[package_class_count].dll = full;
    package_class_count++;
    free(rel);
    return;
fail:
    free(rel);
    free(name);
}

static BOOL CALLBACK package_load(INIT_ONCE *once, void *param, void **context)
{
    WCHAR path[MAX_PATH], dir[MAX_PATH];
    BYTE *data = NULL;
    UINT32 size = 0;
    const char *text, *server, *end;

    if (!manifest_path(path, ARRAY_SIZE(path), dir, ARRAY_SIZE(dir))) return TRUE;
    if (FAILED(sys_read_file(path, &data, &size))) return TRUE;   /* (+1 NUL byte) */
    text = (const char *)data;
    if (size >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf) text += 3;
    for (server = strstr(text, "<InProcessServer>"); server; server = strstr(end, "<InProcessServer>"))
    {
        const char *p, *q, *dll;
        size_t dll_len;

        if (!(end = strstr(server, "</InProcessServer>"))) break;
        if (!(p = strstr(server, "<Path>")) || p > end) continue;
        dll = p + 6;
        if (!(q = strstr(dll, "</Path>")) || q > end) continue;
        dll_len = q - dll;
        while (dll_len && (*dll == ' ' || *dll == '\r' || *dll == '\n' || *dll == '\t')) { dll++; dll_len--; }
        while (dll_len && (dll[dll_len - 1] == ' ' || dll[dll_len - 1] == '\r' || dll[dll_len - 1] == '\n' || dll[dll_len - 1] == '\t')) dll_len--;
        for (p = strstr(server, "ActivatableClassId=\""); p && p < end; p = strstr(p, "ActivatableClassId=\""))
        {
            const char *cls = p + 20;
            if (!(q = strchr(cls, '"')) || q > end) break;
            package_add(dir, dll, dll_len, cls, q - cls);
            p = q;
        }
    }
    free(data);
    if (package_class_count)
        uwpshim_log("activation", "%u class(es) of the game's own DLLs, from %ls\n", (unsigned)package_class_count, path);
    return TRUE;
}

/* the game's own DLLs just loaded: their imports pointed at the proxy's hooks too, at once */
static void patch_now(void)
{
    HMODULE early = GetModuleHandleW(L"vcruntime140_app.dll");
    void (*fn)(void) = early ? (void *)GetProcAddress(early, "uwpshim_patch_now") : NULL;
    if (fn) fn();
}

/* NAME's factory from the game's own DLL: S_OK, CLASS_E_CLASSNOTAVAILABLE when it isn't one of
 * the game's classes, or the DLL's failure */
static HRESULT package_factory(HSTRING cls, const WCHAR *name, IActivationFactory **factory)
{
    HRESULT (WINAPI *get)(HSTRING, IActivationFactory **);
    HMODULE dll;
    size_t i;

    InitOnceExecuteOnce(&package_once, package_load, NULL, NULL);
    for (i = 0; i < package_class_count; i++)
        if (!wcscmp(package_classes[i].name, name)) break;
    if (i == package_class_count) return CLASS_E_CLASSNOTAVAILABLE;

    if (!(dll = GetModuleHandleW(package_classes[i].dll)))
    {
        if (!(dll = LoadLibraryExW(package_classes[i].dll, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)))
        {
            DWORD err = GetLastError();
            uwpshim_log("activation", "%ls (for %ls) couldn't be loaded: error %lu\n", package_classes[i].dll, name, err);
            return HRESULT_FROM_WIN32(err);
        }
        uwpshim_log("activation", "%ls loaded (for %ls)\n", package_classes[i].dll, name);
        patch_now();
    }
    if (!(get = (void *)GetProcAddress(dll, "DllGetActivationFactory")))
    {
        uwpshim_log("activation", "%ls has no DllGetActivationFactory (for %ls)\n", package_classes[i].dll, name);
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    return get(cls, factory);
}

/* ------------------------------------------------------------------------
 * RoGetActivationFactory / RoActivateInstance
 * ------------------------------------------------------------------------ */

/* the factory for CLS: S_OK, or CLASS_E_CLASSNOTAVAILABLE when it's for the real function */
static HRESULT find_factory(HSTRING cls, IActivationFactory **factory)
{
    const WCHAR *name = WindowsGetStringRawBuffer(cls, NULL);
    HRESULT hr;

    *factory = NULL;
    if (!name || !*name) return CLASS_E_CLASSNOTAVAILABLE;
    hr = uwpshim_own_factory(name, factory);
    if (hr != CLASS_E_CLASSNOTAVAILABLE)
    {
        static LONG said;
        if (!InterlockedExchange(&said, 1))
            uwpshim_log("activation", "the first of uwpshim's classes the game asked for through its own imports: %ls\n", name);
        TRACE("%ls: uwpshim's own (hr %#lx)\n", name, (unsigned long)hr);
        return hr;
    }
    hr = package_factory(cls, name, factory);
    if (hr != CLASS_E_CLASSNOTAVAILABLE) return hr;
    TRACE("%ls: left to Windows / Wine\n", name);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI uwpshim_RoGetActivationFactory(HSTRING cls, REFIID iid, void **out, factory_fn real)
{
    IActivationFactory *factory;
    HRESULT hr;

    if (!out) return E_POINTER;
    hr = find_factory(cls, &factory);
    if (hr == CLASS_E_CLASSNOTAVAILABLE) return real(cls, iid, out);
    *out = NULL;
    if (FAILED(hr)) return hr;
    hr = IActivationFactory_QueryInterface(factory, iid, out);
    IActivationFactory_Release(factory);
    return hr;
}

HRESULT WINAPI uwpshim_RoActivateInstance(HSTRING cls, IInspectable **out, activate_fn real)
{
    IActivationFactory *factory;
    HRESULT hr;

    if (!out) return E_POINTER;
    hr = find_factory(cls, &factory);
    if (hr == CLASS_E_CLASSNOTAVAILABLE) return real(cls, out);
    *out = NULL;
    if (FAILED(hr)) return hr;
    hr = IActivationFactory_ActivateInstance(factory, out);
    IActivationFactory_Release(factory);
    return hr;
}

/* ------------------------------------------------------------------------
 * COM: FreeThreadedXMLHTTP60 (net_xblroute.c's DllGetClassObject)
 * ------------------------------------------------------------------------ */

/* uwpshim's class factory for CLSID, or NULL when it isn't one of uwpshim's */
static IClassFactory *own_class(REFCLSID clsid)
{
    IClassFactory *factory = NULL;
    if (FAILED(DllGetClassObject(clsid, &IID_IClassFactory, (void **)&factory))) return NULL;
    return factory;
}

/* CoCreateInstanceEx's way: made once, then every interface asked for */
static HRESULT create_multi(IClassFactory *factory, IUnknown *outer, DWORD n, MULTI_QI *results)
{
    IUnknown *object = NULL;
    DWORD i, got = 0;
    HRESULT hr;

    if (!n || !results) return E_INVALIDARG;
    for (i = 0; i < n; i++) { results[i].pItf = NULL; results[i].hr = E_NOINTERFACE; }
    hr = IClassFactory_CreateInstance(factory, outer, &IID_IUnknown, (void **)&object);
    if (FAILED(hr))
    {
        for (i = 0; i < n; i++) results[i].hr = hr;
        return hr;
    }
    for (i = 0; i < n; i++)
    {
        results[i].hr = IUnknown_QueryInterface(object, results[i].pIID, (void **)&results[i].pItf);
        if (SUCCEEDED(results[i].hr)) got++;
    }
    IUnknown_Release(object);
    return got == n ? S_OK : got ? CO_S_NOTALLINTERFACES : E_NOINTERFACE;
}

HRESULT WINAPI uwpshim_CoCreateInstance(REFCLSID clsid, IUnknown *outer, DWORD ctx, REFIID iid, void **out, create_fn real)
{
    IClassFactory *factory = own_class(clsid);
    HRESULT hr;

    if (!factory) return real(clsid, outer, ctx, iid, out);
    if (!out) { IClassFactory_Release(factory); return E_POINTER; }
    *out = NULL;
    hr = IClassFactory_CreateInstance(factory, outer, iid, out);
    IClassFactory_Release(factory);
    return hr;
}

HRESULT WINAPI uwpshim_CoCreateInstanceEx(REFCLSID clsid, IUnknown *outer, DWORD ctx, COSERVERINFO *server,
                                          DWORD n, MULTI_QI *results, create_ex_fn real)
{
    IClassFactory *factory = own_class(clsid);
    HRESULT hr;

    if (!factory) return real(clsid, outer, ctx, server, n, results);
    hr = create_multi(factory, outer, n, results);
    IClassFactory_Release(factory);
    return hr;
}

HRESULT WINAPI uwpshim_CoCreateInstanceFromApp(REFCLSID clsid, IUnknown *outer, DWORD ctx, void *reserved,
                                               DWORD n, MULTI_QI *results, create_ex_fn real)
{
    IClassFactory *factory = own_class(clsid);
    HRESULT hr;

    if (!factory) return real(clsid, outer, ctx, reserved, n, results);
    hr = create_multi(factory, outer, n, results);
    IClassFactory_Release(factory);
    return hr;
}

HRESULT WINAPI uwpshim_CoGetClassObject(REFCLSID clsid, DWORD ctx, COSERVERINFO *server, REFIID iid, void **out,
                                        class_fn real)
{
    IClassFactory *factory = own_class(clsid);
    HRESULT hr;

    if (!factory) return real(clsid, ctx, server, iid, out);
    if (!out) { IClassFactory_Release(factory); return E_POINTER; }
    hr = IClassFactory_QueryInterface(factory, iid, out);
    IClassFactory_Release(factory);
    return hr;
}
