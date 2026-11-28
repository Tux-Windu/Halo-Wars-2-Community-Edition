/* uwpshim - Windows.Data.Json.JsonValue / JsonObject / JsonArray with a small
 * hand-written parser and serializer.
 *
 * One struct serves all three runtime classes; QueryInterface answers the
 * interfaces matching the value kind (IJsonObject + IMap<String,IJsonValue> for
 * objects, IJsonArray + IVector<IJsonValue> for arrays, IJsonValue + IStringable
 * for everything). */

#include "system_private.h"
#include <math.h>

#ifndef WEB_E_INVALID_JSON_STRING
#define WEB_E_INVALID_JSON_STRING ((HRESULT)0x80750005L)
#endif
#ifndef WEB_E_INVALID_JSON_NUMBER
#define WEB_E_INVALID_JSON_NUMBER ((HRESULT)0x80750006L)
#endif
#ifndef WEB_E_JSON_VALUE_NOT_FOUND
#define WEB_E_JSON_VALUE_NOT_FOUND ((HRESULT)0x80750007L)
#endif

enum sys_json_kind
{
    JSON_NULL,
    JSON_BOOLEAN,
    JSON_NUMBER,
    JSON_STRING,
    JSON_ARRAY,
    JSON_OBJECT,
};

struct sys_json
{
    IJsonValue IJsonValue_iface;
    IJsonObject IJsonObject_iface;
    IJsonObjectWithDefaultValues IJsonObjectWithDefaultValues_iface;
    IMap_HSTRING_IJsonValue IMap_HSTRING_IJsonValue_iface;
    IMapView_HSTRING_IJsonValue IMapView_HSTRING_IJsonValue_iface;
    IIterable_IKeyValuePair_HSTRING_IJsonValue IIterable_IKeyValuePair_HSTRING_IJsonValue_iface;
    IJsonArray IJsonArray_iface;
    IVector_IJsonValue IVector_IJsonValue_iface;
    IVectorView_IJsonValue IVectorView_IJsonValue_iface;
    IIterable_IJsonValue IIterable_IJsonValue_iface;
    IStringable IStringable_iface;
    LONG ref;
    enum sys_json_kind kind;
    boolean b;
    double number;
    HSTRING string;
    /* object: keys + values, array: values only */
    HSTRING *keys;
    IJsonValue **values;
    UINT32 count;
    UINT32 capacity;
};

static const IJsonValueVtbl sys_json_value_vtbl;
static const IJsonObjectVtbl sys_json_object_vtbl;
static const IJsonObjectWithDefaultValuesVtbl sys_json_defaults_vtbl;
static const IMap_HSTRING_IJsonValueVtbl sys_json_map_vtbl;
static const IMapView_HSTRING_IJsonValueVtbl sys_json_mapview_vtbl;
static const IIterable_IKeyValuePair_HSTRING_IJsonValueVtbl sys_json_pairs_vtbl;
static const IJsonArrayVtbl sys_json_array_vtbl;
static const IVector_IJsonValueVtbl sys_json_vector_vtbl;
static const IVectorView_IJsonValueVtbl sys_json_vectorview_vtbl;
static const IIterable_IJsonValueVtbl sys_json_iterable_vtbl;
static const IStringableVtbl sys_json_stringable_vtbl;

static const struct sys_vector_type sys_vector_type_jsonvalue =
{
    NULL, &IID_IVectorView_IJsonValue, &IID_IIterable_IJsonValue, &IID_IIterator_IJsonValue,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Data.Json.IJsonValue>",
};
static const struct sys_mapview_type sys_mapview_type_jsonvalue =
{
    &IID_IMapView_HSTRING_IJsonValue, &IID_IIterable_IKeyValuePair_HSTRING_IJsonValue,
    &IID_IIterator_IKeyValuePair_HSTRING_IJsonValue, &IID_IKeyValuePair_HSTRING_IJsonValue,
    L"Windows.Foundation.Collections.IMapView`2<String,Windows.Data.Json.IJsonValue>",
};

#define JK(k) (1u << (k))
static const struct
{
    const IID *iid;
    size_t offset;
    unsigned int kinds;
}
sys_json_qi_table[] =
{
    { &IID_IJsonValue, offsetof(struct sys_json, IJsonValue_iface), ~0u },
    { &IID_IStringable, offsetof(struct sys_json, IStringable_iface), ~0u },
    { &IID_IJsonObject, offsetof(struct sys_json, IJsonObject_iface), JK(JSON_OBJECT) },
    { &IID_IJsonObjectWithDefaultValues, offsetof(struct sys_json, IJsonObjectWithDefaultValues_iface), JK(JSON_OBJECT) },
    { &IID_IMap_HSTRING_IJsonValue, offsetof(struct sys_json, IMap_HSTRING_IJsonValue_iface), JK(JSON_OBJECT) },
    { &IID_IMapView_HSTRING_IJsonValue, offsetof(struct sys_json, IMapView_HSTRING_IJsonValue_iface), JK(JSON_OBJECT) },
    { &IID_IIterable_IKeyValuePair_HSTRING_IJsonValue, offsetof(struct sys_json, IIterable_IKeyValuePair_HSTRING_IJsonValue_iface), JK(JSON_OBJECT) },
    { &IID_IJsonArray, offsetof(struct sys_json, IJsonArray_iface), JK(JSON_ARRAY) },
    { &IID_IVector_IJsonValue, offsetof(struct sys_json, IVector_IJsonValue_iface), JK(JSON_ARRAY) },
    { &IID_IVectorView_IJsonValue, offsetof(struct sys_json, IVectorView_IJsonValue_iface), JK(JSON_ARRAY) },
    { &IID_IIterable_IJsonValue, offsetof(struct sys_json, IIterable_IJsonValue_iface), JK(JSON_ARRAY) },
};

static inline struct sys_json *impl_from_IJsonValue(IJsonValue *iface)
{
    return CONTAINING_RECORD(iface, struct sys_json, IJsonValue_iface);
}

static void sys_json_clear(struct sys_json *json)
{
    UINT32 i;
    for (i = 0; i < json->count; i++)
    {
        if (json->keys) WindowsDeleteString(json->keys[i]);
        if (json->values[i]) IJsonValue_Release(json->values[i]);
    }
    json->count = 0;
}

static void sys_json_destroy(struct sys_json *json)
{
    sys_json_clear(json);
    free(json->keys);
    free(json->values);
    WindowsDeleteString(json->string);
    free(json);
}

static HRESULT sys_json_create(enum sys_json_kind kind, struct sys_json **out)
{
    struct sys_json *json;

    *out = NULL;
    if (!(json = calloc(1, sizeof(*json)))) return E_OUTOFMEMORY;
    json->IJsonValue_iface.lpVtbl = &sys_json_value_vtbl;
    json->IJsonObject_iface.lpVtbl = &sys_json_object_vtbl;
    json->IJsonObjectWithDefaultValues_iface.lpVtbl = &sys_json_defaults_vtbl;
    json->IMap_HSTRING_IJsonValue_iface.lpVtbl = &sys_json_map_vtbl;
    json->IMapView_HSTRING_IJsonValue_iface.lpVtbl = &sys_json_mapview_vtbl;
    json->IIterable_IKeyValuePair_HSTRING_IJsonValue_iface.lpVtbl = &sys_json_pairs_vtbl;
    json->IJsonArray_iface.lpVtbl = &sys_json_array_vtbl;
    json->IVector_IJsonValue_iface.lpVtbl = &sys_json_vector_vtbl;
    json->IVectorView_IJsonValue_iface.lpVtbl = &sys_json_vectorview_vtbl;
    json->IIterable_IJsonValue_iface.lpVtbl = &sys_json_iterable_vtbl;
    json->IStringable_iface.lpVtbl = &sys_json_stringable_vtbl;
    json->ref = 1;
    json->kind = kind;
    *out = json;
    return S_OK;
}

