/* uwpshim - Windows.UI.ViewManagement.ApplicationView and its statics.
 *
 * There is a single view (Id 1) backed by the main CoreWindow. */

#include "uwpshim_private.h"

ApplicationViewWindowingMode appview_preferred_launch_mode = ApplicationViewWindowingMode_Auto;
Size appview_preferred_launch_size;

struct appview
{
    IApplicationView IApplicationView_iface;
    IApplicationView2 IApplicationView2_iface;
    IApplicationView3 IApplicationView3_iface;
    IApplicationView4 IApplicationView4_iface;
    IApplicationView7 IApplicationView7_iface;
    IApplicationView9 IApplicationView9_iface;
    LONG ref;
    HSTRING title;
    HSTRING persisted_state_id;
    boolean screen_capture_enabled;
    boolean suppress_system_overlays;
    ApplicationViewBoundsMode bounds_mode;
    FullScreenSystemOverlayMode overlay_mode;
    struct event_list ev_consolidated;
    struct event_list ev_visible_bounds_changed;
};

static const struct iface_entry appview_table[] =
{
    IFACE_ENTRY(struct appview, IApplicationView),
    IFACE_ENTRY(struct appview, IApplicationView2),
    IFACE_ENTRY(struct appview, IApplicationView3),
    IFACE_ENTRY(struct appview, IApplicationView4),
    IFACE_ENTRY(struct appview, IApplicationView7),
    IFACE_ENTRY(struct appview, IApplicationView9),
};

DEFINE_PRIMARY_IINSPECTABLE(appview, IApplicationView, struct appview, appview_table,
                            L"Windows.UI.ViewManagement.ApplicationView", STATIC_OBJECT_DESTROY)

static struct corewindow *appview_window(void)
{
    struct corewindow *window = corewindow_for_current_thread();
    return window ? window : corewindow_main();
}

