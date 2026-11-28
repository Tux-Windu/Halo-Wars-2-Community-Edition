/* uwpshim - Windows.Networking.Sockets.MessageWebSocket
 *
 * What the Xbox Live SDK's real-time activity service (RTA: live notifications - session
 * changes, presence, friends) connects with, through cpprestsdk's WinRT websocket client.
 * Here it is a small RFC 6455 client over Winsock, and it only ever talks to your own server:
 * wss://<service>.xboxlive.com/<path> becomes ws://<server>/xbl/<service>/<path> (the same
 * mapping as net_xblroute.c uses for the web requests); any other address is refused.
 *
 * One object implements the socket and the objects it hands out for Control and Information
 * (they are only ever used through the socket); OutputStream is its own object, so that closing
 * it (IClosable, as a DataWriter may) doesn't close the socket.  Messages arrive on a thread of
 * the socket's own and are handed to MessageReceived as they come, the way WinRT raises the
 * event on a thread pool thread.
 *
 * IIDs and vtable order from the windows-rs bindings (Networking/Sockets/mod.rs). */

/* (winsock2.h must come before windows.h, which system_private.h includes; and with the same
 * settings it includes it with) */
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
#include <wincrypt.h>
#include <bcrypt.h>

/* (storage group: a completed IAsyncOperationWithProgress<UInt32,UInt32>, and DataReader) */
HRESULT storage_async_uint32(REFIID iid, const WCHAR *class_name, BOOL with_progress, HRESULT error, UINT32 result, void **out);
HRESULT uwpshim_storage_get_factory(const WCHAR *classname, IActivationFactory **out);

#ifndef RO_E_CLOSED
#define RO_E_CLOSED ((HRESULT)0x80000013L)
#endif
#define WS_E_INVALID_SERVER_RESPONSE ((HRESULT)0x80072f78L)   /* WININET_E_INVALID_SERVER_RESPONSE */

/* Windows.Storage.Streams.DataReader statics (layout as storage_private.h); readers as IInspectable */
static const IID IID_ws_DataReaderStatics = { 0x11fcbfc8, 0xf93a, 0x471b, { 0xb1,0x21, 0xf3,0x79,0xe3,0x49,0x31,0x3c } };
typedef struct ws_DataReaderStatics ws_DataReaderStatics;
typedef struct ws_DataReaderStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ws_DataReaderStatics *This, REFIID riid, void **out);
    ULONG (STDMETHODCALLTYPE *AddRef)(ws_DataReaderStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(ws_DataReaderStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ws_DataReaderStatics *This, ULONG *count, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ws_DataReaderStatics *This, HSTRING *name);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ws_DataReaderStatics *This, TrustLevel *level);
    HRESULT (STDMETHODCALLTYPE *FromBuffer)(ws_DataReaderStatics *This, IBuffer *buffer, IInspectable **reader);
    END_INTERFACE
} ws_DataReaderStaticsVtbl;
struct ws_DataReaderStatics { CONST_VTBL ws_DataReaderStaticsVtbl *lpVtbl; };

typedef enum SocketMessageType
{
    SocketMessageType_Binary = 0,
    SocketMessageType_Utf8 = 1,
} SocketMessageType;

typedef enum MessageWebSocketReceiveMode
{
    MessageWebSocketReceiveMode_FullMessage = 0,
    MessageWebSocketReceiveMode_PartialMessage = 1,
} MessageWebSocketReceiveMode;

typedef struct ws_bandwidth_statistics
{
    UINT64 OutboundBitsPerSecond;
    UINT64 InboundBitsPerSecond;
    UINT64 OutboundBitsPerSecondInstability;
    UINT64 InboundBitsPerSecondInstability;
    boolean OutboundBandwidthPeaked;
    boolean InboundBandwidthPeaked;
} ws_bandwidth_statistics;

static const IID IID_IMessageWebSocket = { 0x33727d08, 0x34d5, 0x4746, { 0xad,0x7b, 0x8d,0xde,0x5b,0xc2,0xef,0x88 } };
static const IID IID_IWebSocket = { 0xf877396f, 0x99b1, 0x4e18, { 0xbc,0x08, 0x85,0x0c,0x9a,0xdf,0x15,0x6e } };
static const IID IID_IMessageWebSocketControl = { 0x8118388a, 0xc629, 0x4f0a, { 0x80,0xfb, 0x81,0xfc,0x05,0x53,0x88,0x62 } };
static const IID IID_IMessageWebSocketControl2 = { 0xe30fd791, 0x080c, 0x400a, { 0xa7,0x12, 0x27,0xdf,0xa9,0xe7,0x44,0xd8 } };
static const IID IID_IWebSocketControl = { 0x2ec4bdc3, 0xd9a5, 0x455a, { 0x98,0x11, 0xde,0x24,0xd4,0x53,0x37,0xe9 } };
static const IID IID_IWebSocketInformation = { 0x5e01e316, 0xc92a, 0x47a5, { 0xb2,0x5f, 0x07,0x84,0x76,0x39,0xd1,0x81 } };
static const IID IID_IMessageWebSocketMessageReceivedEventArgs = { 0x478c22ac, 0x4c4b, 0x42ed, { 0x9e,0xd7, 0x1e,0xf9,0xf9,0x4f,0xa3,0xd5 } };
static const IID IID_IMessageWebSocketMessageReceivedEventArgs2 = { 0x89ce06fd, 0xdd6f, 0x4a07, { 0x87,0xf9, 0xf9,0xeb,0x4d,0x89,0xd8,0x3d } };
static const IID IID_IWebSocketClosedEventArgs = { 0xceb78d07, 0xd0a8, 0x4703, { 0xa0,0x91, 0xc8,0xc2,0xc0,0x91,0x5b,0xc3 } };

#define WS_INSPECTABLE(T) \
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(T *This, REFIID riid, void **out); \
    ULONG (STDMETHODCALLTYPE *AddRef)(T *This); \
    ULONG (STDMETHODCALLTYPE *Release)(T *This); \
    HRESULT (STDMETHODCALLTYPE *GetIids)(T *This, ULONG *count, IID **iids); \
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(T *This, HSTRING *name); \
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(T *This, TrustLevel *level);

typedef struct IMessageWebSocket IMessageWebSocket;
typedef struct IMessageWebSocketVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IMessageWebSocket)
    HRESULT (STDMETHODCALLTYPE *get_Control)(IMessageWebSocket *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *get_Information)(IMessageWebSocket *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *add_MessageReceived)(IMessageWebSocket *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_MessageReceived)(IMessageWebSocket *This, EventRegistrationToken token);
    END_INTERFACE
} IMessageWebSocketVtbl;
struct IMessageWebSocket { CONST_VTBL IMessageWebSocketVtbl *lpVtbl; };

typedef struct IWebSocket IWebSocket;
typedef struct IWebSocketVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IWebSocket)
    HRESULT (STDMETHODCALLTYPE *get_OutputStream)(IWebSocket *This, IOutputStream **value);
    HRESULT (STDMETHODCALLTYPE *ConnectAsync)(IWebSocket *This, IUriRuntimeClass *uri, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *SetRequestHeader)(IWebSocket *This, HSTRING name, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *add_Closed)(IWebSocket *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Closed)(IWebSocket *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *CloseWithStatus)(IWebSocket *This, UINT16 code, HSTRING reason);
    END_INTERFACE
} IWebSocketVtbl;
struct IWebSocket { CONST_VTBL IWebSocketVtbl *lpVtbl; };

