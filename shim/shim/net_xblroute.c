/* uwpshim - the game's Xbox Live web requests, sent to a server of your own.
 *
 * The Xbox Live SDK a Store game carries (and Halo Wars 2's 343 services) talk HTTP through
 * msxml6's IXMLHTTPRequest2: CoCreateInstance(CLSID_FreeThreadedXMLHTTP60).  That request is
 * answered by this DLL instead of msxml6.dll (early/activation.c and com_activation.c catch it).
 * (CLSID_XMLHTTP60, the older IXMLHTTPRequest, is left to msxml6.)  Every
 * object asked for is then Wine's own, from msxml6.dll directly, wrapped in a thin
 * IXMLHTTPRequest2 whose Open() looks at the address first:
 *
 *   https://<service>[.<env>].xboxlive.com/<path>  ->  http://<server>/xbl/<service>/<path>
 *   https://<host>.halowaypoint.com/<path>         ->  http://<server>/hw/<host>/<path>
 *   http(s)://<server>/...                         ->  as it is
 *   anything else                                  ->  refused (E_ACCESSDENIED), never sent
 *
 * so with a server set, no web request of the game's leaves for anywhere but that server.
 * Each routed request also carries X-Uwpshim-Gamertag (the local profile's gamertag), which
 * is how the server knows players' names.
 *
 * The server: "server" in <game dir>\xbox_live.json ("host:port"), or UWPSHIM_XBL_SERVER.
 * With neither (no xbox_live.json, no "server" in it, or an empty one), what's Microsoft's is
 * refused - Xbox Live, Halo Waypoint, Microsoft's own sites and sign-in (microsoft_host below) -
 * and nothing is sent there: the game treats itself as offline. Anything else goes as it is, as
 * msxml6 alone would send it: another Store game's own servers (news, downloads, its publisher's
 * services) work as they did. (Microsoft's used to be passed through untouched as well.)
 *
 * With a server set, the requests (all for that server) are made here, over a socket: Wine's
 * msxml6 leaves SetCustomResponseStream, GetAllResponseHeaders and GetResponseHeader as stubs,
 * and the SDK's HTTP client (cpprestsdk) reads no headers at all when GetAllResponseHeaders fails
 * - so every Xbox Live answer reached the game without its content type, length or ETag, and
 * the SDK threw them all away ("Unknown exception": no friends list, no sessions, no multiplayer
 * login).  Without a server, Wine's own object is used, wrapped (custom response stream only).
 */

#define COBJMACROS
#define CONST_VTABLE
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "system_private.h"
#include <msxml6.h>

static const CLSID CLSID_FreeThreadedXMLHTTP60_ = { 0x88d96a09, 0xf192, 0x11d4, { 0xa6,0x5f, 0x00,0x40,0x96,0x32,0x51,0xe5 } };
static const IID IID_IXMLHTTPRequest2_ = { 0xe5d37dc0, 0x552a, 0x4d52, { 0x9c,0xc0, 0xa1,0x4d,0x54,0x6f,0xbd,0x04 } };
static const IID IID_IAgileObject_ = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0,0xff, 0xee,0x64,0xca,0x8f,0x5b,0x90 } };
static const IID IID_IXMLHTTPRequest2Callback_ = { 0xa44a9299, 0xe321, 0x40de, { 0x88,0x66, 0x34,0x1b,0x41,0x66,0x91,0x62 } };

/* ------------------------------------------------------------------------
 * where a request goes
 * ------------------------------------------------------------------------ */
enum route { ROUTE_PASS, ROUTE_SERVER, ROUTE_BLOCK };

static BOOL ends_with_ci(const WCHAR *s, size_t len, const WCHAR *tail)
{
    size_t n = wcslen(tail);
    return len >= n && !_wcsnicmp(s + len - n, tail, n);
}

/* HOST (LEN characters, no port) is Microsoft's: one of these domains, or a name under one.
 * (Not Azure's or PlayFab's: other companies' game servers run there.) */
static BOOL microsoft_host(const WCHAR *host, size_t len)
{
    static const WCHAR *const domains[] =
    {
        L"xboxlive.com", L"xbox.com", L"halowaypoint.com", L"microsoft.com", L"live.com", L"live.net",
        L"microsoftonline.com", L"msftauth.net", L"msauth.net", L"msn.com", L"bing.com", L"windows.com",
        L"office.com",
    };
    size_t i, n;

    for (i = 0; i < ARRAY_SIZE(domains); i++)
    {
        n = wcslen(domains[i]);
        if (len == n && !_wcsnicmp(host, domains[i], n)) return TRUE;
        if (len > n && host[len - n - 1] == '.' && !_wcsnicmp(host + len - n, domains[i], n)) return TRUE;
    }
    return FALSE;
}

/* The new address for URL (heap, or NULL when it goes as it is), and what was decided */
static enum route route_url(const WCHAR *url, WCHAR **out)
{
    const WCHAR *server = sys_xbl_server(), *host, *end, *path;
    size_t host_len, server_host_len, len;
    const WCHAR *colon;

    *out = NULL;
    if (!url) return ROUTE_BLOCK;
    if (!(host = wcsstr(url, L"://"))) return server ? ROUTE_BLOCK : ROUTE_PASS;
    host += 3;
    for (end = host; *end && *end != '/' && *end != '?' && *end != '#'; end++) ;
    path = *end ? end : L"/";
    host_len = end - host;
    /* host without :port, to compare */
    for (colon = host; colon < end && *colon != ':'; colon++) ;

