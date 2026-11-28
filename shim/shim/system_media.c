/* uwpshim - Windows.Media.Devices.MediaDevice and Windows.Media.SpeechSynthesis.SpeechSynthesizer.
 *
 * MediaDevice resolves the default endpoints through mmdevapi (IMMDeviceEnumerator)
 * and formats the ids like Windows does:
 *   \\?\SWD#MMDEVAPI#<endpoint id>#{e6327cad-dcec-4949-ae8a-991e976a79d2}   (render)
 *   \\?\SWD#MMDEVAPI#<endpoint id>#{2eef81be-33fa-4800-9670-1cd474972c3f}   (capture)
 * SpeechSynthesizer is a logged stub (no voices). */

#include "system_private.h"
#include <initguid.h>     /* instantiate the mmdevapi GUIDs here: the shim does not link libuuid */
#include <mmdeviceapi.h>

/* ------------------------------------------------------------------------
 * MediaDevice statics
 * ------------------------------------------------------------------------ */
struct sys_mediadevice_factory
{
    IActivationFactory IActivationFactory_iface;
    IMediaDeviceStatics IMediaDeviceStatics_iface;
    LONG ref;
    struct event_list capture_changed;
    struct event_list render_changed;
};

static const struct iface_entry sys_mediadevice_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_mediadevice_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_mediadevice_factory, IMediaDeviceStatics),
};

SYS_DEFINE_FACTORY(sys_mediadevice, struct sys_mediadevice_factory, sys_mediadevice_factory_ifaces,
                   L"Windows.Media.Devices.MediaDevice", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_mediadevice_statics, IMediaDeviceStatics, struct sys_mediadevice_factory)

static const WCHAR sys_render_class[] = L"{e6327cad-dcec-4949-ae8a-991e976a79d2}";
static const WCHAR sys_capture_class[] = L"{2eef81be-33fa-4800-9670-1cd474972c3f}";
static const WCHAR sys_videocapture_class[] = L"{e5323777-f976-4f5b-9b55-b94699c46e44}";

static HRESULT sys_mediadevice_selector(const WCHAR *class_guid, HSTRING *value)
{
    WCHAR aqs[256];
    if (!value) return E_POINTER;
    *value = NULL;
    swprintf(aqs, ARRAY_SIZE(aqs), L"System.Devices.InterfaceClassGuid:=\"%ls\" AND System.Devices.InterfaceEnabled:=System.StructuredQueryType.Boolean#True",
             class_guid);
    return hstring_from_wide(aqs, value);
}

/* Default endpoint id of mmdevapi, formatted as a device interface id. */
static HRESULT sys_mediadevice_default_id(EDataFlow flow, AudioDeviceRole role, const WCHAR *class_guid, HSTRING *value)
{
    IMMDeviceEnumerator *enumerator = NULL;
    IMMDevice *device = NULL;
    LPWSTR id = NULL;
    HRESULT hr, init;
    WCHAR *full;
    size_t len;

    if (!value) return E_POINTER;
    *value = NULL;

    init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    hr = CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER, &IID_IMMDeviceEnumerator, (void **)&enumerator);
    if (SUCCEEDED(hr))
    {
        hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(enumerator, flow,
                                                         role == AudioDeviceRole_Communications ? eCommunications : eConsole, &device);
        if (SUCCEEDED(hr)) hr = IMMDevice_GetId(device, &id);
        if (device) IMMDevice_Release(device);
        IMMDeviceEnumerator_Release(enumerator);
    }
    if (SUCCEEDED(init)) CoUninitialize();

    if (FAILED(hr) || !id)
    {
        WARN("no default %s endpoint (hr %#lx), returning an empty id\n", flow == eRender ? "render" : "capture", (unsigned long)hr);
        if (id) CoTaskMemFree(id);
        return hstring_from_wide(L"", value);
    }
    len = 20 + wcslen(id) + 1 + wcslen(class_guid) + 1;
    if (!(full = malloc(len * sizeof(WCHAR))))
    {
        CoTaskMemFree(id);
        return E_OUTOFMEMORY;
    }
    swprintf(full, len, L"\\\\?\\SWD#MMDEVAPI#%ls#%ls", id, class_guid);
    CoTaskMemFree(id);
    hr = hstring_from_wide(full, value);
    TRACE("role %d -> %ls\n", role, full);
    free(full);
    return hr;
}

