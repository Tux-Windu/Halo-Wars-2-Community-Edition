/*
 * activation.c - the game's requests for classes, answered by uwpshim.dll without a registry.
 *
 * A Store game asks Windows for everything of its application model by class name
 * (RoGetActivationFactory: CoreApplication, CoreWindow, ApplicationData, the Store, the Xbox
 * Live sign-in ...) and makes its web requests with a COM object (CoCreateInstanceFromApp:
 * FreeThreadedXMLHTTP60). A launcher could register uwpshim.dll for those in the registry of the
 * game's Wine prefix. Without that - on Windows, whose own classes nobody may replace there, or
 * under Proton started by any launcher - there is no such entry, and the game would get
 * Windows' (or Wine's) own: no package, no window it can draw in, Microsoft's sign-in.
 *
 * So the requests are caught inside the game instead. This DLL is loaded before any of the
 * game's own code runs (it is the game's vcruntime140_app.dll); from DllMain, every loaded
 * module's import of
 *
 *     RoGetActivationFactory  RoActivateInstance
 *     CoCreateInstance  CoCreateInstanceEx  CoCreateInstanceFromApp  CoGetClassObject
 *
 * is pointed at the hooks below. The first time one is called, uwpshim.dll (beside the .exe) is
 * loaded - when Wine's registry used to load it, at the game's first class - and from then on
 * each request goes to it first (uwpshim_RoGetActivationFactory ... in uwpshim.dll): its own
 * classes, then the game's own (the AppxManifest's InProcessServer DLLs), and anything else to
 * Windows or Wine as before, through the real function, which is handed over with the request.
 * Modules loaded later are found by looking again, at most twice a second, when a request
 * comes in.
 *
 * Which modules: under Wine, all of them (as the registry was for all of them); on Windows only
 * those outside the Windows folder - the game, its DLLs and its VC++ runtime - so that Windows'
 * own DLLs keep talking to Windows.
 *
 * Without uwpshim.dll beside the .exe (or with one from before this), every request goes on to
 * the real function: nothing changes.
 */
#include <windows.h>
#include "early.h"

enum { H_FACTORY, H_ACTIVATE, H_CREATE, H_CREATE_EX, H_CREATE_APP, H_CLASS, H_COUNT };

typedef HRESULT (WINAPI *factory_fn)(void *cls, const GUID *iid, void **out);
typedef HRESULT (WINAPI *activate_fn)(void *cls, void **out);
typedef HRESULT (WINAPI *create_fn)(const GUID *clsid, void *outer, DWORD ctx, const GUID *iid, void **out);
typedef HRESULT (WINAPI *create_ex_fn)(const GUID *clsid, void *outer, DWORD ctx, void *server, DWORD n, void *results);
typedef HRESULT (WINAPI *class_fn)(const GUID *clsid, DWORD ctx, void *server, const GUID *iid, void **out);

/* the same with the real function last: uwpshim.dll's side */
typedef HRESULT (WINAPI *shim_factory_fn)(void *, const GUID *, void **, factory_fn);
typedef HRESULT (WINAPI *shim_activate_fn)(void *, void **, activate_fn);
typedef HRESULT (WINAPI *shim_create_fn)(const GUID *, void *, DWORD, const GUID *, void **, create_fn);
typedef HRESULT (WINAPI *shim_create_ex_fn)(const GUID *, void *, DWORD, void *, DWORD, void *, create_ex_fn);
typedef HRESULT (WINAPI *shim_class_fn)(const GUID *, DWORD, void *, const GUID *, void **, class_fn);

struct hook
{
    const char *name;        /* combase's export */
    const char *shim_name;   /* uwpshim.dll's export */
    void *hook;              /* below */
    void *real;              /* combase's */
    void *real2;             /* ole32's, when it isn't a forwarder to combase's */
    FARPROC shim;            /* uwpshim.dll's, once loaded */
};

static HRESULT WINAPI hook_RoGetActivationFactory(void *cls, const GUID *iid, void **out);
static HRESULT WINAPI hook_RoActivateInstance(void *cls, void **out);
static HRESULT WINAPI hook_CoCreateInstance(const GUID *clsid, void *outer, DWORD ctx, const GUID *iid, void **out);
static HRESULT WINAPI hook_CoCreateInstanceEx(const GUID *clsid, void *outer, DWORD ctx, void *server, DWORD n, void *results);
static HRESULT WINAPI hook_CoCreateInstanceFromApp(const GUID *clsid, void *outer, DWORD ctx, void *reserved, DWORD n, void *results);
static HRESULT WINAPI hook_CoGetClassObject(const GUID *clsid, DWORD ctx, void *server, const GUID *iid, void **out);

