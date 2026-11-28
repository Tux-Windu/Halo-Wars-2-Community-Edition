/* uwpshim - Windows.Foundation.PropertyValue (boxed values: IPropertyValue + IReference<T> / IReferenceArray<T>).
 * Self-contained: the pinterface IIDs below were computed with toolchain/pinterface_iid.py. */

#include "uwpshim_private.h"

#ifndef TYPE_E_TYPEMISMATCH
#define TYPE_E_TYPEMISMATCH ((HRESULT)0x80028CA0)
#endif
#ifndef DISP_E_OVERFLOW
#define DISP_E_OVERFLOW ((HRESULT)0x8002000A)
#endif

struct pv_type
{
    const WCHAR *name;
    GUID ref_iid;    /* IReference<T> */
    GUID array_iid;  /* IReferenceArray<T> */
};

/* Indexed by PropertyType (scalar part); entry 0 (Empty) is unused. */
static const struct pv_type pv_types[] =
{
    { L"Empty", {0}, {0} },
    /* UInt8      */ { L"UInt8", {0xe5198cc8,0x2873,0x55f5,{0xb0,0xa1,0x84,0xff,0x9e,0x4a,0xad,0x62}}, {0x2af22683,0x3734,0x56d0,{0xa6,0x0e,0x68,0x8c,0xc8,0x5d,0x16,0x19}} },
    /* Int16      */ { L"Int16", {0x6ec9e41b,0x6709,0x5647,{0x99,0x18,0xa1,0x27,0x01,0x10,0xfc,0x4e}}, {0x912f8fd7,0xadc0,0x5d60,{0xa8,0x96,0x7e,0xd7,0x60,0x89,0xcc,0x5b}} },
    /* UInt16     */ { L"UInt16", {0x5ab7d2c3,0x6b62,0x5e71,{0xa4,0xb6,0x2d,0x49,0xc4,0xf2,0x38,0xfd}}, {0x6624a2dd,0x83f7,0x519c,{0x9d,0x55,0xbb,0x1f,0x65,0x60,0x45,0x6b}} },
    /* Int32      */ { L"Int32", {0x548cefbd,0xbc8a,0x5fa0,{0x8d,0xf2,0x95,0x74,0x40,0xfc,0x8b,0xf4}}, {0xa6d080a5,0xb087,0x5bc2,{0x9a,0x9f,0x5c,0xd6,0x87,0xb4,0xd1,0xf7}} },
    /* UInt32     */ { L"UInt32", {0x513ef3af,0xe784,0x5325,{0xa9,0x1e,0x97,0xc2,0xb8,0x11,0x1c,0xf3}}, {0x97374b68,0xeb87,0x56cc,{0xb1,0x8e,0x27,0xef,0x0f,0x9c,0xfc,0x0c}} },
    /* Int64      */ { L"Int64", {0x4dda9e24,0xe69f,0x5c6a,{0xa0,0xa6,0x93,0x42,0x73,0x65,0xaf,0x2a}}, {0x6e333271,0x2e2a,0x5955,{0x87,0x90,0x83,0x6c,0x76,0xee,0x53,0xb6}} },
    /* UInt64     */ { L"UInt64", {0x6755e376,0x53bb,0x568b,{0xa1,0x1d,0x17,0x23,0x98,0x68,0x30,0x9e}}, {0x38b60434,0xd67c,0x523e,{0x9d,0x0e,0x24,0xd6,0x43,0x41,0x10,0x73}} },
    /* Single     */ { L"Single", {0x719cc2ba,0x3e76,0x5def,{0x9f,0x1a,0x38,0xd8,0x5a,0x14,0x5e,0xa8}}, {0x6ab1ea83,0xcb41,0x5f99,{0x92,0xcc,0x23,0xbd,0x43,0x36,0xa1,0xfb}} },
    /* Double     */ { L"Double", {0x2f2d6c29,0x5473,0x5f3e,{0x92,0xe7,0x96,0x57,0x2b,0xb9,0x90,0xe2}}, {0xd301f253,0xe0a3,0x5d2b,{0x9a,0x41,0xa4,0xd6,0x2b,0xec,0x46,0x23}} },
    /* Char16     */ { L"Char16", {0xfb393ef3,0xbbac,0x5bd5,{0x91,0x44,0x84,0xf2,0x35,0x76,0xf4,0x15}}, {0xa4095aab,0xeb7d,0x5782,{0x8f,0xad,0x16,0x09,0xde,0xa2,0x49,0xad}} },
    /* Boolean    */ { L"Boolean", {0x3c00fd60,0x2950,0x5939,{0xa2,0x1a,0x2d,0x12,0xc5,0xa0,0x1b,0x8a}}, {0xe8e72666,0x48cc,0x593f,{0xba,0x85,0x26,0x63,0x49,0x69,0x56,0xe3}} },
    /* String     */ { L"String", {0xfd416dfb,0x2a07,0x52eb,{0xaa,0xe3,0xdf,0xce,0x14,0x11,0x6c,0x05}}, {0x0385688e,0xe3c7,0x5c5e,{0xa3,0x89,0x55,0x24,0xed,0xe3,0x49,0xf1}} },
    /* Inspectable */ { L"Inspectable", {0x06dccc90,0xa058,0x5c88,{0x87,0xb7,0x6f,0x33,0x60,0xa2,0xfc,0x16}}, {0x9cd7a84f,0x0c80,0x59c5,{0xb4,0x4e,0x97,0x78,0x41,0xbb,0x43,0xd9}} },
    /* DateTime   */ { L"DateTime", {0x5541d8a7,0x497c,0x5aa4,{0x86,0xfc,0x77,0x13,0xad,0xbf,0x2a,0x2c}}, {0x1b8e9594,0x588e,0x5a07,{0x9e,0x65,0x07,0x31,0xa4,0xc9,0xa2,0xdb}} },
    /* TimeSpan   */ { L"TimeSpan", {0x604d0c4c,0x91de,0x5c2a,{0x93,0x5f,0x36,0x2f,0x13,0xea,0xf8,0x00}}, {0xad73197d,0x2cfa,0x57a6,{0x89,0x93,0x9f,0xac,0x40,0xfe,0xb7,0x91}} },
    /* Guid       */ { L"Guid", {0x7d50f649,0x632c,0x51f9,{0x84,0x9a,0xee,0x49,0x42,0x89,0x33,0xea}}, {0xeecf9838,0xc1c2,0x5b4a,{0x97,0x6f,0xce,0xc2,0x61,0xae,0x1d,0x55}} },
    /* Point      */ { L"Point", {0x84f14c22,0xa00a,0x5272,{0x8d,0x3d,0x82,0x11,0x2e,0x66,0xdf,0x00}}, {0x39313214,0x5c7d,0x599d,{0xae,0x5a,0x17,0xd9,0xd6,0x49,0x22,0x58}} },
    /* Size       */ { L"Size", {0x61723086,0x8e53,0x5276,{0x9f,0x36,0x2a,0x4b,0xb9,0x3e,0x2b,0x75}}, {0x3b40e9d4,0xe0c3,0x56f6,{0xb8,0x8b,0xe5,0x05,0xeb,0x73,0x75,0x7b}} },
    /* Rect       */ { L"Rect", {0x80423f11,0x054f,0x5eac,{0xaf,0xd3,0x63,0xb6,0xce,0x15,0xe7,0x7b}}, {0x8a444256,0xd661,0x5e9a,{0xa7,0x2b,0xd8,0xf1,0xd7,0x96,0x2d,0x0c}} },
};

