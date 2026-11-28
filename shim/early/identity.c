/*
 * identity.c - package identity for a UWP game running under Wine.
 *
 * This file is the body of the vcruntime140_app.dll proxy.  The DLL exports
 * every symbol of the genuine VC runtime as a forwarder to
 * vcruntime140_app_orig.dll (see forwarders.def) and does exactly one thing of
 * its own: in DllMain(DLL_PROCESS_ATTACH) it overwrites the entry of the
 * kernelbase package-identity stubs with a jump to the implementations below,
 * which answer with the identity read from the game's AppxManifest.xml.
 *
 * Why this works: Wine attaches a module's dependencies in import-table order.
 * msvcp140_app.dll imports VCRUNTIME140_APP.dll before VCRUNTIME140_1_APP.dll
 * (the game's packed loader), so our DllMain runs before the loader's, which
 * calls GetCurrentPackageInfo() and fast-fails when it gets
 * APPMODEL_ERROR_NO_PACKAGE from Wine's stub.
 *
 * Build constraints: plain C, no C runtime at all (-nostdlib, -ffreestanding).
 * The DLL *is* vcruntime140_app.dll, so it must not import any VC runtime DLL;
 * it imports kernel32.dll only.  SHA-256 (publisher id) is embedded (sha256.c).
 *
 * Environment:
 *   UWPSHIM_PACKAGE_DIR   directory holding AppxManifest.xml (default: the
 *                         directory of the main exe); Windows or Unix path
 *   UWPSHIM_APPPOLICY     "desktop" leaves the AppPolicy* functions alone
 *   UWPSHIM_DEBUG         log every hooked call and its result to stderr
 */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <appmodel.h>
#include <stdarg.h>
#include "sha256.h"
#include "early.h"

#define UI_MAX_PACKAGES 8
#define UI_MAX_MANIFEST (4u * 1024u * 1024u)

#ifndef APPMODEL_ERROR_NO_APPLICATION
#define APPMODEL_ERROR_NO_APPLICATION 15703
#endif
#ifndef PACKAGE_FULL_NAME_MAX_LENGTH
#define PACKAGE_FULL_NAME_MAX_LENGTH 127
#endif

typedef struct ui_package
{
    UINT32 flags;                 /* PACKAGE_FILTER_HEAD or PACKAGE_FILTER_DIRECT */
    UINT32 arch;                  /* PROCESSOR_ARCHITECTURE_* */
    PACKAGE_VERSION version;
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *resource_id;           /* "" */
    WCHAR *publisher_id;          /* 13 chars */
    WCHAR *full_name;
    WCHAR *family_name;
} ui_package;

static ui_package g_pkg[UI_MAX_PACKAGES];
static UINT32 g_pkg_count;        /* g_pkg[0] is the head package */
static WCHAR *g_path;             /* package directory, no trailing backslash */
static WCHAR *g_app_id;           /* <Application Id=...> */
static WCHAR *g_aumid;            /* family!appid */
static BOOL g_ready;
static BOOL g_debug;
static HANDLE g_stderr;
static HANDLE g_logfile = INVALID_HANDLE_VALUE;   /* uwpshim.log beside the game (log_open) */
static SRWLOCK g_loglock = SRWLOCK_INIT;
static int g_wine = -1;                           /* running under Wine: 1, Windows: 0, not looked yet: -1 */

/* ------------------------------------------------------------------------ */
/* tiny freestanding helpers (kernel32 only)                                 */

static void *ui_alloc(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1);
}

static void ui_free(void *p)
{
    if (p) HeapFree(GetProcessHeap(), 0, p);
}

static UINT32 ui_wlen(const WCHAR *s)
{
    UINT32 n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

static UINT32 ui_slen(const char *s)
{
    UINT32 n = 0;
    while (s[n]) n++;
    return n;
}

static void ui_wcopy(WCHAR *dst, const WCHAR *src)
{
    while ((*dst++ = *src++)) ;
}

static WCHAR *ui_wdup(const WCHAR *s)
{
    WCHAR *d = ui_alloc((ui_wlen(s) + 1) * sizeof(WCHAR));
    if (d) ui_wcopy(d, s ? s : L"");
    return d;
}

/* case-insensitive (ASCII) wide compare; returns TRUE when equal */
static BOOL ui_wieq(const WCHAR *a, const WCHAR *b)
{
    if (!a || !b) return FALSE;
    for (;;)
    {
        WCHAR ca = *a++, cb = *b++;
        if (ca >= 'A' && ca <= 'Z') ca = (WCHAR)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (WCHAR)(cb - 'A' + 'a');
        if (ca != cb) return FALSE;
        if (!ca) return TRUE;
    }
}

/* concatenate n wide strings into a fresh allocation */
static WCHAR *ui_wjoin(const WCHAR *const *parts, UINT32 n)
{
    UINT32 i, total = 1;
    WCHAR *out, *p;
    for (i = 0; i < n; i++) total += ui_wlen(parts[i]);
    out = ui_alloc(total * sizeof(WCHAR));
    if (!out) return NULL;
    p = out;
    for (i = 0; i < n; i++)
    {
        const WCHAR *s = parts[i];
        if (!s) continue;
        while (*s) *p++ = *s++;
    }
    *p = 0;
    return out;
}

static void ui_put_uint(WCHAR *buf, UINT32 *pos, UINT32 v)
{
    WCHAR tmp[12];
    int n = 0;
    do { tmp[n++] = (WCHAR)('0' + v % 10); v /= 10; } while (v);
    while (n) buf[(*pos)++] = tmp[--n];
}

/* ------------------------------------------------------------------------ */
/* logging                                                                   */

static void ui_put2(char *buf, UINT32 *pos, UINT32 v)
{
    buf[(*pos)++] = (char)('0' + v / 10 % 10);
    buf[(*pos)++] = (char)('0' + v % 10);
}

/* One line to the log file, after the time of day: from here, and (uwpshim_log_write, exported)
 * from uwpshim.dll and dxgi.dll - the whole game's log in one file, wherever it runs: a game is
 * a GUI program, and on Windows (or under a launcher that shows no Wine output) its stderr and
 * debug output reach no one. */
void ui_log_line(const char *s, UINT32 len)
{
    char stamp[16];
    UINT32 pos = 0;
    SYSTEMTIME t;
    DWORD written;

    if (g_logfile == INVALID_HANDLE_VALUE || !s) return;
    GetLocalTime(&t);
    ui_put2(stamp, &pos, t.wHour); stamp[pos++] = ':';
    ui_put2(stamp, &pos, t.wMinute); stamp[pos++] = ':';
    ui_put2(stamp, &pos, t.wSecond); stamp[pos++] = '.';
    stamp[pos++] = (char)('0' + t.wMilliseconds / 100 % 10);
    ui_put2(stamp, &pos, t.wMilliseconds % 100);
    stamp[pos++] = ' ';
    AcquireSRWLockExclusive(&g_loglock);
    WriteFile(g_logfile, stamp, pos, &written, NULL);
    WriteFile(g_logfile, s, len, &written, NULL);
    if (len && s[len - 1] != '\n') WriteFile(g_logfile, "\n", 1, &written, NULL);
    ReleaseSRWLockExclusive(&g_loglock);
}

void uwpshim_log_write(const char *s, UINT32 len)
{
    ui_log_line(s, len);
}

static void ui_write(const char *s, UINT32 len)
{
    DWORD written;
    if (!g_stderr || g_stderr == INVALID_HANDLE_VALUE) g_stderr = GetStdHandle(STD_ERROR_HANDLE);
    if (g_stderr && g_stderr != INVALID_HANDLE_VALUE) WriteFile(g_stderr, s, len, &written, NULL);
    ui_log_line(s, len);
}

/* The log file: uwpshim.log beside the game's .exe, the last one kept as uwpshim.previous.log.
 * A second copy of the game running from the same folder (a second player on one computer)
 * finds it in use and takes uwpshim-2.log, and so on. */
static void log_open(void)
{
    static const WCHAR *const names[][2] =
    {
        { L"\\uwpshim.log",   L"\\uwpshim.previous.log" },
        { L"\\uwpshim-2.log", L"\\uwpshim-2.previous.log" },
        { L"\\uwpshim-3.log", L"\\uwpshim-3.previous.log" },
        { L"\\uwpshim-4.log", L"\\uwpshim-4.previous.log" },
    };
    WCHAR dir[MAX_PATH], *slash = NULL, *p;
    UINT32 i;
    DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH - 32);

    if (!n || n >= MAX_PATH - 32) return;
    for (p = dir; *p; p++) if (*p == '\\' || *p == '/') slash = p;
    if (!slash) return;
    *slash = 0;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    {
        const WCHAR *parts_log[2] = { dir, names[i][0] }, *parts_old[2] = { dir, names[i][1] };
        WCHAR *log = ui_wjoin(parts_log, 2), *old = ui_wjoin(parts_old, 2);
        HANDLE h;

        if (!log || !old) { ui_free(log); ui_free(old); return; }
        /* in use by another copy of the game? (it holds it without sharing writes) */
        h = CreateFileW(log, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION) { ui_free(log); ui_free(old); continue; }
        if (h != INVALID_HANDLE_VALUE)
        {
            CloseHandle(h);
            MoveFileExW(log, old, MOVEFILE_REPLACE_EXISTING);
        }
        h = CreateFileW(log, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        ui_free(log); ui_free(old);
        if (h != INVALID_HANDLE_VALUE) { g_logfile = h; return; }
        if (GetLastError() != ERROR_SHARING_VIOLATION) return;
    }
}

/* Wine or Windows (ntdll's wine_get_version is Wine's own) */
BOOL ui_is_wine(void)
{
    if (g_wine < 0) g_wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != NULL;
    return g_wine;
}

/* what it runs on, at the top of the log */
static void log_platform(void)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const char *(CDECL *wine_version)(void) = ntdll ? (void *)GetProcAddress(ntdll, "wine_get_version") : NULL;
    LONG (WINAPI *rtl_version)(OSVERSIONINFOW *) = ntdll ? (void *)GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    OSVERSIONINFOW v;

    if (wine_version) ui_log("running under Wine %s", wine_version());
    else if (rtl_version)
    {
        v.dwOSVersionInfoSize = sizeof(v);
        if (!rtl_version(&v)) ui_log("running on Windows %u.%u build %u", (UINT32)v.dwMajorVersion, (UINT32)v.dwMinorVersion, (UINT32)v.dwBuildNumber);
    }
}

