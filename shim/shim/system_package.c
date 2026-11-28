/* uwpshim - Windows.ApplicationModel.Package (+ PackageId).
 *
 * The identity comes from AppxManifest.xml next to the exe (override with the
 * UWPSHIM_MANIFEST environment variable), parsed with a minimal XML scanner:
 * <Identity Name= Publisher= Version= ProcessorArchitecture= ResourceId=> and
 * <Properties><DisplayName/><PublisherDisplayName/><Description/></Properties>.
 * PublisherId is the 13-character Crockford base32 of the first 8 bytes of
 * SHA-256(UTF-16LE publisher string), as Windows computes it. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * SHA-256 (FIPS 180-4), self-contained so no extra import library is needed
 * ------------------------------------------------------------------------ */
struct sys_sha256
{
    UINT32 state[8];
    UINT64 length;
    BYTE buffer[64];
    UINT32 buffered;
};

static const UINT32 sys_sha256_k[64] =
{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sys_sha256_block(struct sys_sha256 *ctx, const BYTE *block)
{
    UINT32 w[64], a, b, c, d, e, f, g, h;
    int i;

    for (i = 0; i < 16; i++)
        w[i] = ((UINT32)block[i * 4] << 24) | ((UINT32)block[i * 4 + 1] << 16) | ((UINT32)block[i * 4 + 2] << 8) | block[i * 4 + 3];
    for (; i < 64; i++)
    {
        UINT32 s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        UINT32 s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = ctx->state[0]; b = ctx->state[1]; c = ctx->state[2]; d = ctx->state[3];
    e = ctx->state[4]; f = ctx->state[5]; g = ctx->state[6]; h = ctx->state[7];
    for (i = 0; i < 64; i++)
    {
        UINT32 s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        UINT32 ch = (e & f) ^ (~e & g);
        UINT32 t1 = h + s1 + ch + sys_sha256_k[i] + w[i];
        UINT32 s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        UINT32 maj = (a & b) ^ (a & c) ^ (b & c);
        UINT32 t2 = s0 + maj;
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sys_sha256_init(struct sys_sha256 *ctx)
{
    static const UINT32 init[8] =
    {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    memcpy(ctx->state, init, sizeof(init));
    ctx->length = 0;
    ctx->buffered = 0;
}

static void sys_sha256_update(struct sys_sha256 *ctx, const void *data, size_t size)
{
    const BYTE *p = data;
    ctx->length += size;
    while (size)
    {
        size_t n = 64 - ctx->buffered;
        if (n > size) n = size;
        memcpy(ctx->buffer + ctx->buffered, p, n);
        ctx->buffered += (UINT32)n;
        p += n;
        size -= n;
        if (ctx->buffered == 64)
        {
            sys_sha256_block(ctx, ctx->buffer);
            ctx->buffered = 0;
        }
    }
}

static void sys_sha256_final(struct sys_sha256 *ctx, BYTE digest[32])
{
    UINT64 bits = ctx->length * 8;
    BYTE pad = 0x80, zero = 0, len[8];
    int i;

    sys_sha256_update(ctx, &pad, 1);
    while (ctx->buffered != 56) sys_sha256_update(ctx, &zero, 1);
    for (i = 0; i < 8; i++) len[i] = (BYTE)(bits >> (56 - i * 8));
    sys_sha256_update(ctx, len, 8);
    for (i = 0; i < 8; i++)
    {
        digest[i * 4] = (BYTE)(ctx->state[i] >> 24);
        digest[i * 4 + 1] = (BYTE)(ctx->state[i] >> 16);
        digest[i * 4 + 2] = (BYTE)(ctx->state[i] >> 8);
        digest[i * 4 + 3] = (BYTE)ctx->state[i];
    }
}

void sys_sha256(const void *data, size_t size, BYTE digest[32])
{
    struct sys_sha256 ctx;
    sys_sha256_init(&ctx);
    sys_sha256_update(&ctx, data, size);
    sys_sha256_final(&ctx, digest);
}

/* First 8 bytes of SHA-256(UTF-16LE publisher) -> 65 bits -> 13 Crockford base32 chars. */
static void sys_publisher_id(const WCHAR *publisher, WCHAR out[14])
{
    static const WCHAR alphabet[] = L"0123456789abcdefghjkmnpqrstvwxyz";
    BYTE digest[32];
    UINT64 value = 0;
    int i;

    sys_sha256(publisher, wcslen(publisher) * sizeof(WCHAR), digest);
    for (i = 0; i < 8; i++) value = (value << 8) | digest[i];
    /* 64 bits followed by a 0 bit, 5 bits per character, most significant first */
    for (i = 0; i < 13; i++)
    {
        int shift = 59 - i * 5; /* value bit of the group's least significant bit */
        UINT32 group;
        if (shift >= 0) group = (UINT32)((value >> shift) & 0x1f);
        else group = (UINT32)((value << -shift) & 0x1f); /* last group: 4 bits + the trailing 0 */
        out[i] = alphabet[group];
    }
    out[13] = 0;
}

/* ------------------------------------------------------------------------
 * Manifest
 * ------------------------------------------------------------------------ */
struct sys_manifest
{
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *version;
    WCHAR *architecture;
    WCHAR *resource_id;
    WCHAR *display_name;
    WCHAR *publisher_display_name;
    WCHAR *description;
    WCHAR publisher_id[14];
    WCHAR *family_name;
    WCHAR *full_name;
    PackageVersion version_parts;
    ProcessorArchitecture arch;
    WCHAR *local_state;
    BOOL parsed;
};

static struct sys_manifest sys_manifest;

/* value of attribute `attr` of the first `<element ...>` tag, malloc'd (NULL when absent) */
static WCHAR *manifest_attribute(const WCHAR *xml, const WCHAR *element, const WCHAR *attr)
{
    WCHAR tag[64];
    const WCHAR *p, *end, *a;
    size_t attr_len = wcslen(attr);

    swprintf(tag, ARRAY_SIZE(tag), L"<%ls", element);
    for (p = wcsstr(xml, tag); p; p = wcsstr(p + 1, tag))
    {
        WCHAR next = p[wcslen(tag)];
        if (next != ' ' && next != '\t' && next != '\r' && next != '\n' && next != '/' && next != '>') continue;
        if (!(end = wcschr(p, '>'))) return NULL;
        for (a = p + wcslen(tag); a < end; a++)
        {
            if ((a[-1] == ' ' || a[-1] == '\t' || a[-1] == '\r' || a[-1] == '\n') && !wcsncmp(a, attr, attr_len)
                && a[attr_len] == '=' && (a[attr_len + 1] == '"' || a[attr_len + 1] == '\''))
            {
                WCHAR quote = a[attr_len + 1];
                const WCHAR *start = a + attr_len + 2, *close = wcschr(start, quote);
                WCHAR *value;
                if (!close) return NULL;
                if (!(value = malloc((close - start + 1) * sizeof(WCHAR)))) return NULL;
                memcpy(value, start, (close - start) * sizeof(WCHAR));
                value[close - start] = 0;
                return value;
            }
        }
        return NULL;
    }
    return NULL;
}

/* text content of the first `<element>...</element>`, malloc'd (NULL when absent) */
static WCHAR *manifest_element_text(const WCHAR *xml, const WCHAR *element)
{
    WCHAR tag[64], close_tag[64];
    const WCHAR *p, *start, *end;
    WCHAR *value;

    swprintf(tag, ARRAY_SIZE(tag), L"<%ls", element);
    swprintf(close_tag, ARRAY_SIZE(close_tag), L"</%ls>", element);
    for (p = wcsstr(xml, tag); p; p = wcsstr(p + 1, tag))
    {
        WCHAR next = p[wcslen(tag)];
        if (next != '>' && next != ' ' && next != '\t' && next != '\r' && next != '\n') continue;
        if (!(start = wcschr(p, '>'))) return NULL;
        if (start[-1] == '/') return sys_wide_dup(L"");
        start++;
        if (!(end = wcsstr(start, close_tag))) return NULL;
        while (start < end && (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n')) start++;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
        if (!(value = malloc((end - start + 1) * sizeof(WCHAR)))) return NULL;
        memcpy(value, start, (end - start) * sizeof(WCHAR));
        value[end - start] = 0;
        return value;
    }
    return NULL;
}

static void manifest_parse_version(const WCHAR *version, PackageVersion *parts)
{
    UINT32 v[4] = { 0, 0, 0, 0 };
    const WCHAR *p = version;
    int i;

    for (i = 0; i < 4 && *p; i++)
    {
        v[i] = (UINT32)wcstoul(p, (WCHAR **)&p, 10);
        if (*p == '.') p++;
        else break;
    }
    parts->Major = (UINT16)v[0];
    parts->Minor = (UINT16)v[1];
    parts->Build = (UINT16)v[2];
    parts->Revision = (UINT16)v[3];
}

static void sys_manifest_load(void)
{
    struct sys_manifest *m = &sys_manifest;
    WCHAR path[MAX_PATH];
    BYTE *data = NULL;
    UINT32 size = 0;
    WCHAR *xml = NULL;
    HRESULT hr;

    if (m->parsed) return;
    EnterCriticalSection(&uwpshim_cs);
    if (m->parsed)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return;
    }

    if (!GetEnvironmentVariableW(L"UWPSHIM_MANIFEST", path, ARRAY_SIZE(path)))
        swprintf(path, ARRAY_SIZE(path), L"%ls\\AppxManifest.xml", sys_exe_directory());
    hr = sys_read_file(path, &data, &size);
    if (SUCCEEDED(hr))
    {
        /* UTF-8 (with or without BOM) or UTF-16LE with BOM */
        if (size >= 2 && data[0] == 0xff && data[1] == 0xfe)
        {
            xml = malloc(size);
            if (xml)
            {
                memcpy(xml, data + 2, size - 2);
                xml[(size - 2) / sizeof(WCHAR)] = 0;
            }
        }
        else if (size >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf)
            xml = sys_utf8_to_wide((const char *)data + 3, size - 3);
        else
            xml = sys_utf8_to_wide((const char *)data, size);
        free(data);
        TRACE("parsed %ls (%u bytes)\n", path, size);
    }
    else
        WARN("cannot read %ls (hr %#lx), using fallback identity\n", path, (unsigned long)hr);

    if (xml)
    {
        m->name = manifest_attribute(xml, L"Identity", L"Name");
        m->publisher = manifest_attribute(xml, L"Identity", L"Publisher");
        m->version = manifest_attribute(xml, L"Identity", L"Version");
        m->architecture = manifest_attribute(xml, L"Identity", L"ProcessorArchitecture");
        m->resource_id = manifest_attribute(xml, L"Identity", L"ResourceId");
        m->display_name = manifest_element_text(xml, L"DisplayName");
        m->publisher_display_name = manifest_element_text(xml, L"PublisherDisplayName");
        m->description = manifest_element_text(xml, L"Description");
        free(xml);
    }
    if (!m->name)
    {
        WCHAR exe[MAX_PATH], *base, *dot;
        DWORD len = GetModuleFileNameW(NULL, exe, ARRAY_SIZE(exe));
        if (!len || len >= ARRAY_SIZE(exe)) wcscpy(exe, L"App");
        for (base = exe + wcslen(exe); base > exe && base[-1] != '\\' && base[-1] != '/'; base--) ;
        if ((dot = wcsrchr(base, '.'))) *dot = 0;
        m->name = sys_wide_dup(*base ? base : L"App");
    }
    if (!m->publisher) m->publisher = sys_wide_dup(L"CN=uwpshim");
    if (!m->version) m->version = sys_wide_dup(L"1.0.0.0");
    if (!m->architecture) m->architecture = sys_wide_dup(L"x64");
    if (!m->resource_id) m->resource_id = sys_wide_dup(L"");
    if (!m->display_name) m->display_name = sys_wide_dup(m->name);
    if (!m->publisher_display_name) m->publisher_display_name = sys_wide_dup(m->publisher);
    if (!m->description) m->description = sys_wide_dup(L"");

    manifest_parse_version(m->version, &m->version_parts);
    if (!_wcsicmp(m->architecture, L"x64")) m->arch = ProcessorArchitecture_X64;
    else if (!_wcsicmp(m->architecture, L"x86")) m->arch = ProcessorArchitecture_X86;
    else if (!_wcsicmp(m->architecture, L"arm")) m->arch = ProcessorArchitecture_Arm;
    else if (!_wcsicmp(m->architecture, L"arm64")) m->arch = ProcessorArchitecture_Arm64;
    else if (!_wcsicmp(m->architecture, L"neutral")) m->arch = ProcessorArchitecture_Neutral;
    else m->arch = ProcessorArchitecture_Unknown;
    sys_publisher_id(m->publisher, m->publisher_id);
    {
        size_t len = wcslen(m->name) + 1 + 13 + 1;
        if ((m->family_name = malloc(len * sizeof(WCHAR))))
            swprintf(m->family_name, len, L"%ls_%ls", m->name, m->publisher_id);
        len = wcslen(m->name) + 1 + wcslen(m->version) + 1 + wcslen(m->architecture) + 1 + wcslen(m->resource_id) + 1 + 13 + 1;
        if ((m->full_name = malloc(len * sizeof(WCHAR))))
            swprintf(m->full_name, len, L"%ls_%ls_%ls_%ls_%ls", m->name, m->version, m->architecture, m->resource_id, m->publisher_id);
    }
    TRACE("identity: name %ls, publisher %ls, version %ls, family %ls, full %ls\n", m->name, m->publisher, m->version,
          m->family_name ? m->family_name : L"?", m->full_name ? m->full_name : L"?");
    m->parsed = TRUE;
    LeaveCriticalSection(&uwpshim_cs);
}

const WCHAR *sys_package_name(void)
{
    sys_manifest_load();
    return sys_manifest.name;
}

const WCHAR *sys_package_family_name(void)
{
    sys_manifest_load();
    return sys_manifest.family_name ? sys_manifest.family_name : sys_manifest.name;
}

const WCHAR *sys_package_publisher_id(void)
{
    sys_manifest_load();
    return sys_manifest.publisher_id;
}

const WCHAR *sys_package_local_state(void)
{
    struct sys_manifest *m = &sys_manifest;

    sys_manifest_load();
    EnterCriticalSection(&uwpshim_cs);
    if (!m->local_state)
    {
        WCHAR base[MAX_PATH], *path;
        DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", base, ARRAY_SIZE(base));
        if (!len || len >= ARRAY_SIZE(base))
        {
            len = GetEnvironmentVariableW(L"USERPROFILE", base, ARRAY_SIZE(base));
            if (!len || len >= ARRAY_SIZE(base)) wcscpy(base, L"C:\\users\\default");
            wcscat(base, L"\\AppData\\Local");
        }
        len = (DWORD)(wcslen(base) + 10 + wcslen(sys_package_family_name()) + 12);
        if ((path = malloc(len * sizeof(WCHAR))))
        {
            swprintf(path, len, L"%ls\\Packages\\%ls\\LocalState", base, sys_package_family_name());
            if (FAILED(sys_create_directory_tree(path)))
            {
                WARN("cannot create %ls\n", path);
                free(path);
                path = NULL;
            }
            else TRACE("LocalState %ls\n", path);
        }
        m->local_state = path;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return m->local_state;
}

/* ------------------------------------------------------------------------
 * PackageId
 * ------------------------------------------------------------------------ */
struct sys_packageid
{
    IPackageId IPackageId_iface;
    LONG ref;
};

static const struct iface_entry sys_packageid_ifaces[] =
{
    IFACE_ENTRY(struct sys_packageid, IPackageId),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_packageid, IPackageId, struct sys_packageid, sys_packageid_ifaces,
                            L"Windows.ApplicationModel.PackageId", STATIC_OBJECT_DESTROY)

static HRESULT sys_packageid_string(const WCHAR *str, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(str ? str : L"", value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_Name(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.name, value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_Version(IPackageId *iface, PackageVersion *value)
{
    if (!value) return E_POINTER;
    sys_manifest_load();
    *value = sys_manifest.version_parts;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_Architecture(IPackageId *iface, ProcessorArchitecture *value)
{
    if (!value) return E_POINTER;
    sys_manifest_load();
    *value = sys_manifest.arch;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_ResourceId(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.resource_id, value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_Publisher(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.publisher, value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_PublisherId(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.publisher_id, value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_FullName(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.full_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_packageid_get_FamilyName(IPackageId *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.family_name, value);
}

static const IPackageIdVtbl sys_packageid_vtbl =
{
    sys_packageid_QueryInterface,
    sys_packageid_AddRef,
    sys_packageid_Release,
    sys_packageid_GetIids,
    sys_packageid_GetRuntimeClassName,
    sys_packageid_GetTrustLevel,
    sys_packageid_get_Name,
    sys_packageid_get_Version,
    sys_packageid_get_Architecture,
    sys_packageid_get_ResourceId,
    sys_packageid_get_Publisher,
    sys_packageid_get_PublisherId,
    sys_packageid_get_FullName,
    sys_packageid_get_FamilyName,
};

static struct sys_packageid sys_packageid_object = { { &sys_packageid_vtbl }, 1 };

/* ------------------------------------------------------------------------
 * Package (IPackage, IPackage2, IPackage3) - the Current singleton
 * ------------------------------------------------------------------------ */
struct sys_package
{
    IPackage IPackage_iface;
    IPackage2 IPackage2_iface;
    IPackage3 IPackage3_iface;
    IPackage4 IPackage4_iface;
    LONG ref;
};

static const struct iface_entry sys_package_ifaces[] =
{
    IFACE_ENTRY(struct sys_package, IPackage),
    IFACE_ENTRY(struct sys_package, IPackage2),
    IFACE_ENTRY(struct sys_package, IPackage3),
    IFACE_ENTRY(struct sys_package, IPackage4),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_package, IPackage, struct sys_package, sys_package_ifaces,
                            L"Windows.ApplicationModel.Package", STATIC_OBJECT_DESTROY)
DEFINE_IINSPECTABLE(sys_package2, IPackage2, struct sys_package, IPackage_iface)
DEFINE_IINSPECTABLE(sys_package3, IPackage3, struct sys_package, IPackage_iface)
DEFINE_IINSPECTABLE(sys_package4, IPackage4, struct sys_package, IPackage_iface)

static HRESULT STDMETHODCALLTYPE sys_package_get_Id(IPackage *iface, IPackageId **value)
{
    if (!value) return E_POINTER;
    *value = &sys_packageid_object.IPackageId_iface;
    IPackageId_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package_get_InstalledLocation(IPackage *iface, IStorageFolder **value)
{
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!uwpshim_storage_create_folder)
    {
        FIXME("storage group not linked (uwpshim_storage_create_folder), returning E_NOTIMPL\n");
        return E_NOTIMPL;
    }
    hr = uwpshim_storage_create_folder(sys_exe_directory(), value);
    TRACE("%ls -> %p, hr %#lx\n", sys_exe_directory(), *value, (unsigned long)hr);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_package_get_IsFramework(IPackage *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package_get_Dependencies(IPackage *iface, IVectorView_Package **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_vector_create(&sys_vector_type_package, NULL, 0, (ISysVector **)value);
}

static const IPackageVtbl sys_package_vtbl =
{
    sys_package_QueryInterface,
    sys_package_AddRef,
    sys_package_Release,
    sys_package_GetIids,
    sys_package_GetRuntimeClassName,
    sys_package_GetTrustLevel,
    sys_package_get_Id,
    sys_package_get_InstalledLocation,
    sys_package_get_IsFramework,
    sys_package_get_Dependencies,
};

static HRESULT STDMETHODCALLTYPE sys_package2_get_DisplayName(IPackage2 *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.display_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_PublisherDisplayName(IPackage2 *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.publisher_display_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_Description(IPackage2 *iface, HSTRING *value)
{
    sys_manifest_load();
    return sys_packageid_string(sys_manifest.description, value);
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_Logo(IPackage2 *iface, IUriRuntimeClass **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_IsResourcePackage(IPackage2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_IsBundle(IPackage2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package2_get_IsDevelopmentMode(IPackage2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IPackage2Vtbl sys_package2_vtbl =
{
    sys_package2_QueryInterface,
    sys_package2_AddRef,
    sys_package2_Release,
    sys_package2_GetIids,
    sys_package2_GetRuntimeClassName,
    sys_package2_GetTrustLevel,
    sys_package2_get_DisplayName,
    sys_package2_get_PublisherDisplayName,
    sys_package2_get_Description,
    sys_package2_get_Logo,
    sys_package2_get_IsResourcePackage,
    sys_package2_get_IsBundle,
    sys_package2_get_IsDevelopmentMode,
};

static HRESULT STDMETHODCALLTYPE sys_package3_get_Status(IPackage3 *iface, IPackageStatus **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_package3_get_InstalledDate(IPackage3 *iface, DateTime *value)
{
    WCHAR exe[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA attrs;
    FILETIME ft;

    if (!value) return E_POINTER;
    if (GetModuleFileNameW(NULL, exe, ARRAY_SIZE(exe)) && GetFileAttributesExW(exe, GetFileExInfoStandard, &attrs))
        ft = attrs.ftCreationTime;
    else
        GetSystemTimeAsFileTime(&ft);
    value->UniversalTime = ((INT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package3_GetAppListEntriesAsync(IPackage3 *iface, IAsyncOperation_IVectorView_AppListEntry **operation)
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IPackage3Vtbl sys_package3_vtbl =
{
    sys_package3_QueryInterface,
    sys_package3_AddRef,
    sys_package3_Release,
    sys_package3_GetIids,
    sys_package3_GetRuntimeClassName,
    sys_package3_GetTrustLevel,
    sys_package3_get_Status,
    sys_package3_get_InstalledDate,
    sys_package3_GetAppListEntriesAsync,
};

/* IPackage4 (Windows 10 1703): a Store-signed, non-optional package whose content verifies */
static HRESULT STDMETHODCALLTYPE sys_package4_get_SignatureKind(IPackage4 *iface, PackageSignatureKind *value)
{
    if (!value) return E_POINTER;
    *value = PackageSignatureKind_Store;
    TRACE("-> Store\n");
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package4_get_IsOptional(IPackage4 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_package4_VerifyContentIntegrityAsync(IPackage4 *iface, void **operation)
{
    TRACE("-> true\n");
    return sys_async_boolean(&IID___FIAsyncOperation_1_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, TRUE, operation);
}

static const IPackage4Vtbl sys_package4_vtbl =
{
    sys_package4_QueryInterface,
    sys_package4_AddRef,
    sys_package4_Release,
    sys_package4_GetIids,
    sys_package4_GetRuntimeClassName,
    sys_package4_GetTrustLevel,
    sys_package4_get_SignatureKind,
    sys_package4_get_IsOptional,
    sys_package4_VerifyContentIntegrityAsync,
};

static struct sys_package sys_package_object =
{
    { &sys_package_vtbl },
    { &sys_package2_vtbl },
    { &sys_package3_vtbl },
    { &sys_package4_vtbl },
    1,
};

/* --- Package factory: IActivationFactory + IPackageStatics --- */
struct sys_package_factory
{
    IActivationFactory IActivationFactory_iface;
    IPackageStatics IPackageStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_package_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_package_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_package_factory, IPackageStatics),
};

SYS_DEFINE_FACTORY(sys_package, struct sys_package_factory, sys_package_factory_ifaces,
                   L"Windows.ApplicationModel.Package", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_package_statics, IPackageStatics, struct sys_package_factory)

static HRESULT STDMETHODCALLTYPE sys_package_statics_get_Current(IPackageStatics *iface, IPackage **value)
{
    if (!value) return E_POINTER;
    sys_manifest_load();
    *value = &sys_package_object.IPackage_iface;
    IPackage_AddRef(*value);
    TRACE("-> %p\n", *value);
    return S_OK;
}

static const IPackageStaticsVtbl sys_package_statics_vtbl =
{
    sys_package_statics_QueryInterface,
    sys_package_statics_AddRef,
    sys_package_statics_Release,
    sys_package_statics_GetIids,
    sys_package_statics_GetRuntimeClassName,
    sys_package_statics_GetTrustLevel,
    sys_package_statics_get_Current,
};

static struct sys_package_factory sys_package_factory_object =
{
    { &sys_package_factory_vtbl },
    { &sys_package_statics_vtbl },
    1,
};
IActivationFactory *sys_package_factory = &sys_package_factory_object.IActivationFactory_iface;
