/* uwpshim - CoreWindow event argument objects, PointerPoint, PointerPointProperties
 * and the mouse PointerDevice.
 *
 * All CoreWindow event args share one implementation struct (struct winargs);
 * QueryInterface only answers for the interfaces of the args kind. */

#include "uwpshim_private.h"

/* ------------------------------------------------------------------------
 * struct winargs
 * ------------------------------------------------------------------------ */
static inline struct winargs *winargs_from_ICoreWindowEventArgs(ICoreWindowEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, ICoreWindowEventArgs_iface);
}
static inline struct winargs *winargs_from_IKeyEventArgs(IKeyEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IKeyEventArgs_iface);
}
static inline struct winargs *winargs_from_IKeyEventArgs2(IKeyEventArgs2 *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IKeyEventArgs2_iface);
}
static inline struct winargs *winargs_from_ICharacterReceivedEventArgs(ICharacterReceivedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, ICharacterReceivedEventArgs_iface);
}
static inline struct winargs *winargs_from_IPointerEventArgs(IPointerEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IPointerEventArgs_iface);
}
static inline struct winargs *winargs_from_IWindowSizeChangedEventArgs(IWindowSizeChangedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IWindowSizeChangedEventArgs_iface);
}
static inline struct winargs *winargs_from_IVisibilityChangedEventArgs(IVisibilityChangedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IVisibilityChangedEventArgs_iface);
}
static inline struct winargs *winargs_from_IWindowActivatedEventArgs(IWindowActivatedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IWindowActivatedEventArgs_iface);
}
static inline struct winargs *winargs_from_IAcceleratorKeyEventArgs(IAcceleratorKeyEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct winargs, IAcceleratorKeyEventArgs_iface);
}

static const WCHAR *winargs_class_name(enum winargs_kind kind)
{
    switch (kind)
    {
    case WINARGS_KEY: return L"Windows.UI.Core.KeyEventArgs";
    case WINARGS_CHAR: return L"Windows.UI.Core.CharacterReceivedEventArgs";
    case WINARGS_POINTER: return L"Windows.UI.Core.PointerEventArgs";
    case WINARGS_SIZE: return L"Windows.UI.Core.WindowSizeChangedEventArgs";
    case WINARGS_VISIBILITY: return L"Windows.UI.Core.VisibilityChangedEventArgs";
    case WINARGS_ACTIVATED: return L"Windows.UI.Core.WindowActivatedEventArgs";
    case WINARGS_ACCEL: return L"Windows.UI.Core.AcceleratorKeyEventArgs";
    default: return L"Windows.UI.Core.CoreWindowEventArgs";
    }
}

/* Primary interface of each kind (the runtime class's default interface). */
static IInspectable *winargs_primary(struct winargs *args)
{
    switch (args->kind)
    {
    case WINARGS_KEY: return (IInspectable *)&args->IKeyEventArgs_iface;
    case WINARGS_CHAR: return (IInspectable *)&args->ICharacterReceivedEventArgs_iface;
    case WINARGS_POINTER: return (IInspectable *)&args->IPointerEventArgs_iface;
    case WINARGS_SIZE: return (IInspectable *)&args->IWindowSizeChangedEventArgs_iface;
    case WINARGS_VISIBILITY: return (IInspectable *)&args->IVisibilityChangedEventArgs_iface;
    case WINARGS_ACTIVATED: return (IInspectable *)&args->IWindowActivatedEventArgs_iface;
    case WINARGS_ACCEL: return (IInspectable *)&args->IAcceleratorKeyEventArgs_iface;
    default: return (IInspectable *)&args->ICoreWindowEventArgs_iface;
    }
}

