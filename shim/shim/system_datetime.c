/* uwpshim - Windows.Globalization.DateTimeFormatting.DateTimeFormatter.
 *
 * The format template ("shortdate", "longtime", "month day", "{year.full}-{month.integer}"...)
 * is reduced to the set of components it mentions; Format() converts the
 * DateTime (100 ns since 1601 UTC) to local time and renders the components
 * with GetDateFormatEx / GetTimeFormatEx for the formatter's language. */

#include "system_private.h"

enum sys_dt_component
{
    DT_SHORTDATE = 1 << 0, DT_LONGDATE = 1 << 1, DT_SHORTTIME = 1 << 2, DT_LONGTIME = 1 << 3,
    DT_YEAR_FULL = 1 << 4, DT_YEAR_ABBR = 1 << 5,
    DT_MONTH_FULL = 1 << 6, DT_MONTH_ABBR = 1 << 7, DT_MONTH_NUM = 1 << 8,
    DT_DAY = 1 << 9, DT_DOW_FULL = 1 << 10, DT_DOW_ABBR = 1 << 11,
    DT_HOUR = 1 << 12, DT_MINUTE = 1 << 13, DT_SECOND = 1 << 14, DT_TIMEZONE = 1 << 15,
};

struct sys_dtf
{
    IDateTimeFormatter IDateTimeFormatter_iface;
    IDateTimeFormatter2 IDateTimeFormatter2_iface;
    LONG ref;
    HSTRING template_;
    HSTRING language;
    HSTRING region;
    HSTRING calendar;
    HSTRING clock;
    HSTRING numeral_system;
    unsigned int components;
    YearFormat year;
    MonthFormat month;
    DayFormat day;
    DayOfWeekFormat dow;
    HourFormat hour;
    MinuteFormat minute;
    SecondFormat second;
};

static const struct iface_entry sys_dtf_ifaces[] =
{
    IFACE_ENTRY(struct sys_dtf, IDateTimeFormatter),
    IFACE_ENTRY(struct sys_dtf, IDateTimeFormatter2),
};

