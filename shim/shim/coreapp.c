/* uwpshim - Windows.ApplicationModel.Core.CoreApplication (statics incl. Run),
 * CoreApplicationView, LaunchActivatedEventArgs and a minimal PropertySet. */

#include "uwpshim_private.h"

/* ------------------------------------------------------------------------
 * PropertySet: IPropertySet + IMap<HSTRING, IInspectable*> + IObservableMap +
 * IIterable<IKeyValuePair<HSTRING, IInspectable*>>
 * ------------------------------------------------------------------------ */
struct propertyset_entry
{
    HSTRING key;
    IInspectable *value;
};

struct propertyset
{
    IPropertySet IPropertySet_iface;
    IMap_HSTRING_IInspectable IMap_HSTRING_IInspectable_iface;
    IObservableMap_HSTRING_IInspectable IObservableMap_HSTRING_IInspectable_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_IKeyValuePair_HSTRING_IInspectable_iface;
    LONG ref;
    struct propertyset_entry *entries;
    unsigned int count, capacity;
    struct event_list ev_map_changed;
};

static const struct iface_entry propertyset_table[] =
{
    IFACE_ENTRY(struct propertyset, IPropertySet),
    IFACE_ENTRY(struct propertyset, IMap_HSTRING_IInspectable),
    IFACE_ENTRY(struct propertyset, IObservableMap_HSTRING_IInspectable),
    IFACE_ENTRY(struct propertyset, IIterable_IKeyValuePair_HSTRING_IInspectable),
};

static void propertyset_clear_entries(struct propertyset *set)
{
    unsigned int i;
    for (i = 0; i < set->count; i++)
    {
        WindowsDeleteString(set->entries[i].key);
        if (set->entries[i].value) IInspectable_Release(set->entries[i].value);
    }
    set->count = 0;
}

static void propertyset_destroy(struct propertyset *set)
{
    TRACE("set %p\n", set);
    propertyset_clear_entries(set);
    free(set->entries);
    event_list_clear(&set->ev_map_changed);
    free(set);
}

DEFINE_PRIMARY_IINSPECTABLE(propertyset, IPropertySet, struct propertyset, propertyset_table,
                            L"Windows.Foundation.Collections.PropertySet", propertyset_destroy)

static const IPropertySetVtbl propertyset_vtbl =
{
    propertyset_QueryInterface,
    propertyset_AddRef,
    propertyset_Release,
    propertyset_GetIids,
    propertyset_GetRuntimeClassName,
    propertyset_GetTrustLevel,
};

DEFINE_IINSPECTABLE(propertymap, IMap_HSTRING_IInspectable, struct propertyset, IPropertySet_iface)

/* Caller holds uwpshim_cs. */
static int propertyset_find(struct propertyset *set, HSTRING key)
{
    unsigned int i;
    INT32 order;
    for (i = 0; i < set->count; i++)
        if (SUCCEEDED(WindowsCompareStringOrdinal(set->entries[i].key, key, &order)) && !order) return (int)i;
    return -1;
}

