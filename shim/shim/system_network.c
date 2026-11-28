/* uwpshim - Windows.Networking.Connectivity.NetworkInformation (+ ConnectionProfile,
 * ConnectionCost) and Windows.Networking.HostName.
 *
 * One fake "Ethernet" profile with InternetAccess; UWPSHIM_OFFLINE=1 makes
 * GetInternetConnectionProfile return NULL and the profile list empty. */

#include "system_private.h"

static const struct sys_vector_type sys_vector_type_lanidentifier =
{
    NULL, &IID_IVectorView_LanIdentifier, &IID_IIterable_LanIdentifier, &IID_IIterator_LanIdentifier,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Networking.Connectivity.LanIdentifier>",
};

static BOOL sys_network_offline(void)
{
    return sys_env_set(L"UWPSHIM_OFFLINE");
}

/* ------------------------------------------------------------------------
 * ConnectionCost (static singleton)
 * ------------------------------------------------------------------------ */
struct sys_conncost
{
    IConnectionCost IConnectionCost_iface;
    IConnectionCost2 IConnectionCost2_iface;
    LONG ref;
};

static const struct iface_entry sys_conncost_ifaces[] =
{
    IFACE_ENTRY(struct sys_conncost, IConnectionCost),
    IFACE_ENTRY(struct sys_conncost, IConnectionCost2),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_conncost, IConnectionCost, struct sys_conncost, sys_conncost_ifaces,
                            L"Windows.Networking.Connectivity.ConnectionCost", STATIC_OBJECT_DESTROY)
DEFINE_IINSPECTABLE(sys_conncost2, IConnectionCost2, struct sys_conncost, IConnectionCost_iface)

