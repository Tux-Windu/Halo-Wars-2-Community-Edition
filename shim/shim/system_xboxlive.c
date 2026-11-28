/* uwpshim - Windows.Networking.XboxLive.XboxLiveDeviceAddress
 *
 * What an Xbox Live game puts in a multiplayer session so that other players' machines can
 * reach this one: an opaque "snapshot" (bytes, or base64).  On Windows it describes a secure
 * device association; here the game's traffic goes through your own server's relay, so the
 * snapshot only has to be a stable, comparable token: it holds this machine's IPv4 address,
 * the multiplayer port and the local profile's xuid.
 *
 *   "HW2A" | version 1 | 0 | port (BE16) | IPv4 (4) | xuid (BE64)   = 20 bytes
 *
 * IIDs and vtable order from the windows-rs bindings (Networking/XboxLive/mod.rs). */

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

typedef enum XboxLiveNetworkAccessKind
{
    XboxLiveNetworkAccessKind_Open = 0,
    XboxLiveNetworkAccessKind_Moderate = 1,
    XboxLiveNetworkAccessKind_Strict = 2,
} XboxLiveNetworkAccessKind;

static const IID IID_IXboxLiveDeviceAddress = { 0xf5bbd279, 0x3c86, 0x4b57, { 0xa3,0x1a, 0xb9,0x46,0x24,0x08,0xfd,0x01 } };
static const IID IID_IXboxLiveDeviceAddressStatics = { 0x5954a819, 0x4a79, 0x4931, { 0x82,0x7c, 0x7f,0x50,0x3e,0x96,0x32,0x63 } };

typedef struct IXboxLiveDeviceAddress IXboxLiveDeviceAddress;
typedef struct IXboxLiveDeviceAddressVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IXboxLiveDeviceAddress *This, REFIID riid, void **out);
    ULONG (STDMETHODCALLTYPE *AddRef)(IXboxLiveDeviceAddress *This);
    ULONG (STDMETHODCALLTYPE *Release)(IXboxLiveDeviceAddress *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IXboxLiveDeviceAddress *This, ULONG *count, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IXboxLiveDeviceAddress *This, HSTRING *name);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IXboxLiveDeviceAddress *This, TrustLevel *level);
    HRESULT (STDMETHODCALLTYPE *add_SnapshotChanged)(IXboxLiveDeviceAddress *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_SnapshotChanged)(IXboxLiveDeviceAddress *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *GetSnapshotAsBase64)(IXboxLiveDeviceAddress *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *GetSnapshotAsBuffer)(IXboxLiveDeviceAddress *This, IBuffer **value);
    HRESULT (STDMETHODCALLTYPE *GetSnapshotAsBytes)(IXboxLiveDeviceAddress *This, UINT32 size, BYTE *buffer, UINT32 *written);
    HRESULT (STDMETHODCALLTYPE *Compare)(IXboxLiveDeviceAddress *This, IXboxLiveDeviceAddress *other, INT32 *result);
    HRESULT (STDMETHODCALLTYPE *get_IsValid)(IXboxLiveDeviceAddress *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_IsLocal)(IXboxLiveDeviceAddress *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_NetworkAccessKind)(IXboxLiveDeviceAddress *This, XboxLiveNetworkAccessKind *value);
    END_INTERFACE
} IXboxLiveDeviceAddressVtbl;
struct IXboxLiveDeviceAddress { CONST_VTBL IXboxLiveDeviceAddressVtbl *lpVtbl; };