static void ui_fmt_hex(char *buf, UINT32 *pos, UINT64 v, int digits)
{
    static const char hex[] = "0123456789abcdef";
    char tmp[16];
    int n = 0;
    do { tmp[n++] = hex[v & 15]; v >>= 4; } while (v && n < 16);
    while (n < digits) tmp[n++] = '0';
    while (n) buf[(*pos)++] = tmp[--n];
}

static void ui_fmt_dec(char *buf, UINT32 *pos, INT64 v)
{
    char tmp[24];
    int n = 0;
    UINT64 u;
    if (v < 0) { buf[(*pos)++] = '-'; u = (UINT64)(-(v + 1)) + 1; }
    else u = (UINT64)v;
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) buf[(*pos)++] = tmp[--n];
}

/* %s char*, %S WCHAR* (non-ASCII shown as ?), %u UINT32, %d INT32, %x UINT32, %p pointer, %% */
static void ui_vlog(const char *fmt, va_list ap)
{
    char buf[1024];
    UINT32 pos = 0;
    const char prefix[] = "uwpident: ";
    const char *p;

    for (p = prefix; *p; p++) buf[pos++] = *p;
    for (p = fmt; *p && pos < sizeof(buf) - 40; p++)
    {
        if (*p != '%') { buf[pos++] = *p; continue; }
        p++;
        switch (*p)
        {
        case 's':
        {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s && pos < sizeof(buf) - 40) buf[pos++] = *s++;
            break;
        }
        case 'S':
        {
            const WCHAR *s = va_arg(ap, const WCHAR *);
            if (!s) { const char *n = "(null)"; while (*n) buf[pos++] = *n++; break; }
            while (*s && pos < sizeof(buf) - 40) { buf[pos++] = (*s < 0x80) ? (char)*s : '?'; s++; }
            break;
        }
        case 'u': ui_fmt_dec(buf, &pos, va_arg(ap, UINT32)); break;
        case 'd': ui_fmt_dec(buf, &pos, va_arg(ap, INT32)); break;
        case 'x': ui_fmt_hex(buf, &pos, va_arg(ap, UINT32), 1); break;
        case 'p': ui_fmt_hex(buf, &pos, (UINT64)(ULONG_PTR)va_arg(ap, void *), 16); break;
        case '%': buf[pos++] = '%'; break;
        case 0: p--; break;
        default: buf[pos++] = '%'; buf[pos++] = *p; break;
        }
    }
    buf[pos++] = '\n';
    ui_write(buf, pos);
}

void ui_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    ui_vlog(fmt, ap);
    va_end(ap);
}

void ui_trace(const char *fmt, ...)
{
    va_list ap;
    if (!g_debug) return;
    va_start(ap, fmt);
    ui_vlog(fmt, ap);
    va_end(ap);
}

static const char *ui_errname(LONG err)
{
    switch (err)
    {
    case ERROR_SUCCESS: return "ERROR_SUCCESS";
    case ERROR_INVALID_PARAMETER: return "ERROR_INVALID_PARAMETER";
    case ERROR_INSUFFICIENT_BUFFER: return "ERROR_INSUFFICIENT_BUFFER";
    case ERROR_NOT_FOUND: return "ERROR_NOT_FOUND";
    case APPMODEL_ERROR_NO_PACKAGE: return "APPMODEL_ERROR_NO_PACKAGE";
    case APPMODEL_ERROR_NO_APPLICATION: return "APPMODEL_ERROR_NO_APPLICATION";
    default: return "?";
    }
}

/* ------------------------------------------------------------------------ */
/* AppxManifest.xml scanner                                                  */

static BOOL is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static BOOL starts_with(const char *p, const char *end, const char *lit)
{
    while (*lit)
    {
        if (p >= end || *p != *lit) return FALSE;
        p++; lit++;
    }
    return TRUE;
}

/*
 * Find the next "<name" element start at or after p, skipping comments,
 * CDATA sections and processing instructions.  Returns a pointer just past
 * the element name (at its first attribute), or NULL.
 */
static const char *find_element(const char *p, const char *end, const char *name)
{
    UINT32 nlen = ui_slen(name);

    while (p < end)
    {
        if (*p != '<') { p++; continue; }
        if (starts_with(p, end, "<!--"))
        {
            p += 4;
            while (p < end && !starts_with(p, end, "-->")) p++;
            p += 3;
            continue;
        }
        if (starts_with(p, end, "<![CDATA["))
        {
            p += 9;
            while (p < end && !starts_with(p, end, "]]>")) p++;
            p += 3;
            continue;
        }
        if (starts_with(p, end, "<?"))
        {
            p += 2;
            while (p < end && !starts_with(p, end, "?>")) p++;
            p += 2;
            continue;
        }
        if (starts_with(p + 1, end, name))
        {
            const char *q = p + 1 + nlen;
            if (q >= end || is_space(*q) || *q == '/' || *q == '>') return q;
        }
        p++;
    }
    return NULL;
}

/*
 * Read the next attribute of an element.  p points into the attribute list.
 * Returns the position after the attribute, or NULL at the end of the tag.
 */
static const char *next_attr(const char *p, const char *end, const char **name, UINT32 *name_len,
                             const char **val, UINT32 *val_len)
{
    char quote;

    while (p < end && is_space(*p)) p++;
    if (p >= end || *p == '>' || *p == '/') return NULL;

    *name = p;
    while (p < end && !is_space(*p) && *p != '=' && *p != '>' && *p != '/') p++;
    *name_len = (UINT32)(p - *name);
    while (p < end && is_space(*p)) p++;
    if (p >= end || *p != '=') return NULL;
    p++;
    while (p < end && is_space(*p)) p++;
    if (p >= end || (*p != '"' && *p != '\'')) return NULL;
    quote = *p++;
    *val = p;
    while (p < end && *p != quote) p++;
    if (p >= end) return NULL;
    *val_len = (UINT32)(p - *val);
    return p + 1;
}