    /* no server: Microsoft's refused, anything else as it is */
    if (!server) return microsoft_host(host, colon - host) ? ROUTE_BLOCK : ROUTE_PASS;

    /* already our server: as it is */
    server_host_len = wcscspn(server, L":/");
    if ((size_t)(colon - host) == server_host_len && !_wcsnicmp(host, server, server_host_len))
        return ROUTE_PASS;

    len = wcslen(server) + host_len + wcslen(path) + 32;
    if (ends_with_ci(host, colon - host, L".xboxlive.com") || ends_with_ci(host, colon - host, L"xboxlive.com"))
    {
        /* the service is the first label: "userpresence" of "userpresence..xboxlive.com" */
        size_t svc = wcscspn(host, L".:");
        if (svc > (size_t)(colon - host)) svc = colon - host;
        if (!(*out = malloc(len * sizeof(WCHAR)))) return ROUTE_BLOCK;
        swprintf(*out, len, L"http://%ls/xbl/%.*ls%ls", server, (int)svc, host, path);
        return ROUTE_SERVER;
    }
    if (ends_with_ci(host, colon - host, L"halowaypoint.com"))
    {
        if (!(*out = malloc(len * sizeof(WCHAR)))) return ROUTE_BLOCK;
        swprintf(*out, len, L"http://%ls/hw/%.*ls%ls", server, (int)(colon - host), host, path);
        return ROUTE_SERVER;
    }
    return ROUTE_BLOCK;
}

/* ------------------------------------------------------------------------
 * the game's callback, wrapped: Wine's object calls this, this calls the game's, and the
 * response body goes into the game's custom response stream on the way
 * ------------------------------------------------------------------------ */
struct cb
{
    IXMLHTTPRequest2Callback IXMLHTTPRequest2Callback_iface;
    LONG ref;
    IXMLHTTPRequest2Callback *game;     /* the game's callback */
    ISequentialStream *custom;          /* the game's custom response stream, or NULL */
};

static inline struct cb *impl_from_IXMLHTTPRequest2Callback(IXMLHTTPRequest2Callback *iface)
{
    return CONTAINING_RECORD(iface, struct cb, IXMLHTTPRequest2Callback_iface);
}

