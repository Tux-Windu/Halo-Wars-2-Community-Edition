/* uwpshim - Windows.Devices.Enumeration.DeviceInformation (+ DeviceWatcher,
 * DeviceInformationCollection), Windows.Gaming.Input.{Gamepad,RawGameController,
 * ArcadeStick,RacingWheel,FlightStick} statics, Windows.Devices.Input.MouseDevice
 * and Windows.Devices.Input.PointerDevice statics.
 *
 * No devices are ever enumerated: FindAllAsync returns an empty collection,
 * the watchers only raise EnumerationCompleted / Stopped and the game-pad
 * lists are empty (the game uses XInput through xinputuap for controllers). */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * DeviceWatcher
 * ------------------------------------------------------------------------ */
struct sys_devwatcher
{
    IDeviceWatcher IDeviceWatcher_iface;
    LONG ref;
    DeviceWatcherStatus status;
    struct event_list added;
    struct event_list updated;
    struct event_list removed;
    struct event_list enumeration_completed;
    struct event_list stopped;
};

static const struct iface_entry sys_devwatcher_ifaces[] =
{
    IFACE_ENTRY(struct sys_devwatcher, IDeviceWatcher),
};

static void sys_devwatcher_destroy(struct sys_devwatcher *watcher)
{
    event_list_clear(&watcher->added);
    event_list_clear(&watcher->updated);
    event_list_clear(&watcher->removed);
    event_list_clear(&watcher->enumeration_completed);
    event_list_clear(&watcher->stopped);
    free(watcher);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, sys_devwatcher_ifaces,
                            L"Windows.Devices.Enumeration.DeviceWatcher", sys_devwatcher_destroy)
DEFINE_EVENT_ADD_REMOVE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, Added, ITypedEventHandler_DeviceWatcher_DeviceInformation, added)
DEFINE_EVENT_ADD_REMOVE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, Updated, ITypedEventHandler_DeviceWatcher_DeviceInformationUpdate, updated)
DEFINE_EVENT_ADD_REMOVE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, Removed, ITypedEventHandler_DeviceWatcher_DeviceInformationUpdate, removed)
DEFINE_EVENT_ADD_REMOVE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, EnumerationCompleted, ITypedEventHandler_DeviceWatcher_IInspectable, enumeration_completed)
DEFINE_EVENT_ADD_REMOVE(sys_devwatcher, IDeviceWatcher, struct sys_devwatcher, Stopped, ITypedEventHandler_DeviceWatcher_IInspectable, stopped)

static HRESULT STDMETHODCALLTYPE sys_devwatcher_get_Status(IDeviceWatcher *iface, DeviceWatcherStatus *status)
{
    if (!status) return E_POINTER;
    *status = impl_from_IDeviceWatcher(iface)->status;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_devwatcher_Start(IDeviceWatcher *iface)
{
    struct sys_devwatcher *watcher = impl_from_IDeviceWatcher(iface);

    TRACE("watcher %p, status %d\n", watcher, watcher->status);
    if (watcher->status != DeviceWatcherStatus_Created && watcher->status != DeviceWatcherStatus_Stopped
        && watcher->status != DeviceWatcherStatus_Aborted)
        return E_ILLEGAL_METHOD_CALL;
    watcher->status = DeviceWatcherStatus_Started;
    /* nothing to enumerate: complete immediately (synchronously, on the caller's thread) */
    watcher->status = DeviceWatcherStatus_EnumerationCompleted;
    RAISE_EVENT(&watcher->enumeration_completed, ITypedEventHandler_DeviceWatcher_IInspectable, iface, NULL);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_devwatcher_Stop(IDeviceWatcher *iface)
{
    struct sys_devwatcher *watcher = impl_from_IDeviceWatcher(iface);

    TRACE("watcher %p, status %d\n", watcher, watcher->status);
    if (watcher->status != DeviceWatcherStatus_Started && watcher->status != DeviceWatcherStatus_EnumerationCompleted)
        return E_ILLEGAL_METHOD_CALL;
    watcher->status = DeviceWatcherStatus_Stopping;
    watcher->status = DeviceWatcherStatus_Stopped;
    RAISE_EVENT(&watcher->stopped, ITypedEventHandler_DeviceWatcher_IInspectable, iface, NULL);
    return S_OK;
}

static const IDeviceWatcherVtbl sys_devwatcher_vtbl =
{
    sys_devwatcher_QueryInterface,
    sys_devwatcher_AddRef,
    sys_devwatcher_Release,
    sys_devwatcher_GetIids,
    sys_devwatcher_GetRuntimeClassName,
    sys_devwatcher_GetTrustLevel,
    sys_devwatcher_add_Added,
    sys_devwatcher_remove_Added,
    sys_devwatcher_add_Updated,
    sys_devwatcher_remove_Updated,
    sys_devwatcher_add_Removed,
    sys_devwatcher_remove_Removed,
    sys_devwatcher_add_EnumerationCompleted,
    sys_devwatcher_remove_EnumerationCompleted,
    sys_devwatcher_add_Stopped,
    sys_devwatcher_remove_Stopped,
    sys_devwatcher_get_Status,
    sys_devwatcher_Start,
    sys_devwatcher_Stop,
};

static HRESULT sys_devwatcher_create(IDeviceWatcher **out)
{
    struct sys_devwatcher *watcher;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(watcher = calloc(1, sizeof(*watcher)))) return E_OUTOFMEMORY;
    watcher->IDeviceWatcher_iface.lpVtbl = &sys_devwatcher_vtbl;
    watcher->ref = 1;
    watcher->status = DeviceWatcherStatus_Created;
    *out = &watcher->IDeviceWatcher_iface;
    TRACE("-> %p\n", watcher);
    return S_OK;
}

/* ------------------------------------------------------------------------
 * DeviceInformation statics
 * ------------------------------------------------------------------------ */
struct sys_devinfo_factory
{
    IActivationFactory IActivationFactory_iface;
    IDeviceInformationStatics IDeviceInformationStatics_iface;
    IDeviceInformationStatics2 IDeviceInformationStatics2_iface;
    LONG ref;
};

static const struct iface_entry sys_devinfo_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_devinfo_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_devinfo_factory, IDeviceInformationStatics),
    IFACE_ENTRY(struct sys_devinfo_factory, IDeviceInformationStatics2),
};

