/* uwpshim - Windows.Storage.Streams.DataReader.
 *
 * DataReader buffers the bytes loaded from its IInputStream (LoadAsync, done
 * synchronously) or copied from an IBuffer (DataReader.FromBuffer) and hands
 * them out with the ByteOrder / UnicodeEncoding conversions.  LoadAsync returns
 * the DataReaderLoadOperation class (IAsyncOperation<UInt32>); DataWriter lives
 * in storage_datawriter.c. */

#include "storage_private.h"

/* ------------------------------------------------------------------------
 * DataReader
 * ------------------------------------------------------------------------ */
struct datareader
{
    IDataReader IDataReader_iface;
    IClosable IClosable_iface;
    LONG ref;
    IInputStream *stream;
    BYTE *data;
    UINT32 size, pos, capacity;
    UnicodeEncoding encoding;
    ByteOrder order;
    InputStreamOptions options;
};

static const struct iface_entry datareader_table[] =
{
    IFACE_ENTRY(struct datareader, IDataReader),
    IFACE_ENTRY(struct datareader, IClosable),
};

static void datareader_destroy(struct datareader *reader)
{
    TRACE("reader %p\n", reader);
    if (reader->stream) IInputStream_Release(reader->stream);
    free(reader->data);
    free(reader);
}

DEFINE_PRIMARY_IINSPECTABLE(datareader, IDataReader, struct datareader, datareader_table,
                            L"Windows.Storage.Streams.DataReader", datareader_destroy)

/* Consumes `count` bytes into `out`, byte-swapped when the reader is BigEndian and swap is set. */
static HRESULT reader_take(struct datareader *reader, UINT32 count, void *out, BOOL swap)
{
    BYTE *dst = out;
    UINT32 i;

    if (reader->size - reader->pos < count) return E_BOUNDS;
    if (swap && reader->order == ByteOrder_BigEndian)
        for (i = 0; i < count; i++) dst[i] = reader->data[reader->pos + count - 1 - i];
    else
        memcpy(dst, reader->data + reader->pos, count);
    reader->pos += count;
    return S_OK;
}