static HRESULT STDMETHODCALLTYPE cb_QueryInterface(IXMLHTTPRequest2Callback *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IXMLHTTPRequest2Callback_) || IsEqualIID(riid, &IID_IAgileObject_))
    {
        *out = iface;
        IXMLHTTPRequest2Callback_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE cb_AddRef(IXMLHTTPRequest2Callback *iface)
{
    return InterlockedIncrement(&impl_from_IXMLHTTPRequest2Callback(iface)->ref);
}

static ULONG STDMETHODCALLTYPE cb_Release(IXMLHTTPRequest2Callback *iface)
{
    struct cb *cb = impl_from_IXMLHTTPRequest2Callback(iface);
    ULONG ref = InterlockedDecrement(&cb->ref);
    if (!ref)
    {
        if (cb->game) IXMLHTTPRequest2Callback_Release(cb->game);
        if (cb->custom) ISequentialStream_Release(cb->custom);
        free(cb);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE cb_OnRedirect(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *xhr, const WCHAR *url)
{
    return IXMLHTTPRequest2Callback_OnRedirect(impl_from_IXMLHTTPRequest2Callback(iface)->game, xhr, url);
}

static HRESULT STDMETHODCALLTYPE cb_OnHeadersAvailable(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *xhr,
        DWORD status, const WCHAR *phrase)
{
    return IXMLHTTPRequest2Callback_OnHeadersAvailable(impl_from_IXMLHTTPRequest2Callback(iface)->game, xhr, status, phrase);
}

static HRESULT STDMETHODCALLTYPE cb_OnDataAvailable(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *xhr,
        ISequentialStream *stream)
{
    struct cb *cb = impl_from_IXMLHTTPRequest2Callback(iface);
    /* (with a custom stream the body is written there when it's all come, in OnResponseReceived) */
    return IXMLHTTPRequest2Callback_OnDataAvailable(cb->game, xhr, cb->custom ? cb->custom : stream);
}

/* everything FROM has, into TO */
static HRESULT copy_stream(ISequentialStream *from, ISequentialStream *to, ULONG *total)
{
    char buf[16384];
    ULONG got, put, done;
    HRESULT hr;

    *total = 0;
    for (;;)
    {
        got = 0;
        hr = ISequentialStream_Read(from, buf, sizeof(buf), &got);
        if (FAILED(hr)) return hr;
        if (!got) return S_OK;
        for (done = 0; done < got; done += put)
        {
            put = 0;
            if (FAILED(hr = ISequentialStream_Write(to, buf + done, got - done, &put))) return hr;
            if (!put) return E_FAIL;
        }
        *total += got;
        if (hr == S_FALSE) return S_OK;
    }
}

static HRESULT STDMETHODCALLTYPE cb_OnResponseReceived(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *xhr,
        ISequentialStream *stream)
{
    struct cb *cb = impl_from_IXMLHTTPRequest2Callback(iface);
    ULONG total = 0;
    HRESULT hr;

    if (cb->custom && stream)
    {
        if (FAILED(hr = copy_stream(stream, cb->custom, &total)))
        {
            ERR("the response body couldn't be put in the game's stream: %#lx\n", hr);
            return IXMLHTTPRequest2Callback_OnError(cb->game, xhr, hr);
        }
        TRACE("%lu bytes of response body put in the game's stream\n", total);
        return IXMLHTTPRequest2Callback_OnResponseReceived(cb->game, xhr, cb->custom);
    }
    return IXMLHTTPRequest2Callback_OnResponseReceived(cb->game, xhr, stream);
}

static HRESULT STDMETHODCALLTYPE cb_OnError(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *xhr, HRESULT error)
{
    return IXMLHTTPRequest2Callback_OnError(impl_from_IXMLHTTPRequest2Callback(iface)->game, xhr, error);
}

static const IXMLHTTPRequest2CallbackVtbl cb_vtbl =
{
    cb_QueryInterface,
    cb_AddRef,
    cb_Release,
    cb_OnRedirect,
    cb_OnHeadersAvailable,
    cb_OnDataAvailable,
    cb_OnResponseReceived,
    cb_OnError,
};

/* ------------------------------------------------------------------------
 * the wrapped request
 * ------------------------------------------------------------------------ */
struct http_header { char *name, *value; };

struct xhr
{
    IXMLHTTPRequest2 IXMLHTTPRequest2_iface;
    LONG ref;
    const CLSID *clsid;
    IXMLHTTPRequest2 *inner;            /* Wine's object (no server set), from Open() */
    struct cb *cb;                      /* the callback given to Wine's object, after Open() */
    ISequentialStream *custom;          /* a custom response stream set before Open() */

    /* made here (a server is set) */
    BOOL own;
    CRITICAL_SECTION cs;
    IXMLHTTPRequest2Callback *callback;
    char *method, *host, *port, *path;
    struct http_header *headers;
    unsigned int header_count;
    WCHAR *response_headers;            /* "Name: value\r\n..." */
    SOCKET sock;
    BOOL aborted, finished;
    char *body;
    size_t body_size;
};

static void own_reset(struct xhr *xhr);

static inline struct xhr *impl_from_IXMLHTTPRequest2(IXMLHTTPRequest2 *iface)
{
    return CONTAINING_RECORD(iface, struct xhr, IXMLHTTPRequest2_iface);
}

static HRESULT STDMETHODCALLTYPE xhr_QueryInterface(IXMLHTTPRequest2 *iface, REFIID riid, void **out)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IXMLHTTPRequest2_) || IsEqualIID(riid, &IID_IAgileObject_))
    {
        *out = iface;
        IXMLHTTPRequest2_AddRef(iface);
        return S_OK;
    }
    /* anything else (IXMLHTTPRequest3, marshalling) is Wine's object's own, when there is one */
    if (xhr->inner) return IXMLHTTPRequest2_QueryInterface(xhr->inner, riid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE xhr_AddRef(IXMLHTTPRequest2 *iface)
{
    return InterlockedIncrement(&impl_from_IXMLHTTPRequest2(iface)->ref);
}

static ULONG STDMETHODCALLTYPE xhr_Release(IXMLHTTPRequest2 *iface)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    ULONG ref = InterlockedDecrement(&xhr->ref);
    if (!ref)
    {
        if (xhr->inner) IXMLHTTPRequest2_Release(xhr->inner);
        if (xhr->cb) IXMLHTTPRequest2Callback_Release(&xhr->cb->IXMLHTTPRequest2Callback_iface);
        if (xhr->custom) ISequentialStream_Release(xhr->custom);
        own_reset(xhr);
        DeleteCriticalSection(&xhr->cs);
        free(xhr);
    }
    return ref;
}

/* The callback to give Wine's object for the game's CALLBACK (a new reference, or NULL) */
static IXMLHTTPRequest2Callback *wrap_callback(struct xhr *xhr, IXMLHTTPRequest2Callback *callback)
{
    struct cb *cb;
    if (!callback || !(cb = calloc(1, sizeof(*cb)))) return NULL;
    cb->IXMLHTTPRequest2Callback_iface.lpVtbl = &cb_vtbl;
    cb->ref = 2;                        /* Wine's object's, and ours (xhr->cb) */
    cb->game = callback;
    IXMLHTTPRequest2Callback_AddRef(callback);
    if ((cb->custom = xhr->custom)) ISequentialStream_AddRef(cb->custom);
    if (xhr->cb) IXMLHTTPRequest2Callback_Release(&xhr->cb->IXMLHTTPRequest2Callback_iface);
    xhr->cb = cb;
    return &cb->IXMLHTTPRequest2Callback_iface;
}

static HRESULT create_inner(const CLSID *clsid, IXMLHTTPRequest2 **out);
static HRESULT own_open(struct xhr *xhr, const WCHAR *method, const WCHAR *url, IXMLHTTPRequest2Callback *callback);

static HRESULT STDMETHODCALLTYPE xhr_Open(IXMLHTTPRequest2 *iface, const WCHAR *method, const WCHAR *url,
        IXMLHTTPRequest2Callback *callback, const WCHAR *user, const WCHAR *password,
        const WCHAR *proxy_user, const WCHAR *proxy_password)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    WCHAR *routed;
    HRESULT hr;

    IXMLHTTPRequest2Callback *wrapped;
    enum route route = route_url(url, &routed);

    if (route == ROUTE_BLOCK)
    {
        static LONG refused;
        LONG n = InterlockedIncrement(&refused);
        if (n <= 20)
            uwpshim_log("route", "refused %ls %ls (%ls)\n", method ? method : L"?", url ? url : L"(null)",
                        sys_xbl_server() ? L"not the server's: nothing leaves for anywhere else"
                                         : L"Microsoft's, and no server in xbox_live.json: nothing is sent there");
        if (n == 20) uwpshim_log("route", "(the requests refused after these aren't logged)\n");
        return E_ACCESSDENIED;
    }
    if (sys_xbl_server())
    {
        /* (for your server: made here) */
        if (route == ROUTE_SERVER) uwpshim_log("route", "%ls %ls -> %ls\n", method ? method : L"?", url, routed);
        hr = own_open(xhr, method, routed ? routed : url, callback);
        free(routed);
        return hr;
    }
    if (!xhr->inner && FAILED(hr = create_inner(xhr->clsid, &xhr->inner)))
    {
        free(routed);
        return hr;
    }
    if (!(wrapped = wrap_callback(xhr, callback)) && callback)
    {
        free(routed);
        return E_OUTOFMEMORY;
    }
    if (route == ROUTE_SERVER)
        uwpshim_log("route", "%ls %ls -> %ls\n", method ? method : L"?", url, routed);
    hr = IXMLHTTPRequest2_Open(xhr->inner, method, routed ? routed : url, wrapped, user, password,
                               proxy_user, proxy_password);
    if (wrapped) IXMLHTTPRequest2Callback_Release(wrapped);   /* Wine's object holds its own */
    free(routed);
    if (SUCCEEDED(hr) && route == ROUTE_SERVER && sys_xbl_gamertag())
        IXMLHTTPRequest2_SetRequestHeader(xhr->inner, L"X-Uwpshim-Gamertag", sys_xbl_gamertag());
    return hr;
}

