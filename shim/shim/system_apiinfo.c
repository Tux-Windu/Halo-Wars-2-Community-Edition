/* uwpshim - Windows.Foundation.Metadata.ApiInformation and
 * Windows.Security.Cryptography.CryptographicBuffer statics.
 *
 * ApiInformation answers from what the shim itself provides: a runtime class is
 * "present" when DllGetActivationFactory knows it; members of a present class are
 * present; the UniversalApiContract is present up to version 5 (Windows 10 1709,
 * the game was built with the 14393 SDK = contract 3), Xbox/Store contracts are not.
 * CryptographicBuffer is a straightforward byte-buffer utility class. */

#include "system_private.h"
#include <wincrypt.h>
#include <bcrypt.h>

BOOL uwpshim_class_is_known(const WCHAR *name);   /* main.c */

/* ------------------------------------------------------------------------
 * Interfaces (hand-declared, the generated headers do not cover these namespaces)
 * ------------------------------------------------------------------------ */
/* Windows.Foundation.Metadata.IApiInformationStatics {997439fe-f681-4a11-b416-c13a47e8ba36} */
static const IID IID_IApiInformationStatics = { 0x997439fe, 0xf681, 0x4a11, { 0xb4,0x16, 0xc1,0x3a,0x47,0xe8,0xba,0x36 } };
typedef struct IApiInformationStatics IApiInformationStatics;
typedef struct IApiInformationStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IApiInformationStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IApiInformationStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IApiInformationStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IApiInformationStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IApiInformationStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IApiInformationStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *IsTypePresent)(IApiInformationStatics *This, HSTRING type_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsMethodPresent)(IApiInformationStatics *This, HSTRING type_name, HSTRING method_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsMethodPresentWithArity)(IApiInformationStatics *This, HSTRING type_name, HSTRING method_name, UINT32 parameter_count, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsEventPresent)(IApiInformationStatics *This, HSTRING type_name, HSTRING event_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsPropertyPresent)(IApiInformationStatics *This, HSTRING type_name, HSTRING property_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsReadOnlyPropertyPresent)(IApiInformationStatics *This, HSTRING type_name, HSTRING property_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsWriteablePropertyPresent)(IApiInformationStatics *This, HSTRING type_name, HSTRING property_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsEnumNamedValuePresent)(IApiInformationStatics *This, HSTRING enum_type_name, HSTRING value_name, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsApiContractPresentByMajor)(IApiInformationStatics *This, HSTRING contract_name, UINT16 major_version, boolean *value);
    HRESULT (STDMETHODCALLTYPE *IsApiContractPresentByMajorAndMinor)(IApiInformationStatics *This, HSTRING contract_name, UINT16 major_version, UINT16 minor_version, boolean *value);
    END_INTERFACE
} IApiInformationStaticsVtbl;
struct IApiInformationStatics { CONST_VTBL IApiInformationStaticsVtbl *lpVtbl; };

/* Windows.Security.Cryptography.ICryptographicBufferStatics {320b7e22-3cb0-4cdf-8663-1d28910065eb} */
static const IID IID_ICryptographicBufferStatics = { 0x320b7e22, 0x3cb0, 0x4cdf, { 0x86,0x63, 0x1d,0x28,0x91,0x00,0x65,0xeb } };
typedef enum BinaryStringEncoding
{
    BinaryStringEncoding_Utf8 = 0,
    BinaryStringEncoding_Utf16LE = 1,
    BinaryStringEncoding_Utf16BE = 2,
} BinaryStringEncoding;
typedef struct ICryptographicBufferStatics ICryptographicBufferStatics;
typedef struct ICryptographicBufferStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICryptographicBufferStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICryptographicBufferStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICryptographicBufferStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ICryptographicBufferStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ICryptographicBufferStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ICryptographicBufferStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Compare)(ICryptographicBufferStatics *This, IBuffer *object1, IBuffer *object2, boolean *is_equal);
    HRESULT (STDMETHODCALLTYPE *GenerateRandom)(ICryptographicBufferStatics *This, UINT32 length, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *GenerateRandomNumber)(ICryptographicBufferStatics *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *CreateFromByteArray)(ICryptographicBufferStatics *This, UINT32 value_size, BYTE *value, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *CopyToByteArray)(ICryptographicBufferStatics *This, IBuffer *buffer, UINT32 *value_size, BYTE **value);
    HRESULT (STDMETHODCALLTYPE *DecodeFromHexString)(ICryptographicBufferStatics *This, HSTRING value, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *EncodeToHexString)(ICryptographicBufferStatics *This, IBuffer *buffer, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *DecodeFromBase64String)(ICryptographicBufferStatics *This, HSTRING value, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *EncodeToBase64String)(ICryptographicBufferStatics *This, IBuffer *buffer, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *ConvertStringToBinary)(ICryptographicBufferStatics *This, HSTRING value, BinaryStringEncoding encoding, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *ConvertBinaryToString)(ICryptographicBufferStatics *This, BinaryStringEncoding encoding, IBuffer *buffer, HSTRING *value);
    END_INTERFACE
} ICryptographicBufferStaticsVtbl;
struct ICryptographicBufferStatics { CONST_VTBL ICryptographicBufferStaticsVtbl *lpVtbl; };