static const UINT32 pv_sizes[] = { 0, 1, 2, 2, 4, 4, 8, 8, 4, 8, 2, 1, sizeof(HSTRING), sizeof(IInspectable *), 8, 8, 16, 8, 8, 16 };

struct propval
{
    IPropertyValue IPropertyValue_iface;
    IInspectable IReference_iface;   /* IReference<T> or IReferenceArray<T>, vtable chosen at creation */
    LONG ref;
    PropertyType type;               /* scalar type, PropertyType_Empty for CreateEmpty */
    BOOL is_array;
    UINT32 count;
    void *data;                      /* array elements (count * size), NULL for scalars */
    unsigned char value[16];         /* scalar storage */
};

static inline struct propval *impl_from_IPropertyValue(IPropertyValue *iface)
{
    return CONTAINING_RECORD(iface, struct propval, IPropertyValue_iface);
}

static inline struct propval *impl_from_IReference(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct propval, IReference_iface);
}

static UINT32 elem_size(PropertyType type) { return type < ARRAY_SIZE(pv_sizes) ? pv_sizes[type] : 0; }
static BOOL is_numeric(PropertyType type) { return type >= PropertyType_UInt8 && type <= PropertyType_Double; }

static void release_elements(PropertyType type, void *data, UINT32 count)
{
    UINT32 i;
    if (type == PropertyType_String) for (i = 0; i < count; i++) WindowsDeleteString(((HSTRING *)data)[i]);
    else if (type == PropertyType_Inspectable) for (i = 0; i < count; i++) if (((IInspectable **)data)[i]) IInspectable_Release(((IInspectable **)data)[i]);
}