/* The body is handed to Wine's object as an IStream in memory: the SDK's is an ISequentialStream
 * only, which Wine's object may not read */
static HRESULT own_send(struct xhr *xhr, ISequentialStream *body, ULONGLONG size);

static HRESULT STDMETHODCALLTYPE xhr_Send(IXMLHTTPRequest2 *iface, ISequentialStream *body, ULONGLONG size)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    IStream *copy = NULL;
    LARGE_INTEGER zero = { { 0 } };
    char buf[16384];
    ULONGLONG left = size;
    ULONG got, put;
    HRESULT hr;

    if (xhr->own) return own_send(xhr, body, size);
    if (!xhr->inner) return E_ILLEGAL_METHOD_CALL;
    if (!body || !size || size > 64 * 1024 * 1024)
        return IXMLHTTPRequest2_Send(xhr->inner, body, size);
    if (FAILED(hr = CreateStreamOnHGlobal(NULL, TRUE, &copy))) return hr;
    while (left)
    {
        got = 0;
        hr = ISequentialStream_Read(body, buf, left < sizeof(buf) ? (ULONG)left : sizeof(buf), &got);
        if (FAILED(hr) || !got) break;
        if (FAILED(hr = IStream_Write(copy, buf, got, &put))) break;
        left -= got;
    }
    if (left)
    {
        WARN("only %llu of the body's %llu bytes could be read (%#lx)\n", size - left, size, hr);
        size -= left;
    }
    IStream_Seek(copy, zero, STREAM_SEEK_SET, NULL);
    hr = IXMLHTTPRequest2_Send(xhr->inner, (ISequentialStream *)copy, size);
    IStream_Release(copy);
    return hr;
}

static HRESULT STDMETHODCALLTYPE xhr_Abort(IXMLHTTPRequest2 *iface)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    if (xhr->own)
    {
        EnterCriticalSection(&xhr->cs);
        xhr->aborted = TRUE;
        if (xhr->sock != INVALID_SOCKET) shutdown(xhr->sock, SD_BOTH);
        LeaveCriticalSection(&xhr->cs);
        return S_OK;
    }
    return xhr->inner ? IXMLHTTPRequest2_Abort(xhr->inner) : S_OK;
}

static HRESULT STDMETHODCALLTYPE xhr_SetCookie(IXMLHTTPRequest2 *iface, const XHR_COOKIE *cookie, DWORD *state)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    if (state) *state = 0;
    return xhr->inner ? IXMLHTTPRequest2_SetCookie(xhr->inner, cookie, state) : S_OK;
}

/* (Wine's is a stub: the stream is kept here, and the body written to it by cb_OnResponseReceived) */
static HRESULT STDMETHODCALLTYPE xhr_SetCustomResponseStream(IXMLHTTPRequest2 *iface, ISequentialStream *stream)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    ISequentialStream **slot = xhr->cb ? &xhr->cb->custom : &xhr->custom;

    if (stream) ISequentialStream_AddRef(stream);
    if (*slot) ISequentialStream_Release(*slot);
    *slot = stream;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xhr_SetProperty(IXMLHTTPRequest2 *iface, XHR_PROPERTY property, ULONGLONG value)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    return xhr->inner ? IXMLHTTPRequest2_SetProperty(xhr->inner, property, value) : S_OK;   /* (timeouts &c.) */
}

static char *utf8_dup(const WCHAR *w)
{
    return sys_wide_to_utf8(w ? w : L"", -1);
}