static struct hook g_hooks[H_COUNT] =
{
    { "RoGetActivationFactory",  "uwpshim_RoGetActivationFactory",  (void *)hook_RoGetActivationFactory,  0, 0, 0 },
    { "RoActivateInstance",      "uwpshim_RoActivateInstance",      (void *)hook_RoActivateInstance,      0, 0, 0 },
    { "CoCreateInstance",        "uwpshim_CoCreateInstance",        (void *)hook_CoCreateInstance,        0, 0, 0 },
    { "CoCreateInstanceEx",      "uwpshim_CoCreateInstanceEx",      (void *)hook_CoCreateInstanceEx,      0, 0, 0 },
    { "CoCreateInstanceFromApp", "uwpshim_CoCreateInstanceFromApp", (void *)hook_CoCreateInstanceFromApp, 0, 0, 0 },
    { "CoGetClassObject",        "uwpshim_CoGetClassObject",        (void *)hook_CoGetClassObject,        0, 0, 0 },
};

static HMODULE g_self, g_shim;
static INIT_ONCE g_shim_once = INIT_ONCE_STATIC_INIT;
static SRWLOCK g_scan_lock = SRWLOCK_INIT;
static volatile ULONGLONG g_next_scan;     /* GetTickCount64() of the next look at the modules */
static WCHAR g_windir[MAX_PATH];           /* "C:\Windows\" (Windows only) */
static UINT32 g_windir_len;
typedef BOOL (WINAPI *enum_modules_fn)(HANDLE, HMODULE *, DWORD, DWORD *);
static enum_modules_fn g_enum_modules;

#define SCAN_EVERY_MS 500
#define MAX_MODULES 1024

/* ------------------------------------------------------------------------ */
/* small helpers (no C runtime here)                                         */

static WCHAR lower_w(WCHAR c) { return (c >= 'A' && c <= 'Z') ? (WCHAR)(c - 'A' + 'a') : c; }
static char lower_a(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

static BOOL streq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

/* A starts with B, ASCII case ignored */
static BOOL starts_ci(const char *a, const char *b)
{
    while (*b) if (lower_a(*a++) != lower_a(*b++)) return FALSE;
    return TRUE;
}

static BOOL wstarts_ci(const WCHAR *a, const WCHAR *b, UINT32 n)
{
    UINT32 i;
    for (i = 0; i < n; i++) if (!a[i] || lower_w(a[i]) != lower_w(b[i])) return FALSE;
    return TRUE;
}

/* the main .exe's folder + "\" + NAME */
static BOOL beside_exe(WCHAR *out, UINT32 cap, const WCHAR *name)
{
    DWORD n = GetModuleFileNameW(NULL, out, cap);
    WCHAR *slash = NULL, *p;
    UINT32 len = 0;

    if (!n || n >= cap) return FALSE;
    for (p = out; *p; p++) if (*p == '\\' || *p == '/') slash = p;
    if (!slash) return FALSE;
    p = slash + 1;
    while (name[len]) len++;
    if ((UINT32)(p - out) + len + 1 > cap) return FALSE;
    while ((*p++ = *name++)) ;
    return TRUE;
}

/* ------------------------------------------------------------------------ */
/* the import slots                                                          */

static int match_address(ULONG_PTR v)
{
    int i;
    if (!v) return -1;
    for (i = 0; i < H_COUNT; i++)
        if (v == (ULONG_PTR)g_hooks[i].real || (g_hooks[i].real2 && v == (ULONG_PTR)g_hooks[i].real2)) return i;
    return -1;
}

static int match_name(const char *name)
{
    int i;
    for (i = 0; i < H_COUNT; i++) if (g_hooks[i].real && streq(name, g_hooks[i].name)) return i;
    return -1;
}

/* a DLL whose exports these are (directly or through an API set) */
static BOOL com_dll(const char *dll)
{
    return starts_ci(dll, "combase.dll") || starts_ci(dll, "ole32.dll")
        || starts_ci(dll, "api-ms-win-core-winrt-l1-") || starts_ci(dll, "api-ms-win-core-com-l1-");
}

static BOOL set_slot(ULONG_PTR *slot, void *value)
{
    MEMORY_BASIC_INFORMATION mbi;
    DWORD prot, old;

    if (!VirtualQuery(slot, &mbi, sizeof(mbi))) return FALSE;
    prot = (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))
           ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
    if (!VirtualProtect(slot, sizeof(*slot), prot, &old)) return FALSE;
    *(volatile ULONG_PTR *)slot = (ULONG_PTR)value;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    return TRUE;
}