static HRESULT STDMETHODCALLTYPE propertymap_Lookup(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    /* ApplicationDataContainerSettings (and so C++/CX code using it) expects a NULL value, not E_BOUNDS,
     * for a missing key: Halo Wars 2 looks up "HasRunPeviously" on first launch without HasKey(). */
    HRESULT hr = S_OK;
    int index;

    TRACE("set %p, key %s\n", set, debugstr_hstring(key));
    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if ((index = propertyset_find(set, key)) >= 0)
    {
        *value = set->entries[index].value;
        if (*value) IInspectable_AddRef(*value);
        hr = S_OK;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE propertymap_get_Size(IMap_HSTRING_IInspectable *iface, unsigned int *size)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    if (!size) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *size = set->count;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propertymap_HasKey(IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    if (!found) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *found = propertyset_find(set, key) >= 0;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propertymap_GetView(IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view)
{
    FIXME("map views are not supported, returning E_NOTIMPL\n");
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE propertymap_Insert(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *value, boolean *replaced)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    IInspectable *old_value = NULL;
    HSTRING key_copy = NULL;
    HRESULT hr;
    int index;

    TRACE("set %p, key %s, value %p\n", set, debugstr_hstring(key), value);
    if (!replaced) return E_POINTER;
    *replaced = FALSE;

    EnterCriticalSection(&uwpshim_cs);
    if ((index = propertyset_find(set, key)) >= 0)
    {
        old_value = set->entries[index].value;
        set->entries[index].value = value;
        if (value) IInspectable_AddRef(value);
        *replaced = TRUE;
        hr = S_OK;
    }
    else if (FAILED(hr = WindowsDuplicateString(key, &key_copy)))
    {
        /* nothing */
    }
    else
    {
        if (set->count == set->capacity)
        {
            unsigned int capacity = set->capacity ? set->capacity * 2 : 8;
            struct propertyset_entry *entries = realloc(set->entries, capacity * sizeof(*entries));
            if (!entries) hr = E_OUTOFMEMORY;
            else
            {
                set->entries = entries;
                set->capacity = capacity;
            }
        }
        if (SUCCEEDED(hr))
        {
            set->entries[set->count].key = key_copy;
            set->entries[set->count].value = value;
            if (value) IInspectable_AddRef(value);
            set->count++;
        }
        else WindowsDeleteString(key_copy);
    }
    LeaveCriticalSection(&uwpshim_cs);

    if (old_value) IInspectable_Release(old_value);
    return hr;
}

static HRESULT STDMETHODCALLTYPE propertymap_Remove(IMap_HSTRING_IInspectable *iface, HSTRING key)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    struct propertyset_entry entry = {0};
    HRESULT hr = E_BOUNDS;
    int index;

    TRACE("set %p, key %s\n", set, debugstr_hstring(key));
    EnterCriticalSection(&uwpshim_cs);
    if ((index = propertyset_find(set, key)) >= 0)
    {
        entry = set->entries[index];
        memmove(&set->entries[index], &set->entries[index + 1], (set->count - index - 1) * sizeof(entry));
        set->count--;
        hr = S_OK;
    }
    LeaveCriticalSection(&uwpshim_cs);

    if (SUCCEEDED(hr))
    {
        WindowsDeleteString(entry.key);
        if (entry.value) IInspectable_Release(entry.value);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE propertymap_Clear(IMap_HSTRING_IInspectable *iface)
{
    struct propertyset *set = impl_from_IMap_HSTRING_IInspectable(iface);
    TRACE("set %p\n", set);
    EnterCriticalSection(&uwpshim_cs);
    propertyset_clear_entries(set);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static const IMap_HSTRING_IInspectableVtbl propertymap_vtbl =
{
    propertymap_QueryInterface,
    propertymap_AddRef,
    propertymap_Release,
    propertymap_GetIids,
    propertymap_GetRuntimeClassName,
    propertymap_GetTrustLevel,
    propertymap_Lookup,
    propertymap_get_Size,
    propertymap_HasKey,
    propertymap_GetView,
    propertymap_Insert,
    propertymap_Remove,
    propertymap_Clear,
};

DEFINE_IINSPECTABLE(propertyobs, IObservableMap_HSTRING_IInspectable, struct propertyset, IPropertySet_iface)
DEFINE_EVENT_ADD_REMOVE(propertyobs, IObservableMap_HSTRING_IInspectable, struct propertyset, MapChanged, IMapChangedEventHandler_HSTRING_IInspectable, ev_map_changed)

static const IObservableMap_HSTRING_IInspectableVtbl propertyobs_vtbl =
{
    propertyobs_QueryInterface,
    propertyobs_AddRef,
    propertyobs_Release,
    propertyobs_GetIids,
    propertyobs_GetRuntimeClassName,
    propertyobs_GetTrustLevel,
    propertyobs_add_MapChanged,
    propertyobs_remove_MapChanged,
};

DEFINE_IINSPECTABLE(propertyiter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct propertyset, IPropertySet_iface)

static HRESULT STDMETHODCALLTYPE propertyiter_First(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
                                                    IIterator_IKeyValuePair_HSTRING_IInspectable **value)
{
    FIXME("iterating a PropertySet is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl propertyiter_vtbl =
{
    propertyiter_QueryInterface,
    propertyiter_AddRef,
    propertyiter_Release,
    propertyiter_GetIids,
    propertyiter_GetRuntimeClassName,
    propertyiter_GetTrustLevel,
    propertyiter_First,
};

HRESULT propertyset_create(IPropertySet **out)
{
    struct propertyset *set;

    *out = NULL;
    if (!(set = calloc(1, sizeof(*set)))) return E_OUTOFMEMORY;
    set->IPropertySet_iface.lpVtbl = &propertyset_vtbl;
    set->IMap_HSTRING_IInspectable_iface.lpVtbl = &propertymap_vtbl;
    set->IObservableMap_HSTRING_IInspectable_iface.lpVtbl = &propertyobs_vtbl;
    set->IIterable_IKeyValuePair_HSTRING_IInspectable_iface.lpVtbl = &propertyiter_vtbl;
    set->ref = 1;
    *out = &set->IPropertySet_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * LaunchActivatedEventArgs
 * ------------------------------------------------------------------------ */
struct launchargs
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    ILaunchActivatedEventArgs ILaunchActivatedEventArgs_iface;
    IPrelaunchActivatedEventArgs IPrelaunchActivatedEventArgs_iface;
    IApplicationViewActivatedEventArgs IApplicationViewActivatedEventArgs_iface;
    LONG ref;
};

static const struct iface_entry launchargs_table[] =
{
    IFACE_ENTRY(struct launchargs, IActivatedEventArgs),
    IFACE_ENTRY(struct launchargs, ILaunchActivatedEventArgs),
    IFACE_ENTRY(struct launchargs, IPrelaunchActivatedEventArgs),
    IFACE_ENTRY(struct launchargs, IApplicationViewActivatedEventArgs),
};

static void launchargs_destroy(struct launchargs *args)
{
    free(args);
}

DEFINE_PRIMARY_IINSPECTABLE(launchargs, IActivatedEventArgs, struct launchargs, launchargs_table,
                            L"Windows.ApplicationModel.Activation.LaunchActivatedEventArgs", launchargs_destroy)

static HRESULT STDMETHODCALLTYPE launchargs_get_Kind(IActivatedEventArgs *iface, ActivationKind *value)
{
    if (!value) return E_POINTER;
    *value = ActivationKind_Launch;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE launchargs_get_PreviousExecutionState(IActivatedEventArgs *iface, ApplicationExecutionState *value)
{
    if (!value) return E_POINTER;
    *value = ApplicationExecutionState_NotRunning;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE launchargs_get_SplashScreen(IActivatedEventArgs *iface, ISplashScreen **value)
{
    if (!value) return E_POINTER;
    *value = NULL; /* no splash screen under the shim */
    return S_OK;
}

static const IActivatedEventArgsVtbl launchargs_vtbl =
{
    launchargs_QueryInterface,
    launchargs_AddRef,
    launchargs_Release,
    launchargs_GetIids,
    launchargs_GetRuntimeClassName,
    launchargs_GetTrustLevel,
    launchargs_get_Kind,
    launchargs_get_PreviousExecutionState,
    launchargs_get_SplashScreen,
};

DEFINE_IINSPECTABLE(launchargs2, ILaunchActivatedEventArgs, struct launchargs, IActivatedEventArgs_iface)

static HRESULT STDMETHODCALLTYPE launchargs2_get_Arguments(ILaunchActivatedEventArgs *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"", value);
}

static HRESULT STDMETHODCALLTYPE launchargs2_get_TileId(ILaunchActivatedEventArgs *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"App", value);
}

static const ILaunchActivatedEventArgsVtbl launchargs2_vtbl =
{
    launchargs2_QueryInterface,
    launchargs2_AddRef,
    launchargs2_Release,
    launchargs2_GetIids,
    launchargs2_GetRuntimeClassName,
    launchargs2_GetTrustLevel,
    launchargs2_get_Arguments,
    launchargs2_get_TileId,
};

DEFINE_IINSPECTABLE(prelaunchargs, IPrelaunchActivatedEventArgs, struct launchargs, IActivatedEventArgs_iface)

static HRESULT STDMETHODCALLTYPE prelaunchargs_get_PrelaunchActivated(IPrelaunchActivatedEventArgs *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IPrelaunchActivatedEventArgsVtbl prelaunchargs_vtbl =
{
    prelaunchargs_QueryInterface,
    prelaunchargs_AddRef,
    prelaunchargs_Release,
    prelaunchargs_GetIids,
    prelaunchargs_GetRuntimeClassName,
    prelaunchargs_GetTrustLevel,
    prelaunchargs_get_PrelaunchActivated,
};

DEFINE_IINSPECTABLE(viewactargs, IApplicationViewActivatedEventArgs, struct launchargs, IActivatedEventArgs_iface)

static HRESULT STDMETHODCALLTYPE viewactargs_get_CurrentlyShownApplicationViewId(IApplicationViewActivatedEventArgs *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = 1;
    return S_OK;
}

static const IApplicationViewActivatedEventArgsVtbl viewactargs_vtbl =
{
    viewactargs_QueryInterface,
    viewactargs_AddRef,
    viewactargs_Release,
    viewactargs_GetIids,
    viewactargs_GetRuntimeClassName,
    viewactargs_GetTrustLevel,
    viewactargs_get_CurrentlyShownApplicationViewId,
};

static HRESULT launchargs_create(IActivatedEventArgs **out)
{
    struct launchargs *args;

    *out = NULL;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    args->IActivatedEventArgs_iface.lpVtbl = &launchargs_vtbl;
    args->ILaunchActivatedEventArgs_iface.lpVtbl = &launchargs2_vtbl;
    args->IPrelaunchActivatedEventArgs_iface.lpVtbl = &prelaunchargs_vtbl;
    args->IApplicationViewActivatedEventArgs_iface.lpVtbl = &viewactargs_vtbl;
    args->ref = 1;
    *out = &args->IActivatedEventArgs_iface;
    return S_OK;
}


/* ------------------------------------------------------------------------
 * CoreApplicationView (the single main view)
 * ------------------------------------------------------------------------ */
struct coreappview
{
    ICoreApplicationView ICoreApplicationView_iface;
    ICoreApplicationView2 ICoreApplicationView2_iface;
    ICoreApplicationView3 ICoreApplicationView3_iface;
    ICoreApplicationView5 ICoreApplicationView5_iface;
    ICoreApplicationView6 ICoreApplicationView6_iface;
    LONG ref;
    struct corewindow *window;   /* attached by Run */
    IPropertySet *properties;
    struct event_list ev_activated;
    struct event_list ev_hosted_view_closing;
};

static const struct iface_entry coreappview_table[] =
{
    IFACE_ENTRY(struct coreappview, ICoreApplicationView),
    IFACE_ENTRY(struct coreappview, ICoreApplicationView2),
    IFACE_ENTRY(struct coreappview, ICoreApplicationView3),
    IFACE_ENTRY(struct coreappview, ICoreApplicationView5),
    IFACE_ENTRY(struct coreappview, ICoreApplicationView6),
};

DEFINE_PRIMARY_IINSPECTABLE(coreappview, ICoreApplicationView, struct coreappview, coreappview_table,
                            L"Windows.ApplicationModel.Core.CoreApplicationView", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE coreappview_get_CoreWindow(ICoreApplicationView *iface, ICoreWindow **value)
{
    struct coreappview *view = impl_from_ICoreApplicationView(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!view->window)
    {
        FIXME("no CoreWindow yet (CoreApplication.Run not called), returning NULL\n");
        return S_OK;
    }
    *value = corewindow_iface(view->window);
    ICoreWindow_AddRef(*value);
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(coreappview, ICoreApplicationView, struct coreappview, Activated, ITypedEventHandler_CoreApplicationView_IActivatedEventArgs, ev_activated)

static HRESULT STDMETHODCALLTYPE coreappview_get_IsMain(ICoreApplicationView *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE coreappview_get_IsHosted(ICoreApplicationView *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const ICoreApplicationViewVtbl coreappview_vtbl =
{
    coreappview_QueryInterface,
    coreappview_AddRef,
    coreappview_Release,
    coreappview_GetIids,
    coreappview_GetRuntimeClassName,
    coreappview_GetTrustLevel,
    coreappview_get_CoreWindow,
    coreappview_add_Activated,
    coreappview_remove_Activated,
    coreappview_get_IsMain,
    coreappview_get_IsHosted,
};

DEFINE_IINSPECTABLE(coreappview2, ICoreApplicationView2, struct coreappview, ICoreApplicationView_iface)

static HRESULT STDMETHODCALLTYPE coreappview2_get_Dispatcher(ICoreApplicationView2 *iface, ICoreDispatcher **value)
{
    struct coreappview *view = impl_from_ICoreApplicationView2(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!view->window)
    {
        FIXME("no CoreWindow yet (CoreApplication.Run not called), returning NULL\n");
        return S_OK;
    }
    *value = dispatcher_iface(corewindow_dispatcher(view->window));
    ICoreDispatcher_AddRef(*value);
    return S_OK;
}

static const ICoreApplicationView2Vtbl coreappview2_vtbl =
{
    coreappview2_QueryInterface,
    coreappview2_AddRef,
    coreappview2_Release,
    coreappview2_GetIids,
    coreappview2_GetRuntimeClassName,
    coreappview2_GetTrustLevel,
    coreappview2_get_Dispatcher,
};

DEFINE_IINSPECTABLE(coreappview3, ICoreApplicationView3, struct coreappview, ICoreApplicationView_iface)

static HRESULT STDMETHODCALLTYPE coreappview3_get_IsComponent(ICoreApplicationView3 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE coreappview3_get_TitleBar(ICoreApplicationView3 *iface, ICoreApplicationViewTitleBar **value)
{
    FIXME("CoreApplicationViewTitleBar is not implemented, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

DEFINE_EVENT_ADD_REMOVE(coreappview3, ICoreApplicationView3, struct coreappview, HostedViewClosing, ITypedEventHandler_CoreApplicationView_HostedViewClosingEventArgs, ev_hosted_view_closing)

static const ICoreApplicationView3Vtbl coreappview3_vtbl =
{
    coreappview3_QueryInterface,
    coreappview3_AddRef,
    coreappview3_Release,
    coreappview3_GetIids,
    coreappview3_GetRuntimeClassName,
    coreappview3_GetTrustLevel,
    coreappview3_get_IsComponent,
    coreappview3_get_TitleBar,
    coreappview3_add_HostedViewClosing,
    coreappview3_remove_HostedViewClosing,
};

DEFINE_IINSPECTABLE(coreappview5, ICoreApplicationView5, struct coreappview, ICoreApplicationView_iface)

static HRESULT STDMETHODCALLTYPE coreappview5_get_Properties(ICoreApplicationView5 *iface, IPropertySet **value)
{
    struct coreappview *view = impl_from_ICoreApplicationView5(iface);
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    if (!view->properties) hr = propertyset_create(&view->properties);
    *value = view->properties;
    if (*value) IPropertySet_AddRef(*value);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static const ICoreApplicationView5Vtbl coreappview5_vtbl =
{
    coreappview5_QueryInterface,
    coreappview5_AddRef,
    coreappview5_Release,
    coreappview5_GetIids,
    coreappview5_GetRuntimeClassName,
    coreappview5_GetTrustLevel,
    coreappview5_get_Properties,
};

DEFINE_IINSPECTABLE(coreappview6, ICoreApplicationView6, struct coreappview, ICoreApplicationView_iface)

static HRESULT STDMETHODCALLTYPE coreappview6_get_DispatcherQueue(ICoreApplicationView6 *iface, IDispatcherQueue **value)
{
    FIXME("Windows.System.DispatcherQueue is not implemented, returning NULL\n");
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static const ICoreApplicationView6Vtbl coreappview6_vtbl =
{
    coreappview6_QueryInterface,
    coreappview6_AddRef,
    coreappview6_Release,
    coreappview6_GetIids,
    coreappview6_GetRuntimeClassName,
    coreappview6_GetTrustLevel,
    coreappview6_get_DispatcherQueue,
};

static struct coreappview main_view =
{
    {&coreappview_vtbl},
    {&coreappview2_vtbl},
    {&coreappview3_vtbl},
    {&coreappview5_vtbl},
    {&coreappview6_vtbl},
    1,
};

/* ------------------------------------------------------------------------
 * ProtocolActivatedEventArgs: the app opened with an address (an accepted invite, say:
 * ms-xbl-<title>://inviteHandleAccept/?invitedXuid=..&handle=..&senderXuid=..), raised as a
 * second CoreApplicationView.Activated, on the UI thread, as Windows does.
 * IProtocolActivatedEventArgs {6095f4dd-b7c0-46ab-81fe-d90f36d00d24} (windows-rs Activation).
 * ------------------------------------------------------------------------ */
HRESULT sys_uri_create(const WCHAR *uri, IUriRuntimeClass **out);   /* system_uri.c */

static const IID IID_IProtocolActivatedEventArgs = { 0x6095f4dd, 0xb7c0, 0x46ab, { 0x81,0xfe, 0xd9,0x0f,0x36,0xd0,0x0d,0x24 } };
typedef struct IProtocolActivatedEventArgs IProtocolActivatedEventArgs;
typedef struct IProtocolActivatedEventArgsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IProtocolActivatedEventArgs *This, REFIID riid, void **out);
    ULONG (STDMETHODCALLTYPE *AddRef)(IProtocolActivatedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(IProtocolActivatedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IProtocolActivatedEventArgs *This, ULONG *count, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IProtocolActivatedEventArgs *This, HSTRING *name);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IProtocolActivatedEventArgs *This, TrustLevel *level);
    HRESULT (STDMETHODCALLTYPE *get_Uri)(IProtocolActivatedEventArgs *This, IUriRuntimeClass **value);
    END_INTERFACE
} IProtocolActivatedEventArgsVtbl;
struct IProtocolActivatedEventArgs { CONST_VTBL IProtocolActivatedEventArgsVtbl *lpVtbl; };

struct protoargs
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    IProtocolActivatedEventArgs IProtocolActivatedEventArgs_iface;
    LONG ref;
    IUriRuntimeClass *uri;
};

static const struct iface_entry protoargs_table[] =
{
    IFACE_ENTRY(struct protoargs, IActivatedEventArgs),
    IFACE_ENTRY(struct protoargs, IProtocolActivatedEventArgs),
};

static void protoargs_destroy(struct protoargs *args)
{
    if (args->uri) IUriRuntimeClass_Release(args->uri);
    free(args);
}

DEFINE_PRIMARY_IINSPECTABLE(protoargs2, IProtocolActivatedEventArgs, struct protoargs, protoargs_table,
                            L"Windows.ApplicationModel.Activation.ProtocolActivatedEventArgs", protoargs_destroy)
DEFINE_IINSPECTABLE_(protoargs, IActivatedEventArgs, struct protoargs, protoargs_from_IActivatedEventArgs,
                     IActivatedEventArgs_iface, &impl->IProtocolActivatedEventArgs_iface)

static HRESULT STDMETHODCALLTYPE protoargs_get_Kind(IActivatedEventArgs *iface, ActivationKind *value)
{
    if (!value) return E_POINTER;
    *value = ActivationKind_Protocol;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE protoargs_get_PreviousExecutionState(IActivatedEventArgs *iface, ApplicationExecutionState *value)
{
    if (!value) return E_POINTER;
    *value = ApplicationExecutionState_Running;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE protoargs_get_SplashScreen(IActivatedEventArgs *iface, ISplashScreen **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static const IActivatedEventArgsVtbl protoargs_vtbl =
{
    protoargs_QueryInterface, protoargs_AddRef, protoargs_Release,
    protoargs_GetIids, protoargs_GetRuntimeClassName, protoargs_GetTrustLevel,
    protoargs_get_Kind, protoargs_get_PreviousExecutionState, protoargs_get_SplashScreen,
};

static HRESULT STDMETHODCALLTYPE protoargs2_get_Uri(IProtocolActivatedEventArgs *iface, IUriRuntimeClass **value)
{
    struct protoargs *args = impl_from_IProtocolActivatedEventArgs(iface);   /* (primary) */
    if (!value) return E_POINTER;
    *value = args->uri;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}

static const IProtocolActivatedEventArgsVtbl protoargs2_vtbl =
{
    protoargs2_QueryInterface, protoargs2_AddRef, protoargs2_Release,
    protoargs2_GetIids, protoargs2_GetRuntimeClassName, protoargs2_GetTrustLevel,
    protoargs2_get_Uri,
};

/* the dispatched handler that raises it (IDispatchedHandler: IUnknown + Invoke) */
struct protoraise
{
    IDispatchedHandler IDispatchedHandler_iface;
    LONG ref;
    IActivatedEventArgs *args;
};

static HRESULT STDMETHODCALLTYPE protoraise_QueryInterface(IDispatchedHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDispatchedHandler) || IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = iface;
        IDispatchedHandler_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE protoraise_AddRef(IDispatchedHandler *iface)
{
    return InterlockedIncrement(&CONTAINING_RECORD(iface, struct protoraise, IDispatchedHandler_iface)->ref);
}

static ULONG STDMETHODCALLTYPE protoraise_Release(IDispatchedHandler *iface)
{
    struct protoraise *raise = CONTAINING_RECORD(iface, struct protoraise, IDispatchedHandler_iface);
    ULONG ref = InterlockedDecrement(&raise->ref);
    if (!ref)
    {
        IActivatedEventArgs_Release(raise->args);
        free(raise);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE protoraise_Invoke(IDispatchedHandler *iface)
{
    struct protoraise *raise = CONTAINING_RECORD(iface, struct protoraise, IDispatchedHandler_iface);
    RAISE_EVENT(&main_view.ev_activated, ITypedEventHandler_CoreApplicationView_IActivatedEventArgs,
                &main_view.ICoreApplicationView_iface, raise->args);
    return S_OK;
}

static const IDispatchedHandlerVtbl protoraise_vtbl =
{
    protoraise_QueryInterface, protoraise_AddRef, protoraise_Release, protoraise_Invoke,
};

HRESULT uwpshim_activate_protocol(const WCHAR *uri)
{
    struct corewindow *window = corewindow_main();
    struct protoargs *args;
    struct protoraise *raise;
    IAsyncAction *action = NULL;
    HRESULT hr;

    if (!window) return E_ILLEGAL_METHOD_CALL;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    args->IActivatedEventArgs_iface.lpVtbl = &protoargs_vtbl;
    args->IProtocolActivatedEventArgs_iface.lpVtbl = &protoargs2_vtbl;
    args->ref = 1;
    if (FAILED(hr = sys_uri_create(uri, &args->uri)))
    {
        protoargs_destroy(args);
        return hr;
    }
    if (!(raise = calloc(1, sizeof(*raise))))
    {
        protoargs_destroy(args);
        return E_OUTOFMEMORY;
    }
    raise->IDispatchedHandler_iface.lpVtbl = &protoraise_vtbl;
    raise->ref = 1;
    raise->args = &args->IActivatedEventArgs_iface;     /* (takes the args' reference) */
    hr = ICoreDispatcher_RunAsync(dispatcher_iface(corewindow_dispatcher(window)), CoreDispatcherPriority_Normal,
                                  &raise->IDispatchedHandler_iface, &action);
    if (action) IAsyncAction_Release(action);
    IDispatchedHandler_Release(&raise->IDispatchedHandler_iface);
    uwpshim_log("app", "opening the game with %ls (%#lx)\n", uri, (unsigned long)hr);
    return hr;
}

/* ------------------------------------------------------------------------
 * CoreApplication activation factory / statics
 * ------------------------------------------------------------------------ */
struct coreapp
{
    IActivationFactory IActivationFactory_iface;
    ICoreApplication ICoreApplication_iface;
    ICoreApplication2 ICoreApplication2_iface;
    ICoreApplication3 ICoreApplication3_iface;
    ICoreApplicationExit ICoreApplicationExit_iface;
    ICoreApplicationUseCount ICoreApplicationUseCount_iface;
    ICoreApplicationUnhandledError ICoreApplicationUnhandledError_iface;
    ICoreImmersiveApplication ICoreImmersiveApplication_iface;
    ICoreImmersiveApplication2 ICoreImmersiveApplication2_iface;
    ICoreImmersiveApplication3 ICoreImmersiveApplication3_iface;
    LONG ref;
    IPropertySet *properties;
    LONG running;
    struct event_list ev_suspending;
    struct event_list ev_resuming;
    struct event_list ev_background_activated;
    struct event_list ev_leaving_background;
    struct event_list ev_entered_background;
    struct event_list ev_exiting;
    struct event_list ev_unhandled_error_detected;
};

static const struct iface_entry coreapp_table[] =
{
    IFACE_ENTRY(struct coreapp, IActivationFactory),
    IFACE_ENTRY(struct coreapp, ICoreApplication),
    IFACE_ENTRY(struct coreapp, ICoreApplication2),
    IFACE_ENTRY(struct coreapp, ICoreApplication3),
    IFACE_ENTRY(struct coreapp, ICoreApplicationExit),
    IFACE_ENTRY(struct coreapp, ICoreApplicationUseCount),
    IFACE_ENTRY(struct coreapp, ICoreApplicationUnhandledError),
    IFACE_ENTRY(struct coreapp, ICoreImmersiveApplication),
    IFACE_ENTRY(struct coreapp, ICoreImmersiveApplication2),
    IFACE_ENTRY(struct coreapp, ICoreImmersiveApplication3),
};

DEFINE_PRIMARY_IINSPECTABLE(app_factory, IActivationFactory, struct coreapp, coreapp_table,
                            L"Windows.ApplicationModel.Core.CoreApplication", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE app_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("CoreApplication cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl app_factory_vtbl =
{
    app_factory_QueryInterface,
    app_factory_AddRef,
    app_factory_Release,
    app_factory_GetIids,
    app_factory_GetRuntimeClassName,
    app_factory_GetTrustLevel,
    app_factory_ActivateInstance,
};

static void raise_exiting(struct coreapp *app)
{
    TRACE("raising CoreApplication.Exiting\n");
    RAISE_EVENT(&app->ev_exiting, IEventHandler_IInspectable, NULL, NULL);
}

/* --- ICoreApplication --- */
DEFINE_IINSPECTABLE(coreapp, ICoreApplication, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE coreapp_get_Id(ICoreApplication *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"App", value);
}

DEFINE_EVENT_ADD_REMOVE(coreapp, ICoreApplication, struct coreapp, Suspending, IEventHandler_SuspendingEventArgs, ev_suspending)
DEFINE_EVENT_ADD_REMOVE(coreapp, ICoreApplication, struct coreapp, Resuming, IEventHandler_IInspectable, ev_resuming)

static HRESULT STDMETHODCALLTYPE coreapp_get_Properties(ICoreApplication *iface, IPropertySet **value)
{
    struct coreapp *app = impl_from_ICoreApplication(iface);
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    if (!app->properties) hr = propertyset_create(&app->properties);
    *value = app->properties;
    if (*value) IPropertySet_AddRef(*value);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE coreapp_GetCurrentView(ICoreApplication *iface, ICoreApplicationView **value)
{
    TRACE("value %p\n", value);
    if (!value) return E_POINTER;
    *value = &main_view.ICoreApplicationView_iface;
    ICoreApplicationView_AddRef(*value);
    return S_OK;
}

/* The UWP application-model protocol. */
static HRESULT STDMETHODCALLTYPE coreapp_Run(ICoreApplication *iface, IFrameworkViewSource *view_source)
{
    struct coreapp *app = impl_from_ICoreApplication(iface);
    IFrameworkView *view = NULL;
    IActivatedEventArgs *launch_args = NULL;
    struct corewindow *window = NULL;
    HSTRING entry_point = NULL;
    HRESULT hr;

    TRACE("view_source %p, thread %#lx\n", view_source, (unsigned long)GetCurrentThreadId());
    if (!view_source) return E_INVALIDARG;
    if (InterlockedCompareExchange(&app->running, 1, 0))
    {
        WARN("CoreApplication.Run called while already running\n");
        return E_ILLEGAL_METHOD_CALL;
    }

    /* 1. viewSource->CreateView(&view) */
    TRACE("step 1: IFrameworkViewSource::CreateView\n");
    if (FAILED(hr = IFrameworkViewSource_CreateView(view_source, &view)) || !view)
    {
        ERR("IFrameworkViewSource::CreateView failed, hr %#lx\n", (unsigned long)hr);
        if (SUCCEEDED(hr)) hr = E_FAIL;
        goto done;
    }

    /* The CoreWindow is created up front so CoreApplicationView.CoreWindow /
     * Dispatcher already work inside Initialize. */
    TRACE("step 2: creating the CoreWindow on the UI thread\n");
    if (FAILED(hr = corewindow_create(&window)))
    {
        ERR("failed to create the CoreWindow, hr %#lx\n", (unsigned long)hr);
        goto done;
    }
    main_view.window = window;

    /* 2. view->Initialize(coreApplicationView) */
    TRACE("step 3: IFrameworkView::Initialize\n");
    if (FAILED(hr = IFrameworkView_Initialize(view, &main_view.ICoreApplicationView_iface)))
    {
        ERR("IFrameworkView::Initialize failed, hr %#lx\n", (unsigned long)hr);
        goto done;
    }

    /* 3. view->SetWindow(coreWindow) */
    TRACE("step 4: IFrameworkView::SetWindow\n");
    if (FAILED(hr = IFrameworkView_SetWindow(view, corewindow_iface(window))))
    {
        ERR("IFrameworkView::SetWindow failed, hr %#lx\n", (unsigned long)hr);
        goto done;
    }

    /* 4. view->Load(entryPoint) */
    TRACE("step 5: IFrameworkView::Load\n");
    hstring_from_wide(L"", &entry_point);
    if (FAILED(hr = IFrameworkView_Load(view, entry_point)))
    {
        ERR("IFrameworkView::Load failed, hr %#lx\n", (unsigned long)hr);
        goto done;
    }

    /* 5. CoreApplicationView.Activated(view, launchArgs) */
    TRACE("step 6: raising CoreApplicationView.Activated\n");
    if (FAILED(hr = launchargs_create(&launch_args))) goto done;
    RAISE_EVENT(&main_view.ev_activated, ITypedEventHandler_CoreApplicationView_IActivatedEventArgs,
                &main_view.ICoreApplicationView_iface, launch_args);
    if (!corewindow_is_activated(window))
    {
        TRACE("the app did not call CoreWindow.Activate() in its Activated handler; activating the window\n");
        corewindow_activate(window);
    }

    /* 6. view->Run() */
    TRACE("step 7: IFrameworkView::Run\n");
    hr = IFrameworkView_Run(view);
    TRACE("IFrameworkView::Run returned %#lx\n", (unsigned long)hr);

    /* 7. view->Uninitialize(), then Exiting */
    TRACE("step 8: IFrameworkView::Uninitialize\n");
    IFrameworkView_Uninitialize(view);
    raise_exiting(app);
    hr = S_OK;

done:
    if (launch_args) IActivatedEventArgs_Release(launch_args);
    if (entry_point) WindowsDeleteString(entry_point);
    if (window)
    {
        corewindow_destroy_window(window);
        corewindow_release(window);
    }
    if (view) IFrameworkView_Release(view);
    InterlockedExchange(&app->running, 0);
    TRACE("done, hr %#lx\n", (unsigned long)hr);
    return hr;
}

static HRESULT STDMETHODCALLTYPE coreapp_RunWithActivationFactories(ICoreApplication *iface, IGetActivationFactory *factory)
{
    FIXME("RunWithActivationFactories (XAML) is not supported, returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const ICoreApplicationVtbl coreapp_vtbl =
{
    coreapp_QueryInterface,
    coreapp_AddRef,
    coreapp_Release,
    coreapp_GetIids,
    coreapp_GetRuntimeClassName,
    coreapp_GetTrustLevel,
    coreapp_get_Id,
    coreapp_add_Suspending,
    coreapp_remove_Suspending,
    coreapp_add_Resuming,
    coreapp_remove_Resuming,
    coreapp_get_Properties,
    coreapp_GetCurrentView,
    coreapp_Run,
    coreapp_RunWithActivationFactories,
};

/* --- ICoreApplication2 --- */
DEFINE_IINSPECTABLE(coreapp2, ICoreApplication2, struct coreapp, IActivationFactory_iface)
DEFINE_EVENT_ADD_REMOVE(coreapp2, ICoreApplication2, struct coreapp, BackgroundActivated, IEventHandler_BackgroundActivatedEventArgs, ev_background_activated)
DEFINE_EVENT_ADD_REMOVE(coreapp2, ICoreApplication2, struct coreapp, LeavingBackground, IEventHandler_LeavingBackgroundEventArgs, ev_leaving_background)
DEFINE_EVENT_ADD_REMOVE(coreapp2, ICoreApplication2, struct coreapp, EnteredBackground, IEventHandler_EnteredBackgroundEventArgs, ev_entered_background)

static HRESULT STDMETHODCALLTYPE coreapp2_EnablePrelaunch(ICoreApplication2 *iface, boolean value)
{
    TRACE("value %d (no-op)\n", value);
    return S_OK;
}

static const ICoreApplication2Vtbl coreapp2_vtbl =
{
    coreapp2_QueryInterface,
    coreapp2_AddRef,
    coreapp2_Release,
    coreapp2_GetIids,
    coreapp2_GetRuntimeClassName,
    coreapp2_GetTrustLevel,
    coreapp2_add_BackgroundActivated,
    coreapp2_remove_BackgroundActivated,
    coreapp2_add_LeavingBackground,
    coreapp2_remove_LeavingBackground,
    coreapp2_add_EnteredBackground,
    coreapp2_remove_EnteredBackground,
    coreapp2_EnablePrelaunch,
};

/* --- ICoreApplication3 --- */
DEFINE_IINSPECTABLE(coreapp3, ICoreApplication3, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE coreapp3_RequestRestartAsync(ICoreApplication3 *iface, HSTRING launch_arguments,
                                                              __FIAsyncOperation_1_AppRestartFailureReason **operation)
{
    FIXME("app restart is not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE coreapp3_RequestRestartForUserAsync(ICoreApplication3 *iface, IUser *user, HSTRING launch_arguments,
                                                                     __FIAsyncOperation_1_AppRestartFailureReason **operation)
{
    FIXME("app restart is not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static const ICoreApplication3Vtbl coreapp3_vtbl =
{
    coreapp3_QueryInterface,
    coreapp3_AddRef,
    coreapp3_Release,
    coreapp3_GetIids,
    coreapp3_GetRuntimeClassName,
    coreapp3_GetTrustLevel,
    coreapp3_RequestRestartAsync,
    coreapp3_RequestRestartForUserAsync,
};

/* --- ICoreApplicationExit --- */
DEFINE_IINSPECTABLE(coreapp_exit, ICoreApplicationExit, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE coreapp_exit_Exit(ICoreApplicationExit *iface)
{
    struct coreapp *app = impl_from_ICoreApplicationExit(iface);
    struct corewindow *window = corewindow_main();

    TRACE("CoreApplication.Exit called from thread %#lx\n", (unsigned long)GetCurrentThreadId());
    raise_exiting(app);
    if (window)
    {
        dispatcher_request_quit(corewindow_dispatcher(window));
        corewindow_destroy_window(window);
    }
    /* Like Windows: Exit terminates the application after the Exiting handlers ran. */
    uwpshim_log("trace", "coreapp_exit_Exit: terminating the process\n");
    ExitProcess(0);
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(coreapp_exit, ICoreApplicationExit, struct coreapp, Exiting, IEventHandler_IInspectable, ev_exiting)

static const ICoreApplicationExitVtbl coreapp_exit_vtbl =
{
    coreapp_exit_QueryInterface,
    coreapp_exit_AddRef,
    coreapp_exit_Release,
    coreapp_exit_GetIids,
    coreapp_exit_GetRuntimeClassName,
    coreapp_exit_GetTrustLevel,
    coreapp_exit_Exit,
    coreapp_exit_add_Exiting,
    coreapp_exit_remove_Exiting,
};

/* --- ICoreApplicationUseCount --- */
DEFINE_IINSPECTABLE(coreapp_usecount, ICoreApplicationUseCount, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE coreapp_usecount_IncrementApplicationUseCount(ICoreApplicationUseCount *iface)
{
    TRACE("no-op\n");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE coreapp_usecount_DecrementApplicationUseCount(ICoreApplicationUseCount *iface)
{
    TRACE("no-op\n");
    return S_OK;
}

static const ICoreApplicationUseCountVtbl coreapp_usecount_vtbl =
{
    coreapp_usecount_QueryInterface,
    coreapp_usecount_AddRef,
    coreapp_usecount_Release,
    coreapp_usecount_GetIids,
    coreapp_usecount_GetRuntimeClassName,
    coreapp_usecount_GetTrustLevel,
    coreapp_usecount_IncrementApplicationUseCount,
    coreapp_usecount_DecrementApplicationUseCount,
};

/* --- ICoreApplicationUnhandledError --- */
DEFINE_IINSPECTABLE(coreapp_unhandled, ICoreApplicationUnhandledError, struct coreapp, IActivationFactory_iface)
DEFINE_EVENT_ADD_REMOVE(coreapp_unhandled, ICoreApplicationUnhandledError, struct coreapp, UnhandledErrorDetected, IEventHandler_UnhandledErrorDetectedEventArgs, ev_unhandled_error_detected)

static const ICoreApplicationUnhandledErrorVtbl coreapp_unhandled_vtbl =
{
    coreapp_unhandled_QueryInterface,
    coreapp_unhandled_AddRef,
    coreapp_unhandled_Release,
    coreapp_unhandled_GetIids,
    coreapp_unhandled_GetRuntimeClassName,
    coreapp_unhandled_GetTrustLevel,
    coreapp_unhandled_add_UnhandledErrorDetected,
    coreapp_unhandled_remove_UnhandledErrorDetected,
};

/* --- ICoreImmersiveApplication --- */
DEFINE_IINSPECTABLE(immersive, ICoreImmersiveApplication, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE immersive_get_Views(ICoreImmersiveApplication *iface, IVectorView_CoreApplicationView **value)
{
    FIXME("CoreApplication.Views is not implemented, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE immersive_CreateNewView(ICoreImmersiveApplication *iface, HSTRING runtime_type, HSTRING entry_point,
                                                         ICoreApplicationView **view)
{
    FIXME("secondary views are not supported, returning E_NOTIMPL\n");
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE immersive_get_MainView(ICoreImmersiveApplication *iface, ICoreApplicationView **value)
{
    TRACE("value %p\n", value);
    if (!value) return E_POINTER;
    *value = &main_view.ICoreApplicationView_iface;
    ICoreApplicationView_AddRef(*value);
    return S_OK;
}

static const ICoreImmersiveApplicationVtbl immersive_vtbl =
{
    immersive_QueryInterface,
    immersive_AddRef,
    immersive_Release,
    immersive_GetIids,
    immersive_GetRuntimeClassName,
    immersive_GetTrustLevel,
    immersive_get_Views,
    immersive_CreateNewView,
    immersive_get_MainView,
};

DEFINE_IINSPECTABLE(immersive2, ICoreImmersiveApplication2, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE immersive2_CreateNewViewFromMainView(ICoreImmersiveApplication2 *iface, ICoreApplicationView **view)
{
    FIXME("secondary views are not supported, returning E_NOTIMPL\n");
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static const ICoreImmersiveApplication2Vtbl immersive2_vtbl =
{
    immersive2_QueryInterface,
    immersive2_AddRef,
    immersive2_Release,
    immersive2_GetIids,
    immersive2_GetRuntimeClassName,
    immersive2_GetTrustLevel,
    immersive2_CreateNewViewFromMainView,
};

DEFINE_IINSPECTABLE(immersive3, ICoreImmersiveApplication3, struct coreapp, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE immersive3_CreateNewViewWithViewSource(ICoreImmersiveApplication3 *iface, IFrameworkViewSource *view_source,
                                                                        ICoreApplicationView **view)
{
    FIXME("secondary views are not supported, returning E_NOTIMPL\n");
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static const ICoreImmersiveApplication3Vtbl immersive3_vtbl =
{
    immersive3_QueryInterface,
    immersive3_AddRef,
    immersive3_Release,
    immersive3_GetIids,
    immersive3_GetRuntimeClassName,
    immersive3_GetTrustLevel,
    immersive3_CreateNewViewWithViewSource,
};

static struct coreapp coreapp_object =
{
    {&app_factory_vtbl},
    {&coreapp_vtbl},
    {&coreapp2_vtbl},
    {&coreapp3_vtbl},
    {&coreapp_exit_vtbl},
    {&coreapp_usecount_vtbl},
    {&coreapp_unhandled_vtbl},
    {&immersive_vtbl},
    {&immersive2_vtbl},
    {&immersive3_vtbl},
    1,
};

IActivationFactory *coreapp_factory = &coreapp_object.IActivationFactory_iface;
