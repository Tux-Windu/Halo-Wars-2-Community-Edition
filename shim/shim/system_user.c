/* uwpshim - Windows.System.User: exactly one local, locally authenticated user
 * (the profile from system_webauth.c when enabled, else a plain local user).
 * UserWatcher only completes enumeration.  IIDs/ABI from
 * toolchain/downloads/windows-rs/System_mod.rs. */

#include "system_private.h"

static const IID IID_IUserStatics = { 0x155eb23b, 0x242a, 0x45e0, { 0xa2,0xe9, 0x31,0x71,0xfc,0x6a,0x7f,0xdd } };
static const IID IID_IUserWatcher = { 0x155eb23b, 0x242a, 0x45e0, { 0xa2,0xe9, 0x31,0x71,0xfc,0x6a,0x7f,0xbb } };
/* IVectorView/IIterable/IIterator<User>, IAsyncOperation<IVectorView<User>>, IAsyncOperation<IInspectable> (pinterface_iid.py) */
static const IID IID_IVectorView_User = { 0x8cbd762a, 0x1222, 0x5ee5, { 0xb7,0x45, 0x48,0x9e,0x7a,0x42,0xc6,0xec } };
static const IID IID_IIterable_User = { 0xd1bacd1f, 0x0376, 0x5823, { 0x8c,0x29, 0x1d,0x45,0xb9,0xf4,0xc1,0x91 } };
static const IID IID_IIterator_User = { 0x326fe162, 0x582b, 0x5659, { 0xb8,0xa4, 0x68,0xff,0x0f,0x52,0x57,0x45 } };
static const IID IID_IAsyncOperation_IVectorView_User = { 0x49a0746e, 0xd795, 0x5ec0, { 0x95,0x3a, 0x6f,0x83,0x61,0x94,0x47,0xa4 } };

typedef enum UserWatcherStatus { UserWatcherStatus_Created = 0, UserWatcherStatus_Started = 1, UserWatcherStatus_EnumerationCompleted = 2, UserWatcherStatus_Stopping = 3, UserWatcherStatus_Stopped = 4, UserWatcherStatus_Aborted = 5 } UserWatcherStatus;
typedef IUnknown IUserHandler;

/* IUser, UserType, UserAuthenticationStatus: toolchain/include/windows.system.h */

typedef struct IUserWatcher IUserWatcher;
typedef struct IUserWatcherVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUserWatcher *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUserWatcher *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUserWatcher *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IUserWatcher *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IUserWatcher *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IUserWatcher *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IUserWatcher *This, UserWatcherStatus *value);
    HRESULT (STDMETHODCALLTYPE *Start)(IUserWatcher *This);
    HRESULT (STDMETHODCALLTYPE *Stop)(IUserWatcher *This);
    HRESULT (STDMETHODCALLTYPE *add_Added)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Added)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_Removed)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Removed)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_Updated)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Updated)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_AuthenticationStatusChanging)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_AuthenticationStatusChanging)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_AuthenticationStatusChanged)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_AuthenticationStatusChanged)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_EnumerationCompleted)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_EnumerationCompleted)(IUserWatcher *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *add_Stopped)(IUserWatcher *This, IUserHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Stopped)(IUserWatcher *This, EventRegistrationToken token);
    END_INTERFACE
} IUserWatcherVtbl;
struct IUserWatcher { CONST_VTBL IUserWatcherVtbl *lpVtbl; };

typedef struct IUserStatics IUserStatics;
typedef struct IUserStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUserStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUserStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUserStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IUserStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IUserStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IUserStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateWatcher)(IUserStatics *This, IUserWatcher **result);
    HRESULT (STDMETHODCALLTYPE *FindAllAsync)(IUserStatics *This, void **result);
    HRESULT (STDMETHODCALLTYPE *FindAllAsyncByType)(IUserStatics *This, UserType type, void **result);
    HRESULT (STDMETHODCALLTYPE *FindAllAsyncByTypeAndStatus)(IUserStatics *This, UserType type, UserAuthenticationStatus status, void **result);
    HRESULT (STDMETHODCALLTYPE *GetFromId)(IUserStatics *This, HSTRING non_roamable_id, IUser **result);
    END_INTERFACE
} IUserStaticsVtbl;
struct IUserStatics { CONST_VTBL IUserStaticsVtbl *lpVtbl; };

/* ------------------------------------------------------------------------
 * The local user (static singleton)
 * ------------------------------------------------------------------------ */
struct sys_user
{
    IUser IUser_iface;
    LONG ref;
};
static const struct iface_entry sys_user_ifaces[] = { IFACE_ENTRY(struct sys_user, IUser) };
DEFINE_PRIMARY_IINSPECTABLE(sys_user, IUser, struct sys_user, sys_user_ifaces, L"Windows.System.User", STATIC_OBJECT_DESTROY)