/* decode the five predefined XML entities and convert UTF-8 -> UTF-16 */
static WCHAR *attr_to_wide(const char *val, UINT32 len)
{
    char *tmp = ui_alloc(len + 1);
    UINT32 i, o = 0;
    int wlen;
    WCHAR *out;

    if (!tmp) return NULL;
    for (i = 0; i < len; i++)
    {
        if (val[i] == '&')
        {
            if (starts_with(val + i, val + len, "&amp;")) { tmp[o++] = '&'; i += 4; continue; }
            if (starts_with(val + i, val + len, "&lt;")) { tmp[o++] = '<'; i += 3; continue; }
            if (starts_with(val + i, val + len, "&gt;")) { tmp[o++] = '>'; i += 3; continue; }
            if (starts_with(val + i, val + len, "&quot;")) { tmp[o++] = '"'; i += 5; continue; }
            if (starts_with(val + i, val + len, "&apos;")) { tmp[o++] = '\''; i += 5; continue; }
        }
        tmp[o++] = val[i];
    }
    tmp[o] = 0;

    wlen = o ? MultiByteToWideChar(CP_UTF8, 0, tmp, (int)o, NULL, 0) : 0;
    out = ui_alloc(((UINT32)wlen + 1) * sizeof(WCHAR));
    if (out && wlen) MultiByteToWideChar(CP_UTF8, 0, tmp, (int)o, out, wlen);
    ui_free(tmp);
    return out;
}

/* value of attribute `attr` of the element whose attribute list starts at p (NULL if absent) */
static WCHAR *get_attr(const char *p, const char *end, const char *attr)
{
    const char *name, *val;
    UINT32 name_len, val_len, alen = ui_slen(attr);

    while ((p = next_attr(p, end, &name, &name_len, &val, &val_len)))
    {
        if (name_len == alen && starts_with(name, name + name_len, attr))
            return attr_to_wide(val, val_len);
    }
    return NULL;
}

/* ------------------------------------------------------------------------ */
/* identity derivation                                                       */

static const struct { UINT32 code; const WCHAR *name; } arch_names[] =
{
    { PROCESSOR_ARCHITECTURE_INTEL,   L"x86" },
    { PROCESSOR_ARCHITECTURE_ARM,     L"arm" },
    { PROCESSOR_ARCHITECTURE_AMD64,   L"x64" },
    { PROCESSOR_ARCHITECTURE_NEUTRAL, L"neutral" },
    { PROCESSOR_ARCHITECTURE_ARM64,   L"arm64" },
};

static UINT32 arch_from_string(const WCHAR *s)
{
    UINT32 i;
    for (i = 0; i < sizeof(arch_names) / sizeof(arch_names[0]); i++)
        if (ui_wieq(s, arch_names[i].name)) return arch_names[i].code;
    return PROCESSOR_ARCHITECTURE_AMD64;   /* the only architecture we can be running */
}

static const WCHAR *arch_to_string(UINT32 code)
{
    UINT32 i;
    for (i = 0; i < sizeof(arch_names) / sizeof(arch_names[0]); i++)
        if (arch_names[i].code == code) return arch_names[i].name;
    return L"x64";
}

static BOOL parse_version(const WCHAR *s, PACKAGE_VERSION *v)
{
    USHORT parts[4] = { 0, 0, 0, 0 };
    int i = 0;

    v->Version = 0;
    if (!s) return FALSE;
    while (*s && i < 4)
    {
        UINT32 n = 0;
        if (*s < '0' || *s > '9') return FALSE;
        while (*s >= '0' && *s <= '9') { n = n * 10 + (UINT32)(*s - '0'); s++; }
        parts[i++] = (USHORT)n;
        if (*s == '.') s++;
        else if (*s) return FALSE;
    }
    v->Major = parts[0]; v->Minor = parts[1]; v->Build = parts[2]; v->Revision = parts[3];
    return i == 4;
}

/*
 * Publisher id: SHA-256 over the publisher string as UTF-16LE (no terminator),
 * first 8 bytes = 64 bits, plus one 0 bit = 65 bits, 13 groups of 5 bits,
 * each group mapped through the Crockford-like alphabet below.
 * "CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US"
 * -> 8wekyb3d8bbwe.
 */
static void derive_publisher_id(const WCHAR *publisher, WCHAR out[14])
{
    static const char alphabet[] = "0123456789abcdefghjkmnpqrstvwxyz";
    unsigned char h[32];
    UINT32 i, b;

    sha256(publisher, ui_wlen(publisher) * sizeof(WCHAR), h);
    for (i = 0; i < 13; i++)
    {
        UINT32 v = 0;
        for (b = 0; b < 5; b++)
        {
            UINT32 bit = i * 5 + b;
            UINT32 val = bit < 64 ? (UINT32)((h[bit / 8] >> (7 - bit % 8)) & 1) : 0;
            v = (v << 1) | val;
        }
        out[i] = (WCHAR)alphabet[v];
    }
    out[13] = 0;
}

static BOOL finish_package(ui_package *pkg)
{
    WCHAR ver[48], pubid[14];
    UINT32 pos = 0;
    const WCHAR *parts[9];

    if (!pkg->name || !pkg->name[0] || !pkg->publisher) return FALSE;
    if (!pkg->resource_id) pkg->resource_id = ui_wdup(L"");

    derive_publisher_id(pkg->publisher, pubid);
    pkg->publisher_id = ui_wdup(pubid);

    ui_put_uint(ver, &pos, pkg->version.Major); ver[pos++] = '.';
    ui_put_uint(ver, &pos, pkg->version.Minor); ver[pos++] = '.';
    ui_put_uint(ver, &pos, pkg->version.Build); ver[pos++] = '.';
    ui_put_uint(ver, &pos, pkg->version.Revision); ver[pos] = 0;

    parts[0] = pkg->name; parts[1] = L"_"; parts[2] = ver; parts[3] = L"_";
    parts[4] = arch_to_string(pkg->arch); parts[5] = L"_"; parts[6] = pkg->resource_id;
    parts[7] = L"_"; parts[8] = pkg->publisher_id;
    pkg->full_name = ui_wjoin(parts, 9);

    parts[0] = pkg->name; parts[1] = L"_"; parts[2] = pkg->publisher_id;
    pkg->family_name = ui_wjoin(parts, 3);
    return pkg->full_name && pkg->family_name && pkg->publisher_id;
}

static char *read_file(const WCHAR *path, UINT32 *size)
{
    HANDLE h;
    DWORD len, got = 0;
    char *buf;

    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    len = GetFileSize(h, NULL);
    if (len == INVALID_FILE_SIZE || len > UI_MAX_MANIFEST) { CloseHandle(h); return NULL; }
    buf = ui_alloc(len + 1);
    if (buf && len && !ReadFile(h, buf, len, &got, NULL)) got = 0;
    CloseHandle(h);
    if (!buf) return NULL;
    buf[got] = 0;
    *size = got;
    return buf;
}

/* the package directory: UWPSHIM_PACKAGE_DIR or the main exe's directory, no trailing backslash */
static WCHAR *find_package_dir(void)
{
    WCHAR *buf = ui_alloc(32768 * sizeof(WCHAR));
    DWORD n;

    if (!buf) return NULL;
    n = GetEnvironmentVariableW(L"UWPSHIM_PACKAGE_DIR", buf, 32767);
    if (n && n < 32767)
    {
        if (buf[0] == '/')
        {
            /* Unix path: Wine's kernel32 can convert it */
            typedef WCHAR *(CDECL *get_dos_name_fn)(const char *);
            get_dos_name_fn get_dos_name = (get_dos_name_fn)(void *)
                GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "wine_get_dos_file_name");
            if (get_dos_name)
            {
                char *unix_path = ui_alloc(n * 4 + 1);
                WCHAR *dos;
                if (unix_path && WideCharToMultiByte(CP_UTF8, 0, buf, -1, unix_path, (int)n * 4 + 1, NULL, NULL)
                    && (dos = get_dos_name(unix_path)))
                {
                    ui_wcopy(buf, dos);
                    HeapFree(GetProcessHeap(), 0, dos);
                }
                ui_free(unix_path);
            }
        }
    }
    else
    {
        WCHAR *slash = NULL, *p;
        n = GetModuleFileNameW(NULL, buf, 32767);
        if (!n) { ui_free(buf); return NULL; }
        for (p = buf; *p; p++) if (*p == '\\' || *p == '/') slash = p;
        if (slash) *slash = 0;
    }
    n = ui_wlen(buf);
    while (n > 3 && (buf[n - 1] == '\\' || buf[n - 1] == '/')) buf[--n] = 0;
    if (n == 3 && buf[1] == ':' && buf[2] == '\\') buf[2] = 0;   /* "Z:\" -> "Z:" */
    return buf;
}

const WCHAR *ui_package_dir(void)
{
    return g_path;
}