typedef struct IXboxLiveDeviceAddressStatics IXboxLiveDeviceAddressStatics;
typedef struct IXboxLiveDeviceAddressStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IXboxLiveDeviceAddressStatics *This, REFIID riid, void **out);
    ULONG (STDMETHODCALLTYPE *AddRef)(IXboxLiveDeviceAddressStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IXboxLiveDeviceAddressStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IXboxLiveDeviceAddressStatics *This, ULONG *count, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IXboxLiveDeviceAddressStatics *This, HSTRING *name);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IXboxLiveDeviceAddressStatics *This, TrustLevel *level);
    HRESULT (STDMETHODCALLTYPE *CreateFromSnapshotBase64)(IXboxLiveDeviceAddressStatics *This, HSTRING base64, IXboxLiveDeviceAddress **value);
    HRESULT (STDMETHODCALLTYPE *CreateFromSnapshotBuffer)(IXboxLiveDeviceAddressStatics *This, IBuffer *buffer, IXboxLiveDeviceAddress **value);
    HRESULT (STDMETHODCALLTYPE *CreateFromSnapshotBytes)(IXboxLiveDeviceAddressStatics *This, UINT32 size, const BYTE *buffer, IXboxLiveDeviceAddress **value);
    HRESULT (STDMETHODCALLTYPE *GetLocal)(IXboxLiveDeviceAddressStatics *This, IXboxLiveDeviceAddress **value);
    HRESULT (STDMETHODCALLTYPE *get_MaxSnapshotBytesSize)(IXboxLiveDeviceAddressStatics *This, UINT32 *value);
    END_INTERFACE
} IXboxLiveDeviceAddressStaticsVtbl;
struct IXboxLiveDeviceAddressStatics { CONST_VTBL IXboxLiveDeviceAddressStaticsVtbl *lpVtbl; };

#define SNAPSHOT_MAX 512
#define MULTIPLAYER_PORT 13514     /* networkmanifest.xml's MulitplayerLive socket */

/* ------------------------------------------------------------------------
 * an address
 * ------------------------------------------------------------------------ */
struct xbl_address
{
    IXboxLiveDeviceAddress IXboxLiveDeviceAddress_iface;
    LONG ref;
    UINT32 size;
    BYTE bytes[SNAPSHOT_MAX];
};

static const struct iface_entry xbl_address_ifaces[] =
{
    IFACE_ENTRY(struct xbl_address, IXboxLiveDeviceAddress),
};

static void xbl_address_destroy(struct xbl_address *address)
{
    free(address);
}

DEFINE_PRIMARY_IINSPECTABLE(xbl_address, IXboxLiveDeviceAddress, struct xbl_address, xbl_address_ifaces,
                            L"Windows.Networking.XboxLive.XboxLiveDeviceAddress", xbl_address_destroy)
static const IXboxLiveDeviceAddressVtbl xbl_address_vtbl_;

static BYTE local_snapshot[20];
static INIT_ONCE local_once = INIT_ONCE_STATIC_INIT;

/* this machine's first IPv4 address that isn't loopback (or 127.0.0.1) */
static void local_ipv4(BYTE out[4])
{
    char host[256];
    struct addrinfo hints = { 0 }, *list = NULL, *ai;
    WSADATA wsa;

    out[0] = 127; out[1] = 0; out[2] = 0; out[3] = 1;
    if (WSAStartup(MAKEWORD(2, 2), &wsa)) return;
    hints.ai_family = AF_INET;
    if (!gethostname(host, sizeof(host)) && !getaddrinfo(host, NULL, &hints, &list))
    {
        for (ai = list; ai; ai = ai->ai_next)
        {
            const BYTE *ip = (const BYTE *)&((struct sockaddr_in *)ai->ai_addr)->sin_addr;
            if (ip[0] == 127) continue;
            memcpy(out, ip, 4);
            break;
        }
        freeaddrinfo(list);
    }
    WSACleanup();
}

static BOOL CALLBACK make_local_snapshot(INIT_ONCE *once, void *param, void **context)
{
    const WCHAR *xuid = sys_xbl_xuid();
    UINT64 id = xuid ? _wcstoui64(xuid, NULL, 10) : 0;
    BYTE *p = local_snapshot;
    int i;

    memcpy(p, "HW2A", 4);
    p[4] = 1;
    p[5] = 0;
    p[6] = MULTIPLAYER_PORT >> 8;
    p[7] = MULTIPLAYER_PORT & 0xff;
    local_ipv4(p + 8);
    for (i = 0; i < 8; i++) p[12 + i] = (BYTE)(id >> (56 - 8 * i));
    uwpshim_log("xbl", "local device address: %u.%u.%u.%u:%u, xuid %ls\n", p[8], p[9], p[10], p[11],
                MULTIPLAYER_PORT, xuid ? xuid : L"(none)");
    return TRUE;
}

