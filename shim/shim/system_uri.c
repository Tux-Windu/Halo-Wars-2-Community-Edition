/* uwpshim - Windows.Foundation.Uri (hand-written RFC 3986 parser) and the
 * IUriEscapeStatics helpers. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * Parsed URI
 * ------------------------------------------------------------------------ */
struct sys_uri
{
    IUriRuntimeClass IUriRuntimeClass_iface;
    IUriRuntimeClassWithAbsoluteCanonicalUri IUriRuntimeClassWithAbsoluteCanonicalUri_iface;
    IStringable IStringable_iface;
    LONG ref;
    WCHAR *raw;        /* as given */
    WCHAR *scheme;     /* lower case, no ':' */
    WCHAR *username;
    WCHAR *password;
    WCHAR *host;       /* lower case for web schemes, IPv6 without brackets */
    INT32 port;        /* -1 when absent and unknown scheme */
    BOOL has_authority;
    WCHAR *path;       /* as given ("" when empty) */
    WCHAR *query;      /* including '?', "" when absent */
    WCHAR *fragment;   /* including '#', "" when absent */
    WCHAR *absolute;   /* normalized form */
};

static const struct iface_entry sys_uri_ifaces[] =
{
    IFACE_ENTRY(struct sys_uri, IUriRuntimeClass),
    IFACE_ENTRY(struct sys_uri, IUriRuntimeClassWithAbsoluteCanonicalUri),
    IFACE_ENTRY(struct sys_uri, IStringable),
};

static void sys_uri_destroy(struct sys_uri *uri)
{
    free(uri->raw);
    free(uri->scheme);
    free(uri->username);
    free(uri->password);
    free(uri->host);
    free(uri->path);
    free(uri->query);
    free(uri->fragment);
    free(uri->absolute);
    free(uri);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_uri, IUriRuntimeClass, struct sys_uri, sys_uri_ifaces,
                            L"Windows.Foundation.Uri", sys_uri_destroy)
DEFINE_IINSPECTABLE(sys_uri_canonical, IUriRuntimeClassWithAbsoluteCanonicalUri, struct sys_uri, IUriRuntimeClass_iface)
DEFINE_IINSPECTABLE(sys_uri_stringable, IStringable, struct sys_uri, IUriRuntimeClass_iface)

static WCHAR *sys_wide_ndup(const WCHAR *str, size_t len)
{
    WCHAR *copy = malloc((len + 1) * sizeof(WCHAR));
    if (!copy) return NULL;
    memcpy(copy, str, len * sizeof(WCHAR));
    copy[len] = 0;
    return copy;
}

static BOOL sys_uri_unreserved(WCHAR c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~';
}

/* Percent-encodes everything outside `keep` (plus unreserved) as UTF-8. */
static WCHAR *sys_uri_escape(const WCHAR *str, const WCHAR *keep)
{
    char *utf8 = sys_wide_to_utf8(str, -1);
    size_t i, len, n = 0;
    WCHAR *out;

    if (!utf8) return NULL;
    len = strlen(utf8);
    if (!(out = malloc((len * 3 + 1) * sizeof(WCHAR))))
    {
        free(utf8);
        return NULL;
    }
    for (i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)utf8[i];
        if (c < 0x80 && (sys_uri_unreserved(c) || (keep && wcschr(keep, c))))
            out[n++] = c;
        else
        {
            static const WCHAR hex[] = L"0123456789ABCDEF";
            out[n++] = '%';
            out[n++] = hex[c >> 4];
            out[n++] = hex[c & 15];
        }
    }
    out[n] = 0;
    free(utf8);
    return out;
}