/* the delay-load descriptor (winnt.h's IMAGE_DELAYLOAD_DESCRIPTOR, which older headers lack) */
struct delay_desc
{
    DWORD attributes;        /* bit 0: the fields are RVAs */
    DWORD dll_name;
    DWORD module_handle;
    DWORD iat;
    DWORD names;
    DWORD bound_iat;
    DWORD unload_iat;
    DWORD timestamp;
};

/* MODULE's slots for any of the hooked functions pointed at the hooks: those of its imports
 * (the address the loader put there), and those of its delayed imports, resolved already or not
 * (by name: the delay-load helper then has nothing to do for them). The number changed.
 * Nothing in a module's tables is trusted: every address is checked to be inside the module, and
 * the tables are read no further than their size in its header says. */
#define IN_IMAGE(rva, len) ((ULONGLONG)(rva) + (ULONGLONG)(len) <= (ULONGLONG)image_size && (rva) != 0)

static UINT32 patch_module(HMODULE module)
{
    BYTE *base = (BYTE *)module;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS64 *nt;
    IMAGE_DATA_DIRECTORY *dir;
    DWORD image_size, i, count;
    UINT32 changed = 0;
    int h;

    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x10000) return 0;
    nt = (IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return 0;
    if (nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT) return 0;
    image_size = nt->OptionalHeader.SizeOfImage;

    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (IN_IMAGE(dir->VirtualAddress, sizeof(IMAGE_IMPORT_DESCRIPTOR)))
    {
        IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress);
        /* (the size of the import directory isn't always exact: up to the empty descriptor, or the
         * end of the image) */
        count = (image_size - dir->VirtualAddress) / sizeof(*imp);
        for (i = 0; i < count && imp[i].Name; i++)
        {
            IMAGE_THUNK_DATA64 *slot;
            DWORD rva = imp[i].FirstThunk;
            if (!IN_IMAGE(rva, sizeof(*slot))) continue;
            for (slot = (IMAGE_THUNK_DATA64 *)(base + rva); IN_IMAGE(rva, sizeof(*slot)) && slot->u1.Function;
                 slot++, rva += sizeof(*slot))
                if ((h = match_address((ULONG_PTR)slot->u1.Function)) >= 0
                    && set_slot((ULONG_PTR *)&slot->u1.Function, g_hooks[h].hook))
                    changed++;
        }
    }

    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
    if (IN_IMAGE(dir->VirtualAddress, sizeof(struct delay_desc)) && IN_IMAGE(dir->VirtualAddress, dir->Size))
    {
        struct delay_desc *d = (struct delay_desc *)(base + dir->VirtualAddress);
        count = dir->Size / sizeof(*d);
        for (i = 0; i < count && d[i].dll_name; i++)
        {
            IMAGE_THUNK_DATA64 *slot, *name;
            DWORD slot_rva = d[i].iat, name_rva = d[i].names;
            BOOL ours;
            if (!(d[i].attributes & 1) || !IN_IMAGE(d[i].dll_name, 1)
                || !IN_IMAGE(slot_rva, sizeof(*slot)) || !IN_IMAGE(name_rva, sizeof(*name)))
                continue;
            ours = com_dll((const char *)(base + d[i].dll_name));
            slot = (IMAGE_THUNK_DATA64 *)(base + slot_rva);
            for (name = (IMAGE_THUNK_DATA64 *)(base + name_rva);
                 IN_IMAGE(name_rva, sizeof(*name)) && IN_IMAGE(slot_rva, sizeof(*slot)) && name->u1.AddressOfData;
                 name++, slot++, name_rva += sizeof(*name), slot_rva += sizeof(*slot))
            {
                h = match_address((ULONG_PTR)slot->u1.Function);
                if (h < 0 && ours && !IMAGE_SNAP_BY_ORDINAL64(name->u1.Ordinal)
                    && IN_IMAGE(name->u1.AddressOfData, sizeof(IMAGE_IMPORT_BY_NAME)))
                    h = match_name((const char *)((IMAGE_IMPORT_BY_NAME *)(base + name->u1.AddressOfData))->Name);
                if (h >= 0 && slot->u1.Function != (ULONGLONG)(ULONG_PTR)g_hooks[h].hook
                    && set_slot((ULONG_PTR *)&slot->u1.Function, g_hooks[h].hook))
                    changed++;
            }
        }
    }
    return changed;
}