static HRESULT STDMETHODCALLTYPE xhr_SetRequestHeader(IXMLHTTPRequest2 *iface, const WCHAR *header, const WCHAR *value)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    struct http_header *grown;
    char *n, *v;

    if (!xhr->own) return xhr->inner ? IXMLHTTPRequest2_SetRequestHeader(xhr->inner, header, value) : E_ILLEGAL_METHOD_CALL;
    if (!header || !*header) return E_INVALIDARG;
    n = utf8_dup(header);
    v = utf8_dup(value);
    if (!n || !v) { free(n); free(v); return E_OUTOFMEMORY; }
    /* Windows takes values with line breaks around them (Halo Wars 2's Waypoint client sends
       "x-xbl-client-type: Console\r\n"): trimmed here, and any inside one made a space, so a
       value can't start a header of its own */
    {
        char *p, *start = v, *end = v + strlen(v);
        while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') start++;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
        memmove(v, start, end - start);
        v[end - start] = 0;
        for (p = v; *p; p++) if (*p == '\r' || *p == '\n') *p = ' ';
    }
    if (strpbrk(n, "\r\n: \t")) { free(n); free(v); return E_INVALIDARG; }
    EnterCriticalSection(&xhr->cs);
    if (!(grown = realloc(xhr->headers, (xhr->header_count + 1) * sizeof(*grown))))
    {
        LeaveCriticalSection(&xhr->cs);
        free(n); free(v);
        return E_OUTOFMEMORY;
    }
    xhr->headers = grown;
    xhr->headers[xhr->header_count].name = n;
    xhr->headers[xhr->header_count].value = v;
    xhr->header_count++;
    LeaveCriticalSection(&xhr->cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xhr_GetAllResponseHeaders(IXMLHTTPRequest2 *iface, WCHAR **headers)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    size_t len;

    if (!xhr->own) return xhr->inner ? IXMLHTTPRequest2_GetAllResponseHeaders(xhr->inner, headers) : E_ILLEGAL_METHOD_CALL;
    if (!headers) return E_POINTER;
    *headers = NULL;
    EnterCriticalSection(&xhr->cs);
    if (!xhr->response_headers)
    {
        LeaveCriticalSection(&xhr->cs);
        return E_ILLEGAL_METHOD_CALL;
    }
    len = (wcslen(xhr->response_headers) + 1) * sizeof(WCHAR);
    if ((*headers = CoTaskMemAlloc(len))) memcpy(*headers, xhr->response_headers, len);
    LeaveCriticalSection(&xhr->cs);
    return *headers ? S_OK : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE xhr_GetCookie(IXMLHTTPRequest2 *iface, const WCHAR *url, const WCHAR *name,
        DWORD flags, ULONG *count, XHR_COOKIE **cookies)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    if (xhr->inner) return IXMLHTTPRequest2_GetCookie(xhr->inner, url, name, flags, count, cookies);
    if (count) *count = 0;
    if (cookies) *cookies = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xhr_GetResponseHeader(IXMLHTTPRequest2 *iface, const WCHAR *header, WCHAR **value)
{
    struct xhr *xhr = impl_from_IXMLHTTPRequest2(iface);
    const WCHAR *line, *next, *colon;
    size_t name_len;
    HRESULT hr = S_FALSE;

    if (!xhr->own) return xhr->inner ? IXMLHTTPRequest2_GetResponseHeader(xhr->inner, header, value) : E_ILLEGAL_METHOD_CALL;
    if (!header || !value) return E_INVALIDARG;
    *value = NULL;
    name_len = wcslen(header);
    EnterCriticalSection(&xhr->cs);
    if (!xhr->response_headers) hr = E_ILLEGAL_METHOD_CALL;
    else for (line = xhr->response_headers; *line; line = next)
    {
        if (!(next = wcsstr(line, L"\r\n"))) next = line + wcslen(line);
        colon = wmemchr(line, ':', next - line);
        if (colon && (size_t)(colon - line) == name_len && !_wcsnicmp(line, header, name_len))
        {
            const WCHAR *v = colon + 1;
            size_t n;
            while (v < next && (*v == ' ' || *v == '\t')) v++;
            n = next - v;
            if ((*value = CoTaskMemAlloc((n + 1) * sizeof(WCHAR))))
            {
                memcpy(*value, v, n * sizeof(WCHAR));
                (*value)[n] = 0;
                hr = S_OK;
            }
            else hr = E_OUTOFMEMORY;
            break;
        }
        if (*next) next += 2;
    }
    LeaveCriticalSection(&xhr->cs);
    return hr;
}

static const IXMLHTTPRequest2Vtbl xhr_vtbl =
{
    xhr_QueryInterface,
    xhr_AddRef,
    xhr_Release,
    xhr_Open,
    xhr_Send,
    xhr_Abort,
    xhr_SetCookie,
    xhr_SetCustomResponseStream,
    xhr_SetProperty,
    xhr_SetRequestHeader,
    xhr_GetAllResponseHeaders,
    xhr_GetCookie,
    xhr_GetResponseHeader,
};

/* ------------------------------------------------------------------------
 * Wine's own object, from msxml6.dll (not through the registry, which points here)
 * ------------------------------------------------------------------------ */
static HRESULT create_inner(const CLSID *clsid, IXMLHTTPRequest2 **out)
{
    static HRESULT (WINAPI *get_class)(REFCLSID, REFIID, void **);
    IClassFactory *factory;
    HRESULT hr;

    if (!get_class)
    {
        HMODULE msxml = LoadLibraryW(L"msxml6.dll");
        if (!msxml || !(get_class = (void *)GetProcAddress(msxml, "DllGetClassObject")))
        {
            ERR("msxml6.dll's DllGetClassObject not found (error %lu)\n", GetLastError());
            return CLASS_E_CLASSNOTAVAILABLE;
        }
    }
    if (FAILED(hr = get_class(clsid, &IID_IClassFactory, (void **)&factory))) return hr;
    hr = IClassFactory_CreateInstance(factory, NULL, &IID_IXMLHTTPRequest2_, (void **)out);
    IClassFactory_Release(factory);
    return hr;
}

/* ------------------------------------------------------------------------
 * requests made here (a server is set): HTTP/1.1 over a socket, one per request
 * ------------------------------------------------------------------------ */
static INIT_ONCE own_wsa_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK own_wsa_init(INIT_ONCE *once, void *param, void **context)
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    return TRUE;
}