static BOOL load_identity(void)
{
    const WCHAR *parts[3];
    WCHAR *manifest_path, *s;
    char *text;
    UINT32 size = 0;
    const char *p, *end, *elem;
    ui_package *head = &g_pkg[0];

    g_path = find_package_dir();
    if (!g_path) { ui_log("cannot determine the package directory"); return FALSE; }

    parts[0] = g_path; parts[1] = L"\\"; parts[2] = L"AppxManifest.xml";
    manifest_path = ui_wjoin(parts, 3);
    text = manifest_path ? read_file(manifest_path, &size) : NULL;
    if (!text)
    {
        ui_log("no AppxManifest.xml at %S (error %u); package identity hooks NOT installed",
               manifest_path ? manifest_path : L"?", GetLastError());
        ui_free(manifest_path);
        return FALSE;
    }

    p = text;
    end = text + size;
    if (size >= 3 && (unsigned char)p[0] == 0xef && (unsigned char)p[1] == 0xbb && (unsigned char)p[2] == 0xbf) p += 3;

    /* <Identity Name=... Publisher=... Version=... ProcessorArchitecture=... /> */
    elem = find_element(p, end, "Identity");
    if (!elem) { ui_log("%S has no <Identity> element", manifest_path); goto fail; }
    head->flags = PACKAGE_FILTER_HEAD;
    head->name = get_attr(elem, end, "Name");
    head->publisher = get_attr(elem, end, "Publisher");
    head->resource_id = get_attr(elem, end, "ResourceId");
    s = get_attr(elem, end, "Version");
    if (!parse_version(s, &head->version)) ui_log("bad or missing Identity Version %S", s ? s : L"(null)");
    ui_free(s);
    s = get_attr(elem, end, "ProcessorArchitecture");
    head->arch = arch_from_string(s);
    ui_free(s);
    if (!finish_package(head)) { ui_log("<Identity> lacks Name or Publisher"); goto fail; }
    g_pkg_count = 1;

    /* <Application Id=... Executable=... EntryPoint=...> (first one) */
    elem = find_element(p, end, "Application");
    g_app_id = elem ? get_attr(elem, end, "Id") : NULL;
    if (!g_app_id) { ui_log("no <Application Id=...> in the manifest, using App"); g_app_id = ui_wdup(L"App"); }
    parts[0] = head->family_name; parts[1] = L"!"; parts[2] = g_app_id;
    g_aumid = ui_wjoin(parts, 3);

    /* <PackageDependency Name=... MinVersion=... Publisher=... /> */
    while ((elem = find_element(p, end, "PackageDependency")) && g_pkg_count < UI_MAX_PACKAGES)
    {
        ui_package *dep = &g_pkg[g_pkg_count];
        dep->flags = PACKAGE_FILTER_DIRECT;
        dep->arch = head->arch;
        dep->name = get_attr(elem, end, "Name");
        dep->publisher = get_attr(elem, end, "Publisher");
        if (!dep->publisher) dep->publisher = ui_wdup(head->publisher);
        s = get_attr(elem, end, "MinVersion");
        parse_version(s, &dep->version);
        ui_free(s);
        if (finish_package(dep)) g_pkg_count++;
        else ui_log("ignoring a <PackageDependency> without Name");
        p = elem;
    }

    ui_free(text);
    ui_free(manifest_path);
    return TRUE;

fail:
    ui_free(text);
    ui_free(manifest_path);
    return FALSE;
}

/* ------------------------------------------------------------------------ */
/* buffer protocol helpers                                                   */