static HRESULT winargs_qi(struct winargs *args, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = winargs_primary(args);
    else if (IsEqualGUID(iid, &IID_ICoreWindowEventArgs))
        *out = &args->ICoreWindowEventArgs_iface;
    else if (args->kind == WINARGS_KEY && IsEqualGUID(iid, &IID_IKeyEventArgs))
        *out = &args->IKeyEventArgs_iface;
    else if (args->kind == WINARGS_KEY && IsEqualGUID(iid, &IID_IKeyEventArgs2))
        *out = &args->IKeyEventArgs2_iface;
    else if (args->kind == WINARGS_ACCEL && IsEqualGUID(iid, &IID_IAcceleratorKeyEventArgs))
        *out = &args->IAcceleratorKeyEventArgs_iface;
    else if (args->kind == WINARGS_CHAR && IsEqualGUID(iid, &IID_ICharacterReceivedEventArgs))
        *out = &args->ICharacterReceivedEventArgs_iface;
    else if (args->kind == WINARGS_POINTER && IsEqualGUID(iid, &IID_IPointerEventArgs))
        *out = &args->IPointerEventArgs_iface;
    else if (args->kind == WINARGS_SIZE && IsEqualGUID(iid, &IID_IWindowSizeChangedEventArgs))
        *out = &args->IWindowSizeChangedEventArgs_iface;
    else if (args->kind == WINARGS_VISIBILITY && IsEqualGUID(iid, &IID_IVisibilityChangedEventArgs))
        *out = &args->IVisibilityChangedEventArgs_iface;
    else if (args->kind == WINARGS_ACTIVATED && IsEqualGUID(iid, &IID_IWindowActivatedEventArgs))
        *out = &args->IWindowActivatedEventArgs_iface;
    else
    {
        TRACE("winargs kind %d: %s not supported, returning E_NOINTERFACE\n", args->kind, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG winargs_addref(struct winargs *args)
{
    return InterlockedIncrement(&args->ref);
}

static ULONG winargs_release_impl(struct winargs *args)
{
    ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref)
    {
        if (args->point) IPointerPoint_Release(args->point);
        free(args);
    }
    return ref;
}

static HRESULT winargs_get_iids(struct winargs *args, ULONG *iid_count, IID **iids)
{
    const IID *list[3];
    ULONG count = 0, i;

    if (!iid_count || !iids) return E_POINTER;
    list[count++] = &IID_ICoreWindowEventArgs;
    switch (args->kind)
    {
    case WINARGS_KEY: list[count++] = &IID_IKeyEventArgs; list[count++] = &IID_IKeyEventArgs2; break;
    case WINARGS_CHAR: list[count++] = &IID_ICharacterReceivedEventArgs; break;
    case WINARGS_POINTER: list[count++] = &IID_IPointerEventArgs; break;
    case WINARGS_SIZE: list[count++] = &IID_IWindowSizeChangedEventArgs; break;
    case WINARGS_VISIBILITY: list[count++] = &IID_IVisibilityChangedEventArgs; break;
    case WINARGS_ACTIVATED: list[count++] = &IID_IWindowActivatedEventArgs; break;
    case WINARGS_ACCEL: list[count++] = &IID_IAcceleratorKeyEventArgs; break;
    default: break;
    }
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    for (i = 0; i < count; i++) (*iids)[i] = *list[i];
    *iid_count = count;
    return S_OK;
}

static HRESULT winargs_get_class_name(struct winargs *args, HSTRING *name)
{
    if (!name) return E_POINTER;
    return hstring_from_wide(winargs_class_name(args->kind), name);
}

static HRESULT winargs_get_trust_level(TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

/* Generates the six IInspectable methods of one winargs interface. */
#define DEFINE_WINARGS_IINSPECTABLE(pfx, iface_type)                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)    \
    {                                                                                                   \
        return winargs_qi(winargs_from_##iface_type(iface), iid, out);                                  \
    }                                                                                                   \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                      \
    {                                                                                                   \
        return winargs_addref(winargs_from_##iface_type(iface));                                        \
    }                                                                                                   \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                     \
    {                                                                                                   \
        return winargs_release_impl(winargs_from_##iface_type(iface));                                  \
    }                                                                                                   \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)     \
    {                                                                                                   \
        return winargs_get_iids(winargs_from_##iface_type(iface), iid_count, iids);                     \
    }                                                                                                   \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)  \
    {                                                                                                   \
        return winargs_get_class_name(winargs_from_##iface_type(iface), class_name);                    \
    }                                                                                                   \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)    \
    {                                                                                                   \
        (void)iface;                                                                                    \
        return winargs_get_trust_level(trust_level);                                                    \
    }

/* --- ICoreWindowEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(cwargs, ICoreWindowEventArgs)

static HRESULT STDMETHODCALLTYPE cwargs_get_Handled(ICoreWindowEventArgs *iface, boolean *value)
{
    struct winargs *args = winargs_from_ICoreWindowEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->handled;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE cwargs_put_Handled(ICoreWindowEventArgs *iface, boolean value)
{
    struct winargs *args = winargs_from_ICoreWindowEventArgs(iface);
    args->handled = value;
    return S_OK;
}

static const ICoreWindowEventArgsVtbl cwargs_vtbl =
{
    cwargs_QueryInterface,
    cwargs_AddRef,
    cwargs_Release,
    cwargs_GetIids,
    cwargs_GetRuntimeClassName,
    cwargs_GetTrustLevel,
    cwargs_get_Handled,
    cwargs_put_Handled,
};

/* --- IKeyEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(keyargs, IKeyEventArgs)

static HRESULT STDMETHODCALLTYPE keyargs_get_VirtualKey(IKeyEventArgs *iface, VirtualKey *value)
{
    struct winargs *args = winargs_from_IKeyEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE keyargs_get_KeyStatus(IKeyEventArgs *iface, CorePhysicalKeyStatus *value)
{
    struct winargs *args = winargs_from_IKeyEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key_status;
    return S_OK;
}

static const IKeyEventArgsVtbl keyargs_vtbl =
{
    keyargs_QueryInterface,
    keyargs_AddRef,
    keyargs_Release,
    keyargs_GetIids,
    keyargs_GetRuntimeClassName,
    keyargs_GetTrustLevel,
    keyargs_get_VirtualKey,
    keyargs_get_KeyStatus,
};

/* --- IKeyEventArgs2 --- */
DEFINE_WINARGS_IINSPECTABLE(keyargs2, IKeyEventArgs2)

static HRESULT STDMETHODCALLTYPE keyargs2_get_DeviceId(IKeyEventArgs2 *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"", value);
}

static const IKeyEventArgs2Vtbl keyargs2_vtbl =
{
    keyargs2_QueryInterface,
    keyargs2_AddRef,
    keyargs2_Release,
    keyargs2_GetIids,
    keyargs2_GetRuntimeClassName,
    keyargs2_GetTrustLevel,
    keyargs2_get_DeviceId,
};

/* --- ICharacterReceivedEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(charargs, ICharacterReceivedEventArgs)

static HRESULT STDMETHODCALLTYPE charargs_get_KeyCode(ICharacterReceivedEventArgs *iface, UINT32 *value)
{
    struct winargs *args = winargs_from_ICharacterReceivedEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key_code;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE charargs_get_KeyStatus(ICharacterReceivedEventArgs *iface, CorePhysicalKeyStatus *value)
{
    struct winargs *args = winargs_from_ICharacterReceivedEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key_status;
    return S_OK;
}

static const ICharacterReceivedEventArgsVtbl charargs_vtbl =
{
    charargs_QueryInterface,
    charargs_AddRef,
    charargs_Release,
    charargs_GetIids,
    charargs_GetRuntimeClassName,
    charargs_GetTrustLevel,
    charargs_get_KeyCode,
    charargs_get_KeyStatus,
};

/* --- IPointerEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(ptrargs, IPointerEventArgs)

static HRESULT STDMETHODCALLTYPE ptrargs_get_CurrentPoint(IPointerEventArgs *iface, IPointerPoint **value)
{
    struct winargs *args = winargs_from_IPointerEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->point;
    if (*value) IPointerPoint_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ptrargs_get_KeyModifiers(IPointerEventArgs *iface, VirtualKeyModifiers *value)
{
    struct winargs *args = winargs_from_IPointerEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->modifiers;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ptrargs_GetIntermediatePoints(IPointerEventArgs *iface, IVector_PointerPoint **value)
{
    FIXME("intermediate pointer history is not available, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IPointerEventArgsVtbl ptrargs_vtbl =
{
    ptrargs_QueryInterface,
    ptrargs_AddRef,
    ptrargs_Release,
    ptrargs_GetIids,
    ptrargs_GetRuntimeClassName,
    ptrargs_GetTrustLevel,
    ptrargs_get_CurrentPoint,
    ptrargs_get_KeyModifiers,
    ptrargs_GetIntermediatePoints,
};

/* --- IWindowSizeChangedEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(sizeargs, IWindowSizeChangedEventArgs)

static HRESULT STDMETHODCALLTYPE sizeargs_get_Size(IWindowSizeChangedEventArgs *iface, Size *value)
{
    struct winargs *args = winargs_from_IWindowSizeChangedEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->size;
    return S_OK;
}

static const IWindowSizeChangedEventArgsVtbl sizeargs_vtbl =
{
    sizeargs_QueryInterface,
    sizeargs_AddRef,
    sizeargs_Release,
    sizeargs_GetIids,
    sizeargs_GetRuntimeClassName,
    sizeargs_GetTrustLevel,
    sizeargs_get_Size,
};

/* --- IVisibilityChangedEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(visargs, IVisibilityChangedEventArgs)

static HRESULT STDMETHODCALLTYPE visargs_get_Visible(IVisibilityChangedEventArgs *iface, boolean *value)
{
    struct winargs *args = winargs_from_IVisibilityChangedEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->visible;
    return S_OK;
}

static const IVisibilityChangedEventArgsVtbl visargs_vtbl =
{
    visargs_QueryInterface,
    visargs_AddRef,
    visargs_Release,
    visargs_GetIids,
    visargs_GetRuntimeClassName,
    visargs_GetTrustLevel,
    visargs_get_Visible,
};

/* --- IWindowActivatedEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(actargs, IWindowActivatedEventArgs)

static HRESULT STDMETHODCALLTYPE actargs_get_WindowActivationState(IWindowActivatedEventArgs *iface,
                                                                   CoreWindowActivationState *value)
{
    struct winargs *args = winargs_from_IWindowActivatedEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->activation_state;
    return S_OK;
}

static const IWindowActivatedEventArgsVtbl actargs_vtbl =
{
    actargs_QueryInterface,
    actargs_AddRef,
    actargs_Release,
    actargs_GetIids,
    actargs_GetRuntimeClassName,
    actargs_GetTrustLevel,
    actargs_get_WindowActivationState,
};

/* --- IAcceleratorKeyEventArgs --- */
DEFINE_WINARGS_IINSPECTABLE(accelargs, IAcceleratorKeyEventArgs)

static HRESULT STDMETHODCALLTYPE accelargs_get_EventType(IAcceleratorKeyEventArgs *iface, CoreAcceleratorKeyEventType *value)
{
    struct winargs *args = winargs_from_IAcceleratorKeyEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->accel_type;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE accelargs_get_VirtualKey(IAcceleratorKeyEventArgs *iface, VirtualKey *value)
{
    struct winargs *args = winargs_from_IAcceleratorKeyEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE accelargs_get_KeyStatus(IAcceleratorKeyEventArgs *iface, CorePhysicalKeyStatus *value)
{
    struct winargs *args = winargs_from_IAcceleratorKeyEventArgs(iface);
    if (!value) return E_POINTER;
    *value = args->key_status;
    return S_OK;
}

static const IAcceleratorKeyEventArgsVtbl accelargs_vtbl =
{
    accelargs_QueryInterface,
    accelargs_AddRef,
    accelargs_Release,
    accelargs_GetIids,
    accelargs_GetRuntimeClassName,
    accelargs_GetTrustLevel,
    accelargs_get_EventType,
    accelargs_get_VirtualKey,
    accelargs_get_KeyStatus,
};

struct winargs *winargs_create(enum winargs_kind kind)
{
    struct winargs *args = calloc(1, sizeof(*args));

    if (!args) return NULL;
    args->ICoreWindowEventArgs_iface.lpVtbl = &cwargs_vtbl;
    args->IKeyEventArgs_iface.lpVtbl = &keyargs_vtbl;
    args->IKeyEventArgs2_iface.lpVtbl = &keyargs2_vtbl;
    args->ICharacterReceivedEventArgs_iface.lpVtbl = &charargs_vtbl;
    args->IPointerEventArgs_iface.lpVtbl = &ptrargs_vtbl;
    args->IWindowSizeChangedEventArgs_iface.lpVtbl = &sizeargs_vtbl;
    args->IVisibilityChangedEventArgs_iface.lpVtbl = &visargs_vtbl;
    args->IWindowActivatedEventArgs_iface.lpVtbl = &actargs_vtbl;
    args->IAcceleratorKeyEventArgs_iface.lpVtbl = &accelargs_vtbl;
    args->ref = 1;
    args->kind = kind;
    return args;
}

void winargs_release(struct winargs *args)
{
    if (args) winargs_release_impl(args);
}

/* ------------------------------------------------------------------------
 * PointerDevice (mouse singleton)
 * ------------------------------------------------------------------------ */
struct pointerdevice
{
    IPointerDevice IPointerDevice_iface;
    IPointerDevice2 IPointerDevice2_iface;
    LONG ref;
};

static const struct iface_entry pointerdevice_table[] =
{
    IFACE_ENTRY(struct pointerdevice, IPointerDevice),
    IFACE_ENTRY(struct pointerdevice, IPointerDevice2),
};

DEFINE_PRIMARY_IINSPECTABLE(pointerdevice, IPointerDevice, struct pointerdevice, pointerdevice_table,
                            L"Windows.Devices.Input.PointerDevice", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE pointerdevice_get_PointerDeviceType(IPointerDevice *iface, PointerDeviceType *value)
{
    if (!value) return E_POINTER;
    *value = PointerDeviceType_Mouse;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerdevice_get_IsIntegrated(IPointerDevice *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerdevice_get_MaxContacts(IPointerDevice *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerdevice_get_PhysicalDeviceRect(IPointerDevice *iface, Rect *value)
{
    if (!value) return E_POINTER;
    value->X = value->Y = 0.0f;
    value->Width = (FLOAT)GetSystemMetrics(SM_CXSCREEN);
    value->Height = (FLOAT)GetSystemMetrics(SM_CYSCREEN);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerdevice_get_ScreenRect(IPointerDevice *iface, Rect *value)
{
    return pointerdevice_get_PhysicalDeviceRect(iface, value);
}

static HRESULT STDMETHODCALLTYPE pointerdevice_get_SupportedUsages(IPointerDevice *iface,
                                                                   __FIVectorView_1_PointerDeviceUsage **value)
{
    FIXME("returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IPointerDeviceVtbl pointerdevice_vtbl =
{
    pointerdevice_QueryInterface,
    pointerdevice_AddRef,
    pointerdevice_Release,
    pointerdevice_GetIids,
    pointerdevice_GetRuntimeClassName,
    pointerdevice_GetTrustLevel,
    pointerdevice_get_PointerDeviceType,
    pointerdevice_get_IsIntegrated,
    pointerdevice_get_MaxContacts,
    pointerdevice_get_PhysicalDeviceRect,
    pointerdevice_get_ScreenRect,
    pointerdevice_get_SupportedUsages,
};

DEFINE_IINSPECTABLE(pointerdevice2, IPointerDevice2, struct pointerdevice, IPointerDevice_iface)

static HRESULT STDMETHODCALLTYPE pointerdevice2_get_MaxPointersWithZDistance(IPointerDevice2 *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = 0;
    return S_OK;
}

static const IPointerDevice2Vtbl pointerdevice2_vtbl =
{
    pointerdevice2_QueryInterface,
    pointerdevice2_AddRef,
    pointerdevice2_Release,
    pointerdevice2_GetIids,
    pointerdevice2_GetRuntimeClassName,
    pointerdevice2_GetTrustLevel,
    pointerdevice2_get_MaxPointersWithZDistance,
};

static struct pointerdevice mouse_device =
{
    {&pointerdevice_vtbl},
    {&pointerdevice2_vtbl},
    1,
};

IPointerDevice *pointerdevice_get(void)
{
    IPointerDevice_AddRef(&mouse_device.IPointerDevice_iface);
    return &mouse_device.IPointerDevice_iface;
}

/* ------------------------------------------------------------------------
 * PointerPoint + PointerPointProperties (one object exposing both)
 * ------------------------------------------------------------------------ */
struct pointerpoint
{
    IPointerPoint IPointerPoint_iface;
    IPointerPointProperties IPointerPointProperties_iface;
    IPointerPointProperties2 IPointerPointProperties2_iface;
    LONG ref;
    struct pointer_info info;
};

static const struct iface_entry pointerpoint_table[] =
{
    IFACE_ENTRY(struct pointerpoint, IPointerPoint),
    IFACE_ENTRY(struct pointerpoint, IPointerPointProperties),
    IFACE_ENTRY(struct pointerpoint, IPointerPointProperties2),
};

static void pointerpoint_destroy(struct pointerpoint *point)
{
    free(point);
}

DEFINE_PRIMARY_IINSPECTABLE(pointerpoint, IPointerPoint, struct pointerpoint, pointerpoint_table,
                            L"Windows.UI.Input.PointerPoint", pointerpoint_destroy)

static HRESULT STDMETHODCALLTYPE pointerpoint_get_PointerDevice(IPointerPoint *iface, IPointerDevice **value)
{
    if (!value) return E_POINTER;
    *value = pointerdevice_get();
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_Position(IPointerPoint *iface, Point *value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = point->info.position;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_RawPosition(IPointerPoint *iface, Point *value)
{
    return pointerpoint_get_Position(iface, value);
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_PointerId(IPointerPoint *iface, UINT32 *value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = point->info.pointer_id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_FrameId(IPointerPoint *iface, UINT32 *value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = point->info.frame_id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_Timestamp(IPointerPoint *iface, UINT64 *value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = point->info.timestamp;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_IsInContact(IPointerPoint *iface, boolean *value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = point->info.in_contact;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE pointerpoint_get_Properties(IPointerPoint *iface, IPointerPointProperties **value)
{
    struct pointerpoint *point = impl_from_IPointerPoint(iface);
    if (!value) return E_POINTER;
    *value = &point->IPointerPointProperties_iface;
    IPointerPointProperties_AddRef(*value);
    return S_OK;
}

static const IPointerPointVtbl pointerpoint_vtbl =
{
    pointerpoint_QueryInterface,
    pointerpoint_AddRef,
    pointerpoint_Release,
    pointerpoint_GetIids,
    pointerpoint_GetRuntimeClassName,
    pointerpoint_GetTrustLevel,
    pointerpoint_get_PointerDevice,
    pointerpoint_get_Position,
    pointerpoint_get_RawPosition,
    pointerpoint_get_PointerId,
    pointerpoint_get_FrameId,
    pointerpoint_get_Timestamp,
    pointerpoint_get_IsInContact,
    pointerpoint_get_Properties,
};

/* --- IPointerPointProperties --- */
DEFINE_IINSPECTABLE(ptrprops, IPointerPointProperties, struct pointerpoint, IPointerPoint_iface)

#define PTRPROPS_FLOAT(name, val)                                                                   \
    static HRESULT STDMETHODCALLTYPE ptrprops_get_##name(IPointerPointProperties *iface, FLOAT *value) \
    {                                                                                               \
        if (!value) return E_POINTER;                                                               \
        *value = (val);                                                                             \
        return S_OK;                                                                                \
    }
#define PTRPROPS_BOOL(name, expr)                                                                   \
    static HRESULT STDMETHODCALLTYPE ptrprops_get_##name(IPointerPointProperties *iface, boolean *value) \
    {                                                                                               \
        struct pointerpoint *point = impl_from_IPointerPointProperties(iface);                      \
        (void)point;                                                                                \
        if (!value) return E_POINTER;                                                               \
        *value = (expr);                                                                            \
        return S_OK;                                                                                \
    }

static HRESULT STDMETHODCALLTYPE ptrprops_get_Pressure(IPointerPointProperties *iface, FLOAT *value)
{
    struct pointerpoint *point = impl_from_IPointerPointProperties(iface);
    if (!value) return E_POINTER;
    *value = point->info.in_contact ? 0.5f : 0.0f;
    return S_OK;
}

PTRPROPS_BOOL(IsInverted, FALSE)
PTRPROPS_BOOL(IsEraser, FALSE)
PTRPROPS_FLOAT(Orientation, 0.0f)
PTRPROPS_FLOAT(XTilt, 0.0f)
PTRPROPS_FLOAT(YTilt, 0.0f)
PTRPROPS_FLOAT(Twist, 0.0f)

static HRESULT STDMETHODCALLTYPE ptrprops_get_ContactRect(IPointerPointProperties *iface, Rect *value)
{
    struct pointerpoint *point = impl_from_IPointerPointProperties(iface);
    if (!value) return E_POINTER;
    value->X = point->info.position.X;
    value->Y = point->info.position.Y;
    value->Width = value->Height = 1.0f;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ptrprops_get_ContactRectRaw(IPointerPointProperties *iface, Rect *value)
{
    return ptrprops_get_ContactRect(iface, value);
}

PTRPROPS_BOOL(TouchConfidence, FALSE)
PTRPROPS_BOOL(IsLeftButtonPressed, point->info.left)
PTRPROPS_BOOL(IsRightButtonPressed, point->info.right)
PTRPROPS_BOOL(IsMiddleButtonPressed, point->info.middle)

static HRESULT STDMETHODCALLTYPE ptrprops_get_MouseWheelDelta(IPointerPointProperties *iface, INT32 *value)
{
    struct pointerpoint *point = impl_from_IPointerPointProperties(iface);
    if (!value) return E_POINTER;
    *value = point->info.wheel_delta;
    return S_OK;
}

PTRPROPS_BOOL(IsHorizontalMouseWheel, point->info.horizontal_wheel)
PTRPROPS_BOOL(IsPrimary, TRUE)
PTRPROPS_BOOL(IsInRange, TRUE)
PTRPROPS_BOOL(IsCanceled, FALSE)
PTRPROPS_BOOL(IsBarrelButtonPressed, FALSE)
PTRPROPS_BOOL(IsXButton1Pressed, point->info.xbutton1)
PTRPROPS_BOOL(IsXButton2Pressed, point->info.xbutton2)

static HRESULT STDMETHODCALLTYPE ptrprops_get_PointerUpdateKind(IPointerPointProperties *iface, PointerUpdateKind *value)
{
    struct pointerpoint *point = impl_from_IPointerPointProperties(iface);
    if (!value) return E_POINTER;
    *value = point->info.update_kind;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ptrprops_HasUsage(IPointerPointProperties *iface, UINT32 usage_page, UINT32 usage_id,
                                                   boolean *value)
{
    FIXME("HID usages are not supported\n");
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ptrprops_GetUsageValue(IPointerPointProperties *iface, UINT32 usage_page,
                                                        UINT32 usage_id, INT32 *value)
{
    FIXME("HID usages are not supported, returning E_NOTIMPL\n");
    if (value) *value = 0;
    return E_NOTIMPL;
}

static const IPointerPointPropertiesVtbl ptrprops_vtbl =
{
    ptrprops_QueryInterface,
    ptrprops_AddRef,
    ptrprops_Release,
    ptrprops_GetIids,
    ptrprops_GetRuntimeClassName,
    ptrprops_GetTrustLevel,
    ptrprops_get_Pressure,
    ptrprops_get_IsInverted,
    ptrprops_get_IsEraser,
    ptrprops_get_Orientation,
    ptrprops_get_XTilt,
    ptrprops_get_YTilt,
    ptrprops_get_Twist,
    ptrprops_get_ContactRect,
    ptrprops_get_ContactRectRaw,
    ptrprops_get_TouchConfidence,
    ptrprops_get_IsLeftButtonPressed,
    ptrprops_get_IsRightButtonPressed,
    ptrprops_get_IsMiddleButtonPressed,
    ptrprops_get_MouseWheelDelta,
    ptrprops_get_IsHorizontalMouseWheel,
    ptrprops_get_IsPrimary,
    ptrprops_get_IsInRange,
    ptrprops_get_IsCanceled,
    ptrprops_get_IsBarrelButtonPressed,
    ptrprops_get_IsXButton1Pressed,
    ptrprops_get_IsXButton2Pressed,
    ptrprops_get_PointerUpdateKind,
    ptrprops_HasUsage,
    ptrprops_GetUsageValue,
};

/* --- IPointerPointProperties2 --- */
DEFINE_IINSPECTABLE(ptrprops2, IPointerPointProperties2, struct pointerpoint, IPointerPoint_iface)

static HRESULT STDMETHODCALLTYPE ptrprops2_get_ZDistance(IPointerPointProperties2 *iface, IReference_FLOAT **value)
{
    if (!value) return E_POINTER;
    *value = NULL; /* mouse: no Z distance */
    return S_OK;
}

static const IPointerPointProperties2Vtbl ptrprops2_vtbl =
{
    ptrprops2_QueryInterface,
    ptrprops2_AddRef,
    ptrprops2_Release,
    ptrprops2_GetIids,
    ptrprops2_GetRuntimeClassName,
    ptrprops2_GetTrustLevel,
    ptrprops2_get_ZDistance,
};

HRESULT pointerpoint_create(const struct pointer_info *info, IPointerPoint **out)
{
    struct pointerpoint *point;

    *out = NULL;
    if (!(point = calloc(1, sizeof(*point)))) return E_OUTOFMEMORY;
    point->IPointerPoint_iface.lpVtbl = &pointerpoint_vtbl;
    point->IPointerPointProperties_iface.lpVtbl = &ptrprops_vtbl;
    point->IPointerPointProperties2_iface.lpVtbl = &ptrprops2_vtbl;
    point->ref = 1;
    point->info = *info;
    *out = &point->IPointerPoint_iface;
    return S_OK;
}