static void sys_dtf_destroy(struct sys_dtf *dtf)
{
    WindowsDeleteString(dtf->template_);
    WindowsDeleteString(dtf->language);
    WindowsDeleteString(dtf->region);
    WindowsDeleteString(dtf->calendar);
    WindowsDeleteString(dtf->clock);
    WindowsDeleteString(dtf->numeral_system);
    free(dtf);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_dtf, IDateTimeFormatter, struct sys_dtf, sys_dtf_ifaces,
                            L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter", sys_dtf_destroy)
DEFINE_IINSPECTABLE(sys_dtf2, IDateTimeFormatter2, struct sys_dtf, IDateTimeFormatter_iface)

/* template -> component bits; identifiers may be bare ("month day") or in
 * braces ("{month.full}"), with optional ".full"/".abbreviated"/".integer" qualifiers */
static unsigned int sys_dtf_parse_template(const WCHAR *tmpl)
{
    unsigned int components = 0;
    const WCHAR *p = tmpl;

    while (*p)
    {
        WCHAR word[64];
        size_t n = 0;
        if (!iswalpha(*p))
        {
            p++;
            continue;
        }
        while ((iswalnum(*p) || *p == '.') && n < ARRAY_SIZE(word) - 1) word[n++] = (WCHAR)towlower(*p++);
        word[n] = 0;
        if (!wcscmp(word, L"shortdate")) components |= DT_SHORTDATE;
        else if (!wcscmp(word, L"longdate")) components |= DT_LONGDATE;
        else if (!wcscmp(word, L"shorttime")) components |= DT_SHORTTIME;
        else if (!wcscmp(word, L"longtime")) components |= DT_LONGTIME;
        else if (!wcsncmp(word, L"year", 4)) components |= wcsstr(word, L"abbreviated") ? DT_YEAR_ABBR : DT_YEAR_FULL;
        else if (!wcsncmp(word, L"month", 5))
            components |= wcsstr(word, L"abbreviated") ? DT_MONTH_ABBR : (wcsstr(word, L"integer") || wcsstr(word, L"numeric")) ? DT_MONTH_NUM : DT_MONTH_FULL;
        else if (!wcsncmp(word, L"dayofweek", 9)) components |= wcsstr(word, L"abbreviated") ? DT_DOW_ABBR : DT_DOW_FULL;
        else if (!wcsncmp(word, L"day", 3)) components |= DT_DAY;
        else if (!wcsncmp(word, L"hour", 4)) components |= DT_HOUR;
        else if (!wcsncmp(word, L"minute", 6)) components |= DT_MINUTE;
        else if (!wcsncmp(word, L"second", 6)) components |= DT_SECOND;
        else if (!wcsncmp(word, L"timezone", 8)) components |= DT_TIMEZONE;
        else if (!wcscmp(word, L"period")) components |= DT_HOUR;
    }
    return components;
}

static unsigned int sys_dtf_components_from_formats(YearFormat year, MonthFormat month, DayFormat day, DayOfWeekFormat dow,
                                                    HourFormat hour, MinuteFormat minute, SecondFormat second)
{
    unsigned int c = 0;
    if (year == YearFormat_Abbreviated) c |= DT_YEAR_ABBR;
    else if (year != YearFormat_None) c |= DT_YEAR_FULL;
    if (month == MonthFormat_Abbreviated) c |= DT_MONTH_ABBR;
    else if (month == MonthFormat_Numeric) c |= DT_MONTH_NUM;
    else if (month != MonthFormat_None) c |= DT_MONTH_FULL;
    if (day != DayFormat_None) c |= DT_DAY;
    if (dow == DayOfWeekFormat_Abbreviated) c |= DT_DOW_ABBR;
    else if (dow != DayOfWeekFormat_None) c |= DT_DOW_FULL;
    if (hour != HourFormat_None) c |= DT_HOUR;
    if (minute != MinuteFormat_None) c |= DT_MINUTE;
    if (second != SecondFormat_None) c |= DT_SECOND;
    return c;
}

static BOOL sys_dtf_is_24h(struct sys_dtf *dtf)
{
    return !wcscmp(hstring_wide(dtf->clock), L"24HourClock");
}

static void sys_dtf_append(WCHAR *out, size_t size, const WCHAR *part)
{
    if (!part || !*part) return;
    if (out[0] && wcslen(out) + 1 < size) wcscat(out, L" ");
    if (wcslen(out) + wcslen(part) < size) wcscat(out, part);
}

/* An all-numeric date ("{month.integer}/{day.integer}/{year.full}") follows the
 * locale's short date picture with the parts that were not requested removed, so
 * en-US gives "3/5/2024" and "3/5" rather than "3 5 2024".  Returns FALSE when the
 * components are not all numeric. */
static BOOL sys_dtf_numeric_picture(struct sys_dtf *dtf, WCHAR *date_pic, size_t date_size)
{
    unsigned int c = dtf->components;
    WCHAR shortdate[80], sep[16] = L"", run[16];
    const WCHAR *p = shortdate;
    size_t n;

    if (c & (DT_DOW_FULL | DT_DOW_ABBR | DT_MONTH_FULL | DT_MONTH_ABBR)) return FALSE;
    if (!(c & (DT_MONTH_NUM | DT_DAY | DT_YEAR_FULL | DT_YEAR_ABBR))) return FALSE;
    if (!GetLocaleInfoEx(hstring_wide(dtf->language), LOCALE_SSHORTDATE, shortdate, ARRAY_SIZE(shortdate))) return FALSE;
    date_pic[0] = 0;
    while (*p)
    {
        if (iswalpha(*p))
        {
            BOOL keep;
            for (n = 0; p[n] == *p && n + 1 < ARRAY_SIZE(run); n++) run[n] = p[n];
            run[n] = 0;
            p += n;
            switch (run[0])
            {
            case 'M': keep = !!(c & DT_MONTH_NUM); if (keep) wcscpy(run, L"M"); break;
            case 'd': keep = !!(c & DT_DAY); if (keep) wcscpy(run, L"d"); break;
            case 'y': keep = !!(c & (DT_YEAR_FULL | DT_YEAR_ABBR)); if (keep) wcscpy(run, (c & DT_YEAR_FULL) ? L"yyyy" : L"yy"); break;
            default: keep = FALSE; break;
            }
            if (keep)
            {
                if (date_pic[0] && wcslen(date_pic) + wcslen(sep) < date_size) wcscat(date_pic, sep);
                if (wcslen(date_pic) + wcslen(run) < date_size) wcscat(date_pic, run);
            }
            sep[0] = 0;
        }
        else
        {
            for (n = 0; *p && !iswalpha(*p); p++) if (n + 1 < ARRAY_SIZE(sep)) sep[n++] = *p;
            sep[n] = 0;
        }
    }
    return date_pic[0] != 0;
}

/* Builds the Win32 picture strings for the custom components. */
static void sys_dtf_pictures(struct sys_dtf *dtf, WCHAR *date_pic, size_t date_size, WCHAR *time_pic, size_t time_size)
{
    unsigned int c = dtf->components;
    date_pic[0] = time_pic[0] = 0;
    if (sys_dtf_numeric_picture(dtf, date_pic, date_size)) c &= ~(DT_MONTH_NUM | DT_DAY | DT_YEAR_FULL | DT_YEAR_ABBR);
    if (c & (DT_DOW_FULL | DT_DOW_ABBR)) sys_dtf_append(date_pic, date_size, (c & DT_DOW_FULL) ? L"dddd" : L"ddd");
    if (c & (DT_MONTH_FULL | DT_MONTH_ABBR | DT_MONTH_NUM))
        sys_dtf_append(date_pic, date_size, (c & DT_MONTH_FULL) ? L"MMMM" : (c & DT_MONTH_ABBR) ? L"MMM" : L"M");
    if (c & DT_DAY) sys_dtf_append(date_pic, date_size, L"d");
    if (c & (DT_YEAR_FULL | DT_YEAR_ABBR)) sys_dtf_append(date_pic, date_size, (c & DT_YEAR_FULL) ? L"yyyy" : L"yy");
    if (c & (DT_HOUR | DT_MINUTE | DT_SECOND))
    {
        BOOL h24 = sys_dtf_is_24h(dtf);
        if (c & DT_HOUR) wcscat(time_pic, h24 ? L"HH" : L"h");
        if (c & DT_MINUTE) { if (time_pic[0]) wcscat(time_pic, L":"); wcscat(time_pic, L"mm"); }
        if (c & DT_SECOND) { if (time_pic[0]) wcscat(time_pic, L":"); wcscat(time_pic, L"ss"); }
        if ((c & DT_HOUR) && !h24) wcscat(time_pic, L" tt");
    }
}

static HRESULT sys_dtf_format(struct sys_dtf *dtf, DateTime value, const WCHAR *timezone_id, HSTRING *result)
{
    FILETIME ft, local_ft;
    SYSTEMTIME utc, local;
    WCHAR out[256] = L"", part[128], date_pic[64], time_pic[64];
    const WCHAR *language = hstring_wide(dtf->language);
    unsigned int c = dtf->components;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;
    ft.dwLowDateTime = (DWORD)(value.UniversalTime & 0xffffffff);
    ft.dwHighDateTime = (DWORD)(value.UniversalTime >> 32);
    if (!FileTimeToSystemTime(&ft, &utc)) return E_INVALIDARG;
    if (timezone_id && _wcsicmp(timezone_id, L"UTC") == 0) local = utc;
    else if (!FileTimeToLocalFileTime(&ft, &local_ft) || !FileTimeToSystemTime(&local_ft, &local)) local = utc;
    if (timezone_id && _wcsicmp(timezone_id, L"UTC") != 0) FIXME("time zone %ls ignored, using local time\n", timezone_id);

    if (c & DT_LONGDATE)
    {
        if (GetDateFormatEx(language, DATE_LONGDATE, &local, NULL, part, ARRAY_SIZE(part), NULL)) sys_dtf_append(out, ARRAY_SIZE(out), part);
    }
    else if (c & DT_SHORTDATE)
    {
        if (GetDateFormatEx(language, DATE_SHORTDATE, &local, NULL, part, ARRAY_SIZE(part), NULL)) sys_dtf_append(out, ARRAY_SIZE(out), part);
    }
    sys_dtf_pictures(dtf, date_pic, ARRAY_SIZE(date_pic), time_pic, ARRAY_SIZE(time_pic));
    if (date_pic[0] && GetDateFormatEx(language, 0, &local, date_pic, part, ARRAY_SIZE(part), NULL))
        sys_dtf_append(out, ARRAY_SIZE(out), part);
    if (c & DT_LONGTIME)
    {
        if (GetTimeFormatEx(language, 0, &local, NULL, part, ARRAY_SIZE(part))) sys_dtf_append(out, ARRAY_SIZE(out), part);
    }
    else if (c & DT_SHORTTIME)
    {
        if (GetTimeFormatEx(language, TIME_NOSECONDS, &local, NULL, part, ARRAY_SIZE(part))) sys_dtf_append(out, ARRAY_SIZE(out), part);
    }
    if (time_pic[0] && GetTimeFormatEx(language, 0, &local, time_pic, part, ARRAY_SIZE(part)))
        sys_dtf_append(out, ARRAY_SIZE(out), part);
    if (c & DT_TIMEZONE)
    {
        TIME_ZONE_INFORMATION tzi;
        DWORD mode = GetTimeZoneInformation(&tzi);
        sys_dtf_append(out, ARRAY_SIZE(out), mode == TIME_ZONE_ID_DAYLIGHT ? tzi.DaylightName : tzi.StandardName);
    }
    if (!out[0] && GetDateFormatEx(language, DATE_SHORTDATE, &local, NULL, part, ARRAY_SIZE(part), NULL))
        sys_dtf_append(out, ARRAY_SIZE(out), part); /* unknown template: fall back to the short date */
    hr = hstring_from_wide(out, result);
    TRACE("%ls: %lld -> %ls\n", hstring_wide(dtf->template_), (long long)value.UniversalTime, out);
    return hr;
}

static HRESULT sys_dtf_string(HSTRING str, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(str, value);
}

static HRESULT STDMETHODCALLTYPE sys_dtf_get_Languages(IDateTimeFormatter *iface, IVectorView_HSTRING **value)
{
    const WCHAR *items[1] = { hstring_wide(impl_from_IDateTimeFormatter(iface)->language) };
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_string_vector_create(items, 1, FALSE, (IVector_HSTRING **)value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_GeographicRegion(IDateTimeFormatter *iface, HSTRING *value)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->region, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_Calendar(IDateTimeFormatter *iface, HSTRING *value)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->calendar, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_Clock(IDateTimeFormatter *iface, HSTRING *value)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->clock, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_NumeralSystem(IDateTimeFormatter *iface, HSTRING *value)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->numeral_system, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_put_NumeralSystem(IDateTimeFormatter *iface, HSTRING value)
{
    struct sys_dtf *dtf = impl_from_IDateTimeFormatter(iface);
    HSTRING copy;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(dtf->numeral_system);
    dtf->numeral_system = copy;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_Patterns(IDateTimeFormatter *iface, IVectorView_HSTRING **value)
{
    struct sys_dtf *dtf = impl_from_IDateTimeFormatter(iface);
    WCHAR pattern[256] = L"";
    unsigned int c = dtf->components;
    const WCHAR *items[1] = { pattern };

    if (!value) return E_POINTER;
    *value = NULL;
    if (c & (DT_LONGDATE | DT_SHORTDATE)) sys_dtf_append(pattern, ARRAY_SIZE(pattern), (c & DT_LONGDATE) ? L"{dayofweek.full}, {month.full} {day.integer}, {year.full}" : L"{month.integer}/{day.integer}/{year.full}");
    if (c & (DT_DOW_FULL | DT_DOW_ABBR)) sys_dtf_append(pattern, ARRAY_SIZE(pattern), (c & DT_DOW_FULL) ? L"{dayofweek.full}" : L"{dayofweek.abbreviated}");
    if (c & (DT_MONTH_FULL | DT_MONTH_ABBR | DT_MONTH_NUM))
        sys_dtf_append(pattern, ARRAY_SIZE(pattern), (c & DT_MONTH_FULL) ? L"{month.full}" : (c & DT_MONTH_ABBR) ? L"{month.abbreviated}" : L"{month.integer}");
    if (c & DT_DAY) sys_dtf_append(pattern, ARRAY_SIZE(pattern), L"{day.integer}");
    if (c & (DT_YEAR_FULL | DT_YEAR_ABBR)) sys_dtf_append(pattern, ARRAY_SIZE(pattern), (c & DT_YEAR_FULL) ? L"{year.full}" : L"{year.abbreviated}");
    if (c & (DT_LONGTIME | DT_SHORTTIME))
        sys_dtf_append(pattern, ARRAY_SIZE(pattern), sys_dtf_is_24h(dtf) ? ((c & DT_LONGTIME) ? L"{hour.integer(2)}:{minute.integer(2)}:{second.integer(2)}" : L"{hour.integer(2)}:{minute.integer(2)}")
                                                                       : ((c & DT_LONGTIME) ? L"{hour.integer}:{minute.integer(2)}:{second.integer(2)} {period.abbreviated}" : L"{hour.integer}:{minute.integer(2)} {period.abbreviated}"));
    if (c & DT_HOUR) sys_dtf_append(pattern, ARRAY_SIZE(pattern), L"{hour.integer}");
    if (c & DT_MINUTE) sys_dtf_append(pattern, ARRAY_SIZE(pattern), L"{minute.integer(2)}");
    if (c & DT_SECOND) sys_dtf_append(pattern, ARRAY_SIZE(pattern), L"{second.integer(2)}");
    if (c & DT_TIMEZONE) sys_dtf_append(pattern, ARRAY_SIZE(pattern), L"{timezone.abbreviated}");
    return sys_string_vector_create(items, 1, FALSE, (IVector_HSTRING **)value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_Template(IDateTimeFormatter *iface, HSTRING *value)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->template_, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_Format(IDateTimeFormatter *iface, DateTime value, HSTRING *result)
{
    return sys_dtf_format(impl_from_IDateTimeFormatter(iface), value, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeYear(IDateTimeFormatter *iface, YearFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->year;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeMonth(IDateTimeFormatter *iface, MonthFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->month;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeDayOfWeek(IDateTimeFormatter *iface, DayOfWeekFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->dow;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeDay(IDateTimeFormatter *iface, DayFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->day;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeHour(IDateTimeFormatter *iface, HourFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->hour;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeMinute(IDateTimeFormatter *iface, MinuteFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->minute;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_get_IncludeSecond(IDateTimeFormatter *iface, SecondFormat *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDateTimeFormatter(iface)->second;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_dtf_ResolvedLanguage(IDateTimeFormatter *iface, HSTRING *result)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->language, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_ResolvedGeographicRegion(IDateTimeFormatter *iface, HSTRING *result)
{
    return sys_dtf_string(impl_from_IDateTimeFormatter(iface)->region, result);
}

static const IDateTimeFormatterVtbl sys_dtf_vtbl =
{
    sys_dtf_QueryInterface,
    sys_dtf_AddRef,
    sys_dtf_Release,
    sys_dtf_GetIids,
    sys_dtf_GetRuntimeClassName,
    sys_dtf_GetTrustLevel,
    sys_dtf_get_Languages,
    sys_dtf_get_GeographicRegion,
    sys_dtf_get_Calendar,
    sys_dtf_get_Clock,
    sys_dtf_get_NumeralSystem,
    sys_dtf_put_NumeralSystem,
    sys_dtf_get_Patterns,
    sys_dtf_get_Template,
    sys_dtf_Format,
    sys_dtf_get_IncludeYear,
    sys_dtf_get_IncludeMonth,
    sys_dtf_get_IncludeDayOfWeek,
    sys_dtf_get_IncludeDay,
    sys_dtf_get_IncludeHour,
    sys_dtf_get_IncludeMinute,
    sys_dtf_get_IncludeSecond,
    sys_dtf_ResolvedLanguage,
    sys_dtf_ResolvedGeographicRegion,
};

static HRESULT STDMETHODCALLTYPE sys_dtf2_FormatUsingTimeZone(IDateTimeFormatter2 *iface, DateTime datetime, HSTRING timezone_id, HSTRING *result)
{
    return sys_dtf_format(impl_from_IDateTimeFormatter2(iface), datetime, hstring_wide(timezone_id), result);
}

static const IDateTimeFormatter2Vtbl sys_dtf2_vtbl =
{
    sys_dtf2_QueryInterface,
    sys_dtf2_AddRef,
    sys_dtf2_Release,
    sys_dtf2_GetIids,
    sys_dtf2_GetRuntimeClassName,
    sys_dtf2_GetTrustLevel,
    sys_dtf2_FormatUsingTimeZone,
};

/* first language of an IIterable<HSTRING>, or the user locale */
static HRESULT sys_dtf_pick_language(IIterable_HSTRING *languages, HSTRING *out)
{
    HSTRING *strings = NULL;
    UINT32 count = 0;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    *out = NULL;
    if (languages && SUCCEEDED(sys_iterable_strings(languages, &strings, &count)) && count)
    {
        hr = WindowsDuplicateString(strings[0], out);
        sys_strings_free(strings, count);
        return hr;
    }
    if (strings) sys_strings_free(strings, count);
    if (!GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) || !locale[0]) wcscpy(locale, L"en-US");
    return hstring_from_wide(locale, out);
}

static HRESULT sys_dtf_create(const WCHAR *tmpl, unsigned int components, IIterable_HSTRING *languages, HSTRING region, HSTRING calendar,
                              HSTRING clock, IDateTimeFormatter **out)
{
    struct sys_dtf *dtf;
    WCHAR buf[64], locale[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    *out = NULL;
    if (!(dtf = calloc(1, sizeof(*dtf)))) return E_OUTOFMEMORY;
    dtf->IDateTimeFormatter_iface.lpVtbl = &sys_dtf_vtbl;
    dtf->IDateTimeFormatter2_iface.lpVtbl = &sys_dtf2_vtbl;
    dtf->ref = 1;
    dtf->components = components;
    hr = hstring_from_wide(tmpl, &dtf->template_);
    if (SUCCEEDED(hr)) hr = sys_dtf_pick_language(languages, &dtf->language);
    if (SUCCEEDED(hr))
    {
        if (region && WindowsGetStringLen(region)) hr = WindowsDuplicateString(region, &dtf->region);
        else
        {
            if (!GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) || !GetLocaleInfoEx(locale, LOCALE_SISO3166CTRYNAME, buf, ARRAY_SIZE(buf)) || !buf[0])
                wcscpy(buf, L"US");
            hr = hstring_from_wide(buf, &dtf->region);
        }
    }
    if (SUCCEEDED(hr))
    {
        if (calendar && WindowsGetStringLen(calendar)) hr = WindowsDuplicateString(calendar, &dtf->calendar);
        else hr = hstring_from_wide(L"GregorianCalendar", &dtf->calendar);
    }
    if (SUCCEEDED(hr))
    {
        if (clock && WindowsGetStringLen(clock)) hr = WindowsDuplicateString(clock, &dtf->clock);
        else
        {
            const WCHAR *c = L"24HourClock";
            if (GetLocaleInfoEx(hstring_wide(dtf->language), LOCALE_STIMEFORMAT, buf, ARRAY_SIZE(buf)) && wcschr(buf, 'h')) c = L"12HourClock";
            hr = hstring_from_wide(c, &dtf->clock);
        }
    }
    if (SUCCEEDED(hr)) hr = hstring_from_wide(L"Latn", &dtf->numeral_system);
    if (FAILED(hr))
    {
        sys_dtf_destroy(dtf);
        return hr;
    }
    /* component properties mirror the template */
    dtf->year = (components & DT_YEAR_FULL) || (components & (DT_SHORTDATE | DT_LONGDATE)) ? YearFormat_Full : (components & DT_YEAR_ABBR) ? YearFormat_Abbreviated : YearFormat_None;
    dtf->month = (components & (DT_MONTH_FULL | DT_LONGDATE)) ? MonthFormat_Full : (components & DT_MONTH_ABBR) ? MonthFormat_Abbreviated : (components & (DT_MONTH_NUM | DT_SHORTDATE)) ? MonthFormat_Numeric : MonthFormat_None;
    dtf->day = (components & (DT_DAY | DT_SHORTDATE | DT_LONGDATE)) ? DayFormat_Default : DayFormat_None;
    dtf->dow = (components & (DT_DOW_FULL | DT_LONGDATE)) ? DayOfWeekFormat_Full : (components & DT_DOW_ABBR) ? DayOfWeekFormat_Abbreviated : DayOfWeekFormat_None;
    dtf->hour = (components & (DT_HOUR | DT_SHORTTIME | DT_LONGTIME)) ? HourFormat_Default : HourFormat_None;
    dtf->minute = (components & (DT_MINUTE | DT_SHORTTIME | DT_LONGTIME)) ? MinuteFormat_Default : MinuteFormat_None;
    dtf->second = (components & (DT_SECOND | DT_LONGTIME)) ? SecondFormat_Default : SecondFormat_None;
    TRACE("template %ls, language %ls, region %ls, clock %ls -> %p\n", tmpl, hstring_wide(dtf->language), hstring_wide(dtf->region),
          hstring_wide(dtf->clock), dtf);
    *out = &dtf->IDateTimeFormatter_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Factory: IActivationFactory + IDateTimeFormatterFactory + IDateTimeFormatterStatics
 * ------------------------------------------------------------------------ */
struct sys_dtf_factory
{
    IActivationFactory IActivationFactory_iface;
    IDateTimeFormatterFactory IDateTimeFormatterFactory_iface;
    IDateTimeFormatterStatics IDateTimeFormatterStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_dtf_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_dtf_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_dtf_factory, IDateTimeFormatterFactory),
    IFACE_ENTRY(struct sys_dtf_factory, IDateTimeFormatterStatics),
};

SYS_DEFINE_FACTORY(sys_dtf, struct sys_dtf_factory, sys_dtf_factory_ifaces,
                   L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_dtf_fac, IDateTimeFormatterFactory, struct sys_dtf_factory)
SYS_DEFINE_STATICS(sys_dtf_statics, IDateTimeFormatterStatics, struct sys_dtf_factory)

static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatter(IDateTimeFormatterFactory *iface, HSTRING tmpl, IDateTimeFormatter **result)
{
    if (!result) return E_POINTER;
    return sys_dtf_create(hstring_wide(tmpl), sys_dtf_parse_template(hstring_wide(tmpl)), NULL, NULL, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterLanguages(IDateTimeFormatterFactory *iface, HSTRING tmpl,
                                                                              IIterable_HSTRING *languages, IDateTimeFormatter **result)
{
    if (!result) return E_POINTER;
    return sys_dtf_create(hstring_wide(tmpl), sys_dtf_parse_template(hstring_wide(tmpl)), languages, NULL, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterContext(IDateTimeFormatterFactory *iface, HSTRING tmpl,
                                                                            IIterable_HSTRING *languages, HSTRING region, HSTRING calendar,
                                                                            HSTRING clock, IDateTimeFormatter **result)
{
    if (!result) return E_POINTER;
    return sys_dtf_create(hstring_wide(tmpl), sys_dtf_parse_template(hstring_wide(tmpl)), languages, region, calendar, clock, result);
}

static void sys_dtf_template_from_formats(WCHAR *buf, size_t size, YearFormat year, MonthFormat month, DayFormat day, DayOfWeekFormat dow,
                                          HourFormat hour, MinuteFormat minute, SecondFormat second)
{
    buf[0] = 0;
    if (dow != DayOfWeekFormat_None) sys_dtf_append(buf, size, dow == DayOfWeekFormat_Abbreviated ? L"dayofweek.abbreviated" : L"dayofweek.full");
    if (month != MonthFormat_None) sys_dtf_append(buf, size, month == MonthFormat_Abbreviated ? L"month.abbreviated" : month == MonthFormat_Numeric ? L"month.numeric" : L"month.full");
    if (day != DayFormat_None) sys_dtf_append(buf, size, L"day");
    if (year != YearFormat_None) sys_dtf_append(buf, size, year == YearFormat_Abbreviated ? L"year.abbreviated" : L"year.full");
    if (hour != HourFormat_None) sys_dtf_append(buf, size, L"hour");
    if (minute != MinuteFormat_None) sys_dtf_append(buf, size, L"minute");
    if (second != SecondFormat_None) sys_dtf_append(buf, size, L"second");
}

static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterDate(IDateTimeFormatterFactory *iface, YearFormat year, MonthFormat month,
                                                                         DayFormat day, DayOfWeekFormat dow, IDateTimeFormatter **result)
{
    WCHAR tmpl[128];
    if (!result) return E_POINTER;
    sys_dtf_template_from_formats(tmpl, ARRAY_SIZE(tmpl), year, month, day, dow, HourFormat_None, MinuteFormat_None, SecondFormat_None);
    return sys_dtf_create(tmpl, sys_dtf_components_from_formats(year, month, day, dow, HourFormat_None, MinuteFormat_None, SecondFormat_None),
                          NULL, NULL, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterTime(IDateTimeFormatterFactory *iface, HourFormat hour, MinuteFormat minute,
                                                                         SecondFormat second, IDateTimeFormatter **result)
{
    WCHAR tmpl[128];
    if (!result) return E_POINTER;
    sys_dtf_template_from_formats(tmpl, ARRAY_SIZE(tmpl), YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None, hour, minute, second);
    return sys_dtf_create(tmpl, sys_dtf_components_from_formats(YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None, hour, minute, second),
                          NULL, NULL, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterDateTimeLanguages(IDateTimeFormatterFactory *iface, YearFormat year,
                                                                                      MonthFormat month, DayFormat day, DayOfWeekFormat dow,
                                                                                      HourFormat hour, MinuteFormat minute, SecondFormat second,
                                                                                      IIterable_HSTRING *languages, IDateTimeFormatter **result)
{
    WCHAR tmpl[128];
    if (!result) return E_POINTER;
    sys_dtf_template_from_formats(tmpl, ARRAY_SIZE(tmpl), year, month, day, dow, hour, minute, second);
    return sys_dtf_create(tmpl, sys_dtf_components_from_formats(year, month, day, dow, hour, minute, second), languages, NULL, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_fac_CreateDateTimeFormatterDateTimeContext(IDateTimeFormatterFactory *iface, YearFormat year,
                                                                                    MonthFormat month, DayFormat day, DayOfWeekFormat dow,
                                                                                    HourFormat hour, MinuteFormat minute, SecondFormat second,
                                                                                    IIterable_HSTRING *languages, HSTRING region, HSTRING calendar,
                                                                                    HSTRING clock, IDateTimeFormatter **result)
{
    WCHAR tmpl[128];
    if (!result) return E_POINTER;
    sys_dtf_template_from_formats(tmpl, ARRAY_SIZE(tmpl), year, month, day, dow, hour, minute, second);
    return sys_dtf_create(tmpl, sys_dtf_components_from_formats(year, month, day, dow, hour, minute, second), languages, region, calendar, clock, result);
}

static const IDateTimeFormatterFactoryVtbl sys_dtf_fac_vtbl =
{
    sys_dtf_fac_QueryInterface,
    sys_dtf_fac_AddRef,
    sys_dtf_fac_Release,
    sys_dtf_fac_GetIids,
    sys_dtf_fac_GetRuntimeClassName,
    sys_dtf_fac_GetTrustLevel,
    sys_dtf_fac_CreateDateTimeFormatter,
    sys_dtf_fac_CreateDateTimeFormatterLanguages,
    sys_dtf_fac_CreateDateTimeFormatterContext,
    sys_dtf_fac_CreateDateTimeFormatterDate,
    sys_dtf_fac_CreateDateTimeFormatterTime,
    sys_dtf_fac_CreateDateTimeFormatterDateTimeLanguages,
    sys_dtf_fac_CreateDateTimeFormatterDateTimeContext,
};

static HRESULT sys_dtf_statics_create(const WCHAR *tmpl, IDateTimeFormatter **value)
{
    if (!value) return E_POINTER;
    return sys_dtf_create(tmpl, sys_dtf_parse_template(tmpl), NULL, NULL, NULL, NULL, value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_statics_get_LongDate(IDateTimeFormatterStatics *iface, IDateTimeFormatter **value)
{
    return sys_dtf_statics_create(L"longdate", value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_statics_get_LongTime(IDateTimeFormatterStatics *iface, IDateTimeFormatter **value)
{
    return sys_dtf_statics_create(L"longtime", value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_statics_get_ShortDate(IDateTimeFormatterStatics *iface, IDateTimeFormatter **value)
{
    return sys_dtf_statics_create(L"shortdate", value);
}
static HRESULT STDMETHODCALLTYPE sys_dtf_statics_get_ShortTime(IDateTimeFormatterStatics *iface, IDateTimeFormatter **value)
{
    return sys_dtf_statics_create(L"shorttime", value);
}

static const IDateTimeFormatterStaticsVtbl sys_dtf_statics_vtbl =
{
    sys_dtf_statics_QueryInterface,
    sys_dtf_statics_AddRef,
    sys_dtf_statics_Release,
    sys_dtf_statics_GetIids,
    sys_dtf_statics_GetRuntimeClassName,
    sys_dtf_statics_GetTrustLevel,
    sys_dtf_statics_get_LongDate,
    sys_dtf_statics_get_LongTime,
    sys_dtf_statics_get_ShortDate,
    sys_dtf_statics_get_ShortTime,
};

static struct sys_dtf_factory sys_dtf_factory_object =
{
    { &sys_dtf_factory_vtbl },
    { &sys_dtf_fac_vtbl },
    { &sys_dtf_statics_vtbl },
    1,
};
IActivationFactory *sys_datetimeformatter_factory = &sys_dtf_factory_object.IActivationFactory_iface;
