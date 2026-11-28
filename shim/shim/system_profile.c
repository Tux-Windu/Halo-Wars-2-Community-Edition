/* uwpshim - Windows.System.Profile.AnalyticsInfo, Windows.System.Profile.HardwareIdentification,
 * Windows.System.UserProfile.GlobalizationPreferences. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * AnalyticsVersionInfo (static singleton)
 * ------------------------------------------------------------------------ */
struct sys_versioninfo
{
    IAnalyticsVersionInfo IAnalyticsVersionInfo_iface;
    LONG ref;
};

static const struct iface_entry sys_versioninfo_ifaces[] =
{
    IFACE_ENTRY(struct sys_versioninfo, IAnalyticsVersionInfo),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_versioninfo, IAnalyticsVersionInfo, struct sys_versioninfo, sys_versioninfo_ifaces,
                            L"Windows.System.Profile.AnalyticsVersionInfo", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE sys_versioninfo_get_DeviceFamily(IAnalyticsVersionInfo *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(L"Windows.Desktop", value);
}
static HRESULT STDMETHODCALLTYPE sys_versioninfo_get_DeviceFamilyVersion(IAnalyticsVersionInfo *iface, HSTRING *value)
{
    /* (10 << 48) | (0 << 32) | (14393 << 16) | 0 = Windows 10 1607 */
    static const UINT64 version = ((UINT64)10 << 48) | ((UINT64)14393 << 16);
    WCHAR buf[32];

    if (!value) return E_POINTER;
    *value = NULL;
    swprintf(buf, ARRAY_SIZE(buf), L"%llu", (unsigned long long)version);
    return hstring_from_wide(buf, value);
}

static const IAnalyticsVersionInfoVtbl sys_versioninfo_vtbl =
{
    sys_versioninfo_QueryInterface,
    sys_versioninfo_AddRef,
    sys_versioninfo_Release,
    sys_versioninfo_GetIids,
    sys_versioninfo_GetRuntimeClassName,
    sys_versioninfo_GetTrustLevel,
    sys_versioninfo_get_DeviceFamily,
    sys_versioninfo_get_DeviceFamilyVersion,
};

static struct sys_versioninfo sys_versioninfo_object = { { &sys_versioninfo_vtbl }, 1 };

/* --- AnalyticsInfo factory: IActivationFactory + IAnalyticsInfoStatics --- */
struct sys_analytics_factory
{
    IActivationFactory IActivationFactory_iface;
    IAnalyticsInfoStatics IAnalyticsInfoStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_analytics_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_analytics_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_analytics_factory, IAnalyticsInfoStatics),
};

SYS_DEFINE_FACTORY(sys_analytics, struct sys_analytics_factory, sys_analytics_factory_ifaces,
                   L"Windows.System.Profile.AnalyticsInfo", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_analytics_statics, IAnalyticsInfoStatics, struct sys_analytics_factory)