static int sys_hex_value(WCHAR c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Decodes %XX sequences (UTF-8). */
static WCHAR *sys_uri_unescape(const WCHAR *str)
{
    size_t len = wcslen(str), i, n = 0;
    char *bytes;
    WCHAR *out;

    if (!(bytes = malloc(len * 3 + 1))) return NULL;
    for (i = 0; i < len; i++)
    {
        int hi, lo;
        if (str[i] == '%' && i + 2 < len && (hi = sys_hex_value(str[i + 1])) >= 0 && (lo = sys_hex_value(str[i + 2])) >= 0)
        {
            bytes[n++] = (char)((hi << 4) | lo);
            i += 2;
        }
        else
        {
            char buf[4];
            int m = WideCharToMultiByte(CP_UTF8, 0, &str[i], 1, buf, sizeof(buf), NULL, NULL);
            memcpy(bytes + n, buf, m);
            n += m;
        }
    }
    bytes[n] = 0;
    out = sys_utf8_to_wide(bytes, (int)n);
    free(bytes);
    return out;
}

static INT32 sys_uri_default_port(const WCHAR *scheme)
{
    if (!wcscmp(scheme, L"http") || !wcscmp(scheme, L"ws")) return 80;
    if (!wcscmp(scheme, L"https") || !wcscmp(scheme, L"wss")) return 443;
    if (!wcscmp(scheme, L"ftp")) return 21;
    return 0;
}

/* RFC 3986 section 5.2.4 */
static void sys_uri_remove_dot_segments(WCHAR *path)
{
    WCHAR *out = path, *in = path;

    while (*in)
    {
        if (!wcsncmp(in, L"../", 3)) in += 3;
        else if (!wcsncmp(in, L"./", 2)) in += 2;
        else if (!wcsncmp(in, L"/./", 3)) in += 2;
        else if (!wcscmp(in, L"/.")) { in[1] = 0; }
        else if (!wcsncmp(in, L"/../", 4) || !wcscmp(in, L"/.."))
        {
            in += 3;
            if (!*in) { in[0] = '/'; in[1] = 0; }
            while (out > path && out[-1] != '/') out--;
            if (out > path) out--;
        }
        else if (!wcscmp(in, L".") || !wcscmp(in, L"..")) break;
        else
        {
            WCHAR *seg = in;
            if (*seg == '/') seg++;
            while (*seg && *seg != '/') seg++;
            memmove(out, in, (seg - in) * sizeof(WCHAR));
            out += seg - in;
            in = seg;
        }
    }
    *out = 0;
}

static HRESULT sys_uri_parse(const WCHAR *text, struct sys_uri *uri)
{
    const WCHAR *p = text, *scheme_end, *auth_start = NULL, *auth_end = NULL, *path_start, *path_end, *query = NULL, *fragment = NULL;

    /* scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":" */
    if (!iswalpha(*p)) return E_INVALIDARG;
    for (scheme_end = p; iswalnum(*scheme_end) || *scheme_end == '+' || *scheme_end == '-' || *scheme_end == '.'; scheme_end++) ;
    if (*scheme_end != ':') return E_INVALIDARG;
    if (!(uri->scheme = sys_wide_ndup(p, scheme_end - p))) return E_OUTOFMEMORY;
    _wcslwr(uri->scheme);
    p = scheme_end + 1;

    if ((fragment = wcschr(p, '#'))) { }
    query = wcschr(p, '?');
    if (query && fragment && query > fragment) query = NULL;
    path_end = query ? query : fragment ? fragment : p + wcslen(p);

    if (p[0] == '/' && p[1] == '/')
    {
        const WCHAR *q;
        auth_start = p + 2;
        for (q = auth_start; q < path_end && *q != '/'; q++) ;
        auth_end = q;
        path_start = q;
        uri->has_authority = TRUE;
    }
    else path_start = p;

    if (auth_start)
    {
        const WCHAR *at = NULL, *host_start, *host_end, *colon, *q;
        for (q = auth_start; q < auth_end; q++)
            if (*q == '@') at = q;
        if (at)
        {
            const WCHAR *pw = wmemchr(auth_start, ':', at - auth_start);
            uri->username = sys_wide_ndup(auth_start, (pw ? pw : at) - auth_start);
            uri->password = pw ? sys_wide_ndup(pw + 1, at - pw - 1) : sys_wide_dup(L"");
            host_start = at + 1;
        }
        else host_start = auth_start;
        host_end = auth_end;
        if (*host_start == '[')
        {
            const WCHAR *close = wmemchr(host_start, ']', host_end - host_start);
            if (!close) return E_INVALIDARG;
            uri->host = sys_wide_ndup(host_start + 1, close - host_start - 1);
            colon = close + 1 < host_end && close[1] == ':' ? close + 1 : NULL;
        }
        else
        {
            colon = NULL;
            for (q = host_start; q < host_end; q++)
                if (*q == ':') colon = q;
            uri->host = sys_wide_ndup(host_start, (colon ? colon : host_end) - host_start);
        }
        if (!uri->host) return E_OUTOFMEMORY;
        /* (web addresses' hosts are case-insensitive and come out lower case; an app's own scheme
         * keeps its host as written: ms-xbl-<title>://inviteHandleAccept/..., which games compare
         * exactly) */
        if (sys_uri_default_port(uri->scheme) > 0 || !wcscmp(uri->scheme, L"file")) _wcslwr(uri->host);
        if (colon && colon + 1 < host_end)
        {
            INT32 port = 0;
            for (q = colon + 1; q < host_end; q++)
            {
                if (*q < '0' || *q > '9') return E_INVALIDARG;
                port = port * 10 + (*q - '0');
                if (port > 65535) return E_INVALIDARG;
            }
            uri->port = port;
        }
        else uri->port = sys_uri_default_port(uri->scheme);
    }
    else
    {
        uri->host = sys_wide_dup(L"");
        uri->port = 0;
    }
    if (!uri->username) uri->username = sys_wide_dup(L"");
    if (!uri->password) uri->password = sys_wide_dup(L"");

    uri->path = sys_wide_ndup(path_start, path_end - path_start);
    if (!uri->path) return E_OUTOFMEMORY;
    if (uri->has_authority && !uri->path[0])
    {
        free(uri->path);
        uri->path = sys_wide_dup(L"/");
    }
    uri->query = query ? sys_wide_ndup(query, (fragment ? fragment : query + wcslen(query)) - query) : sys_wide_dup(L"");
    uri->fragment = fragment ? sys_wide_dup(fragment) : sys_wide_dup(L"");
    if (!uri->query || !uri->fragment) return E_OUTOFMEMORY;

    /* normalized absolute form: lower-case scheme/host, percent-encoded path/query/fragment */
    {
        WCHAR *path = sys_uri_escape(uri->path, L"/:@!$&'()*+,;=%");
        WCHAR *q = sys_uri_escape(uri->query, L"?/:@!$&'()*+,;=%");
        WCHAR *f = sys_uri_escape(uri->fragment, L"#?/:@!$&'()*+,;=%");
        WCHAR port[16] = L"";
        size_t len;
        BOOL ipv6 = uri->host && wcschr(uri->host, ':');

        if (!path || !q || !f)
        {
            free(path); free(q); free(f);
            return E_OUTOFMEMORY;
        }
        if (uri->has_authority && uri->port && uri->port != sys_uri_default_port(uri->scheme))
            swprintf(port, ARRAY_SIZE(port), L":%d", uri->port);
        len = wcslen(uri->scheme) + 3 + wcslen(uri->username) + 1 + wcslen(uri->password) + 1 + wcslen(uri->host) + 2 + wcslen(port)
              + wcslen(path) + wcslen(q) + wcslen(f) + 1;
        if (!(uri->absolute = malloc(len * sizeof(WCHAR))))
        {
            free(path); free(q); free(f);
            return E_OUTOFMEMORY;
        }
        swprintf(uri->absolute, len, L"%ls:%ls%ls%ls%ls%ls%ls%ls%ls%ls%ls%ls%ls", uri->scheme, uri->has_authority ? L"//" : L"",
                 uri->username, uri->password[0] ? L":" : L"", uri->password, uri->username[0] ? L"@" : L"",
                 ipv6 ? L"[" : L"", uri->host, ipv6 ? L"]" : L"", port, path, q, f);
        free(path); free(q); free(f);
    }
    return S_OK;
}

static HRESULT sys_uri_string(const WCHAR *str, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(str ? str : L"", value);
}

static HRESULT STDMETHODCALLTYPE sys_uri_get_AbsoluteUri(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->absolute, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_DisplayUri(IUriRuntimeClass *iface, HSTRING *value)
{
    struct sys_uri *uri = impl_from_IUriRuntimeClass(iface);
    WCHAR *display;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(display = sys_uri_unescape(uri->absolute))) return E_OUTOFMEMORY;
    hr = hstring_from_wide(display, value);
    free(display);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Domain(IUriRuntimeClass *iface, HSTRING *value)
{
    struct sys_uri *uri = impl_from_IUriRuntimeClass(iface);
    const WCHAR *host = uri->host, *domain = host, *dot = NULL, *p;
    BOOL numeric = TRUE;

    for (p = host; *p; p++)
        if (!(*p >= '0' && *p <= '9') && *p != '.') numeric = FALSE;
    if (!numeric && !wcschr(host, ':'))
    {
        /* last two labels */
        for (p = host; *p; p++)
            if (*p == '.') { domain = dot ? dot + 1 : host; dot = p; }
        if (!dot) domain = host;
    }
    return sys_uri_string(domain, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Extension(IUriRuntimeClass *iface, HSTRING *value)
{
    struct sys_uri *uri = impl_from_IUriRuntimeClass(iface);
    const WCHAR *slash = wcsrchr(uri->path, '/'), *seg = slash ? slash + 1 : uri->path, *dot = wcsrchr(seg, '.');
    return sys_uri_string(dot ? dot : L"", value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Fragment(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->fragment, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Host(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->host, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Password(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->password, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Path(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->path, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Query(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->query, value);
}
/* ------------------------------------------------------------------------
 * Uri.QueryParsed: the query's name=value pairs (a Windows.Foundation.WwwFormUrlDecoder), read
 * with GetFirstValueByName - which is how Halo Wars 2 takes an accepted invite's handle and
 * players out of ms-xbl-<title>://inviteHandleAccept/?invitedXuid=..&handle=..&senderXuid=..
 * (without it, accepting an invite did nothing).  Names and values are form-decoded ('+' is a
 * space, %XX UTF-8); names compare exactly.
 * ------------------------------------------------------------------------ */
struct sys_formdecoder
{
    IWwwFormUrlDecoderRuntimeClass IWwwFormUrlDecoderRuntimeClass_iface;
    LONG ref;
    UINT32 count;
    WCHAR **names, **values;
};

static const struct iface_entry sys_formdecoder_ifaces[] =
{
    IFACE_ENTRY(struct sys_formdecoder, IWwwFormUrlDecoderRuntimeClass),
};

static void sys_formdecoder_destroy(struct sys_formdecoder *decoder)
{
    UINT32 i;
    for (i = 0; i < decoder->count; i++) { free(decoder->names[i]); free(decoder->values[i]); }
    free(decoder->names);
    free(decoder->values);
    free(decoder);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_formdecoder, IWwwFormUrlDecoderRuntimeClass, struct sys_formdecoder,
                            sys_formdecoder_ifaces, L"Windows.Foundation.WwwFormUrlDecoder", sys_formdecoder_destroy)

static HRESULT STDMETHODCALLTYPE sys_formdecoder_GetFirstValueByName(IWwwFormUrlDecoderRuntimeClass *iface,
                                                                     HSTRING name, HSTRING *value)
{
    struct sys_formdecoder *decoder = impl_from_IWwwFormUrlDecoderRuntimeClass(iface);
    const WCHAR *wanted = hstring_wide(name);
    UINT32 i;

    if (!value) return E_POINTER;
    *value = NULL;
    for (i = 0; i < decoder->count; i++)
        if (!wcscmp(decoder->names[i], wanted))
            return WindowsCreateString(decoder->values[i], (UINT32)wcslen(decoder->values[i]), value);
    return E_INVALIDARG;   /* (what Windows says for a name that isn't there) */
}

static const IWwwFormUrlDecoderRuntimeClassVtbl sys_formdecoder_vtbl =
{
    sys_formdecoder_QueryInterface, sys_formdecoder_AddRef, sys_formdecoder_Release,
    sys_formdecoder_GetIids, sys_formdecoder_GetRuntimeClassName, sys_formdecoder_GetTrustLevel,
    sys_formdecoder_GetFirstValueByName,
};

/* one name or value of a form query: '+' is a space, then %XX */
static WCHAR *sys_form_unescape(const WCHAR *start, size_t len)
{
    WCHAR *raw = sys_wide_ndup(start, len), *p, *out;
    if (!raw) return NULL;
    for (p = raw; *p; p++) if (*p == '+') *p = ' ';
    out = sys_uri_unescape(raw);
    free(raw);
    return out;
}

static HRESULT sys_formdecoder_create(const WCHAR *query, IWwwFormUrlDecoderRuntimeClass **out)
{
    struct sys_formdecoder *decoder;
    const WCHAR *p, *end, *eq;
    UINT32 cap = 0;

    if (!(decoder = calloc(1, sizeof(*decoder)))) return E_OUTOFMEMORY;
    decoder->IWwwFormUrlDecoderRuntimeClass_iface.lpVtbl = &sys_formdecoder_vtbl;
    decoder->ref = 1;
    if (*query == '?') query++;
    for (p = query; *p; p = *end ? end + 1 : end)
    {
        if (!(end = wcschr(p, '&'))) end = p + wcslen(p);
        if (end == p) continue;
        if (decoder->count == cap)
        {
            UINT32 grown = cap ? cap * 2 : 8;
            WCHAR **names = realloc(decoder->names, grown * sizeof(*names));
            WCHAR **values = names ? realloc(decoder->values, grown * sizeof(*values)) : NULL;
            if (names) decoder->names = names;
            if (!names || !values) { sys_formdecoder_destroy(decoder); return E_OUTOFMEMORY; }
            decoder->values = values;
            cap = grown;
        }
        eq = wmemchr(p, '=', end - p);
        decoder->names[decoder->count] = sys_form_unescape(p, (eq ? eq : end) - p);
        decoder->values[decoder->count] = eq ? sys_form_unescape(eq + 1, end - eq - 1) : sys_wide_ndup(L"", 0);
        if (!decoder->names[decoder->count] || !decoder->values[decoder->count])
        {
            free(decoder->names[decoder->count]);
            free(decoder->values[decoder->count]);
            sys_formdecoder_destroy(decoder);
            return E_OUTOFMEMORY;
        }
        decoder->count++;
    }
    *out = &decoder->IWwwFormUrlDecoderRuntimeClass_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sys_uri_get_QueryParsed(IUriRuntimeClass *iface, IWwwFormUrlDecoderRuntimeClass **decoder)
{
    if (!decoder) return E_POINTER;
    *decoder = NULL;
    return sys_formdecoder_create(impl_from_IUriRuntimeClass(iface)->query, decoder);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_RawUri(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->raw, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_SchemeName(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->scheme, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_UserName(IUriRuntimeClass *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClass(iface)->username, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Port(IUriRuntimeClass *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IUriRuntimeClass(iface)->port;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uri_get_Suspicious(IUriRuntimeClass *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uri_Equals(IUriRuntimeClass *iface, IUriRuntimeClass *other, boolean *value)
{
    struct sys_uri *uri = impl_from_IUriRuntimeClass(iface);
    HSTRING str = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = FALSE;
    if (!other) return S_OK;
    if (FAILED(hr = IUriRuntimeClass_get_AbsoluteUri(other, &str))) return hr;
    *value = !wcscmp(uri->absolute, hstring_wide(str));
    WindowsDeleteString(str);
    return S_OK;
}

static HRESULT sys_uri_create_impl(const WCHAR *text, IUriRuntimeClass **out);

/* RFC 3986 section 5.2.2 reference resolution */
static HRESULT STDMETHODCALLTYPE sys_uri_CombineUri(IUriRuntimeClass *iface, HSTRING relative, IUriRuntimeClass **instance)
{
    struct sys_uri *base = impl_from_IUriRuntimeClass(iface);
    const WCHAR *rel = hstring_wide(relative), *p;
    WCHAR *combined, *path = NULL;
    size_t len;
    HRESULT hr;
    BOOL has_scheme = FALSE;

    if (!instance) return E_POINTER;
    *instance = NULL;
    for (p = rel; iswalnum(*p) || *p == '+' || *p == '-' || *p == '.'; p++) ;
    has_scheme = p > rel && *p == ':' && iswalpha(*rel);
    if (has_scheme) return sys_uri_create_impl(rel, instance);

    len = wcslen(base->absolute) + wcslen(rel) + 8;
    if (!(combined = malloc(len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    if (rel[0] == '/' && rel[1] == '/')
        swprintf(combined, len, L"%ls:%ls", base->scheme, rel);
    else
    {
        WCHAR authority[1024] = L"";
        if (base->has_authority)
        {
            BOOL ipv6 = wcschr(base->host, ':') != NULL;
            swprintf(authority, ARRAY_SIZE(authority), L"//%ls%ls%ls%ls%ls%ls%ls", base->username,
                     base->password[0] ? L":" : L"", base->password, base->username[0] ? L"@" : L"",
                     ipv6 ? L"[" : L"", base->host, ipv6 ? L"]" : L"");
            if (base->port && base->port != sys_uri_default_port(base->scheme))
                swprintf(authority + wcslen(authority), ARRAY_SIZE(authority) - wcslen(authority), L":%d", base->port);
        }
        if (!rel[0])
            swprintf(combined, len, L"%ls:%ls%ls%ls", base->scheme, authority, base->path, base->query);
        else if (rel[0] == '?')
            swprintf(combined, len, L"%ls:%ls%ls%ls", base->scheme, authority, base->path, rel);
        else if (rel[0] == '#')
            swprintf(combined, len, L"%ls:%ls%ls%ls%ls", base->scheme, authority, base->path, base->query, rel);
        else
        {
            size_t plen = wcslen(base->path) + wcslen(rel) + 2;
            if (!(path = malloc(plen * sizeof(WCHAR))))
            {
                free(combined);
                return E_OUTOFMEMORY;
            }
            if (rel[0] == '/') wcscpy(path, rel);
            else
            {
                const WCHAR *slash = wcsrchr(base->path, '/');
                if (slash)
                {
                    memcpy(path, base->path, (slash + 1 - base->path) * sizeof(WCHAR));
                    path[slash + 1 - base->path] = 0;
                    wcscat(path, rel);
                }
                else if (base->has_authority)
                    swprintf(path, plen, L"/%ls", rel);
                else
                    wcscpy(path, rel);
            }
            sys_uri_remove_dot_segments(path);
            swprintf(combined, len, L"%ls:%ls%ls", base->scheme, authority, path);
            free(path);
        }
    }
    TRACE("%ls + %ls -> %ls\n", base->absolute, rel, combined);
    hr = sys_uri_create_impl(combined, instance);
    free(combined);
    return hr;
}

static const IUriRuntimeClassVtbl sys_uri_vtbl =
{
    sys_uri_QueryInterface,
    sys_uri_AddRef,
    sys_uri_Release,
    sys_uri_GetIids,
    sys_uri_GetRuntimeClassName,
    sys_uri_GetTrustLevel,
    sys_uri_get_AbsoluteUri,
    sys_uri_get_DisplayUri,
    sys_uri_get_Domain,
    sys_uri_get_Extension,
    sys_uri_get_Fragment,
    sys_uri_get_Host,
    sys_uri_get_Password,
    sys_uri_get_Path,
    sys_uri_get_Query,
    sys_uri_get_QueryParsed,
    sys_uri_get_RawUri,
    sys_uri_get_SchemeName,
    sys_uri_get_UserName,
    sys_uri_get_Port,
    sys_uri_get_Suspicious,
    sys_uri_Equals,
    sys_uri_CombineUri,
};

static HRESULT STDMETHODCALLTYPE sys_uri_canonical_get_AbsoluteCanonicalUri(IUriRuntimeClassWithAbsoluteCanonicalUri *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IUriRuntimeClassWithAbsoluteCanonicalUri(iface)->absolute, value);
}
static HRESULT STDMETHODCALLTYPE sys_uri_canonical_get_DisplayIri(IUriRuntimeClassWithAbsoluteCanonicalUri *iface, HSTRING *value)
{
    return sys_uri_get_DisplayUri(&impl_from_IUriRuntimeClassWithAbsoluteCanonicalUri(iface)->IUriRuntimeClass_iface, value);
}

static const IUriRuntimeClassWithAbsoluteCanonicalUriVtbl sys_uri_canonical_vtbl =
{
    sys_uri_canonical_QueryInterface,
    sys_uri_canonical_AddRef,
    sys_uri_canonical_Release,
    sys_uri_canonical_GetIids,
    sys_uri_canonical_GetRuntimeClassName,
    sys_uri_canonical_GetTrustLevel,
    sys_uri_canonical_get_AbsoluteCanonicalUri,
    sys_uri_canonical_get_DisplayIri,
};

static HRESULT STDMETHODCALLTYPE sys_uri_stringable_ToString(IStringable *iface, HSTRING *value)
{
    return sys_uri_string(impl_from_IStringable(iface)->absolute, value);
}

static const IStringableVtbl sys_uri_stringable_vtbl =
{
    sys_uri_stringable_QueryInterface,
    sys_uri_stringable_AddRef,
    sys_uri_stringable_Release,
    sys_uri_stringable_GetIids,
    sys_uri_stringable_GetRuntimeClassName,
    sys_uri_stringable_GetTrustLevel,
    sys_uri_stringable_ToString,
};

static HRESULT sys_uri_create_impl(const WCHAR *text, IUriRuntimeClass **out)
{
    struct sys_uri *uri;
    HRESULT hr;

    *out = NULL;
    if (!text || !*text) return E_INVALIDARG;
    if (!(uri = calloc(1, sizeof(*uri)))) return E_OUTOFMEMORY;
    uri->IUriRuntimeClass_iface.lpVtbl = &sys_uri_vtbl;
    uri->IUriRuntimeClassWithAbsoluteCanonicalUri_iface.lpVtbl = &sys_uri_canonical_vtbl;
    uri->IStringable_iface.lpVtbl = &sys_uri_stringable_vtbl;
    uri->ref = 1;
    uri->port = -1;
    if (!(uri->raw = sys_wide_dup(text)) || FAILED(hr = sys_uri_parse(text, uri)))
    {
        hr = uri->raw ? hr : E_OUTOFMEMORY;
        WARN("cannot parse %ls (hr %#lx)\n", text, (unsigned long)hr);
        sys_uri_destroy(uri);
        return hr;
    }
    TRACE("%ls -> %p (%ls)\n", text, uri, uri->absolute);
    *out = &uri->IUriRuntimeClass_iface;
    return S_OK;
}

HRESULT sys_uri_create(const WCHAR *text, IUriRuntimeClass **out)
{
    if (!out) return E_POINTER;
    return sys_uri_create_impl(text, out);
}

/* ------------------------------------------------------------------------
 * Factory: IActivationFactory + IUriRuntimeClassFactory + IUriEscapeStatics
 * ------------------------------------------------------------------------ */
struct sys_uri_factory
{
    IActivationFactory IActivationFactory_iface;
    IUriRuntimeClassFactory IUriRuntimeClassFactory_iface;
    IUriEscapeStatics IUriEscapeStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_uri_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_uri_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_uri_factory, IUriRuntimeClassFactory),
    IFACE_ENTRY(struct sys_uri_factory, IUriEscapeStatics),
};

SYS_DEFINE_FACTORY(sys_uri, struct sys_uri_factory, sys_uri_factory_ifaces, L"Windows.Foundation.Uri", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_uri_fac, IUriRuntimeClassFactory, struct sys_uri_factory)
SYS_DEFINE_STATICS(sys_uri_escape_statics, IUriEscapeStatics, struct sys_uri_factory)

static HRESULT STDMETHODCALLTYPE sys_uri_fac_CreateUri(IUriRuntimeClassFactory *iface, HSTRING uri, IUriRuntimeClass **instance)
{
    if (!instance) return E_POINTER;
    return sys_uri_create_impl(hstring_wide(uri), instance);
}
static HRESULT STDMETHODCALLTYPE sys_uri_fac_CreateWithRelativeUri(IUriRuntimeClassFactory *iface, HSTRING base_uri, HSTRING relative_uri,
                                                                   IUriRuntimeClass **instance)
{
    IUriRuntimeClass *base;
    HRESULT hr;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = sys_uri_create_impl(hstring_wide(base_uri), &base))) return hr;
    hr = IUriRuntimeClass_CombineUri(base, relative_uri, instance);
    IUriRuntimeClass_Release(base);
    return hr;
}

static const IUriRuntimeClassFactoryVtbl sys_uri_fac_vtbl =
{
    sys_uri_fac_QueryInterface,
    sys_uri_fac_AddRef,
    sys_uri_fac_Release,
    sys_uri_fac_GetIids,
    sys_uri_fac_GetRuntimeClassName,
    sys_uri_fac_GetTrustLevel,
    sys_uri_fac_CreateUri,
    sys_uri_fac_CreateWithRelativeUri,
};

static HRESULT STDMETHODCALLTYPE sys_uri_escape_statics_UnescapeComponent(IUriEscapeStatics *iface, HSTRING to_unescape, HSTRING *value)
{
    WCHAR *result;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(result = sys_uri_unescape(hstring_wide(to_unescape)))) return E_OUTOFMEMORY;
    hr = hstring_from_wide(result, value);
    free(result);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_uri_escape_statics_EscapeComponent(IUriEscapeStatics *iface, HSTRING to_escape, HSTRING *value)
{
    WCHAR *result;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(result = sys_uri_escape(hstring_wide(to_escape), NULL))) return E_OUTOFMEMORY;
    hr = hstring_from_wide(result, value);
    free(result);
    return hr;
}

static const IUriEscapeStaticsVtbl sys_uri_escape_statics_vtbl =
{
    sys_uri_escape_statics_QueryInterface,
    sys_uri_escape_statics_AddRef,
    sys_uri_escape_statics_Release,
    sys_uri_escape_statics_GetIids,
    sys_uri_escape_statics_GetRuntimeClassName,
    sys_uri_escape_statics_GetTrustLevel,
    sys_uri_escape_statics_UnescapeComponent,
    sys_uri_escape_statics_EscapeComponent,
};

static struct sys_uri_factory sys_uri_factory_object =
{
    { &sys_uri_factory_vtbl },
    { &sys_uri_fac_vtbl },
    { &sys_uri_escape_statics_vtbl },
    1,
};
IActivationFactory *sys_uri_factory = &sys_uri_factory_object.IActivationFactory_iface;
