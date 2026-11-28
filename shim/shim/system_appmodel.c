/* uwpshim - Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession,
 * Windows.ApplicationModel.Resources.Core.ResourceContext, Windows.System.Launcher,
 * Windows.System.LauncherOptions and Windows.UI.Core.SystemNavigationManager. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * ExtendedExecutionSession
 * ------------------------------------------------------------------------ */
struct sys_extsession
{
    IExtendedExecutionSession IExtendedExecutionSession_iface;
    IClosable IClosable_iface;
    LONG ref;
    ExtendedExecutionReason reason;
    HSTRING description;
    UINT32 percent;
    struct event_list revoked;
};

static const struct iface_entry sys_extsession_ifaces[] =
{
    IFACE_ENTRY(struct sys_extsession, IExtendedExecutionSession),
    IFACE_ENTRY(struct sys_extsession, IClosable),
};

static void sys_extsession_destroy(struct sys_extsession *session)
{
    WindowsDeleteString(session->description);
    event_list_clear(&session->revoked);
    free(session);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_extsession, IExtendedExecutionSession, struct sys_extsession, sys_extsession_ifaces,
                            L"Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession", sys_extsession_destroy)
DEFINE_IINSPECTABLE_(sys_extsession_closable, IClosable, struct sys_extsession, sys_extsession_from_IClosable, IClosable_iface,
                     &impl->IExtendedExecutionSession_iface)