/* our implementation behind any IJsonValue, or NULL for a foreign one */
static struct sys_json *sys_json_from_iface(IJsonValue *iface)
{
    IJsonValue *value;
    struct sys_json *json;
    if (!iface) return NULL;
    if (FAILED(IJsonValue_QueryInterface(iface, &IID_IJsonValue, (void **)&value))) return NULL;
    json = impl_from_IJsonValue(value);
    IJsonValue_Release(value);
    return json->IJsonValue_iface.lpVtbl == &sys_json_value_vtbl ? json : NULL;
}

static HRESULT sys_json_reserve(struct sys_json *json, UINT32 count)
{
    UINT32 capacity;
    IJsonValue **values;
    HSTRING *keys;

    if (count <= json->capacity) return S_OK;
    capacity = json->capacity ? json->capacity * 2 : 8;
    if (capacity < count) capacity = count;
    if (!(values = realloc(json->values, capacity * sizeof(*values)))) return E_OUTOFMEMORY;
    json->values = values;
    if (json->kind == JSON_OBJECT)
    {
        if (!(keys = realloc(json->keys, capacity * sizeof(*keys)))) return E_OUTOFMEMORY;
        json->keys = keys;
    }
    json->capacity = capacity;
    return S_OK;
}

static LONG sys_json_find(struct sys_json *json, HSTRING key)
{
    UINT32 i;
    INT32 order;
    for (i = 0; i < json->count; i++)
        if (SUCCEEDED(WindowsCompareStringOrdinal(json->keys[i], key, &order)) && !order) return (LONG)i;
    return -1;
}