static const WCHAR *sys_user_name(void)
{
    const WCHAR *gamertag = sys_xbl_gamertag();
    return gamertag ? gamertag : L"Player";
}
static HRESULT STDMETHODCALLTYPE sys_user_get_NonRoamableId(IUser *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"uwpshim-local-user-1", value);
}
static HRESULT STDMETHODCALLTYPE sys_user_get_AuthenticationStatus(IUser *iface, UserAuthenticationStatus *value)
{
    if (!value) return E_POINTER;
    *value = UserAuthenticationStatus_LocallyAuthenticated;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_user_get_Type(IUser *iface, UserType *value)
{
    if (!value) return E_POINTER;
    *value = UserType_LocalUser;
    return S_OK;
}
/* KnownUserProperties: DisplayName, FirstName, LastName, AccountName, PrincipalName, ProviderName, DomainName, GuestHost, SessionInitiationProtocolUri */
static HRESULT STDMETHODCALLTYPE sys_user_GetPropertyAsync(IUser *iface, HSTRING name, IAsyncOperation_IInspectable **result)
{
    const WCHAR *key = hstring_wide(name), *str = NULL;
    IInspectable *boxed = NULL;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (key && (!wcscmp(key, L"DisplayName") || !wcscmp(key, L"FirstName") || !wcscmp(key, L"AccountName"))) str = sys_user_name();
    else if (key && !wcscmp(key, L"ProviderName")) str = L"Xbox Live";
    else if (key && !wcscmp(key, L"LastName")) str = L"";
    TRACE("%s -> %ls\n", debugstr_hstring(name), str ? str : L"(empty)");
    if (str && FAILED(hr = uwpshim_propertyvalue_string(str, &boxed))) return hr;
    return sys_async_unknown(&IID_IAsyncOperation_IInspectable, L"Windows.Foundation.IAsyncOperation`1<Object>", S_OK, (IUnknown *)boxed, (void **)result);
}
static HRESULT STDMETHODCALLTYPE sys_user_GetPropertiesAsync(IUser *iface, IVectorView_HSTRING *values, IAsyncOperation_IPropertySet **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_user_GetPictureAsync(IUser *iface, UserPictureSize desired_size, IAsyncOperation_IRandomAccessStreamReference **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("size %d: returning E_NOTIMPL\n", desired_size);
    return E_NOTIMPL;
}
static const IUserVtbl sys_user_vtbl =
{
    sys_user_QueryInterface, sys_user_AddRef, sys_user_Release, sys_user_GetIids, sys_user_GetRuntimeClassName, sys_user_GetTrustLevel,
    sys_user_get_NonRoamableId, sys_user_get_AuthenticationStatus, sys_user_get_Type,
    sys_user_GetPropertyAsync, sys_user_GetPropertiesAsync, sys_user_GetPictureAsync,
};
static struct sys_user sys_user_object = { { &sys_user_vtbl }, 1 };

/* ------------------------------------------------------------------------
 * UserWatcher: enumeration completes immediately
 * ------------------------------------------------------------------------ */
struct sys_userwatcher
{
    IUserWatcher IUserWatcher_iface;
    LONG ref;
    UserWatcherStatus status;
    struct event_list added, removed, updated, auth_changing, auth_changed, enumeration_completed, stopped;
};
static const struct iface_entry sys_userwatcher_ifaces[] = { IFACE_ENTRY(struct sys_userwatcher, IUserWatcher) };
static void sys_userwatcher_destroy(struct sys_userwatcher *w)
{
    event_list_clear(&w->added); event_list_clear(&w->removed); event_list_clear(&w->updated);
    event_list_clear(&w->auth_changing); event_list_clear(&w->auth_changed);
    event_list_clear(&w->enumeration_completed); event_list_clear(&w->stopped);
    free(w);
}
DEFINE_PRIMARY_IINSPECTABLE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, sys_userwatcher_ifaces,
                            L"Windows.System.UserWatcher", sys_userwatcher_destroy)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, Added, IUserHandler, added)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, Removed, IUserHandler, removed)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, Updated, IUserHandler, updated)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, AuthenticationStatusChanging, IUserHandler, auth_changing)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, AuthenticationStatusChanged, IUserHandler, auth_changed)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, EnumerationCompleted, IUserHandler, enumeration_completed)
DEFINE_EVENT_ADD_REMOVE(sys_userwatcher, IUserWatcher, struct sys_userwatcher, Stopped, IUserHandler, stopped)