static HRESULT STDMETHODCALLTYPE sys_extsession_get_Reason(IExtendedExecutionSession *iface, ExtendedExecutionReason *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IExtendedExecutionSession(iface)->reason;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_extsession_put_Reason(IExtendedExecutionSession *iface, ExtendedExecutionReason value)
{
    impl_from_IExtendedExecutionSession(iface)->reason = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_extsession_get_Description(IExtendedExecutionSession *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IExtendedExecutionSession(iface)->description, value);
}
static HRESULT STDMETHODCALLTYPE sys_extsession_put_Description(IExtendedExecutionSession *iface, HSTRING value)
{
    struct sys_extsession *session = impl_from_IExtendedExecutionSession(iface);
    HSTRING copy;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(session->description);
    session->description = copy;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_extsession_get_PercentProgress(IExtendedExecutionSession *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IExtendedExecutionSession(iface)->percent;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_extsession_put_PercentProgress(IExtendedExecutionSession *iface, UINT32 value)
{
    impl_from_IExtendedExecutionSession(iface)->percent = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_extsession_add_Revoked(IExtendedExecutionSession *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct sys_extsession *session = impl_from_IExtendedExecutionSession(iface);
    TRACE("session %p, handler %p\n", session, handler);
    return event_list_add(&session->revoked, handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_extsession_remove_Revoked(IExtendedExecutionSession *iface, EventRegistrationToken token)
{
    return event_list_remove(&impl_from_IExtendedExecutionSession(iface)->revoked, token);
}
static HRESULT STDMETHODCALLTYPE sys_extsession_RequestExtensionAsync(IExtendedExecutionSession *iface, void **result)
{
    struct sys_extsession *session = impl_from_IExtendedExecutionSession(iface);
    if (!result) return E_POINTER;
    *result = NULL;
    TRACE("session %p (reason %d, %s): Allowed\n", session, session->reason, debugstr_hstring(session->description));
    return sys_async_enum(&IID_IAsyncOperation_ExtendedExecutionResult,
                          L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionResult>",
                          S_OK, ExtendedExecutionResult_Allowed, result);
}

static const IExtendedExecutionSessionVtbl sys_extsession_vtbl =
{
    sys_extsession_QueryInterface,
    sys_extsession_AddRef,
    sys_extsession_Release,
    sys_extsession_GetIids,
    sys_extsession_GetRuntimeClassName,
    sys_extsession_GetTrustLevel,
    sys_extsession_get_Reason,
    sys_extsession_put_Reason,
    sys_extsession_get_Description,
    sys_extsession_put_Description,
    sys_extsession_get_PercentProgress,
    sys_extsession_put_PercentProgress,
    sys_extsession_add_Revoked,
    sys_extsession_remove_Revoked,
    sys_extsession_RequestExtensionAsync,
};

static HRESULT STDMETHODCALLTYPE sys_extsession_closable_Close(IClosable *iface)
{
    TRACE("session %p\n", sys_extsession_from_IClosable(iface));
    return S_OK;
}

static const IClosableVtbl sys_extsession_closable_vtbl =
{
    sys_extsession_closable_QueryInterface,
    sys_extsession_closable_AddRef,
    sys_extsession_closable_Release,
    sys_extsession_closable_GetIids,
    sys_extsession_closable_GetRuntimeClassName,
    sys_extsession_closable_GetTrustLevel,
    sys_extsession_closable_Close,
};

struct sys_extsession_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_extsession_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_extsession_factory, IActivationFactory),
};

static HRESULT STDMETHODCALLTYPE sys_extsession_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct sys_extsession *session;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(session = calloc(1, sizeof(*session)))) return E_OUTOFMEMORY;
    session->IExtendedExecutionSession_iface.lpVtbl = &sys_extsession_vtbl;
    session->IClosable_iface.lpVtbl = &sys_extsession_closable_vtbl;
    session->ref = 1;
    hstring_from_wide(L"", &session->description);
    *instance = (IInspectable *)&session->IExtendedExecutionSession_iface;
    TRACE("-> %p\n", session);
    return S_OK;
}

SYS_DEFINE_FACTORY(sys_extsession, struct sys_extsession_factory, sys_extsession_factory_ifaces,
                   L"Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession", sys_extsession_factory_ActivateInstance)

static struct sys_extsession_factory sys_extsession_factory_object = { { &sys_extsession_factory_vtbl }, 1 };
IActivationFactory *sys_extendedexecution_factory = &sys_extsession_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * ResourceContext
 * ------------------------------------------------------------------------ */
struct sys_rescontext
{
    IResourceContext IResourceContext_iface;
    LONG ref;
    IMap_HSTRING_HSTRING *qualifiers; /* in-memory IObservableMap<HSTRING,HSTRING> */
};

static const struct iface_entry sys_rescontext_ifaces[] =
{
    IFACE_ENTRY(struct sys_rescontext, IResourceContext),
};

static void sys_rescontext_destroy(struct sys_rescontext *context)
{
    if (context->qualifiers) IMap_HSTRING_HSTRING_Release(context->qualifiers);
    free(context);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_rescontext, IResourceContext, struct sys_rescontext, sys_rescontext_ifaces,
                            L"Windows.ApplicationModel.Resources.Core.ResourceContext", sys_rescontext_destroy)

/* the process-wide defaults, modified by SetGlobalQualifierValue */
static struct
{
    const WCHAR *key;
    const WCHAR *value;
}
sys_default_qualifiers[] =
{
    { L"Language", L"en-US" },
    { L"Scale", L"100" },
    { L"Contrast", L"standard" },
    { L"DeviceFamily", L"Desktop" },
    { L"HomeRegion", L"001" },
    { L"LayoutDirection", L"LTR" },
    { L"Theme", L"dark" },
    { L"DXFeatureLevel", L"DX11" },
    { L"TargetSize", L"" },
    { L"AlternateForm", L"" },
    { L"Configuration", L"" },
    { L"Custom", L"" },
};
static IMap_HSTRING_HSTRING *sys_global_qualifiers; /* overrides set through the statics */
static const IResourceContextVtbl sys_rescontext_vtbl;

static HRESULT sys_rescontext_fill_defaults(IMap_HSTRING_HSTRING *map)
{
    size_t i;
    HRESULT hr = S_OK;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];

    for (i = 0; i < ARRAY_SIZE(sys_default_qualifiers) && SUCCEEDED(hr); i++)
    {
        const WCHAR *value = sys_default_qualifiers[i].value;
        if (!wcscmp(sys_default_qualifiers[i].key, L"Language") && GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) && locale[0])
            value = locale;
        hr = sys_string_map_set(map, sys_default_qualifiers[i].key, value);
    }
    if (SUCCEEDED(hr) && sys_global_qualifiers)
    {
        /* the global map holds strings: read it through its pair iterable */
        IIterator_IKeyValuePair_HSTRING_HSTRING *iter;
        IIterable_IKeyValuePair_HSTRING_HSTRING *iterable;
        boolean has;

        if (SUCCEEDED(IMap_HSTRING_HSTRING_QueryInterface(sys_global_qualifiers, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable)))
        {
            if (SUCCEEDED(IIterable_IKeyValuePair_HSTRING_HSTRING_First(iterable, &iter)))
            {
                for (IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent(iter, &has); has;
                     IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext(iter, &has))
                {
                    IKeyValuePair_HSTRING_HSTRING *pair;
                    HSTRING key = NULL, value = NULL;
                    boolean replaced;
                    if (FAILED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current(iter, &pair))) break;
                    IKeyValuePair_HSTRING_HSTRING_get_Key(pair, &key);
                    IKeyValuePair_HSTRING_HSTRING_get_Value(pair, &value);
                    IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced);
                    WindowsDeleteString(key);
                    WindowsDeleteString(value);
                    IKeyValuePair_HSTRING_HSTRING_Release(pair);
                }
                IIterator_IKeyValuePair_HSTRING_HSTRING_Release(iter);
            }
            IIterable_IKeyValuePair_HSTRING_HSTRING_Release(iterable);
        }
    }
    return hr;
}

