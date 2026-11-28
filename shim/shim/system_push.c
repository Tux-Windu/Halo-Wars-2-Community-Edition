/* uwpshim - Windows.Networking.PushNotifications.PushNotificationChannelManager.
 *
 * There is no Windows Notification Service here.  Creating a channel succeeds
 * and hands out a channel with a placeholder URI; the game registers that URI
 * with its online service (which fails like every other online call) and the
 * channel never receives anything.  Failing the async instead would surface as
 * an exception inside the game's sign-in continuation.
 * IIDs/ABI from toolchain/downloads/windows-rs/Networking_PushNotifications_mod.rs. */

#include "system_private.h"

static const IID IID_IPushNotificationChannelManagerStatics = { 0x8baf9b65, 0x77a1, 0x4588, { 0xbd,0x19, 0x86,0x15,0x29,0xa9,0xdc,0xf0 } };
static const IID IID_IPushNotificationChannel = { 0x2b28102e, 0xef0b, 0x4f39, { 0x9b,0x8a, 0xa3,0xc1,0x94,0xde,0x70,0x81 } };
/* IAsyncOperation<PushNotificationChannel> (pinterface_iid.py) */
static const IID IID_IAsyncOperation_PushNotificationChannel = { 0x54cdb3f4, 0x9435, 0x5af7, { 0x89,0x35, 0x48,0xa6,0xbc,0xdd,0xb7,0xf8 } };

typedef IUnknown IPushReceivedHandler; /* TypedEventHandler<PushNotificationChannel, PushNotificationReceivedEventArgs>, stored only */

typedef struct IPushNotificationChannel IPushNotificationChannel;
typedef struct IPushNotificationChannelVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IPushNotificationChannel *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IPushNotificationChannel *This);
    ULONG (STDMETHODCALLTYPE *Release)(IPushNotificationChannel *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IPushNotificationChannel *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IPushNotificationChannel *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IPushNotificationChannel *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Uri)(IPushNotificationChannel *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_ExpirationTime)(IPushNotificationChannel *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *Close)(IPushNotificationChannel *This);
    HRESULT (STDMETHODCALLTYPE *add_PushNotificationReceived)(IPushNotificationChannel *This, IPushReceivedHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_PushNotificationReceived)(IPushNotificationChannel *This, EventRegistrationToken token);
    END_INTERFACE
} IPushNotificationChannelVtbl;
struct IPushNotificationChannel { CONST_VTBL IPushNotificationChannelVtbl *lpVtbl; };

typedef struct IPushNotificationChannelManagerStatics IPushNotificationChannelManagerStatics;
typedef struct IPushNotificationChannelManagerStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IPushNotificationChannelManagerStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IPushNotificationChannelManagerStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IPushNotificationChannelManagerStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IPushNotificationChannelManagerStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IPushNotificationChannelManagerStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IPushNotificationChannelManagerStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreatePushNotificationChannelForApplicationAsync)(IPushNotificationChannelManagerStatics *This, void **result);
    HRESULT (STDMETHODCALLTYPE *CreatePushNotificationChannelForApplicationAsyncWithId)(IPushNotificationChannelManagerStatics *This, HSTRING application_id, void **result);
    HRESULT (STDMETHODCALLTYPE *CreatePushNotificationChannelForSecondaryTileAsync)(IPushNotificationChannelManagerStatics *This, HSTRING tile_id, void **result);
    END_INTERFACE
} IPushNotificationChannelManagerStaticsVtbl;
struct IPushNotificationChannelManagerStatics { CONST_VTBL IPushNotificationChannelManagerStaticsVtbl *lpVtbl; };

/* ------------------------------------------------------------------------
 * PushNotificationChannel
 * ------------------------------------------------------------------------ */
struct sys_pushchannel
{
    IPushNotificationChannel IPushNotificationChannel_iface;
    LONG ref;
    struct event_list received;
};

static const struct iface_entry sys_pushchannel_ifaces[] =
{
    IFACE_ENTRY(struct sys_pushchannel, IPushNotificationChannel),
};

static void sys_pushchannel_destroy(struct sys_pushchannel *channel)
{
    event_list_clear(&channel->received);
    free(channel);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_pushchannel, IPushNotificationChannel, struct sys_pushchannel, sys_pushchannel_ifaces,
                            L"Windows.Networking.PushNotifications.PushNotificationChannel", sys_pushchannel_destroy)
DEFINE_EVENT_ADD_REMOVE(sys_pushchannel, IPushNotificationChannel, struct sys_pushchannel, PushNotificationReceived, IPushReceivedHandler, received)