SYS_DEFINE_FACTORY(sys_devinfo, struct sys_devinfo_factory, sys_devinfo_factory_ifaces,
                   L"Windows.Devices.Enumeration.DeviceInformation", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_devinfo_statics, IDeviceInformationStatics, struct sys_devinfo_factory)
SYS_DEFINE_STATICS(sys_devinfo_statics2, IDeviceInformationStatics2, struct sys_devinfo_factory)

/* empty DeviceInformationCollection wrapped in a completed IAsyncOperation */
static HRESULT sys_devinfo_find_all(const char *what, const WCHAR *filter, IAsyncOperation_DeviceInformationCollection **op)
{
    ISysVector *collection;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    TRACE("%s%s%ls: returning an empty collection\n", what, filter ? " " : "", filter ? filter : L"");
    if (FAILED(hr = sys_vector_create(&sys_vector_type_deviceinformation, NULL, 0, &collection))) return hr;
    return sys_async_unknown(&IID_IAsyncOperation_DeviceInformationCollection,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Devices.Enumeration.DeviceInformationCollection>",
                             S_OK, (IUnknown *)collection, (void **)op);
}

static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateFromIdAsync(IDeviceInformationStatics *iface, HSTRING id,
                                                                       IAsyncOperation_DeviceInformation **op)
{
    if (!op) return E_POINTER;
    *op = NULL;
    FIXME("id %s: returning E_NOTIMPL\n", debugstr_hstring(id));
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateFromIdAsyncAdditionalProperties(IDeviceInformationStatics *iface, HSTRING id,
                                                                                           IIterable_HSTRING *props,
                                                                                           IAsyncOperation_DeviceInformation **op)
{
    if (!op) return E_POINTER;
    *op = NULL;
    FIXME("id %s: returning E_NOTIMPL\n", debugstr_hstring(id));
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_FindAllAsync(IDeviceInformationStatics *iface,
                                                                  IAsyncOperation_DeviceInformationCollection **op)
{
    return sys_devinfo_find_all("FindAllAsync", NULL, op);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_FindAllAsyncDeviceClass(IDeviceInformationStatics *iface, DeviceClass device_class,
                                                                             IAsyncOperation_DeviceInformationCollection **op)
{
    WCHAR buf[16];
    swprintf(buf, ARRAY_SIZE(buf), L"class %d", device_class);
    return sys_devinfo_find_all("FindAllAsyncDeviceClass", buf, op);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_FindAllAsyncAqsFilter(IDeviceInformationStatics *iface, HSTRING filter,
                                                                           IAsyncOperation_DeviceInformationCollection **op)
{
    return sys_devinfo_find_all("FindAllAsyncAqsFilter", hstring_wide(filter), op);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_FindAllAsyncAqsFilterAndAdditionalProperties(IDeviceInformationStatics *iface,
                                                                                                  HSTRING filter, IIterable_HSTRING *props,
                                                                                                  IAsyncOperation_DeviceInformationCollection **op)
{
    return sys_devinfo_find_all("FindAllAsyncAqsFilterAndAdditionalProperties", hstring_wide(filter), op);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateWatcher(IDeviceInformationStatics *iface, IDeviceWatcher **watcher)
{
    return sys_devwatcher_create(watcher);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateWatcherDeviceClass(IDeviceInformationStatics *iface, DeviceClass device_class,
                                                                              IDeviceWatcher **watcher)
{
    TRACE("class %d\n", device_class);
    return sys_devwatcher_create(watcher);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateWatcherAqsFilter(IDeviceInformationStatics *iface, HSTRING filter,
                                                                            IDeviceWatcher **watcher)
{
    TRACE("filter %s\n", debugstr_hstring(filter));
    return sys_devwatcher_create(watcher);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics_CreateWatcherAqsFilterAndAdditionalProperties(IDeviceInformationStatics *iface,
                                                                                                   HSTRING filter, IIterable_HSTRING *props,
                                                                                                   IDeviceWatcher **watcher)
{
    TRACE("filter %s\n", debugstr_hstring(filter));
    return sys_devwatcher_create(watcher);
}

static const IDeviceInformationStaticsVtbl sys_devinfo_statics_vtbl =
{
    sys_devinfo_statics_QueryInterface,
    sys_devinfo_statics_AddRef,
    sys_devinfo_statics_Release,
    sys_devinfo_statics_GetIids,
    sys_devinfo_statics_GetRuntimeClassName,
    sys_devinfo_statics_GetTrustLevel,
    sys_devinfo_statics_CreateFromIdAsync,
    sys_devinfo_statics_CreateFromIdAsyncAdditionalProperties,
    sys_devinfo_statics_FindAllAsync,
    sys_devinfo_statics_FindAllAsyncDeviceClass,
    sys_devinfo_statics_FindAllAsyncAqsFilter,
    sys_devinfo_statics_FindAllAsyncAqsFilterAndAdditionalProperties,
    sys_devinfo_statics_CreateWatcher,
    sys_devinfo_statics_CreateWatcherDeviceClass,
    sys_devinfo_statics_CreateWatcherAqsFilter,
    sys_devinfo_statics_CreateWatcherAqsFilterAndAdditionalProperties,
};

/* IDeviceInformationStatics2 (Windows 10 overloads with a DeviceInformationKind):
 * same answers as above - no devices, watchers that only complete enumeration. */
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics2_GetAqsFilterFromDeviceClass(IDeviceInformationStatics2 *iface,
                                                                                  DeviceClass device_class, HSTRING *filter)
{
    /* the interface-class GUIDs Windows uses for these selectors */
    static const WCHAR *const guids[] =
    {
        NULL,                                          /* All */
        L"{E6327CAD-DCEC-4949-AE8A-991E976A79D2}",     /* AudioCapture */
        L"{E6327CAD-DCEC-4949-AE8A-991E976A79D2}",     /* AudioRender (same class, different Role) */
        L"{E5323777-F976-4F5B-9B55-B94699C46E44}",     /* PortableStorageDevice */
        L"{E5323777-F976-4F5B-9B55-B94699C46E44}",     /* VideoCapture */
        L"{6994AD05-93EF-11D0-A3CC-00A0C9223196}",     /* ImageScanner */
        L"{0850302A-B344-4FDA-9BE9-90576B8D46F0}",     /* Location */
    };
    WCHAR buf[256];
    int n;

    if (!filter) return E_POINTER;
    if (device_class >= 1 && device_class < (int)ARRAY_SIZE(guids) && guids[device_class])
        n = swprintf(buf, ARRAY_SIZE(buf), L"System.Devices.InterfaceClassGuid:=\"%ls\" AND System.Devices.InterfaceEnabled:=System.StructuredQueryType.Boolean#True",
                     guids[device_class]);
    else
        n = swprintf(buf, ARRAY_SIZE(buf), L"System.Devices.InterfaceEnabled:=System.StructuredQueryType.Boolean#True");
    TRACE("class %d -> %ls\n", device_class, buf);
    return WindowsCreateString(buf, (UINT32)n, filter);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics2_CreateFromIdAsyncWithKindAndAdditionalProperties(IDeviceInformationStatics2 *iface,
        HSTRING id, IIterable_HSTRING *props, DeviceInformationKind kind, IAsyncOperation_DeviceInformation **op)
{
    if (!op) return E_POINTER;
    *op = NULL;
    FIXME("id %s, kind %d: returning E_NOTIMPL\n", debugstr_hstring(id), kind);
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics2_FindAllAsyncWithKindAqsFilterAndAdditionalProperties(IDeviceInformationStatics2 *iface,
        HSTRING filter, IIterable_HSTRING *props, DeviceInformationKind kind, IAsyncOperation_DeviceInformationCollection **op)
{
    return sys_devinfo_find_all("FindAllAsyncWithKindAqsFilterAndAdditionalProperties", hstring_wide(filter), op);
}
static HRESULT STDMETHODCALLTYPE sys_devinfo_statics2_CreateWatcherWithKindAqsFilterAndAdditionalProperties(IDeviceInformationStatics2 *iface,
        HSTRING filter, IIterable_HSTRING *props, DeviceInformationKind kind, IDeviceWatcher **watcher)
{
    TRACE("filter %s, kind %d\n", debugstr_hstring(filter), kind);
    return sys_devwatcher_create(watcher);
}

static const IDeviceInformationStatics2Vtbl sys_devinfo_statics2_vtbl =
{
    sys_devinfo_statics2_QueryInterface,
    sys_devinfo_statics2_AddRef,
    sys_devinfo_statics2_Release,
    sys_devinfo_statics2_GetIids,
    sys_devinfo_statics2_GetRuntimeClassName,
    sys_devinfo_statics2_GetTrustLevel,
    sys_devinfo_statics2_GetAqsFilterFromDeviceClass,
    sys_devinfo_statics2_CreateFromIdAsyncWithKindAndAdditionalProperties,
    sys_devinfo_statics2_FindAllAsyncWithKindAqsFilterAndAdditionalProperties,
    sys_devinfo_statics2_CreateWatcherWithKindAqsFilterAndAdditionalProperties,
};

static struct sys_devinfo_factory sys_devinfo_factory_object =
{
    { &sys_devinfo_factory_vtbl },
    { &sys_devinfo_statics_vtbl },
    { &sys_devinfo_statics2_vtbl },
    1,
};
IActivationFactory *sys_deviceinfo_factory = &sys_devinfo_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * Windows.Gaming.Input statics: empty controller lists, stored events
 * ------------------------------------------------------------------------ */
static const struct sys_vector_type sys_vector_type_gamepad =
{
    NULL, &IID_IVectorView_Gamepad, &IID_IIterable_Gamepad, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.Gamepad>",
};
static const struct sys_vector_type sys_vector_type_rawgamecontroller =
{
    NULL, &IID_IVectorView_RawGameController, &IID_IIterable_RawGameController, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.RawGameController>",
};
static const struct sys_vector_type sys_vector_type_arcadestick =
{
    NULL, &IID_IVectorView_ArcadeStick, &IID_IIterable_ArcadeStick, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.ArcadeStick>",
};
static const struct sys_vector_type sys_vector_type_racingwheel =
{
    NULL, &IID_IVectorView_RacingWheel, &IID_IIterable_RacingWheel, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.RacingWheel>",
};
static const struct sys_vector_type sys_vector_type_flightstick =
{
    NULL, &IID_IVectorView_FlightStick, &IID_IIterable_FlightStick, NULL,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.FlightStick>",
};

/* One factory layout for all five classes: IActivationFactory + the statics
 * interface + the "Statics2" interface (FromGameController). */
struct sys_gaming_factory
{
    IActivationFactory IActivationFactory_iface;
    IGamepadStatics IGamepadStatics_iface;
    IGamepadStatics2 IGamepadStatics2_iface;
    IRawGameControllerStatics IRawGameControllerStatics_iface;
    IArcadeStickStatics IArcadeStickStatics_iface;
    IArcadeStickStatics2 IArcadeStickStatics2_iface;
    IRacingWheelStatics IRacingWheelStatics_iface;
    IRacingWheelStatics2 IRacingWheelStatics2_iface;
    IFlightStickStatics IFlightStickStatics_iface;
    LONG ref;
    struct event_list added;
    struct event_list removed;
};

#define SYS_GAMING_IMPL(iface_type)                                                                   \
    static inline struct sys_gaming_factory *sys_gaming_from_##iface_type(iface_type *iface)         \
    {                                                                                                \
        return CONTAINING_RECORD(iface, struct sys_gaming_factory, iface_type##_iface);              \
    }
SYS_GAMING_IMPL(IGamepadStatics)
SYS_GAMING_IMPL(IGamepadStatics2)
SYS_GAMING_IMPL(IRawGameControllerStatics)
SYS_GAMING_IMPL(IArcadeStickStatics)
SYS_GAMING_IMPL(IArcadeStickStatics2)
SYS_GAMING_IMPL(IRacingWheelStatics)
SYS_GAMING_IMPL(IRacingWheelStatics2)
SYS_GAMING_IMPL(IFlightStickStatics)

/* IUnknown/IInspectable forwarders of a statics interface to its factory */
#define SYS_GAMING_INSPECTABLE(pfx, iface_type)                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)              \
    {                                                                                                             \
        return IActivationFactory_QueryInterface(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface, iid, out); \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                                \
    {                                                                                                             \
        return IActivationFactory_AddRef(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface);         \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                               \
    {                                                                                                             \
        return IActivationFactory_Release(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface);        \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)               \
    {                                                                                                             \
        return IActivationFactory_GetIids(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface, iid_count, iids); \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)            \
    {                                                                                                             \
        return IActivationFactory_GetRuntimeClassName(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface, class_name); \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)              \
    {                                                                                                             \
        return IActivationFactory_GetTrustLevel(&sys_gaming_from_##iface_type(iface)->IActivationFactory_iface, trust_level); \
    }

/* events + empty list for one statics interface */
#define SYS_GAMING_STATICS(pfx, iface_type, handler_type, list_type, vector_type)                                  \
    static HRESULT STDMETHODCALLTYPE pfx##_add_Added(iface_type *iface, handler_type *handler, EventRegistrationToken *token) \
    {                                                                                                             \
        TRACE("handler %p\n", handler);                                                                           \
        return event_list_add(&sys_gaming_from_##iface_type(iface)->added, (IUnknown *)handler, token);          \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_remove_Added(iface_type *iface, EventRegistrationToken token)          \
    {                                                                                                             \
        return event_list_remove(&sys_gaming_from_##iface_type(iface)->added, token);                             \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_add_Removed(iface_type *iface, handler_type *handler, EventRegistrationToken *token) \
    {                                                                                                             \
        TRACE("handler %p\n", handler);                                                                           \
        return event_list_add(&sys_gaming_from_##iface_type(iface)->removed, (IUnknown *)handler, token);        \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_remove_Removed(iface_type *iface, EventRegistrationToken token)        \
    {                                                                                                             \
        return event_list_remove(&sys_gaming_from_##iface_type(iface)->removed, token);                           \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_get_List(iface_type *iface, list_type **value)                         \
    {                                                                                                             \
        if (!value) return E_POINTER;                                                                             \
        *value = NULL;                                                                                            \
        TRACE("returning an empty list\n");                                                                       \
        return sys_vector_create(&vector_type, NULL, 0, (ISysVector **)value);                                    \
    }
/* FromGameController: no controllers, always NULL */
#define SYS_GAMING_FROM(pfx, iface_type, item_type)                                                               \
    static HRESULT STDMETHODCALLTYPE pfx##_FromGameController(iface_type *iface, IGameController *controller, item_type **value) \
    {                                                                                                             \
        if (!value) return E_POINTER;                                                                             \
        *value = NULL;                                                                                            \
        TRACE("controller %p: returning NULL\n", controller);                                                     \
        return S_OK;                                                                                              \
    }

SYS_GAMING_INSPECTABLE(sys_gamepad_statics, IGamepadStatics)
SYS_GAMING_STATICS(sys_gamepad_statics, IGamepadStatics, IEventHandler_Gamepad, IVectorView_Gamepad, sys_vector_type_gamepad)
SYS_GAMING_INSPECTABLE(sys_gamepad_statics2, IGamepadStatics2)
SYS_GAMING_FROM(sys_gamepad_statics2, IGamepadStatics2, IGamepad)
SYS_GAMING_INSPECTABLE(sys_rawgc_statics, IRawGameControllerStatics)
SYS_GAMING_STATICS(sys_rawgc_statics, IRawGameControllerStatics, IEventHandler_RawGameController, IVectorView_RawGameController, sys_vector_type_rawgamecontroller)
SYS_GAMING_FROM(sys_rawgc_statics, IRawGameControllerStatics, IRawGameController)
SYS_GAMING_INSPECTABLE(sys_arcade_statics, IArcadeStickStatics)
SYS_GAMING_STATICS(sys_arcade_statics, IArcadeStickStatics, IEventHandler_ArcadeStick, IVectorView_ArcadeStick, sys_vector_type_arcadestick)
SYS_GAMING_INSPECTABLE(sys_arcade_statics2, IArcadeStickStatics2)
SYS_GAMING_FROM(sys_arcade_statics2, IArcadeStickStatics2, IArcadeStick)
SYS_GAMING_INSPECTABLE(sys_wheel_statics, IRacingWheelStatics)
SYS_GAMING_STATICS(sys_wheel_statics, IRacingWheelStatics, IEventHandler_RacingWheel, IVectorView_RacingWheel, sys_vector_type_racingwheel)
SYS_GAMING_INSPECTABLE(sys_wheel_statics2, IRacingWheelStatics2)
SYS_GAMING_FROM(sys_wheel_statics2, IRacingWheelStatics2, IRacingWheel)
SYS_GAMING_INSPECTABLE(sys_flight_statics, IFlightStickStatics)
SYS_GAMING_STATICS(sys_flight_statics, IFlightStickStatics, IEventHandler_FlightStick, IVectorView_FlightStick, sys_vector_type_flightstick)
SYS_GAMING_FROM(sys_flight_statics, IFlightStickStatics, IFlightStick)

static const IGamepadStaticsVtbl sys_gamepad_statics_vtbl =
{
    sys_gamepad_statics_QueryInterface,
    sys_gamepad_statics_AddRef,
    sys_gamepad_statics_Release,
    sys_gamepad_statics_GetIids,
    sys_gamepad_statics_GetRuntimeClassName,
    sys_gamepad_statics_GetTrustLevel,
    sys_gamepad_statics_add_Added,
    sys_gamepad_statics_remove_Added,
    sys_gamepad_statics_add_Removed,
    sys_gamepad_statics_remove_Removed,
    sys_gamepad_statics_get_List,
};
static const IGamepadStatics2Vtbl sys_gamepad_statics2_vtbl =
{
    sys_gamepad_statics2_QueryInterface,
    sys_gamepad_statics2_AddRef,
    sys_gamepad_statics2_Release,
    sys_gamepad_statics2_GetIids,
    sys_gamepad_statics2_GetRuntimeClassName,
    sys_gamepad_statics2_GetTrustLevel,
    sys_gamepad_statics2_FromGameController,
};
static const IRawGameControllerStaticsVtbl sys_rawgc_statics_vtbl =
{
    sys_rawgc_statics_QueryInterface,
    sys_rawgc_statics_AddRef,
    sys_rawgc_statics_Release,
    sys_rawgc_statics_GetIids,
    sys_rawgc_statics_GetRuntimeClassName,
    sys_rawgc_statics_GetTrustLevel,
    sys_rawgc_statics_add_Added,
    sys_rawgc_statics_remove_Added,
    sys_rawgc_statics_add_Removed,
    sys_rawgc_statics_remove_Removed,
    sys_rawgc_statics_get_List,
    sys_rawgc_statics_FromGameController,
};
static const IArcadeStickStaticsVtbl sys_arcade_statics_vtbl =
{
    sys_arcade_statics_QueryInterface,
    sys_arcade_statics_AddRef,
    sys_arcade_statics_Release,
    sys_arcade_statics_GetIids,
    sys_arcade_statics_GetRuntimeClassName,
    sys_arcade_statics_GetTrustLevel,
    sys_arcade_statics_add_Added,
    sys_arcade_statics_remove_Added,
    sys_arcade_statics_add_Removed,
    sys_arcade_statics_remove_Removed,
    sys_arcade_statics_get_List,
};
static const IArcadeStickStatics2Vtbl sys_arcade_statics2_vtbl =
{
    sys_arcade_statics2_QueryInterface,
    sys_arcade_statics2_AddRef,
    sys_arcade_statics2_Release,
    sys_arcade_statics2_GetIids,
    sys_arcade_statics2_GetRuntimeClassName,
    sys_arcade_statics2_GetTrustLevel,
    sys_arcade_statics2_FromGameController,
};
static const IRacingWheelStaticsVtbl sys_wheel_statics_vtbl =
{
    sys_wheel_statics_QueryInterface,
    sys_wheel_statics_AddRef,
    sys_wheel_statics_Release,
    sys_wheel_statics_GetIids,
    sys_wheel_statics_GetRuntimeClassName,
    sys_wheel_statics_GetTrustLevel,
    sys_wheel_statics_add_Added,
    sys_wheel_statics_remove_Added,
    sys_wheel_statics_add_Removed,
    sys_wheel_statics_remove_Removed,
    sys_wheel_statics_get_List,
};
static const IRacingWheelStatics2Vtbl sys_wheel_statics2_vtbl =
{
    sys_wheel_statics2_QueryInterface,
    sys_wheel_statics2_AddRef,
    sys_wheel_statics2_Release,
    sys_wheel_statics2_GetIids,
    sys_wheel_statics2_GetRuntimeClassName,
    sys_wheel_statics2_GetTrustLevel,
    sys_wheel_statics2_FromGameController,
};
static const IFlightStickStaticsVtbl sys_flight_statics_vtbl =
{
    sys_flight_statics_QueryInterface,
    sys_flight_statics_AddRef,
    sys_flight_statics_Release,
    sys_flight_statics_GetIids,
    sys_flight_statics_GetRuntimeClassName,
    sys_flight_statics_GetTrustLevel,
    sys_flight_statics_add_Added,
    sys_flight_statics_remove_Added,
    sys_flight_statics_add_Removed,
    sys_flight_statics_remove_Removed,
    sys_flight_statics_get_List,
    sys_flight_statics_FromGameController,
};

/* Each class gets its own factory object (own class name, own iface table and
 * event lists) sharing the vtables above. */
#define SYS_GAMING_FACTORY(pfx, classname, ...)                                                        \
    static const struct iface_entry pfx##_factory_ifaces[] =                                           \
    {                                                                                                  \
        IFACE_ENTRY(struct sys_gaming_factory, IActivationFactory),                                    \
        __VA_ARGS__                                                                                    \
    };                                                                                                 \
    SYS_DEFINE_FACTORY(pfx, struct sys_gaming_factory, pfx##_factory_ifaces, classname, sys_factory_no_activate) \
    static struct sys_gaming_factory pfx##_factory_object =                                            \
    {                                                                                                  \
        { &pfx##_factory_vtbl },                                                                       \
        { &sys_gamepad_statics_vtbl },                                                                 \
        { &sys_gamepad_statics2_vtbl },                                                                \
        { &sys_rawgc_statics_vtbl },                                                                   \
        { &sys_arcade_statics_vtbl },                                                                  \
        { &sys_arcade_statics2_vtbl },                                                                 \
        { &sys_wheel_statics_vtbl },                                                                   \
        { &sys_wheel_statics2_vtbl },                                                                  \
        { &sys_flight_statics_vtbl },                                                                  \
        1,                                                                                             \
    };

SYS_GAMING_FACTORY(sys_gamepad, L"Windows.Gaming.Input.Gamepad",
                   IFACE_ENTRY(struct sys_gaming_factory, IGamepadStatics), IFACE_ENTRY(struct sys_gaming_factory, IGamepadStatics2))
SYS_GAMING_FACTORY(sys_rawgc, L"Windows.Gaming.Input.RawGameController",
                   IFACE_ENTRY(struct sys_gaming_factory, IRawGameControllerStatics))
SYS_GAMING_FACTORY(sys_arcade, L"Windows.Gaming.Input.ArcadeStick",
                   IFACE_ENTRY(struct sys_gaming_factory, IArcadeStickStatics), IFACE_ENTRY(struct sys_gaming_factory, IArcadeStickStatics2))
SYS_GAMING_FACTORY(sys_wheel, L"Windows.Gaming.Input.RacingWheel",
                   IFACE_ENTRY(struct sys_gaming_factory, IRacingWheelStatics), IFACE_ENTRY(struct sys_gaming_factory, IRacingWheelStatics2))
SYS_GAMING_FACTORY(sys_flight, L"Windows.Gaming.Input.FlightStick",
                   IFACE_ENTRY(struct sys_gaming_factory, IFlightStickStatics))

IActivationFactory *sys_gamepad_factory = &sys_gamepad_factory_object.IActivationFactory_iface;
IActivationFactory *sys_rawgamecontroller_factory = &sys_rawgc_factory_object.IActivationFactory_iface;
IActivationFactory *sys_arcadestick_factory = &sys_arcade_factory_object.IActivationFactory_iface;
IActivationFactory *sys_racingwheel_factory = &sys_wheel_factory_object.IActivationFactory_iface;
IActivationFactory *sys_flightstick_factory = &sys_flight_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * MouseEventArgs
 * ------------------------------------------------------------------------ */
struct sys_mouseargs
{
    IMouseEventArgs IMouseEventArgs_iface;
    LONG ref;
    MouseDelta delta;
};

static const struct iface_entry sys_mouseargs_ifaces[] =
{
    IFACE_ENTRY(struct sys_mouseargs, IMouseEventArgs),
};

static void sys_mouseargs_destroy(struct sys_mouseargs *args)
{
    free(args);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_mouseargs, IMouseEventArgs, struct sys_mouseargs, sys_mouseargs_ifaces,
                            L"Windows.Devices.Input.MouseEventArgs", sys_mouseargs_destroy)

static HRESULT STDMETHODCALLTYPE sys_mouseargs_get_MouseDelta(IMouseEventArgs *iface, MouseDelta *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMouseEventArgs(iface)->delta;
    return S_OK;
}

static const IMouseEventArgsVtbl sys_mouseargs_vtbl =
{
    sys_mouseargs_QueryInterface,
    sys_mouseargs_AddRef,
    sys_mouseargs_Release,
    sys_mouseargs_GetIids,
    sys_mouseargs_GetRuntimeClassName,
    sys_mouseargs_GetTrustLevel,
    sys_mouseargs_get_MouseDelta,
};

/* ------------------------------------------------------------------------
 * MouseDevice (one per process; GetForCurrentView returns the singleton)
 * ------------------------------------------------------------------------ */
struct sys_mousedevice
{
    IMouseDevice IMouseDevice_iface;
    LONG ref;
    struct event_list moved;
};

static const struct iface_entry sys_mousedevice_ifaces[] =
{
    IFACE_ENTRY(struct sys_mousedevice, IMouseDevice),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_mousedevice, IMouseDevice, struct sys_mousedevice, sys_mousedevice_ifaces,
                            L"Windows.Devices.Input.MouseDevice", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE sys_mousedevice_add_MouseMoved(IMouseDevice *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct sys_mousedevice *device = impl_from_IMouseDevice(iface);
    TRACE("handler %p\n", handler);
    return event_list_add(&device->moved, handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_mousedevice_remove_MouseMoved(IMouseDevice *iface, EventRegistrationToken token)
{
    return event_list_remove(&impl_from_IMouseDevice(iface)->moved, token);
}

static const IMouseDeviceVtbl sys_mousedevice_vtbl =
{
    sys_mousedevice_QueryInterface,
    sys_mousedevice_AddRef,
    sys_mousedevice_Release,
    sys_mousedevice_GetIids,
    sys_mousedevice_GetRuntimeClassName,
    sys_mousedevice_GetTrustLevel,
    sys_mousedevice_add_MouseMoved,
    sys_mousedevice_remove_MouseMoved,
};

static struct sys_mousedevice sys_mousedevice_object = { { &sys_mousedevice_vtbl }, 1 };

void uwpshim_mouse_moved(int dx, int dy)
{
    struct sys_mousedevice *device = &sys_mousedevice_object;
    struct sys_mouseargs *args;
    IUnknown **handlers;
    unsigned int i, count;

    count = event_list_snapshot(&device->moved, &handlers);
    if (!count) return;
    if ((args = calloc(1, sizeof(*args))))
    {
        args->IMouseEventArgs_iface.lpVtbl = &sys_mouseargs_vtbl;
        args->ref = 1;
        args->delta.X = dx;
        args->delta.Y = dy;
        for (i = 0; i < count; i++)
            ISysEventHandler_Invoke((ISysEventHandler *)handlers[i], (IInspectable *)&device->IMouseDevice_iface,
                                    (IInspectable *)&args->IMouseEventArgs_iface);
        IMouseEventArgs_Release(&args->IMouseEventArgs_iface);
    }
    event_list_release_snapshot(handlers, count);
}

/* --- MouseDevice factory: IActivationFactory + IMouseDeviceStatics --- */
struct sys_mousedevice_factory
{
    IActivationFactory IActivationFactory_iface;
    IMouseDeviceStatics IMouseDeviceStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_mousedevice_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_mousedevice_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_mousedevice_factory, IMouseDeviceStatics),
};

SYS_DEFINE_FACTORY(sys_mousedevice, struct sys_mousedevice_factory, sys_mousedevice_factory_ifaces,
                   L"Windows.Devices.Input.MouseDevice", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_mousedevice_statics, IMouseDeviceStatics, struct sys_mousedevice_factory)

static HRESULT STDMETHODCALLTYPE sys_mousedevice_statics_GetForCurrentView(IMouseDeviceStatics *iface, IMouseDevice **result)
{
    if (!result) return E_POINTER;
    *result = &sys_mousedevice_object.IMouseDevice_iface;
    IMouseDevice_AddRef(*result);
    TRACE("-> %p\n", *result);
    return S_OK;
}

static const IMouseDeviceStaticsVtbl sys_mousedevice_statics_vtbl =
{
    sys_mousedevice_statics_QueryInterface,
    sys_mousedevice_statics_AddRef,
    sys_mousedevice_statics_Release,
    sys_mousedevice_statics_GetIids,
    sys_mousedevice_statics_GetRuntimeClassName,
    sys_mousedevice_statics_GetTrustLevel,
    sys_mousedevice_statics_GetForCurrentView,
};

static struct sys_mousedevice_factory sys_mousedevice_factory_object =
{
    { &sys_mousedevice_factory_vtbl },
    { &sys_mousedevice_statics_vtbl },
    1,
};
IActivationFactory *sys_mousedevice_factory = &sys_mousedevice_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * PointerDevice statics (the mouse PointerDevice object lives in eventargs.c)
 * ------------------------------------------------------------------------ */
struct sys_pointerdevice_factory
{
    IActivationFactory IActivationFactory_iface;
    IPointerDeviceStatics IPointerDeviceStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_pointerdevice_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_pointerdevice_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_pointerdevice_factory, IPointerDeviceStatics),
};

SYS_DEFINE_FACTORY(sys_pointerdevice, struct sys_pointerdevice_factory, sys_pointerdevice_factory_ifaces,
                   L"Windows.Devices.Input.PointerDevice", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_pointerdevice_statics, IPointerDeviceStatics, struct sys_pointerdevice_factory)

static HRESULT STDMETHODCALLTYPE sys_pointerdevice_statics_GetPointerDevice(IPointerDeviceStatics *iface, UINT32 pointer_id,
                                                                            IPointerDevice **pointer_device)
{
    if (!pointer_device) return E_POINTER;
    *pointer_device = pointerdevice_get();
    TRACE("id %u -> %p\n", pointer_id, *pointer_device);
    return *pointer_device ? S_OK : E_FAIL;
}
static HRESULT STDMETHODCALLTYPE sys_pointerdevice_statics_GetPointerDevices(IPointerDeviceStatics *iface, IVectorView_PointerDevice **pointer_devices)
{
    IPointerDevice *device;
    HRESULT hr;

    if (!pointer_devices) return E_POINTER;
    *pointer_devices = NULL;
    device = pointerdevice_get();
    hr = sys_vector_create(&sys_vector_type_pointerdevice, (IUnknown **)&device, device ? 1 : 0, (ISysVector **)pointer_devices);
    if (device) IPointerDevice_Release(device);
    TRACE("-> %p\n", *pointer_devices);
    return hr;
}

static const IPointerDeviceStaticsVtbl sys_pointerdevice_statics_vtbl =
{
    sys_pointerdevice_statics_QueryInterface,
    sys_pointerdevice_statics_AddRef,
    sys_pointerdevice_statics_Release,
    sys_pointerdevice_statics_GetIids,
    sys_pointerdevice_statics_GetRuntimeClassName,
    sys_pointerdevice_statics_GetTrustLevel,
    sys_pointerdevice_statics_GetPointerDevice,
    sys_pointerdevice_statics_GetPointerDevices,
};

static struct sys_pointerdevice_factory sys_pointerdevice_factory_object =
{
    { &sys_pointerdevice_factory_vtbl },
    { &sys_pointerdevice_statics_vtbl },
    1,
};
IActivationFactory *sys_pointerdevice_factory = &sys_pointerdevice_factory_object.IActivationFactory_iface;
