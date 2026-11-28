/* uwpshim - Windows.Foundation.Diagnostics: LoggingChannel, LoggingFields,
 * LoggingOptions, LoggingChannelOptions, LoggingActivity, AsyncCausalityTracer.
 *
 * Nothing is traced to ETW.  What the game (and the Xbox Live SDK inside it) logs - LogMessage,
 * LogValuePair, LogEvent with its fields - goes to the log as "uwpshim:sdk:" lines (WINEDEBUG
 * +debugstr shows them; UWPSHIM_SDK_LOG=0 turns them off); everything else is a no-op that
 * keeps valid objects alive. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * LoggingFields (default-constructible, all Add* no-ops)
 * ------------------------------------------------------------------------ */
struct sys_fields
{
    ILoggingFields ILoggingFields_iface;
    LONG ref;
    WCHAR text[1024];       /* the fields so far, "name=value ...", for the log */
    size_t len;
};

static const struct iface_entry sys_fields_ifaces[] =
{
    IFACE_ENTRY(struct sys_fields, ILoggingFields),
};

static void sys_fields_destroy(struct sys_fields *fields)
{
    free(fields);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_fields, ILoggingFields, struct sys_fields, sys_fields_ifaces,
                            L"Windows.Foundation.Diagnostics.LoggingFields", sys_fields_destroy)

/* generated from the ILoggingFields vtable in system_private.h: every Add / Begin / End method is a no-op */
static void sys_fields_add(ILoggingFields *iface, HSTRING name, const WCHAR *value)
{
    struct sys_fields *fields = impl_from_ILoggingFields(iface);
    int n;
    if (fields->len >= ARRAY_SIZE(fields->text) - 1) return;
    n = swprintf(fields->text + fields->len, ARRAY_SIZE(fields->text) - fields->len, L" %ls=%ls",
                 name ? hstring_wide(name) : L"", value ? value : L"");
    if (n > 0) fields->len += n;
    else fields->len = ARRAY_SIZE(fields->text) - 1;
}

static void sys_fields_add_number(ILoggingFields *iface, HSTRING name, long long value, BOOL is_unsigned)
{
    WCHAR buf[32];
    if (is_unsigned) swprintf(buf, ARRAY_SIZE(buf), L"%llu", (unsigned long long)value);
    else swprintf(buf, ARRAY_SIZE(buf), L"%lld", value);
    sys_fields_add(iface, name, buf);
}