static HRESULT reader_append(struct datareader *reader, const BYTE *bytes, UINT32 count)
{
    UINT32 needed;
    BYTE *data;

    /* drop the consumed prefix first */
    if (reader->pos)
    {
        memmove(reader->data, reader->data + reader->pos, reader->size - reader->pos);
        reader->size -= reader->pos;
        reader->pos = 0;
    }
    needed = reader->size + count;
    if (needed > reader->capacity)
    {
        UINT32 capacity = reader->capacity ? reader->capacity * 2 : 4096;
        if (capacity < needed) capacity = needed;
        if (!(data = realloc(reader->data, capacity))) return E_OUTOFMEMORY;
        reader->data = data;
        reader->capacity = capacity;
    }
    memcpy(reader->data + reader->size, bytes, count);
    reader->size += count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE datareader_get_UnconsumedBufferLength(IDataReader *iface, UINT32 *value)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    if (!value) return E_POINTER;
    *value = reader->size - reader->pos;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_get_UnicodeEncoding(IDataReader *iface, UnicodeEncoding *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataReader(iface)->encoding;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_put_UnicodeEncoding(IDataReader *iface, UnicodeEncoding value)
{
    impl_from_IDataReader(iface)->encoding = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_get_ByteOrder(IDataReader *iface, ByteOrder *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataReader(iface)->order;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_put_ByteOrder(IDataReader *iface, ByteOrder value)
{
    impl_from_IDataReader(iface)->order = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_get_InputStreamOptions(IDataReader *iface, InputStreamOptions *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataReader(iface)->options;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_put_InputStreamOptions(IDataReader *iface, InputStreamOptions value)
{
    impl_from_IDataReader(iface)->options = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_ReadByte(IDataReader *iface, BYTE *value)
{
    if (!value) return E_POINTER;
    return reader_take(impl_from_IDataReader(iface), 1, value, FALSE);
}
static HRESULT STDMETHODCALLTYPE datareader_ReadBytes(IDataReader *iface, UINT32 size, BYTE *value)
{
    if (size && !value) return E_POINTER;
    return reader_take(impl_from_IDataReader(iface), size, value, FALSE);
}
static HRESULT STDMETHODCALLTYPE datareader_ReadBuffer(IDataReader *iface, UINT32 length, IBuffer **buffer)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    BYTE *data;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    if (reader->size - reader->pos < length) return E_BOUNDS;
    if (FAILED(hr = buffer_create(length, buffer))) return hr;
    if (FAILED(hr = buffer_bytes(*buffer, &data, NULL, NULL)) || FAILED(hr = reader_take(reader, length, data, FALSE))
        || FAILED(hr = IBuffer_put_Length(*buffer, length)))
    {
        IBuffer_Release(*buffer);
        *buffer = NULL;
        return hr;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_ReadBoolean(IDataReader *iface, boolean *value)
{
    BYTE b;
    HRESULT hr;
    if (!value) return E_POINTER;
    if (FAILED(hr = reader_take(impl_from_IDataReader(iface), 1, &b, FALSE))) return hr;
    *value = b != 0;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datareader_ReadGuid(IDataReader *iface, GUID *value)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    if (reader->size - reader->pos < sizeof(GUID)) return E_BOUNDS;
    if (FAILED(hr = reader_take(reader, 4, &value->Data1, TRUE))) return hr;
    if (FAILED(hr = reader_take(reader, 2, &value->Data2, TRUE))) return hr;
    if (FAILED(hr = reader_take(reader, 2, &value->Data3, TRUE))) return hr;
    return reader_take(reader, 8, value->Data4, FALSE);
}
#define READER_NUMERIC(name, type)                                                         \
    static HRESULT STDMETHODCALLTYPE datareader_##name(IDataReader *iface, type *value)   \
    {                                                                                      \
        if (!value) return E_POINTER;                                                      \
        return reader_take(impl_from_IDataReader(iface), sizeof(*value), value, TRUE);    \
    }
READER_NUMERIC(ReadInt16, INT16)
READER_NUMERIC(ReadInt32, INT32)
READER_NUMERIC(ReadInt64, INT64)
READER_NUMERIC(ReadUInt16, UINT16)
READER_NUMERIC(ReadUInt32, UINT32)
READER_NUMERIC(ReadUInt64, UINT64)
READER_NUMERIC(ReadSingle, FLOAT)
READER_NUMERIC(ReadDouble, DOUBLE)

static HRESULT STDMETHODCALLTYPE datareader_ReadString(IDataReader *iface, UINT32 code_unit_count, HSTRING *value)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    UINT32 bytes = reader->encoding == UnicodeEncoding_Utf8 ? code_unit_count : code_unit_count * 2;
    const BYTE *src;
    WCHAR *wide;
    int len;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (reader->size - reader->pos < bytes) return E_BOUNDS;
    src = reader->data + reader->pos;

    if (reader->encoding == UnicodeEncoding_Utf8)
    {
        if (!bytes)
        {
            hr = WindowsCreateString(NULL, 0, value);
        }
        else
        {
            len = MultiByteToWideChar(CP_UTF8, 0, (const char *)src, bytes, NULL, 0);
            if (!len) return hr_from_last_error();
            if (!(wide = malloc(len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
            MultiByteToWideChar(CP_UTF8, 0, (const char *)src, bytes, wide, len);
            hr = WindowsCreateString(wide, len, value);
            free(wide);
        }
    }
    else
    {
        UINT32 i;
        if (!(wide = malloc((code_unit_count + 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        for (i = 0; i < code_unit_count; i++)
            wide[i] = reader->encoding == UnicodeEncoding_Utf16BE ? (WCHAR)((src[2 * i] << 8) | src[2 * i + 1])
                                                                  : (WCHAR)(src[2 * i] | (src[2 * i + 1] << 8));
        hr = WindowsCreateString(wide, code_unit_count, value);
        free(wide);
    }
    if (SUCCEEDED(hr)) reader->pos += bytes;
    return hr;
}
static HRESULT STDMETHODCALLTYPE datareader_ReadDateTime(IDataReader *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    return reader_take(impl_from_IDataReader(iface), sizeof(value->UniversalTime), &value->UniversalTime, TRUE);
}
static HRESULT STDMETHODCALLTYPE datareader_ReadTimeSpan(IDataReader *iface, TimeSpan *value)
{
    if (!value) return E_POINTER;
    return reader_take(impl_from_IDataReader(iface), sizeof(value->Duration), &value->Duration, TRUE);
}

static HRESULT STDMETHODCALLTYPE datareader_LoadAsync(IDataReader *iface, UINT32 count, IAsyncOperation_UINT32 **operation)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    IAsyncOperationWithProgress_IBuffer_UINT32 *read_op = NULL;
    IBuffer *buffer = NULL, *result = NULL;
    IAsyncInfo *info;
    AsyncStatus status = Started;
    UINT32 loaded = 0;
    HRESULT hr;

    TRACE("reader %p, count %u\n", reader, count);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!reader->stream)
    {
        FIXME("reader %p has no input stream (created from a buffer), returning E_ILLEGAL_METHOD_CALL\n", reader);
        return E_ILLEGAL_METHOD_CALL;
    }

    if (SUCCEEDED(hr = buffer_create(count, &buffer))
        && SUCCEEDED(hr = IInputStream_ReadAsync(reader->stream, buffer, count, reader->options, &read_op)))
    {
        if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT32_QueryInterface(read_op, &IID_IAsyncInfo, (void **)&info)))
        {
            IAsyncInfo_get_Status(info, &status);
            IAsyncInfo_Release(info);
        }
        if (status == Started)
        {
            FIXME("input stream %p completes asynchronously, which is not supported\n", reader->stream);
            hr = E_NOTIMPL;
        }
        else if (SUCCEEDED(hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults(read_op, &result)) && result)
        {
            BYTE *data;
            UINT32 length;
            if (SUCCEEDED(hr = buffer_bytes(result, &data, &length, NULL)) && SUCCEEDED(hr = reader_append(reader, data, length)))
                loaded = length;
            IBuffer_Release(result);
        }
        IAsyncOperationWithProgress_IBuffer_UINT32_Release(read_op);
    }
    if (buffer) IBuffer_Release(buffer);
    TRACE("reader %p loaded %u bytes, hr %#lx\n", reader, loaded, (unsigned long)hr);
    return storage_async_uint32(&IID_IAsyncOperation_UINT32, L"Windows.Storage.Streams.DataReaderLoadOperation", FALSE, hr,
                                loaded, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE datareader_DetachBuffer(IDataReader *iface, IBuffer **buffer)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    UINT32 remaining = reader->size - reader->pos;
    HRESULT hr;

    TRACE("reader %p\n", reader);
    if (!buffer) return E_POINTER;
    if (FAILED(hr = datareader_ReadBuffer(iface, remaining, buffer))) return hr;
    reader->size = reader->pos = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE datareader_DetachStream(IDataReader *iface, IInputStream **stream)
{
    struct datareader *reader = impl_from_IDataReader(iface);
    TRACE("reader %p\n", reader);
    if (!stream) return E_POINTER;
    *stream = reader->stream;
    reader->stream = NULL;
    return S_OK;
}

static const IDataReaderVtbl datareader_vtbl =
{
    datareader_QueryInterface,
    datareader_AddRef,
    datareader_Release,
    datareader_GetIids,
    datareader_GetRuntimeClassName,
    datareader_GetTrustLevel,
    datareader_get_UnconsumedBufferLength,
    datareader_get_UnicodeEncoding,
    datareader_put_UnicodeEncoding,
    datareader_get_ByteOrder,
    datareader_put_ByteOrder,
    datareader_get_InputStreamOptions,
    datareader_put_InputStreamOptions,
    datareader_ReadByte,
    datareader_ReadBytes,
    datareader_ReadBuffer,
    datareader_ReadBoolean,
    datareader_ReadGuid,
    datareader_ReadInt16,
    datareader_ReadInt32,
    datareader_ReadInt64,
    datareader_ReadUInt16,
    datareader_ReadUInt32,
    datareader_ReadUInt64,
    datareader_ReadSingle,
    datareader_ReadDouble,
    datareader_ReadString,
    datareader_ReadDateTime,
    datareader_ReadTimeSpan,
    datareader_LoadAsync,
    datareader_DetachBuffer,
    datareader_DetachStream,
};

DEFINE_IINSPECTABLE(datareader_closable, IClosable, struct datareader, IDataReader_iface)

static HRESULT STDMETHODCALLTYPE datareader_closable_Close(IClosable *iface)
{
    struct datareader *reader = impl_from_IClosable(iface);
    TRACE("reader %p\n", reader);
    if (reader->stream) IInputStream_Release(reader->stream);
    reader->stream = NULL;
    reader->size = reader->pos = 0;
    return S_OK;
}

static const IClosableVtbl datareader_closable_vtbl =
{
    datareader_closable_QueryInterface,
    datareader_closable_AddRef,
    datareader_closable_Release,
    datareader_closable_GetIids,
    datareader_closable_GetRuntimeClassName,
    datareader_closable_GetTrustLevel,
    datareader_closable_Close,
};

static HRESULT datareader_create(IInputStream *stream, IDataReader **out)
{
    struct datareader *reader;

    *out = NULL;
    if (!(reader = calloc(1, sizeof(*reader)))) return E_OUTOFMEMORY;
    reader->IDataReader_iface.lpVtbl = &datareader_vtbl;
    reader->IClosable_iface.lpVtbl = &datareader_closable_vtbl;
    reader->ref = 1;
    reader->stream = stream;
    if (stream) IInputStream_AddRef(stream);
    reader->encoding = UnicodeEncoding_Utf8;
    reader->order = ByteOrder_LittleEndian;
    reader->options = InputStreamOptions_None;
    TRACE("created reader %p over stream %p\n", reader, stream);
    *out = &reader->IDataReader_iface;
    return S_OK;
}

/* --- DataReader factory: IActivationFactory + IDataReaderFactory + IDataReaderStatics --- */
struct datareader_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataReaderFactory IDataReaderFactory_iface;
    IDataReaderStatics IDataReaderStatics_iface;
    LONG ref;
};

static const struct iface_entry datareader_factory_table[] =
{
    IFACE_ENTRY(struct datareader_factory, IActivationFactory),
    IFACE_ENTRY(struct datareader_factory, IDataReaderFactory),
    IFACE_ENTRY(struct datareader_factory, IDataReaderStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(dr_factory, IActivationFactory, struct datareader_factory, datareader_factory_table,
                            L"Windows.Storage.Streams.DataReader", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE dr_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("DataReader has no default constructor (use CreateDataReader / FromBuffer), returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl dr_factory_vtbl =
{
    dr_factory_QueryInterface,
    dr_factory_AddRef,
    dr_factory_Release,
    dr_factory_GetIids,
    dr_factory_GetRuntimeClassName,
    dr_factory_GetTrustLevel,
    dr_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(dr_rfactory, IDataReaderFactory, struct datareader_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE dr_rfactory_CreateDataReader(IDataReaderFactory *iface, IInputStream *stream, IDataReader **reader)
{
    TRACE("stream %p, reader %p\n", stream, reader);
    if (!reader) return E_POINTER;
    *reader = NULL;
    if (!stream) return E_INVALIDARG;
    return datareader_create(stream, reader);
}

static const IDataReaderFactoryVtbl dr_rfactory_vtbl =
{
    dr_rfactory_QueryInterface,
    dr_rfactory_AddRef,
    dr_rfactory_Release,
    dr_rfactory_GetIids,
    dr_rfactory_GetRuntimeClassName,
    dr_rfactory_GetTrustLevel,
    dr_rfactory_CreateDataReader,
};

DEFINE_IINSPECTABLE(dr_statics, IDataReaderStatics, struct datareader_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE dr_statics_FromBuffer(IDataReaderStatics *iface, IBuffer *buffer, IDataReader **reader)
{
    BYTE *data;
    UINT32 length;
    HRESULT hr;

    TRACE("buffer %p, reader %p\n", buffer, reader);
    if (!reader) return E_POINTER;
    *reader = NULL;
    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = buffer_bytes(buffer, &data, &length, NULL))) return hr;
    if (FAILED(hr = datareader_create(NULL, reader))) return hr;
    if (FAILED(hr = reader_append(impl_from_IDataReader(*reader), data, length)))
    {
        IDataReader_Release(*reader);
        *reader = NULL;
    }
    return hr;
}

static const IDataReaderStaticsVtbl dr_statics_vtbl =
{
    dr_statics_QueryInterface,
    dr_statics_AddRef,
    dr_statics_Release,
    dr_statics_GetIids,
    dr_statics_GetRuntimeClassName,
    dr_statics_GetTrustLevel,
    dr_statics_FromBuffer,
};

static struct datareader_factory datareader_factory_object =
{
    {&dr_factory_vtbl},
    {&dr_rfactory_vtbl},
    {&dr_statics_vtbl},
    1,
};

IActivationFactory *storage_datareader_factory = &datareader_factory_object.IActivationFactory_iface;