/* object: set (replace or append), takes a reference on value */
static HRESULT sys_json_set(struct sys_json *json, HSTRING key, IJsonValue *value, boolean *replaced)
{
    LONG i;
    HRESULT hr;
    HSTRING key_copy;

    if (replaced) *replaced = FALSE;
    if (!value) return E_INVALIDARG;
    EnterCriticalSection(&uwpshim_cs);
    if ((i = sys_json_find(json, key)) >= 0)
    {
        IJsonValue *old = json->values[i];
        json->values[i] = value;
        IJsonValue_AddRef(value);
        LeaveCriticalSection(&uwpshim_cs);
        IJsonValue_Release(old);
        if (replaced) *replaced = TRUE;
        return S_OK;
    }
    if (FAILED(hr = sys_json_reserve(json, json->count + 1)) || FAILED(hr = WindowsDuplicateString(key, &key_copy)))
    {
        LeaveCriticalSection(&uwpshim_cs);
        return hr;
    }
    json->keys[json->count] = key_copy;
    json->values[json->count] = value;
    IJsonValue_AddRef(value);
    json->count++;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

/* array: insert at index, takes a reference */
static HRESULT sys_json_insert(struct sys_json *json, UINT32 index, IJsonValue *value)
{
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    EnterCriticalSection(&uwpshim_cs);
    if (index > json->count) hr = E_BOUNDS;
    else if (SUCCEEDED(hr = sys_json_reserve(json, json->count + 1)))
    {
        memmove(&json->values[index + 1], &json->values[index], (json->count - index) * sizeof(*json->values));
        json->values[index] = value;
        IJsonValue_AddRef(value);
        json->count++;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

/* ------------------------------------------------------------------------
 * Parser
 * ------------------------------------------------------------------------ */
struct sys_json_parser
{
    const WCHAR *p;
    int depth;
};

static void sys_json_skip_ws(struct sys_json_parser *parser)
{
    while (*parser->p == ' ' || *parser->p == '\t' || *parser->p == '\r' || *parser->p == '\n') parser->p++;
}

static HRESULT sys_json_parse_value(struct sys_json_parser *parser, struct sys_json **out);

static HRESULT sys_json_parse_string(struct sys_json_parser *parser, HSTRING *out)
{
    WCHAR *buf;
    size_t n = 0, capacity;
    const WCHAR *p = parser->p;
    HRESULT hr;

    *out = NULL;
    if (*p != '"') return WEB_E_INVALID_JSON_STRING;
    p++;
    capacity = wcslen(p) + 1;
    if (!(buf = malloc(capacity * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    while (*p && *p != '"')
    {
        if (*p == '\\')
        {
            p++;
            switch (*p)
            {
            case '"': buf[n++] = '"'; break;
            case '\\': buf[n++] = '\\'; break;
            case '/': buf[n++] = '/'; break;
            case 'b': buf[n++] = '\b'; break;
            case 'f': buf[n++] = '\f'; break;
            case 'n': buf[n++] = '\n'; break;
            case 'r': buf[n++] = '\r'; break;
            case 't': buf[n++] = '\t'; break;
            case 'u':
            {
                WCHAR code = 0;
                int i;
                for (i = 1; i <= 4; i++)
                {
                    WCHAR c = p[i];
                    int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
                    if (v < 0)
                    {
                        free(buf);
                        return WEB_E_INVALID_JSON_STRING;
                    }
                    code = (WCHAR)((code << 4) | v);
                }
                buf[n++] = code;
                p += 4;
                break;
            }
            default:
                free(buf);
                return WEB_E_INVALID_JSON_STRING;
            }
            p++;
        }
        else if ((unsigned)*p < 0x20)
        {
            free(buf);
            return WEB_E_INVALID_JSON_STRING;
        }
        else buf[n++] = *p++;
    }
    if (*p != '"')
    {
        free(buf);
        return WEB_E_INVALID_JSON_STRING;
    }
    parser->p = p + 1;
    hr = WindowsCreateString(buf, (UINT32)n, out);
    free(buf);
    return hr;
}

static HRESULT sys_json_parse_value(struct sys_json_parser *parser, struct sys_json **out)
{
    struct sys_json *json = NULL;
    HRESULT hr;

    *out = NULL;
    if (++parser->depth > 256) return WEB_E_INVALID_JSON_STRING;
    sys_json_skip_ws(parser);
    switch (*parser->p)
    {
    case '{':
        if (FAILED(hr = sys_json_create(JSON_OBJECT, &json))) break;
        parser->p++;
        sys_json_skip_ws(parser);
        if (*parser->p == '}')
        {
            parser->p++;
            break;
        }
        for (;;)
        {
            HSTRING key;
            struct sys_json *member;
            sys_json_skip_ws(parser);
            if (FAILED(hr = sys_json_parse_string(parser, &key))) break;
            sys_json_skip_ws(parser);
            if (*parser->p != ':')
            {
                WindowsDeleteString(key);
                hr = WEB_E_INVALID_JSON_STRING;
                break;
            }
            parser->p++;
            if (FAILED(hr = sys_json_parse_value(parser, &member)))
            {
                WindowsDeleteString(key);
                break;
            }
            hr = sys_json_set(json, key, &member->IJsonValue_iface, NULL);
            IJsonValue_Release(&member->IJsonValue_iface);
            WindowsDeleteString(key);
            if (FAILED(hr)) break;
            sys_json_skip_ws(parser);
            if (*parser->p == ',')
            {
                parser->p++;
                continue;
            }
            if (*parser->p == '}')
            {
                parser->p++;
                break;
            }
            hr = WEB_E_INVALID_JSON_STRING;
            break;
        }
        break;
    case '[':
        if (FAILED(hr = sys_json_create(JSON_ARRAY, &json))) break;
        parser->p++;
        sys_json_skip_ws(parser);
        if (*parser->p == ']')
        {
            parser->p++;
            break;
        }
        for (;;)
        {
            struct sys_json *item;
            if (FAILED(hr = sys_json_parse_value(parser, &item))) break;
            hr = sys_json_insert(json, json->count, &item->IJsonValue_iface);
            IJsonValue_Release(&item->IJsonValue_iface);
            if (FAILED(hr)) break;
            sys_json_skip_ws(parser);
            if (*parser->p == ',')
            {
                parser->p++;
                continue;
            }
            if (*parser->p == ']')
            {
                parser->p++;
                break;
            }
            hr = WEB_E_INVALID_JSON_STRING;
            break;
        }
        break;
    case '"':
        if (FAILED(hr = sys_json_create(JSON_STRING, &json))) break;
        hr = sys_json_parse_string(parser, &json->string);
        break;
    case 't':
    case 'f':
    case 'n':
        if (!wcsncmp(parser->p, L"true", 4)) { hr = sys_json_create(JSON_BOOLEAN, &json); if (json) json->b = TRUE; parser->p += 4; }
        else if (!wcsncmp(parser->p, L"false", 5)) { hr = sys_json_create(JSON_BOOLEAN, &json); parser->p += 5; }
        else if (!wcsncmp(parser->p, L"null", 4)) { hr = sys_json_create(JSON_NULL, &json); parser->p += 4; }
        else hr = WEB_E_INVALID_JSON_STRING;
        break;
    default:
        if (*parser->p == '-' || (*parser->p >= '0' && *parser->p <= '9'))
        {
            WCHAR *end;
            double value = wcstod(parser->p, &end);
            if (end == parser->p) hr = WEB_E_INVALID_JSON_NUMBER;
            else if (SUCCEEDED(hr = sys_json_create(JSON_NUMBER, &json)))
            {
                json->number = value;
                parser->p = end;
            }
        }
        else hr = WEB_E_INVALID_JSON_STRING;
        break;
    }
    parser->depth--;
    if (FAILED(hr))
    {
        if (json) IJsonValue_Release(&json->IJsonValue_iface);
        return hr;
    }
    *out = json;
    return S_OK;
}

static HRESULT sys_json_parse(HSTRING input, enum sys_json_kind required, struct sys_json **out)
{
    struct sys_json_parser parser = { hstring_wide(input), 0 };
    struct sys_json *json;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = sys_json_parse_value(&parser, &json)))
    {
        WARN("invalid JSON at offset %u (hr %#lx)\n", (unsigned)(parser.p - hstring_wide(input)), (unsigned long)hr);
        return hr;
    }
    sys_json_skip_ws(&parser);
    if (*parser.p || (required != JSON_NULL && json->kind != required))
    {
        WARN("trailing data or wrong kind (%d, wanted %d)\n", json->kind, required);
        IJsonValue_Release(&json->IJsonValue_iface);
        return WEB_E_INVALID_JSON_STRING;
    }
    *out = json;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Serializer
 * ------------------------------------------------------------------------ */
struct sys_json_writer
{
    WCHAR *buf;
    size_t len;
    size_t capacity;
    HRESULT hr;
};

static void sys_json_write(struct sys_json_writer *w, const WCHAR *str, size_t len)
{
    if (FAILED(w->hr)) return;
    if (w->len + len + 1 > w->capacity)
    {
        size_t capacity = w->capacity ? w->capacity * 2 : 256;
        WCHAR *buf;
        while (capacity < w->len + len + 1) capacity *= 2;
        if (!(buf = realloc(w->buf, capacity * sizeof(WCHAR))))
        {
            w->hr = E_OUTOFMEMORY;
            return;
        }
        w->buf = buf;
        w->capacity = capacity;
    }
    memcpy(w->buf + w->len, str, len * sizeof(WCHAR));
    w->len += len;
    w->buf[w->len] = 0;
}

static void sys_json_write_string(struct sys_json_writer *w, HSTRING str)
{
    UINT32 len = 0, i;
    const WCHAR *s = WindowsGetStringRawBuffer(str, &len);

    sys_json_write(w, L"\"", 1);
    for (i = 0; i < len; i++)
    {
        WCHAR c = s[i], esc[8];
        switch (c)
        {
        case '"': sys_json_write(w, L"\\\"", 2); break;
        case '\\': sys_json_write(w, L"\\\\", 2); break;
        case '\b': sys_json_write(w, L"\\b", 2); break;
        case '\f': sys_json_write(w, L"\\f", 2); break;
        case '\n': sys_json_write(w, L"\\n", 2); break;
        case '\r': sys_json_write(w, L"\\r", 2); break;
        case '\t': sys_json_write(w, L"\\t", 2); break;
        default:
            if ((unsigned)c < 0x20)
            {
                swprintf(esc, ARRAY_SIZE(esc), L"\\u%04x", (unsigned)c);
                sys_json_write(w, esc, 6);
            }
            else sys_json_write(w, &c, 1);
        }
    }
    sys_json_write(w, L"\"", 1);
}

static void sys_json_write_number(struct sys_json_writer *w, double value)
{
    WCHAR buf[40];
    if (isnan(value) || isinf(value))
    {
        sys_json_write(w, L"null", 4);
        return;
    }
    if (value == floor(value) && fabs(value) < 1e15)
        swprintf(buf, ARRAY_SIZE(buf), L"%.0f", value);
    else
    {
        swprintf(buf, ARRAY_SIZE(buf), L"%.15g", value);
        if (wcstod(buf, NULL) != value) swprintf(buf, ARRAY_SIZE(buf), L"%.17g", value);
    }
    sys_json_write(w, buf, wcslen(buf));
}

static void sys_json_write_value(struct sys_json_writer *w, IJsonValue *value)
{
    struct sys_json *json = sys_json_from_iface(value);
    UINT32 i;

    if (!json)
    {
        /* foreign IJsonValue implementation: use its Stringify */
        HSTRING str = NULL;
        if (value && SUCCEEDED(IJsonValue_Stringify(value, &str)))
        {
            sys_json_write(w, hstring_wide(str), WindowsGetStringLen(str));
            WindowsDeleteString(str);
        }
        else sys_json_write(w, L"null", 4);
        return;
    }
    switch (json->kind)
    {
    case JSON_NULL: sys_json_write(w, L"null", 4); break;
    case JSON_BOOLEAN: sys_json_write(w, json->b ? L"true" : L"false", json->b ? 4 : 5); break;
    case JSON_NUMBER: sys_json_write_number(w, json->number); break;
    case JSON_STRING: sys_json_write_string(w, json->string); break;
    case JSON_ARRAY:
        sys_json_write(w, L"[", 1);
        for (i = 0; i < json->count; i++)
        {
            if (i) sys_json_write(w, L",", 1);
            sys_json_write_value(w, json->values[i]);
        }
        sys_json_write(w, L"]", 1);
        break;
    case JSON_OBJECT:
        sys_json_write(w, L"{", 1);
        for (i = 0; i < json->count; i++)
        {
            if (i) sys_json_write(w, L",", 1);
            sys_json_write_string(w, json->keys[i]);
            sys_json_write(w, L":", 1);
            sys_json_write_value(w, json->values[i]);
        }
        sys_json_write(w, L"}", 1);
        break;
    }
}

static HRESULT sys_json_stringify(struct sys_json *json, HSTRING *out)
{
    struct sys_json_writer w = { NULL, 0, 0, S_OK };
    HRESULT hr;

    *out = NULL;
    EnterCriticalSection(&uwpshim_cs);
    sys_json_write_value(&w, &json->IJsonValue_iface);
    LeaveCriticalSection(&uwpshim_cs);
    hr = FAILED(w.hr) ? w.hr : WindowsCreateString(w.buf ? w.buf : L"", (UINT32)w.len, out);
    free(w.buf);
    return hr;
}

/* ------------------------------------------------------------------------
 * IJsonValue (primary) + IInspectable plumbing shared by all interfaces
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE sys_json_QueryInterface(IJsonValue *iface, REFIID iid, void **out)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    size_t i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = json->kind == JSON_OBJECT ? (void *)&json->IJsonObject_iface
             : json->kind == JSON_ARRAY ? (void *)&json->IJsonArray_iface : (void *)&json->IJsonValue_iface;
    else
    {
        for (i = 0; i < ARRAY_SIZE(sys_json_qi_table); i++)
        {
            if (IsEqualGUID(iid, sys_json_qi_table[i].iid) && (sys_json_qi_table[i].kinds & JK(json->kind)))
            {
                *out = (char *)json + sys_json_qi_table[i].offset;
                break;
            }
        }
    }
    if (!*out)
    {
        TRACE("json (kind %d): %s not supported, returning E_NOINTERFACE\n", json->kind, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG STDMETHODCALLTYPE sys_json_AddRef(IJsonValue *iface)
{
    return InterlockedIncrement(&impl_from_IJsonValue(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_json_Release(IJsonValue *iface)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    ULONG ref = InterlockedDecrement(&json->ref);
    if (!ref) sys_json_destroy(json);
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_json_GetIids(IJsonValue *iface, ULONG *iid_count, IID **iids)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    size_t i;
    ULONG n = 0;

    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(ARRAY_SIZE(sys_json_qi_table) * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    for (i = 0; i < ARRAY_SIZE(sys_json_qi_table); i++)
        if (sys_json_qi_table[i].kinds & JK(json->kind)) (*iids)[n++] = *sys_json_qi_table[i].iid;
    *iid_count = n;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_GetRuntimeClassName(IJsonValue *iface, HSTRING *class_name)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!class_name) return E_POINTER;
    return hstring_from_wide(json->kind == JSON_OBJECT ? L"Windows.Data.Json.JsonObject"
                             : json->kind == JSON_ARRAY ? L"Windows.Data.Json.JsonArray" : L"Windows.Data.Json.JsonValue", class_name);
}
static HRESULT STDMETHODCALLTYPE sys_json_GetTrustLevel(IJsonValue *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_get_ValueType(IJsonValue *iface, JsonValueType *value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    switch (json->kind)
    {
    case JSON_NULL: *value = JsonValueType_Null; break;
    case JSON_BOOLEAN: *value = JsonValueType_Boolean; break;
    case JSON_NUMBER: *value = JsonValueType_Number; break;
    case JSON_STRING: *value = JsonValueType_String; break;
    case JSON_ARRAY: *value = JsonValueType_Array; break;
    default: *value = JsonValueType_Object; break;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_Stringify(IJsonValue *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return sys_json_stringify(impl_from_IJsonValue(iface), value);
}
static HRESULT STDMETHODCALLTYPE sys_json_GetString(IJsonValue *iface, HSTRING *value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (json->kind != JSON_STRING) return E_ILLEGAL_METHOD_CALL;
    return WindowsDuplicateString(json->string, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_GetNumber(IJsonValue *iface, DOUBLE *value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = 0;
    if (json->kind != JSON_NUMBER) return E_ILLEGAL_METHOD_CALL;
    *value = json->number;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_GetBoolean(IJsonValue *iface, boolean *value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = FALSE;
    if (json->kind != JSON_BOOLEAN) return E_ILLEGAL_METHOD_CALL;
    *value = json->b;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_GetArray(IJsonValue *iface, IJsonArray **value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (json->kind != JSON_ARRAY) return E_ILLEGAL_METHOD_CALL;
    *value = &json->IJsonArray_iface;
    IJsonArray_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_GetObject(IJsonValue *iface, IJsonObject **value)
{
    struct sys_json *json = impl_from_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (json->kind != JSON_OBJECT) return E_ILLEGAL_METHOD_CALL;
    *value = &json->IJsonObject_iface;
    IJsonObject_AddRef(*value);
    return S_OK;
}

static const IJsonValueVtbl sys_json_value_vtbl =
{
    sys_json_QueryInterface,
    sys_json_AddRef,
    sys_json_Release,
    sys_json_GetIids,
    sys_json_GetRuntimeClassName,
    sys_json_GetTrustLevel,
    sys_json_get_ValueType,
    sys_json_Stringify,
    sys_json_GetString,
    sys_json_GetNumber,
    sys_json_GetBoolean,
    sys_json_GetArray,
    sys_json_GetObject,
};

DEFINE_IINSPECTABLE(sys_json_object, IJsonObject, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_defaults, IJsonObjectWithDefaultValues, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_map, IMap_HSTRING_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_mapview, IMapView_HSTRING_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_pairs, IIterable_IKeyValuePair_HSTRING_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_array, IJsonArray, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_vector, IVector_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_vectorview, IVectorView_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_iterable, IIterable_IJsonValue, struct sys_json, IJsonValue_iface)
DEFINE_IINSPECTABLE(sys_json_stringable, IStringable, struct sys_json, IJsonValue_iface)

/* ------------------------------------------------------------------------
 * IJsonObject / IJsonObjectWithDefaultValues
 * ------------------------------------------------------------------------ */
static HRESULT sys_json_lookup(struct sys_json *json, HSTRING name, IJsonValue **value)
{
    LONG i;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if ((i = sys_json_find(json, name)) >= 0)
    {
        *value = json->values[i];
        IJsonValue_AddRef(*value);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return *value ? S_OK : WEB_E_JSON_VALUE_NOT_FOUND;
}

static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedValue(IJsonObject *iface, HSTRING name, IJsonValue **value)
{
    if (!value) return E_POINTER;
    return sys_json_lookup(impl_from_IJsonObject(iface), name, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_object_SetNamedValue(IJsonObject *iface, HSTRING name, IJsonValue *value)
{
    return sys_json_set(impl_from_IJsonObject(iface), name, value, NULL);
}
static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedObject(IJsonObject *iface, HSTRING name, IJsonObject **value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_lookup(impl_from_IJsonObject(iface), name, &v))) return hr;
    hr = IJsonValue_GetObject(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedArray(IJsonObject *iface, HSTRING name, IJsonArray **value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_lookup(impl_from_IJsonObject(iface), name, &v))) return hr;
    hr = IJsonValue_GetArray(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedString(IJsonObject *iface, HSTRING name, HSTRING *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_lookup(impl_from_IJsonObject(iface), name, &v))) return hr;
    hr = IJsonValue_GetString(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedNumber(IJsonObject *iface, HSTRING name, DOUBLE *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    if (FAILED(hr = sys_json_lookup(impl_from_IJsonObject(iface), name, &v))) return hr;
    hr = IJsonValue_GetNumber(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_object_GetNamedBoolean(IJsonObject *iface, HSTRING name, boolean *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = FALSE;
    if (FAILED(hr = sys_json_lookup(impl_from_IJsonObject(iface), name, &v))) return hr;
    hr = IJsonValue_GetBoolean(v, value);
    IJsonValue_Release(v);
    return hr;
}

static const IJsonObjectVtbl sys_json_object_vtbl =
{
    sys_json_object_QueryInterface,
    sys_json_object_AddRef,
    sys_json_object_Release,
    sys_json_object_GetIids,
    sys_json_object_GetRuntimeClassName,
    sys_json_object_GetTrustLevel,
    sys_json_object_GetNamedValue,
    sys_json_object_SetNamedValue,
    sys_json_object_GetNamedObject,
    sys_json_object_GetNamedArray,
    sys_json_object_GetNamedString,
    sys_json_object_GetNamedNumber,
    sys_json_object_GetNamedBoolean,
};

static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedValueOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                          IJsonValue *default_value, IJsonValue **result)
{
    if (!result) return E_POINTER;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, result))) return S_OK;
    *result = default_value;
    if (*result) IJsonValue_AddRef(*result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedObjectOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                           IJsonObject *default_value, IJsonObject **result)
{
    IJsonValue *v;
    if (!result) return E_POINTER;
    *result = NULL;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, &v)))
    {
        HRESULT hr = IJsonValue_GetObject(v, result);
        IJsonValue_Release(v);
        if (SUCCEEDED(hr)) return S_OK;
    }
    *result = default_value;
    if (*result) IJsonObject_AddRef(*result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedStringOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                           HSTRING default_value, HSTRING *result)
{
    IJsonValue *v;
    if (!result) return E_POINTER;
    *result = NULL;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, &v)))
    {
        HRESULT hr = IJsonValue_GetString(v, result);
        IJsonValue_Release(v);
        if (SUCCEEDED(hr)) return S_OK;
    }
    return WindowsDuplicateString(default_value, result);
}
static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedArrayOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                          IJsonArray *default_value, IJsonArray **result)
{
    IJsonValue *v;
    if (!result) return E_POINTER;
    *result = NULL;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, &v)))
    {
        HRESULT hr = IJsonValue_GetArray(v, result);
        IJsonValue_Release(v);
        if (SUCCEEDED(hr)) return S_OK;
    }
    *result = default_value;
    if (*result) IJsonArray_AddRef(*result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedNumberOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                           DOUBLE default_value, DOUBLE *result)
{
    IJsonValue *v;
    if (!result) return E_POINTER;
    *result = default_value;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, &v)))
    {
        if (FAILED(IJsonValue_GetNumber(v, result))) *result = default_value;
        IJsonValue_Release(v);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_defaults_GetNamedBooleanOrDefault(IJsonObjectWithDefaultValues *iface, HSTRING name,
                                                                            boolean default_value, boolean *result)
{
    IJsonValue *v;
    if (!result) return E_POINTER;
    *result = default_value;
    if (SUCCEEDED(sys_json_lookup(impl_from_IJsonObjectWithDefaultValues(iface), name, &v)))
    {
        if (FAILED(IJsonValue_GetBoolean(v, result))) *result = default_value;
        IJsonValue_Release(v);
    }
    return S_OK;
}

static const IJsonObjectWithDefaultValuesVtbl sys_json_defaults_vtbl =
{
    sys_json_defaults_QueryInterface,
    sys_json_defaults_AddRef,
    sys_json_defaults_Release,
    sys_json_defaults_GetIids,
    sys_json_defaults_GetRuntimeClassName,
    sys_json_defaults_GetTrustLevel,
    sys_json_defaults_GetNamedValueOrDefault,
    sys_json_defaults_GetNamedObjectOrDefault,
    sys_json_defaults_GetNamedStringOrDefault,
    sys_json_defaults_GetNamedArrayOrDefault,
    sys_json_defaults_GetNamedNumberOrDefault,
    sys_json_defaults_GetNamedBooleanOrDefault,
};

/* ------------------------------------------------------------------------
 * IMap<HSTRING,IJsonValue> / IMapView / IIterable<IKeyValuePair>
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE sys_json_map_Lookup(IMap_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue **value)
{
    HRESULT hr;
    if (!value) return E_POINTER;
    hr = sys_json_lookup(impl_from_IMap_HSTRING_IJsonValue(iface), key, value);
    return hr == WEB_E_JSON_VALUE_NOT_FOUND ? E_BOUNDS : hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_map_get_Size(IMap_HSTRING_IJsonValue *iface, unsigned int *size)
{
    if (!size) return E_POINTER;
    *size = impl_from_IMap_HSTRING_IJsonValue(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_map_HasKey(IMap_HSTRING_IJsonValue *iface, HSTRING key, boolean *found)
{
    struct sys_json *json = impl_from_IMap_HSTRING_IJsonValue(iface);
    if (!found) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *found = sys_json_find(json, key) >= 0;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_map_GetView(IMap_HSTRING_IJsonValue *iface, IMapView_HSTRING_IJsonValue **view)
{
    struct sys_json *json = impl_from_IMap_HSTRING_IJsonValue(iface);
    if (!view) return E_POINTER;
    *view = &json->IMapView_HSTRING_IJsonValue_iface;
    IMapView_HSTRING_IJsonValue_AddRef(*view);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_map_Insert(IMap_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue *value, boolean *replaced)
{
    if (!replaced) return E_POINTER;
    return sys_json_set(impl_from_IMap_HSTRING_IJsonValue(iface), key, value, replaced);
}
static HRESULT STDMETHODCALLTYPE sys_json_map_Remove(IMap_HSTRING_IJsonValue *iface, HSTRING key)
{
    struct sys_json *json = impl_from_IMap_HSTRING_IJsonValue(iface);
    HSTRING old_key = NULL;
    IJsonValue *old_value = NULL;
    LONG i;

    EnterCriticalSection(&uwpshim_cs);
    if ((i = sys_json_find(json, key)) >= 0)
    {
        old_key = json->keys[i];
        old_value = json->values[i];
        memmove(&json->keys[i], &json->keys[i + 1], (json->count - i - 1) * sizeof(*json->keys));
        memmove(&json->values[i], &json->values[i + 1], (json->count - i - 1) * sizeof(*json->values));
        json->count--;
    }
    LeaveCriticalSection(&uwpshim_cs);
    if (i < 0) return E_BOUNDS;
    WindowsDeleteString(old_key);
    IJsonValue_Release(old_value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_map_Clear(IMap_HSTRING_IJsonValue *iface)
{
    EnterCriticalSection(&uwpshim_cs);
    sys_json_clear(impl_from_IMap_HSTRING_IJsonValue(iface));
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static const IMap_HSTRING_IJsonValueVtbl sys_json_map_vtbl =
{
    sys_json_map_QueryInterface,
    sys_json_map_AddRef,
    sys_json_map_Release,
    sys_json_map_GetIids,
    sys_json_map_GetRuntimeClassName,
    sys_json_map_GetTrustLevel,
    sys_json_map_Lookup,
    sys_json_map_get_Size,
    sys_json_map_HasKey,
    sys_json_map_GetView,
    sys_json_map_Insert,
    sys_json_map_Remove,
    sys_json_map_Clear,
};

static HRESULT STDMETHODCALLTYPE sys_json_mapview_Lookup(IMapView_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue **value)
{
    return sys_json_map_Lookup(&impl_from_IMapView_HSTRING_IJsonValue(iface)->IMap_HSTRING_IJsonValue_iface, key, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_mapview_get_Size(IMapView_HSTRING_IJsonValue *iface, unsigned int *size)
{
    return sys_json_map_get_Size(&impl_from_IMapView_HSTRING_IJsonValue(iface)->IMap_HSTRING_IJsonValue_iface, size);
}
static HRESULT STDMETHODCALLTYPE sys_json_mapview_HasKey(IMapView_HSTRING_IJsonValue *iface, HSTRING key, boolean *found)
{
    return sys_json_map_HasKey(&impl_from_IMapView_HSTRING_IJsonValue(iface)->IMap_HSTRING_IJsonValue_iface, key, found);
}
static HRESULT STDMETHODCALLTYPE sys_json_mapview_Split(IMapView_HSTRING_IJsonValue *iface, IMapView_HSTRING_IJsonValue **first,
                                                        IMapView_HSTRING_IJsonValue **second)
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const IMapView_HSTRING_IJsonValueVtbl sys_json_mapview_vtbl =
{
    sys_json_mapview_QueryInterface,
    sys_json_mapview_AddRef,
    sys_json_mapview_Release,
    sys_json_mapview_GetIids,
    sys_json_mapview_GetRuntimeClassName,
    sys_json_mapview_GetTrustLevel,
    sys_json_mapview_Lookup,
    sys_json_mapview_get_Size,
    sys_json_mapview_HasKey,
    sys_json_mapview_Split,
};

/* iteration goes through a snapshot (sys_mapview / sys_vector) so the
 * iterator survives later modifications of the object */
static HRESULT STDMETHODCALLTYPE sys_json_pairs_First(IIterable_IKeyValuePair_HSTRING_IJsonValue *iface,
                                                      IIterator_IKeyValuePair_HSTRING_IJsonValue **value)
{
    struct sys_json *json = impl_from_IIterable_IKeyValuePair_HSTRING_IJsonValue(iface);
    ISysMapView *snapshot;
    ISysIterable *iterable;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    hr = sys_mapview_create(&sys_mapview_type_jsonvalue, json->keys, (IUnknown **)json->values, json->count, &snapshot);
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr)) return hr;
    hr = snapshot->lpVtbl->QueryInterface(snapshot, &IID_IIterable_IKeyValuePair_HSTRING_IJsonValue, (void **)&iterable);
    snapshot->lpVtbl->Release(snapshot);
    if (FAILED(hr)) return hr;
    hr = iterable->lpVtbl->First(iterable, (void **)value);
    iterable->lpVtbl->Release(iterable);
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_IJsonValueVtbl sys_json_pairs_vtbl =
{
    sys_json_pairs_QueryInterface,
    sys_json_pairs_AddRef,
    sys_json_pairs_Release,
    sys_json_pairs_GetIids,
    sys_json_pairs_GetRuntimeClassName,
    sys_json_pairs_GetTrustLevel,
    sys_json_pairs_First,
};