/* whether MODULE is to be left alone: these DLLs, and on Windows its own */
static BOOL leave_alone(HMODULE module)
{
    WCHAR path[MAX_PATH];
    DWORD n;

    if (module == g_self || (g_shim && module == g_shim)) return TRUE;
    if (ui_is_wine() || !g_windir_len) return FALSE;
    n = GetModuleFileNameW(module, path, MAX_PATH);
    return n && n < MAX_PATH && wstarts_ci(path, g_windir, g_windir_len);
}

/* every loaded module looked at: the number of slots changed, and of modules changed */
static UINT32 scan_modules(UINT32 *modules_changed)
{
    static HMODULE mods[MAX_MODULES];   /* (under g_scan_lock) */
    DWORD need = 0, i, n;
    UINT32 changed = 0, c;

    if (modules_changed) *modules_changed = 0;
    if (!g_enum_modules || !g_enum_modules(GetCurrentProcess(), mods, sizeof(mods), &need)) return 0;
    n = need / sizeof(HMODULE);
    if (n > MAX_MODULES) n = MAX_MODULES;
    for (i = 0; i < n; i++)
    {
        HMODULE pinned;
        /* held while it's looked at: a module another thread is unloading isn't read after it's gone */
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (const WCHAR *)mods[i], &pinned)) continue;
        if (pinned != mods[i] || leave_alone(mods[i])) { FreeLibrary(pinned); continue; }
        c = patch_module(mods[i]);
        FreeLibrary(pinned);
        if (c)
        {
            changed += c;
            if (modules_changed) (*modules_changed)++;
            if (g_shim)
            {
                WCHAR path[MAX_PATH];
                if (GetModuleFileNameW(mods[i], path, MAX_PATH)) ui_trace("activation: %u import(s) of %S pointed at uwpshim", c, path);
            }
        }
    }
    return changed;
}

/* a look at the modules now (FORCE) or when it's time; never two at once */
static void scan_now(BOOL force)
{
    ULONGLONG now = GetTickCount64();
    UINT32 mods, slots;

    if (!force && now < g_next_scan) return;
    if (force) AcquireSRWLockExclusive(&g_scan_lock);
    else if (!TryAcquireSRWLockExclusive(&g_scan_lock)) return;
    g_next_scan = now + SCAN_EVERY_MS;
    slots = scan_modules(&mods);
    ReleaseSRWLockExclusive(&g_scan_lock);
    if (slots) ui_trace("activation: %u more import(s) in %u module(s)", slots, mods);
}

/* uwpshim.dll: from its uwpshim_patch_now, right after it loads one of the game's own DLLs */
void uwpshim_patch_now(void)
{
    scan_now(TRUE);
}

/* ------------------------------------------------------------------------ */
/* uwpshim.dll, loaded at the first request                                  */

static BOOL CALLBACK shim_load(INIT_ONCE *once, void *param, void **context)
{
    WCHAR path[MAX_PATH];
    int i, found = 0;

    (void)once; (void)param; (void)context;
    if (!beside_exe(path, MAX_PATH, L"uwpshim.dll")) return TRUE;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
    {
        ui_log("activation: there's no uwpshim.dll beside the game (%S): its classes are Windows' own", path);
        return TRUE;
    }
    if (!(g_shim = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)))
    {
        ui_log("activation: %S couldn't be loaded (error %u): the game's classes are Windows' own", path, GetLastError());
        return TRUE;
    }
    for (i = 0; i < H_COUNT; i++)
        if ((g_hooks[i].shim = GetProcAddress(g_shim, g_hooks[i].shim_name))) found++;
    if (!g_hooks[H_FACTORY].shim)
        ui_log("activation: this uwpshim.dll is from before it could answer without the registry: requests go on as before");
    else
        ui_log("activation: uwpshim.dll answers the game's classes (%u of %u kinds of request)", found, (UINT32)H_COUNT);
    return TRUE;
}

static FARPROC shim_entry(int which)
{
    InitOnceExecuteOnce(&g_shim_once, shim_load, NULL, NULL);
    scan_now(FALSE);
    return g_hooks[which].shim;
}

/* ------------------------------------------------------------------------ */
/* the hooks                                                                 */

static HRESULT WINAPI hook_RoGetActivationFactory(void *cls, const GUID *iid, void **out)
{
    shim_factory_fn shim = (shim_factory_fn)(void *)shim_entry(H_FACTORY);
    factory_fn real = (factory_fn)g_hooks[H_FACTORY].real;
    return shim ? shim(cls, iid, out, real) : real(cls, iid, out);
}

static HRESULT WINAPI hook_RoActivateInstance(void *cls, void **out)
{
    shim_activate_fn shim = (shim_activate_fn)(void *)shim_entry(H_ACTIVATE);
    activate_fn real = (activate_fn)g_hooks[H_ACTIVATE].real;
    return shim ? shim(cls, out, real) : real(cls, out);
}