static HRESULT sys_rescontext_create(IResourceContext **out)
{
    struct sys_rescontext *context;
    HRESULT hr;

    *out = NULL;
    if (!(context = calloc(1, sizeof(*context)))) return E_OUTOFMEMORY;
    context->IResourceContext_iface.lpVtbl = &sys_rescontext_vtbl;
    context->ref = 1;
    if (FAILED(hr = sys_string_map_create(&context->qualifiers)) || FAILED(hr = sys_rescontext_fill_defaults(context->qualifiers)))
    {
        sys_rescontext_destroy(context);
        return hr;
    }
    *out = &context->IResourceContext_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sys_rescontext_get_QualifierValues(IResourceContext *iface, IObservableMap_HSTRING_HSTRING **value)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    return IMap_HSTRING_HSTRING_QueryInterface(context->qualifiers, &IID_IObservableMap_HSTRING_HSTRING, (void **)value);
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_Reset(IResourceContext *iface)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface);
    HRESULT hr;
    TRACE("context %p\n", context);
    if (FAILED(hr = IMap_HSTRING_HSTRING_Clear(context->qualifiers))) return hr;
    return sys_rescontext_fill_defaults(context->qualifiers);
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_ResetQualifierValues(IResourceContext *iface, IIterable_HSTRING *names)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface);
    HSTRING *strings;
    UINT32 i, j, count;
    HRESULT hr;

    if (FAILED(hr = sys_iterable_strings(names, &strings, &count))) return hr;
    for (i = 0; i < count; i++)
    {
        for (j = 0; j < ARRAY_SIZE(sys_default_qualifiers); j++)
            if (!_wcsicmp(hstring_wide(strings[i]), sys_default_qualifiers[j].key))
                sys_string_map_set(context->qualifiers, sys_default_qualifiers[j].key, sys_default_qualifiers[j].value);
    }
    sys_strings_free(strings, count);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_OverrideToMatch(IResourceContext *iface, IUnknown *qualifiers)
{
    TRACE("context %p, qualifiers %p (ignored)\n", impl_from_IResourceContext(iface), qualifiers);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_Clone(IResourceContext *iface, IResourceContext **result)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface), *clone;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iterable;
    IIterator_IKeyValuePair_HSTRING_HSTRING *iter;
    boolean has;
    HRESULT hr;

    if (!result) return E_POINTER;
    if (FAILED(hr = sys_rescontext_create(result))) return hr;
    clone = impl_from_IResourceContext(*result);
    if (SUCCEEDED(IMap_HSTRING_HSTRING_QueryInterface(context->qualifiers, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable)))
    {
        if (SUCCEEDED(IIterable_IKeyValuePair_HSTRING_HSTRING_First(iterable, &iter)))
        {
            for (IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent(iter, &has); has; IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext(iter, &has))
            {
                IKeyValuePair_HSTRING_HSTRING *pair;
                HSTRING key = NULL, value = NULL;
                boolean replaced;
                if (FAILED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current(iter, &pair))) break;
                IKeyValuePair_HSTRING_HSTRING_get_Key(pair, &key);
                IKeyValuePair_HSTRING_HSTRING_get_Value(pair, &value);
                IMap_HSTRING_HSTRING_Insert(clone->qualifiers, key, value, &replaced);
                WindowsDeleteString(key);
                WindowsDeleteString(value);
                IKeyValuePair_HSTRING_HSTRING_Release(pair);
            }
            IIterator_IKeyValuePair_HSTRING_HSTRING_Release(iter);
        }
        IIterable_IKeyValuePair_HSTRING_HSTRING_Release(iterable);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_get_Languages(IResourceContext *iface, IVectorView_HSTRING **value)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface);
    HSTRING key, languages = NULL;
    const WCHAR *items[16];
    WCHAR *copy, *p, *next;
    UINT32 count = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hstring_from_wide(L"Language", &key);
    hr = IMap_HSTRING_HSTRING_Lookup(context->qualifiers, key, &languages);
    WindowsDeleteString(key);
    copy = sys_wide_dup(SUCCEEDED(hr) ? hstring_wide(languages) : L"en-US");
    WindowsDeleteString(languages);
    if (!copy) return E_OUTOFMEMORY;
    for (p = copy; p && *p && count < ARRAY_SIZE(items); p = next)
    {
        if ((next = wcschr(p, ';'))) *next++ = 0;
        if (*p) items[count++] = p;
    }
    hr = sys_string_vector_create(items, count, FALSE, (IVector_HSTRING **)value);
    free(copy);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_put_Languages(IResourceContext *iface, IVectorView_HSTRING *value)
{
    struct sys_rescontext *context = impl_from_IResourceContext(iface);
    IIterable_HSTRING *iterable;
    HSTRING *strings;
    UINT32 i, count;
    size_t len = 1;
    WCHAR *joined;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (FAILED(hr = IVectorView_HSTRING_QueryInterface(value, &IID_IIterable_HSTRING, (void **)&iterable))) return hr;
    hr = sys_iterable_strings(iterable, &strings, &count);
    IIterable_HSTRING_Release(iterable);
    if (FAILED(hr)) return hr;
    for (i = 0; i < count; i++) len += wcslen(hstring_wide(strings[i])) + 1;
    if (!(joined = malloc(len * sizeof(WCHAR))))
    {
        sys_strings_free(strings, count);
        return E_OUTOFMEMORY;
    }
    joined[0] = 0;
    for (i = 0; i < count; i++)
    {
        if (i) wcscat(joined, L";");
        wcscat(joined, hstring_wide(strings[i]));
    }
    sys_strings_free(strings, count);
    hr = sys_string_map_set(context->qualifiers, L"Language", joined);
    TRACE("context %p: Language = %ls\n", context, joined);
    free(joined);
    return hr;
}