/* *length in WCHARs including the terminator */
static LONG out_string(UINT32 *length, WCHAR *out, const WCHAR *s)
{
    UINT32 need;
    if (!length) return ERROR_INVALID_PARAMETER;
    need = ui_wlen(s) + 1;
    if (!out || *length < need)
    {
        *length = need;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    ui_wcopy(out, s);
    *length = need;
    return ERROR_SUCCESS;
}

static UINT32 wbytes(const WCHAR *s)
{
    return (ui_wlen(s) + 1) * sizeof(WCHAR);
}

static WCHAR *put_string(WCHAR **cursor, const WCHAR *s)
{
    WCHAR *start = *cursor;
    if (!s) s = L"";
    ui_wcopy(start, s);
    *cursor += ui_wlen(s) + 1;
    return start;
}

static void fill_package_id(PACKAGE_ID *id, const ui_package *pkg, WCHAR **cursor)
{
    id->reserved = 0;
    id->processorArchitecture = pkg->arch;
    id->version.Version = pkg->version.Version;
    id->name = put_string(cursor, pkg->name);
    id->publisher = put_string(cursor, pkg->publisher);
    id->resourceId = put_string(cursor, pkg->resource_id);
    id->publisherId = put_string(cursor, pkg->publisher_id);
}

static UINT32 package_id_bytes(const ui_package *pkg)
{
    return wbytes(pkg->name) + wbytes(pkg->publisher) + wbytes(pkg->resource_id) + wbytes(pkg->publisher_id);
}

/* which of our packages a PACKAGE_FILTER_* mask selects */
static UINT32 select_packages(UINT32 flags, const ui_package **out, const ui_package *only)
{
    UINT32 filter = flags & (PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT | PACKAGE_FILTER_RESOURCE |
                             PACKAGE_FILTER_BUNDLE | PACKAGE_FILTER_OPTIONAL);
    BOOL all = filter == 0;
    UINT32 i, n = 0;

    if (only && only != &g_pkg[0])
    {
        if (all || (filter & (PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT))) out[n++] = only;
        return n;
    }
    if (all || (filter & (PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT))) out[n++] = &g_pkg[0];
    if (all || (filter & PACKAGE_FILTER_DIRECT))
        for (i = 1; i < g_pkg_count; i++) out[n++] = &g_pkg[i];
    return n;
}

static LONG fill_package_info(UINT32 flags, const ui_package *only, UINT32 *buffer_length, BYTE *buffer, UINT32 *count)
{
    const ui_package *list[UI_MAX_PACKAGES];
    UINT32 i, n, need;
    PACKAGE_INFO *info;
    WCHAR *cursor;

    if (!buffer_length) return ERROR_INVALID_PARAMETER;
    n = select_packages(flags, list, only);
    need = n * sizeof(PACKAGE_INFO);
    for (i = 0; i < n; i++)
        need += wbytes(g_path) + wbytes(list[i]->full_name) + wbytes(list[i]->family_name) + package_id_bytes(list[i]);

    if (!buffer || *buffer_length < need)
    {
        *buffer_length = need;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    info = (PACKAGE_INFO *)buffer;
    cursor = (WCHAR *)(buffer + n * sizeof(PACKAGE_INFO));
    for (i = 0; i < n; i++)
    {
        info[i].reserved = 0;
        info[i].flags = list[i]->flags;
        info[i].path = put_string(&cursor, g_path);
        info[i].packageFullName = put_string(&cursor, list[i]->full_name);
        info[i].packageFamilyName = put_string(&cursor, list[i]->family_name);
        fill_package_id(&info[i].packageId, list[i], &cursor);
    }
    *buffer_length = need;
    if (count) *count = n;
    return ERROR_SUCCESS;
}

static const ui_package *find_by_full_name(const WCHAR *full_name)
{
    UINT32 i;
    for (i = 0; i < g_pkg_count; i++)
        if (ui_wieq(full_name, g_pkg[i].full_name)) return &g_pkg[i];
    return NULL;
}

static const ui_package *find_by_family_name(const WCHAR *family_name)
{
    UINT32 i;
    for (i = 0; i < g_pkg_count; i++)
        if (ui_wieq(family_name, g_pkg[i].family_name)) return &g_pkg[i];
    return NULL;
}

static const ui_package *find_by_id(const PACKAGE_ID *id)
{
    UINT32 i;
    for (i = 0; i < g_pkg_count; i++)
    {
        const ui_package *pkg = &g_pkg[i];
        if (!ui_wieq(id->name, pkg->name)) continue;
        if (id->publisherId && id->publisherId[0] && !ui_wieq(id->publisherId, pkg->publisher_id)) continue;
        if (!id->publisherId && id->publisher && !ui_wieq(id->publisher, pkg->publisher)) continue;
        if (id->version.Version && id->version.Version != pkg->version.Version) continue;
        return pkg;
    }
    return NULL;
}

static BOOL valid_reference(PACKAGE_INFO_REFERENCE ref)
{
    const ui_package *p = ref.reserved;
    return g_ready && p >= &g_pkg[0] && p < &g_pkg[g_pkg_count];
}

static BOOL is_current_process(HANDLE process)
{
    if (process == GetCurrentProcess()) return TRUE;
    if (!process) return FALSE;
    return GetProcessId(process) == GetCurrentProcessId();
}

/* ------------------------------------------------------------------------ */
/* the replacement implementations                                           */

LONG WINAPI ui_GetCurrentPackageInfo(UINT32 flags, UINT32 *buffer_length, BYTE *buffer, UINT32 *count)
{
    LONG ret = g_ready ? fill_package_info(flags, NULL, buffer_length, buffer, count) : APPMODEL_ERROR_NO_PACKAGE;
    ui_trace("GetCurrentPackageInfo(flags=0x%x, len=%p, buffer=%p, count=%p) -> %u %s (len=%u entries=%u)",
             flags, buffer_length, buffer, count, ret, ui_errname(ret), buffer_length ? *buffer_length : 0,
             count && ret == ERROR_SUCCESS ? *count : 0);
    return ret;
}

LONG WINAPI ui_GetCurrentPackageFullName(UINT32 *length, WCHAR *name)
{
    LONG ret = g_ready ? out_string(length, name, g_pkg[0].full_name) : APPMODEL_ERROR_NO_PACKAGE;
    ui_trace("GetCurrentPackageFullName(len=%p, buf=%p) -> %u %s (len=%u)", length, name, ret, ui_errname(ret), length ? *length : 0);
    return ret;
}

LONG WINAPI ui_GetCurrentPackageFamilyName(UINT32 *length, WCHAR *name)
{
    LONG ret = g_ready ? out_string(length, name, g_pkg[0].family_name) : APPMODEL_ERROR_NO_PACKAGE;
    ui_trace("GetCurrentPackageFamilyName(len=%p, buf=%p) -> %u %s (len=%u)", length, name, ret, ui_errname(ret), length ? *length : 0);
    return ret;
}

LONG WINAPI ui_GetCurrentPackagePath(UINT32 *length, WCHAR *path)
{
    LONG ret = g_ready ? out_string(length, path, g_path) : APPMODEL_ERROR_NO_PACKAGE;
    ui_trace("GetCurrentPackagePath(len=%p, buf=%p) -> %u %s (len=%u)", length, path, ret, ui_errname(ret), length ? *length : 0);
    return ret;
}

LONG WINAPI ui_GetCurrentApplicationUserModelId(UINT32 *length, WCHAR *id)
{
    LONG ret = g_ready ? out_string(length, id, g_aumid) : APPMODEL_ERROR_NO_APPLICATION;
    ui_trace("GetCurrentApplicationUserModelId(len=%p, buf=%p) -> %u %s (len=%u)", length, id, ret, ui_errname(ret), length ? *length : 0);
    return ret;
}

static LONG package_id_out(const ui_package *pkg, UINT32 *buffer_length, BYTE *buffer)
{
    UINT32 need;
    WCHAR *cursor;

    if (!buffer_length) return ERROR_INVALID_PARAMETER;
    need = sizeof(PACKAGE_ID) + package_id_bytes(pkg);
    if (!buffer || *buffer_length < need)
    {
        *buffer_length = need;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    cursor = (WCHAR *)(buffer + sizeof(PACKAGE_ID));
    fill_package_id((PACKAGE_ID *)buffer, pkg, &cursor);
    *buffer_length = need;
    return ERROR_SUCCESS;
}

LONG WINAPI ui_GetCurrentPackageId(UINT32 *buffer_length, BYTE *buffer)
{
    LONG ret = g_ready ? package_id_out(&g_pkg[0], buffer_length, buffer) : APPMODEL_ERROR_NO_PACKAGE;
    ui_trace("GetCurrentPackageId(len=%p, buf=%p) -> %u %s (len=%u)", buffer_length, buffer, ret, ui_errname(ret), buffer_length ? *buffer_length : 0);
    return ret;
}

LONG WINAPI ui_GetPackageFullName(HANDLE process, UINT32 *length, WCHAR *name)
{
    LONG ret;
    if (!length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !is_current_process(process)) ret = APPMODEL_ERROR_NO_PACKAGE;
    else ret = out_string(length, name, g_pkg[0].full_name);
    ui_trace("GetPackageFullName(process=%p, len=%p, buf=%p) -> %u %s", process, length, name, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetPackageFamilyName(HANDLE process, UINT32 *length, WCHAR *name)
{
    LONG ret;
    if (!length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !is_current_process(process)) ret = APPMODEL_ERROR_NO_PACKAGE;
    else ret = out_string(length, name, g_pkg[0].family_name);
    ui_trace("GetPackageFamilyName(process=%p, len=%p, buf=%p) -> %u %s", process, length, name, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetApplicationUserModelId(HANDLE process, UINT32 *length, WCHAR *id)
{
    LONG ret;
    if (!length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !is_current_process(process)) ret = APPMODEL_ERROR_NO_APPLICATION;
    else ret = out_string(length, id, g_aumid);
    ui_trace("GetApplicationUserModelId(process=%p, len=%p, buf=%p) -> %u %s", process, length, id, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetPackageId(HANDLE process, UINT32 *buffer_length, BYTE *buffer)
{
    LONG ret;
    if (!buffer_length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !is_current_process(process)) ret = APPMODEL_ERROR_NO_PACKAGE;
    else ret = package_id_out(&g_pkg[0], buffer_length, buffer);
    ui_trace("GetPackageId(process=%p, len=%p, buf=%p) -> %u %s", process, buffer_length, buffer, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetPackagePath(const PACKAGE_ID *id, UINT32 reserved, UINT32 *length, WCHAR *path)
{
    LONG ret;
    const ui_package *pkg;
    (void)reserved;
    if (!id || !length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !(pkg = find_by_id(id))) ret = ERROR_NOT_FOUND;
    else ret = out_string(length, path, g_path);
    ui_trace("GetPackagePath(id=%p name=%S, len=%p, buf=%p) -> %u %s", id, id ? id->name : NULL, length, path, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetPackagePathByFullName(const WCHAR *full_name, UINT32 *length, WCHAR *path)
{
    LONG ret;
    if (!full_name || !length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !find_by_full_name(full_name)) ret = ERROR_NOT_FOUND;
    else ret = out_string(length, path, g_path);
    ui_trace("GetPackagePathByFullName(%S, len=%p, buf=%p) -> %u %s", full_name, length, path, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_GetStagedPackagePathByFullName(const WCHAR *full_name, UINT32 *length, WCHAR *path)
{
    LONG ret;
    if (!full_name || !length) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !find_by_full_name(full_name)) ret = ERROR_NOT_FOUND;
    else ret = out_string(length, path, g_path);
    ui_trace("GetStagedPackagePathByFullName(%S, len=%p, buf=%p) -> %u %s", full_name, length, path, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_OpenPackageInfoByFullName(const WCHAR *full_name, UINT32 reserved, PACKAGE_INFO_REFERENCE *ref)
{
    LONG ret;
    const ui_package *pkg = NULL;
    (void)reserved;
    if (!full_name || !ref) ret = ERROR_INVALID_PARAMETER;
    else if (!g_ready || !(pkg = find_by_full_name(full_name))) ret = ERROR_NOT_FOUND;
    else { ref->reserved = (void *)pkg; ret = ERROR_SUCCESS; }
    ui_trace("OpenPackageInfoByFullName(%S, ref=%p) -> %u %s (descriptor %p)", full_name, ref, ret, ui_errname(ret), (const void *)pkg);
    return ret;
}

LONG WINAPI ui_GetPackageInfo(PACKAGE_INFO_REFERENCE ref, UINT32 flags, UINT32 *buffer_length, BYTE *buffer, UINT32 *count)
{
    LONG ret;
    if (!valid_reference(ref) || !buffer_length) ret = ERROR_INVALID_PARAMETER;
    else ret = fill_package_info(flags, ref.reserved, buffer_length, buffer, count);
    ui_trace("GetPackageInfo(ref=%p, flags=0x%x, len=%p, buffer=%p, count=%p) -> %u %s (len=%u)",
             ref.reserved, flags, buffer_length, buffer, count, ret, ui_errname(ret), buffer_length ? *buffer_length : 0);
    return ret;
}

LONG WINAPI ui_ClosePackageInfo(PACKAGE_INFO_REFERENCE ref)
{
    LONG ret = valid_reference(ref) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
    ui_trace("ClosePackageInfo(ref=%p) -> %u %s", ref.reserved, ret, ui_errname(ret));
    return ret;
}

static LONG packages_by_family(const WCHAR *family_name, UINT32 *count, WCHAR **full_names, UINT32 *buffer_length,
                               WCHAR *buffer, UINT32 *properties)
{
    const ui_package *pkg;
    UINT32 need;

    if (!family_name || !count || !buffer_length) return ERROR_INVALID_PARAMETER;
    pkg = g_ready ? find_by_family_name(family_name) : NULL;
    if (!pkg)
    {
        *count = 0;
        *buffer_length = 0;
        return ERROR_SUCCESS;
    }
    need = ui_wlen(pkg->full_name) + 1;
    if (*count < 1 || *buffer_length < need || !full_names || !buffer)
    {
        *count = 1;
        *buffer_length = need;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    ui_wcopy(buffer, pkg->full_name);
    full_names[0] = buffer;
    if (properties) properties[0] = (pkg->flags & PACKAGE_FILTER_DIRECT) ? PACKAGE_PROPERTY_FRAMEWORK : 0;
    *count = 1;
    *buffer_length = need;
    return ERROR_SUCCESS;
}

LONG WINAPI ui_GetPackagesByPackageFamily(const WCHAR *family_name, UINT32 *count, WCHAR **full_names,
                                          UINT32 *buffer_length, WCHAR *buffer)
{
    LONG ret = packages_by_family(family_name, count, full_names, buffer_length, buffer, NULL);
    ui_trace("GetPackagesByPackageFamily(%S, count=%p, names=%p, len=%p, buf=%p) -> %u %s (count=%u len=%u)",
             family_name, count, full_names, buffer_length, buffer, ret, ui_errname(ret),
             count ? *count : 0, buffer_length ? *buffer_length : 0);
    return ret;
}

LONG WINAPI ui_FindPackagesByPackageFamily(const WCHAR *family_name, UINT32 filters, UINT32 *count, WCHAR **full_names,
                                           UINT32 *buffer_length, WCHAR *buffer, UINT32 *properties)
{
    LONG ret = packages_by_family(family_name, count, full_names, buffer_length, buffer, properties);
    ui_trace("FindPackagesByPackageFamily(%S, filters=0x%x, count=%p, names=%p, len=%p, buf=%p, props=%p) -> %u %s (count=%u len=%u)",
             family_name, filters, count, full_names, buffer_length, buffer, properties, ret, ui_errname(ret),
             count ? *count : 0, buffer_length ? *buffer_length : 0);
    return ret;
}

/* --- pure string functions --- */

/* split "name_pubid" at the last underscore; returns FALSE when malformed */
static BOOL split_family(const WCHAR *family, UINT32 *name_len, const WCHAR **pubid)
{
    const WCHAR *last = NULL, *p;
    if (!family) return FALSE;
    for (p = family; *p; p++) if (*p == '_') last = p;
    if (!last || last == family || !last[1]) return FALSE;
    *name_len = (UINT32)(last - family);
    *pubid = last + 1;
    return TRUE;
}

LONG WINAPI ui_PackageFamilyNameFromFullName(const WCHAR *full_name, UINT32 *length, WCHAR *family_name)
{
    WCHAR tmp[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
    const WCHAR *first = NULL, *last = NULL, *p;
    UINT32 n, i, o = 0;
    LONG ret;

    if (!full_name || !length) ret = ERROR_INVALID_PARAMETER;
    else
    {
        for (p = full_name; *p; p++)
            if (*p == '_') { if (!first) first = p; last = p; }
        n = ui_wlen(full_name);
        if (!first || first == last || first == full_name || !last[1] || n > PACKAGE_FULL_NAME_MAX_LENGTH)
            ret = ERROR_INVALID_PARAMETER;
        else
        {
            for (i = 0; i < (UINT32)(first - full_name); i++) tmp[o++] = full_name[i];
            tmp[o++] = '_';
            for (p = last + 1; *p; p++) tmp[o++] = *p;
            tmp[o] = 0;
            ret = out_string(length, family_name, tmp);
        }
    }
    ui_trace("PackageFamilyNameFromFullName(%S, len=%p, buf=%p) -> %u %s", full_name, length, family_name, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_PackageFamilyNameFromId(const PACKAGE_ID *id, UINT32 *length, WCHAR *family_name)
{
    WCHAR pubid[14];
    const WCHAR *parts[3];
    WCHAR *tmp;
    LONG ret;

    if (!id || !length || !id->name || !id->name[0] || !(id->publisherId || id->publisher)) ret = ERROR_INVALID_PARAMETER;
    else
    {
        if (id->publisherId && id->publisherId[0]) ui_wcopy(pubid, ui_wlen(id->publisherId) == 13 ? id->publisherId : L"");
        else derive_publisher_id(id->publisher, pubid);
        if (!pubid[0]) ret = ERROR_INVALID_PARAMETER;
        else
        {
            parts[0] = id->name; parts[1] = L"_"; parts[2] = pubid;
            tmp = ui_wjoin(parts, 3);
            ret = tmp ? out_string(length, family_name, tmp) : ERROR_OUTOFMEMORY;
            ui_free(tmp);
        }
    }
    ui_trace("PackageFamilyNameFromId(id=%p name=%S, len=%p, buf=%p) -> %u %s", id, id ? id->name : NULL, length, family_name, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_PackageNameAndPublisherIdFromFamilyName(const WCHAR *family_name, UINT32 *name_length, WCHAR *name,
                                                       UINT32 *pubid_length, WCHAR *pubid)
{
    const WCHAR *pub;
    UINT32 name_len, need_name, need_pub, i;
    LONG ret;

    if (!family_name || !name_length || !pubid_length) ret = ERROR_INVALID_PARAMETER;
    else if (!split_family(family_name, &name_len, &pub)) ret = ERROR_INVALID_PARAMETER;
    else
    {
        need_name = name_len + 1;
        need_pub = ui_wlen(pub) + 1;
        if (!name || !pubid || *name_length < need_name || *pubid_length < need_pub)
        {
            *name_length = need_name;
            *pubid_length = need_pub;
            ret = ERROR_INSUFFICIENT_BUFFER;
        }
        else
        {
            for (i = 0; i < name_len; i++) name[i] = family_name[i];
            name[name_len] = 0;
            ui_wcopy(pubid, pub);
            *name_length = need_name;
            *pubid_length = need_pub;
            ret = ERROR_SUCCESS;
        }
    }
    ui_trace("PackageNameAndPublisherIdFromFamilyName(%S, nameLen=%p, name=%p, pubLen=%p, pub=%p) -> %u %s",
             family_name, name_length, name, pubid_length, pubid, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_FormatApplicationUserModelId(const WCHAR *family_name, const WCHAR *praid, UINT32 *length, WCHAR *aumid)
{
    const WCHAR *parts[3];
    WCHAR *tmp;
    LONG ret;

    if (!family_name || !praid || !length || !family_name[0] || !praid[0]) ret = ERROR_INVALID_PARAMETER;
    else
    {
        parts[0] = family_name; parts[1] = L"!"; parts[2] = praid;
        tmp = ui_wjoin(parts, 3);
        ret = tmp ? out_string(length, aumid, tmp) : ERROR_OUTOFMEMORY;
        ui_free(tmp);
    }
    ui_trace("FormatApplicationUserModelId(%S, %S, len=%p, buf=%p) -> %u %s", family_name, praid, length, aumid, ret, ui_errname(ret));
    return ret;
}

LONG WINAPI ui_ParseApplicationUserModelId(const WCHAR *aumid, UINT32 *family_length, WCHAR *family_name,
                                           UINT32 *praid_length, WCHAR *praid)
{
    const WCHAR *bang = NULL, *p;
    UINT32 fam_len, need_fam, need_praid, i;
    LONG ret;

    if (!aumid || !family_length || !praid_length) ret = ERROR_INVALID_PARAMETER;
    else
    {
        for (p = aumid; *p; p++) if (*p == '!') { bang = p; break; }
        if (!bang || bang == aumid || !bang[1]) ret = ERROR_INVALID_PARAMETER;
        else
        {
            fam_len = (UINT32)(bang - aumid);
            need_fam = fam_len + 1;
            need_praid = ui_wlen(bang + 1) + 1;
            if (!family_name || !praid || *family_length < need_fam || *praid_length < need_praid)
            {
                *family_length = need_fam;
                *praid_length = need_praid;
                ret = ERROR_INSUFFICIENT_BUFFER;
            }
            else
            {
                for (i = 0; i < fam_len; i++) family_name[i] = aumid[i];
                family_name[fam_len] = 0;
                ui_wcopy(praid, bang + 1);
                *family_length = need_fam;
                *praid_length = need_praid;
                ret = ERROR_SUCCESS;
            }
        }
    }
    ui_trace("ParseApplicationUserModelId(%S, famLen=%p, fam=%p, praidLen=%p, praid=%p) -> %u %s",
             aumid, family_length, family_name, praid_length, praid, ret, ui_errname(ret));
    return ret;
}

/* --- AppPolicy* (the process is a UWP app) --- */

static LONG app_policy(const char *name, HANDLE token, UINT32 *policy, UINT32 value)
{
    LONG ret;
    if (!policy) ret = ERROR_INVALID_PARAMETER;
    else { *policy = value; ret = ERROR_SUCCESS; }
    ui_trace("%s(token=%p, policy=%p) -> %u %s (value %u)", name, token, policy, ret, ui_errname(ret), value);
    return ret;
}

LONG WINAPI ui_AppPolicyGetWindowingModel(HANDLE token, AppPolicyWindowingModel *policy)
{
    return app_policy("AppPolicyGetWindowingModel", token, (UINT32 *)policy, AppPolicyWindowingModel_Universal);
}

LONG WINAPI ui_AppPolicyGetThreadInitializationType(HANDLE token, AppPolicyThreadInitializationType *policy)
{
    return app_policy("AppPolicyGetThreadInitializationType", token, (UINT32 *)policy, AppPolicyThreadInitializationType_InitializeWinRT);
}

LONG WINAPI ui_AppPolicyGetProcessTerminationMethod(HANDLE token, AppPolicyProcessTerminationMethod *policy)
{
    return app_policy("AppPolicyGetProcessTerminationMethod", token, (UINT32 *)policy, AppPolicyProcessTerminationMethod_TerminateProcess);
}

LONG WINAPI ui_AppPolicyGetShowDeveloperDiagnostic(HANDLE token, AppPolicyShowDeveloperDiagnostic *policy)
{
    return app_policy("AppPolicyGetShowDeveloperDiagnostic", token, (UINT32 *)policy, AppPolicyShowDeveloperDiagnostic_None);
}

LONG WINAPI ui_AppPolicyGetLifecycleManagement(HANDLE token, AppPolicyLifecycleManagement *policy)
{
    return app_policy("AppPolicyGetLifecycleManagement", token, (UINT32 *)policy, AppPolicyLifecycleManagement_Managed);
}

LONG WINAPI ui_AppPolicyGetCreateFileAccess(HANDLE token, AppPolicyCreateFileAccess *policy)
{
    return app_policy("AppPolicyGetCreateFileAccess", token, (UINT32 *)policy, AppPolicyCreateFileAccess_Full);
}

LONG WINAPI ui_AppPolicyGetClrCompat(HANDLE token, AppPolicyClrCompat *policy)
{
    /* appmodel.h: AppPolicyClrCompat_Universal == 2 */
    return app_policy("AppPolicyGetClrCompat", token, (UINT32 *)policy, AppPolicyClrCompat_Universal);
}

/* ------------------------------------------------------------------------ */
/* hook installation                                                         */

struct hook
{
    const char *name;
    void *replacement;
    BOOL app_policy;
    int state;            /* 0 = not tried, 1 = hooked, -1 = kernelbase lacks it, -2 = patch failed */
};

static struct hook g_hooks[] =
{
    { "GetCurrentPackageInfo",                  (void *)ui_GetCurrentPackageInfo,                  FALSE, 0 },
    { "GetCurrentPackageFullName",              (void *)ui_GetCurrentPackageFullName,              FALSE, 0 },
    { "GetCurrentPackageFamilyName",            (void *)ui_GetCurrentPackageFamilyName,            FALSE, 0 },
    { "GetCurrentPackagePath",                  (void *)ui_GetCurrentPackagePath,                  FALSE, 0 },
    { "GetCurrentPackageId",                    (void *)ui_GetCurrentPackageId,                    FALSE, 0 },
    { "GetCurrentApplicationUserModelId",       (void *)ui_GetCurrentApplicationUserModelId,       FALSE, 0 },
    { "GetPackageFullName",                     (void *)ui_GetPackageFullName,                     FALSE, 0 },
    { "GetPackageFamilyName",                   (void *)ui_GetPackageFamilyName,                   FALSE, 0 },
    { "GetApplicationUserModelId",              (void *)ui_GetApplicationUserModelId,              FALSE, 0 },
    { "GetPackageId",                           (void *)ui_GetPackageId,                           FALSE, 0 },
    { "GetPackagePath",                         (void *)ui_GetPackagePath,                         FALSE, 0 },
    { "GetPackagePathByFullName",               (void *)ui_GetPackagePathByFullName,               FALSE, 0 },
    { "GetStagedPackagePathByFullName",         (void *)ui_GetStagedPackagePathByFullName,         FALSE, 0 },
    { "OpenPackageInfoByFullName",              (void *)ui_OpenPackageInfoByFullName,              FALSE, 0 },
    { "GetPackageInfo",                         (void *)ui_GetPackageInfo,                         FALSE, 0 },
    { "ClosePackageInfo",                       (void *)ui_ClosePackageInfo,                       FALSE, 0 },
    { "GetPackagesByPackageFamily",             (void *)ui_GetPackagesByPackageFamily,             FALSE, 0 },
    { "FindPackagesByPackageFamily",            (void *)ui_FindPackagesByPackageFamily,            FALSE, 0 },
    { "PackageFamilyNameFromFullName",          (void *)ui_PackageFamilyNameFromFullName,          FALSE, 0 },
    { "PackageFamilyNameFromId",                (void *)ui_PackageFamilyNameFromId,                FALSE, 0 },
    { "PackageNameAndPublisherIdFromFamilyName",(void *)ui_PackageNameAndPublisherIdFromFamilyName,FALSE, 0 },
    { "FormatApplicationUserModelId",           (void *)ui_FormatApplicationUserModelId,           FALSE, 0 },
    { "ParseApplicationUserModelId",            (void *)ui_ParseApplicationUserModelId,            FALSE, 0 },
    /* PackageIdFromFullName / PackageFullNameFromId are real in Wine: not hooked. */
    { "AppPolicyGetWindowingModel",             (void *)ui_AppPolicyGetWindowingModel,             TRUE,  0 },
    { "AppPolicyGetThreadInitializationType",   (void *)ui_AppPolicyGetThreadInitializationType,   TRUE,  0 },
    { "AppPolicyGetProcessTerminationMethod",   (void *)ui_AppPolicyGetProcessTerminationMethod,   TRUE,  0 },
    { "AppPolicyGetShowDeveloperDiagnostic",    (void *)ui_AppPolicyGetShowDeveloperDiagnostic,    TRUE,  0 },
    { "AppPolicyGetLifecycleManagement",        (void *)ui_AppPolicyGetLifecycleManagement,        TRUE,  0 },
    { "AppPolicyGetCreateFileAccess",           (void *)ui_AppPolicyGetCreateFileAccess,           TRUE,  0 },
    { "AppPolicyGetClrCompat",                  (void *)ui_AppPolicyGetClrCompat,                  TRUE,  0 },
};

#define UI_HOOK_COUNT (sizeof(g_hooks) / sizeof(g_hooks[0]))

/* mov rax, imm64 ; jmp rax */
static BOOL patch_entry(void *target, const void *replacement)
{
    unsigned char code[12];
    unsigned char *dst = target;
    UINT64 addr = (UINT64)(ULONG_PTR)replacement;
    DWORD old = 0, dummy = 0;
    int i;

    code[0] = 0x48; code[1] = 0xB8;
    for (i = 0; i < 8; i++) code[2 + i] = (unsigned char)(addr >> (8 * i));
    code[10] = 0xFF; code[11] = 0xE0;

    if (!VirtualProtect(target, sizeof(code), PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    for (i = 0; i < 12; i++) dst[i] = code[i];
    VirtualProtect(target, sizeof(code), old, &dummy);
    FlushInstructionCache(GetCurrentProcess(), target, sizeof(code));
    return TRUE;
}

static void install_hooks(void)
{
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll");
    WCHAR env[32];
    BOOL desktop_policy;
    UINT32 i, hooked = 0, skipped = 0, failed = 0;
    char skipped_names[1024];
    UINT32 pos = 0;

    desktop_policy = GetEnvironmentVariableW(L"UWPSHIM_APPPOLICY", env, 32) && ui_wieq(env, L"desktop");
    if (desktop_policy) ui_trace("UWPSHIM_APPPOLICY=desktop: AppPolicy* left at Wine's defaults");

    if (!kernelbase)
    {
        ui_log("kernelbase.dll is not loaded?! no hooks installed");
        return;
    }

    skipped_names[0] = 0;
    for (i = 0; i < UI_HOOK_COUNT; i++)
    {
        struct hook *h = &g_hooks[i];
        FARPROC target;

        if (h->app_policy && desktop_policy) continue;
        target = GetProcAddress(kernelbase, h->name);
        if (!target)
        {
            const char *n = h->name;
            h->state = -1;
            skipped++;
            if (pos && pos < sizeof(skipped_names) - 2) { skipped_names[pos++] = ','; skipped_names[pos++] = ' '; }
            while (*n && pos < sizeof(skipped_names) - 1) skipped_names[pos++] = *n++;
            skipped_names[pos] = 0;
            continue;
        }
        if (patch_entry((void *)target, h->replacement))
        {
            h->state = 1;
            hooked++;
            ui_trace("hooked kernelbase.%s at %p -> %p", h->name, (void *)target, h->replacement);
        }
        else
        {
            h->state = -2;
            failed++;
            ui_log("could not patch kernelbase.%s at %p (error %u)", h->name, (void *)target, GetLastError());
        }
    }
    ui_log("package %S at %S: %u kernelbase functions hooked, %u failed, %u not exported by this kernelbase%s%s",
           g_pkg[0].full_name, g_path, hooked, failed, skipped, skipped ? ": " : "", skipped_names);
}

/* --- small status API, used by the tests (exported as uwpident_*) --- */

/* 1 = hooked, 0 = not hooked (kernelbase lacks it / disabled / patch failed), -1 = unknown name */
int WINAPI ui_is_hooked(const char *name)
{
    UINT32 i;
    if (!name) return -1;
    for (i = 0; i < UI_HOOK_COUNT; i++)
    {
        const char *a = g_hooks[i].name, *b = name;
        while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return g_hooks[i].state == 1;
    }
    return -1;
}

BOOL WINAPI ui_has_identity(void)
{
    return g_ready;
}


/* ------------------------------------------------------------------------ */
/* Wine 9 test-machine compatibility: combase stubs that abort the process.  */
/* Enabled only with UWPSHIM_WINE9COMPAT=1 (never needed on Wine 11).        */

static HRESULT WINAPI compat_SetRestrictedErrorInfo(void *info)
{
    (void)info;
    return S_OK;
}

/* IRestrictedErrorInfo, declared by hand (no CRT, no headers beyond windows.h) */
typedef struct IRestrictedErrorInfoVtbl_ {
    HRESULT (WINAPI *query_interface)(void *, const IID *, void **);
    ULONG   (WINAPI *add_ref)(void *);
    ULONG   (WINAPI *release)(void *);
    HRESULT (WINAPI *get_error_details)(void *, WCHAR **desc, HRESULT *err, WCHAR **restricted, WCHAR **sid);
    HRESULT (WINAPI *get_reference)(void *, WCHAR **);
} IRestrictedErrorInfoVtbl_;

static void WINAPI compat_RoFailFastWithErrorContext(HRESULT error)
{
    HMODULE combase = GetModuleHandleW(L"combase.dll");
    HRESULT (WINAPI *get_info)(void **) = combase ? (void *)GetProcAddress(combase, "GetRestrictedErrorInfo") : NULL;
    void *info = NULL;

    ui_log("RoFailFastWithErrorContext(0x%x): the application raised an unhandled WinRT exception", (unsigned)error);
    if (get_info && get_info(&info) == S_OK && info)
    {
        IRestrictedErrorInfoVtbl_ *vtbl = *(IRestrictedErrorInfoVtbl_ **)info;
        WCHAR *desc = NULL, *restricted = NULL, *sid = NULL;
        HRESULT err = 0;
        if (vtbl->get_error_details(info, &desc, &err, &restricted, &sid) == S_OK)
            ui_log("  error 0x%x, description \"%S\", restricted description \"%S\", capability sid \"%S\"",
                   (unsigned)err, desc, restricted, sid);
        vtbl->release(info);
    }
    else ui_log("  (no restricted error info available)");
    ui_log("  terminating the process (exit code 0x%x)", (unsigned)error);
    TerminateProcess(GetCurrentProcess(), (UINT)error);
}

/* RoUnregisterForApartmentShutdown: Wine (11 included) has it only as an unimplemented stub, which
 * ends the process when called ("unimplemented function combase.dll.RoUnregisterForApartmentShutdown,
 * aborting"), while its RoRegisterForApartmentShutdown is a stub that registers nothing and says
 * S_OK. The C++/CX runtime registers for every apartment it starts and unregisters when it's done -
 * Halo Wars 2 got there on an NVIDIA computer. With nothing ever registered, unregistering has
 * nothing to do: S_OK. */
static HRESULT WINAPI compat_RoUnregisterForApartmentShutdown(void *cookie)
{
    (void)cookie;
    return S_OK;
}

/* UWPSHIM_WINE9COMPAT=1        hook SetRestrictedErrorInfo (Wine 9 stub aborts) and RoFailFastWithErrorContext
 * UWPSHIM_WINE9COMPAT=failfast hook only RoFailFastWithErrorContext (Wine builds whose combase has it as an
 *                              unimplemented stub, e.g. some Wine 11.0 builds): logs the error context
 *                              instead of "unimplemented function combase.dll.RoFailFastWithErrorContext"
 * Both also hook RoUnregisterForApartmentShutdown (above). Unset: "failfast" under Wine, nothing on
 * Windows. */
static void install_wine9_compat_hooks(void)
{
    static const struct { const char *name; const void *fn; } hooks[] =
    {
        { "SetRestrictedErrorInfo", (const void *)compat_SetRestrictedErrorInfo },
        { "RoFailFastWithErrorContext", (const void *)compat_RoFailFastWithErrorContext },
        { "RoUnregisterForApartmentShutdown", (const void *)compat_RoUnregisterForApartmentShutdown },
    };
    HMODULE combase = GetModuleHandleW(L"combase.dll");
    WCHAR env[16];
    UINT32 i, first = 0;

    /* unset: "failfast" under Wine, nothing on Windows,
     * whose combase has both; "0" for neither */
    if (!GetEnvironmentVariableW(L"UWPSHIM_WINE9COMPAT", env, 16))
    {
        if (!ui_is_wine()) return;
        env[0] = 'f'; env[1] = 'a'; env[2] = 'i'; env[3] = 'l'; env[4] = 'f'; env[5] = 'a'; env[6] = 's'; env[7] = 't'; env[8] = 0;
    }
    if (env[0] == '0' && !env[1]) return;
    if (ui_wieq(env, L"failfast")) first = 1;
    if (!combase) combase = LoadLibraryW(L"combase.dll");
    if (!combase) { ui_log("wine9compat: combase.dll not loaded"); return; }
    for (i = first; i < sizeof(hooks) / sizeof(hooks[0]); i++)
    {
        void *target = (void *)GetProcAddress(combase, hooks[i].name);
        if (!target) { ui_log("wine9compat: combase.%s not exported", hooks[i].name); continue; }
        if (patch_entry(target, hooks[i].fn)) ui_trace("wine9compat: hooked combase.%s", hooks[i].name);
        else ui_log("wine9compat: failed to hook combase.%s", hooks[i].name);
    }
}

/* ------------------------------------------------------------------------ */
/* entry point (no CRT: this *is* the DLL entry)                             */

static void uwpident_init(void)
{
    WCHAR env[8];

    g_debug = GetEnvironmentVariableW(L"UWPSHIM_DEBUG", env, 8) != 0;
    g_stderr = GetStdHandle(STD_ERROR_HANDLE);
    log_open();
    log_platform();

    g_ready = load_identity();
    if (!g_ready) return;

    ui_trace("identity: full name %S, family %S, aumid %S, path %S, %u dependency package(s)",
             g_pkg[0].full_name, g_pkg[0].family_name, g_aumid, g_path, g_pkg_count - 1);
    install_hooks();
    install_wine9_compat_hooks();
    ui_activation_start();
    ui_bigreserve_start();
}

BOOL WINAPI DllMainCRTStartup(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
        uwpident_init();
    }
    return TRUE;
}