/* ------------------------------------------------------------------------
 * ApiInformation
 * ------------------------------------------------------------------------ */
struct sys_apiinfo_factory
{
    IActivationFactory IActivationFactory_iface;
    IApiInformationStatics IApiInformationStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_apiinfo_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_apiinfo_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_apiinfo_factory, IApiInformationStatics),
};

SYS_DEFINE_FACTORY(sys_apiinfo, struct sys_apiinfo_factory, sys_apiinfo_factory_ifaces,
                   L"Windows.Foundation.Metadata.ApiInformation", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_apiinfo_statics, IApiInformationStatics, struct sys_apiinfo_factory)

static boolean sys_type_present(HSTRING type_name)
{
    return uwpshim_class_is_known(hstring_wide(type_name)) ? TRUE : FALSE;
}

static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsTypePresent(IApiInformationStatics *iface, HSTRING type_name, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_type_present(type_name);
    TRACE("%s -> %d\n", debugstr_hstring(type_name), *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsMethodPresent(IApiInformationStatics *iface, HSTRING type_name, HSTRING method_name, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_type_present(type_name);
    TRACE("%s.%s -> %d\n", debugstr_hstring(type_name), debugstr_hstring(method_name), *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsMethodPresentWithArity(IApiInformationStatics *iface, HSTRING type_name, HSTRING method_name,
                                                                      UINT32 parameter_count, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_type_present(type_name);
    TRACE("%s.%s/%u -> %d\n", debugstr_hstring(type_name), debugstr_hstring(method_name), parameter_count, *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsEventPresent(IApiInformationStatics *iface, HSTRING type_name, HSTRING event_name, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_type_present(type_name);
    TRACE("%s.%s -> %d\n", debugstr_hstring(type_name), debugstr_hstring(event_name), *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsPropertyPresent(IApiInformationStatics *iface, HSTRING type_name, HSTRING property_name, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_type_present(type_name);
    TRACE("%s.%s -> %d\n", debugstr_hstring(type_name), debugstr_hstring(property_name), *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsEnumNamedValuePresent(IApiInformationStatics *iface, HSTRING enum_type_name, HSTRING value_name, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    TRACE("%s.%s -> 0 (enums are not tracked)\n", debugstr_hstring(enum_type_name), debugstr_hstring(value_name));
    return S_OK;
}
static boolean sys_contract_present(HSTRING contract_name, UINT16 major)
{
    const WCHAR *name = hstring_wide(contract_name);
    if (!name) return FALSE;
    if (!wcscmp(name, L"Windows.Foundation.UniversalApiContract")) return major <= 5;
    if (!wcscmp(name, L"Windows.Foundation.FoundationContract")) return major <= 3;
    if (!wcscmp(name, L"Windows.Gaming.XboxLive.StorageApiContract")) return major <= 1;
    if (!wcscmp(name, L"Windows.ApplicationModel.Core.CoreApplicationContract")) return major <= 1;
    return FALSE;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsApiContractPresentByMajor(IApiInformationStatics *iface, HSTRING contract_name, UINT16 major_version, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_contract_present(contract_name, major_version);
    TRACE("%s %u -> %d\n", debugstr_hstring(contract_name), major_version, *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_apiinfo_IsApiContractPresentByMajorAndMinor(IApiInformationStatics *iface, HSTRING contract_name,
                                                                                 UINT16 major_version, UINT16 minor_version, boolean *value)
{
    if (!value) return E_POINTER;
    *value = sys_contract_present(contract_name, major_version);
    TRACE("%s %u.%u -> %d\n", debugstr_hstring(contract_name), major_version, minor_version, *value);
    return S_OK;
}

static const IApiInformationStaticsVtbl sys_apiinfo_statics_vtbl =
{
    sys_apiinfo_statics_QueryInterface,
    sys_apiinfo_statics_AddRef,
    sys_apiinfo_statics_Release,
    sys_apiinfo_statics_GetIids,
    sys_apiinfo_statics_GetRuntimeClassName,
    sys_apiinfo_statics_GetTrustLevel,
    sys_apiinfo_IsTypePresent,
    sys_apiinfo_IsMethodPresent,
    sys_apiinfo_IsMethodPresentWithArity,
    sys_apiinfo_IsEventPresent,
    sys_apiinfo_IsPropertyPresent,
    sys_apiinfo_IsPropertyPresent,      /* IsReadOnlyPropertyPresent */
    sys_apiinfo_IsPropertyPresent,      /* IsWriteablePropertyPresent */
    sys_apiinfo_IsEnumNamedValuePresent,
    sys_apiinfo_IsApiContractPresentByMajor,
    sys_apiinfo_IsApiContractPresentByMajorAndMinor,
};

static struct sys_apiinfo_factory sys_apiinfo_factory_object =
{
    { &sys_apiinfo_factory_vtbl },
    { &sys_apiinfo_statics_vtbl },
    1,
};
IActivationFactory *sys_apiinformation_factory = &sys_apiinfo_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * CryptographicBuffer
 * ------------------------------------------------------------------------ */
struct sys_cryptobuf_factory
{
    IActivationFactory IActivationFactory_iface;
    ICryptographicBufferStatics ICryptographicBufferStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_cryptobuf_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_cryptobuf_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_cryptobuf_factory, ICryptographicBufferStatics),
};

SYS_DEFINE_FACTORY(sys_cryptobuf, struct sys_cryptobuf_factory, sys_cryptobuf_factory_ifaces,
                   L"Windows.Security.Cryptography.CryptographicBuffer", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_cryptobuf_statics, ICryptographicBufferStatics, struct sys_cryptobuf_factory)

static HRESULT STDMETHODCALLTYPE sys_cryptobuf_Compare(ICryptographicBufferStatics *iface, IBuffer *object1, IBuffer *object2, boolean *is_equal)
{
    BYTE *d1 = NULL, *d2 = NULL;
    UINT32 l1 = 0, l2 = 0, c;
    HRESULT hr;

    if (!is_equal) return E_POINTER;
    *is_equal = FALSE;
    if (!object1 || !object2) return (object1 == object2) ? (*is_equal = TRUE, S_OK) : S_OK;
    if (FAILED(hr = sys_buffer_bytes(object1, &d1, &l1, &c))) return hr;
    if (FAILED(hr = sys_buffer_bytes(object2, &d2, &l2, &c))) return hr;
    *is_equal = (l1 == l2 && (l1 == 0 || !memcmp(d1, d2, l1)));
    TRACE("%u/%u bytes -> %d\n", l1, l2, *is_equal);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_GenerateRandom(ICryptographicBufferStatics *iface, UINT32 length, IBuffer **buffer)
{
    BYTE *data;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    if (!(data = calloc(length ? length : 1, 1))) return E_OUTOFMEMORY;
    if (length && !BCRYPT_SUCCESS(BCryptGenRandom(NULL, data, length, BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
    {
        free(data);
        return E_FAIL;
    }
    hr = sys_buffer_create(data, length, buffer);
    free(data);
    TRACE("%u bytes -> %p\n", length, *buffer);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_GenerateRandomNumber(ICryptographicBufferStatics *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = 0;
    if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, (BYTE *)value, sizeof(*value), BCRYPT_USE_SYSTEM_PREFERRED_RNG))) return E_FAIL;
    TRACE("-> %#x\n", *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_CreateFromByteArray(ICryptographicBufferStatics *iface, UINT32 value_size, BYTE *value, IBuffer **buffer)
{
    if (!buffer) return E_POINTER;
    *buffer = NULL;
    if (value_size && !value) return E_INVALIDARG;
    TRACE("%u bytes\n", value_size);
    return sys_buffer_create(value, value_size, buffer);
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_CopyToByteArray(ICryptographicBufferStatics *iface, IBuffer *buffer, UINT32 *value_size, BYTE **value)
{
    BYTE *data = NULL;
    UINT32 length = 0, capacity;
    HRESULT hr;

    if (!value_size || !value) return E_POINTER;
    *value_size = 0;
    *value = NULL;
    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = sys_buffer_bytes(buffer, &data, &length, &capacity))) return hr;
    if (!(*value = CoTaskMemAlloc(length ? length : 1))) return E_OUTOFMEMORY;
    if (length) memcpy(*value, data, length);
    *value_size = length;
    TRACE("%u bytes\n", length);
    return S_OK;
}
static int sys_hex_value(WCHAR c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_DecodeFromHexString(ICryptographicBufferStatics *iface, HSTRING value, IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len, i;
    BYTE *data;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    str = WindowsGetStringRawBuffer(value, &len);
    if (len & 1) return E_INVALIDARG;
    if (!(data = calloc(len / 2 + 1, 1))) return E_OUTOFMEMORY;
    for (i = 0; i < len; i += 2)
    {
        int hi = sys_hex_value(str[i]), lo = sys_hex_value(str[i + 1]);
        if (hi < 0 || lo < 0) { free(data); return E_INVALIDARG; }
        data[i / 2] = (BYTE)(hi * 16 + lo);
    }
    hr = sys_buffer_create(data, len / 2, buffer);
    free(data);
    TRACE("%u chars -> %u bytes\n", len, len / 2);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_EncodeToHexString(ICryptographicBufferStatics *iface, IBuffer *buffer, HSTRING *value)
{
    static const WCHAR hex[] = L"0123456789abcdef";
    BYTE *data = NULL;
    UINT32 length = 0, capacity, i;
    WCHAR *str;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!buffer) return WindowsCreateString(L"", 0, value);
    if (FAILED(hr = sys_buffer_bytes(buffer, &data, &length, &capacity))) return hr;
    if (!(str = malloc((length * 2 + 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    for (i = 0; i < length; i++)
    {
        str[2 * i] = hex[data[i] >> 4];
        str[2 * i + 1] = hex[data[i] & 15];
    }
    str[length * 2] = 0;
    hr = WindowsCreateString(str, length * 2, value);
    free(str);
    TRACE("%u bytes\n", length);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_DecodeFromBase64String(ICryptographicBufferStatics *iface, HSTRING value, IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len;
    DWORD size = 0;
    BYTE *data;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    str = WindowsGetStringRawBuffer(value, &len);
    if (!len) return sys_buffer_create(NULL, 0, buffer);
    if (!CryptStringToBinaryW(str, len, CRYPT_STRING_BASE64, NULL, &size, NULL, NULL)) return E_INVALIDARG;
    if (!(data = malloc(size ? size : 1))) return E_OUTOFMEMORY;
    if (!CryptStringToBinaryW(str, len, CRYPT_STRING_BASE64, data, &size, NULL, NULL)) { free(data); return E_INVALIDARG; }
    hr = sys_buffer_create(data, size, buffer);
    free(data);
    TRACE("%u chars -> %lu bytes\n", len, (unsigned long)size);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_EncodeToBase64String(ICryptographicBufferStatics *iface, IBuffer *buffer, HSTRING *value)
{
    BYTE *data = NULL;
    UINT32 length = 0, capacity;
    DWORD chars = 0;
    WCHAR *str;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = buffer ? sys_buffer_bytes(buffer, &data, &length, &capacity) : S_OK)) return hr;
    if (!length) return WindowsCreateString(L"", 0, value);
    if (!CryptBinaryToStringW(data, length, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, NULL, &chars)) return E_FAIL;
    if (!(str = malloc(chars * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    if (!CryptBinaryToStringW(data, length, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, str, &chars)) { free(str); return E_FAIL; }
    hr = WindowsCreateString(str, (UINT32)wcslen(str), value);
    free(str);
    TRACE("%u bytes\n", length);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_ConvertStringToBinary(ICryptographicBufferStatics *iface, HSTRING value, BinaryStringEncoding encoding, IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len, i;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    str = WindowsGetStringRawBuffer(value, &len);
    TRACE("%u chars, encoding %d\n", len, encoding);
    switch (encoding)
    {
    case BinaryStringEncoding_Utf8:
    {
        int size = len ? WideCharToMultiByte(CP_UTF8, 0, str, (int)len, NULL, 0, NULL, NULL) : 0;
        char *utf8;
        if (len && size <= 0) return E_INVALIDARG;
        if (!(utf8 = malloc(size ? size : 1))) return E_OUTOFMEMORY;
        if (size) WideCharToMultiByte(CP_UTF8, 0, str, (int)len, utf8, size, NULL, NULL);
        hr = sys_buffer_create((const BYTE *)utf8, (UINT32)size, buffer);
        free(utf8);
        return hr;
    }
    case BinaryStringEncoding_Utf16LE:
        return sys_buffer_create((const BYTE *)str, len * sizeof(WCHAR), buffer);
    case BinaryStringEncoding_Utf16BE:
    {
        WCHAR *swapped;
        if (!(swapped = malloc((len ? len : 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        for (i = 0; i < len; i++) swapped[i] = (WCHAR)((str[i] << 8) | (str[i] >> 8));
        hr = sys_buffer_create((const BYTE *)swapped, len * sizeof(WCHAR), buffer);
        free(swapped);
        return hr;
    }
    default:
        return E_INVALIDARG;
    }
}
static HRESULT STDMETHODCALLTYPE sys_cryptobuf_ConvertBinaryToString(ICryptographicBufferStatics *iface, BinaryStringEncoding encoding, IBuffer *buffer, HSTRING *value)
{
    BYTE *data = NULL;
    UINT32 length = 0, capacity, i;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = buffer ? sys_buffer_bytes(buffer, &data, &length, &capacity) : S_OK)) return hr;
    TRACE("%u bytes, encoding %d\n", length, encoding);
    switch (encoding)
    {
    case BinaryStringEncoding_Utf8:
    {
        int chars = length ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, (int)length, NULL, 0) : 0;
        WCHAR *str;
        if (length && chars <= 0) return E_INVALIDARG;
        if (!(str = malloc((chars ? chars : 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        if (chars) MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)length, str, chars);
        hr = WindowsCreateString(str, (UINT32)chars, value);
        free(str);
        return hr;
    }
    case BinaryStringEncoding_Utf16LE:
        return WindowsCreateString((const WCHAR *)data, length / sizeof(WCHAR), value);
    case BinaryStringEncoding_Utf16BE:
    {
        UINT32 chars = length / sizeof(WCHAR);
        WCHAR *str;
        if (!(str = malloc((chars ? chars : 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        for (i = 0; i < chars; i++) str[i] = (WCHAR)((data[2 * i] << 8) | data[2 * i + 1]);
        hr = WindowsCreateString(str, chars, value);
        free(str);
        return hr;
    }
    default:
        return E_INVALIDARG;
    }
}

static const ICryptographicBufferStaticsVtbl sys_cryptobuf_statics_vtbl =
{
    sys_cryptobuf_statics_QueryInterface,
    sys_cryptobuf_statics_AddRef,
    sys_cryptobuf_statics_Release,
    sys_cryptobuf_statics_GetIids,
    sys_cryptobuf_statics_GetRuntimeClassName,
    sys_cryptobuf_statics_GetTrustLevel,
    sys_cryptobuf_Compare,
    sys_cryptobuf_GenerateRandom,
    sys_cryptobuf_GenerateRandomNumber,
    sys_cryptobuf_CreateFromByteArray,
    sys_cryptobuf_CopyToByteArray,
    sys_cryptobuf_DecodeFromHexString,
    sys_cryptobuf_EncodeToHexString,
    sys_cryptobuf_DecodeFromBase64String,
    sys_cryptobuf_EncodeToBase64String,
    sys_cryptobuf_ConvertStringToBinary,
    sys_cryptobuf_ConvertBinaryToString,
};

static struct sys_cryptobuf_factory sys_cryptobuf_factory_object =
{
    { &sys_cryptobuf_factory_vtbl },
    { &sys_cryptobuf_statics_vtbl },
    1,
};
IActivationFactory *sys_cryptobuffer_factory = &sys_cryptobuf_factory_object.IActivationFactory_iface;