typedef struct IMessageWebSocketControl IMessageWebSocketControl;
typedef struct IMessageWebSocketControlVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IMessageWebSocketControl)
    HRESULT (STDMETHODCALLTYPE *get_MaxMessageSize)(IMessageWebSocketControl *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_MaxMessageSize)(IMessageWebSocketControl *This, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *get_MessageType)(IMessageWebSocketControl *This, SocketMessageType *value);
    HRESULT (STDMETHODCALLTYPE *put_MessageType)(IMessageWebSocketControl *This, SocketMessageType value);
    END_INTERFACE
} IMessageWebSocketControlVtbl;
struct IMessageWebSocketControl { CONST_VTBL IMessageWebSocketControlVtbl *lpVtbl; };

typedef struct IMessageWebSocketControl2 IMessageWebSocketControl2;
typedef struct IMessageWebSocketControl2Vtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IMessageWebSocketControl2)
    HRESULT (STDMETHODCALLTYPE *get_DesiredUnsolicitedPongInterval)(IMessageWebSocketControl2 *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *put_DesiredUnsolicitedPongInterval)(IMessageWebSocketControl2 *This, TimeSpan value);
    HRESULT (STDMETHODCALLTYPE *get_ActualUnsolicitedPongInterval)(IMessageWebSocketControl2 *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *get_ReceiveMode)(IMessageWebSocketControl2 *This, MessageWebSocketReceiveMode *value);
    HRESULT (STDMETHODCALLTYPE *put_ReceiveMode)(IMessageWebSocketControl2 *This, MessageWebSocketReceiveMode value);
    HRESULT (STDMETHODCALLTYPE *get_ClientCertificate)(IMessageWebSocketControl2 *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *put_ClientCertificate)(IMessageWebSocketControl2 *This, IInspectable *value);
    END_INTERFACE
} IMessageWebSocketControl2Vtbl;
struct IMessageWebSocketControl2 { CONST_VTBL IMessageWebSocketControl2Vtbl *lpVtbl; };

typedef struct IWebSocketControl IWebSocketControl;
typedef struct IWebSocketControlVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IWebSocketControl)
    HRESULT (STDMETHODCALLTYPE *get_OutboundBufferSizeInBytes)(IWebSocketControl *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_OutboundBufferSizeInBytes)(IWebSocketControl *This, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *get_ServerCredential)(IWebSocketControl *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *put_ServerCredential)(IWebSocketControl *This, IInspectable *value);
    HRESULT (STDMETHODCALLTYPE *get_ProxyCredential)(IWebSocketControl *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *put_ProxyCredential)(IWebSocketControl *This, IInspectable *value);
    HRESULT (STDMETHODCALLTYPE *get_SupportedProtocols)(IWebSocketControl *This, IVector_HSTRING **value);
    END_INTERFACE
} IWebSocketControlVtbl;
struct IWebSocketControl { CONST_VTBL IWebSocketControlVtbl *lpVtbl; };

typedef struct IWebSocketInformation IWebSocketInformation;
typedef struct IWebSocketInformationVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IWebSocketInformation)
    HRESULT (STDMETHODCALLTYPE *get_LocalAddress)(IWebSocketInformation *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *get_BandwidthStatistics)(IWebSocketInformation *This, ws_bandwidth_statistics *value);
    HRESULT (STDMETHODCALLTYPE *get_Protocol)(IWebSocketInformation *This, HSTRING *value);
    END_INTERFACE
} IWebSocketInformationVtbl;
struct IWebSocketInformation { CONST_VTBL IWebSocketInformationVtbl *lpVtbl; };

typedef struct IMessageWebSocketMessageReceivedEventArgs IMessageWebSocketMessageReceivedEventArgs;
typedef struct IMessageWebSocketMessageReceivedEventArgsVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IMessageWebSocketMessageReceivedEventArgs)
    HRESULT (STDMETHODCALLTYPE *get_MessageType)(IMessageWebSocketMessageReceivedEventArgs *This, SocketMessageType *value);
    HRESULT (STDMETHODCALLTYPE *GetDataReader)(IMessageWebSocketMessageReceivedEventArgs *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *GetDataStream)(IMessageWebSocketMessageReceivedEventArgs *This, IInputStream **value);
    END_INTERFACE
} IMessageWebSocketMessageReceivedEventArgsVtbl;
struct IMessageWebSocketMessageReceivedEventArgs { CONST_VTBL IMessageWebSocketMessageReceivedEventArgsVtbl *lpVtbl; };

typedef struct IMessageWebSocketMessageReceivedEventArgs2 IMessageWebSocketMessageReceivedEventArgs2;
typedef struct IMessageWebSocketMessageReceivedEventArgs2Vtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IMessageWebSocketMessageReceivedEventArgs2)
    HRESULT (STDMETHODCALLTYPE *get_IsMessageComplete)(IMessageWebSocketMessageReceivedEventArgs2 *This, boolean *value);
    END_INTERFACE
} IMessageWebSocketMessageReceivedEventArgs2Vtbl;
struct IMessageWebSocketMessageReceivedEventArgs2 { CONST_VTBL IMessageWebSocketMessageReceivedEventArgs2Vtbl *lpVtbl; };

typedef struct IWebSocketClosedEventArgs IWebSocketClosedEventArgs;
typedef struct IWebSocketClosedEventArgsVtbl
{
    BEGIN_INTERFACE
    WS_INSPECTABLE(IWebSocketClosedEventArgs)
    HRESULT (STDMETHODCALLTYPE *get_Code)(IWebSocketClosedEventArgs *This, UINT16 *value);
    HRESULT (STDMETHODCALLTYPE *get_Reason)(IWebSocketClosedEventArgs *This, HSTRING *value);
    END_INTERFACE
} IWebSocketClosedEventArgsVtbl;
struct IWebSocketClosedEventArgs { CONST_VTBL IWebSocketClosedEventArgsVtbl *lpVtbl; };

/* TypedEventHandler<TSender, TArgs>: IUnknown + Invoke(sender, args) */
typedef struct ws_handler ws_handler;
typedef struct ws_handlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ws_handler *This, REFIID riid, void **out);
    ULONG (STDMETHODCALLTYPE *AddRef)(ws_handler *This);
    ULONG (STDMETHODCALLTYPE *Release)(ws_handler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(ws_handler *This, void *sender, void *args);
    END_INTERFACE
} ws_handlerVtbl;
struct ws_handler { CONST_VTBL ws_handlerVtbl *lpVtbl; };
#define ws_handler_Invoke(h, s, a) ((h)->lpVtbl->Invoke((h), (s), (a)))
#define IMessageWebSocket_AddRef(p) ((p)->lpVtbl->AddRef(p))
#define IMessageWebSocket_Release(p) ((p)->lpVtbl->Release(p))
#define IMessageWebSocketMessageReceivedEventArgs_Release(p) ((p)->lpVtbl->Release(p))
#define IWebSocketClosedEventArgs_Release(p) ((p)->lpVtbl->Release(p))

enum ws_state { WS_NEW, WS_CONNECTING, WS_OPEN, WS_CLOSED };

struct ws_header { char *name, *value; };

struct ws
{
    IMessageWebSocket IMessageWebSocket_iface;
    IWebSocket IWebSocket_iface;
    IClosable IClosable_iface;
    IMessageWebSocketControl IMessageWebSocketControl_iface;
    IMessageWebSocketControl2 IMessageWebSocketControl2_iface;
    IWebSocketControl IWebSocketControl_iface;
    IWebSocketInformation IWebSocketInformation_iface;
    LONG ref;