static HRESULT STDMETHODCALLTYPE sys_userwatcher_get_Status(IUserWatcher *iface, UserWatcherStatus *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IUserWatcher(iface)->status;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_userwatcher_Start(IUserWatcher *iface)
{
    struct sys_userwatcher *w = impl_from_IUserWatcher(iface);
    TRACE("watcher %p\n", w);
    w->status = UserWatcherStatus_EnumerationCompleted;
    RAISE_EVENT(&w->enumeration_completed, ITypedEventHandler_DeviceWatcher_IInspectable, (IDeviceWatcher *)iface, NULL);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_userwatcher_Stop(IUserWatcher *iface)
{
    struct sys_userwatcher *w = impl_from_IUserWatcher(iface);
    TRACE("watcher %p\n", w);
    w->status = UserWatcherStatus_Stopped;
    RAISE_EVENT(&w->stopped, ITypedEventHandler_DeviceWatcher_IInspectable, (IDeviceWatcher *)iface, NULL);
    return S_OK;
}
static const IUserWatcherVtbl sys_userwatcher_vtbl =
{
    sys_userwatcher_QueryInterface, sys_userwatcher_AddRef, sys_userwatcher_Release,
    sys_userwatcher_GetIids, sys_userwatcher_GetRuntimeClassName, sys_userwatcher_GetTrustLevel,
    sys_userwatcher_get_Status, sys_userwatcher_Start, sys_userwatcher_Stop,
    sys_userwatcher_add_Added, sys_userwatcher_remove_Added,
    sys_userwatcher_add_Removed, sys_userwatcher_remove_Removed,
    sys_userwatcher_add_Updated, sys_userwatcher_remove_Updated,
    sys_userwatcher_add_AuthenticationStatusChanging, sys_userwatcher_remove_AuthenticationStatusChanging,
    sys_userwatcher_add_AuthenticationStatusChanged, sys_userwatcher_remove_AuthenticationStatusChanged,
    sys_userwatcher_add_EnumerationCompleted, sys_userwatcher_remove_EnumerationCompleted,
    sys_userwatcher_add_Stopped, sys_userwatcher_remove_Stopped,
};

/* ------------------------------------------------------------------------
 * User statics
 * ------------------------------------------------------------------------ */
struct sys_user_factory
{
    IActivationFactory IActivationFactory_iface;
    IUserStatics IUserStatics_iface;
    LONG ref;
};
static const struct iface_entry sys_user_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_user_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_user_factory, IUserStatics),
};
SYS_DEFINE_FACTORY(sys_user, struct sys_user_factory, sys_user_factory_ifaces, L"Windows.System.User", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_user_statics, IUserStatics, struct sys_user_factory)

static const struct sys_vector_type sys_vector_type_user =
{
    NULL, &IID_IVectorView_User, &IID_IIterable_User, &IID_IIterator_User,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.System.User>",
};

static HRESULT sys_user_find_all(const char *what, BOOL include, void **result)
{
    ISysVector *users;
    IUnknown *items[1] = { (IUnknown *)&sys_user_object.IUser_iface };
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    TRACE("%s -> %u user(s)\n", what, include ? 1 : 0);
    if (FAILED(hr = sys_vector_create(&sys_vector_type_user, items, include ? 1 : 0, &users))) return hr;
    return sys_async_unknown(&IID_IAsyncOperation_IVectorView_User,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.System.User>>",
                             S_OK, (IUnknown *)users, result);
}
static HRESULT STDMETHODCALLTYPE sys_user_statics_CreateWatcher(IUserStatics *iface, IUserWatcher **result)
{
    struct sys_userwatcher *w;
    if (!result) return E_POINTER;
    *result = NULL;
    if (!(w = calloc(1, sizeof(*w)))) return E_OUTOFMEMORY;
    w->IUserWatcher_iface.lpVtbl = &sys_userwatcher_vtbl;
    w->ref = 1;
    w->status = UserWatcherStatus_Created;
    TRACE("-> %p\n", w);
    *result = &w->IUserWatcher_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_user_statics_FindAllAsync(IUserStatics *iface, void **result)
{
    return sys_user_find_all("FindAllAsync", TRUE, result);
}
static HRESULT STDMETHODCALLTYPE sys_user_statics_FindAllAsyncByType(IUserStatics *iface, UserType type, void **result)
{
    return sys_user_find_all("FindAllAsyncByType", type == UserType_LocalUser, result);
}
static HRESULT STDMETHODCALLTYPE sys_user_statics_FindAllAsyncByTypeAndStatus(IUserStatics *iface, UserType type, UserAuthenticationStatus status, void **result)
{
    return sys_user_find_all("FindAllAsyncByTypeAndStatus", type == UserType_LocalUser && status == UserAuthenticationStatus_LocallyAuthenticated, result);
}
static HRESULT STDMETHODCALLTYPE sys_user_statics_GetFromId(IUserStatics *iface, HSTRING non_roamable_id, IUser **result)
{
    if (!result) return E_POINTER;
    TRACE("%s\n", debugstr_hstring(non_roamable_id));
    *result = &sys_user_object.IUser_iface;
    (*result)->lpVtbl->AddRef(*result);
    return S_OK;
}
static const IUserStaticsVtbl sys_user_statics_vtbl =
{
    sys_user_statics_QueryInterface, sys_user_statics_AddRef, sys_user_statics_Release,
    sys_user_statics_GetIids, sys_user_statics_GetRuntimeClassName, sys_user_statics_GetTrustLevel,
    sys_user_statics_CreateWatcher, sys_user_statics_FindAllAsync, sys_user_statics_FindAllAsyncByType,
    sys_user_statics_FindAllAsyncByTypeAndStatus, sys_user_statics_GetFromId,
};
static struct sys_user_factory sys_user_factory_object = { { &sys_user_factory_vtbl }, { &sys_user_statics_vtbl }, 1 };
IActivationFactory *sys_user_factory = &sys_user_factory_object.IActivationFactory_iface;
