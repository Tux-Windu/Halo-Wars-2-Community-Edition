/* uwpshim - Windows.Storage.Streams.DataWriter.
 *
 * Accumulates the written values (ByteOrder / UnicodeEncoding conversions
 * applied) and pushes them to its IOutputStream in StoreAsync, which returns
 * the DataWriterStoreOperation class (IAsyncOperation<UInt32>).  The default
 * constructor creates a writer without a stream whose bytes are collected with
 * DetachBuffer. */

#include "storage_private.h"

/* ------------------------------------------------------------------------
 * DataWriter
 * ------------------------------------------------------------------------ */
struct datawriter
{
    IDataWriter IDataWriter_iface;
    IClosable IClosable_iface;
    LONG ref;
    IOutputStream *stream;
    BYTE *data;
    UINT32 size, capacity;
    UnicodeEncoding encoding;
    ByteOrder order;
};

static const struct iface_entry datawriter_table[] =
{
    IFACE_ENTRY(struct datawriter, IDataWriter),
    IFACE_ENTRY(struct datawriter, IClosable),
};

static void datawriter_destroy(struct datawriter *writer)
{
    TRACE("writer %p\n", writer);
    if (writer->stream) IOutputStream_Release(writer->stream);
    free(writer->data);
    free(writer);
}

DEFINE_PRIMARY_IINSPECTABLE(datawriter, IDataWriter, struct datawriter, datawriter_table,
                            L"Windows.Storage.Streams.DataWriter", datawriter_destroy)