    CRITICAL_SECTION cs;        /* everything below but sock reads */
    CRITICAL_SECTION send_cs;   /* one frame at a time on the wire */
    enum ws_state state;
    SocketMessageType message_type;
    UINT32 max_message_size, outbound_buffer;
    MessageWebSocketReceiveMode receive_mode;
    IVector_HSTRING *protocols;
    struct ws_header *headers;
    unsigned int header_count;
    char *protocol;             /* the server's choice */
    SOCKET sock;
    BOOL close_sent, closed_raised;
    struct event_list received, closed;
    struct async_object *connect_op;
    char *host, *port, *path;   /* where to (the server), from ConnectAsync */
    WCHAR *original;            /* the address the game asked for, for the log */
};

static const struct iface_entry ws_ifaces[] =
{
    IFACE_ENTRY(struct ws, IMessageWebSocket),
    IFACE_ENTRY(struct ws, IWebSocket),
    IFACE_ENTRY(struct ws, IClosable),
    IFACE_ENTRY(struct ws, IMessageWebSocketControl),
    IFACE_ENTRY(struct ws, IMessageWebSocketControl2),
    IFACE_ENTRY(struct ws, IWebSocketControl),
    IFACE_ENTRY(struct ws, IWebSocketInformation),
};

static void ws_destroy(struct ws *ws)
{
    unsigned int i;

    if (ws->sock != INVALID_SOCKET) closesocket(ws->sock);
    if (ws->protocols) IVector_HSTRING_Release(ws->protocols);
    for (i = 0; i < ws->header_count; i++) { free(ws->headers[i].name); free(ws->headers[i].value); }
    free(ws->headers);
    free(ws->protocol);
    free(ws->host); free(ws->port); free(ws->path); free(ws->original);
    event_list_clear(&ws->received);
    event_list_clear(&ws->closed);
    if (ws->connect_op) async_release(ws->connect_op);
    DeleteCriticalSection(&ws->send_cs);
    DeleteCriticalSection(&ws->cs);
    free(ws);
}

DEFINE_PRIMARY_IINSPECTABLE(ws, IMessageWebSocket, struct ws, ws_ifaces,
                            L"Windows.Networking.Sockets.MessageWebSocket", ws_destroy)
DEFINE_IINSPECTABLE(ws_socket, IWebSocket, struct ws, IMessageWebSocket_iface)
DEFINE_IINSPECTABLE(ws_closable, IClosable, struct ws, IMessageWebSocket_iface)
DEFINE_IINSPECTABLE(ws_control, IMessageWebSocketControl, struct ws, IMessageWebSocket_iface)
DEFINE_IINSPECTABLE(ws_control2, IMessageWebSocketControl2, struct ws, IMessageWebSocket_iface)
DEFINE_IINSPECTABLE(ws_wscontrol, IWebSocketControl, struct ws, IMessageWebSocket_iface)
DEFINE_IINSPECTABLE(ws_info, IWebSocketInformation, struct ws, IMessageWebSocket_iface)

/* ------------------------------------------------------------------------
 * helpers
 * ------------------------------------------------------------------------ */
static INIT_ONCE wsa_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK wsa_init(INIT_ONCE *once, void *param, void **context)
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    return TRUE;
}

static void random_bytes(BYTE *out, ULONG n)
{
    if (BCryptGenRandom(NULL, out, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG))
    {
        ULONG i;
        for (i = 0; i < n; i++) out[i] = (BYTE)(GetTickCount() * 2654435761u >> (i % 24));
    }
}

static char *str_ndup(const char *s, size_t n)
{
    char *out = malloc(n + 1);
    if (out) { memcpy(out, s, n); out[n] = 0; }
    return out;
}

static BOOL ends_with_ci(const WCHAR *s, size_t len, const WCHAR *suffix)
{
    size_t n = wcslen(suffix);
    return len >= n && !_wcsnicmp(s + len - n, suffix, n);
}

/* wss://<service>.xboxlive.com/<path> -> host/port/path of your server, path /xbl/<service>/<path>.
 * FALSE (refused) for anything else, or when no server is set. */
static BOOL route(const WCHAR *url, char **host, char **port, char **path)
{
    const WCHAR *server = sys_xbl_server(), *h, *end, *colon, *rest;
    char *server8, *p, *rest8;
    size_t svc, len;

    *host = *port = *path = NULL;
    if (!server || !url || !(h = wcsstr(url, L"://"))) return FALSE;
    h += 3;
    for (end = h; *end && *end != '/' && *end != '?' && *end != '#'; end++) ;
    for (colon = h; colon < end && *colon != ':'; colon++) ;
    if (!ends_with_ci(h, colon - h, L"xboxlive.com")) return FALSE;
    svc = wcscspn(h, L".:");
    if (svc > (size_t)(colon - h)) svc = colon - h;
    rest = *end ? end : L"/";

    if (!(server8 = sys_wide_to_utf8(server, -1))) return FALSE;
    if ((p = strchr(server8, '/'))) *p = 0;
    if ((p = strrchr(server8, ':')))
    {
        *host = str_ndup(server8, p - server8);
        *port = _strdup(p + 1);
    }
    else
    {
        *host = _strdup(server8);
        *port = _strdup("80");
    }
    free(server8);
    rest8 = sys_wide_to_utf8(rest, -1);
    len = svc + (rest8 ? strlen(rest8) : 1) + 16;
    if ((*path = malloc(len)))
    {
        char svc8[64];
        WideCharToMultiByte(CP_UTF8, 0, h, (int)min(svc, 63), svc8, sizeof(svc8), NULL, NULL);
        svc8[min(svc, 63)] = 0;
        snprintf(*path, len, "/xbl/%s%s", svc8, rest8 ? rest8 : "/");
    }
    free(rest8);
    if (!*host || !*port || !*path)
    {
        free(*host); free(*port); free(*path);
        *host = *port = *path = NULL;
        return FALSE;
    }
    return TRUE;
}

static BOOL send_all(SOCKET s, const char *data, size_t len)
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

/* one masked frame (clients always mask) */
static HRESULT ws_send_frame(struct ws *ws, int opcode, const BYTE *data, UINT64 len)
{
    BYTE header[14], mask[4], *frame;
    size_t n = 0, i;
    BOOL ok;

    header[n++] = 0x80 | opcode;
    if (len < 126) header[n++] = 0x80 | (BYTE)len;
    else if (len < 65536) { header[n++] = 0x80 | 126; header[n++] = (BYTE)(len >> 8); header[n++] = (BYTE)len; }
    else
    {
        header[n++] = 0x80 | 127;
        for (i = 0; i < 8; i++) header[n++] = (BYTE)(len >> (56 - 8 * i));
    }
    random_bytes(mask, 4);
    memcpy(header + n, mask, 4);
    n += 4;
    if (!(frame = malloc(n + len))) return E_OUTOFMEMORY;
    memcpy(frame, header, n);
    for (i = 0; i < len; i++) frame[n + i] = data[i] ^ mask[i & 3];

    EnterCriticalSection(&ws->send_cs);
    ok = ws->sock != INVALID_SOCKET && send_all(ws->sock, (const char *)frame, n + len);
    LeaveCriticalSection(&ws->send_cs);
    free(frame);
    return ok ? S_OK : HRESULT_FROM_WIN32(WSAGetLastError() ? WSAGetLastError() : WSAECONNRESET);
}

static HRESULT ws_send_close(struct ws *ws, UINT16 code, const char *reason)
{
    BYTE payload[125];
    size_t n = 0, r = reason ? min(strlen(reason), sizeof(payload) - 2) : 0;
    BOOL already;

    EnterCriticalSection(&ws->cs);
    already = ws->close_sent;
    ws->close_sent = TRUE;
    LeaveCriticalSection(&ws->cs);
    if (already) return S_OK;
    payload[n++] = code >> 8;
    payload[n++] = code & 0xff;
    memcpy(payload + n, reason, r);
    return ws_send_frame(ws, 8, payload, n + r);
}