static HRESULT STDMETHODCALLTYPE sys_analytics_statics_get_VersionInfo(IAnalyticsInfoStatics *iface, IAnalyticsVersionInfo **value)
{
    if (!value) return E_POINTER;
    *value = &sys_versioninfo_object.IAnalyticsVersionInfo_iface;
    IAnalyticsVersionInfo_AddRef(*value);
    TRACE("-> %p\n", *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_analytics_statics_get_DeviceForm(IAnalyticsInfoStatics *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(L"Desktop", value);
}

static const IAnalyticsInfoStaticsVtbl sys_analytics_statics_vtbl =
{
    sys_analytics_statics_QueryInterface,
    sys_analytics_statics_AddRef,
    sys_analytics_statics_Release,
    sys_analytics_statics_GetIids,
    sys_analytics_statics_GetRuntimeClassName,
    sys_analytics_statics_GetTrustLevel,
    sys_analytics_statics_get_VersionInfo,
    sys_analytics_statics_get_DeviceForm,
};

static struct sys_analytics_factory sys_analytics_factory_object =
{
    { &sys_analytics_factory_vtbl },
    { &sys_analytics_statics_vtbl },
    1,
};
IActivationFactory *sys_analyticsinfo_factory = &sys_analytics_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * HardwareToken
 * ------------------------------------------------------------------------ */
struct sys_hwtoken
{
    IHardwareToken IHardwareToken_iface;
    LONG ref;
    IBuffer *id;
    IBuffer *signature;
    IBuffer *certificate;
};

static const struct iface_entry sys_hwtoken_ifaces[] =
{
    IFACE_ENTRY(struct sys_hwtoken, IHardwareToken),
};

static void sys_hwtoken_destroy(struct sys_hwtoken *token)
{
    if (token->id) IBuffer_Release(token->id);
    if (token->signature) IBuffer_Release(token->signature);
    if (token->certificate) IBuffer_Release(token->certificate);
    free(token);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_hwtoken, IHardwareToken, struct sys_hwtoken, sys_hwtoken_ifaces,
                            L"Windows.System.Profile.HardwareToken", sys_hwtoken_destroy)

static HRESULT sys_hwtoken_buffer(IBuffer *buffer, IBuffer **value)
{
    if (!value) return E_POINTER;
    *value = buffer;
    if (buffer) IBuffer_AddRef(buffer);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_hwtoken_get_Id(IHardwareToken *iface, IBuffer **value)
{
    return sys_hwtoken_buffer(impl_from_IHardwareToken(iface)->id, value);
}
static HRESULT STDMETHODCALLTYPE sys_hwtoken_get_Signature(IHardwareToken *iface, IBuffer **value)
{
    return sys_hwtoken_buffer(impl_from_IHardwareToken(iface)->signature, value);
}
static HRESULT STDMETHODCALLTYPE sys_hwtoken_get_Certificate(IHardwareToken *iface, IBuffer **value)
{
    return sys_hwtoken_buffer(impl_from_IHardwareToken(iface)->certificate, value);
}

static const IHardwareTokenVtbl sys_hwtoken_vtbl =
{
    sys_hwtoken_QueryInterface,
    sys_hwtoken_AddRef,
    sys_hwtoken_Release,
    sys_hwtoken_GetIids,
    sys_hwtoken_GetRuntimeClassName,
    sys_hwtoken_GetTrustLevel,
    sys_hwtoken_get_Id,
    sys_hwtoken_get_Signature,
    sys_hwtoken_get_Certificate,
};

/* --- HardwareIdentification factory: IActivationFactory + IHardwareIdentificationStatics --- */
struct sys_hwid_factory
{
    IActivationFactory IActivationFactory_iface;
    IHardwareIdentificationStatics IHardwareIdentificationStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_hwid_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_hwid_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_hwid_factory, IHardwareIdentificationStatics),
};

SYS_DEFINE_FACTORY(sys_hwid, struct sys_hwid_factory, sys_hwid_factory_ifaces,
                   L"Windows.System.Profile.HardwareIdentification", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_hwid_statics, IHardwareIdentificationStatics, struct sys_hwid_factory)

static HRESULT STDMETHODCALLTYPE sys_hwid_statics_GetPackageSpecificToken(IHardwareIdentificationStatics *iface, IBuffer *nonce,
                                                                          IHardwareToken **result)
{
    struct sys_hwtoken *token;
    WCHAR computer[MAX_COMPUTERNAME_LENGTH + 1 + 64];
    DWORD len = ARRAY_SIZE(computer);
    BYTE digest[32];
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!(token = calloc(1, sizeof(*token)))) return E_OUTOFMEMORY;
    token->IHardwareToken_iface.lpVtbl = &sys_hwtoken_vtbl;
    token->ref = 1;

    /* 32 stable pseudo-random bytes derived from the computer name (and the
     * package name, so different apps get different ids like on Windows) */
    if (!GetComputerNameW(computer, &len)) wcscpy(computer, L"WINE");
    wcscat(computer, L"|uwpshim-hwid|");
    {
        const WCHAR *package = sys_package_name();
        size_t total = wcslen(computer) + wcslen(package);
        WCHAR *input = malloc((total + 1) * sizeof(WCHAR));
        if (!input)
        {
            sys_hwtoken_destroy(token);
            return E_OUTOFMEMORY;
        }
        wcscpy(input, computer);
        wcscat(input, package);
        sys_sha256(input, total * sizeof(WCHAR), digest);
        free(input);
    }
    if (FAILED(hr = sys_buffer_create(digest, sizeof(digest), &token->id))
        || FAILED(hr = sys_buffer_create(NULL, 0, &token->signature))
        || FAILED(hr = sys_buffer_create(NULL, 0, &token->certificate)))
    {
        sys_hwtoken_destroy(token);
        return hr;
    }
    TRACE("nonce %p -> token %p (id %02x%02x%02x%02x...)\n", nonce, token, digest[0], digest[1], digest[2], digest[3]);
    *result = &token->IHardwareToken_iface;
    return S_OK;
}

static const IHardwareIdentificationStaticsVtbl sys_hwid_statics_vtbl =
{
    sys_hwid_statics_QueryInterface,
    sys_hwid_statics_AddRef,
    sys_hwid_statics_Release,
    sys_hwid_statics_GetIids,
    sys_hwid_statics_GetRuntimeClassName,
    sys_hwid_statics_GetTrustLevel,
    sys_hwid_statics_GetPackageSpecificToken,
};

static struct sys_hwid_factory sys_hwid_factory_object =
{
    { &sys_hwid_factory_vtbl },
    { &sys_hwid_statics_vtbl },
    1,
};
IActivationFactory *sys_hardwareid_factory = &sys_hwid_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * GlobalizationPreferences
 * ------------------------------------------------------------------------ */
struct sys_globprefs_factory
{
    IActivationFactory IActivationFactory_iface;
    IGlobalizationPreferencesStatics IGlobalizationPreferencesStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_globprefs_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_globprefs_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_globprefs_factory, IGlobalizationPreferencesStatics),
};