static HRESULT writer_put(struct datawriter *writer, const void *bytes, UINT32 count, BOOL swap)
{
    const BYTE *src = bytes;
    UINT32 i;

    if (writer->size + count > writer->capacity)
    {
        UINT32 capacity = writer->capacity ? writer->capacity * 2 : 4096;
        BYTE *data;
        if (capacity < writer->size + count) capacity = writer->size + count;
        if (!(data = realloc(writer->data, capacity))) return E_OUTOFMEMORY;
        writer->data = data;
        writer->capacity = capacity;
    }
    if (swap && writer->order == ByteOrder_BigEndian)
        for (i = 0; i < count; i++) writer->data[writer->size + i] = src[count - 1 - i];
    else
        memcpy(writer->data + writer->size, src, count);
    writer->size += count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE datawriter_get_UnstoredBufferLength(IDataWriter *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataWriter(iface)->size;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datawriter_get_UnicodeEncoding(IDataWriter *iface, UnicodeEncoding *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataWriter(iface)->encoding;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datawriter_put_UnicodeEncoding(IDataWriter *iface, UnicodeEncoding value)
{
    impl_from_IDataWriter(iface)->encoding = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datawriter_get_ByteOrder(IDataWriter *iface, ByteOrder *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IDataWriter(iface)->order;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datawriter_put_ByteOrder(IDataWriter *iface, ByteOrder value)
{
    impl_from_IDataWriter(iface)->order = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteByte(IDataWriter *iface, BYTE value)
{
    return writer_put(impl_from_IDataWriter(iface), &value, 1, FALSE);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteBytes(IDataWriter *iface, UINT32 size, BYTE *value)
{
    if (size && !value) return E_POINTER;
    return writer_put(impl_from_IDataWriter(iface), value, size, FALSE);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteBufferRange(IDataWriter *iface, IBuffer *buffer, UINT32 start, UINT32 count)
{
    BYTE *data;
    UINT32 length;
    HRESULT hr;

    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = buffer_bytes(buffer, &data, &length, NULL))) return hr;
    if (start > length || count > length - start) return E_BOUNDS;
    return writer_put(impl_from_IDataWriter(iface), data + start, count, FALSE);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteBuffer(IDataWriter *iface, IBuffer *buffer)
{
    UINT32 length;
    HRESULT hr;

    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = IBuffer_get_Length(buffer, &length))) return hr;
    return datawriter_WriteBufferRange(iface, buffer, 0, length);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteBoolean(IDataWriter *iface, boolean value)
{
    BYTE b = value ? 1 : 0;
    return writer_put(impl_from_IDataWriter(iface), &b, 1, FALSE);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteGuid(IDataWriter *iface, GUID value)
{
    struct datawriter *writer = impl_from_IDataWriter(iface);
    HRESULT hr;
    if (FAILED(hr = writer_put(writer, &value.Data1, 4, TRUE))) return hr;
    if (FAILED(hr = writer_put(writer, &value.Data2, 2, TRUE))) return hr;
    if (FAILED(hr = writer_put(writer, &value.Data3, 2, TRUE))) return hr;
    return writer_put(writer, value.Data4, 8, FALSE);
}
#define WRITER_NUMERIC(name, type)                                                        \
    static HRESULT STDMETHODCALLTYPE datawriter_##name(IDataWriter *iface, type value)   \
    {                                                                                     \
        return writer_put(impl_from_IDataWriter(iface), &value, sizeof(value), TRUE);    \
    }
WRITER_NUMERIC(WriteInt16, INT16)
WRITER_NUMERIC(WriteInt32, INT32)
WRITER_NUMERIC(WriteInt64, INT64)
WRITER_NUMERIC(WriteUInt16, UINT16)
WRITER_NUMERIC(WriteUInt32, UINT32)
WRITER_NUMERIC(WriteUInt64, UINT64)
WRITER_NUMERIC(WriteSingle, FLOAT)
WRITER_NUMERIC(WriteDouble, DOUBLE)

static HRESULT STDMETHODCALLTYPE datawriter_WriteDateTime(IDataWriter *iface, DateTime value)
{
    return writer_put(impl_from_IDataWriter(iface), &value.UniversalTime, sizeof(value.UniversalTime), TRUE);
}
static HRESULT STDMETHODCALLTYPE datawriter_WriteTimeSpan(IDataWriter *iface, TimeSpan value)
{
    return writer_put(impl_from_IDataWriter(iface), &value.Duration, sizeof(value.Duration), TRUE);
}

/* Encodes `value` with the writer's UnicodeEncoding; appends it when write is
 * set; returns the number of code units (bytes for UTF-8, UTF-16 units otherwise). */
static HRESULT writer_encode_string(struct datawriter *writer, HSTRING value, BOOL write, UINT32 *code_units)
{
    UINT32 len = 0;
    const WCHAR *wide = WindowsGetStringRawBuffer(value, &len);
    HRESULT hr = S_OK;

    *code_units = 0;
    if (!len) return S_OK;

    if (writer->encoding == UnicodeEncoding_Utf8)
    {
        int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, len, NULL, 0, NULL, NULL);
        char *utf8;
        if (!bytes) return hr_from_last_error();
        if (write)
        {
            if (!(utf8 = malloc(bytes))) return E_OUTOFMEMORY;
            WideCharToMultiByte(CP_UTF8, 0, wide, len, utf8, bytes, NULL, NULL);
            hr = writer_put(writer, utf8, bytes, FALSE);
            free(utf8);
        }
        *code_units = bytes;
    }
    else
    {
        if (write)
        {
            UINT32 i;
            for (i = 0; i < len && SUCCEEDED(hr); i++)
            {
                BYTE pair[2];
                if (writer->encoding == UnicodeEncoding_Utf16BE)
                {
                    pair[0] = wide[i] >> 8;
                    pair[1] = wide[i] & 0xff;
                }
                else
                {
                    pair[0] = wide[i] & 0xff;
                    pair[1] = wide[i] >> 8;
                }
                hr = writer_put(writer, pair, 2, FALSE);
            }
        }
        *code_units = len;
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE datawriter_WriteString(IDataWriter *iface, HSTRING value, UINT32 *code_unit_count)
{
    UINT32 units;
    HRESULT hr = writer_encode_string(impl_from_IDataWriter(iface), value, TRUE, &units);
    if (code_unit_count) *code_unit_count = SUCCEEDED(hr) ? units : 0;
    return hr;
}
static HRESULT STDMETHODCALLTYPE datawriter_MeasureString(IDataWriter *iface, HSTRING value, UINT32 *code_unit_count)
{
    if (!code_unit_count) return E_POINTER;
    return writer_encode_string(impl_from_IDataWriter(iface), value, FALSE, code_unit_count);
}

static HRESULT STDMETHODCALLTYPE datawriter_StoreAsync(IDataWriter *iface, IAsyncOperation_UINT32 **operation)
{
    struct datawriter *writer = impl_from_IDataWriter(iface);
    IAsyncOperationWithProgress_UINT32_UINT32 *write_op = NULL;
    IBuffer *buffer = NULL;
    IAsyncInfo *info;
    AsyncStatus status = Started;
    UINT32 written = 0;
    BYTE *data;
    HRESULT hr = S_OK;

    TRACE("writer %p, %u pending bytes\n", writer, writer->size);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!writer->stream)
    {
        TRACE("writer %p has no output stream, data kept for DetachBuffer\n", writer);
        return storage_async_uint32(&IID_IAsyncOperation_UINT32, L"Windows.Storage.Streams.DataWriterStoreOperation", FALSE,
                                    S_OK, 0, (void **)operation);
    }

    if (SUCCEEDED(hr = buffer_create(writer->size, &buffer)) && SUCCEEDED(hr = buffer_bytes(buffer, &data, NULL, NULL)))
    {
        memcpy(data, writer->data, writer->size);
        IBuffer_put_Length(buffer, writer->size);
        if (SUCCEEDED(hr = IOutputStream_WriteAsync(writer->stream, buffer, &write_op)))
        {
            if (SUCCEEDED(IAsyncOperationWithProgress_UINT32_UINT32_QueryInterface(write_op, &IID_IAsyncInfo, (void **)&info)))
            {
                IAsyncInfo_get_Status(info, &status);
                IAsyncInfo_Release(info);
            }
            if (status == Started)
            {
                FIXME("output stream %p completes asynchronously, which is not supported\n", writer->stream);
                hr = E_NOTIMPL;
            }
            else
                hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults(write_op, &written);
            IAsyncOperationWithProgress_UINT32_UINT32_Release(write_op);
        }
    }
    if (buffer) IBuffer_Release(buffer);
    if (SUCCEEDED(hr)) writer->size = 0;
    TRACE("writer %p stored %u bytes, hr %#lx\n", writer, written, (unsigned long)hr);
    return storage_async_uint32(&IID_IAsyncOperation_UINT32, L"Windows.Storage.Streams.DataWriterStoreOperation", FALSE, hr,
                                written, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE datawriter_FlushAsync(IDataWriter *iface, IAsyncOperation_boolean **operation)
{
    struct datawriter *writer = impl_from_IDataWriter(iface);

    TRACE("writer %p\n", writer);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (writer->stream) return IOutputStream_FlushAsync(writer->stream, operation);
    return storage_async_boolean(&IID_IAsyncOperation_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, TRUE,
                                 (void **)operation);
}

static HRESULT STDMETHODCALLTYPE datawriter_DetachBuffer(IDataWriter *iface, IBuffer **buffer)
{
    struct datawriter *writer = impl_from_IDataWriter(iface);
    BYTE *data;
    HRESULT hr;

    TRACE("writer %p, %u bytes\n", writer, writer->size);
    if (!buffer) return E_POINTER;
    *buffer = NULL;
    if (FAILED(hr = buffer_create(writer->size, buffer))) return hr;
    if (FAILED(hr = buffer_bytes(*buffer, &data, NULL, NULL)) || FAILED(hr = IBuffer_put_Length(*buffer, writer->size)))
    {
        IBuffer_Release(*buffer);
        *buffer = NULL;
        return hr;
    }
    memcpy(data, writer->data, writer->size);
    writer->size = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE datawriter_DetachStream(IDataWriter *iface, IOutputStream **stream)
{
    struct datawriter *writer = impl_from_IDataWriter(iface);
    TRACE("writer %p\n", writer);
    if (!stream) return E_POINTER;
    *stream = writer->stream;
    writer->stream = NULL;
    return S_OK;
}

static const IDataWriterVtbl datawriter_vtbl =
{
    datawriter_QueryInterface,
    datawriter_AddRef,
    datawriter_Release,
    datawriter_GetIids,
    datawriter_GetRuntimeClassName,
    datawriter_GetTrustLevel,
    datawriter_get_UnstoredBufferLength,
    datawriter_get_UnicodeEncoding,
    datawriter_put_UnicodeEncoding,
    datawriter_get_ByteOrder,
    datawriter_put_ByteOrder,
    datawriter_WriteByte,
    datawriter_WriteBytes,
    datawriter_WriteBuffer,
    datawriter_WriteBufferRange,
    datawriter_WriteBoolean,
    datawriter_WriteGuid,
    datawriter_WriteInt16,
    datawriter_WriteInt32,
    datawriter_WriteInt64,
    datawriter_WriteUInt16,
    datawriter_WriteUInt32,
    datawriter_WriteUInt64,
    datawriter_WriteSingle,
    datawriter_WriteDouble,
    datawriter_WriteDateTime,
    datawriter_WriteTimeSpan,
    datawriter_WriteString,
    datawriter_MeasureString,
    datawriter_StoreAsync,
    datawriter_FlushAsync,
    datawriter_DetachBuffer,
    datawriter_DetachStream,
};

DEFINE_IINSPECTABLE(datawriter_closable, IClosable, struct datawriter, IDataWriter_iface)

static HRESULT STDMETHODCALLTYPE datawriter_closable_Close(IClosable *iface)
{
    struct datawriter *writer = impl_from_IClosable(iface);
    TRACE("writer %p\n", writer);
    if (writer->stream) IOutputStream_Release(writer->stream);
    writer->stream = NULL;
    writer->size = 0;
    return S_OK;
}

static const IClosableVtbl datawriter_closable_vtbl =
{
    datawriter_closable_QueryInterface,
    datawriter_closable_AddRef,
    datawriter_closable_Release,
    datawriter_closable_GetIids,
    datawriter_closable_GetRuntimeClassName,
    datawriter_closable_GetTrustLevel,
    datawriter_closable_Close,
};

static HRESULT datawriter_create(IOutputStream *stream, IDataWriter **out)
{
    struct datawriter *writer;

    *out = NULL;
    if (!(writer = calloc(1, sizeof(*writer)))) return E_OUTOFMEMORY;
    writer->IDataWriter_iface.lpVtbl = &datawriter_vtbl;
    writer->IClosable_iface.lpVtbl = &datawriter_closable_vtbl;
    writer->ref = 1;
    writer->stream = stream;
    if (stream) IOutputStream_AddRef(stream);
    writer->encoding = UnicodeEncoding_Utf8;
    writer->order = ByteOrder_LittleEndian;
    TRACE("created writer %p over stream %p\n", writer, stream);
    *out = &writer->IDataWriter_iface;
    return S_OK;
}

/* --- DataWriter factory: IActivationFactory (default ctor) + IDataWriterFactory --- */
struct datawriter_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataWriterFactory IDataWriterFactory_iface;
    LONG ref;
};

static const struct iface_entry datawriter_factory_table[] =
{
    IFACE_ENTRY(struct datawriter_factory, IActivationFactory),
    IFACE_ENTRY(struct datawriter_factory, IDataWriterFactory),
};

DEFINE_PRIMARY_IINSPECTABLE(dw_factory, IActivationFactory, struct datawriter_factory, datawriter_factory_table,
                            L"Windows.Storage.Streams.DataWriter", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE dw_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    IDataWriter *writer;
    HRESULT hr;

    TRACE("instance %p\n", instance);
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = datawriter_create(NULL, &writer))) return hr;
    *instance = (IInspectable *)writer;
    return S_OK;
}

static const IActivationFactoryVtbl dw_factory_vtbl =
{
    dw_factory_QueryInterface,
    dw_factory_AddRef,
    dw_factory_Release,
    dw_factory_GetIids,
    dw_factory_GetRuntimeClassName,
    dw_factory_GetTrustLevel,
    dw_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(dw_wfactory, IDataWriterFactory, struct datawriter_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE dw_wfactory_CreateDataWriter(IDataWriterFactory *iface, IOutputStream *stream, IDataWriter **writer)
{
    TRACE("stream %p, writer %p\n", stream, writer);
    if (!writer) return E_POINTER;
    *writer = NULL;
    if (!stream) return E_INVALIDARG;
    return datawriter_create(stream, writer);
}

static const IDataWriterFactoryVtbl dw_wfactory_vtbl =
{
    dw_wfactory_QueryInterface,
    dw_wfactory_AddRef,
    dw_wfactory_Release,
    dw_wfactory_GetIids,
    dw_wfactory_GetRuntimeClassName,
    dw_wfactory_GetTrustLevel,
    dw_wfactory_CreateDataWriter,
};

static struct datawriter_factory datawriter_factory_object =
{
    {&dw_factory_vtbl},
    {&dw_wfactory_vtbl},
    1,
};

IActivationFactory *storage_datawriter_factory = &datawriter_factory_object.IActivationFactory_iface;