/* ------------------------------------------------------------------------
 * IJsonArray / IVector<IJsonValue> / IVectorView / IIterable
 * ------------------------------------------------------------------------ */
static HRESULT sys_json_get_at(struct sys_json *json, UINT32 index, IJsonValue **value)
{
    HRESULT hr = S_OK;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= json->count) hr = E_BOUNDS;
    else
    {
        *value = json->values[index];
        IJsonValue_AddRef(*value);
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

static HRESULT STDMETHODCALLTYPE sys_json_array_GetObjectAt(IJsonArray *iface, UINT32 index, IJsonObject **value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_get_at(impl_from_IJsonArray(iface), index, &v))) return hr;
    hr = IJsonValue_GetObject(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_array_GetArrayAt(IJsonArray *iface, UINT32 index, IJsonArray **value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_get_at(impl_from_IJsonArray(iface), index, &v))) return hr;
    hr = IJsonValue_GetArray(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_array_GetStringAt(IJsonArray *iface, UINT32 index, HSTRING *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_get_at(impl_from_IJsonArray(iface), index, &v))) return hr;
    hr = IJsonValue_GetString(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_array_GetNumberAt(IJsonArray *iface, UINT32 index, DOUBLE *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    if (FAILED(hr = sys_json_get_at(impl_from_IJsonArray(iface), index, &v))) return hr;
    hr = IJsonValue_GetNumber(v, value);
    IJsonValue_Release(v);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_json_array_GetBooleanAt(IJsonArray *iface, UINT32 index, boolean *value)
{
    IJsonValue *v;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = FALSE;
    if (FAILED(hr = sys_json_get_at(impl_from_IJsonArray(iface), index, &v))) return hr;
    hr = IJsonValue_GetBoolean(v, value);
    IJsonValue_Release(v);
    return hr;
}

static const IJsonArrayVtbl sys_json_array_vtbl =
{
    sys_json_array_QueryInterface,
    sys_json_array_AddRef,
    sys_json_array_Release,
    sys_json_array_GetIids,
    sys_json_array_GetRuntimeClassName,
    sys_json_array_GetTrustLevel,
    sys_json_array_GetObjectAt,
    sys_json_array_GetArrayAt,
    sys_json_array_GetStringAt,
    sys_json_array_GetNumberAt,
    sys_json_array_GetBooleanAt,
};

static HRESULT STDMETHODCALLTYPE sys_json_vector_GetAt(IVector_IJsonValue *iface, UINT32 index, IJsonValue **value)
{
    if (!value) return E_POINTER;
    return sys_json_get_at(impl_from_IVector_IJsonValue(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_get_Size(IVector_IJsonValue *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVector_IJsonValue(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_GetView(IVector_IJsonValue *iface, IVectorView_IJsonValue **value)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    if (!value) return E_POINTER;
    *value = &json->IVectorView_IJsonValue_iface;
    IVectorView_IJsonValue_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_IndexOf(IVector_IJsonValue *iface, IJsonValue *element, UINT32 *index, BOOLEAN *found)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    EnterCriticalSection(&uwpshim_cs);
    for (i = 0; i < json->count; i++)
    {
        if (json->values[i] == element)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_SetAt(IVector_IJsonValue *iface, UINT32 index, IJsonValue *value)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    IJsonValue *old;
    if (!value) return E_INVALIDARG;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= json->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    old = json->values[index];
    json->values[index] = value;
    IJsonValue_AddRef(value);
    LeaveCriticalSection(&uwpshim_cs);
    IJsonValue_Release(old);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_InsertAt(IVector_IJsonValue *iface, UINT32 index, IJsonValue *value)
{
    return sys_json_insert(impl_from_IVector_IJsonValue(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_RemoveAt(IVector_IJsonValue *iface, UINT32 index)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    IJsonValue *old;
    EnterCriticalSection(&uwpshim_cs);
    if (index >= json->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    old = json->values[index];
    memmove(&json->values[index], &json->values[index + 1], (json->count - index - 1) * sizeof(*json->values));
    json->count--;
    LeaveCriticalSection(&uwpshim_cs);
    IJsonValue_Release(old);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_Append(IVector_IJsonValue *iface, IJsonValue *value)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    return sys_json_insert(json, json->count, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_RemoveAtEnd(IVector_IJsonValue *iface)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    if (!json->count) return E_BOUNDS;
    return sys_json_vector_RemoveAt(iface, json->count - 1);
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_Clear(IVector_IJsonValue *iface)
{
    EnterCriticalSection(&uwpshim_cs);
    sys_json_clear(impl_from_IVector_IJsonValue(iface));
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_GetMany(IVector_IJsonValue *iface, UINT32 start, UINT32 size, IJsonValue **items, UINT32 *count)
{
    struct sys_json *json = impl_from_IVector_IJsonValue(iface);
    UINT32 i, n = 0;
    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    if (start > json->count)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_BOUNDS;
    }
    for (i = start; i < json->count && n < size; i++, n++)
    {
        items[n] = json->values[i];
        IJsonValue_AddRef(items[n]);
    }
    LeaveCriticalSection(&uwpshim_cs);
    *count = n;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vector_ReplaceAll(IVector_IJsonValue *iface, UINT32 count, IJsonValue **items)
{
    UINT32 i;
    HRESULT hr;
    if (count && !items) return E_POINTER;
    if (FAILED(hr = sys_json_vector_Clear(iface))) return hr;
    for (i = 0; i < count; i++)
        if (FAILED(hr = sys_json_vector_Append(iface, items[i]))) return hr;
    return S_OK;
}

static const IVector_IJsonValueVtbl sys_json_vector_vtbl =
{
    sys_json_vector_QueryInterface,
    sys_json_vector_AddRef,
    sys_json_vector_Release,
    sys_json_vector_GetIids,
    sys_json_vector_GetRuntimeClassName,
    sys_json_vector_GetTrustLevel,
    sys_json_vector_GetAt,
    sys_json_vector_get_Size,
    sys_json_vector_GetView,
    sys_json_vector_IndexOf,
    sys_json_vector_SetAt,
    sys_json_vector_InsertAt,
    sys_json_vector_RemoveAt,
    sys_json_vector_Append,
    sys_json_vector_RemoveAtEnd,
    sys_json_vector_Clear,
    sys_json_vector_GetMany,
    sys_json_vector_ReplaceAll,
};

static HRESULT STDMETHODCALLTYPE sys_json_vectorview_GetAt(IVectorView_IJsonValue *iface, UINT32 index, IJsonValue **value)
{
    if (!value) return E_POINTER;
    return sys_json_get_at(impl_from_IVectorView_IJsonValue(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE sys_json_vectorview_get_Size(IVectorView_IJsonValue *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVectorView_IJsonValue(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_json_vectorview_IndexOf(IVectorView_IJsonValue *iface, IJsonValue *element, UINT32 *index, BOOLEAN *found)
{
    return sys_json_vector_IndexOf(&impl_from_IVectorView_IJsonValue(iface)->IVector_IJsonValue_iface, element, index, found);
}
static HRESULT STDMETHODCALLTYPE sys_json_vectorview_GetMany(IVectorView_IJsonValue *iface, UINT32 start, UINT32 size, IJsonValue **items, UINT32 *count)
{
    return sys_json_vector_GetMany(&impl_from_IVectorView_IJsonValue(iface)->IVector_IJsonValue_iface, start, size, items, count);
}

static const IVectorView_IJsonValueVtbl sys_json_vectorview_vtbl =
{
    sys_json_vectorview_QueryInterface,
    sys_json_vectorview_AddRef,
    sys_json_vectorview_Release,
    sys_json_vectorview_GetIids,
    sys_json_vectorview_GetRuntimeClassName,
    sys_json_vectorview_GetTrustLevel,
    sys_json_vectorview_GetAt,
    sys_json_vectorview_get_Size,
    sys_json_vectorview_IndexOf,
    sys_json_vectorview_GetMany,
};

static HRESULT STDMETHODCALLTYPE sys_json_iterable_First(IIterable_IJsonValue *iface, IIterator_IJsonValue **value)
{
    struct sys_json *json = impl_from_IIterable_IJsonValue(iface);
    ISysVector *snapshot;
    ISysIterable *iterable;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&uwpshim_cs);
    hr = sys_vector_create(&sys_vector_type_jsonvalue, (IUnknown **)json->values, json->count, &snapshot);
    LeaveCriticalSection(&uwpshim_cs);
    if (FAILED(hr)) return hr;
    hr = snapshot->lpVtbl->QueryInterface(snapshot, &IID_IIterable_IJsonValue, (void **)&iterable);
    snapshot->lpVtbl->Release(snapshot);
    if (FAILED(hr)) return hr;
    hr = iterable->lpVtbl->First(iterable, (void **)value);
    iterable->lpVtbl->Release(iterable);
    return hr;
}

static const IIterable_IJsonValueVtbl sys_json_iterable_vtbl =
{
    sys_json_iterable_QueryInterface,
    sys_json_iterable_AddRef,
    sys_json_iterable_Release,
    sys_json_iterable_GetIids,
    sys_json_iterable_GetRuntimeClassName,
    sys_json_iterable_GetTrustLevel,
    sys_json_iterable_First,
};

static HRESULT STDMETHODCALLTYPE sys_json_stringable_ToString(IStringable *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return sys_json_stringify(impl_from_IStringable(iface), value);
}

static const IStringableVtbl sys_json_stringable_vtbl =
{
    sys_json_stringable_QueryInterface,
    sys_json_stringable_AddRef,
    sys_json_stringable_Release,
    sys_json_stringable_GetIids,
    sys_json_stringable_GetRuntimeClassName,
    sys_json_stringable_GetTrustLevel,
    sys_json_stringable_ToString,
};

/* ------------------------------------------------------------------------
 * JsonValue factory: IActivationFactory + IJsonValueStatics + IJsonValueStatics2
 * ------------------------------------------------------------------------ */
struct sys_jsonvalue_factory
{
    IActivationFactory IActivationFactory_iface;
    IJsonValueStatics IJsonValueStatics_iface;
    IJsonValueStatics2 IJsonValueStatics2_iface;
    LONG ref;
};

static const struct iface_entry sys_jsonvalue_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_jsonvalue_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_jsonvalue_factory, IJsonValueStatics),
    IFACE_ENTRY(struct sys_jsonvalue_factory, IJsonValueStatics2),
};

SYS_DEFINE_FACTORY(sys_jsonvalue, struct sys_jsonvalue_factory, sys_jsonvalue_factory_ifaces,
                   L"Windows.Data.Json.JsonValue", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_jsonvalue_statics, IJsonValueStatics, struct sys_jsonvalue_factory)
SYS_DEFINE_STATICS(sys_jsonvalue_statics2, IJsonValueStatics2, struct sys_jsonvalue_factory)

static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics_Parse(IJsonValueStatics *iface, HSTRING input, IJsonValue **value)
{
    struct sys_json *json;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_parse(input, JSON_NULL, &json))) return hr;
    *value = &json->IJsonValue_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics_TryParse(IJsonValueStatics *iface, HSTRING input, IJsonValue **result, boolean *succeeded)
{
    if (!result || !succeeded) return E_POINTER;
    *succeeded = SUCCEEDED(sys_jsonvalue_statics_Parse(iface, input, result));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics_CreateBooleanValue(IJsonValueStatics *iface, boolean input, IJsonValue **value)
{
    struct sys_json *json;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_create(JSON_BOOLEAN, &json))) return hr;
    json->b = input;
    *value = &json->IJsonValue_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics_CreateNumberValue(IJsonValueStatics *iface, DOUBLE input, IJsonValue **value)
{
    struct sys_json *json;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_create(JSON_NUMBER, &json))) return hr;
    json->number = input;
    *value = &json->IJsonValue_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics_CreateStringValue(IJsonValueStatics *iface, HSTRING input, IJsonValue **value)
{
    struct sys_json *json;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_create(JSON_STRING, &json))) return hr;
    if (FAILED(hr = WindowsDuplicateString(input, &json->string)))
    {
        sys_json_destroy(json);
        return hr;
    }
    *value = &json->IJsonValue_iface;
    return S_OK;
}

static const IJsonValueStaticsVtbl sys_jsonvalue_statics_vtbl =
{
    sys_jsonvalue_statics_QueryInterface,
    sys_jsonvalue_statics_AddRef,
    sys_jsonvalue_statics_Release,
    sys_jsonvalue_statics_GetIids,
    sys_jsonvalue_statics_GetRuntimeClassName,
    sys_jsonvalue_statics_GetTrustLevel,
    sys_jsonvalue_statics_Parse,
    sys_jsonvalue_statics_TryParse,
    sys_jsonvalue_statics_CreateBooleanValue,
    sys_jsonvalue_statics_CreateNumberValue,
    sys_jsonvalue_statics_CreateStringValue,
};

static HRESULT STDMETHODCALLTYPE sys_jsonvalue_statics2_CreateNullValue(IJsonValueStatics2 *iface, IJsonValue **value)
{
    struct sys_json *json;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_json_create(JSON_NULL, &json))) return hr;
    *value = &json->IJsonValue_iface;
    return S_OK;
}

static const IJsonValueStatics2Vtbl sys_jsonvalue_statics2_vtbl =
{
    sys_jsonvalue_statics2_QueryInterface,
    sys_jsonvalue_statics2_AddRef,
    sys_jsonvalue_statics2_Release,
    sys_jsonvalue_statics2_GetIids,
    sys_jsonvalue_statics2_GetRuntimeClassName,
    sys_jsonvalue_statics2_GetTrustLevel,
    sys_jsonvalue_statics2_CreateNullValue,
};

static struct sys_jsonvalue_factory sys_jsonvalue_factory_object =
{
    { &sys_jsonvalue_factory_vtbl },
    { &sys_jsonvalue_statics_vtbl },
    { &sys_jsonvalue_statics2_vtbl },
    1,
};
IActivationFactory *sys_jsonvalue_factory = &sys_jsonvalue_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * JsonObject factory: IActivationFactory (default constructor) + IJsonObjectStatics
 * ------------------------------------------------------------------------ */
struct sys_jsonobject_factory
{
    IActivationFactory IActivationFactory_iface;
    IJsonObjectStatics IJsonObjectStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_jsonobject_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_jsonobject_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_jsonobject_factory, IJsonObjectStatics),
};

static HRESULT STDMETHODCALLTYPE sys_jsonobject_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct sys_json *json;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = sys_json_create(JSON_OBJECT, &json))) return hr;
    *instance = (IInspectable *)&json->IJsonObject_iface;
    return S_OK;
}

SYS_DEFINE_FACTORY(sys_jsonobject, struct sys_jsonobject_factory, sys_jsonobject_factory_ifaces,
                   L"Windows.Data.Json.JsonObject", sys_jsonobject_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_jsonobject_statics, IJsonObjectStatics, struct sys_jsonobject_factory)

static HRESULT STDMETHODCALLTYPE sys_jsonobject_statics_Parse(IJsonObjectStatics *iface, HSTRING input, IJsonObject **result)
{
    struct sys_json *json;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = sys_json_parse(input, JSON_OBJECT, &json))) return hr;
    *result = &json->IJsonObject_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonobject_statics_TryParse(IJsonObjectStatics *iface, HSTRING input, IJsonObject **result, boolean *succeeded)
{
    if (!result || !succeeded) return E_POINTER;
    *succeeded = SUCCEEDED(sys_jsonobject_statics_Parse(iface, input, result));
    return S_OK;
}

static const IJsonObjectStaticsVtbl sys_jsonobject_statics_vtbl =
{
    sys_jsonobject_statics_QueryInterface,
    sys_jsonobject_statics_AddRef,
    sys_jsonobject_statics_Release,
    sys_jsonobject_statics_GetIids,
    sys_jsonobject_statics_GetRuntimeClassName,
    sys_jsonobject_statics_GetTrustLevel,
    sys_jsonobject_statics_Parse,
    sys_jsonobject_statics_TryParse,
};

static struct sys_jsonobject_factory sys_jsonobject_factory_object =
{
    { &sys_jsonobject_factory_vtbl },
    { &sys_jsonobject_statics_vtbl },
    1,
};
IActivationFactory *sys_jsonobject_factory = &sys_jsonobject_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * JsonArray factory: IActivationFactory (default constructor) + IJsonArrayStatics
 * ------------------------------------------------------------------------ */
struct sys_jsonarray_factory
{
    IActivationFactory IActivationFactory_iface;
    IJsonArrayStatics IJsonArrayStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_jsonarray_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_jsonarray_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_jsonarray_factory, IJsonArrayStatics),
};

static HRESULT STDMETHODCALLTYPE sys_jsonarray_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct sys_json *json;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = sys_json_create(JSON_ARRAY, &json))) return hr;
    *instance = (IInspectable *)&json->IJsonArray_iface;
    return S_OK;
}

SYS_DEFINE_FACTORY(sys_jsonarray, struct sys_jsonarray_factory, sys_jsonarray_factory_ifaces,
                   L"Windows.Data.Json.JsonArray", sys_jsonarray_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_jsonarray_statics, IJsonArrayStatics, struct sys_jsonarray_factory)

static HRESULT STDMETHODCALLTYPE sys_jsonarray_statics_Parse(IJsonArrayStatics *iface, HSTRING input, IJsonArray **result)
{
    struct sys_json *json;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = sys_json_parse(input, JSON_ARRAY, &json))) return hr;
    *result = &json->IJsonArray_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_jsonarray_statics_TryParse(IJsonArrayStatics *iface, HSTRING input, IJsonArray **result, boolean *succeeded)
{
    if (!result || !succeeded) return E_POINTER;
    *succeeded = SUCCEEDED(sys_jsonarray_statics_Parse(iface, input, result));
    return S_OK;
}

static const IJsonArrayStaticsVtbl sys_jsonarray_statics_vtbl =
{
    sys_jsonarray_statics_QueryInterface,
    sys_jsonarray_statics_AddRef,
    sys_jsonarray_statics_Release,
    sys_jsonarray_statics_GetIids,
    sys_jsonarray_statics_GetRuntimeClassName,
    sys_jsonarray_statics_GetTrustLevel,
    sys_jsonarray_statics_Parse,
    sys_jsonarray_statics_TryParse,
};

static struct sys_jsonarray_factory sys_jsonarray_factory_object =
{
    { &sys_jsonarray_factory_vtbl },
    { &sys_jsonarray_statics_vtbl },
    1,
};
IActivationFactory *sys_jsonarray_factory = &sys_jsonarray_factory_object.IActivationFactory_iface;