/* ------------------------------------------------------------------------
 * MessageReceived / Closed event args
 * ------------------------------------------------------------------------ */
struct ws_message
{
    IMessageWebSocketMessageReceivedEventArgs IMessageWebSocketMessageReceivedEventArgs_iface;
    IMessageWebSocketMessageReceivedEventArgs2 IMessageWebSocketMessageReceivedEventArgs2_iface;
    LONG ref;
    SocketMessageType type;
    BYTE *data;
    UINT32 size;
};

static const struct iface_entry ws_message_ifaces[] =
{
    IFACE_ENTRY(struct ws_message, IMessageWebSocketMessageReceivedEventArgs),
    IFACE_ENTRY(struct ws_message, IMessageWebSocketMessageReceivedEventArgs2),
};

static void ws_message_destroy(struct ws_message *msg)
{
    free(msg->data);
    free(msg);
}

DEFINE_PRIMARY_IINSPECTABLE(ws_message, IMessageWebSocketMessageReceivedEventArgs, struct ws_message, ws_message_ifaces,
                            L"Windows.Networking.Sockets.MessageWebSocketMessageReceivedEventArgs", ws_message_destroy)
DEFINE_IINSPECTABLE(ws_message2, IMessageWebSocketMessageReceivedEventArgs2, struct ws_message,
                    IMessageWebSocketMessageReceivedEventArgs_iface)

static HRESULT STDMETHODCALLTYPE ws_message_get_MessageType(IMessageWebSocketMessageReceivedEventArgs *iface, SocketMessageType *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageWebSocketMessageReceivedEventArgs(iface)->type;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_message_GetDataReader(IMessageWebSocketMessageReceivedEventArgs *iface, IInspectable **value)
{
    struct ws_message *msg = impl_from_IMessageWebSocketMessageReceivedEventArgs(iface);
    IActivationFactory *factory = NULL;
    ws_DataReaderStatics *statics = NULL;
    IBuffer *buffer = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_buffer_create(msg->data, msg->size, &buffer))) return hr;
    if (SUCCEEDED(hr = uwpshim_storage_get_factory(L"Windows.Storage.Streams.DataReader", &factory)) &&
        SUCCEEDED(hr = IActivationFactory_QueryInterface(factory, &IID_ws_DataReaderStatics, (void **)&statics)))
    {
        hr = statics->lpVtbl->FromBuffer(statics, buffer, value);
        statics->lpVtbl->Release(statics);
    }
    if (factory) IActivationFactory_Release(factory);
    IBuffer_Release(buffer);
    return hr;
}