static HRESULT STDMETHODCALLTYPE sys_fields_Clear(ILoggingFields *iface)
{
    struct sys_fields *fields = impl_from_ILoggingFields(iface);
    fields->len = 0;
    fields->text[0] = 0;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_BeginStruct(ILoggingFields *iface, HSTRING name)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_BeginStructWithTags(ILoggingFields *iface, HSTRING name, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_EndStruct(ILoggingFields *iface)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddEmpty(ILoggingFields *iface, HSTRING name)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddEmptyWithFormat(ILoggingFields *iface, HSTRING name, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddEmptyWithFormatAndTags(ILoggingFields *iface, HSTRING name, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8(ILoggingFields *iface, HSTRING name, BYTE value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8WithFormat(ILoggingFields *iface, HSTRING name, BYTE value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8WithFormatAndTags(ILoggingFields *iface, HSTRING name, BYTE value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8Array(ILoggingFields *iface, HSTRING name, UINT32 value, const BYTE *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const BYTE *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt8ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const BYTE *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16(ILoggingFields *iface, HSTRING name, INT16 value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16WithFormat(ILoggingFields *iface, HSTRING name, INT16 value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16WithFormatAndTags(ILoggingFields *iface, HSTRING name, INT16 value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16Array(ILoggingFields *iface, HSTRING name, UINT32 value, const INT16 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const INT16 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt16ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const INT16 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16(ILoggingFields *iface, HSTRING name, UINT16 value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16WithFormat(ILoggingFields *iface, HSTRING name, UINT16 value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16WithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT16 value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16Array(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt16ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32(ILoggingFields *iface, HSTRING name, INT32 value)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32WithFormat(ILoggingFields *iface, HSTRING name, INT32 value, LoggingFieldFormat format)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32WithFormatAndTags(ILoggingFields *iface, HSTRING name, INT32 value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32Array(ILoggingFields *iface, HSTRING name, UINT32 value, const INT32 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const INT32 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt32ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const INT32 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32(ILoggingFields *iface, HSTRING name, UINT32 value)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32WithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, LoggingFieldFormat format)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32WithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32Array(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT32 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT32 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt32ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT32 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64(ILoggingFields *iface, HSTRING name, INT64 value)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64WithFormat(ILoggingFields *iface, HSTRING name, INT64 value, LoggingFieldFormat format)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64WithFormatAndTags(ILoggingFields *iface, HSTRING name, INT64 value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add_number(iface, name, value, FALSE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64Array(ILoggingFields *iface, HSTRING name, UINT32 value, const INT64 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const INT64 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddInt64ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const INT64 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64(ILoggingFields *iface, HSTRING name, UINT64 value)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64WithFormat(ILoggingFields *iface, HSTRING name, UINT64 value, LoggingFieldFormat format)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64WithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT64 value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add_number(iface, name, (long long)value, TRUE);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64Array(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT64 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT64 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddUInt64ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT64 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingle(ILoggingFields *iface, HSTRING name, FLOAT value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingleWithFormat(ILoggingFields *iface, HSTRING name, FLOAT value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingleWithFormatAndTags(ILoggingFields *iface, HSTRING name, FLOAT value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingleArray(ILoggingFields *iface, HSTRING name, UINT32 value, const FLOAT *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingleArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const FLOAT *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSingleArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const FLOAT *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDouble(ILoggingFields *iface, HSTRING name, DOUBLE value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDoubleWithFormat(ILoggingFields *iface, HSTRING name, DOUBLE value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDoubleWithFormatAndTags(ILoggingFields *iface, HSTRING name, DOUBLE value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDoubleArray(ILoggingFields *iface, HSTRING name, UINT32 value, const DOUBLE *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDoubleArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const DOUBLE *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDoubleArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const DOUBLE *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16(ILoggingFields *iface, HSTRING name, UINT16 value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16WithFormat(ILoggingFields *iface, HSTRING name, UINT16 value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16WithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT16 value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16Array(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16ArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddChar16ArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBoolean(ILoggingFields *iface, HSTRING name, boolean value)
{
    sys_fields_add(iface, name, value ? L"true" : L"false");
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBooleanWithFormat(ILoggingFields *iface, HSTRING name, boolean value, LoggingFieldFormat format)
{
    sys_fields_add(iface, name, value ? L"true" : L"false");
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBooleanWithFormatAndTags(ILoggingFields *iface, HSTRING name, boolean value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add(iface, name, value ? L"true" : L"false");
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBooleanArray(ILoggingFields *iface, HSTRING name, UINT32 value, const boolean *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBooleanArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 value, const boolean *format, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddBooleanArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 value, const boolean *format, LoggingFieldFormat tags, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddString(ILoggingFields *iface, HSTRING name, HSTRING value)
{
    sys_fields_add(iface, name, hstring_wide(value));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddStringWithFormat(ILoggingFields *iface, HSTRING name, HSTRING value, LoggingFieldFormat format)
{
    sys_fields_add(iface, name, hstring_wide(value));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddStringWithFormatAndTags(ILoggingFields *iface, HSTRING name, HSTRING value, LoggingFieldFormat format, INT32 tags)
{
    sys_fields_add(iface, name, hstring_wide(value));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddStringArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const HSTRING *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddStringArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const HSTRING *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddStringArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const HSTRING *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuid(ILoggingFields *iface, HSTRING name, GUID value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuidWithFormat(ILoggingFields *iface, HSTRING name, GUID value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuidWithFormatAndTags(ILoggingFields *iface, HSTRING name, GUID value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuidArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const GUID *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuidArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const GUID *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddGuidArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const GUID *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTime(ILoggingFields *iface, HSTRING name, DateTime value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTimeWithFormat(ILoggingFields *iface, HSTRING name, DateTime value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTimeWithFormatAndTags(ILoggingFields *iface, HSTRING name, DateTime value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTimeArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const DateTime *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTimeArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const DateTime *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddDateTimeArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const DateTime *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpan(ILoggingFields *iface, HSTRING name, TimeSpan value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpanWithFormat(ILoggingFields *iface, HSTRING name, TimeSpan value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpanWithFormatAndTags(ILoggingFields *iface, HSTRING name, TimeSpan value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpanArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const TimeSpan *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpanArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const TimeSpan *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddTimeSpanArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const TimeSpan *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPoint(ILoggingFields *iface, HSTRING name, Point value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPointWithFormat(ILoggingFields *iface, HSTRING name, Point value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPointWithFormatAndTags(ILoggingFields *iface, HSTRING name, Point value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPointArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const Point *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPointArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const Point *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddPointArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const Point *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSize(ILoggingFields *iface, HSTRING name, Size value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSizeWithFormat(ILoggingFields *iface, HSTRING name, Size value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSizeWithFormatAndTags(ILoggingFields *iface, HSTRING name, Size value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSizeArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const Size *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSizeArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const Size *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddSizeArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const Size *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRect(ILoggingFields *iface, HSTRING name, Rect value)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRectWithFormat(ILoggingFields *iface, HSTRING name, Rect value, LoggingFieldFormat format)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRectWithFormatAndTags(ILoggingFields *iface, HSTRING name, Rect value, LoggingFieldFormat format, INT32 tags)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRectArray(ILoggingFields *iface, HSTRING name, UINT32 arg1, const Rect *arg2)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRectArrayWithFormat(ILoggingFields *iface, HSTRING name, UINT32 format, const Rect *arg2, LoggingFieldFormat arg3)
{
    (void)iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_fields_AddRectArrayWithFormatAndTags(ILoggingFields *iface, HSTRING name, UINT32 format, const Rect *tags, LoggingFieldFormat arg3, INT32 arg4)
{
    (void)iface;
    return S_OK;
}

static const ILoggingFieldsVtbl sys_fields_vtbl;

static const WCHAR *sys_fields_text(ILoggingFields *fields)
{
    if (!fields || fields->lpVtbl != &sys_fields_vtbl) return L"";
    return impl_from_ILoggingFields(fields)->text;
}

static const ILoggingFieldsVtbl sys_fields_vtbl =
{
    sys_fields_QueryInterface,
    sys_fields_AddRef,
    sys_fields_Release,
    sys_fields_GetIids,
    sys_fields_GetRuntimeClassName,
    sys_fields_GetTrustLevel,
    sys_fields_Clear,
    sys_fields_BeginStruct,
    sys_fields_BeginStructWithTags,
    sys_fields_EndStruct,
    sys_fields_AddEmpty,
    sys_fields_AddEmptyWithFormat,
    sys_fields_AddEmptyWithFormatAndTags,
    sys_fields_AddUInt8,
    sys_fields_AddUInt8WithFormat,
    sys_fields_AddUInt8WithFormatAndTags,
    sys_fields_AddUInt8Array,
    sys_fields_AddUInt8ArrayWithFormat,
    sys_fields_AddUInt8ArrayWithFormatAndTags,
    sys_fields_AddInt16,
    sys_fields_AddInt16WithFormat,
    sys_fields_AddInt16WithFormatAndTags,
    sys_fields_AddInt16Array,
    sys_fields_AddInt16ArrayWithFormat,
    sys_fields_AddInt16ArrayWithFormatAndTags,
    sys_fields_AddUInt16,
    sys_fields_AddUInt16WithFormat,
    sys_fields_AddUInt16WithFormatAndTags,
    sys_fields_AddUInt16Array,
    sys_fields_AddUInt16ArrayWithFormat,
    sys_fields_AddUInt16ArrayWithFormatAndTags,
    sys_fields_AddInt32,
    sys_fields_AddInt32WithFormat,
    sys_fields_AddInt32WithFormatAndTags,
    sys_fields_AddInt32Array,
    sys_fields_AddInt32ArrayWithFormat,
    sys_fields_AddInt32ArrayWithFormatAndTags,
    sys_fields_AddUInt32,
    sys_fields_AddUInt32WithFormat,
    sys_fields_AddUInt32WithFormatAndTags,
    sys_fields_AddUInt32Array,
    sys_fields_AddUInt32ArrayWithFormat,
    sys_fields_AddUInt32ArrayWithFormatAndTags,
    sys_fields_AddInt64,
    sys_fields_AddInt64WithFormat,
    sys_fields_AddInt64WithFormatAndTags,
    sys_fields_AddInt64Array,
    sys_fields_AddInt64ArrayWithFormat,
    sys_fields_AddInt64ArrayWithFormatAndTags,
    sys_fields_AddUInt64,
    sys_fields_AddUInt64WithFormat,
    sys_fields_AddUInt64WithFormatAndTags,
    sys_fields_AddUInt64Array,
    sys_fields_AddUInt64ArrayWithFormat,
    sys_fields_AddUInt64ArrayWithFormatAndTags,
    sys_fields_AddSingle,
    sys_fields_AddSingleWithFormat,
    sys_fields_AddSingleWithFormatAndTags,
    sys_fields_AddSingleArray,
    sys_fields_AddSingleArrayWithFormat,
    sys_fields_AddSingleArrayWithFormatAndTags,
    sys_fields_AddDouble,
    sys_fields_AddDoubleWithFormat,
    sys_fields_AddDoubleWithFormatAndTags,
    sys_fields_AddDoubleArray,
    sys_fields_AddDoubleArrayWithFormat,
    sys_fields_AddDoubleArrayWithFormatAndTags,
    sys_fields_AddChar16,
    sys_fields_AddChar16WithFormat,
    sys_fields_AddChar16WithFormatAndTags,
    sys_fields_AddChar16Array,
    sys_fields_AddChar16ArrayWithFormat,
    sys_fields_AddChar16ArrayWithFormatAndTags,
    sys_fields_AddBoolean,
    sys_fields_AddBooleanWithFormat,
    sys_fields_AddBooleanWithFormatAndTags,
    sys_fields_AddBooleanArray,
    sys_fields_AddBooleanArrayWithFormat,
    sys_fields_AddBooleanArrayWithFormatAndTags,
    sys_fields_AddString,
    sys_fields_AddStringWithFormat,
    sys_fields_AddStringWithFormatAndTags,
    sys_fields_AddStringArray,
    sys_fields_AddStringArrayWithFormat,
    sys_fields_AddStringArrayWithFormatAndTags,
    sys_fields_AddGuid,
    sys_fields_AddGuidWithFormat,
    sys_fields_AddGuidWithFormatAndTags,
    sys_fields_AddGuidArray,
    sys_fields_AddGuidArrayWithFormat,
    sys_fields_AddGuidArrayWithFormatAndTags,
    sys_fields_AddDateTime,
    sys_fields_AddDateTimeWithFormat,
    sys_fields_AddDateTimeWithFormatAndTags,
    sys_fields_AddDateTimeArray,
    sys_fields_AddDateTimeArrayWithFormat,
    sys_fields_AddDateTimeArrayWithFormatAndTags,
    sys_fields_AddTimeSpan,
    sys_fields_AddTimeSpanWithFormat,
    sys_fields_AddTimeSpanWithFormatAndTags,
    sys_fields_AddTimeSpanArray,
    sys_fields_AddTimeSpanArrayWithFormat,
    sys_fields_AddTimeSpanArrayWithFormatAndTags,
    sys_fields_AddPoint,
    sys_fields_AddPointWithFormat,
    sys_fields_AddPointWithFormatAndTags,
    sys_fields_AddPointArray,
    sys_fields_AddPointArrayWithFormat,
    sys_fields_AddPointArrayWithFormatAndTags,
    sys_fields_AddSize,
    sys_fields_AddSizeWithFormat,
    sys_fields_AddSizeWithFormatAndTags,
    sys_fields_AddSizeArray,
    sys_fields_AddSizeArrayWithFormat,
    sys_fields_AddSizeArrayWithFormatAndTags,
    sys_fields_AddRect,
    sys_fields_AddRectWithFormat,
    sys_fields_AddRectWithFormatAndTags,
    sys_fields_AddRectArray,
    sys_fields_AddRectArrayWithFormat,
    sys_fields_AddRectArrayWithFormatAndTags,
};

static HRESULT sys_fields_create(ILoggingFields **out)
{
    struct sys_fields *fields;

    *out = NULL;
    if (!(fields = calloc(1, sizeof(*fields)))) return E_OUTOFMEMORY;
    fields->ILoggingFields_iface.lpVtbl = &sys_fields_vtbl;
    fields->ref = 1;
    *out = &fields->ILoggingFields_iface;
    return S_OK;
}

struct sys_fields_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_fields_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_fields_factory, IActivationFactory),
};

static HRESULT STDMETHODCALLTYPE sys_fields_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_fields_create((ILoggingFields **)instance);
}

SYS_DEFINE_FACTORY(sys_fields, struct sys_fields_factory, sys_fields_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.LoggingFields", sys_fields_factory_ActivateInstance)

static struct sys_fields_factory sys_fields_factory_object = { { &sys_fields_factory_vtbl }, 1 };
IActivationFactory *sys_loggingfields_factory = &sys_fields_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * LoggingOptions
 * ------------------------------------------------------------------------ */
struct sys_logoptions
{
    ILoggingOptions ILoggingOptions_iface;
    LONG ref;
    INT64 keywords;
    INT32 tags;
    INT16 task;
    LoggingOpcode opcode;
    GUID activity_id;
    GUID related_activity_id;
};

static const struct iface_entry sys_logoptions_ifaces[] =
{
    IFACE_ENTRY(struct sys_logoptions, ILoggingOptions),
};

static void sys_logoptions_destroy(struct sys_logoptions *options)
{
    free(options);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_logoptions, ILoggingOptions, struct sys_logoptions, sys_logoptions_ifaces,
                            L"Windows.Foundation.Diagnostics.LoggingOptions", sys_logoptions_destroy)

#define SYS_LOGOPTIONS_PROP(name, type, field)                                                          \
    static HRESULT STDMETHODCALLTYPE sys_logoptions_get_##name(ILoggingOptions *iface, type *value)   \
    {                                                                                                  \
        if (!value) return E_POINTER;                                                                  \
        *value = impl_from_ILoggingOptions(iface)->field;                                              \
        return S_OK;                                                                                   \
    }                                                                                                  \
    static HRESULT STDMETHODCALLTYPE sys_logoptions_put_##name(ILoggingOptions *iface, type value)    \
    {                                                                                                  \
        impl_from_ILoggingOptions(iface)->field = value;                                               \
        return S_OK;                                                                                   \
    }
SYS_LOGOPTIONS_PROP(Keywords, INT64, keywords)
SYS_LOGOPTIONS_PROP(Tags, INT32, tags)
SYS_LOGOPTIONS_PROP(Task, INT16, task)
SYS_LOGOPTIONS_PROP(Opcode, LoggingOpcode, opcode)
SYS_LOGOPTIONS_PROP(ActivityId, GUID, activity_id)
SYS_LOGOPTIONS_PROP(RelatedActivityId, GUID, related_activity_id)

static const ILoggingOptionsVtbl sys_logoptions_vtbl =
{
    sys_logoptions_QueryInterface,
    sys_logoptions_AddRef,
    sys_logoptions_Release,
    sys_logoptions_GetIids,
    sys_logoptions_GetRuntimeClassName,
    sys_logoptions_GetTrustLevel,
    sys_logoptions_get_Keywords,
    sys_logoptions_put_Keywords,
    sys_logoptions_get_Tags,
    sys_logoptions_put_Tags,
    sys_logoptions_get_Task,
    sys_logoptions_put_Task,
    sys_logoptions_get_Opcode,
    sys_logoptions_put_Opcode,
    sys_logoptions_get_ActivityId,
    sys_logoptions_put_ActivityId,
    sys_logoptions_get_RelatedActivityId,
    sys_logoptions_put_RelatedActivityId,
};

static HRESULT sys_logoptions_create(INT64 keywords, ILoggingOptions **out)
{
    struct sys_logoptions *options;

    *out = NULL;
    if (!(options = calloc(1, sizeof(*options)))) return E_OUTOFMEMORY;
    options->ILoggingOptions_iface.lpVtbl = &sys_logoptions_vtbl;
    options->ref = 1;
    options->keywords = keywords;
    *out = &options->ILoggingOptions_iface;
    return S_OK;
}

struct sys_logoptions_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingOptionsFactory ILoggingOptionsFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_logoptions_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_logoptions_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_logoptions_factory, ILoggingOptionsFactory),
};

static HRESULT STDMETHODCALLTYPE sys_logoptions_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_logoptions_create(0, (ILoggingOptions **)instance);
}

SYS_DEFINE_FACTORY(sys_logoptions, struct sys_logoptions_factory, sys_logoptions_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.LoggingOptions", sys_logoptions_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_logoptions_fac, ILoggingOptionsFactory, struct sys_logoptions_factory)

static HRESULT STDMETHODCALLTYPE sys_logoptions_fac_CreateWithKeywords(ILoggingOptionsFactory *iface, INT64 keywords, ILoggingOptions **result)
{
    if (!result) return E_POINTER;
    return sys_logoptions_create(keywords, result);
}

static const ILoggingOptionsFactoryVtbl sys_logoptions_fac_vtbl =
{
    sys_logoptions_fac_QueryInterface,
    sys_logoptions_fac_AddRef,
    sys_logoptions_fac_Release,
    sys_logoptions_fac_GetIids,
    sys_logoptions_fac_GetRuntimeClassName,
    sys_logoptions_fac_GetTrustLevel,
    sys_logoptions_fac_CreateWithKeywords,
};

static struct sys_logoptions_factory sys_logoptions_factory_object =
{
    { &sys_logoptions_factory_vtbl },
    { &sys_logoptions_fac_vtbl },
    1,
};
IActivationFactory *sys_loggingoptions_factory = &sys_logoptions_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * LoggingChannelOptions
 * ------------------------------------------------------------------------ */
struct sys_chanoptions
{
    ILoggingChannelOptions ILoggingChannelOptions_iface;
    LONG ref;
    GUID group;
};

static const struct iface_entry sys_chanoptions_ifaces[] =
{
    IFACE_ENTRY(struct sys_chanoptions, ILoggingChannelOptions),
};

static void sys_chanoptions_destroy(struct sys_chanoptions *options)
{
    free(options);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_chanoptions, ILoggingChannelOptions, struct sys_chanoptions, sys_chanoptions_ifaces,
                            L"Windows.Foundation.Diagnostics.LoggingChannelOptions", sys_chanoptions_destroy)

static HRESULT STDMETHODCALLTYPE sys_chanoptions_get_Group(ILoggingChannelOptions *iface, GUID *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ILoggingChannelOptions(iface)->group;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_chanoptions_put_Group(ILoggingChannelOptions *iface, GUID value)
{
    impl_from_ILoggingChannelOptions(iface)->group = value;
    return S_OK;
}

static const ILoggingChannelOptionsVtbl sys_chanoptions_vtbl =
{
    sys_chanoptions_QueryInterface,
    sys_chanoptions_AddRef,
    sys_chanoptions_Release,
    sys_chanoptions_GetIids,
    sys_chanoptions_GetRuntimeClassName,
    sys_chanoptions_GetTrustLevel,
    sys_chanoptions_get_Group,
    sys_chanoptions_put_Group,
};

static HRESULT sys_chanoptions_create(const GUID *group, ILoggingChannelOptions **out)
{
    struct sys_chanoptions *options;

    *out = NULL;
    if (!(options = calloc(1, sizeof(*options)))) return E_OUTOFMEMORY;
    options->ILoggingChannelOptions_iface.lpVtbl = &sys_chanoptions_vtbl;
    options->ref = 1;
    if (group) options->group = *group;
    *out = &options->ILoggingChannelOptions_iface;
    return S_OK;
}

struct sys_chanoptions_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingChannelOptionsFactory ILoggingChannelOptionsFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_chanoptions_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_chanoptions_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_chanoptions_factory, ILoggingChannelOptionsFactory),
};

static HRESULT STDMETHODCALLTYPE sys_chanoptions_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_chanoptions_create(NULL, (ILoggingChannelOptions **)instance);
}

SYS_DEFINE_FACTORY(sys_chanoptions, struct sys_chanoptions_factory, sys_chanoptions_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.LoggingChannelOptions", sys_chanoptions_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_chanoptions_fac, ILoggingChannelOptionsFactory, struct sys_chanoptions_factory)

static HRESULT STDMETHODCALLTYPE sys_chanoptions_fac_Create(ILoggingChannelOptionsFactory *iface, GUID group, ILoggingChannelOptions **result)
{
    if (!result) return E_POINTER;
    return sys_chanoptions_create(&group, result);
}

static const ILoggingChannelOptionsFactoryVtbl sys_chanoptions_fac_vtbl =
{
    sys_chanoptions_fac_QueryInterface,
    sys_chanoptions_fac_AddRef,
    sys_chanoptions_fac_Release,
    sys_chanoptions_fac_GetIids,
    sys_chanoptions_fac_GetRuntimeClassName,
    sys_chanoptions_fac_GetTrustLevel,
    sys_chanoptions_fac_Create,
};

static struct sys_chanoptions_factory sys_chanoptions_factory_object =
{
    { &sys_chanoptions_factory_vtbl },
    { &sys_chanoptions_fac_vtbl },
    1,
};
IActivationFactory *sys_loggingchanneloptions_factory = &sys_chanoptions_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * LoggingActivity
 * ------------------------------------------------------------------------ */
struct sys_activity
{
    ILoggingActivity ILoggingActivity_iface;
    ILoggingActivity2 ILoggingActivity2_iface;
    IClosable IClosable_iface;
    LONG ref;
    HSTRING name;
    GUID id;
    ILoggingChannel *channel;
};

static const struct iface_entry sys_activity_ifaces[] =
{
    IFACE_ENTRY(struct sys_activity, ILoggingActivity),
    IFACE_ENTRY(struct sys_activity, ILoggingActivity2),
    IFACE_ENTRY(struct sys_activity, IClosable),
};

static void sys_activity_destroy(struct sys_activity *activity)
{
    WindowsDeleteString(activity->name);
    if (activity->channel) ILoggingChannel_Release(activity->channel);
    free(activity);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_activity, ILoggingActivity, struct sys_activity, sys_activity_ifaces,
                            L"Windows.Foundation.Diagnostics.LoggingActivity", sys_activity_destroy)
DEFINE_IINSPECTABLE(sys_activity2, ILoggingActivity2, struct sys_activity, ILoggingActivity_iface)
DEFINE_IINSPECTABLE(sys_activity_closable, IClosable, struct sys_activity, ILoggingActivity_iface)

static HRESULT STDMETHODCALLTYPE sys_activity_get_Name(ILoggingActivity *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_ILoggingActivity(iface)->name, value);
}
static HRESULT STDMETHODCALLTYPE sys_activity_get_Id(ILoggingActivity *iface, GUID *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ILoggingActivity(iface)->id;
    return S_OK;
}

static const ILoggingActivityVtbl sys_activity_vtbl =
{
    sys_activity_QueryInterface,
    sys_activity_AddRef,
    sys_activity_Release,
    sys_activity_GetIids,
    sys_activity_GetRuntimeClassName,
    sys_activity_GetTrustLevel,
    sys_activity_get_Name,
    sys_activity_get_Id,
};

static HRESULT STDMETHODCALLTYPE sys_activity2_get_Channel(ILoggingActivity2 *iface, ILoggingChannel **value)
{
    struct sys_activity *activity = impl_from_ILoggingActivity2(iface);
    if (!value) return E_POINTER;
    *value = activity->channel;
    if (*value) ILoggingChannel_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_activity2_StopActivity(ILoggingActivity2 *iface, HSTRING stop_event_name)
{
    TRACE("activity %p, %s\n", impl_from_ILoggingActivity2(iface), debugstr_hstring(stop_event_name));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_activity2_StopActivityWithFields(ILoggingActivity2 *iface, HSTRING stop_event_name, ILoggingFields *fields)
{
    TRACE("activity %p, %s\n", impl_from_ILoggingActivity2(iface), debugstr_hstring(stop_event_name));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_activity2_StopActivityWithFieldsAndOptions(ILoggingActivity2 *iface, HSTRING stop_event_name,
                                                                                ILoggingFields *fields, ILoggingOptions *options)
{
    TRACE("activity %p, %s\n", impl_from_ILoggingActivity2(iface), debugstr_hstring(stop_event_name));
    return S_OK;
}

static const ILoggingActivity2Vtbl sys_activity2_vtbl =
{
    sys_activity2_QueryInterface,
    sys_activity2_AddRef,
    sys_activity2_Release,
    sys_activity2_GetIids,
    sys_activity2_GetRuntimeClassName,
    sys_activity2_GetTrustLevel,
    sys_activity2_get_Channel,
    sys_activity2_StopActivity,
    sys_activity2_StopActivityWithFields,
    sys_activity2_StopActivityWithFieldsAndOptions,
};

static HRESULT STDMETHODCALLTYPE sys_activity_closable_Close(IClosable *iface)
{
    TRACE("activity %p\n", impl_from_IClosable(iface));
    return S_OK;
}

static const IClosableVtbl sys_activity_closable_vtbl =
{
    sys_activity_closable_QueryInterface,
    sys_activity_closable_AddRef,
    sys_activity_closable_Release,
    sys_activity_closable_GetIids,
    sys_activity_closable_GetRuntimeClassName,
    sys_activity_closable_GetTrustLevel,
    sys_activity_closable_Close,
};

static HRESULT sys_activity_create(HSTRING name, ILoggingChannel *channel, ILoggingActivity **out)
{
    struct sys_activity *activity;
    HRESULT hr;

    *out = NULL;
    if (!(activity = calloc(1, sizeof(*activity)))) return E_OUTOFMEMORY;
    activity->ILoggingActivity_iface.lpVtbl = &sys_activity_vtbl;
    activity->ILoggingActivity2_iface.lpVtbl = &sys_activity2_vtbl;
    activity->IClosable_iface.lpVtbl = &sys_activity_closable_vtbl;
    activity->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(name, &activity->name)))
    {
        free(activity);
        return hr;
    }
    CoCreateGuid(&activity->id);
    if ((activity->channel = channel)) ILoggingChannel_AddRef(channel);
    TRACE("%s, channel %p -> %p\n", debugstr_hstring(name), channel, activity);
    *out = &activity->ILoggingActivity_iface;
    return S_OK;
}

struct sys_activity_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingActivityFactory ILoggingActivityFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_activity_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_activity_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_activity_factory, ILoggingActivityFactory),
};

SYS_DEFINE_FACTORY(sys_activity, struct sys_activity_factory, sys_activity_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.LoggingActivity", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_activity_fac, ILoggingActivityFactory, struct sys_activity_factory)

static HRESULT STDMETHODCALLTYPE sys_activity_fac_CreateLoggingActivity(ILoggingActivityFactory *iface, HSTRING name,
                                                                        ILoggingChannel *channel, ILoggingActivity **result)
{
    if (!result) return E_POINTER;
    return sys_activity_create(name, channel, result);
}
static HRESULT STDMETHODCALLTYPE sys_activity_fac_CreateLoggingActivityWithLevel(ILoggingActivityFactory *iface, HSTRING name,
                                                                                 ILoggingChannel *channel, LoggingLevel level,
                                                                                 ILoggingActivity **result)
{
    if (!result) return E_POINTER;
    return sys_activity_create(name, channel, result);
}

static const ILoggingActivityFactoryVtbl sys_activity_fac_vtbl =
{
    sys_activity_fac_QueryInterface,
    sys_activity_fac_AddRef,
    sys_activity_fac_Release,
    sys_activity_fac_GetIids,
    sys_activity_fac_GetRuntimeClassName,
    sys_activity_fac_GetTrustLevel,
    sys_activity_fac_CreateLoggingActivity,
    sys_activity_fac_CreateLoggingActivityWithLevel,
};

static struct sys_activity_factory sys_activity_factory_object =
{
    { &sys_activity_factory_vtbl },
    { &sys_activity_fac_vtbl },
    1,
};
IActivationFactory *sys_loggingactivity_factory = &sys_activity_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * LoggingChannel
 * ------------------------------------------------------------------------ */
struct sys_channel
{
    ILoggingChannel ILoggingChannel_iface;
    ILoggingChannel2 ILoggingChannel2_iface;
    ILoggingTarget ILoggingTarget_iface;
    IClosable IClosable_iface;
    LONG ref;
    HSTRING name;
    GUID id;
    struct event_list logging_enabled;
};

static const struct iface_entry sys_channel_ifaces[] =
{
    IFACE_ENTRY(struct sys_channel, ILoggingChannel),
    IFACE_ENTRY(struct sys_channel, ILoggingChannel2),
    IFACE_ENTRY(struct sys_channel, ILoggingTarget),
    IFACE_ENTRY(struct sys_channel, IClosable),
};

static void sys_channel_destroy(struct sys_channel *channel)
{
    WindowsDeleteString(channel->name);
    event_list_clear(&channel->logging_enabled);
    free(channel);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_channel, ILoggingChannel, struct sys_channel, sys_channel_ifaces,
                            L"Windows.Foundation.Diagnostics.LoggingChannel", sys_channel_destroy)
DEFINE_IINSPECTABLE(sys_channel2, ILoggingChannel2, struct sys_channel, ILoggingChannel_iface)
DEFINE_IINSPECTABLE(sys_target, ILoggingTarget, struct sys_channel, ILoggingChannel_iface)
DEFINE_IINSPECTABLE_(sys_channel_closable, IClosable, struct sys_channel, sys_channel_from_IClosable, IClosable_iface, &impl->ILoggingChannel_iface)

static const char *sys_level_name(LoggingLevel level)
{
    switch (level)
    {
    case LoggingLevel_Verbose: return "verbose";
    case LoggingLevel_Information: return "info";
    case LoggingLevel_Warning: return "warning";
    case LoggingLevel_Error: return "error";
    case LoggingLevel_Critical: return "critical";
    default: return "?";
    }
}

static BOOL sys_sdk_log(void)
{
    static int on = -1;
    if (on < 0)
    {
        WCHAR env[8];
        on = !(GetEnvironmentVariableW(L"UWPSHIM_SDK_LOG", env, ARRAY_SIZE(env)) && env[0] == '0');
    }
    return on;
}

static void sys_channel_log(struct sys_channel *channel, LoggingLevel level, const WCHAR *message, const WCHAR *extra)
{
    if (!sys_sdk_log()) return;
    uwpshim_log("sdk", "%ls [%s]: %ls%ls\n", hstring_wide(channel->name), sys_level_name(level),
                message ? message : L"", extra ? extra : L"");
}

/* an event's fields, when they're ours (LoggingFields made by this shim) */
static const WCHAR *sys_fields_text(ILoggingFields *fields);

static HRESULT STDMETHODCALLTYPE sys_channel_get_Name(ILoggingChannel *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_ILoggingChannel(iface)->name, value);
}
static HRESULT STDMETHODCALLTYPE sys_channel_get_Enabled(ILoggingChannel *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_sdk_log();
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_get_Level(ILoggingChannel *iface, LoggingLevel *value)
{
    if (!value) return E_POINTER;
    *value = LoggingLevel_Verbose;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_LogMessage(ILoggingChannel *iface, HSTRING event_string)
{
    sys_channel_log(impl_from_ILoggingChannel(iface), LoggingLevel_Verbose, hstring_wide(event_string), NULL);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_LogMessageWithLevel(ILoggingChannel *iface, HSTRING event_string, LoggingLevel level)
{
    sys_channel_log(impl_from_ILoggingChannel(iface), level, hstring_wide(event_string), NULL);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_LogValuePair(ILoggingChannel *iface, HSTRING value1, INT32 value2)
{
    WCHAR buf[32];
    swprintf(buf, ARRAY_SIZE(buf), L" = %d", value2);
    sys_channel_log(impl_from_ILoggingChannel(iface), LoggingLevel_Verbose, hstring_wide(value1), buf);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_LogValuePairWithLevel(ILoggingChannel *iface, HSTRING value1, INT32 value2, LoggingLevel level)
{
    WCHAR buf[32];
    swprintf(buf, ARRAY_SIZE(buf), L" = %d", value2);
    sys_channel_log(impl_from_ILoggingChannel(iface), level, hstring_wide(value1), buf);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_channel_add_LoggingEnabled(ILoggingChannel *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct sys_channel *channel = impl_from_ILoggingChannel(iface);
    TRACE("channel %p, handler %p\n", channel, handler);
    return event_list_add(&channel->logging_enabled, handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_channel_remove_LoggingEnabled(ILoggingChannel *iface, EventRegistrationToken token)
{
    return event_list_remove(&impl_from_ILoggingChannel(iface)->logging_enabled, token);
}

static const ILoggingChannelVtbl sys_channel_vtbl =
{
    sys_channel_QueryInterface,
    sys_channel_AddRef,
    sys_channel_Release,
    sys_channel_GetIids,
    sys_channel_GetRuntimeClassName,
    sys_channel_GetTrustLevel,
    sys_channel_get_Name,
    sys_channel_get_Enabled,
    sys_channel_get_Level,
    sys_channel_LogMessage,
    sys_channel_LogMessageWithLevel,
    sys_channel_LogValuePair,
    sys_channel_LogValuePairWithLevel,
    sys_channel_add_LoggingEnabled,
    sys_channel_remove_LoggingEnabled,
};

static HRESULT STDMETHODCALLTYPE sys_channel2_get_Id(ILoggingChannel2 *iface, GUID *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_ILoggingChannel2(iface)->id;
    return S_OK;
}

static const ILoggingChannel2Vtbl sys_channel2_vtbl =
{
    sys_channel2_QueryInterface,
    sys_channel2_AddRef,
    sys_channel2_Release,
    sys_channel2_GetIids,
    sys_channel2_GetRuntimeClassName,
    sys_channel2_GetTrustLevel,
    sys_channel2_get_Id,
};

static HRESULT STDMETHODCALLTYPE sys_target_IsEnabled(ILoggingTarget *iface, boolean *result)
{
    if (!result) return E_POINTER;
    *result = sys_sdk_log();
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_IsEnabledWithLevel(ILoggingTarget *iface, LoggingLevel level, boolean *result)
{
    if (!result) return E_POINTER;
    *result = sys_sdk_log();
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_IsEnabledWithLevelAndKeywords(ILoggingTarget *iface, LoggingLevel level, INT64 keywords, boolean *result)
{
    if (!result) return E_POINTER;
    *result = sys_sdk_log();
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_LogEvent(ILoggingTarget *iface, HSTRING event_name)
{
    sys_channel_log(impl_from_ILoggingTarget(iface), LoggingLevel_Verbose, hstring_wide(event_name), L" (event)");
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_LogEventWithFields(ILoggingTarget *iface, HSTRING event_name, ILoggingFields *fields)
{
    sys_channel_log(impl_from_ILoggingTarget(iface), LoggingLevel_Verbose, hstring_wide(event_name), sys_fields_text(fields));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_LogEventWithFieldsAndLevel(ILoggingTarget *iface, HSTRING event_name, ILoggingFields *fields,
                                                                       LoggingLevel level)
{
    sys_channel_log(impl_from_ILoggingTarget(iface), level, hstring_wide(event_name), sys_fields_text(fields));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_LogEventWithFieldsAndOptions(ILoggingTarget *iface, HSTRING event_name, ILoggingFields *fields,
                                                                         LoggingLevel level, ILoggingOptions *options)
{
    sys_channel_log(impl_from_ILoggingTarget(iface), level, hstring_wide(event_name), sys_fields_text(fields));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_target_StartActivity(ILoggingTarget *iface, HSTRING start_event_name, ILoggingActivity **result)
{
    struct sys_channel *channel = impl_from_ILoggingTarget(iface);
    if (!result) return E_POINTER;
    sys_channel_log(channel, LoggingLevel_Verbose, hstring_wide(start_event_name), L" (activity start)");
    return sys_activity_create(start_event_name, &channel->ILoggingChannel_iface, result);
}
static HRESULT STDMETHODCALLTYPE sys_target_StartActivityWithFields(ILoggingTarget *iface, HSTRING start_event_name, ILoggingFields *fields,
                                                                    ILoggingActivity **result)
{
    return sys_target_StartActivity(iface, start_event_name, result);
}
static HRESULT STDMETHODCALLTYPE sys_target_StartActivityWithFieldsAndLevel(ILoggingTarget *iface, HSTRING start_event_name,
                                                                            ILoggingFields *fields, LoggingLevel level, ILoggingActivity **result)
{
    return sys_target_StartActivity(iface, start_event_name, result);
}
static HRESULT STDMETHODCALLTYPE sys_target_StartActivityWithFieldsAndOptions(ILoggingTarget *iface, HSTRING start_event_name,
                                                                              ILoggingFields *fields, LoggingLevel level,
                                                                              ILoggingOptions *options, ILoggingActivity **result)
{
    return sys_target_StartActivity(iface, start_event_name, result);
}

static const ILoggingTargetVtbl sys_target_vtbl =
{
    sys_target_QueryInterface,
    sys_target_AddRef,
    sys_target_Release,
    sys_target_GetIids,
    sys_target_GetRuntimeClassName,
    sys_target_GetTrustLevel,
    sys_target_IsEnabled,
    sys_target_IsEnabledWithLevel,
    sys_target_IsEnabledWithLevelAndKeywords,
    sys_target_LogEvent,
    sys_target_LogEventWithFields,
    sys_target_LogEventWithFieldsAndLevel,
    sys_target_LogEventWithFieldsAndOptions,
    sys_target_StartActivity,
    sys_target_StartActivityWithFields,
    sys_target_StartActivityWithFieldsAndLevel,
    sys_target_StartActivityWithFieldsAndOptions,
};

static HRESULT STDMETHODCALLTYPE sys_channel_closable_Close(IClosable *iface)
{
    TRACE("channel %p\n", sys_channel_from_IClosable(iface));
    return S_OK;
}

static const IClosableVtbl sys_channel_closable_vtbl =
{
    sys_channel_closable_QueryInterface,
    sys_channel_closable_AddRef,
    sys_channel_closable_Release,
    sys_channel_closable_GetIids,
    sys_channel_closable_GetRuntimeClassName,
    sys_channel_closable_GetTrustLevel,
    sys_channel_closable_Close,
};

static HRESULT sys_channel_create(HSTRING name, const GUID *id, ILoggingChannel **out)
{
    struct sys_channel *channel;
    HRESULT hr;

    *out = NULL;
    if (!(channel = calloc(1, sizeof(*channel)))) return E_OUTOFMEMORY;
    channel->ILoggingChannel_iface.lpVtbl = &sys_channel_vtbl;
    channel->ILoggingChannel2_iface.lpVtbl = &sys_channel2_vtbl;
    channel->ILoggingTarget_iface.lpVtbl = &sys_target_vtbl;
    channel->IClosable_iface.lpVtbl = &sys_channel_closable_vtbl;
    channel->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(name, &channel->name)))
    {
        free(channel);
        return hr;
    }
    if (id) channel->id = *id;
    else CoCreateGuid(&channel->id);
    TRACE("%s -> %p\n", debugstr_hstring(name), channel);
    *out = &channel->ILoggingChannel_iface;
    return S_OK;
}

struct sys_channel_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingChannelFactory ILoggingChannelFactory_iface;
    ILoggingChannelFactory2 ILoggingChannelFactory2_iface;
    LONG ref;
};

static const struct iface_entry sys_channel_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_channel_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_channel_factory, ILoggingChannelFactory),
    IFACE_ENTRY(struct sys_channel_factory, ILoggingChannelFactory2),
};

SYS_DEFINE_FACTORY(sys_channel, struct sys_channel_factory, sys_channel_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.LoggingChannel", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_channel_fac, ILoggingChannelFactory, struct sys_channel_factory)
SYS_DEFINE_STATICS(sys_channel_fac2, ILoggingChannelFactory2, struct sys_channel_factory)

static HRESULT STDMETHODCALLTYPE sys_channel_fac_Create(ILoggingChannelFactory *iface, HSTRING name, ILoggingChannel **result)
{
    if (!result) return E_POINTER;
    return sys_channel_create(name, NULL, result);
}

static const ILoggingChannelFactoryVtbl sys_channel_fac_vtbl =
{
    sys_channel_fac_QueryInterface,
    sys_channel_fac_AddRef,
    sys_channel_fac_Release,
    sys_channel_fac_GetIids,
    sys_channel_fac_GetRuntimeClassName,
    sys_channel_fac_GetTrustLevel,
    sys_channel_fac_Create,
};

static HRESULT STDMETHODCALLTYPE sys_channel_fac2_CreateWithOptions(ILoggingChannelFactory2 *iface, HSTRING name,
                                                                    ILoggingChannelOptions *options, ILoggingChannel **result)
{
    if (!result) return E_POINTER;
    return sys_channel_create(name, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_channel_fac2_CreateWithOptionsAndId(ILoggingChannelFactory2 *iface, HSTRING name,
                                                                         ILoggingChannelOptions *options, GUID id, ILoggingChannel **result)
{
    if (!result) return E_POINTER;
    return sys_channel_create(name, &id, result);
}

static const ILoggingChannelFactory2Vtbl sys_channel_fac2_vtbl =
{
    sys_channel_fac2_QueryInterface,
    sys_channel_fac2_AddRef,
    sys_channel_fac2_Release,
    sys_channel_fac2_GetIids,
    sys_channel_fac2_GetRuntimeClassName,
    sys_channel_fac2_GetTrustLevel,
    sys_channel_fac2_CreateWithOptions,
    sys_channel_fac2_CreateWithOptionsAndId,
};

static struct sys_channel_factory sys_channel_factory_object =
{
    { &sys_channel_factory_vtbl },
    { &sys_channel_fac_vtbl },
    { &sys_channel_fac2_vtbl },
    1,
};
IActivationFactory *sys_loggingchannel_factory = &sys_channel_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * AsyncCausalityTracer statics
 * ------------------------------------------------------------------------ */
struct sys_causality_factory
{
    IActivationFactory IActivationFactory_iface;
    IAsyncCausalityTracerStatics IAsyncCausalityTracerStatics_iface;
    LONG ref;
    struct event_list status_changed;
};

static const struct iface_entry sys_causality_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_causality_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_causality_factory, IAsyncCausalityTracerStatics),
};

SYS_DEFINE_FACTORY(sys_causality, struct sys_causality_factory, sys_causality_factory_ifaces,
                   L"Windows.Foundation.Diagnostics.AsyncCausalityTracer", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_causality_statics, IAsyncCausalityTracerStatics, struct sys_causality_factory)

static HRESULT STDMETHODCALLTYPE sys_causality_statics_TraceOperationCreation(IAsyncCausalityTracerStatics *iface, CausalityTraceLevel level,
                                                                              CausalitySource source, GUID platform_id, UINT64 operation_id,
                                                                              HSTRING operation_name, UINT64 related_context)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_TraceOperationCompletion(IAsyncCausalityTracerStatics *iface, CausalityTraceLevel level,
                                                                                CausalitySource source, GUID platform_id, UINT64 operation_id,
                                                                                AsyncStatus status)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_TraceOperationRelation(IAsyncCausalityTracerStatics *iface, CausalityTraceLevel level,
                                                                              CausalitySource source, GUID platform_id, UINT64 operation_id,
                                                                              CausalityRelation relation)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_TraceSynchronousWorkStart(IAsyncCausalityTracerStatics *iface, CausalityTraceLevel level,
                                                                                 CausalitySource source, GUID platform_id, UINT64 operation_id,
                                                                                 CausalitySynchronousWork work)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_TraceSynchronousWorkCompletion(IAsyncCausalityTracerStatics *iface, CausalityTraceLevel level,
                                                                                      CausalitySource source, CausalitySynchronousWork work)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_add_TracingStatusChanged(IAsyncCausalityTracerStatics *iface, IUnknown *handler,
                                                                                EventRegistrationToken *token)
{
    TRACE("handler %p\n", handler);
    return event_list_add(&sys_causality_statics_impl(iface)->status_changed, handler, token);
}
static HRESULT STDMETHODCALLTYPE sys_causality_statics_remove_TracingStatusChanged(IAsyncCausalityTracerStatics *iface, EventRegistrationToken token)
{
    return event_list_remove(&sys_causality_statics_impl(iface)->status_changed, token);
}

static const IAsyncCausalityTracerStaticsVtbl sys_causality_statics_vtbl =
{
    sys_causality_statics_QueryInterface,
    sys_causality_statics_AddRef,
    sys_causality_statics_Release,
    sys_causality_statics_GetIids,
    sys_causality_statics_GetRuntimeClassName,
    sys_causality_statics_GetTrustLevel,
    sys_causality_statics_TraceOperationCreation,
    sys_causality_statics_TraceOperationCompletion,
    sys_causality_statics_TraceOperationRelation,
    sys_causality_statics_TraceSynchronousWorkStart,
    sys_causality_statics_TraceSynchronousWorkCompletion,
    sys_causality_statics_add_TracingStatusChanged,
    sys_causality_statics_remove_TracingStatusChanged,
};

static struct sys_causality_factory sys_causality_factory_object =
{
    { &sys_causality_factory_vtbl },
    { &sys_causality_statics_vtbl },
    1,
};
IActivationFactory *sys_causalitytracer_factory = &sys_causality_factory_object.IActivationFactory_iface;