static const IResourceContextVtbl sys_rescontext_vtbl =
{
    sys_rescontext_QueryInterface,
    sys_rescontext_AddRef,
    sys_rescontext_Release,
    sys_rescontext_GetIids,
    sys_rescontext_GetRuntimeClassName,
    sys_rescontext_GetTrustLevel,
    sys_rescontext_get_QualifierValues,
    sys_rescontext_Reset,
    sys_rescontext_ResetQualifierValues,
    sys_rescontext_OverrideToMatch,
    sys_rescontext_Clone,
    sys_rescontext_get_Languages,
    sys_rescontext_put_Languages,
};

static IResourceContext *sys_rescontext_default; /* GetForCurrentView / GetForViewIndependentUse singleton */

static HRESULT sys_rescontext_get_default(IResourceContext **out)
{
    HRESULT hr = S_OK;

    *out = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if (!sys_rescontext_default) hr = sys_rescontext_create(&sys_rescontext_default);
    if (sys_rescontext_default)
    {
        *out = sys_rescontext_default;
        IResourceContext_AddRef(*out);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT sys_rescontext_new(IResourceContext **out)
{
    return sys_rescontext_create(out);
}

struct sys_rescontext_factory
{
    IActivationFactory IActivationFactory_iface;
    IResourceContextStatics IResourceContextStatics_iface;
    IResourceContextStatics2 IResourceContextStatics2_iface;
    IResourceContextStatics3 IResourceContextStatics3_iface;
    LONG ref;
};

static const struct iface_entry sys_rescontext_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_rescontext_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_rescontext_factory, IResourceContextStatics),
    IFACE_ENTRY(struct sys_rescontext_factory, IResourceContextStatics2),
    IFACE_ENTRY(struct sys_rescontext_factory, IResourceContextStatics3),
};

static HRESULT STDMETHODCALLTYPE sys_rescontext_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_rescontext_new((IResourceContext **)instance);
}

SYS_DEFINE_FACTORY(sys_rescontext, struct sys_rescontext_factory, sys_rescontext_factory_ifaces,
                   L"Windows.ApplicationModel.Resources.Core.ResourceContext", sys_rescontext_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_rescontext_statics, IResourceContextStatics, struct sys_rescontext_factory)
SYS_DEFINE_STATICS(sys_rescontext_statics2, IResourceContextStatics2, struct sys_rescontext_factory)
SYS_DEFINE_STATICS(sys_rescontext_statics3, IResourceContextStatics3, struct sys_rescontext_factory)

static HRESULT STDMETHODCALLTYPE sys_rescontext_statics_CreateMatchingContext(IResourceContextStatics *iface, IUnknown *qualifiers,
                                                                              IResourceContext **result)
{
    if (!result) return E_POINTER;
    TRACE("qualifiers %p (ignored)\n", qualifiers);
    return sys_rescontext_new(result);
}

static const IResourceContextStaticsVtbl sys_rescontext_statics_vtbl =
{
    sys_rescontext_statics_QueryInterface,
    sys_rescontext_statics_AddRef,
    sys_rescontext_statics_Release,
    sys_rescontext_statics_GetIids,
    sys_rescontext_statics_GetRuntimeClassName,
    sys_rescontext_statics_GetTrustLevel,
    sys_rescontext_statics_CreateMatchingContext,
};