static HRESULT STDMETHODCALLTYPE ws_message_GetDataStream(IMessageWebSocketMessageReceivedEventArgs *iface, IInputStream **value)
{
    FIXME("not implemented (the Xbox Live SDK uses GetDataReader)\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IMessageWebSocketMessageReceivedEventArgsVtbl ws_message_vtbl =
{
    ws_message_QueryInterface, ws_message_AddRef, ws_message_Release,
    ws_message_GetIids, ws_message_GetRuntimeClassName, ws_message_GetTrustLevel,
    ws_message_get_MessageType, ws_message_GetDataReader, ws_message_GetDataStream,
};

static HRESULT STDMETHODCALLTYPE ws_message2_get_IsMessageComplete(IMessageWebSocketMessageReceivedEventArgs2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static const IMessageWebSocketMessageReceivedEventArgs2Vtbl ws_message2_vtbl =
{
    ws_message2_QueryInterface, ws_message2_AddRef, ws_message2_Release,
    ws_message2_GetIids, ws_message2_GetRuntimeClassName, ws_message2_GetTrustLevel,
    ws_message2_get_IsMessageComplete,
};

struct ws_closed
{
    IWebSocketClosedEventArgs IWebSocketClosedEventArgs_iface;
    LONG ref;
    UINT16 code;
    WCHAR *reason;
};

static const struct iface_entry ws_closed_ifaces[] =
{
    IFACE_ENTRY(struct ws_closed, IWebSocketClosedEventArgs),
};

static void ws_closed_destroy(struct ws_closed *args)
{
    free(args->reason);
    free(args);
}

DEFINE_PRIMARY_IINSPECTABLE(ws_closed, IWebSocketClosedEventArgs, struct ws_closed, ws_closed_ifaces,
                            L"Windows.Networking.Sockets.WebSocketClosedEventArgs", ws_closed_destroy)

static HRESULT STDMETHODCALLTYPE ws_closed_get_Code(IWebSocketClosedEventArgs *iface, UINT16 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IWebSocketClosedEventArgs(iface)->code;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_closed_get_Reason(IWebSocketClosedEventArgs *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(impl_from_IWebSocketClosedEventArgs(iface)->reason, value);
}

static const IWebSocketClosedEventArgsVtbl ws_closed_vtbl =
{
    ws_closed_QueryInterface, ws_closed_AddRef, ws_closed_Release,
    ws_closed_GetIids, ws_closed_GetRuntimeClassName, ws_closed_GetTrustLevel,
    ws_closed_get_Code, ws_closed_get_Reason,
};

static void raise_handlers(struct event_list *list, void *sender, void *args)
{
    IUnknown **handlers;
    unsigned int i, count;

    EnterCriticalSection(&uwpshim_cs);
    count = event_list_snapshot(list, &handlers);
    LeaveCriticalSection(&uwpshim_cs);
    for (i = 0; i < count; i++) ws_handler_Invoke((ws_handler *)handlers[i], sender, args);
    event_list_release_snapshot(handlers, count);
}

static void ws_raise_message(struct ws *ws, int opcode, BYTE *data, UINT32 size)
{
    struct ws_message *msg;

    if (!(msg = calloc(1, sizeof(*msg)))) { free(data); return; }
    msg->IMessageWebSocketMessageReceivedEventArgs_iface.lpVtbl = &ws_message_vtbl;
    msg->IMessageWebSocketMessageReceivedEventArgs2_iface.lpVtbl = &ws_message2_vtbl;
    msg->ref = 1;
    msg->type = opcode == 1 ? SocketMessageType_Utf8 : SocketMessageType_Binary;
    msg->data = data;
    msg->size = size;
    TRACE("ws %p: %u byte %s message\n", ws, size, opcode == 1 ? "text" : "binary");
    raise_handlers(&ws->received, &ws->IMessageWebSocket_iface, &msg->IMessageWebSocketMessageReceivedEventArgs_iface);
    IMessageWebSocketMessageReceivedEventArgs_Release(&msg->IMessageWebSocketMessageReceivedEventArgs_iface);
}

/* once: the socket is done (closed by either side, or broken) */
static void ws_raise_closed(struct ws *ws, UINT16 code, const char *reason)
{
    struct ws_closed *args;
    BOOL already;

    EnterCriticalSection(&ws->cs);
    already = ws->closed_raised;
    ws->closed_raised = TRUE;
    ws->state = WS_CLOSED;
    LeaveCriticalSection(&ws->cs);
    if (already) return;
    uwpshim_log("ws", "closed %ls (%u%s%s)\n", ws->original ? ws->original : L"", code, reason && *reason ? ": " : "",
                reason ? reason : "");
    if (!(args = calloc(1, sizeof(*args)))) return;
    args->IWebSocketClosedEventArgs_iface.lpVtbl = &ws_closed_vtbl;
    args->ref = 1;
    args->code = code;
    args->reason = sys_utf8_to_wide(reason ? reason : "", -1);
    raise_handlers(&ws->closed, &ws->IWebSocket_iface, &args->IWebSocketClosedEventArgs_iface);
    IWebSocketClosedEventArgs_Release(&args->IWebSocketClosedEventArgs_iface);
}

/* ------------------------------------------------------------------------
 * the socket's thread: connect, handshake, then read frames until it's over
 * ------------------------------------------------------------------------ */
struct reader
{
    BYTE *buf;
    size_t fill, cap;
};

/* until at least n bytes are buffered; FALSE when the connection ended */
static BOOL reader_need(struct ws *ws, struct reader *r, size_t n)
{
    while (r->fill < n)
    {
        int got;
        if (r->cap < n || r->cap - r->fill < 4096)
        {
            size_t cap = max(n, r->fill + 65536);
            BYTE *b = realloc(r->buf, cap);
            if (!b) return FALSE;
            r->buf = b;
            r->cap = cap;
        }
        got = recv(ws->sock, (char *)r->buf + r->fill, (int)(r->cap - r->fill), 0);
        if (got <= 0) return FALSE;
        r->fill += got;
    }
    return TRUE;
}

static void reader_consume(struct reader *r, size_t n)
{
    memmove(r->buf, r->buf + n, r->fill - n);
    r->fill -= n;
}

static HRESULT ws_handshake(struct ws *ws, struct reader *r)
{
    BYTE key_bytes[16];
    char key[40], *request, *p, *end_headers, *line;
    DWORD key_len = sizeof(key);
    size_t len = 1024, used = 0;
    unsigned int i;
    UINT32 nproto = 0;
    const WCHAR *gamertag = sys_xbl_gamertag();
    int status = 0;
    HRESULT hr = S_OK;

    random_bytes(key_bytes, sizeof(key_bytes));
    CryptBinaryToStringA(key_bytes, sizeof(key_bytes), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, key, &key_len);

    EnterCriticalSection(&ws->cs);
    for (i = 0; i < ws->header_count; i++) len += strlen(ws->headers[i].name) + strlen(ws->headers[i].value) + 4;
    if (ws->protocols) IVector_HSTRING_get_Size(ws->protocols, &nproto);
    len += nproto * 128 + strlen(ws->path) + strlen(ws->host);
    if (!(request = malloc(len))) { LeaveCriticalSection(&ws->cs); return E_OUTOFMEMORY; }
    used += snprintf(request + used, len - used,
                     "GET %s HTTP/1.1\r\nHost: %s:%s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                     "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n", ws->path, ws->host, ws->port, key);
    if (nproto)
    {
        used += snprintf(request + used, len - used, "Sec-WebSocket-Protocol: ");
        for (i = 0; i < nproto; i++)
        {
            HSTRING s = NULL;
            char *s8;
            if (FAILED(IVector_HSTRING_GetAt(ws->protocols, i, &s))) continue;
            s8 = sys_wide_to_utf8(hstring_wide(s), -1);
            used += snprintf(request + used, len - used, "%s%.100s", i ? ", " : "", s8 ? s8 : "");
            free(s8);
            WindowsDeleteString(s);
        }
        used += snprintf(request + used, len - used, "\r\n");
    }
    for (i = 0; i < ws->header_count; i++)
        used += snprintf(request + used, len - used, "%s: %s\r\n", ws->headers[i].name, ws->headers[i].value);
    LeaveCriticalSection(&ws->cs);
    if (gamertag)
    {
        char *g = sys_wide_to_utf8(gamertag, -1);
        if (g && used + strlen(g) + 32 < len) used += snprintf(request + used, len - used, "X-Uwpshim-Gamertag: %s\r\n", g);
        free(g);
    }
    used += snprintf(request + used, len - used, "\r\n");
    if (!send_all(ws->sock, request, used)) hr = HRESULT_FROM_WIN32(WSAGetLastError());
    free(request);
    if (FAILED(hr)) return hr;


    /* the response's headers */
    for (;;)
    {
        size_t i2;
        end_headers = NULL;
        for (i2 = 0; i2 + 4 <= r->fill; i2++)
            if (!memcmp(r->buf + i2, "\r\n\r\n", 4)) { end_headers = (char *)r->buf + i2; break; }
        if (end_headers) break;
        if (r->fill > 65536) return E_FAIL;
        if (!reader_need(ws, r, r->fill + 1)) return HRESULT_FROM_WIN32(WSAECONNRESET);
    }
    *end_headers = 0;
    sscanf((char *)r->buf, "HTTP/%*s %d", &status);
    if (status != 101)
    {
        p = strchr((char *)r->buf, '\r');
        uwpshim_log("ws", "the server said no: %.*s\n", p ? (int)(p - (char *)r->buf) : 80, (char *)r->buf);
        return WS_E_INVALID_SERVER_RESPONSE;
    }
    for (line = strstr((char *)r->buf, "\r\n"); line && line < end_headers; line = strstr(line, "\r\n"))
    {
        line += 2;
        if (!_strnicmp(line, "Sec-WebSocket-Protocol:", 23))
        {
            const char *v = line + 23, *e;
            while (*v == ' ') v++;
            e = strstr(v, "\r\n");
            EnterCriticalSection(&ws->cs);
            free(ws->protocol);
            ws->protocol = str_ndup(v, e ? (size_t)(e - v) : strlen(v));
            LeaveCriticalSection(&ws->cs);
        }
    }
    reader_consume(r, end_headers + 4 - (char *)r->buf);
    return S_OK;
}

static HRESULT ws_connect(struct ws *ws)
{
    struct addrinfo hints = { 0 }, *list = NULL, *ai;
    SOCKET s = INVALID_SOCKET;
    int err;

    InitOnceExecuteOnce(&wsa_once, wsa_init, NULL, NULL);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if ((err = getaddrinfo(ws->host, ws->port, &hints, &list))) return HRESULT_FROM_WIN32(err);
    for (ai = list; ai; ai = ai->ai_next)
    {
        s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (!connect(s, ai->ai_addr, (int)ai->ai_addrlen)) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(list);
    if (s == INVALID_SOCKET) return HRESULT_FROM_WIN32(WSAECONNREFUSED);
    {
        BOOL nodelay = TRUE;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));
    }
    EnterCriticalSection(&ws->send_cs);
    ws->sock = s;
    LeaveCriticalSection(&ws->send_cs);
    return S_OK;
}

static DWORD WINAPI ws_thread(void *param)
{
    struct ws *ws = param;
    struct reader r = { 0 };
    BYTE *message = NULL;
    size_t message_size = 0;
    int message_opcode = 0;
    UINT16 close_code = 1006;
    char close_reason[126] = "connection lost";
    struct async_object *op;
    HRESULT hr, com;

    /* (the game's handlers are called from here: a multithreaded-apartment thread, as the thread
     * pool's are on Windows) */
    com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    hr = ws_connect(ws);
    if (SUCCEEDED(hr)) hr = ws_handshake(ws, &r);

    EnterCriticalSection(&ws->cs);
    ws->state = SUCCEEDED(hr) ? WS_OPEN : WS_CLOSED;
    op = ws->connect_op;
    ws->connect_op = NULL;
    LeaveCriticalSection(&ws->cs);
    if (SUCCEEDED(hr))
        uwpshim_log("ws", "connected %ls -> ws://%s:%s%s%s%s\n", ws->original, ws->host, ws->port, ws->path,
                    ws->protocol ? " protocol " : "", ws->protocol ? ws->protocol : "");
    else
        uwpshim_log("ws", "couldn't connect %ls -> ws://%s:%s%s (%#lx)\n", ws->original, ws->host, ws->port, ws->path,
                    (unsigned long)hr);
    if (op)
    {
        async_complete(op, hr, FALSE);
        async_release(op);
    }
    if (FAILED(hr)) goto done;

    for (;;)
    {
        BYTE b0, b1, mask[4] = { 0 };
        UINT64 len;
        size_t head = 2, i;
        BOOL fin, masked;
        int opcode;
        BYTE *payload;

        if (!reader_need(ws, &r, 2)) break;
        b0 = r.buf[0]; b1 = r.buf[1];
        fin = !!(b0 & 0x80);
        opcode = b0 & 0x0f;
        masked = !!(b1 & 0x80);
        len = b1 & 0x7f;
        if (len == 126)
        {
            if (!reader_need(ws, &r, 4)) break;
            len = (r.buf[2] << 8) | r.buf[3];
            head = 4;
        }
        else if (len == 127)
        {
            if (!reader_need(ws, &r, 10)) break;
            for (len = 0, i = 0; i < 8; i++) len = (len << 8) | r.buf[2 + i];
            head = 10;
        }
        if (len > 64 * 1024 * 1024) { close_code = 1009; strcpy(close_reason, "message too big"); ws_send_close(ws, 1009, ""); break; }
        if (masked)
        {
            if (!reader_need(ws, &r, head + 4)) break;
            memcpy(mask, r.buf + head, 4);
            head += 4;
        }
        if (!reader_need(ws, &r, head + (size_t)len)) break;
        payload = r.buf + head;
        if (masked) for (i = 0; i < len; i++) payload[i] ^= mask[i & 3];

        switch (opcode)
        {
        case 0: /* continuation */
        case 1: /* text */
        case 2: /* binary */
        {
            BYTE *grown;
            if (opcode) { message_opcode = opcode; message_size = 0; }
            if (!(grown = realloc(message, message_size + len + 1))) goto broken;
            message = grown;
            memcpy(message + message_size, payload, (size_t)len);
            message_size += (size_t)len;
            if (fin)
            {
                message[message_size] = 0;
                ws_raise_message(ws, message_opcode, message, (UINT32)message_size);   /* (takes it over) */
                message = NULL;
                message_size = 0;
            }
            break;
        }
        case 8: /* close */
            close_code = len >= 2 ? (payload[0] << 8) | payload[1] : 1005;
            snprintf(close_reason, sizeof(close_reason), "%.*s", len > 2 ? (int)min(len - 2, 123) : 0, (char *)payload + 2);
            ws_send_close(ws, close_code == 1005 ? 1000 : close_code, "");
            reader_consume(&r, head + (size_t)len);
            goto done;
        case 9: /* ping */
            ws_send_frame(ws, 10, payload, len);
            break;
        default: /* pong, reserved */
            break;
        }
        reader_consume(&r, head + (size_t)len);
    }
broken:
    ;
done:
    free(message);
    free(r.buf);
    EnterCriticalSection(&ws->send_cs);
    if (ws->sock != INVALID_SOCKET)
    {
        shutdown(ws->sock, SD_BOTH);
        closesocket(ws->sock);
        ws->sock = INVALID_SOCKET;
    }
    LeaveCriticalSection(&ws->send_cs);
    if (SUCCEEDED(hr)) ws_raise_closed(ws, close_code, close_reason);
    IMessageWebSocket_Release(&ws->IMessageWebSocket_iface);
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

/* ------------------------------------------------------------------------
 * the output stream (what the SDK's DataWriter writes messages to)
 * ------------------------------------------------------------------------ */
struct ws_output
{
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    LONG ref;
    struct ws *ws;
};

static const struct iface_entry ws_output_ifaces[] =
{
    IFACE_ENTRY(struct ws_output, IOutputStream),
    IFACE_ENTRY(struct ws_output, IClosable),
};

static void ws_output_destroy(struct ws_output *out)
{
    IMessageWebSocket_Release(&out->ws->IMessageWebSocket_iface);
    free(out);
}

DEFINE_PRIMARY_IINSPECTABLE(ws_output, IOutputStream, struct ws_output, ws_output_ifaces,
                            L"Windows.Networking.Sockets.MessageWebSocketOutputStream", ws_output_destroy)
DEFINE_IINSPECTABLE_(ws_output_closable, IClosable, struct ws_output, ws_output_from_IClosable, IClosable_iface,
                     &impl->IOutputStream_iface)

/* each write is one message, of the type Control.MessageType says */
static HRESULT STDMETHODCALLTYPE ws_output_WriteAsync(IOutputStream *iface, IBuffer *buffer,
                                                      IAsyncOperationWithProgress_UINT32_UINT32 **operation)
{
    struct ws *ws = impl_from_IOutputStream(iface)->ws;
    BYTE *data = NULL;
    UINT32 length = 0;
    enum ws_state state;
    int opcode;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = sys_buffer_bytes(buffer, &data, &length, NULL))) return hr;
    EnterCriticalSection(&ws->cs);
    state = ws->state;
    opcode = ws->message_type == SocketMessageType_Utf8 ? 1 : 2;
    LeaveCriticalSection(&ws->cs);
    if (state != WS_OPEN) hr = RO_E_CLOSED;
    else hr = ws_send_frame(ws, opcode, data, length);
    TRACE("ws %p: sent %u bytes, hr %#lx\n", ws, length, (unsigned long)hr);
    return storage_async_uint32(&IID_IAsyncOperationWithProgress_UINT32_UINT32,
                                L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt32,UInt32>", TRUE, hr,
                                SUCCEEDED(hr) ? length : 0, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE ws_output_FlushAsync(IOutputStream *iface, IAsyncOperation_boolean **operation)
{
    if (!operation) return E_POINTER;
    return sys_async_boolean(&IID_IAsyncOperation_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, TRUE,
                             (void **)operation);
}

static const IOutputStreamVtbl ws_output_vtbl =
{
    ws_output_QueryInterface, ws_output_AddRef, ws_output_Release,
    ws_output_GetIids, ws_output_GetRuntimeClassName, ws_output_GetTrustLevel,
    ws_output_WriteAsync, ws_output_FlushAsync,
};

static HRESULT STDMETHODCALLTYPE ws_output_closable_Close(IClosable *iface)
{
    return S_OK;   /* (the socket stays open: that's the socket's own Close) */
}

static const IClosableVtbl ws_output_closable_vtbl =
{
    ws_output_closable_QueryInterface, ws_output_closable_AddRef, ws_output_closable_Release,
    ws_output_closable_GetIids, ws_output_closable_GetRuntimeClassName, ws_output_closable_GetTrustLevel,
    ws_output_closable_Close,
};

/* ------------------------------------------------------------------------
 * IMessageWebSocket
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE ws_get_Control(IMessageWebSocket *iface, IInspectable **value)
{
    struct ws *ws = impl_from_IMessageWebSocket(iface);
    if (!value) return E_POINTER;
    *value = (IInspectable *)&ws->IMessageWebSocketControl_iface;
    IInspectable_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_get_Information(IMessageWebSocket *iface, IInspectable **value)
{
    struct ws *ws = impl_from_IMessageWebSocket(iface);
    if (!value) return E_POINTER;
    *value = (IInspectable *)&ws->IWebSocketInformation_iface;
    IInspectable_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_add_MessageReceived(IMessageWebSocket *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct ws *ws = impl_from_IMessageWebSocket(iface);
    HRESULT hr;
    if (!handler || !token) return E_INVALIDARG;
    EnterCriticalSection(&uwpshim_cs);
    hr = event_list_add(&ws->received, handler, token);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE ws_remove_MessageReceived(IMessageWebSocket *iface, EventRegistrationToken token)
{
    struct ws *ws = impl_from_IMessageWebSocket(iface);
    HRESULT hr;
    EnterCriticalSection(&uwpshim_cs);
    hr = event_list_remove(&ws->received, token);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static const IMessageWebSocketVtbl ws_vtbl =
{
    ws_QueryInterface, ws_AddRef, ws_Release, ws_GetIids, ws_GetRuntimeClassName, ws_GetTrustLevel,
    ws_get_Control, ws_get_Information, ws_add_MessageReceived, ws_remove_MessageReceived,
};

/* ------------------------------------------------------------------------
 * IWebSocket
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE ws_socket_get_OutputStream(IWebSocket *iface, IOutputStream **value)
{
    struct ws *ws = impl_from_IWebSocket(iface);
    struct ws_output *out;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(out = calloc(1, sizeof(*out)))) return E_OUTOFMEMORY;
    out->IOutputStream_iface.lpVtbl = &ws_output_vtbl;
    out->IClosable_iface.lpVtbl = &ws_output_closable_vtbl;
    out->ref = 1;
    out->ws = ws;
    IMessageWebSocket_AddRef(&ws->IMessageWebSocket_iface);
    *value = &out->IOutputStream_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_socket_ConnectAsync(IWebSocket *iface, IUriRuntimeClass *uri, IAsyncAction **operation)
{
    struct ws *ws = impl_from_IWebSocket(iface);
    struct async_object *op;
    HSTRING text = NULL;
    HANDLE thread;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!uri) return E_INVALIDARG;
    if (FAILED(hr = IUriRuntimeClass_get_AbsoluteUri(uri, &text))) return hr;

    EnterCriticalSection(&ws->cs);
    if (ws->state != WS_NEW)
    {
        LeaveCriticalSection(&ws->cs);
        WindowsDeleteString(text);
        return E_ILLEGAL_METHOD_CALL;
    }
    free(ws->original);
    ws->original = sys_wide_dup(hstring_wide(text));
    WindowsDeleteString(text);
    if (!route(ws->original, &ws->host, &ws->port, &ws->path))
    {
        LeaveCriticalSection(&ws->cs);
        uwpshim_log("ws", "refused %ls (not the server's: nothing leaves for anywhere else)\n", ws->original);
        return sys_async_action(E_ACCESSDENIED, operation);
    }
    if (FAILED(hr = async_create(ASYNC_ACTION, &op)))
    {
        LeaveCriticalSection(&ws->cs);
        return hr;
    }
    ws->state = WS_CONNECTING;
    ws->connect_op = op;
    async_addref(op);
    LeaveCriticalSection(&ws->cs);

    *operation = async_action_iface(op);   /* (the reference async_create gave) */
    IMessageWebSocket_AddRef(&ws->IMessageWebSocket_iface);   /* the thread's */
    if (!(thread = CreateThread(NULL, 0, ws_thread, ws, 0, NULL)))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        EnterCriticalSection(&ws->cs);
        ws->state = WS_CLOSED;
        ws->connect_op = NULL;
        LeaveCriticalSection(&ws->cs);
        async_complete(op, hr, FALSE);
        async_release(op);
        IMessageWebSocket_Release(&ws->IMessageWebSocket_iface);
        return S_OK;
    }
    CloseHandle(thread);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_socket_SetRequestHeader(IWebSocket *iface, HSTRING name, HSTRING value)
{
    struct ws *ws = impl_from_IWebSocket(iface);
    struct ws_header *grown;
    char *n, *v;

    if (!name || !WindowsGetStringLen(name)) return E_INVALIDARG;
    n = sys_wide_to_utf8(hstring_wide(name), -1);
    v = sys_wide_to_utf8(hstring_wide(value), -1);
    if (!n || !v || strpbrk(n, "\r\n:") || strpbrk(v, "\r\n")) { free(n); free(v); return E_INVALIDARG; }
    EnterCriticalSection(&ws->cs);
    if (!(grown = realloc(ws->headers, (ws->header_count + 1) * sizeof(*grown))))
    {
        LeaveCriticalSection(&ws->cs);
        free(n); free(v);
        return E_OUTOFMEMORY;
    }
    ws->headers = grown;
    ws->headers[ws->header_count].name = n;
    ws->headers[ws->header_count].value = v;
    ws->header_count++;
    LeaveCriticalSection(&ws->cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_socket_add_Closed(IWebSocket *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct ws *ws = impl_from_IWebSocket(iface);
    HRESULT hr;
    if (!handler || !token) return E_INVALIDARG;
    EnterCriticalSection(&uwpshim_cs);
    hr = event_list_add(&ws->closed, handler, token);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE ws_socket_remove_Closed(IWebSocket *iface, EventRegistrationToken token)
{
    struct ws *ws = impl_from_IWebSocket(iface);
    HRESULT hr;
    EnterCriticalSection(&uwpshim_cs);
    hr = event_list_remove(&ws->closed, token);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

/* a close frame; the server answers with its own and the socket's thread ends it (Closed) */
static HRESULT ws_close(struct ws *ws, UINT16 code, const WCHAR *reason)
{
    enum ws_state state;
    char *r = sys_wide_to_utf8(reason ? reason : L"", -1);

    EnterCriticalSection(&ws->cs);
    state = ws->state;
    LeaveCriticalSection(&ws->cs);
    if (state == WS_OPEN) ws_send_close(ws, code, r);
    else if (state == WS_CONNECTING)
    {
        EnterCriticalSection(&ws->send_cs);
        if (ws->sock != INVALID_SOCKET) shutdown(ws->sock, SD_BOTH);
        LeaveCriticalSection(&ws->send_cs);
    }
    free(r);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_socket_CloseWithStatus(IWebSocket *iface, UINT16 code, HSTRING reason)
{
    return ws_close(impl_from_IWebSocket(iface), code, hstring_wide(reason));
}

static const IWebSocketVtbl ws_socket_vtbl =
{
    ws_socket_QueryInterface, ws_socket_AddRef, ws_socket_Release,
    ws_socket_GetIids, ws_socket_GetRuntimeClassName, ws_socket_GetTrustLevel,
    ws_socket_get_OutputStream, ws_socket_ConnectAsync, ws_socket_SetRequestHeader,
    ws_socket_add_Closed, ws_socket_remove_Closed, ws_socket_CloseWithStatus,
};

static HRESULT STDMETHODCALLTYPE ws_closable_Close(IClosable *iface)
{
    return ws_close(impl_from_IClosable(iface), 1000, L"");
}

static const IClosableVtbl ws_closable_vtbl =
{
    ws_closable_QueryInterface, ws_closable_AddRef, ws_closable_Release,
    ws_closable_GetIids, ws_closable_GetRuntimeClassName, ws_closable_GetTrustLevel,
    ws_closable_Close,
};

/* ------------------------------------------------------------------------
 * Control (MessageWebSocketControl)
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE ws_control_get_MaxMessageSize(IMessageWebSocketControl *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageWebSocketControl(iface)->max_message_size;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control_put_MaxMessageSize(IMessageWebSocketControl *iface, UINT32 value)
{
    impl_from_IMessageWebSocketControl(iface)->max_message_size = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control_get_MessageType(IMessageWebSocketControl *iface, SocketMessageType *value)
{
    struct ws *ws = impl_from_IMessageWebSocketControl(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&ws->cs);
    *value = ws->message_type;
    LeaveCriticalSection(&ws->cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control_put_MessageType(IMessageWebSocketControl *iface, SocketMessageType value)
{
    struct ws *ws = impl_from_IMessageWebSocketControl(iface);
    if (value != SocketMessageType_Binary && value != SocketMessageType_Utf8) return E_INVALIDARG;
    EnterCriticalSection(&ws->cs);
    ws->message_type = value;
    LeaveCriticalSection(&ws->cs);
    return S_OK;
}

static const IMessageWebSocketControlVtbl ws_control_vtbl =
{
    ws_control_QueryInterface, ws_control_AddRef, ws_control_Release,
    ws_control_GetIids, ws_control_GetRuntimeClassName, ws_control_GetTrustLevel,
    ws_control_get_MaxMessageSize, ws_control_put_MaxMessageSize,
    ws_control_get_MessageType, ws_control_put_MessageType,
};

static HRESULT STDMETHODCALLTYPE ws_control2_get_DesiredUnsolicitedPongInterval(IMessageWebSocketControl2 *iface, TimeSpan *value)
{
    if (!value) return E_POINTER;
    value->Duration = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_put_DesiredUnsolicitedPongInterval(IMessageWebSocketControl2 *iface, TimeSpan value)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_get_ActualUnsolicitedPongInterval(IMessageWebSocketControl2 *iface, TimeSpan *value)
{
    if (!value) return E_POINTER;
    value->Duration = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_get_ReceiveMode(IMessageWebSocketControl2 *iface, MessageWebSocketReceiveMode *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageWebSocketControl2(iface)->receive_mode;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_put_ReceiveMode(IMessageWebSocketControl2 *iface, MessageWebSocketReceiveMode value)
{
    /* (messages are always handed over whole; a partial-mode reader just sees each one complete) */
    impl_from_IMessageWebSocketControl2(iface)->receive_mode = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_get_ClientCertificate(IMessageWebSocketControl2 *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_control2_put_ClientCertificate(IMessageWebSocketControl2 *iface, IInspectable *value)
{
    return S_OK;
}

static const IMessageWebSocketControl2Vtbl ws_control2_vtbl =
{
    ws_control2_QueryInterface, ws_control2_AddRef, ws_control2_Release,
    ws_control2_GetIids, ws_control2_GetRuntimeClassName, ws_control2_GetTrustLevel,
    ws_control2_get_DesiredUnsolicitedPongInterval, ws_control2_put_DesiredUnsolicitedPongInterval,
    ws_control2_get_ActualUnsolicitedPongInterval, ws_control2_get_ReceiveMode, ws_control2_put_ReceiveMode,
    ws_control2_get_ClientCertificate, ws_control2_put_ClientCertificate,
};

static HRESULT STDMETHODCALLTYPE ws_wscontrol_get_OutboundBufferSizeInBytes(IWebSocketControl *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IWebSocketControl(iface)->outbound_buffer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_wscontrol_put_OutboundBufferSizeInBytes(IWebSocketControl *iface, UINT32 value)
{
    impl_from_IWebSocketControl(iface)->outbound_buffer = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_wscontrol_get_credential(IWebSocketControl *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_wscontrol_put_credential(IWebSocketControl *iface, IInspectable *value)
{
    return S_OK;   /* (your server needs none) */
}

static HRESULT STDMETHODCALLTYPE ws_wscontrol_get_SupportedProtocols(IWebSocketControl *iface, IVector_HSTRING **value)
{
    struct ws *ws = impl_from_IWebSocketControl(iface);
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&ws->cs);
    if (!ws->protocols) hr = sys_string_vector_create(NULL, 0, TRUE, &ws->protocols);
    if (SUCCEEDED(hr))
    {
        *value = ws->protocols;
        IVector_HSTRING_AddRef(*value);
    }
    LeaveCriticalSection(&ws->cs);
    return hr;
}

static const IWebSocketControlVtbl ws_wscontrol_vtbl =
{
    ws_wscontrol_QueryInterface, ws_wscontrol_AddRef, ws_wscontrol_Release,
    ws_wscontrol_GetIids, ws_wscontrol_GetRuntimeClassName, ws_wscontrol_GetTrustLevel,
    ws_wscontrol_get_OutboundBufferSizeInBytes, ws_wscontrol_put_OutboundBufferSizeInBytes,
    ws_wscontrol_get_credential, ws_wscontrol_put_credential,
    ws_wscontrol_get_credential, ws_wscontrol_put_credential,
    ws_wscontrol_get_SupportedProtocols,
};

/* ------------------------------------------------------------------------
 * Information (MessageWebSocketInformation)
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE ws_info_get_LocalAddress(IWebSocketInformation *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_info_get_BandwidthStatistics(IWebSocketInformation *iface, ws_bandwidth_statistics *value)
{
    if (!value) return E_POINTER;
    memset(value, 0, sizeof(*value));
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ws_info_get_Protocol(IWebSocketInformation *iface, HSTRING *value)
{
    struct ws *ws = impl_from_IWebSocketInformation(iface);
    WCHAR *w;
    HRESULT hr;

    if (!value) return E_POINTER;
    EnterCriticalSection(&ws->cs);
    w = sys_utf8_to_wide(ws->protocol ? ws->protocol : "", -1);
    LeaveCriticalSection(&ws->cs);
    hr = hstring_from_wide(w ? w : L"", value);
    free(w);
    return hr;
}

static const IWebSocketInformationVtbl ws_info_vtbl =
{
    ws_info_QueryInterface, ws_info_AddRef, ws_info_Release,
    ws_info_GetIids, ws_info_GetRuntimeClassName, ws_info_GetTrustLevel,
    ws_info_get_LocalAddress, ws_info_get_BandwidthStatistics, ws_info_get_Protocol,
};

/* ------------------------------------------------------------------------
 * the class: new MessageWebSocket()
 * ------------------------------------------------------------------------ */
static HRESULT ws_create(IInspectable **out)
{
    struct ws *ws;

    if (!(ws = calloc(1, sizeof(*ws)))) return E_OUTOFMEMORY;
    ws->IMessageWebSocket_iface.lpVtbl = &ws_vtbl;
    ws->IWebSocket_iface.lpVtbl = &ws_socket_vtbl;
    ws->IClosable_iface.lpVtbl = &ws_closable_vtbl;
    ws->IMessageWebSocketControl_iface.lpVtbl = &ws_control_vtbl;
    ws->IMessageWebSocketControl2_iface.lpVtbl = &ws_control2_vtbl;
    ws->IWebSocketControl_iface.lpVtbl = &ws_wscontrol_vtbl;
    ws->IWebSocketInformation_iface.lpVtbl = &ws_info_vtbl;
    ws->ref = 1;
    InitializeCriticalSection(&ws->cs);
    InitializeCriticalSection(&ws->send_cs);
    ws->state = WS_NEW;
    ws->message_type = SocketMessageType_Binary;
    ws->max_message_size = 0x7fffffff;
    ws->outbound_buffer = 0x10000;
    ws->sock = INVALID_SOCKET;
    *out = (IInspectable *)&ws->IMessageWebSocket_iface;
    return S_OK;
}

struct ws_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static const struct iface_entry ws_factory_ifaces[] =
{
    IFACE_ENTRY(struct ws_factory, IActivationFactory),
};

static HRESULT STDMETHODCALLTYPE ws_activate(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return ws_create(instance);
}

SYS_DEFINE_FACTORY(ws, struct ws_factory, ws_factory_ifaces, L"Windows.Networking.Sockets.MessageWebSocket", ws_activate)

static struct ws_factory ws_factory_object = { { &ws_factory_vtbl }, 1 };
IActivationFactory *sys_messagewebsocket_factory = &ws_factory_object.IActivationFactory_iface;