/* --- IApplicationView --- */
static HRESULT STDMETHODCALLTYPE appview_get_Orientation(IApplicationView *iface, ApplicationViewOrientation *value)
{
    struct corewindow *window = appview_window();
    Rect bounds = {0};

    if (!value) return E_POINTER;
    if (window) corewindow_get_bounds(window, &bounds);
    *value = bounds.Height > bounds.Width ? ApplicationViewOrientation_Portrait : ApplicationViewOrientation_Landscape;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_AdjacentToLeftDisplayEdge(IApplicationView *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_AdjacentToRightDisplayEdge(IApplicationView *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_IsFullScreen(IApplicationView *iface, boolean *value)
{
    struct corewindow *window = appview_window();
    if (!value) return E_POINTER;
    *value = window ? corewindow_is_fullscreen(window) : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_IsOnLockScreen(IApplicationView *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_IsScreenCaptureEnabled(IApplicationView *iface, boolean *value)
{
    struct appview *view = impl_from_IApplicationView(iface);
    if (!value) return E_POINTER;
    *value = view->screen_capture_enabled;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_put_IsScreenCaptureEnabled(IApplicationView *iface, boolean value)
{
    struct appview *view = impl_from_IApplicationView(iface);
    TRACE("value %d\n", value);
    view->screen_capture_enabled = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_put_Title(IApplicationView *iface, HSTRING value)
{
    struct appview *view = impl_from_IApplicationView(iface);
    struct corewindow *window = appview_window();
    HSTRING copy = NULL, old;
    HRESULT hr;

    TRACE("title %s\n", debugstr_hstring(value));

    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    EnterCriticalSection(&uwpshim_cs);
    old = view->title;
    view->title = copy;
    LeaveCriticalSection(&uwpshim_cs);
    WindowsDeleteString(old);

    if (window) corewindow_set_title(window, hstring_wide(copy));
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview_get_Title(IApplicationView *iface, HSTRING *value)
{
    struct appview *view = impl_from_IApplicationView(iface);
    HRESULT hr;

    if (!value) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    hr = WindowsDuplicateString(view->title, value);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE appview_get_Id(IApplicationView *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = 1;
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(appview, IApplicationView, struct appview, Consolidated, ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs, ev_consolidated)

static const IApplicationViewVtbl appview_vtbl =
{
    appview_QueryInterface,
    appview_AddRef,
    appview_Release,
    appview_GetIids,
    appview_GetRuntimeClassName,
    appview_GetTrustLevel,
    appview_get_Orientation,
    appview_get_AdjacentToLeftDisplayEdge,
    appview_get_AdjacentToRightDisplayEdge,
    appview_get_IsFullScreen,
    appview_get_IsOnLockScreen,
    appview_get_IsScreenCaptureEnabled,
    appview_put_IsScreenCaptureEnabled,
    appview_put_Title,
    appview_get_Title,
    appview_get_Id,
    appview_add_Consolidated,
    appview_remove_Consolidated,
};

/* --- IApplicationView2 --- */
DEFINE_IINSPECTABLE(appview2, IApplicationView2, struct appview, IApplicationView_iface)

static HRESULT STDMETHODCALLTYPE appview2_get_SuppressSystemOverlays(IApplicationView2 *iface, boolean *value)
{
    struct appview *view = impl_from_IApplicationView2(iface);
    if (!value) return E_POINTER;
    *value = view->suppress_system_overlays;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview2_put_SuppressSystemOverlays(IApplicationView2 *iface, boolean value)
{
    struct appview *view = impl_from_IApplicationView2(iface);
    TRACE("value %d\n", value);
    view->suppress_system_overlays = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview2_get_VisibleBounds(IApplicationView2 *iface, Rect *value)
{
    struct corewindow *window = appview_window();
    if (!value) return E_POINTER;
    memset(value, 0, sizeof(*value));
    if (window) corewindow_get_bounds(window, value);
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(appview2, IApplicationView2, struct appview, VisibleBoundsChanged, ITypedEventHandler_ApplicationView_IInspectable, ev_visible_bounds_changed)

static HRESULT STDMETHODCALLTYPE appview2_SetDesiredBoundsMode(IApplicationView2 *iface, ApplicationViewBoundsMode mode, boolean *success)
{
    struct appview *view = impl_from_IApplicationView2(iface);
    TRACE("mode %d\n", mode);
    if (!success) return E_POINTER;
    view->bounds_mode = mode;
    *success = TRUE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview2_get_DesiredBoundsMode(IApplicationView2 *iface, ApplicationViewBoundsMode *value)
{
    struct appview *view = impl_from_IApplicationView2(iface);
    if (!value) return E_POINTER;
    *value = view->bounds_mode;
    return S_OK;
}

static const IApplicationView2Vtbl appview2_vtbl =
{
    appview2_QueryInterface,
    appview2_AddRef,
    appview2_Release,
    appview2_GetIids,
    appview2_GetRuntimeClassName,
    appview2_GetTrustLevel,
    appview2_get_SuppressSystemOverlays,
    appview2_put_SuppressSystemOverlays,
    appview2_get_VisibleBounds,
    appview2_add_VisibleBoundsChanged,
    appview2_remove_VisibleBoundsChanged,
    appview2_SetDesiredBoundsMode,
    appview2_get_DesiredBoundsMode,
};

/* --- IApplicationView3 --- */
DEFINE_IINSPECTABLE(appview3, IApplicationView3, struct appview, IApplicationView_iface)

static HRESULT STDMETHODCALLTYPE appview3_get_TitleBar(IApplicationView3 *iface, IApplicationViewTitleBar **value)
{
    FIXME("title bar customization is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE appview3_get_FullScreenSystemOverlayMode(IApplicationView3 *iface, FullScreenSystemOverlayMode *value)
{
    struct appview *view = impl_from_IApplicationView3(iface);
    if (!value) return E_POINTER;
    *value = view->overlay_mode;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_put_FullScreenSystemOverlayMode(IApplicationView3 *iface, FullScreenSystemOverlayMode value)
{
    struct appview *view = impl_from_IApplicationView3(iface);
    TRACE("value %d\n", value);
    view->overlay_mode = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_get_IsFullScreenMode(IApplicationView3 *iface, boolean *value)
{
    struct corewindow *window = appview_window();
    if (!value) return E_POINTER;
    *value = window ? corewindow_is_fullscreen(window) : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_TryEnterFullScreenMode(IApplicationView3 *iface, boolean *success)
{
    struct corewindow *window = appview_window();
    TRACE("window %p\n", window);
    if (!success) return E_POINTER;
    *success = window ? corewindow_set_fullscreen(window, TRUE) : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_ExitFullScreenMode(IApplicationView3 *iface)
{
    struct corewindow *window = appview_window();
    TRACE("window %p\n", window);
    if (window) corewindow_set_fullscreen(window, FALSE);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_ShowStandardSystemOverlays(IApplicationView3 *iface)
{
    TRACE("no-op\n");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_TryResizeView(IApplicationView3 *iface, Size value, boolean *success)
{
    struct corewindow *window = appview_window();
    TRACE("size %gx%g\n", value.Width, value.Height);
    if (!success) return E_POINTER;
    *success = window ? corewindow_resize_client(window, (int)value.Width, (int)value.Height) : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview3_SetPreferredMinSize(IApplicationView3 *iface, Size size)
{
    struct corewindow *window = appview_window();
    TRACE("size %gx%g\n", size.Width, size.Height);
    if (window) corewindow_set_min_size(window, (int)size.Width, (int)size.Height);
    return S_OK;
}

static const IApplicationView3Vtbl appview3_vtbl =
{
    appview3_QueryInterface,
    appview3_AddRef,
    appview3_Release,
    appview3_GetIids,
    appview3_GetRuntimeClassName,
    appview3_GetTrustLevel,
    appview3_get_TitleBar,
    appview3_get_FullScreenSystemOverlayMode,
    appview3_put_FullScreenSystemOverlayMode,
    appview3_get_IsFullScreenMode,
    appview3_TryEnterFullScreenMode,
    appview3_ExitFullScreenMode,
    appview3_ShowStandardSystemOverlays,
    appview3_TryResizeView,
    appview3_SetPreferredMinSize,
};

/* --- IApplicationView4 --- */
DEFINE_IINSPECTABLE(appview4, IApplicationView4, struct appview, IApplicationView_iface)

static HRESULT STDMETHODCALLTYPE appview4_get_ViewMode(IApplicationView4 *iface, ApplicationViewMode *value)
{
    if (!value) return E_POINTER;
    *value = ApplicationViewMode_Default;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview4_IsViewModeSupported(IApplicationView4 *iface, ApplicationViewMode mode, boolean *is_mode_supported)
{
    if (!is_mode_supported) return E_POINTER;
    *is_mode_supported = mode == ApplicationViewMode_Default;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview4_TryEnterViewModeAsync(IApplicationView4 *iface, ApplicationViewMode mode, IAsyncOperation_boolean **operation)
{
    FIXME("view modes are not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE appview4_TryEnterViewModeWithPreferencesAsync(IApplicationView4 *iface, ApplicationViewMode mode,
                                                                               IViewModePreferences *preferences, IAsyncOperation_boolean **operation)
{
    FIXME("view modes are not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE appview4_TryConsolidateAsync(IApplicationView4 *iface, IAsyncOperation_boolean **operation)
{
    FIXME("view consolidation is not supported, returning E_NOTIMPL\n");
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static const IApplicationView4Vtbl appview4_vtbl =
{
    appview4_QueryInterface,
    appview4_AddRef,
    appview4_Release,
    appview4_GetIids,
    appview4_GetRuntimeClassName,
    appview4_GetTrustLevel,
    appview4_get_ViewMode,
    appview4_IsViewModeSupported,
    appview4_TryEnterViewModeAsync,
    appview4_TryEnterViewModeWithPreferencesAsync,
    appview4_TryConsolidateAsync,
};

/* --- IApplicationView7 --- */
DEFINE_IINSPECTABLE(appview7, IApplicationView7, struct appview, IApplicationView_iface)

static HRESULT STDMETHODCALLTYPE appview7_get_PersistedStateId(IApplicationView7 *iface, HSTRING *value)
{
    struct appview *view = impl_from_IApplicationView7(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    hr = WindowsDuplicateString(view->persisted_state_id, value);
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE appview7_put_PersistedStateId(IApplicationView7 *iface, HSTRING value)
{
    struct appview *view = impl_from_IApplicationView7(iface);
    HSTRING copy = NULL, old;
    HRESULT hr;

    TRACE("value %s\n", debugstr_hstring(value));
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    EnterCriticalSection(&uwpshim_cs);
    old = view->persisted_state_id;
    view->persisted_state_id = copy;
    LeaveCriticalSection(&uwpshim_cs);
    WindowsDeleteString(old);
    return S_OK;
}

static const IApplicationView7Vtbl appview7_vtbl =
{
    appview7_QueryInterface,
    appview7_AddRef,
    appview7_Release,
    appview7_GetIids,
    appview7_GetRuntimeClassName,
    appview7_GetTrustLevel,
    appview7_get_PersistedStateId,
    appview7_put_PersistedStateId,
};

/* --- IApplicationView9 --- */
DEFINE_IINSPECTABLE(appview9, IApplicationView9, struct appview, IApplicationView_iface)

static HRESULT STDMETHODCALLTYPE appview9_get_WindowingEnvironment(IApplicationView9 *iface, IWindowingEnvironment **value)
{
    FIXME("WindowingEnvironment is not supported, returning NULL\n");
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE appview9_GetDisplayRegions(IApplicationView9 *iface, IVectorView_DisplayRegion **result)
{
    FIXME("display regions are not supported, returning E_NOTIMPL\n");
    if (result) *result = NULL;
    return E_NOTIMPL;
}

static const IApplicationView9Vtbl appview9_vtbl =
{
    appview9_QueryInterface,
    appview9_AddRef,
    appview9_Release,
    appview9_GetIids,
    appview9_GetRuntimeClassName,
    appview9_GetTrustLevel,
    appview9_get_WindowingEnvironment,
    appview9_GetDisplayRegions,
};

static struct appview appview_object =
{
    {&appview_vtbl},
    {&appview2_vtbl},
    {&appview3_vtbl},
    {&appview4_vtbl},
    {&appview7_vtbl},
    {&appview9_vtbl},
    1,
    NULL,
    NULL,
    TRUE,
    FALSE,
    ApplicationViewBoundsMode_UseVisible,
    FullScreenSystemOverlayMode_Standard,
};

const WCHAR *appview_get_title(void)
{
    return appview_object.title ? WindowsGetStringRawBuffer(appview_object.title, NULL) : NULL;
}

/* ------------------------------------------------------------------------
 * Activation factory: IActivationFactory + IApplicationViewStatics 1-4,
 * IApplicationViewInteropStatics, IApplicationViewFullscreenStatics
 * ------------------------------------------------------------------------ */
struct appview_factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewStatics IApplicationViewStatics_iface;
    IApplicationViewStatics2 IApplicationViewStatics2_iface;
    IApplicationViewStatics3 IApplicationViewStatics3_iface;
    IApplicationViewStatics4 IApplicationViewStatics4_iface;
    IApplicationViewInteropStatics IApplicationViewInteropStatics_iface;
    IApplicationViewFullscreenStatics IApplicationViewFullscreenStatics_iface;
    LONG ref;
    boolean terminate_on_final_view_close;
};

static const struct iface_entry appview_factory_table[] =
{
    IFACE_ENTRY(struct appview_factory, IActivationFactory),
    IFACE_ENTRY(struct appview_factory, IApplicationViewStatics),
    IFACE_ENTRY(struct appview_factory, IApplicationViewStatics2),
    IFACE_ENTRY(struct appview_factory, IApplicationViewStatics3),
    IFACE_ENTRY(struct appview_factory, IApplicationViewStatics4),
    IFACE_ENTRY(struct appview_factory, IApplicationViewInteropStatics),
    IFACE_ENTRY(struct appview_factory, IApplicationViewFullscreenStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(av_factory, IActivationFactory, struct appview_factory, appview_factory_table,
                            L"Windows.UI.ViewManagement.ApplicationView", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE av_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("ApplicationView cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl av_factory_vtbl =
{
    av_factory_QueryInterface,
    av_factory_AddRef,
    av_factory_Release,
    av_factory_GetIids,
    av_factory_GetRuntimeClassName,
    av_factory_GetTrustLevel,
    av_factory_ActivateInstance,
};

/* --- IApplicationViewStatics --- */
DEFINE_IINSPECTABLE(av_statics, IApplicationViewStatics, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_statics_get_Value(IApplicationViewStatics *iface, ApplicationViewState *value)
{
    if (!value) return E_POINTER;
    *value = ApplicationViewState_FullScreenLandscape;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics_TryUnsnap(IApplicationViewStatics *iface, boolean *success)
{
    if (!success) return E_POINTER;
    *success = TRUE;
    return S_OK;
}

static const IApplicationViewStaticsVtbl av_statics_vtbl =
{
    av_statics_QueryInterface,
    av_statics_AddRef,
    av_statics_Release,
    av_statics_GetIids,
    av_statics_GetRuntimeClassName,
    av_statics_GetTrustLevel,
    av_statics_get_Value,
    av_statics_TryUnsnap,
};

/* --- IApplicationViewStatics2 --- */
DEFINE_IINSPECTABLE(av_statics2, IApplicationViewStatics2, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_statics2_GetForCurrentView(IApplicationViewStatics2 *iface, IApplicationView **current)
{
    TRACE("current %p\n", current);
    if (!current) return E_POINTER;
    *current = &appview_object.IApplicationView_iface;
    IApplicationView_AddRef(*current);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics2_get_TerminateAppOnFinalViewClose(IApplicationViewStatics2 *iface, boolean *value)
{
    struct appview_factory *factory = impl_from_IApplicationViewStatics2(iface);
    if (!value) return E_POINTER;
    *value = factory->terminate_on_final_view_close;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics2_put_TerminateAppOnFinalViewClose(IApplicationViewStatics2 *iface, boolean value)
{
    struct appview_factory *factory = impl_from_IApplicationViewStatics2(iface);
    TRACE("value %d\n", value);
    factory->terminate_on_final_view_close = value;
    return S_OK;
}

static const IApplicationViewStatics2Vtbl av_statics2_vtbl =
{
    av_statics2_QueryInterface,
    av_statics2_AddRef,
    av_statics2_Release,
    av_statics2_GetIids,
    av_statics2_GetRuntimeClassName,
    av_statics2_GetTrustLevel,
    av_statics2_GetForCurrentView,
    av_statics2_get_TerminateAppOnFinalViewClose,
    av_statics2_put_TerminateAppOnFinalViewClose,
};

/* --- IApplicationViewStatics3 --- */
DEFINE_IINSPECTABLE(av_statics3, IApplicationViewStatics3, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_statics3_get_PreferredLaunchWindowingMode(IApplicationViewStatics3 *iface, ApplicationViewWindowingMode *value)
{
    if (!value) return E_POINTER;
    *value = appview_preferred_launch_mode;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics3_put_PreferredLaunchWindowingMode(IApplicationViewStatics3 *iface, ApplicationViewWindowingMode value)
{
    TRACE("value %d\n", value);
    appview_preferred_launch_mode = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics3_get_PreferredLaunchViewSize(IApplicationViewStatics3 *iface, Size *value)
{
    if (!value) return E_POINTER;
    *value = appview_preferred_launch_size;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics3_put_PreferredLaunchViewSize(IApplicationViewStatics3 *iface, Size value)
{
    TRACE("value %gx%g\n", value.Width, value.Height);
    appview_preferred_launch_size = value;
    return S_OK;
}

static const IApplicationViewStatics3Vtbl av_statics3_vtbl =
{
    av_statics3_QueryInterface,
    av_statics3_AddRef,
    av_statics3_Release,
    av_statics3_GetIids,
    av_statics3_GetRuntimeClassName,
    av_statics3_GetTrustLevel,
    av_statics3_get_PreferredLaunchWindowingMode,
    av_statics3_put_PreferredLaunchWindowingMode,
    av_statics3_get_PreferredLaunchViewSize,
    av_statics3_put_PreferredLaunchViewSize,
};

/* --- IApplicationViewStatics4 --- */
DEFINE_IINSPECTABLE(av_statics4, IApplicationViewStatics4, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_statics4_ClearAllPersistedState(IApplicationViewStatics4 *iface)
{
    TRACE("no-op\n");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE av_statics4_ClearPersistedState(IApplicationViewStatics4 *iface, HSTRING key)
{
    TRACE("key %s, no-op\n", debugstr_hstring(key));
    return S_OK;
}

static const IApplicationViewStatics4Vtbl av_statics4_vtbl =
{
    av_statics4_QueryInterface,
    av_statics4_AddRef,
    av_statics4_Release,
    av_statics4_GetIids,
    av_statics4_GetRuntimeClassName,
    av_statics4_GetTrustLevel,
    av_statics4_ClearAllPersistedState,
    av_statics4_ClearPersistedState,
};

/* --- IApplicationViewInteropStatics --- */
DEFINE_IINSPECTABLE(av_interop, IApplicationViewInteropStatics, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_interop_GetApplicationViewIdForWindow(IApplicationViewInteropStatics *iface, ICoreWindow *window, INT32 *id)
{
    TRACE("window %p\n", window);
    if (!id) return E_POINTER;
    *id = 1;
    return S_OK;
}

static const IApplicationViewInteropStaticsVtbl av_interop_vtbl =
{
    av_interop_QueryInterface,
    av_interop_AddRef,
    av_interop_Release,
    av_interop_GetIids,
    av_interop_GetRuntimeClassName,
    av_interop_GetTrustLevel,
    av_interop_GetApplicationViewIdForWindow,
};

/* --- IApplicationViewFullscreenStatics --- */
DEFINE_IINSPECTABLE(av_fullscreen, IApplicationViewFullscreenStatics, struct appview_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE av_fullscreen_TryUnsnapToFullscreen(IApplicationViewFullscreenStatics *iface, boolean *success)
{
    if (!success) return E_POINTER;
    *success = TRUE;
    return S_OK;
}

static const IApplicationViewFullscreenStaticsVtbl av_fullscreen_vtbl =
{
    av_fullscreen_QueryInterface,
    av_fullscreen_AddRef,
    av_fullscreen_Release,
    av_fullscreen_GetIids,
    av_fullscreen_GetRuntimeClassName,
    av_fullscreen_GetTrustLevel,
    av_fullscreen_TryUnsnapToFullscreen,
};

static struct appview_factory appview_factory_object =
{
    {&av_factory_vtbl},
    {&av_statics_vtbl},
    {&av_statics2_vtbl},
    {&av_statics3_vtbl},
    {&av_statics4_vtbl},
    {&av_interop_vtbl},
    {&av_fullscreen_vtbl},
    1,
    TRUE,
};

IActivationFactory *appview_factory = &appview_factory_object.IActivationFactory_iface;