static HRESULT sys_rescontext_set_global(HSTRING key, HSTRING value)
{
    boolean replaced;
    HRESULT hr = S_OK;
    IResourceContext *context;

    EnterCriticalSection(&uwpshim_cs);
    if (!sys_global_qualifiers) hr = sys_string_map_create(&sys_global_qualifiers);
    if (SUCCEEDED(hr)) hr = IMap_HSTRING_HSTRING_Insert(sys_global_qualifiers, key, value, &replaced);
    LeaveCriticalSection(&uwpshim_cs);
    TRACE("%s = %s, hr %#lx\n", debugstr_hstring(key), debugstr_hstring(value), (unsigned long)hr);
    /* the default context follows the global values */
    if (SUCCEEDED(hr) && SUCCEEDED(sys_rescontext_get_default(&context)))
    {
        IMap_HSTRING_HSTRING_Insert(impl_from_IResourceContext(context)->qualifiers, key, value, &replaced);
        IResourceContext_Release(context);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE sys_rescontext_statics2_GetForCurrentView(IResourceContextStatics2 *iface, IResourceContext **result)
{
    if (!result) return E_POINTER;
    return sys_rescontext_get_default(result);
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_statics2_SetGlobalQualifierValue(IResourceContextStatics2 *iface, HSTRING key, HSTRING value)
{
    return sys_rescontext_set_global(key, value);
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_statics2_ResetGlobalQualifierValues(IResourceContextStatics2 *iface)
{
    IResourceContext *context;

    TRACE("\n");
    EnterCriticalSection(&uwpshim_cs);
    if (sys_global_qualifiers) IMap_HSTRING_HSTRING_Clear(sys_global_qualifiers);
    LeaveCriticalSection(&uwpshim_cs);
    if (SUCCEEDED(sys_rescontext_get_default(&context)))
    {
        IResourceContext_Reset(context);
        IResourceContext_Release(context);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_statics2_ResetGlobalQualifierValuesForSpecifiedQualifiers(IResourceContextStatics2 *iface,
                                                                                                        IIterable_HSTRING *names)
{
    HSTRING *strings;
    UINT32 i, count;
    IResourceContext *context;
    HRESULT hr;

    if (FAILED(hr = sys_iterable_strings(names, &strings, &count))) return hr;
    EnterCriticalSection(&uwpshim_cs);
    if (sys_global_qualifiers)
        for (i = 0; i < count; i++) IMap_HSTRING_HSTRING_Remove(sys_global_qualifiers, strings[i]);
    LeaveCriticalSection(&uwpshim_cs);
    sys_strings_free(strings, count);
    if (SUCCEEDED(sys_rescontext_get_default(&context)))
    {
        IResourceContext_ResetQualifierValues(context, names);
        IResourceContext_Release(context);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_rescontext_statics2_GetForViewIndependentUse(IResourceContextStatics2 *iface, IResourceContext **result)
{
    if (!result) return E_POINTER;
    return sys_rescontext_get_default(result);
}

static const IResourceContextStatics2Vtbl sys_rescontext_statics2_vtbl =
{
    sys_rescontext_statics2_QueryInterface,
    sys_rescontext_statics2_AddRef,
    sys_rescontext_statics2_Release,
    sys_rescontext_statics2_GetIids,
    sys_rescontext_statics2_GetRuntimeClassName,
    sys_rescontext_statics2_GetTrustLevel,
    sys_rescontext_statics2_GetForCurrentView,
    sys_rescontext_statics2_SetGlobalQualifierValue,
    sys_rescontext_statics2_ResetGlobalQualifierValues,
    sys_rescontext_statics2_ResetGlobalQualifierValuesForSpecifiedQualifiers,
    sys_rescontext_statics2_GetForViewIndependentUse,
};

static HRESULT STDMETHODCALLTYPE sys_rescontext_statics3_SetGlobalQualifierValueWithPersistence(IResourceContextStatics3 *iface, HSTRING key,
                                                                                                HSTRING value, ResourceQualifierPersistence persistence)
{
    return sys_rescontext_set_global(key, value);
}

static const IResourceContextStatics3Vtbl sys_rescontext_statics3_vtbl =
{
    sys_rescontext_statics3_QueryInterface,
    sys_rescontext_statics3_AddRef,
    sys_rescontext_statics3_Release,
    sys_rescontext_statics3_GetIids,
    sys_rescontext_statics3_GetRuntimeClassName,
    sys_rescontext_statics3_GetTrustLevel,
    sys_rescontext_statics3_SetGlobalQualifierValueWithPersistence,
};

static struct sys_rescontext_factory sys_rescontext_factory_object =
{
    { &sys_rescontext_factory_vtbl },
    { &sys_rescontext_statics_vtbl },
    { &sys_rescontext_statics2_vtbl },
    { &sys_rescontext_statics3_vtbl },
    1,
};
IActivationFactory *sys_resourcecontext_factory = &sys_rescontext_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * LauncherOptions
 * ------------------------------------------------------------------------ */
struct sys_launchopts
{
    ILauncherOptions ILauncherOptions_iface;
    LONG ref;
    boolean treat_as_untrusted;
    boolean display_picker;
    HSTRING preferred_family;
    HSTRING preferred_display_name;
    IUriRuntimeClass *fallback_uri;
    HSTRING content_type;
};

static const struct iface_entry sys_launchopts_ifaces[] =
{
    IFACE_ENTRY(struct sys_launchopts, ILauncherOptions),
};

static void sys_launchopts_destroy(struct sys_launchopts *options)
{
    WindowsDeleteString(options->preferred_family);
    WindowsDeleteString(options->preferred_display_name);
    WindowsDeleteString(options->content_type);
    if (options->fallback_uri) IUriRuntimeClass_Release(options->fallback_uri);
    free(options);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_launchopts, ILauncherOptions, struct sys_launchopts, sys_launchopts_ifaces,
                            L"Windows.System.LauncherOptions", sys_launchopts_destroy)

static HRESULT sys_launchopts_get_string(HSTRING str, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(str, value);
}
static HRESULT sys_launchopts_put_string(HSTRING *field, HSTRING value)
{
    HSTRING copy;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(*field);
    *field = copy;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_TreatAsUntrusted(ILauncherOptions *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ILauncherOptions(iface)->treat_as_untrusted;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_TreatAsUntrusted(ILauncherOptions *iface, boolean value)
{
    impl_from_ILauncherOptions(iface)->treat_as_untrusted = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_DisplayApplicationPicker(ILauncherOptions *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ILauncherOptions(iface)->display_picker;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_DisplayApplicationPicker(ILauncherOptions *iface, boolean value)
{
    impl_from_ILauncherOptions(iface)->display_picker = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_UI(ILauncherOptions *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_PreferredApplicationPackageFamilyName(ILauncherOptions *iface, HSTRING *value)
{
    return sys_launchopts_get_string(impl_from_ILauncherOptions(iface)->preferred_family, value);
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_PreferredApplicationPackageFamilyName(ILauncherOptions *iface, HSTRING value)
{
    return sys_launchopts_put_string(&impl_from_ILauncherOptions(iface)->preferred_family, value);
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_PreferredApplicationDisplayName(ILauncherOptions *iface, HSTRING *value)
{
    return sys_launchopts_get_string(impl_from_ILauncherOptions(iface)->preferred_display_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_PreferredApplicationDisplayName(ILauncherOptions *iface, HSTRING value)
{
    return sys_launchopts_put_string(&impl_from_ILauncherOptions(iface)->preferred_display_name, value);
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_FallbackUri(ILauncherOptions *iface, IUriRuntimeClass **value)
{
    struct sys_launchopts *options = impl_from_ILauncherOptions(iface);
    if (!value) return E_POINTER;
    *value = options->fallback_uri;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_FallbackUri(ILauncherOptions *iface, IUriRuntimeClass *value)
{
    struct sys_launchopts *options = impl_from_ILauncherOptions(iface);
    if (value) IUriRuntimeClass_AddRef(value);
    if (options->fallback_uri) IUriRuntimeClass_Release(options->fallback_uri);
    options->fallback_uri = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_get_ContentType(ILauncherOptions *iface, HSTRING *value)
{
    return sys_launchopts_get_string(impl_from_ILauncherOptions(iface)->content_type, value);
}
static HRESULT STDMETHODCALLTYPE sys_launchopts_put_ContentType(ILauncherOptions *iface, HSTRING value)
{
    return sys_launchopts_put_string(&impl_from_ILauncherOptions(iface)->content_type, value);
}

static const ILauncherOptionsVtbl sys_launchopts_vtbl =
{
    sys_launchopts_QueryInterface,
    sys_launchopts_AddRef,
    sys_launchopts_Release,
    sys_launchopts_GetIids,
    sys_launchopts_GetRuntimeClassName,
    sys_launchopts_GetTrustLevel,
    sys_launchopts_get_TreatAsUntrusted,
    sys_launchopts_put_TreatAsUntrusted,
    sys_launchopts_get_DisplayApplicationPicker,
    sys_launchopts_put_DisplayApplicationPicker,
    sys_launchopts_get_UI,
    sys_launchopts_get_PreferredApplicationPackageFamilyName,
    sys_launchopts_put_PreferredApplicationPackageFamilyName,
    sys_launchopts_get_PreferredApplicationDisplayName,
    sys_launchopts_put_PreferredApplicationDisplayName,
    sys_launchopts_get_FallbackUri,
    sys_launchopts_put_FallbackUri,
    sys_launchopts_get_ContentType,
    sys_launchopts_put_ContentType,
};

struct sys_launchopts_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_launchopts_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_launchopts_factory, IActivationFactory),
};

static HRESULT STDMETHODCALLTYPE sys_launchopts_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct sys_launchopts *options;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(options = calloc(1, sizeof(*options)))) return E_OUTOFMEMORY;
    options->ILauncherOptions_iface.lpVtbl = &sys_launchopts_vtbl;
    options->ref = 1;
    *instance = (IInspectable *)&options->ILauncherOptions_iface;
    return S_OK;
}

SYS_DEFINE_FACTORY(sys_launchopts, struct sys_launchopts_factory, sys_launchopts_factory_ifaces,
                   L"Windows.System.LauncherOptions", sys_launchopts_factory_ActivateInstance)

static struct sys_launchopts_factory sys_launchopts_factory_object = { { &sys_launchopts_factory_vtbl }, 1 };
IActivationFactory *sys_launcheroptions_factory = &sys_launchopts_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * Launcher statics
 * ------------------------------------------------------------------------ */
struct sys_launcher_factory
{
    IActivationFactory IActivationFactory_iface;
    ILauncherStatics ILauncherStatics_iface;
    ILauncherStatics2 ILauncherStatics2_iface;
    LONG ref;
};

static const struct iface_entry sys_launcher_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_launcher_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_launcher_factory, ILauncherStatics),
    IFACE_ENTRY(struct sys_launcher_factory, ILauncherStatics2),
};

SYS_DEFINE_FACTORY(sys_launcher, struct sys_launcher_factory, sys_launcher_factory_ifaces,
                   L"Windows.System.Launcher", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_launcher_statics, ILauncherStatics, struct sys_launcher_factory)
SYS_DEFINE_STATICS(sys_launcher_statics2, ILauncherStatics2, struct sys_launcher_factory)

static const WCHAR *sys_uri_text(IUriRuntimeClass *uri, HSTRING *tmp)
{
    *tmp = NULL;
    if (uri && SUCCEEDED(IUriRuntimeClass_get_AbsoluteUri(uri, tmp))) return hstring_wide(*tmp);
    return L"(null)";
}

static HRESULT sys_launcher_false(const char *what, const WCHAR *target, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    uwpshim_log("fixme", "Launcher.%s: %ls not launched (no external launcher), returning FALSE\n", what, target);
    return sys_async_boolean(&IID_IAsyncOperation_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, FALSE, result);
}

static HRESULT STDMETHODCALLTYPE sys_launcher_statics_LaunchFileAsync(ILauncherStatics *iface, IStorageFile *file, void **result)
{
    return sys_launcher_false("LaunchFileAsync", L"file", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics_LaunchFileWithOptionsAsync(ILauncherStatics *iface, IStorageFile *file,
                                                                                 ILauncherOptions *options, void **result)
{
    return sys_launcher_false("LaunchFileWithOptionsAsync", L"file", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics_LaunchUriAsync(ILauncherStatics *iface, IUriRuntimeClass *uri, void **result)
{
    HSTRING tmp;
    HRESULT hr = sys_launcher_false("LaunchUriAsync", sys_uri_text(uri, &tmp), result);
    WindowsDeleteString(tmp);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics_LaunchUriWithOptionsAsync(ILauncherStatics *iface, IUriRuntimeClass *uri,
                                                                                ILauncherOptions *options, void **result)
{
    HSTRING tmp;
    HRESULT hr = sys_launcher_false("LaunchUriWithOptionsAsync", sys_uri_text(uri, &tmp), result);
    WindowsDeleteString(tmp);
    return hr;
}

static const ILauncherStaticsVtbl sys_launcher_statics_vtbl =
{
    sys_launcher_statics_QueryInterface,
    sys_launcher_statics_AddRef,
    sys_launcher_statics_Release,
    sys_launcher_statics_GetIids,
    sys_launcher_statics_GetRuntimeClassName,
    sys_launcher_statics_GetTrustLevel,
    sys_launcher_statics_LaunchFileAsync,
    sys_launcher_statics_LaunchFileWithOptionsAsync,
    sys_launcher_statics_LaunchUriAsync,
    sys_launcher_statics_LaunchUriWithOptionsAsync,
};

static HRESULT sys_launcher_not_supported(const char *what, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    TRACE("%s: NotSupported\n", what);
    return sys_async_enum(&IID_IAsyncOperation_LaunchQuerySupportStatus,
                          L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchQuerySupportStatus>", S_OK,
                          LaunchQuerySupportStatus_NotSupported, result);
}
static HRESULT sys_launcher_notimpl(const char *what, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    uwpshim_log("fixme", "Launcher.%s: returning E_NOTIMPL\n", what);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_LaunchUriForResultsAsync(ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                                ILauncherOptions *options, void **result)
{
    return sys_launcher_notimpl("LaunchUriForResultsAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_LaunchUriForResultsWithDataAsync(ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                                        ILauncherOptions *options, IPropertySet *data, void **result)
{
    return sys_launcher_notimpl("LaunchUriForResultsWithDataAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_LaunchUriWithDataAsync(ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                              ILauncherOptions *options, IPropertySet *data, void **result)
{
    HSTRING tmp;
    HRESULT hr = sys_launcher_false("LaunchUriWithDataAsync", sys_uri_text(uri, &tmp), result);
    WindowsDeleteString(tmp);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_QueryUriSupportAsync(ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                            LaunchQuerySupportType type, void **result)
{
    return sys_launcher_not_supported("QueryUriSupportAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_QueryUriSupportWithPackageFamilyNameAsync(ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                                                 LaunchQuerySupportType type, HSTRING family,
                                                                                                 void **result)
{
    return sys_launcher_not_supported("QueryUriSupportWithPackageFamilyNameAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_QueryFileSupportAsync(ILauncherStatics2 *iface, IStorageFile *file, void **result)
{
    return sys_launcher_not_supported("QueryFileSupportAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_QueryFileSupportWithPackageFamilyNameAsync(ILauncherStatics2 *iface, IStorageFile *file,
                                                                                                  HSTRING family, void **result)
{
    return sys_launcher_not_supported("QueryFileSupportWithPackageFamilyNameAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_FindUriSchemeHandlersAsync(ILauncherStatics2 *iface, HSTRING scheme, void **result)
{
    return sys_launcher_notimpl("FindUriSchemeHandlersAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_FindUriSchemeHandlersWithLaunchUriTypeAsync(ILauncherStatics2 *iface, HSTRING scheme,
                                                                                                   LaunchQuerySupportType type, void **result)
{
    return sys_launcher_notimpl("FindUriSchemeHandlersWithLaunchUriTypeAsync", result);
}
static HRESULT STDMETHODCALLTYPE sys_launcher_statics2_FindFileHandlersAsync(ILauncherStatics2 *iface, HSTRING extension, void **result)
{
    return sys_launcher_notimpl("FindFileHandlersAsync", result);
}

static const ILauncherStatics2Vtbl sys_launcher_statics2_vtbl =
{
    sys_launcher_statics2_QueryInterface,
    sys_launcher_statics2_AddRef,
    sys_launcher_statics2_Release,
    sys_launcher_statics2_GetIids,
    sys_launcher_statics2_GetRuntimeClassName,
    sys_launcher_statics2_GetTrustLevel,
    sys_launcher_statics2_LaunchUriForResultsAsync,
    sys_launcher_statics2_LaunchUriForResultsWithDataAsync,
    sys_launcher_statics2_LaunchUriWithDataAsync,
    sys_launcher_statics2_QueryUriSupportAsync,
    sys_launcher_statics2_QueryUriSupportWithPackageFamilyNameAsync,
    sys_launcher_statics2_QueryFileSupportAsync,
    sys_launcher_statics2_QueryFileSupportWithPackageFamilyNameAsync,
    sys_launcher_statics2_FindUriSchemeHandlersAsync,
    sys_launcher_statics2_FindUriSchemeHandlersWithLaunchUriTypeAsync,
    sys_launcher_statics2_FindFileHandlersAsync,
};

static struct sys_launcher_factory sys_launcher_factory_object =
{
    { &sys_launcher_factory_vtbl },
    { &sys_launcher_statics_vtbl },
    { &sys_launcher_statics2_vtbl },
    1,
};
IActivationFactory *sys_launcher_factory = &sys_launcher_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * SystemNavigationManager (singleton)
 * ------------------------------------------------------------------------ */
struct sys_navmanager
{
    ISystemNavigationManager ISystemNavigationManager_iface;
    ISystemNavigationManager2 ISystemNavigationManager2_iface;
    LONG ref;
    AppViewBackButtonVisibility visibility;
    struct event_list back_requested;
};

static const struct iface_entry sys_navmanager_ifaces[] =
{
    IFACE_ENTRY(struct sys_navmanager, ISystemNavigationManager),
    IFACE_ENTRY(struct sys_navmanager, ISystemNavigationManager2),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_navmanager, ISystemNavigationManager, struct sys_navmanager, sys_navmanager_ifaces,
                            L"Windows.UI.Core.SystemNavigationManager", STATIC_OBJECT_DESTROY)
DEFINE_IINSPECTABLE(sys_navmanager2, ISystemNavigationManager2, struct sys_navmanager, ISystemNavigationManager_iface)

static HRESULT STDMETHODCALLTYPE sys_navmanager_add_BackRequested(ISystemNavigationManager *iface, IUnknown *handler, EventRegistrationToken *token)
{
    TRACE("handler %p\n", handler);
    return event_list_add(&impl_from_ISystemNavigationManager(iface)->back_requested, handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_navmanager_remove_BackRequested(ISystemNavigationManager *iface, EventRegistrationToken token)
{
    return event_list_remove(&impl_from_ISystemNavigationManager(iface)->back_requested, token);
}

static const ISystemNavigationManagerVtbl sys_navmanager_vtbl =
{
    sys_navmanager_QueryInterface,
    sys_navmanager_AddRef,
    sys_navmanager_Release,
    sys_navmanager_GetIids,
    sys_navmanager_GetRuntimeClassName,
    sys_navmanager_GetTrustLevel,
    sys_navmanager_add_BackRequested,
    sys_navmanager_remove_BackRequested,
};

static HRESULT STDMETHODCALLTYPE sys_navmanager2_get_AppViewBackButtonVisibility(ISystemNavigationManager2 *iface, AppViewBackButtonVisibility *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ISystemNavigationManager2(iface)->visibility;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_navmanager2_put_AppViewBackButtonVisibility(ISystemNavigationManager2 *iface, AppViewBackButtonVisibility value)
{
    TRACE("visibility %d\n", value);
    impl_from_ISystemNavigationManager2(iface)->visibility = value;
    return S_OK;
}

static const ISystemNavigationManager2Vtbl sys_navmanager2_vtbl =
{
    sys_navmanager2_QueryInterface,
    sys_navmanager2_AddRef,
    sys_navmanager2_Release,
    sys_navmanager2_GetIids,
    sys_navmanager2_GetRuntimeClassName,
    sys_navmanager2_GetTrustLevel,
    sys_navmanager2_get_AppViewBackButtonVisibility,
    sys_navmanager2_put_AppViewBackButtonVisibility,
};

static struct sys_navmanager sys_navmanager_object =
{
    { &sys_navmanager_vtbl },
    { &sys_navmanager2_vtbl },
    1,
    AppViewBackButtonVisibility_Collapsed,
};

struct sys_navmanager_factory
{
    IActivationFactory IActivationFactory_iface;
    ISystemNavigationManagerStatics ISystemNavigationManagerStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_navmanager_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_navmanager_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_navmanager_factory, ISystemNavigationManagerStatics),
};

SYS_DEFINE_FACTORY(sys_navmanager, struct sys_navmanager_factory, sys_navmanager_factory_ifaces,
                   L"Windows.UI.Core.SystemNavigationManager", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_navmanager_statics, ISystemNavigationManagerStatics, struct sys_navmanager_factory)

static HRESULT STDMETHODCALLTYPE sys_navmanager_statics_GetForCurrentView(ISystemNavigationManagerStatics *iface, ISystemNavigationManager **result)
{
    if (!result) return E_POINTER;
    *result = &sys_navmanager_object.ISystemNavigationManager_iface;
    ISystemNavigationManager_AddRef(*result);
    return S_OK;
}

static const ISystemNavigationManagerStaticsVtbl sys_navmanager_statics_vtbl =
{
    sys_navmanager_statics_QueryInterface,
    sys_navmanager_statics_AddRef,
    sys_navmanager_statics_Release,
    sys_navmanager_statics_GetIids,
    sys_navmanager_statics_GetRuntimeClassName,
    sys_navmanager_statics_GetTrustLevel,
    sys_navmanager_statics_GetForCurrentView,
};

static struct sys_navmanager_factory sys_navmanager_factory_object =
{
    { &sys_navmanager_factory_vtbl },
    { &sys_navmanager_statics_vtbl },
    1,
};
IActivationFactory *sys_sysnavmanager_factory = &sys_navmanager_factory_object.IActivationFactory_iface;