static void own_reset(struct xhr *xhr)
{
    unsigned int i;
    for (i = 0; i < xhr->header_count; i++) { free(xhr->headers[i].name); free(xhr->headers[i].value); }
    free(xhr->headers);
    xhr->headers = NULL;
    xhr->header_count = 0;
    free(xhr->method); free(xhr->host); free(xhr->port); free(xhr->path);
    xhr->method = xhr->host = xhr->port = xhr->path = NULL;
    free(xhr->response_headers);
    xhr->response_headers = NULL;
    free(xhr->body);
    xhr->body = NULL;
    xhr->body_size = 0;
    if (xhr->callback) IXMLHTTPRequest2Callback_Release(xhr->callback);
    xhr->callback = NULL;
}

static HRESULT own_open(struct xhr *xhr, const WCHAR *method, const WCHAR *url, IXMLHTTPRequest2Callback *callback)
{
    char *u, *p, *host_end, *path;
    HRESULT hr = S_OK;

    if (!method || !url) return E_INVALIDARG;
    if (!(u = utf8_dup(url))) return E_OUTOFMEMORY;
    EnterCriticalSection(&xhr->cs);
    own_reset(xhr);
    xhr->own = TRUE;
    xhr->aborted = xhr->finished = FALSE;
    p = strstr(u, "://");
    p = p ? p + 3 : u;
    for (host_end = p; *host_end && *host_end != '/' && *host_end != '?' && *host_end != '#'; host_end++) ;
    path = *host_end ? host_end : "/";
    {
        char *colon = memchr(p, ':', host_end - p);
        size_t hl = (colon ? colon : host_end) - p;
        if ((xhr->host = malloc(hl + 1))) { memcpy(xhr->host, p, hl); xhr->host[hl] = 0; }
        if (colon) { size_t pl = host_end - colon - 1; if ((xhr->port = malloc(pl + 1))) { memcpy(xhr->port, colon + 1, pl); xhr->port[pl] = 0; } }
        else xhr->port = _strdup("80");
    }
    xhr->path = _strdup(path);
    if ((p = strchr(xhr->path ? xhr->path : "", '#'))) *p = 0;   /* (no fragments on the wire) */
    xhr->method = utf8_dup(method);
    if (!xhr->host || !xhr->port || !xhr->path || !xhr->method) hr = E_OUTOFMEMORY;
    if ((xhr->callback = callback)) IXMLHTTPRequest2Callback_AddRef(callback);
    LeaveCriticalSection(&xhr->cs);
    free(u);
    return hr;
}

static BOOL own_send_all(SOCKET s, const char *data, size_t len)
{
    while (len)
    {
        int n = send(s, data, (int)min(len, 1 << 20), 0);
        if (n <= 0) return FALSE;
        data += n;
        len -= n;
    }
    return TRUE;
}

/* the de-chunked body of a "Transfer-Encoding: chunked" one, in place; its length */
static size_t own_dechunk(char *body, size_t len)
{
    char *in = body, *end = body + len, *out = body;
    while (in < end)
    {
        char *eol = memchr(in, '\n', end - in);
        size_t n;
        if (!eol) break;
        n = strtoul(in, NULL, 16);
        in = eol + 1;
        if (!n || (size_t)(end - in) < n) break;
        memmove(out, in, n);
        out += n;
        in += n;
        if (in < end && *in == '\r') in++;
        if (in < end && *in == '\n') in++;
    }
    return out - body;
}