static HRESULT xbl_address_create(const BYTE *bytes, UINT32 size, IXboxLiveDeviceAddress **out)
{
    struct xbl_address *address;

    if (!out) return E_POINTER;
    *out = NULL;
    if (size > SNAPSHOT_MAX) return E_INVALIDARG;
    if (!(address = calloc(1, sizeof(*address)))) return E_OUTOFMEMORY;
    address->IXboxLiveDeviceAddress_iface.lpVtbl = &xbl_address_vtbl_;
    address->ref = 1;
    address->size = size;
    if (size) memcpy(address->bytes, bytes, size);
    *out = &address->IXboxLiveDeviceAddress_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_add_SnapshotChanged(IXboxLiveDeviceAddress *iface, IUnknown *handler, EventRegistrationToken *token)
{
    /* (the snapshot never changes here) */
    static LONG next;
    if (!token) return E_POINTER;
    token->value = InterlockedIncrement(&next);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_remove_SnapshotChanged(IXboxLiveDeviceAddress *iface, EventRegistrationToken token)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_GetSnapshotAsBase64(IXboxLiveDeviceAddress *iface, HSTRING *value)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    WCHAR text[SNAPSHOT_MAX * 2];
    DWORD len = ARRAY_SIZE(text);

    if (!value) return E_POINTER;
    if (!CryptBinaryToStringW(address->bytes, address->size, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, text, &len))
        return HRESULT_FROM_WIN32(GetLastError());
    return WindowsCreateString(text, len, value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_GetSnapshotAsBuffer(IXboxLiveDeviceAddress *iface, IBuffer **value)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    if (!value) return E_POINTER;
    return sys_buffer_create(address->bytes, address->size, value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_GetSnapshotAsBytes(IXboxLiveDeviceAddress *iface, UINT32 size, BYTE *buffer, UINT32 *written)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    if (!written) return E_POINTER;
    *written = address->size;
    if (!buffer || size < address->size) return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    memcpy(buffer, address->bytes, address->size);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_Compare(IXboxLiveDeviceAddress *iface, IXboxLiveDeviceAddress *other, INT32 *result)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    BYTE theirs[SNAPSHOT_MAX];
    UINT32 len = 0;
    int c;
    HRESULT hr;

    if (!result) return E_POINTER;
    if (!other) return E_INVALIDARG;
    if (FAILED(hr = other->lpVtbl->GetSnapshotAsBytes(other, sizeof(theirs), theirs, &len))) return hr;
    c = memcmp(address->bytes, theirs, min(address->size, len));
    if (!c) c = address->size < len ? -1 : address->size > len ? 1 : 0;
    *result = c < 0 ? -1 : c > 0 ? 1 : 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_get_IsValid(IXboxLiveDeviceAddress *iface, boolean *value)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    if (!value) return E_POINTER;
    *value = address->size >= 4 && !memcmp(address->bytes, "HW2A", 4);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_get_IsLocal(IXboxLiveDeviceAddress *iface, boolean *value)
{
    struct xbl_address *address = impl_from_IXboxLiveDeviceAddress(iface);
    if (!value) return E_POINTER;
    InitOnceExecuteOnce(&local_once, make_local_snapshot, NULL, NULL);
    *value = address->size == sizeof(local_snapshot) && !memcmp(address->bytes, local_snapshot, sizeof(local_snapshot));
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xbl_address_get_NetworkAccessKind(IXboxLiveDeviceAddress *iface, XboxLiveNetworkAccessKind *value)
{
    if (!value) return E_POINTER;
    *value = XboxLiveNetworkAccessKind_Open;
    return S_OK;
}

static const IXboxLiveDeviceAddressVtbl xbl_address_vtbl_ =
{
    xbl_address_QueryInterface,
    xbl_address_AddRef,
    xbl_address_Release,
    xbl_address_GetIids,
    xbl_address_GetRuntimeClassName,
    xbl_address_GetTrustLevel,
    xbl_address_add_SnapshotChanged,
    xbl_address_remove_SnapshotChanged,
    xbl_address_GetSnapshotAsBase64,
    xbl_address_GetSnapshotAsBuffer,
    xbl_address_GetSnapshotAsBytes,
    xbl_address_Compare,
    xbl_address_get_IsValid,
    xbl_address_get_IsLocal,
    xbl_address_get_NetworkAccessKind,
};

/* ------------------------------------------------------------------------
 * the class's statics
 * ------------------------------------------------------------------------ */
struct xbl_address_factory
{
    IActivationFactory IActivationFactory_iface;
    IXboxLiveDeviceAddressStatics IXboxLiveDeviceAddressStatics_iface;
    LONG ref;
};

static const struct iface_entry xbl_address_factory_ifaces[] =
{
    IFACE_ENTRY(struct xbl_address_factory, IActivationFactory),
    IFACE_ENTRY(struct xbl_address_factory, IXboxLiveDeviceAddressStatics),
};

SYS_DEFINE_FACTORY(xbl_address, struct xbl_address_factory, xbl_address_factory_ifaces,
                   L"Windows.Networking.XboxLive.XboxLiveDeviceAddress", sys_factory_no_activate)
SYS_DEFINE_STATICS(xbl_address_statics, IXboxLiveDeviceAddressStatics, struct xbl_address_factory)

static HRESULT STDMETHODCALLTYPE xbl_address_statics_CreateFromSnapshotBase64(IXboxLiveDeviceAddressStatics *iface,
        HSTRING base64, IXboxLiveDeviceAddress **value)
{
    BYTE bytes[SNAPSHOT_MAX];
    DWORD len = sizeof(bytes);
    UINT32 n;
    const WCHAR *text = WindowsGetStringRawBuffer(base64, &n);

    if (!CryptStringToBinaryW(text, n, CRYPT_STRING_BASE64, bytes, &len, NULL, NULL)) return E_INVALIDARG;
    return xbl_address_create(bytes, len, value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_statics_CreateFromSnapshotBuffer(IXboxLiveDeviceAddressStatics *iface,
        IBuffer *buffer, IXboxLiveDeviceAddress **value)
{
    BYTE *data;
    UINT32 length, capacity;
    HRESULT hr;

    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = sys_buffer_bytes(buffer, &data, &length, &capacity))) return hr;
    return xbl_address_create(data, length, value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_statics_CreateFromSnapshotBytes(IXboxLiveDeviceAddressStatics *iface,
        UINT32 size, const BYTE *buffer, IXboxLiveDeviceAddress **value)
{
    if (size && !buffer) return E_INVALIDARG;
    return xbl_address_create(buffer, size, value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_statics_GetLocal(IXboxLiveDeviceAddressStatics *iface, IXboxLiveDeviceAddress **value)
{
    InitOnceExecuteOnce(&local_once, make_local_snapshot, NULL, NULL);
    return xbl_address_create(local_snapshot, sizeof(local_snapshot), value);
}

static HRESULT STDMETHODCALLTYPE xbl_address_statics_get_MaxSnapshotBytesSize(IXboxLiveDeviceAddressStatics *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = SNAPSHOT_MAX;
    return S_OK;
}

static const IXboxLiveDeviceAddressStaticsVtbl xbl_address_statics_vtbl =
{
    xbl_address_statics_QueryInterface,
    xbl_address_statics_AddRef,
    xbl_address_statics_Release,
    xbl_address_statics_GetIids,
    xbl_address_statics_GetRuntimeClassName,
    xbl_address_statics_GetTrustLevel,
    xbl_address_statics_CreateFromSnapshotBase64,
    xbl_address_statics_CreateFromSnapshotBuffer,
    xbl_address_statics_CreateFromSnapshotBytes,
    xbl_address_statics_GetLocal,
    xbl_address_statics_get_MaxSnapshotBytesSize,
};

static struct xbl_address_factory xbl_address_factory_object =
{
    { &xbl_address_factory_vtbl },
    { &xbl_address_statics_vtbl },
    1,
};

IActivationFactory *sys_xbldeviceaddress_factory = &xbl_address_factory_object.IActivationFactory_iface;