static HRESULT STDMETHODCALLTYPE sys_pushchannel_get_Uri(IPushNotificationChannel *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    TRACE("channel %p\n", iface);
    return hstring_from_wide(L"https://uwpshim.invalid/push/" L"Microsoft.HoganThreshold_8wekyb3d8bbwe", value);
}
static HRESULT STDMETHODCALLTYPE sys_pushchannel_get_ExpirationTime(IPushNotificationChannel *iface, DateTime *value)
{
    FILETIME ft;
    if (!value) return E_POINTER;
    GetSystemTimeAsFileTime(&ft);
    value->UniversalTime = (((INT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime) + (INT64)30 * 24 * 3600 * 10000000; /* +30 days */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_pushchannel_Close(IPushNotificationChannel *iface)
{
    TRACE("channel %p\n", iface);
    return S_OK;
}

static const IPushNotificationChannelVtbl sys_pushchannel_vtbl =
{
    sys_pushchannel_QueryInterface,
    sys_pushchannel_AddRef,
    sys_pushchannel_Release,
    sys_pushchannel_GetIids,
    sys_pushchannel_GetRuntimeClassName,
    sys_pushchannel_GetTrustLevel,
    sys_pushchannel_get_Uri,
    sys_pushchannel_get_ExpirationTime,
    sys_pushchannel_Close,
    sys_pushchannel_add_PushNotificationReceived,
    sys_pushchannel_remove_PushNotificationReceived,
};

static HRESULT sys_pushchannel_async(const char *what, void **out)
{
    struct sys_pushchannel *channel;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(channel = calloc(1, sizeof(*channel)))) return E_OUTOFMEMORY;
    channel->IPushNotificationChannel_iface.lpVtbl = &sys_pushchannel_vtbl;
    channel->ref = 1;
    TRACE("%s -> channel %p (placeholder, never receives anything)\n", what, channel);
    return sys_async_unknown(&IID_IAsyncOperation_PushNotificationChannel,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Networking.PushNotifications.PushNotificationChannel>",
                             S_OK, (IUnknown *)&channel->IPushNotificationChannel_iface, out);
}

/* ------------------------------------------------------------------------
 * PushNotificationChannelManager statics
 * ------------------------------------------------------------------------ */
struct sys_pushmgr_factory
{
    IActivationFactory IActivationFactory_iface;
    IPushNotificationChannelManagerStatics IPushNotificationChannelManagerStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_pushmgr_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_pushmgr_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_pushmgr_factory, IPushNotificationChannelManagerStatics),
};

SYS_DEFINE_FACTORY(sys_pushmgr, struct sys_pushmgr_factory, sys_pushmgr_factory_ifaces,
                   L"Windows.Networking.PushNotifications.PushNotificationChannelManager", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_pushmgr_statics, IPushNotificationChannelManagerStatics, struct sys_pushmgr_factory)

static HRESULT STDMETHODCALLTYPE sys_pushmgr_CreateForApplicationAsync(IPushNotificationChannelManagerStatics *iface, void **result)
{
    return sys_pushchannel_async("CreatePushNotificationChannelForApplicationAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_pushmgr_CreateForApplicationAsyncWithId(IPushNotificationChannelManagerStatics *iface, HSTRING application_id, void **result)
{
    TRACE("application id %s\n", debugstr_hstring(application_id));
    return sys_pushchannel_async("CreatePushNotificationChannelForApplicationAsyncWithId", result);
}
static HRESULT STDMETHODCALLTYPE sys_pushmgr_CreateForSecondaryTileAsync(IPushNotificationChannelManagerStatics *iface, HSTRING tile_id, void **result)
{
    TRACE("tile id %s\n", debugstr_hstring(tile_id));
    return sys_pushchannel_async("CreatePushNotificationChannelForSecondaryTileAsync", result);
}

static const IPushNotificationChannelManagerStaticsVtbl sys_pushmgr_statics_vtbl =
{
    sys_pushmgr_statics_QueryInterface,
    sys_pushmgr_statics_AddRef,
    sys_pushmgr_statics_Release,
    sys_pushmgr_statics_GetIids,
    sys_pushmgr_statics_GetRuntimeClassName,
    sys_pushmgr_statics_GetTrustLevel,
    sys_pushmgr_CreateForApplicationAsync,
    sys_pushmgr_CreateForApplicationAsyncWithId,
    sys_pushmgr_CreateForSecondaryTileAsync,
};

static struct sys_pushmgr_factory sys_pushmgr_factory_object =
{
    { &sys_pushmgr_factory_vtbl },
    { &sys_pushmgr_statics_vtbl },
    1,
};
IActivationFactory *sys_pushchannelmanager_factory = &sys_pushmgr_factory_object.IActivationFactory_iface;