static DWORD WINAPI own_thread(void *param)
{
    struct xhr *xhr = param;
    IXMLHTTPRequest2 *iface = &xhr->IXMLHTTPRequest2_iface;
    IXMLHTTPRequest2Callback *callback;
    struct addrinfo hints = { 0 }, *list = NULL, *ai;
    SOCKET s = INVALID_SOCKET;
    char *request = NULL, *reply = NULL, *gamertag = NULL, *head_end, *line, *next, phrase[128] = "";
    size_t cap, len = 0, need = (size_t)-1, body_len;
    unsigned int i;
    int n, status = 0;
    DWORD timeout = 60000;
    BOOL chunked = FALSE;
    HRESULT hr = S_OK, com;
    ISequentialStream *out = NULL;
    IStream *memory = NULL;
    WCHAR *headers_w = NULL, *phrase_w = NULL;

    com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    InitOnceExecuteOnce(&own_wsa_once, own_wsa_init, NULL, NULL);
    EnterCriticalSection(&xhr->cs);
    if ((callback = xhr->callback)) IXMLHTTPRequest2Callback_AddRef(callback);
    LeaveCriticalSection(&xhr->cs);

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(xhr->host, xhr->port, &hints, &list)) { hr = HRESULT_FROM_WIN32(WSAHOST_NOT_FOUND); goto done; }
    for (ai = list; ai; ai = ai->ai_next)
    {
        if ((s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol)) == INVALID_SOCKET) continue;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof(timeout));
        if (!connect(s, ai->ai_addr, (int)ai->ai_addrlen)) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    if (s == INVALID_SOCKET) { hr = HRESULT_FROM_WIN32(WSAECONNREFUSED); goto done; }
    EnterCriticalSection(&xhr->cs);
    if (xhr->aborted) { LeaveCriticalSection(&xhr->cs); hr = E_ABORT; goto done; }
    xhr->sock = s;
    LeaveCriticalSection(&xhr->cs);

    /* the request */
    gamertag = sys_xbl_gamertag() ? utf8_dup(sys_xbl_gamertag()) : NULL;
    cap = strlen(xhr->method) + strlen(xhr->path) + strlen(xhr->host) + 256 + xhr->body_size + (gamertag ? strlen(gamertag) : 0);
    for (i = 0; i < xhr->header_count; i++) cap += strlen(xhr->headers[i].name) + strlen(xhr->headers[i].value) + 4;
    if (!(request = malloc(cap))) { hr = E_OUTOFMEMORY; goto done; }
    len = snprintf(request, cap, "%s %s HTTP/1.1\r\nHost: %s:%s\r\n", xhr->method, xhr->path, xhr->host, xhr->port);
    for (i = 0; i < xhr->header_count; i++)
    {
        const char *name = xhr->headers[i].name;
        if (!_stricmp(name, "Host") || !_stricmp(name, "Content-Length") || !_stricmp(name, "Connection")
            || !_stricmp(name, "Accept-Encoding")) continue;
        len += snprintf(request + len, cap - len, "%s: %s\r\n", name, xhr->headers[i].value);
    }
    if (gamertag) len += snprintf(request + len, cap - len, "X-Uwpshim-Gamertag: %s\r\n", gamertag);
    if (xhr->body_size || _stricmp(xhr->method, "GET"))
        len += snprintf(request + len, cap - len, "Content-Length: %lu\r\n", (unsigned long)xhr->body_size);
    len += snprintf(request + len, cap - len, "Connection: close\r\n\r\n");
    if (xhr->body_size) { memcpy(request + len, xhr->body, xhr->body_size); len += xhr->body_size; }
    if (!own_send_all(s, request, len)) { hr = HRESULT_FROM_WIN32(WSAGetLastError() ? WSAGetLastError() : WSAECONNRESET); goto done; }

    /* the response: all of it (the server closes after) */
    cap = 16384;
    len = 0;
    if (!(reply = malloc(cap))) { hr = E_OUTOFMEMORY; goto done; }
    head_end = NULL;
    for (;;)
    {
        if (len + 4096 > cap)
        {
            char *grown = realloc(reply, cap * 2);
            if (!grown) { hr = E_OUTOFMEMORY; goto done; }
            reply = grown;
            cap *= 2;
        }
        n = recv(s, reply + len, (int)(cap - len - 1), 0);
        if (n <= 0) break;
        len += n;
        reply[len] = 0;
        if (!head_end && (head_end = strstr(reply, "\r\n\r\n")))
        {
            char *cl = NULL;
            for (line = reply; line < head_end; line = strstr(line, "\r\n") + 2)
            {
                if (!_strnicmp(line, "Content-Length:", 15)) cl = line + 15;
                if (!_strnicmp(line, "Transfer-Encoding:", 18) && strstr(line, "chunked") && strstr(line, "chunked") < strstr(line, "\r\n")) chunked = TRUE;
            }
            if (cl && !chunked) need = (head_end + 4 - reply) + strtoul(cl, NULL, 10);
            /* (no body after these, whatever Content-Length says) */
            if (!_stricmp(xhr->method, "HEAD") || sscanf(reply, "HTTP/%*s %d", &status) != 1
                || status / 100 == 1 || status == 204 || status == 304)
                need = head_end + 4 - reply;
        }
        if (head_end && len >= need) break;
    }
    EnterCriticalSection(&xhr->cs);
    xhr->sock = INVALID_SOCKET;
    if (xhr->aborted) hr = E_ABORT;
    LeaveCriticalSection(&xhr->cs);
    if (FAILED(hr)) goto done;
    if (!len || !(head_end = strstr(reply, "\r\n\r\n")) || sscanf(reply, "HTTP/%*s %d %127[^\r\n]", &status, phrase) < 1)
    {
        hr = HRESULT_FROM_WIN32(len ? ERROR_INVALID_DATA : WSAECONNRESET);
        goto done;
    }
    *head_end = 0;
    body_len = len - (head_end + 4 - reply);
    if (chunked) body_len = own_dechunk(head_end + 4, body_len);

    /* the headers, as GetAllResponseHeaders gives them: every line after the status line */
    line = strstr(reply, "\r\n");
    line = line ? line + 2 : head_end;
    {
        size_t hl = strlen(line);
        char *joined = malloc(hl + 3);
        if (joined)
        {
            memcpy(joined, line, hl);
            if (hl) { joined[hl] = '\r'; joined[hl + 1] = '\n'; joined[hl + 2] = 0; }
            else joined[0] = 0;
            headers_w = sys_utf8_to_wide(joined, -1);
            free(joined);
        }
    }
    phrase_w = sys_utf8_to_wide(phrase, -1);
    EnterCriticalSection(&xhr->cs);
    free(xhr->response_headers);
    xhr->response_headers = headers_w;
    headers_w = NULL;
    xhr->finished = TRUE;
    LeaveCriticalSection(&xhr->cs);
    TRACE("%s %s -> %d, %lu bytes\n", xhr->method, xhr->path, status, (unsigned long)body_len);

    if (callback) IXMLHTTPRequest2Callback_OnHeadersAvailable(callback, iface, status, phrase_w ? phrase_w : L"");

    /* the body: into the game's stream when it gave one, else a stream of ours */
    EnterCriticalSection(&xhr->cs);
    if ((out = xhr->custom)) ISequentialStream_AddRef(out);
    LeaveCriticalSection(&xhr->cs);
    if (!out)
    {
        if (FAILED(hr = CreateStreamOnHGlobal(NULL, TRUE, &memory))) goto done;
        out = (ISequentialStream *)memory;
        ISequentialStream_AddRef(out);
    }
    for (line = head_end + 4, next = line + body_len; line < next; )
    {
        ULONG put = 0;
        if (FAILED(hr = ISequentialStream_Write(out, line, (ULONG)min((size_t)(next - line), 1 << 20), &put)) || !put)
        {
            if (SUCCEEDED(hr)) hr = E_FAIL;
            goto done;
        }
        line += put;
    }
    if (memory)
    {
        LARGE_INTEGER zero = { { 0 } };
        IStream_Seek(memory, zero, STREAM_SEEK_SET, NULL);
    }
    if (callback)
    {
        IXMLHTTPRequest2Callback_OnDataAvailable(callback, iface, out);
        IXMLHTTPRequest2Callback_OnResponseReceived(callback, iface, out);
    }