static HRESULT STDMETHODCALLTYPE sys_conncost_get_NetworkCostType(IConnectionCost *iface, NetworkCostType *value)
{
    if (!value) return E_POINTER;
    *value = NetworkCostType_Unrestricted;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_conncost_get_Roaming(IConnectionCost *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_conncost_get_OverDataLimit(IConnectionCost *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_conncost_get_ApproachingDataLimit(IConnectionCost *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IConnectionCostVtbl sys_conncost_vtbl =
{
    sys_conncost_QueryInterface,
    sys_conncost_AddRef,
    sys_conncost_Release,
    sys_conncost_GetIids,
    sys_conncost_GetRuntimeClassName,
    sys_conncost_GetTrustLevel,
    sys_conncost_get_NetworkCostType,
    sys_conncost_get_Roaming,
    sys_conncost_get_OverDataLimit,
    sys_conncost_get_ApproachingDataLimit,
};

static HRESULT STDMETHODCALLTYPE sys_conncost2_get_BackgroundDataUsageRestricted(IConnectionCost2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IConnectionCost2Vtbl sys_conncost2_vtbl =
{
    sys_conncost2_QueryInterface,
    sys_conncost2_AddRef,
    sys_conncost2_Release,
    sys_conncost2_GetIids,
    sys_conncost2_GetRuntimeClassName,
    sys_conncost2_GetTrustLevel,
    sys_conncost2_get_BackgroundDataUsageRestricted,
};

static struct sys_conncost sys_conncost_object = { { &sys_conncost_vtbl }, { &sys_conncost2_vtbl }, 1 };

/* ------------------------------------------------------------------------
 * ConnectionProfile (static singleton "Ethernet")
 * ------------------------------------------------------------------------ */
struct sys_connprofile
{
    IConnectionProfile IConnectionProfile_iface;
    IConnectionProfile2 IConnectionProfile2_iface;
    IConnectionProfile3 IConnectionProfile3_iface;
    LONG ref;
};

static const struct iface_entry sys_connprofile_ifaces[] =
{
    IFACE_ENTRY(struct sys_connprofile, IConnectionProfile),
    IFACE_ENTRY(struct sys_connprofile, IConnectionProfile2),
    IFACE_ENTRY(struct sys_connprofile, IConnectionProfile3),
};

DEFINE_PRIMARY_IINSPECTABLE(sys_connprofile, IConnectionProfile, struct sys_connprofile, sys_connprofile_ifaces,
                            L"Windows.Networking.Connectivity.ConnectionProfile", STATIC_OBJECT_DESTROY)
DEFINE_IINSPECTABLE(sys_connprofile2, IConnectionProfile2, struct sys_connprofile, IConnectionProfile_iface)
DEFINE_IINSPECTABLE(sys_connprofile3, IConnectionProfile3, struct sys_connprofile, IConnectionProfile_iface)

static HRESULT STDMETHODCALLTYPE sys_connprofile_get_ProfileName(IConnectionProfile *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(L"Ethernet", value);
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetNetworkConnectivityLevel(IConnectionProfile *iface, NetworkConnectivityLevel *result)
{
    if (!result) return E_POINTER;
    *result = sys_network_offline() ? NetworkConnectivityLevel_None : NetworkConnectivityLevel_InternetAccess;
    TRACE("-> %d\n", *result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetNetworkNames(IConnectionProfile *iface, IVectorView_HSTRING **result)
{
    const WCHAR *names[1] = { L"Ethernet" };
    if (!result) return E_POINTER;
    *result = NULL;
    return sys_string_vector_create(names, 1, FALSE, (IVector_HSTRING **)result);
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetConnectionCost(IConnectionProfile *iface, IConnectionCost **result)
{
    if (!result) return E_POINTER;
    *result = &sys_conncost_object.IConnectionCost_iface;
    IConnectionCost_AddRef(*result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetDataPlanStatus(IConnectionProfile *iface, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_get_NetworkAdapter(IConnectionProfile *iface, INetworkAdapter **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetLocalUsage(IConnectionProfile *iface, DateTime start, DateTime end, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_GetLocalUsagePerRoamingStates(IConnectionProfile *iface, DateTime start, DateTime end,
                                                                               RoamingStates states, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile_get_NetworkSecuritySettings(IConnectionProfile *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IConnectionProfileVtbl sys_connprofile_vtbl =
{
    sys_connprofile_QueryInterface,
    sys_connprofile_AddRef,
    sys_connprofile_Release,
    sys_connprofile_GetIids,
    sys_connprofile_GetRuntimeClassName,
    sys_connprofile_GetTrustLevel,
    sys_connprofile_get_ProfileName,
    sys_connprofile_GetNetworkConnectivityLevel,
    sys_connprofile_GetNetworkNames,
    sys_connprofile_GetConnectionCost,
    sys_connprofile_GetDataPlanStatus,
    sys_connprofile_get_NetworkAdapter,
    sys_connprofile_GetLocalUsage,
    sys_connprofile_GetLocalUsagePerRoamingStates,
    sys_connprofile_get_NetworkSecuritySettings,
};

static HRESULT STDMETHODCALLTYPE sys_connprofile2_IsWwanConnectionProfile(IConnectionProfile2 *iface, boolean *result)
{
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_IsWlanConnectionProfile(IConnectionProfile2 *iface, boolean *result)
{
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_get_WwanConnectionProfileDetails(IConnectionProfile2 *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL; /* not a WWAN profile */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_get_WlanConnectionProfileDetails(IConnectionProfile2 *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL; /* not a WLAN profile */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_get_ServiceProviderGuid(IConnectionProfile2 *iface, IReference_GUID **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_GetSignalBars(IConnectionProfile2 *iface, IReference_BYTE **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_GetDomainConnectivityLevel(IConnectionProfile2 *iface, DomainConnectivityLevel *result)
{
    if (!result) return E_POINTER;
    *result = DomainConnectivityLevel_None;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_GetNetworkUsageAsync(IConnectionProfile2 *iface, DateTime start, DateTime end,
                                                                       DataUsageGranularity granularity, NetworkUsageStates states,
                                                                       void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_connprofile2_GetConnectivityIntervalsAsync(IConnectionProfile2 *iface, DateTime start, DateTime end,
                                                                                NetworkUsageStates states, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IConnectionProfile2Vtbl sys_connprofile2_vtbl =
{
    sys_connprofile2_QueryInterface,
    sys_connprofile2_AddRef,
    sys_connprofile2_Release,
    sys_connprofile2_GetIids,
    sys_connprofile2_GetRuntimeClassName,
    sys_connprofile2_GetTrustLevel,
    sys_connprofile2_IsWwanConnectionProfile,
    sys_connprofile2_IsWlanConnectionProfile,
    sys_connprofile2_get_WwanConnectionProfileDetails,
    sys_connprofile2_get_WlanConnectionProfileDetails,
    sys_connprofile2_get_ServiceProviderGuid,
    sys_connprofile2_GetSignalBars,
    sys_connprofile2_GetDomainConnectivityLevel,
    sys_connprofile2_GetNetworkUsageAsync,
    sys_connprofile2_GetConnectivityIntervalsAsync,
};

static HRESULT STDMETHODCALLTYPE sys_connprofile3_GetAttributedNetworkUsageAsync(IConnectionProfile3 *iface, DateTime start, DateTime end,
                                                                                 NetworkUsageStates states, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IConnectionProfile3Vtbl sys_connprofile3_vtbl =
{
    sys_connprofile3_QueryInterface,
    sys_connprofile3_AddRef,
    sys_connprofile3_Release,
    sys_connprofile3_GetIids,
    sys_connprofile3_GetRuntimeClassName,
    sys_connprofile3_GetTrustLevel,
    sys_connprofile3_GetAttributedNetworkUsageAsync,
};

static struct sys_connprofile sys_connprofile_object =
{
    { &sys_connprofile_vtbl },
    { &sys_connprofile2_vtbl },
    { &sys_connprofile3_vtbl },
    1,
};

/* ------------------------------------------------------------------------
 * HostName
 * ------------------------------------------------------------------------ */
struct sys_hostname
{
    IHostName IHostName_iface;
    IStringable IStringable_iface;
    LONG ref;
    HSTRING raw;
    HSTRING canonical;
    HostNameType type;
};

static const struct iface_entry sys_hostname_ifaces[] =
{
    IFACE_ENTRY(struct sys_hostname, IHostName),
    IFACE_ENTRY(struct sys_hostname, IStringable),
};

static void sys_hostname_destroy(struct sys_hostname *host)
{
    WindowsDeleteString(host->raw);
    WindowsDeleteString(host->canonical);
    free(host);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_hostname, IHostName, struct sys_hostname, sys_hostname_ifaces,
                            L"Windows.Networking.HostName", sys_hostname_destroy)
DEFINE_IINSPECTABLE(sys_hostname_stringable, IStringable, struct sys_hostname, IHostName_iface)

static BOOL sys_is_ipv4(const WCHAR *s)
{
    int parts = 0;
    while (*s)
    {
        unsigned int value = 0;
        int digits = 0;
        while (*s >= '0' && *s <= '9' && digits < 4)
        {
            value = value * 10 + (*s - '0');
            s++;
            digits++;
        }
        if (!digits || value > 255) return FALSE;
        parts++;
        if (*s == '.') s++;
        else if (*s) return FALSE;
    }
    return parts == 4;
}

static BOOL sys_is_ipv6(const WCHAR *s)
{
    int colons = 0, groups = 0, digits = 0;
    BOOL double_colon = FALSE;

    if (*s == '[')
    {
        const WCHAR *close = wcschr(s, ']');
        if (!close || close[1]) return FALSE;
        s++;
    }
    for (; *s && *s != ']' && *s != '%'; s++)
    {
        if (*s == ':')
        {
            colons++;
            if (s[1] == ':')
            {
                if (double_colon) return FALSE;
                double_colon = TRUE;
            }
            if (digits) groups++;
            digits = 0;
        }
        else if (iswxdigit(*s))
        {
            if (++digits > 4) return FALSE;
        }
        else if (*s == '.')
        {
            /* embedded IPv4 tail: accept if what follows is a dotted quad */
            const WCHAR *start = s;
            while (start > s - 4 && start[-1] >= '0' && start[-1] <= '9') start--;
            return colons >= 2 && sys_is_ipv4(start);
        }
        else return FALSE;
    }
    if (digits) groups++;
    return colons >= 2 && colons <= 7 && (double_colon ? groups <= 7 : groups == 8);
}

static HRESULT STDMETHODCALLTYPE sys_hostname_get_IPInformation(IHostName *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_hostname_get_RawName(IHostName *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IHostName(iface)->raw, value);
}
static HRESULT STDMETHODCALLTYPE sys_hostname_get_DisplayName(IHostName *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IHostName(iface)->canonical, value);
}
static HRESULT STDMETHODCALLTYPE sys_hostname_get_CanonicalName(IHostName *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IHostName(iface)->canonical, value);
}
static HRESULT STDMETHODCALLTYPE sys_hostname_get_Type(IHostName *iface, HostNameType *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IHostName(iface)->type;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_hostname_IsEqual(IHostName *iface, IHostName *other, boolean *result)
{
    struct sys_hostname *host = impl_from_IHostName(iface);
    HSTRING name = NULL;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = FALSE;
    if (!other) return E_INVALIDARG;
    if (FAILED(hr = IHostName_get_CanonicalName(other, &name))) return hr;
    *result = !_wcsicmp(hstring_wide(host->canonical), hstring_wide(name));
    WindowsDeleteString(name);
    return S_OK;
}

static const IHostNameVtbl sys_hostname_vtbl =
{
    sys_hostname_QueryInterface,
    sys_hostname_AddRef,
    sys_hostname_Release,
    sys_hostname_GetIids,
    sys_hostname_GetRuntimeClassName,
    sys_hostname_GetTrustLevel,
    sys_hostname_get_IPInformation,
    sys_hostname_get_RawName,
    sys_hostname_get_DisplayName,
    sys_hostname_get_CanonicalName,
    sys_hostname_get_Type,
    sys_hostname_IsEqual,
};

static HRESULT STDMETHODCALLTYPE sys_hostname_stringable_ToString(IStringable *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IStringable(iface)->canonical, value);
}

static const IStringableVtbl sys_hostname_stringable_vtbl =
{
    sys_hostname_stringable_QueryInterface,
    sys_hostname_stringable_AddRef,
    sys_hostname_stringable_Release,
    sys_hostname_stringable_GetIids,
    sys_hostname_stringable_GetRuntimeClassName,
    sys_hostname_stringable_GetTrustLevel,
    sys_hostname_stringable_ToString,
};

static HRESULT sys_hostname_create(const WCHAR *name, IHostName **out)
{
    struct sys_hostname *host;
    HRESULT hr;
    size_t len;

    *out = NULL;
    if (!name || !*name) return E_INVALIDARG;
    if (!(host = calloc(1, sizeof(*host)))) return E_OUTOFMEMORY;
    host->IHostName_iface.lpVtbl = &sys_hostname_vtbl;
    host->IStringable_iface.lpVtbl = &sys_hostname_stringable_vtbl;
    host->ref = 1;
    if (FAILED(hr = hstring_from_wide(name, &host->raw)))
    {
        sys_hostname_destroy(host);
        return hr;
    }
    if (sys_is_ipv4(name)) host->type = HostNameType_Ipv4;
    else if (sys_is_ipv6(name)) host->type = HostNameType_Ipv6;
    else host->type = HostNameType_DomainName;
    /* canonical form: IPv6 without brackets, names in lower case */
    len = wcslen(name);
    if (host->type == HostNameType_Ipv6 && name[0] == '[' && name[len - 1] == ']')
        hr = WindowsCreateString(name + 1, (UINT32)(len - 2), &host->canonical);
    else
    {
        WCHAR *lower = sys_wide_dup(name);
        if (!lower) hr = E_OUTOFMEMORY;
        else
        {
            if (host->type == HostNameType_DomainName) _wcslwr(lower);
            hr = hstring_from_wide(lower, &host->canonical);
            free(lower);
        }
    }
    if (FAILED(hr))
    {
        sys_hostname_destroy(host);
        return hr;
    }
    TRACE("%ls -> %p, type %d\n", name, host, host->type);
    *out = &host->IHostName_iface;
    return S_OK;
}

/* --- HostName factory: IActivationFactory + IHostNameFactory + IHostNameStatics --- */
struct sys_hostname_factory
{
    IActivationFactory IActivationFactory_iface;
    IHostNameFactory IHostNameFactory_iface;
    IHostNameStatics IHostNameStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_hostname_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_hostname_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_hostname_factory, IHostNameFactory),
    IFACE_ENTRY(struct sys_hostname_factory, IHostNameStatics),
};

SYS_DEFINE_FACTORY(sys_hostname, struct sys_hostname_factory, sys_hostname_factory_ifaces,
                   L"Windows.Networking.HostName", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_hostname_fac, IHostNameFactory, struct sys_hostname_factory)
SYS_DEFINE_STATICS(sys_hostname_statics, IHostNameStatics, struct sys_hostname_factory)

static HRESULT STDMETHODCALLTYPE sys_hostname_fac_CreateHostName(IHostNameFactory *iface, HSTRING name, IHostName **result)
{
    if (!result) return E_POINTER;
    return sys_hostname_create(hstring_wide(name), result);
}

static const IHostNameFactoryVtbl sys_hostname_fac_vtbl =
{
    sys_hostname_fac_QueryInterface,
    sys_hostname_fac_AddRef,
    sys_hostname_fac_Release,
    sys_hostname_fac_GetIids,
    sys_hostname_fac_GetRuntimeClassName,
    sys_hostname_fac_GetTrustLevel,
    sys_hostname_fac_CreateHostName,
};

static HRESULT STDMETHODCALLTYPE sys_hostname_statics_Compare(IHostNameStatics *iface, HSTRING value1, HSTRING value2, INT32 *result)
{
    int order;
    if (!result) return E_POINTER;
    order = _wcsicmp(hstring_wide(value1), hstring_wide(value2));
    *result = order < 0 ? -1 : order > 0 ? 1 : 0;
    return S_OK;
}

static const IHostNameStaticsVtbl sys_hostname_statics_vtbl =
{
    sys_hostname_statics_QueryInterface,
    sys_hostname_statics_AddRef,
    sys_hostname_statics_Release,
    sys_hostname_statics_GetIids,
    sys_hostname_statics_GetRuntimeClassName,
    sys_hostname_statics_GetTrustLevel,
    sys_hostname_statics_Compare,
};

static struct sys_hostname_factory sys_hostname_factory_object =
{
    { &sys_hostname_factory_vtbl },
    { &sys_hostname_fac_vtbl },
    { &sys_hostname_statics_vtbl },
    1,
};
IActivationFactory *sys_hostname_factory = &sys_hostname_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * NetworkInformation factory: IActivationFactory + INetworkInformationStatics(2)
 * ------------------------------------------------------------------------ */
struct sys_netinfo_factory
{
    IActivationFactory IActivationFactory_iface;
    INetworkInformationStatics INetworkInformationStatics_iface;
    INetworkInformationStatics2 INetworkInformationStatics2_iface;
    LONG ref;
    struct event_list status_changed;
};

static const struct iface_entry sys_netinfo_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_netinfo_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_netinfo_factory, INetworkInformationStatics),
    IFACE_ENTRY(struct sys_netinfo_factory, INetworkInformationStatics2),
};

SYS_DEFINE_FACTORY(sys_netinfo, struct sys_netinfo_factory, sys_netinfo_factory_ifaces,
                   L"Windows.Networking.Connectivity.NetworkInformation", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_netinfo_statics, INetworkInformationStatics, struct sys_netinfo_factory)
SYS_DEFINE_STATICS(sys_netinfo_statics2, INetworkInformationStatics2, struct sys_netinfo_factory)

static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetConnectionProfiles(INetworkInformationStatics *iface, ISysVectorView **result)
{
    IUnknown *profile = (IUnknown *)&sys_connprofile_object.IConnectionProfile_iface;
    ISysVector *vector;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    hr = sys_vector_create(&sys_vector_type_connectionprofile, &profile, sys_network_offline() ? 0 : 1, &vector);
    if (FAILED(hr)) return hr;
    *result = (ISysVectorView *)vector;
    TRACE("-> %p\n", *result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetInternetConnectionProfile(INetworkInformationStatics *iface, IConnectionProfile **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    if (sys_network_offline())
    {
        TRACE("UWPSHIM_OFFLINE set, returning NULL profile\n");
        return S_OK;
    }
    *result = &sys_connprofile_object.IConnectionProfile_iface;
    IConnectionProfile_AddRef(*result);
    TRACE("-> %p\n", *result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetLanIdentifiers(INetworkInformationStatics *iface, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return sys_vector_create(&sys_vector_type_lanidentifier, NULL, 0, (ISysVector **)result);
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetHostNames(INetworkInformationStatics *iface, ISysVectorView **result)
{
    WCHAR computer[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(computer);
    IHostName *host;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!GetComputerNameW(computer, &len)) wcscpy(computer, L"localhost");
    if (FAILED(hr = sys_hostname_create(computer, &host))) return hr;
    hr = sys_vector_create(&sys_vector_type_hostname, (IUnknown **)&host, 1, (ISysVector **)result);
    IHostName_Release(host);
    TRACE("-> %p (%ls)\n", *result, computer);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetProxyConfigurationAsync(INetworkInformationStatics *iface, IUriRuntimeClass *uri, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_GetSortedEndpointPairs(INetworkInformationStatics *iface, IUnknown *list,
                                                                            HostNameSortOptions options, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_add_NetworkStatusChanged(INetworkInformationStatics *iface,
                                                                              INetworkStatusChangedEventHandler *handler,
                                                                              EventRegistrationToken *token)
{
    struct sys_netinfo_factory *factory = sys_netinfo_statics_impl(iface);
    TRACE("handler %p\n", handler);
    return event_list_add(&factory->status_changed, (IUnknown *)handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_netinfo_statics_remove_NetworkStatusChanged(INetworkInformationStatics *iface, EventRegistrationToken token)
{
    struct sys_netinfo_factory *factory = sys_netinfo_statics_impl(iface);
    return event_list_remove(&factory->status_changed, token);
}

static const INetworkInformationStaticsVtbl sys_netinfo_statics_vtbl =
{
    sys_netinfo_statics_QueryInterface,
    sys_netinfo_statics_AddRef,
    sys_netinfo_statics_Release,
    sys_netinfo_statics_GetIids,
    sys_netinfo_statics_GetRuntimeClassName,
    sys_netinfo_statics_GetTrustLevel,
    sys_netinfo_statics_GetConnectionProfiles,
    sys_netinfo_statics_GetInternetConnectionProfile,
    sys_netinfo_statics_GetLanIdentifiers,
    sys_netinfo_statics_GetHostNames,
    sys_netinfo_statics_GetProxyConfigurationAsync,
    sys_netinfo_statics_GetSortedEndpointPairs,
    sys_netinfo_statics_add_NetworkStatusChanged,
    sys_netinfo_statics_remove_NetworkStatusChanged,
};

static HRESULT STDMETHODCALLTYPE sys_netinfo_statics2_FindConnectionProfilesAsync(INetworkInformationStatics2 *iface, IUnknown *filter, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const INetworkInformationStatics2Vtbl sys_netinfo_statics2_vtbl =
{
    sys_netinfo_statics2_QueryInterface,
    sys_netinfo_statics2_AddRef,
    sys_netinfo_statics2_Release,
    sys_netinfo_statics2_GetIids,
    sys_netinfo_statics2_GetRuntimeClassName,
    sys_netinfo_statics2_GetTrustLevel,
    sys_netinfo_statics2_FindConnectionProfilesAsync,
};

static struct sys_netinfo_factory sys_netinfo_factory_object =
{
    { &sys_netinfo_factory_vtbl },
    { &sys_netinfo_statics_vtbl },
    { &sys_netinfo_statics2_vtbl },
    1,
};
IActivationFactory *sys_networkinfo_factory = &sys_netinfo_factory_object.IActivationFactory_iface;
