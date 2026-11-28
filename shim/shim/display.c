/* uwpshim - Windows.Graphics.Display.DisplayInformation (96 DPI, 100% scale, landscape). */

#include "uwpshim_private.h"

struct displayinfo
{
    IDisplayInformation IDisplayInformation_iface;
    IDisplayInformation2 IDisplayInformation2_iface;
    IDisplayInformation3 IDisplayInformation3_iface;
    IDisplayInformation4 IDisplayInformation4_iface;
    IDisplayInformation5 IDisplayInformation5_iface;
    LONG ref;
    struct event_list ev_orientation_changed;
    struct event_list ev_dpi_changed;
    struct event_list ev_stereo_enabled_changed;
    struct event_list ev_color_profile_changed;
    struct event_list ev_advanced_color_info_changed;
};

static const struct iface_entry displayinfo_table[] =
{
    IFACE_ENTRY(struct displayinfo, IDisplayInformation),
    IFACE_ENTRY(struct displayinfo, IDisplayInformation2),
    IFACE_ENTRY(struct displayinfo, IDisplayInformation3),
    IFACE_ENTRY(struct displayinfo, IDisplayInformation4),
    IFACE_ENTRY(struct displayinfo, IDisplayInformation5),
};

DEFINE_PRIMARY_IINSPECTABLE(displayinfo, IDisplayInformation, struct displayinfo, displayinfo_table,
                            L"Windows.Graphics.Display.DisplayInformation", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE displayinfo_get_CurrentOrientation(IDisplayInformation *iface, DisplayOrientations *value)
{
    if (!value) return E_POINTER;
    *value = DisplayOrientations_Landscape;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE displayinfo_get_NativeOrientation(IDisplayInformation *iface, DisplayOrientations *value)
{
    if (!value) return E_POINTER;
    *value = DisplayOrientations_Landscape;
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(displayinfo, IDisplayInformation, struct displayinfo, OrientationChanged, ITypedEventHandler_DisplayInformation_IInspectable, ev_orientation_changed)

static HRESULT STDMETHODCALLTYPE displayinfo_get_ResolutionScale(IDisplayInformation *iface, ResolutionScale *value)
{
    if (!value) return E_POINTER;
    *value = ResolutionScale_Scale100Percent;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE displayinfo_get_LogicalDpi(IDisplayInformation *iface, FLOAT *value)
{
    if (!value) return E_POINTER;
    *value = 96.0f;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE displayinfo_get_RawDpiX(IDisplayInformation *iface, FLOAT *value)
{
    if (!value) return E_POINTER;
    *value = 96.0f;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE displayinfo_get_RawDpiY(IDisplayInformation *iface, FLOAT *value)
{
    if (!value) return E_POINTER;
    *value = 96.0f;
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(displayinfo, IDisplayInformation, struct displayinfo, DpiChanged, ITypedEventHandler_DisplayInformation_IInspectable, ev_dpi_changed)

static HRESULT STDMETHODCALLTYPE displayinfo_get_StereoEnabled(IDisplayInformation *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(displayinfo, IDisplayInformation, struct displayinfo, StereoEnabledChanged, ITypedEventHandler_DisplayInformation_IInspectable, ev_stereo_enabled_changed)

static HRESULT STDMETHODCALLTYPE displayinfo_GetColorProfileAsync(IDisplayInformation *iface,
                                                                  __FIAsyncOperation_1_Windows__CStorage__CStreams__CIRandomAccessStream **async_info)
{
    FIXME("color profiles are not supported, returning E_NOTIMPL\n");
    if (async_info) *async_info = NULL;
    return E_NOTIMPL;
}

DEFINE_EVENT_ADD_REMOVE(displayinfo, IDisplayInformation, struct displayinfo, ColorProfileChanged, ITypedEventHandler_DisplayInformation_IInspectable, ev_color_profile_changed)

static const IDisplayInformationVtbl displayinfo_vtbl =
{
    displayinfo_QueryInterface,
    displayinfo_AddRef,
    displayinfo_Release,
    displayinfo_GetIids,
    displayinfo_GetRuntimeClassName,
    displayinfo_GetTrustLevel,
    displayinfo_get_CurrentOrientation,
    displayinfo_get_NativeOrientation,
    displayinfo_add_OrientationChanged,
    displayinfo_remove_OrientationChanged,
    displayinfo_get_ResolutionScale,
    displayinfo_get_LogicalDpi,
    displayinfo_get_RawDpiX,
    displayinfo_get_RawDpiY,
    displayinfo_add_DpiChanged,
    displayinfo_remove_DpiChanged,
    displayinfo_get_StereoEnabled,
    displayinfo_add_StereoEnabledChanged,
    displayinfo_remove_StereoEnabledChanged,
    displayinfo_GetColorProfileAsync,
    displayinfo_add_ColorProfileChanged,
    displayinfo_remove_ColorProfileChanged,
};

/* --- IDisplayInformation2 --- */
DEFINE_IINSPECTABLE(displayinfo2, IDisplayInformation2, struct displayinfo, IDisplayInformation_iface)

static HRESULT STDMETHODCALLTYPE displayinfo2_get_RawPixelsPerViewPixel(IDisplayInformation2 *iface, DOUBLE *value)
{
    if (!value) return E_POINTER;
    *value = 1.0;
    return S_OK;
}

static const IDisplayInformation2Vtbl displayinfo2_vtbl =
{
    displayinfo2_QueryInterface,
    displayinfo2_AddRef,
    displayinfo2_Release,
    displayinfo2_GetIids,
    displayinfo2_GetRuntimeClassName,
    displayinfo2_GetTrustLevel,
    displayinfo2_get_RawPixelsPerViewPixel,
};

/* --- IDisplayInformation3 --- */
DEFINE_IINSPECTABLE(displayinfo3, IDisplayInformation3, struct displayinfo, IDisplayInformation_iface)

static HRESULT STDMETHODCALLTYPE displayinfo3_get_DiagonalSizeInInches(IDisplayInformation3 *iface, IReference_DOUBLE **value)
{
    if (!value) return E_POINTER;
    *value = NULL; /* unknown: a NULL IReference means "not available" */
    return S_OK;
}

static const IDisplayInformation3Vtbl displayinfo3_vtbl =
{
    displayinfo3_QueryInterface,
    displayinfo3_AddRef,
    displayinfo3_Release,
    displayinfo3_GetIids,
    displayinfo3_GetRuntimeClassName,
    displayinfo3_GetTrustLevel,
    displayinfo3_get_DiagonalSizeInInches,
};

/* --- IDisplayInformation4 --- */
DEFINE_IINSPECTABLE(displayinfo4, IDisplayInformation4, struct displayinfo, IDisplayInformation_iface)

static HRESULT STDMETHODCALLTYPE displayinfo4_get_ScreenWidthInRawPixels(IDisplayInformation4 *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = (UINT32)GetSystemMetrics(SM_CXSCREEN);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE displayinfo4_get_ScreenHeightInRawPixels(IDisplayInformation4 *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = (UINT32)GetSystemMetrics(SM_CYSCREEN);
    return S_OK;
}

static const IDisplayInformation4Vtbl displayinfo4_vtbl =
{
    displayinfo4_QueryInterface,
    displayinfo4_AddRef,
    displayinfo4_Release,
    displayinfo4_GetIids,
    displayinfo4_GetRuntimeClassName,
    displayinfo4_GetTrustLevel,
    displayinfo4_get_ScreenWidthInRawPixels,
    displayinfo4_get_ScreenHeightInRawPixels,
};

/* --- IDisplayInformation5 --- */
DEFINE_IINSPECTABLE(displayinfo5, IDisplayInformation5, struct displayinfo, IDisplayInformation_iface)

static HRESULT STDMETHODCALLTYPE displayinfo5_GetAdvancedColorInfo(IDisplayInformation5 *iface, IAdvancedColorInfo **value)
{
    FIXME("advanced color info is not supported, returning E_NOTIMPL\n");
    if (value) *value = NULL;
    return E_NOTIMPL;
}

DEFINE_EVENT_ADD_REMOVE(displayinfo5, IDisplayInformation5, struct displayinfo, AdvancedColorInfoChanged, ITypedEventHandler_DisplayInformation_IInspectable, ev_advanced_color_info_changed)

static const IDisplayInformation5Vtbl displayinfo5_vtbl =
{
    displayinfo5_QueryInterface,
    displayinfo5_AddRef,
    displayinfo5_Release,
    displayinfo5_GetIids,
    displayinfo5_GetRuntimeClassName,
    displayinfo5_GetTrustLevel,
    displayinfo5_GetAdvancedColorInfo,
    displayinfo5_add_AdvancedColorInfoChanged,
    displayinfo5_remove_AdvancedColorInfoChanged,
};

static struct displayinfo displayinfo_object =
{
    {&displayinfo_vtbl},
    {&displayinfo2_vtbl},
    {&displayinfo3_vtbl},
    {&displayinfo4_vtbl},
    {&displayinfo5_vtbl},
    1,
};

/* ------------------------------------------------------------------------
 * Activation factory: IActivationFactory + IDisplayInformationStatics
 * ------------------------------------------------------------------------ */
struct display_factory
{
    IActivationFactory IActivationFactory_iface;
    IDisplayInformationStatics IDisplayInformationStatics_iface;
    LONG ref;
    DisplayOrientations auto_rotation_preferences;
    struct event_list ev_display_contents_invalidated;
};

static const struct iface_entry display_factory_table[] =
{
    IFACE_ENTRY(struct display_factory, IActivationFactory),
    IFACE_ENTRY(struct display_factory, IDisplayInformationStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(disp_factory, IActivationFactory, struct display_factory, display_factory_table,
                            L"Windows.Graphics.Display.DisplayInformation", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE disp_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("DisplayInformation cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl disp_factory_vtbl =
{
    disp_factory_QueryInterface,
    disp_factory_AddRef,
    disp_factory_Release,
    disp_factory_GetIids,
    disp_factory_GetRuntimeClassName,
    disp_factory_GetTrustLevel,
    disp_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(disp_statics, IDisplayInformationStatics, struct display_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE disp_statics_GetForCurrentView(IDisplayInformationStatics *iface, IDisplayInformation **current)
{
    TRACE("current %p\n", current);
    if (!current) return E_POINTER;
    *current = &displayinfo_object.IDisplayInformation_iface;
    IDisplayInformation_AddRef(*current);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE disp_statics_get_AutoRotationPreferences(IDisplayInformationStatics *iface, DisplayOrientations *value)
{
    struct display_factory *factory = impl_from_IDisplayInformationStatics(iface);
    if (!value) return E_POINTER;
    *value = factory->auto_rotation_preferences;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE disp_statics_put_AutoRotationPreferences(IDisplayInformationStatics *iface, DisplayOrientations value)
{
    struct display_factory *factory = impl_from_IDisplayInformationStatics(iface);
    TRACE("value %#x\n", value);
    factory->auto_rotation_preferences = value;
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(disp_statics, IDisplayInformationStatics, struct display_factory, DisplayContentsInvalidated, ITypedEventHandler_DisplayInformation_IInspectable, ev_display_contents_invalidated)

static const IDisplayInformationStaticsVtbl disp_statics_vtbl =
{
    disp_statics_QueryInterface,
    disp_statics_AddRef,
    disp_statics_Release,
    disp_statics_GetIids,
    disp_statics_GetRuntimeClassName,
    disp_statics_GetTrustLevel,
    disp_statics_GetForCurrentView,
    disp_statics_get_AutoRotationPreferences,
    disp_statics_put_AutoRotationPreferences,
    disp_statics_add_DisplayContentsInvalidated,
    disp_statics_remove_DisplayContentsInvalidated,
};

static struct display_factory display_factory_object =
{
    {&disp_factory_vtbl},
    {&disp_statics_vtbl},
    1,
    DisplayOrientations_None,
};

IActivationFactory *display_factory = &display_factory_object.IActivationFactory_iface;