static HRESULT WINAPI hook_CoCreateInstance(const GUID *clsid, void *outer, DWORD ctx, const GUID *iid, void **out)
{
    shim_create_fn shim = (shim_create_fn)(void *)shim_entry(H_CREATE);
    create_fn real = (create_fn)g_hooks[H_CREATE].real;
    return shim ? shim(clsid, outer, ctx, iid, out, real) : real(clsid, outer, ctx, iid, out);
}

static HRESULT WINAPI hook_CoCreateInstanceEx(const GUID *clsid, void *outer, DWORD ctx, void *server, DWORD n, void *results)
{
    shim_create_ex_fn shim = (shim_create_ex_fn)(void *)shim_entry(H_CREATE_EX);
    create_ex_fn real = (create_ex_fn)g_hooks[H_CREATE_EX].real;
    return shim ? shim(clsid, outer, ctx, server, n, results, real) : real(clsid, outer, ctx, server, n, results);
}

static HRESULT WINAPI hook_CoCreateInstanceFromApp(const GUID *clsid, void *outer, DWORD ctx, void *reserved, DWORD n, void *results)
{
    shim_create_ex_fn shim = (shim_create_ex_fn)(void *)shim_entry(H_CREATE_APP);
    create_ex_fn real = (create_ex_fn)g_hooks[H_CREATE_APP].real;
    return shim ? shim(clsid, outer, ctx, reserved, n, results, real) : real(clsid, outer, ctx, reserved, n, results);
}

static HRESULT WINAPI hook_CoGetClassObject(const GUID *clsid, DWORD ctx, void *server, const GUID *iid, void **out)
{
    shim_class_fn shim = (shim_class_fn)(void *)shim_entry(H_CLASS);
    class_fn real = (class_fn)g_hooks[H_CLASS].real;
    return shim ? shim(clsid, ctx, server, iid, out, real) : real(clsid, ctx, server, iid, out);
}

/* ------------------------------------------------------------------------ */
/* from DllMain                                                              */

void ui_activation_start(void)
{
    HMODULE combase = GetModuleHandleW(L"combase.dll"), ole32 = GetModuleHandleW(L"ole32.dll");
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    WCHAR env[8];
    UINT32 slots, mods, n;
    int i, found = 0;

    if (GetEnvironmentVariableW(L"UWPSHIM_ACTIVATION", env, 8) && env[0] == '0')
    {
        ui_log("activation: UWPSHIM_ACTIVATION=0: the game's classes are found as Windows (or the registry) says");
        return;
    }
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (const WCHAR *)(void *)ui_activation_start, &g_self);
    if (!combase) combase = LoadLibraryW(L"combase.dll");
    if (!combase) { ui_log("activation: combase.dll isn't loaded: the game's classes are found as Windows says"); return; }
    g_enum_modules = kernel32 ? (enum_modules_fn)(void *)GetProcAddress(kernel32, "K32EnumProcessModules") : NULL;
    if (!g_enum_modules) { ui_log("activation: K32EnumProcessModules isn't there: the game's classes are found as Windows says"); return; }

    for (i = 0; i < H_COUNT; i++)
    {
        g_hooks[i].real = (void *)GetProcAddress(combase, g_hooks[i].name);
        if (ole32)
        {
            void *o = (void *)GetProcAddress(ole32, g_hooks[i].name);
            if (o && o != g_hooks[i].real) g_hooks[i].real2 = o;
        }
        if (!g_hooks[i].real && g_hooks[i].real2) { g_hooks[i].real = g_hooks[i].real2; g_hooks[i].real2 = NULL; }
        if (g_hooks[i].real) found++;
    }
    if (!ui_is_wine())
    {
        n = GetWindowsDirectoryW(g_windir, MAX_PATH - 2);
        if (n && n < MAX_PATH - 2)
        {
            if (g_windir[n - 1] != '\\') g_windir[n++] = '\\';
            g_windir[n] = 0;
            g_windir_len = n;
        }
    }
    AcquireSRWLockExclusive(&g_scan_lock);
    slots = scan_modules(&mods);
    g_next_scan = GetTickCount64() + SCAN_EVERY_MS;
    ReleaseSRWLockExclusive(&g_scan_lock);
    ui_log("activation: the game's requests for classes go to uwpshim.dll first (%u import(s) in %u module(s)%s; %u of %u functions)",
           slots, mods, ui_is_wine() ? "" : ", Windows' own DLLs left alone", (UINT32)found, (UINT32)H_COUNT);
}