/* Copies count elements of type from src to dst, duplicating strings and AddRef'ing objects. */
static HRESULT copy_elements(PropertyType type, void *dst, const void *src, UINT32 count)
{
    UINT32 i;
    if (type == PropertyType_String)
    {
        for (i = 0; i < count; i++)
        {
            HRESULT hr = WindowsDuplicateString(((const HSTRING *)src)[i], &((HSTRING *)dst)[i]);
            if (FAILED(hr)) { release_elements(type, dst, i); return hr; }
        }
        return S_OK;
    }
    if (type == PropertyType_Inspectable)
    {
        for (i = 0; i < count; i++)
        {
            ((IInspectable **)dst)[i] = ((IInspectable **)src)[i];
            if (((IInspectable **)dst)[i]) IInspectable_AddRef(((IInspectable **)dst)[i]);
        }
        return S_OK;
    }
    memcpy(dst, src, (size_t)count * elem_size(type));
    return S_OK;
}

static void propval_destroy(struct propval *pv)
{
    TRACE("propval %p\n", pv);
    if (pv->is_array) { release_elements(pv->type, pv->data, pv->count); free(pv->data); }
    else release_elements(pv->type, pv->value, 1);
    free(pv);
}

static HRESULT STDMETHODCALLTYPE propval_QueryInterface(IPropertyValue *iface, REFIID iid, void **out)
{
    struct propval *pv = impl_from_IPropertyValue(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IPropertyValue))
    {
        *out = &pv->IPropertyValue_iface;
    }
    else if (pv->type != PropertyType_Empty && pv->type < ARRAY_SIZE(pv_types)
             && IsEqualGUID(iid, pv->is_array ? &pv_types[pv->type].array_iid : &pv_types[pv->type].ref_iid))
    {
        *out = &pv->IReference_iface;
    }
    if (!*out)
    {
        TRACE("propval %p (%ls%s): %s not supported\n", pv, pv_types[pv->type < ARRAY_SIZE(pv_types) ? pv->type : 0].name,
              pv->is_array ? "[]" : "", debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG STDMETHODCALLTYPE propval_AddRef(IPropertyValue *iface)
{
    return InterlockedIncrement(&impl_from_IPropertyValue(iface)->ref);
}

static ULONG STDMETHODCALLTYPE propval_Release(IPropertyValue *iface)
{
    struct propval *pv = impl_from_IPropertyValue(iface);
    ULONG ref = InterlockedDecrement(&pv->ref);
    if (!ref) propval_destroy(pv);
    return ref;
}

static HRESULT STDMETHODCALLTYPE propval_GetIids(IPropertyValue *iface, ULONG *count, IID **iids)
{
    struct propval *pv = impl_from_IPropertyValue(iface);
    if (!count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IPropertyValue;
    *count = 1;
    if (pv->type != PropertyType_Empty)
    {
        (*iids)[1] = pv->is_array ? pv_types[pv->type].array_iid : pv_types[pv->type].ref_iid;
        *count = 2;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propval_GetRuntimeClassName(IPropertyValue *iface, HSTRING *name)
{
    struct propval *pv = impl_from_IPropertyValue(iface);
    WCHAR buf[96];
    if (!name) return E_POINTER;
    if (pv->type == PropertyType_Empty) return WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, name);
    swprintf(buf, ARRAY_SIZE(buf), L"Windows.Foundation.IReference%ls`1<%ls>", pv->is_array ? L"Array" : L"", pv_types[pv->type].name);
    return WindowsCreateString(buf, (UINT32)wcslen(buf), name);
}

static HRESULT STDMETHODCALLTYPE propval_GetTrustLevel(IPropertyValue *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propval_get_Type(IPropertyValue *iface, PropertyType *type)
{
    struct propval *pv = impl_from_IPropertyValue(iface);
    if (!type) return E_POINTER;
    *type = pv->type + (pv->is_array ? 1024 : 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propval_get_IsNumericScalar(IPropertyValue *iface, boolean *value)
{
    struct propval *pv = impl_from_IPropertyValue(iface);
    if (!value) return E_POINTER;
    *value = !pv->is_array && is_numeric(pv->type);
    return S_OK;
}

/* Numeric coercion between scalar types, as IPropertyValue allows. */
static HRESULT convert_numeric(const struct propval *pv, PropertyType want, void *out)
{
    double d = 0; INT64 i = 0; UINT64 u = 0; int kind; /* 0 signed, 1 unsigned, 2 floating */
    const void *v = pv->value;

    switch (pv->type)
    {
    case PropertyType_UInt8: u = *(const BYTE *)v; kind = 1; break;
    case PropertyType_Int16: i = *(const INT16 *)v; kind = 0; break;
    case PropertyType_UInt16: u = *(const UINT16 *)v; kind = 1; break;
    case PropertyType_Int32: i = *(const INT32 *)v; kind = 0; break;
    case PropertyType_UInt32: u = *(const UINT32 *)v; kind = 1; break;
    case PropertyType_Int64: i = *(const INT64 *)v; kind = 0; break;
    case PropertyType_UInt64: u = *(const UINT64 *)v; kind = 1; break;
    case PropertyType_Single: d = *(const FLOAT *)v; kind = 2; break;
    case PropertyType_Double: d = *(const DOUBLE *)v; kind = 2; break;
    default: return TYPE_E_TYPEMISMATCH;
    }
    if (kind == 0) { if (i < 0 && want >= PropertyType_UInt8 && want <= PropertyType_UInt64 && want != PropertyType_Int16 && want != PropertyType_Int32 && want != PropertyType_Int64) return DISP_E_OVERFLOW; u = (UINT64)i; d = (double)i; }
    else if (kind == 1) { if (u > (UINT64)INT64_MAX) i = INT64_MAX; else i = (INT64)u; d = (double)u; }
    else { if (d < -9.3e18 || d > 1.9e19) { if (want != PropertyType_Single && want != PropertyType_Double) return DISP_E_OVERFLOW; } i = (INT64)d; u = d < 0 ? 0 : (UINT64)d; }

#define STORE_INT(ctype, lo, hi) do { if ((kind == 0 && (i < (lo) || i > (hi))) || (kind == 1 && u > (UINT64)(hi)) || (kind == 2 && (d < (double)(lo) || d > (double)(hi)))) return DISP_E_OVERFLOW; *(ctype *)out = (ctype)(kind == 1 ? (INT64)u : i); return S_OK; } while (0)
    switch (want)
    {
    case PropertyType_UInt8: STORE_INT(BYTE, 0, 255);
    case PropertyType_Int16: STORE_INT(INT16, INT16_MIN, INT16_MAX);
    case PropertyType_UInt16: STORE_INT(UINT16, 0, UINT16_MAX);
    case PropertyType_Int32: STORE_INT(INT32, INT32_MIN, INT32_MAX);
    case PropertyType_UInt32: STORE_INT(UINT32, 0, UINT32_MAX);
    case PropertyType_Int64: if (kind == 1 && u > (UINT64)INT64_MAX) return DISP_E_OVERFLOW; *(INT64 *)out = i; return S_OK;
    case PropertyType_UInt64: if ((kind == 0 && i < 0) || (kind == 2 && d < 0)) return DISP_E_OVERFLOW; *(UINT64 *)out = kind == 1 ? u : (kind == 0 ? (UINT64)i : (UINT64)d); return S_OK;
    case PropertyType_Single: *(FLOAT *)out = (FLOAT)(kind == 2 ? d : (kind == 1 ? (double)u : (double)i)); return S_OK;
    case PropertyType_Double: *(DOUBLE *)out = kind == 2 ? d : (kind == 1 ? (double)u : (double)i); return S_OK;
    default: return TYPE_E_TYPEMISMATCH;
    }
#undef STORE_INT
}

static HRESULT get_scalar(struct propval *pv, PropertyType want, void *out)
{
    if (!out) return E_POINTER;
    memset(out, 0, elem_size(want));
    if (pv->is_array || pv->type == PropertyType_Empty) return TYPE_E_TYPEMISMATCH;
    if (pv->type == want) return copy_elements(want, out, pv->value, 1);
    if (is_numeric(pv->type) && is_numeric(want)) return convert_numeric(pv, want, out);
    return TYPE_E_TYPEMISMATCH;
}

static HRESULT get_array(struct propval *pv, PropertyType want, UINT32 *count, void **out)
{
    HRESULT hr;
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = NULL;
    if (!pv->is_array || pv->type != want) return TYPE_E_TYPEMISMATCH;
    if (!pv->count) return S_OK;
    if (!(*out = CoTaskMemAlloc((size_t)pv->count * elem_size(want)))) return E_OUTOFMEMORY;
    if (FAILED(hr = copy_elements(want, *out, pv->data, pv->count))) { CoTaskMemFree(*out); *out = NULL; return hr; }
    *count = pv->count;
    return S_OK;
}

#define SCALAR_GETTER(name, ctype, TYPEV) \
    static HRESULT STDMETHODCALLTYPE propval_Get##name(IPropertyValue *iface, ctype *value) \
    { return get_scalar(impl_from_IPropertyValue(iface), TYPEV, value); }
#define ARRAY_GETTER(name, ctype, TYPEV) \
    static HRESULT STDMETHODCALLTYPE propval_Get##name##Array(IPropertyValue *iface, UINT32 *count, ctype **value) \
    { return get_array(impl_from_IPropertyValue(iface), TYPEV, count, (void **)value); }

SCALAR_GETTER(UInt8, BYTE, PropertyType_UInt8)
SCALAR_GETTER(Int16, INT16, PropertyType_Int16)
SCALAR_GETTER(UInt16, UINT16, PropertyType_UInt16)
SCALAR_GETTER(Int32, INT32, PropertyType_Int32)
SCALAR_GETTER(UInt32, UINT32, PropertyType_UInt32)
SCALAR_GETTER(Int64, INT64, PropertyType_Int64)
SCALAR_GETTER(UInt64, UINT64, PropertyType_UInt64)
SCALAR_GETTER(Single, FLOAT, PropertyType_Single)
SCALAR_GETTER(Double, DOUBLE, PropertyType_Double)
SCALAR_GETTER(Char16, WCHAR, PropertyType_Char16)
SCALAR_GETTER(Boolean, boolean, PropertyType_Boolean)
SCALAR_GETTER(String, HSTRING, PropertyType_String)
SCALAR_GETTER(Guid, GUID, PropertyType_Guid)
SCALAR_GETTER(DateTime, DateTime, PropertyType_DateTime)
SCALAR_GETTER(TimeSpan, TimeSpan, PropertyType_TimeSpan)
SCALAR_GETTER(Point, Point, PropertyType_Point)
SCALAR_GETTER(Size, Size, PropertyType_Size)
SCALAR_GETTER(Rect, Rect, PropertyType_Rect)
ARRAY_GETTER(UInt8, BYTE, PropertyType_UInt8)
ARRAY_GETTER(Int16, INT16, PropertyType_Int16)
ARRAY_GETTER(UInt16, UINT16, PropertyType_UInt16)
ARRAY_GETTER(Int32, INT32, PropertyType_Int32)
ARRAY_GETTER(UInt32, UINT32, PropertyType_UInt32)
ARRAY_GETTER(Int64, INT64, PropertyType_Int64)
ARRAY_GETTER(UInt64, UINT64, PropertyType_UInt64)
ARRAY_GETTER(Single, FLOAT, PropertyType_Single)
ARRAY_GETTER(Double, DOUBLE, PropertyType_Double)
ARRAY_GETTER(Char16, WCHAR, PropertyType_Char16)
ARRAY_GETTER(Boolean, boolean, PropertyType_Boolean)
ARRAY_GETTER(String, HSTRING, PropertyType_String)
ARRAY_GETTER(Inspectable, IInspectable *, PropertyType_Inspectable)
ARRAY_GETTER(Guid, GUID, PropertyType_Guid)
ARRAY_GETTER(DateTime, DateTime, PropertyType_DateTime)
ARRAY_GETTER(TimeSpan, TimeSpan, PropertyType_TimeSpan)
ARRAY_GETTER(Point, Point, PropertyType_Point)
ARRAY_GETTER(Size, Size, PropertyType_Size)
ARRAY_GETTER(Rect, Rect, PropertyType_Rect)

static const IPropertyValueVtbl propval_vtbl =
{
    propval_QueryInterface, propval_AddRef, propval_Release,
    propval_GetIids, propval_GetRuntimeClassName, propval_GetTrustLevel,
    propval_get_Type, propval_get_IsNumericScalar,
    propval_GetUInt8, propval_GetInt16, propval_GetUInt16, propval_GetInt32, propval_GetUInt32, propval_GetInt64, propval_GetUInt64,
    propval_GetSingle, propval_GetDouble, propval_GetChar16, propval_GetBoolean, propval_GetString, propval_GetGuid,
    propval_GetDateTime, propval_GetTimeSpan, propval_GetPoint, propval_GetSize, propval_GetRect,
    propval_GetUInt8Array, propval_GetInt16Array, propval_GetUInt16Array, propval_GetInt32Array, propval_GetUInt32Array,
    propval_GetInt64Array, propval_GetUInt64Array, propval_GetSingleArray, propval_GetDoubleArray, propval_GetChar16Array,
    propval_GetBooleanArray, propval_GetStringArray, propval_GetInspectableArray, propval_GetGuidArray,
    propval_GetDateTimeArray, propval_GetTimeSpanArray, propval_GetPointArray, propval_GetSizeArray, propval_GetRectArray,
};

/* ---- IReference<T> / IReferenceArray<T>: IInspectable + get_Value ---- */
static HRESULT STDMETHODCALLTYPE ref_QueryInterface(IInspectable *iface, REFIID iid, void **out)
{ return propval_QueryInterface(&impl_from_IReference(iface)->IPropertyValue_iface, iid, out); }
static ULONG STDMETHODCALLTYPE ref_AddRef(IInspectable *iface)
{ return propval_AddRef(&impl_from_IReference(iface)->IPropertyValue_iface); }
static ULONG STDMETHODCALLTYPE ref_Release(IInspectable *iface)
{ return propval_Release(&impl_from_IReference(iface)->IPropertyValue_iface); }
static HRESULT STDMETHODCALLTYPE ref_GetIids(IInspectable *iface, ULONG *count, IID **iids)
{ return propval_GetIids(&impl_from_IReference(iface)->IPropertyValue_iface, count, iids); }
static HRESULT STDMETHODCALLTYPE ref_GetRuntimeClassName(IInspectable *iface, HSTRING *name)
{ return propval_GetRuntimeClassName(&impl_from_IReference(iface)->IPropertyValue_iface, name); }
static HRESULT STDMETHODCALLTYPE ref_GetTrustLevel(IInspectable *iface, TrustLevel *level)
{ return propval_GetTrustLevel(&impl_from_IReference(iface)->IPropertyValue_iface, level); }
static HRESULT STDMETHODCALLTYPE ref_get_Value(IInspectable *iface, void *value)
{ struct propval *pv = impl_from_IReference(iface); return get_scalar(pv, pv->type, value); }
static HRESULT STDMETHODCALLTYPE refarray_get_Value(IInspectable *iface, UINT32 *count, void **value)
{ struct propval *pv = impl_from_IReference(iface); return get_array(pv, pv->type, count, value); }

struct ref_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IInspectable *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IInspectable *);
    ULONG (STDMETHODCALLTYPE *Release)(IInspectable *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IInspectable *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IInspectable *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IInspectable *, TrustLevel *);
    void *get_Value;
};

static const struct ref_vtbl ref_scalar_vtbl = { ref_QueryInterface, ref_AddRef, ref_Release, ref_GetIids, ref_GetRuntimeClassName, ref_GetTrustLevel, (void *)ref_get_Value };
static const struct ref_vtbl ref_array_vtbl = { ref_QueryInterface, ref_AddRef, ref_Release, ref_GetIids, ref_GetRuntimeClassName, ref_GetTrustLevel, (void *)refarray_get_Value };

static HRESULT propval_create(PropertyType type, BOOL is_array, UINT32 count, const void *data, IInspectable **out)
{
    struct propval *pv;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(pv = calloc(1, sizeof(*pv)))) return E_OUTOFMEMORY;
    pv->IPropertyValue_iface.lpVtbl = &propval_vtbl;
    pv->IReference_iface.lpVtbl = (const IInspectableVtbl *)(is_array ? &ref_array_vtbl : &ref_scalar_vtbl);
    pv->ref = 1;
    pv->type = type;
    pv->is_array = is_array;
    if (is_array)
    {
        pv->count = count;
        if (count)
        {
            if (!(pv->data = calloc(count, elem_size(type)))) { free(pv); return E_OUTOFMEMORY; }
            if (FAILED(hr = copy_elements(type, pv->data, data, count))) { free(pv->data); free(pv); return hr; }
        }
    }
    else if (type != PropertyType_Empty && FAILED(hr = copy_elements(type, pv->value, data, 1)))
    {
        free(pv);
        return hr;
    }
    TRACE("created propval %p type %ls%s count %u\n", pv, pv_types[type].name, is_array ? "[]" : "", count);
    *out = (IInspectable *)&pv->IPropertyValue_iface;
    return S_OK;
}

/* ---- activation factory: IActivationFactory + IPropertyValueStatics ---- */
struct propval_factory
{
    IActivationFactory IActivationFactory_iface;
    IPropertyValueStatics IPropertyValueStatics_iface;
    LONG ref;
};

static const struct iface_entry propval_factory_table[] =
{
    IFACE_ENTRY(struct propval_factory, IActivationFactory),
    IFACE_ENTRY(struct propval_factory, IPropertyValueStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(pvf, IActivationFactory, struct propval_factory, propval_factory_table,
                            L"Windows.Foundation.PropertyValue", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE pvf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("PropertyValue has no default constructor\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl pvf_vtbl =
{
    pvf_QueryInterface, pvf_AddRef, pvf_Release, pvf_GetIids, pvf_GetRuntimeClassName, pvf_GetTrustLevel,
    pvf_ActivateInstance,
};

DEFINE_IINSPECTABLE(pvs, IPropertyValueStatics, struct propval_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE pvs_CreateEmpty(IPropertyValueStatics *iface, IInspectable **out)
{ return propval_create(PropertyType_Empty, FALSE, 0, NULL, out); }

static HRESULT STDMETHODCALLTYPE pvs_CreateInspectable(IPropertyValueStatics *iface, IInspectable *value, IInspectable **out)
{
    if (!out) return E_POINTER;
    *out = value;
    if (value) IInspectable_AddRef(value);
    return S_OK;
}

#define SCALAR_CREATE(name, ctype, TYPEV) \
    static HRESULT STDMETHODCALLTYPE pvs_Create##name(IPropertyValueStatics *iface, ctype value, IInspectable **out) \
    { return propval_create(TYPEV, FALSE, 0, &value, out); }
#define ARRAY_CREATE(name, ctype, TYPEV) \
    static HRESULT STDMETHODCALLTYPE pvs_Create##name##Array(IPropertyValueStatics *iface, UINT32 count, ctype *value, IInspectable **out) \
    { if (count && !value) return E_INVALIDARG; return propval_create(TYPEV, TRUE, count, value, out); }

SCALAR_CREATE(UInt8, BYTE, PropertyType_UInt8)
SCALAR_CREATE(Int16, INT16, PropertyType_Int16)
SCALAR_CREATE(UInt16, UINT16, PropertyType_UInt16)
SCALAR_CREATE(Int32, INT32, PropertyType_Int32)
SCALAR_CREATE(UInt32, UINT32, PropertyType_UInt32)
SCALAR_CREATE(Int64, INT64, PropertyType_Int64)
SCALAR_CREATE(UInt64, UINT64, PropertyType_UInt64)
SCALAR_CREATE(Single, FLOAT, PropertyType_Single)
SCALAR_CREATE(Double, DOUBLE, PropertyType_Double)
SCALAR_CREATE(Char16, WCHAR, PropertyType_Char16)
SCALAR_CREATE(Boolean, boolean, PropertyType_Boolean)
SCALAR_CREATE(String, HSTRING, PropertyType_String)
SCALAR_CREATE(Guid, GUID, PropertyType_Guid)
SCALAR_CREATE(DateTime, DateTime, PropertyType_DateTime)
SCALAR_CREATE(TimeSpan, TimeSpan, PropertyType_TimeSpan)
SCALAR_CREATE(Point, Point, PropertyType_Point)
SCALAR_CREATE(Size, Size, PropertyType_Size)
SCALAR_CREATE(Rect, Rect, PropertyType_Rect)
ARRAY_CREATE(UInt8, BYTE, PropertyType_UInt8)
ARRAY_CREATE(Int16, INT16, PropertyType_Int16)
ARRAY_CREATE(UInt16, UINT16, PropertyType_UInt16)
ARRAY_CREATE(Int32, INT32, PropertyType_Int32)
ARRAY_CREATE(UInt32, UINT32, PropertyType_UInt32)
ARRAY_CREATE(Int64, INT64, PropertyType_Int64)
ARRAY_CREATE(UInt64, UINT64, PropertyType_UInt64)
ARRAY_CREATE(Single, FLOAT, PropertyType_Single)
ARRAY_CREATE(Double, DOUBLE, PropertyType_Double)
ARRAY_CREATE(Char16, WCHAR, PropertyType_Char16)
ARRAY_CREATE(Boolean, boolean, PropertyType_Boolean)
ARRAY_CREATE(String, HSTRING, PropertyType_String)
ARRAY_CREATE(Inspectable, IInspectable *, PropertyType_Inspectable)
ARRAY_CREATE(Guid, GUID, PropertyType_Guid)
ARRAY_CREATE(DateTime, DateTime, PropertyType_DateTime)
ARRAY_CREATE(TimeSpan, TimeSpan, PropertyType_TimeSpan)
ARRAY_CREATE(Point, Point, PropertyType_Point)
ARRAY_CREATE(Size, Size, PropertyType_Size)
ARRAY_CREATE(Rect, Rect, PropertyType_Rect)

static const IPropertyValueStaticsVtbl pvs_vtbl =
{
    pvs_QueryInterface, pvs_AddRef, pvs_Release, pvs_GetIids, pvs_GetRuntimeClassName, pvs_GetTrustLevel,
    pvs_CreateEmpty, pvs_CreateUInt8, pvs_CreateInt16, pvs_CreateUInt16, pvs_CreateInt32, pvs_CreateUInt32, pvs_CreateInt64,
    pvs_CreateUInt64, pvs_CreateSingle, pvs_CreateDouble, pvs_CreateChar16, pvs_CreateBoolean, pvs_CreateString,
    pvs_CreateInspectable, pvs_CreateGuid, pvs_CreateDateTime, pvs_CreateTimeSpan, pvs_CreatePoint, pvs_CreateSize, pvs_CreateRect,
    pvs_CreateUInt8Array, pvs_CreateInt16Array, pvs_CreateUInt16Array, pvs_CreateInt32Array, pvs_CreateUInt32Array,
    pvs_CreateInt64Array, pvs_CreateUInt64Array, pvs_CreateSingleArray, pvs_CreateDoubleArray, pvs_CreateChar16Array,
    pvs_CreateBooleanArray, pvs_CreateStringArray, pvs_CreateInspectableArray, pvs_CreateGuidArray, pvs_CreateDateTimeArray,
    pvs_CreateTimeSpanArray, pvs_CreatePointArray, pvs_CreateSizeArray, pvs_CreateRectArray,
};

static struct propval_factory propval_factory_object = { { &pvf_vtbl }, { &pvs_vtbl }, 1 };

HRESULT uwpshim_foundation_get_factory(const WCHAR *classname, IActivationFactory **out)
{
    if (!wcscmp(classname, L"Windows.Foundation.PropertyValue"))
    {
        *out = &propval_factory_object.IActivationFactory_iface;
        IActivationFactory_AddRef(*out);
        return S_OK;
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* for other shim modules: a boxed string (PropertyValue.CreateString) */
HRESULT uwpshim_propertyvalue_string(const WCHAR *str, IInspectable **out)
{
    HSTRING h;
    HRESULT hr;
    if (FAILED(hr = WindowsCreateString(str, str ? (UINT32)wcslen(str) : 0, &h))) return hr;
    hr = propval_create(PropertyType_String, FALSE, 0, &h, out);
    WindowsDeleteString(h);
    return hr;
}