SYS_DEFINE_FACTORY(sys_globprefs, struct sys_globprefs_factory, sys_globprefs_factory_ifaces,
                   L"Windows.System.UserProfile.GlobalizationPreferences", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_globprefs_statics, IGlobalizationPreferencesStatics, struct sys_globprefs_factory)

/* user locale name, "en-US" when unavailable */
static const WCHAR *sys_user_locale(WCHAR buf[LOCALE_NAME_MAX_LENGTH])
{
    if (!GetUserDefaultLocaleName(buf, LOCALE_NAME_MAX_LENGTH) || !buf[0] || !wcscmp(buf, L"")) wcscpy(buf, L"en-US");
    return buf;
}

static HRESULT sys_globprefs_single(const WCHAR *item, IVectorView_HSTRING **value)
{
    const WCHAR *items[1] = { item };
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_string_vector_create(items, 1, FALSE, (IVector_HSTRING **)value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_Calendars(IGlobalizationPreferencesStatics *iface, IVectorView_HSTRING **value)
{
    return sys_globprefs_single(L"GregorianCalendar", value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_Clocks(IGlobalizationPreferencesStatics *iface, IVectorView_HSTRING **value)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], format[16];
    const WCHAR *clock = L"24HourClock";

    sys_user_locale(locale);
    if (GetLocaleInfoEx(locale, LOCALE_STIMEFORMAT, format, ARRAY_SIZE(format)) && wcschr(format, 'h'))
        clock = L"12HourClock";
    return sys_globprefs_single(clock, value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_Currencies(IGlobalizationPreferencesStatics *iface, IVectorView_HSTRING **value)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], currency[16];

    sys_user_locale(locale);
    if (!GetLocaleInfoEx(locale, LOCALE_SINTLSYMBOL, currency, ARRAY_SIZE(currency)) || !currency[0]) wcscpy(currency, L"USD");
    return sys_globprefs_single(currency, value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_Languages(IGlobalizationPreferencesStatics *iface, IVectorView_HSTRING **value)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    return sys_globprefs_single(sys_user_locale(locale), value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_HomeGeographicRegion(IGlobalizationPreferencesStatics *iface, HSTRING *value)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], region[16];

    if (!value) return E_POINTER;
    *value = NULL;
    sys_user_locale(locale);
    if (!GetLocaleInfoEx(locale, LOCALE_SISO3166CTRYNAME, region, ARRAY_SIZE(region)) || !region[0]) wcscpy(region, L"US");
    return hstring_from_wide(region, value);
}
static HRESULT STDMETHODCALLTYPE sys_globprefs_statics_get_WeekStartsOn(IGlobalizationPreferencesStatics *iface, DayOfWeek *value)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], first[4];

    if (!value) return E_POINTER;
    *value = DayOfWeek_Sunday;
    sys_user_locale(locale);
    /* LOCALE_IFIRSTDAYOFWEEK: 0 = Monday ... 6 = Sunday */
    if (GetLocaleInfoEx(locale, LOCALE_IFIRSTDAYOFWEEK, first, ARRAY_SIZE(first)) && first[0] >= '0' && first[0] <= '6')
        *value = (DayOfWeek)((first[0] - '0' + 1) % 7);
    return S_OK;
}

static const IGlobalizationPreferencesStaticsVtbl sys_globprefs_statics_vtbl =
{
    sys_globprefs_statics_QueryInterface,
    sys_globprefs_statics_AddRef,
    sys_globprefs_statics_Release,
    sys_globprefs_statics_GetIids,
    sys_globprefs_statics_GetRuntimeClassName,
    sys_globprefs_statics_GetTrustLevel,
    sys_globprefs_statics_get_Calendars,
    sys_globprefs_statics_get_Clocks,
    sys_globprefs_statics_get_Currencies,
    sys_globprefs_statics_get_Languages,
    sys_globprefs_statics_get_HomeGeographicRegion,
    sys_globprefs_statics_get_WeekStartsOn,
};

static struct sys_globprefs_factory sys_globprefs_factory_object =
{
    { &sys_globprefs_factory_vtbl },
    { &sys_globprefs_statics_vtbl },
    1,
};
IActivationFactory *sys_globalizationprefs_factory = &sys_globprefs_factory_object.IActivationFactory_iface;