done:
    if (FAILED(hr))
    {
        uwpshim_log("route", "%s http://%s:%s%s failed: %#lx\n", xhr->method ? xhr->method : "?", xhr->host ? xhr->host : "?",
                    xhr->port ? xhr->port : "?", xhr->path ? xhr->path : "", (unsigned long)hr);
        if (callback) IXMLHTTPRequest2Callback_OnError(callback, iface, hr);
    }
    EnterCriticalSection(&xhr->cs);
    if (xhr->sock == s) xhr->sock = INVALID_SOCKET;
    LeaveCriticalSection(&xhr->cs);
    if (s != INVALID_SOCKET) closesocket(s);
    if (list) freeaddrinfo(list);
    if (out) ISequentialStream_Release(out);
    if (memory) IStream_Release(memory);
    if (callback) IXMLHTTPRequest2Callback_Release(callback);
    free(request); free(reply); free(gamertag); free(headers_w); free(phrase_w);
    IXMLHTTPRequest2_Release(iface);
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

static HRESULT own_send(struct xhr *xhr, ISequentialStream *body, ULONGLONG size)
{
    HANDLE thread;
    size_t cap = 0;

    if (!xhr->method) return E_ILLEGAL_METHOD_CALL;
    free(xhr->body);
    xhr->body = NULL;
    xhr->body_size = 0;
    if (body)
    {
        /* all of it, now (size, or until the stream ends when it isn't given) */
        for (;;)
        {
            ULONG got = 0;
            HRESULT hr;
            if (size && xhr->body_size >= size) break;
            if (xhr->body_size + 16384 > cap)
            {
                char *grown = realloc(xhr->body, cap = cap ? cap * 2 : 65536);
                if (!grown) return E_OUTOFMEMORY;
                xhr->body = grown;
            }
            hr = ISequentialStream_Read(body, xhr->body + xhr->body_size,
                                        (ULONG)(size ? min(size - xhr->body_size, (ULONGLONG)16384) : 16384), &got);
            if (FAILED(hr) || !got) break;
            xhr->body_size += got;
        }
    }
    IXMLHTTPRequest2_AddRef(&xhr->IXMLHTTPRequest2_iface);   /* the thread's */
    if (!(thread = CreateThread(NULL, 0, own_thread, xhr, 0, NULL)))
    {
        IXMLHTTPRequest2_Release(&xhr->IXMLHTTPRequest2_iface);
        return HRESULT_FROM_WIN32(GetLastError());
    }
    CloseHandle(thread);
    return S_OK;
}

/* ------------------------------------------------------------------------
 * the class factory
 * ------------------------------------------------------------------------ */
struct xhr_factory
{
    IClassFactory IClassFactory_iface;
    const CLSID *clsid;
};

static inline struct xhr_factory *impl_from_IClassFactory(IClassFactory *iface)
{
    return CONTAINING_RECORD(iface, struct xhr_factory, IClassFactory_iface);
}

static HRESULT STDMETHODCALLTYPE factory_QueryInterface(IClassFactory *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IClassFactory))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE factory_AddRef(IClassFactory *iface) { return 2; }
static ULONG STDMETHODCALLTYPE factory_Release(IClassFactory *iface) { return 1; }

static HRESULT STDMETHODCALLTYPE factory_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID riid, void **out)
{
    struct xhr_factory *factory = impl_from_IClassFactory(iface);
    struct xhr *xhr;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(xhr = calloc(1, sizeof(*xhr)))) return E_OUTOFMEMORY;
    xhr->IXMLHTTPRequest2_iface.lpVtbl = &xhr_vtbl;
    xhr->ref = 1;
    xhr->clsid = factory->clsid;
    xhr->sock = INVALID_SOCKET;
    InitializeCriticalSection(&xhr->cs);
    hr = IXMLHTTPRequest2_QueryInterface(&xhr->IXMLHTTPRequest2_iface, riid, out);
    IXMLHTTPRequest2_Release(&xhr->IXMLHTTPRequest2_iface);
    return hr;
}

static HRESULT STDMETHODCALLTYPE factory_LockServer(IClassFactory *iface, BOOL lock) { return S_OK; }

static const IClassFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_CreateInstance,
    factory_LockServer,
};

static struct xhr_factory free_threaded_factory = { { &factory_vtbl }, &CLSID_FreeThreadedXMLHTTP60_ };

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    static LONG said;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!InterlockedExchange(&said, 1))
    {
        const WCHAR *server = sys_xbl_server();
        if (server) uwpshim_log("route", "web requests go to http://%ls (nowhere else)\n", server);
        else uwpshim_log("route", "no server set (\"server\" in xbox_live.json): Microsoft's addresses (Xbox Live, Halo Waypoint ...) are refused, anything else goes as it is\n");
    }
    if (IsEqualCLSID(clsid, &CLSID_FreeThreadedXMLHTTP60_))
        return factory_QueryInterface(&free_threaded_factory.IClassFactory_iface, riid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