static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_GetAudioCaptureSelector(IMediaDeviceStatics *iface, HSTRING *value)
{
    return sys_mediadevice_selector(sys_capture_class, value);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_GetAudioRenderSelector(IMediaDeviceStatics *iface, HSTRING *value)
{
    return sys_mediadevice_selector(sys_render_class, value);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_GetVideoCaptureSelector(IMediaDeviceStatics *iface, HSTRING *value)
{
    return sys_mediadevice_selector(sys_videocapture_class, value);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_GetDefaultAudioCaptureId(IMediaDeviceStatics *iface, AudioDeviceRole role, HSTRING *value)
{
    return sys_mediadevice_default_id(eCapture, role, sys_capture_class, value);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_GetDefaultAudioRenderId(IMediaDeviceStatics *iface, AudioDeviceRole role, HSTRING *value)
{
    return sys_mediadevice_default_id(eRender, role, sys_render_class, value);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_add_DefaultAudioCaptureDeviceChanged(IMediaDeviceStatics *iface,
        ITypedEventHandler_IInspectable_DefaultAudioCaptureDeviceChangedEventArgs *handler, EventRegistrationToken *token)
{
    struct sys_mediadevice_factory *factory = sys_mediadevice_statics_impl(iface);
    TRACE("handler %p\n", handler);
    return event_list_add(&factory->capture_changed, (IUnknown *)handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_remove_DefaultAudioCaptureDeviceChanged(IMediaDeviceStatics *iface, EventRegistrationToken token)
{
    return event_list_remove(&sys_mediadevice_statics_impl(iface)->capture_changed, token);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_add_DefaultAudioRenderDeviceChanged(IMediaDeviceStatics *iface,
        ITypedEventHandler_IInspectable_DefaultAudioRenderDeviceChangedEventArgs *handler, EventRegistrationToken *token)
{
    struct sys_mediadevice_factory *factory = sys_mediadevice_statics_impl(iface);
    TRACE("handler %p\n", handler);
    return event_list_add(&factory->render_changed, (IUnknown *)handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_mediadevice_statics_remove_DefaultAudioRenderDeviceChanged(IMediaDeviceStatics *iface, EventRegistrationToken token)
{
    return event_list_remove(&sys_mediadevice_statics_impl(iface)->render_changed, token);
}

static const IMediaDeviceStaticsVtbl sys_mediadevice_statics_vtbl =
{
    sys_mediadevice_statics_QueryInterface,
    sys_mediadevice_statics_AddRef,
    sys_mediadevice_statics_Release,
    sys_mediadevice_statics_GetIids,
    sys_mediadevice_statics_GetRuntimeClassName,
    sys_mediadevice_statics_GetTrustLevel,
    sys_mediadevice_statics_GetAudioCaptureSelector,
    sys_mediadevice_statics_GetAudioRenderSelector,
    sys_mediadevice_statics_GetVideoCaptureSelector,
    sys_mediadevice_statics_GetDefaultAudioCaptureId,
    sys_mediadevice_statics_GetDefaultAudioRenderId,
    sys_mediadevice_statics_add_DefaultAudioCaptureDeviceChanged,
    sys_mediadevice_statics_remove_DefaultAudioCaptureDeviceChanged,
    sys_mediadevice_statics_add_DefaultAudioRenderDeviceChanged,
    sys_mediadevice_statics_remove_DefaultAudioRenderDeviceChanged,
};

static struct sys_mediadevice_factory sys_mediadevice_factory_object =
{
    { &sys_mediadevice_factory_vtbl },
    { &sys_mediadevice_statics_vtbl },
    1,
};
IActivationFactory *sys_mediadevice_factory = &sys_mediadevice_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * SpeechSynthesizerOptions
 * ------------------------------------------------------------------------ */
struct sys_speechoptions
{
    ISpeechSynthesizerOptions ISpeechSynthesizerOptions_iface;
    LONG ref;
    boolean word_boundary;
    boolean sentence_boundary;
};

static const struct iface_entry sys_speechoptions_ifaces[] =
{
    IFACE_ENTRY(struct sys_speechoptions, ISpeechSynthesizerOptions),
};

static void sys_speechoptions_destroy(struct sys_speechoptions *options)
{
    free(options);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_speechoptions, ISpeechSynthesizerOptions, struct sys_speechoptions, sys_speechoptions_ifaces,
                            L"Windows.Media.SpeechSynthesis.SpeechSynthesizerOptions", sys_speechoptions_destroy)

static HRESULT STDMETHODCALLTYPE sys_speechoptions_get_IncludeWordBoundaryMetadata(ISpeechSynthesizerOptions *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ISpeechSynthesizerOptions(iface)->word_boundary;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_speechoptions_put_IncludeWordBoundaryMetadata(ISpeechSynthesizerOptions *iface, boolean value)
{
    impl_from_ISpeechSynthesizerOptions(iface)->word_boundary = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_speechoptions_get_IncludeSentenceBoundaryMetadata(ISpeechSynthesizerOptions *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ISpeechSynthesizerOptions(iface)->sentence_boundary;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_speechoptions_put_IncludeSentenceBoundaryMetadata(ISpeechSynthesizerOptions *iface, boolean value)
{
    impl_from_ISpeechSynthesizerOptions(iface)->sentence_boundary = value;
    return S_OK;
}

static const ISpeechSynthesizerOptionsVtbl sys_speechoptions_vtbl =
{
    sys_speechoptions_QueryInterface,
    sys_speechoptions_AddRef,
    sys_speechoptions_Release,
    sys_speechoptions_GetIids,
    sys_speechoptions_GetRuntimeClassName,
    sys_speechoptions_GetTrustLevel,
    sys_speechoptions_get_IncludeWordBoundaryMetadata,
    sys_speechoptions_put_IncludeWordBoundaryMetadata,
    sys_speechoptions_get_IncludeSentenceBoundaryMetadata,
    sys_speechoptions_put_IncludeSentenceBoundaryMetadata,
};

/* ------------------------------------------------------------------------
 * SpeechSynthesizer
 * ------------------------------------------------------------------------ */
struct sys_speech
{
    ISpeechSynthesizer ISpeechSynthesizer_iface;
    ISpeechSynthesizer2 ISpeechSynthesizer2_iface;
    IClosable IClosable_iface;
    LONG ref;
    IVoiceInformation *voice;
    struct sys_speechoptions *options;
};

static const struct iface_entry sys_speech_ifaces[] =
{
    IFACE_ENTRY(struct sys_speech, ISpeechSynthesizer),
    IFACE_ENTRY(struct sys_speech, ISpeechSynthesizer2),
    IFACE_ENTRY(struct sys_speech, IClosable),
};

static void sys_speech_destroy(struct sys_speech *speech)
{
    if (speech->voice) IVoiceInformation_Release(speech->voice);
    if (speech->options) ISpeechSynthesizerOptions_Release(&speech->options->ISpeechSynthesizerOptions_iface);
    free(speech);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_speech, ISpeechSynthesizer, struct sys_speech, sys_speech_ifaces,
                            L"Windows.Media.SpeechSynthesis.SpeechSynthesizer", sys_speech_destroy)
DEFINE_IINSPECTABLE(sys_speech2, ISpeechSynthesizer2, struct sys_speech, ISpeechSynthesizer_iface)
DEFINE_IINSPECTABLE(sys_speech_closable, IClosable, struct sys_speech, ISpeechSynthesizer_iface)

static HRESULT STDMETHODCALLTYPE sys_speech_SynthesizeTextToStreamAsync(ISpeechSynthesizer *iface, HSTRING text,
                                                                         IAsyncOperation_SpeechSynthesisStream **operation)
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    FIXME("text %s: no speech synthesis, returning E_NOTIMPL\n", debugstr_hstring(text));
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_speech_SynthesizeSsmlToStreamAsync(ISpeechSynthesizer *iface, HSTRING ssml,
                                                                         IAsyncOperation_SpeechSynthesisStream **operation)
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    FIXME("ssml %s: no speech synthesis, returning E_NOTIMPL\n", debugstr_hstring(ssml));
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_speech_put_Voice(ISpeechSynthesizer *iface, IVoiceInformation *value)
{
    struct sys_speech *speech = impl_from_ISpeechSynthesizer(iface);
    if (value) IVoiceInformation_AddRef(value);
    if (speech->voice) IVoiceInformation_Release(speech->voice);
    speech->voice = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_speech_get_Voice(ISpeechSynthesizer *iface, IVoiceInformation **value)
{
    struct sys_speech *speech = impl_from_ISpeechSynthesizer(iface);
    if (!value) return E_POINTER;
    *value = speech->voice;
    if (*value) IVoiceInformation_AddRef(*value);
    return S_OK;
}

static const ISpeechSynthesizerVtbl sys_speech_vtbl =
{
    sys_speech_QueryInterface,
    sys_speech_AddRef,
    sys_speech_Release,
    sys_speech_GetIids,
    sys_speech_GetRuntimeClassName,
    sys_speech_GetTrustLevel,
    sys_speech_SynthesizeTextToStreamAsync,
    sys_speech_SynthesizeSsmlToStreamAsync,
    sys_speech_put_Voice,
    sys_speech_get_Voice,
};

static HRESULT STDMETHODCALLTYPE sys_speech2_get_Options(ISpeechSynthesizer2 *iface, ISpeechSynthesizerOptions **value)
{
    struct sys_speech *speech = impl_from_ISpeechSynthesizer2(iface);
    if (!value) return E_POINTER;
    *value = &speech->options->ISpeechSynthesizerOptions_iface;
    ISpeechSynthesizerOptions_AddRef(*value);
    return S_OK;
}

static const ISpeechSynthesizer2Vtbl sys_speech2_vtbl =
{
    sys_speech2_QueryInterface,
    sys_speech2_AddRef,
    sys_speech2_Release,
    sys_speech2_GetIids,
    sys_speech2_GetRuntimeClassName,
    sys_speech2_GetTrustLevel,
    sys_speech2_get_Options,
};

static HRESULT STDMETHODCALLTYPE sys_speech_closable_Close(IClosable *iface)
{
    TRACE("speech %p\n", impl_from_IClosable(iface));
    return S_OK;
}

static const IClosableVtbl sys_speech_closable_vtbl =
{
    sys_speech_closable_QueryInterface,
    sys_speech_closable_AddRef,
    sys_speech_closable_Release,
    sys_speech_closable_GetIids,
    sys_speech_closable_GetRuntimeClassName,
    sys_speech_closable_GetTrustLevel,
    sys_speech_closable_Close,
};

/* --- SpeechSynthesizer factory: IActivationFactory (default constructor) + IInstalledVoicesStatic --- */
struct sys_speech_factory
{
    IActivationFactory IActivationFactory_iface;
    IInstalledVoicesStatic IInstalledVoicesStatic_iface;
    LONG ref;
};

static const struct iface_entry sys_speech_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_speech_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_speech_factory, IInstalledVoicesStatic),
};

static HRESULT STDMETHODCALLTYPE sys_speech_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct sys_speech *speech;
    struct sys_speechoptions *options;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(speech = calloc(1, sizeof(*speech)))) return E_OUTOFMEMORY;
    if (!(options = calloc(1, sizeof(*options))))
    {
        free(speech);
        return E_OUTOFMEMORY;
    }
    options->ISpeechSynthesizerOptions_iface.lpVtbl = &sys_speechoptions_vtbl;
    options->ref = 1;
    speech->ISpeechSynthesizer_iface.lpVtbl = &sys_speech_vtbl;
    speech->ISpeechSynthesizer2_iface.lpVtbl = &sys_speech2_vtbl;
    speech->IClosable_iface.lpVtbl = &sys_speech_closable_vtbl;
    speech->ref = 1;
    speech->options = options;
    *instance = (IInspectable *)&speech->ISpeechSynthesizer_iface;
    TRACE("-> %p\n", speech);
    return S_OK;
}

SYS_DEFINE_FACTORY(sys_speech, struct sys_speech_factory, sys_speech_factory_ifaces,
                   L"Windows.Media.SpeechSynthesis.SpeechSynthesizer", sys_speech_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_speech_statics, IInstalledVoicesStatic, struct sys_speech_factory)

static HRESULT STDMETHODCALLTYPE sys_speech_statics_get_AllVoices(IInstalledVoicesStatic *iface, IVectorView_VoiceInformation **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("no voices installed, returning an empty list\n");
    return sys_vector_create(&sys_vector_type_voiceinformation, NULL, 0, (ISysVector **)value);
}
static HRESULT STDMETHODCALLTYPE sys_speech_statics_get_DefaultVoice(IInstalledVoicesStatic *iface, IVoiceInformation **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("no voices installed, returning NULL\n");
    return S_OK;
}

static const IInstalledVoicesStaticVtbl sys_speech_statics_vtbl =
{
    sys_speech_statics_QueryInterface,
    sys_speech_statics_AddRef,
    sys_speech_statics_Release,
    sys_speech_statics_GetIids,
    sys_speech_statics_GetRuntimeClassName,
    sys_speech_statics_GetTrustLevel,
    sys_speech_statics_get_AllVoices,
    sys_speech_statics_get_DefaultVoice,
};

static struct sys_speech_factory sys_speech_factory_object =
{
    { &sys_speech_factory_vtbl },
    { &sys_speech_statics_vtbl },
    1,
};
IActivationFactory *sys_speechsynth_factory = &sys_speech_factory_object.IActivationFactory_iface;
