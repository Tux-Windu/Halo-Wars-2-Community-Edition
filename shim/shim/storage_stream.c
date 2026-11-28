/* uwpshim - IRandomAccessStream objects: file-backed streams returned by
 * StorageFile.OpenAsync (IRandomAccessStream + IInputStream + IOutputStream +
 * IClosable + IRandomAccessStreamWithContentType + IContentTypeProvider) and
 * Windows.Storage.Streams.InMemoryRandomAccessStream (same object over a
 * growable memory buffer).
 *
 * Streams obtained by GetInputStreamAt / GetOutputStreamAt / CloneStream share
 * the backing (file handle or memory block) and keep their own position.  All
 * I/O is synchronous: the returned async objects are already complete. */

#include "storage_private.h"

enum backing_kind
{
    BACKING_FILE,
    BACKING_MEMORY,
};

struct stream_backing
{
    LONG ref;
    enum backing_kind kind;
    HANDLE file;
    BYTE *data;
    UINT64 size, capacity;
    BOOL can_read, can_write;
    WCHAR *content_type;
    const WCHAR *class_name;
};

struct stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IRandomAccessStreamWithContentType IRandomAccessStreamWithContentType_iface;
    IContentTypeProvider IContentTypeProvider_iface;
    LONG ref;
    struct stream_backing *backing; /* NULL once closed */
    UINT64 position;
};

/* ------------------------------------------------------------------------
 * Backing
 * ------------------------------------------------------------------------ */
static void backing_release(struct stream_backing *backing)
{
    if (InterlockedDecrement(&backing->ref)) return;
    TRACE("backing %p\n", backing);
    if (backing->file != INVALID_HANDLE_VALUE) CloseHandle(backing->file);
    free(backing->data);
    free(backing->content_type);
    free(backing);
}

static HRESULT backing_get_size(struct stream_backing *backing, UINT64 *size)
{
    LARGE_INTEGER li;

    if (backing->kind == BACKING_MEMORY)
    {
        *size = backing->size;
        return S_OK;
    }
    if (!GetFileSizeEx(backing->file, &li)) return hr_from_last_error();
    *size = (UINT64)li.QuadPart;
    return S_OK;
}

static HRESULT backing_memory_reserve(struct stream_backing *backing, UINT64 size)
{
    UINT64 capacity;
    BYTE *data;

    if (size <= backing->capacity) return S_OK;
    if (size > 0x7fffffff) return E_OUTOFMEMORY;
    capacity = backing->capacity ? backing->capacity * 2 : 4096;
    if (capacity < size) capacity = size;
    if (!(data = realloc(backing->data, (size_t)capacity))) return E_OUTOFMEMORY;
    memset(data + backing->capacity, 0, (size_t)(capacity - backing->capacity));
    backing->data = data;
    backing->capacity = capacity;
    return S_OK;
}

static HRESULT backing_set_size(struct stream_backing *backing, UINT64 size)
{
    LARGE_INTEGER li;
    HRESULT hr;

    if (backing->kind == BACKING_MEMORY)
    {
        if (FAILED(hr = backing_memory_reserve(backing, size))) return hr;
        if (size < backing->size) memset(backing->data + size, 0, (size_t)(backing->size - size));
        backing->size = size;
        return S_OK;
    }
    li.QuadPart = (LONGLONG)size;
    EnterCriticalSection(&uwpshim_cs);
    if (!SetFilePointerEx(backing->file, li, NULL, FILE_BEGIN) || !SetEndOfFile(backing->file))
    {
        hr = hr_from_last_error();
        LeaveCriticalSection(&uwpshim_cs);
        return hr;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT backing_read(struct stream_backing *backing, UINT64 position, BYTE *buffer, UINT32 count, UINT32 *read)
{
    LARGE_INTEGER li;
    DWORD got = 0;
    HRESULT hr = S_OK;

    *read = 0;
    if (!count) return S_OK;
    if (backing->kind == BACKING_MEMORY)
    {
        if (position < backing->size)
        {
            UINT64 avail = backing->size - position;
            *read = avail < count ? (UINT32)avail : count;
            memcpy(buffer, backing->data + position, *read);
        }
        return S_OK;
    }
    li.QuadPart = (LONGLONG)position;
    EnterCriticalSection(&uwpshim_cs);
    if (!SetFilePointerEx(backing->file, li, NULL, FILE_BEGIN) || !ReadFile(backing->file, buffer, count, &got, NULL))
        hr = hr_from_last_error();
    LeaveCriticalSection(&uwpshim_cs);
    /* reading past the end is not an error for WinRT streams */
    if (hr == HRESULT_FROM_WIN32(ERROR_HANDLE_EOF)) hr = S_OK;
    *read = got;
    return hr;
}

static HRESULT backing_write(struct stream_backing *backing, UINT64 position, const BYTE *buffer, UINT32 count, UINT32 *written)
{
    LARGE_INTEGER li;
    DWORD put = 0;
    HRESULT hr = S_OK;

    *written = 0;
    if (!count) return S_OK;
    if (backing->kind == BACKING_MEMORY)
    {
        if (FAILED(hr = backing_memory_reserve(backing, position + count))) return hr;
        memcpy(backing->data + position, buffer, count);
        if (position + count > backing->size) backing->size = position + count;
        *written = count;
        return S_OK;
    }
    li.QuadPart = (LONGLONG)position;
    EnterCriticalSection(&uwpshim_cs);
    if (!SetFilePointerEx(backing->file, li, NULL, FILE_BEGIN) || !WriteFile(backing->file, buffer, count, &put, NULL))
        hr = hr_from_last_error();
    LeaveCriticalSection(&uwpshim_cs);
    *written = put;
    return hr;
}

static HRESULT backing_flush(struct stream_backing *backing)
{
    if (backing->kind == BACKING_MEMORY) return S_OK;
    return FlushFileBuffers(backing->file) ? S_OK : hr_from_last_error();
}

/* ------------------------------------------------------------------------
 * Stream object
 * ------------------------------------------------------------------------ */
static const struct iface_entry stream_table[] =
{
    IFACE_ENTRY(struct stream, IRandomAccessStream),
    IFACE_ENTRY(struct stream, IInputStream),
    IFACE_ENTRY(struct stream, IOutputStream),
    IFACE_ENTRY(struct stream, IClosable),
    IFACE_ENTRY(struct stream, IRandomAccessStreamWithContentType),
    IFACE_ENTRY(struct stream, IContentTypeProvider),
};

static void stream_destroy(struct stream *stream)
{
    TRACE("stream %p\n", stream);
    if (stream->backing) backing_release(stream->backing);
    free(stream);
}

static const IRandomAccessStreamVtbl stream_vtbl;
static const IInputStreamVtbl stream_input_vtbl;
static const IOutputStreamVtbl stream_output_vtbl;
static const IClosableVtbl stream_closable_vtbl;
static const IRandomAccessStreamWithContentTypeVtbl stream_ct_vtbl;
static const IContentTypeProviderVtbl stream_ctp_vtbl;

static HRESULT stream_create(struct stream_backing *backing, UINT64 position, struct stream **out)
{
    struct stream *stream;

    *out = NULL;
    if (!(stream = calloc(1, sizeof(*stream)))) return E_OUTOFMEMORY;
    stream->IRandomAccessStream_iface.lpVtbl = &stream_vtbl;
    stream->IInputStream_iface.lpVtbl = &stream_input_vtbl;
    stream->IOutputStream_iface.lpVtbl = &stream_output_vtbl;
    stream->IClosable_iface.lpVtbl = &stream_closable_vtbl;
    stream->IRandomAccessStreamWithContentType_iface.lpVtbl = &stream_ct_vtbl;
    stream->IContentTypeProvider_iface.lpVtbl = &stream_ctp_vtbl;
    stream->ref = 1;
    stream->backing = backing;
    InterlockedIncrement(&backing->ref);
    stream->position = position;
    *out = stream;
    return S_OK;
}

static inline struct stream *impl_from_IRandomAccessStream(IRandomAccessStream *iface)
{
    return CONTAINING_RECORD(iface, struct stream, IRandomAccessStream_iface);
}

static HRESULT STDMETHODCALLTYPE stream_QueryInterface(IRandomAccessStream *iface, REFIID iid, void **out)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    return uwpshim_qi(stream, stream_table, ARRAY_SIZE(stream_table), iid, out, "struct stream");
}
static ULONG STDMETHODCALLTYPE stream_AddRef(IRandomAccessStream *iface)
{
    return InterlockedIncrement(&impl_from_IRandomAccessStream(iface)->ref);
}
static ULONG STDMETHODCALLTYPE stream_Release(IRandomAccessStream *iface)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    ULONG ref = InterlockedDecrement(&stream->ref);
    if (!ref) stream_destroy(stream);
    return ref;
}
static HRESULT STDMETHODCALLTYPE stream_GetIids(IRandomAccessStream *iface, ULONG *iid_count, IID **iids)
{
    return uwpshim_get_iids(stream_table, ARRAY_SIZE(stream_table), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE stream_GetRuntimeClassName(IRandomAccessStream *iface, HSTRING *class_name)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    if (!class_name) return E_POINTER;
    return hstring_from_wide(stream->backing ? stream->backing->class_name : L"Windows.Storage.Streams.FileRandomAccessStream",
                             class_name);
}
static HRESULT STDMETHODCALLTYPE stream_GetTrustLevel(IRandomAccessStream *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_get_Size(IRandomAccessStream *iface, UINT64 *value)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    if (!value) return E_POINTER;
    *value = 0;
    if (!stream->backing) return RO_E_CLOSED;
    return backing_get_size(stream->backing, value);
}

static HRESULT STDMETHODCALLTYPE stream_put_Size(IRandomAccessStream *iface, UINT64 value)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    TRACE("stream %p, size %llu\n", stream, (unsigned long long)value);
    if (!stream->backing) return RO_E_CLOSED;
    if (!stream->backing->can_write) return E_ACCESSDENIED;
    return backing_set_size(stream->backing, value);
}

static HRESULT STDMETHODCALLTYPE stream_GetInputStreamAt(IRandomAccessStream *iface, UINT64 position, IInputStream **out)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface), *child;
    HRESULT hr;

    TRACE("stream %p, position %llu\n", stream, (unsigned long long)position);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!stream->backing) return RO_E_CLOSED;
    if (!stream->backing->can_read) return E_ACCESSDENIED;
    if (FAILED(hr = stream_create(stream->backing, position, &child))) return hr;
    *out = &child->IInputStream_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_GetOutputStreamAt(IRandomAccessStream *iface, UINT64 position, IOutputStream **out)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface), *child;
    HRESULT hr;

    TRACE("stream %p, position %llu\n", stream, (unsigned long long)position);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!stream->backing) return RO_E_CLOSED;
    if (!stream->backing->can_write) return E_ACCESSDENIED;
    if (FAILED(hr = stream_create(stream->backing, position, &child))) return hr;
    *out = &child->IOutputStream_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_get_Position(IRandomAccessStream *iface, UINT64 *value)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    if (!value) return E_POINTER;
    *value = stream->position;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_Seek(IRandomAccessStream *iface, UINT64 position)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    TRACE("stream %p, position %llu\n", stream, (unsigned long long)position);
    if (!stream->backing) return RO_E_CLOSED;
    stream->position = position;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_CloneStream(IRandomAccessStream *iface, IRandomAccessStream **out)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface), *clone;
    HRESULT hr;

    TRACE("stream %p\n", stream);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!stream->backing) return RO_E_CLOSED;
    if (FAILED(hr = stream_create(stream->backing, stream->position, &clone))) return hr;
    *out = &clone->IRandomAccessStream_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_get_CanRead(IRandomAccessStream *iface, boolean *value)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    if (!value) return E_POINTER;
    *value = stream->backing && stream->backing->can_read;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE stream_get_CanWrite(IRandomAccessStream *iface, boolean *value)
{
    struct stream *stream = impl_from_IRandomAccessStream(iface);
    if (!value) return E_POINTER;
    *value = stream->backing && stream->backing->can_write;
    return S_OK;
}

static const IRandomAccessStreamVtbl stream_vtbl =
{
    stream_QueryInterface,
    stream_AddRef,
    stream_Release,
    stream_GetIids,
    stream_GetRuntimeClassName,
    stream_GetTrustLevel,
    stream_get_Size,
    stream_put_Size,
    stream_GetInputStreamAt,
    stream_GetOutputStreamAt,
    stream_get_Position,
    stream_Seek,
    stream_CloneStream,
    stream_get_CanRead,
    stream_get_CanWrite,
};

/* --- IInputStream --- */
DEFINE_IINSPECTABLE(stream_input, IInputStream, struct stream, IRandomAccessStream_iface)

static HRESULT STDMETHODCALLTYPE stream_input_ReadAsync(IInputStream *iface, IBuffer *buffer, UINT32 count,
                                                       InputStreamOptions options,
                                                       IAsyncOperationWithProgress_IBuffer_UINT32 **operation)
{
    struct stream *stream = impl_from_IInputStream(iface);
    BYTE *data;
    UINT32 capacity, read = 0, total = 0;
    HRESULT hr;

    TRACE("stream %p, buffer %p, count %u, options %#x\n", stream, buffer, count, options);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_INVALIDARG;
    if (!stream->backing) return RO_E_CLOSED;
    if (!stream->backing->can_read) return E_ACCESSDENIED;
    if (FAILED(hr = buffer_bytes(buffer, &data, NULL, &capacity))) return hr;
    if (count > capacity) count = capacity;

    /* without InputStreamOptions_Partial a read returns `count` bytes unless the end is reached */
    do
    {
        hr = backing_read(stream->backing, stream->position, data + total, count - total, &read);
        if (FAILED(hr)) break;
        total += read;
        stream->position += read;
    } while (read && total < count && !(options & InputStreamOptions_Partial));

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length(buffer, total);
    IBuffer_AddRef(buffer);
    return storage_async_completed(&IID_IAsyncOperationWithProgress_IBuffer_UINT32,
                                   L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer,UInt32>",
                                   TRUE, STORAGE_ASYNC_UNKNOWN, hr, &(union storage_async_result){ .unknown = (IUnknown *)buffer },
                                   (void **)operation);
}

static const IInputStreamVtbl stream_input_vtbl =
{
    stream_input_QueryInterface,
    stream_input_AddRef,
    stream_input_Release,
    stream_input_GetIids,
    stream_input_GetRuntimeClassName,
    stream_input_GetTrustLevel,
    stream_input_ReadAsync,
};

/* --- IOutputStream --- */
DEFINE_IINSPECTABLE(stream_output, IOutputStream, struct stream, IRandomAccessStream_iface)

static HRESULT STDMETHODCALLTYPE stream_output_WriteAsync(IOutputStream *iface, IBuffer *buffer,
                                                         IAsyncOperationWithProgress_UINT32_UINT32 **operation)
{
    struct stream *stream = impl_from_IOutputStream(iface);
    BYTE *data;
    UINT32 length, written = 0;
    HRESULT hr;

    TRACE("stream %p, buffer %p\n", stream, buffer);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_INVALIDARG;
    if (!stream->backing) return RO_E_CLOSED;
    if (!stream->backing->can_write) return E_ACCESSDENIED;
    if (FAILED(hr = buffer_bytes(buffer, &data, &length, NULL))) return hr;
    hr = backing_write(stream->backing, stream->position, data, length, &written);
    stream->position += written;
    return storage_async_uint32(&IID_IAsyncOperationWithProgress_UINT32_UINT32,
                                L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt32,UInt32>", TRUE, hr, written,
                                (void **)operation);
}

static HRESULT STDMETHODCALLTYPE stream_output_FlushAsync(IOutputStream *iface, IAsyncOperation_boolean **operation)
{
    struct stream *stream = impl_from_IOutputStream(iface);
    HRESULT hr;

    TRACE("stream %p\n", stream);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!stream->backing) return RO_E_CLOSED;
    hr = backing_flush(stream->backing);
    return storage_async_boolean(&IID_IAsyncOperation_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", hr,
                                 SUCCEEDED(hr), (void **)operation);
}

static const IOutputStreamVtbl stream_output_vtbl =
{
    stream_output_QueryInterface,
    stream_output_AddRef,
    stream_output_Release,
    stream_output_GetIids,
    stream_output_GetRuntimeClassName,
    stream_output_GetTrustLevel,
    stream_output_WriteAsync,
    stream_output_FlushAsync,
};

/* --- IClosable --- */
DEFINE_IINSPECTABLE(stream_closable, IClosable, struct stream, IRandomAccessStream_iface)

static HRESULT STDMETHODCALLTYPE stream_closable_Close(IClosable *iface)
{
    struct stream *stream = impl_from_IClosable(iface);
    struct stream_backing *backing;

    TRACE("stream %p\n", stream);
    EnterCriticalSection(&uwpshim_cs);
    backing = stream->backing;
    stream->backing = NULL;
    LeaveCriticalSection(&uwpshim_cs);
    if (backing) backing_release(backing);
    return S_OK;
}

static const IClosableVtbl stream_closable_vtbl =
{
    stream_closable_QueryInterface,
    stream_closable_AddRef,
    stream_closable_Release,
    stream_closable_GetIids,
    stream_closable_GetRuntimeClassName,
    stream_closable_GetTrustLevel,
    stream_closable_Close,
};

/* --- IRandomAccessStreamWithContentType (no methods of its own) --- */
DEFINE_IINSPECTABLE(stream_ct, IRandomAccessStreamWithContentType, struct stream, IRandomAccessStream_iface)

static const IRandomAccessStreamWithContentTypeVtbl stream_ct_vtbl =
{
    stream_ct_QueryInterface,
    stream_ct_AddRef,
    stream_ct_Release,
    stream_ct_GetIids,
    stream_ct_GetRuntimeClassName,
    stream_ct_GetTrustLevel,
};

/* --- IContentTypeProvider --- */
DEFINE_IINSPECTABLE(stream_ctp, IContentTypeProvider, struct stream, IRandomAccessStream_iface)

static HRESULT STDMETHODCALLTYPE stream_ctp_get_ContentType(IContentTypeProvider *iface, HSTRING *value)
{
    struct stream *stream = impl_from_IContentTypeProvider(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    return hstring_from_wide(stream->backing && stream->backing->content_type ? stream->backing->content_type
                                                                              : L"application/octet-stream", value);
}

static const IContentTypeProviderVtbl stream_ctp_vtbl =
{
    stream_ctp_QueryInterface,
    stream_ctp_AddRef,
    stream_ctp_Release,
    stream_ctp_GetIids,
    stream_ctp_GetRuntimeClassName,
    stream_ctp_GetTrustLevel,
    stream_ctp_get_ContentType,
};

/* ------------------------------------------------------------------------
 * Creation
 * ------------------------------------------------------------------------ */
HRESULT stream_open_file(const WCHAR *path, FileAccessMode mode, IRandomAccessStream **out)
{
    struct stream_backing *backing;
    struct stream *stream;
    BOOL writable = mode == FileAccessMode_ReadWrite;
    HANDLE file;
    HRESULT hr;

    *out = NULL;
    file = CreateFileW(path, writable ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ,
                       writable ? FILE_SHARE_READ : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = hr_from_last_error();
        WARN("CreateFileW(%ls, %s) failed, hr %#lx\n", path, writable ? "rw" : "r", (unsigned long)hr);
        return hr;
    }
    if (!(backing = calloc(1, sizeof(*backing))))
    {
        CloseHandle(file);
        return E_OUTOFMEMORY;
    }
    backing->ref = 1;
    backing->kind = BACKING_FILE;
    backing->file = file;
    backing->can_read = TRUE;
    backing->can_write = writable;
    backing->class_name = L"Windows.Storage.Streams.FileRandomAccessStream";
    storage_content_type(path, &backing->content_type);
    hr = stream_create(backing, 0, &stream);
    backing_release(backing); /* the stream holds its own reference */
    if (FAILED(hr)) return hr;
    TRACE("opened %ls (%s) as stream %p\n", path, writable ? "rw" : "r", stream);
    *out = &stream->IRandomAccessStream_iface;
    return S_OK;
}

HRESULT stream_create_memory(IRandomAccessStream **out)
{
    struct stream_backing *backing;
    struct stream *stream;
    HRESULT hr;

    *out = NULL;
    if (!(backing = calloc(1, sizeof(*backing)))) return E_OUTOFMEMORY;
    backing->ref = 1;
    backing->kind = BACKING_MEMORY;
    backing->file = INVALID_HANDLE_VALUE;
    backing->can_read = TRUE;
    backing->can_write = TRUE;
    backing->class_name = L"Windows.Storage.Streams.InMemoryRandomAccessStream";
    hr = stream_create(backing, 0, &stream);
    backing_release(backing);
    if (FAILED(hr)) return hr;
    TRACE("created memory stream %p\n", stream);
    *out = &stream->IRandomAccessStream_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Windows.Storage.Streams.InMemoryRandomAccessStream factory
 * ------------------------------------------------------------------------ */
struct memstream_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static const struct iface_entry memstream_factory_table[] =
{
    IFACE_ENTRY(struct memstream_factory, IActivationFactory),
};

DEFINE_PRIMARY_IINSPECTABLE(memstream_factory, IActivationFactory, struct memstream_factory, memstream_factory_table,
                            L"Windows.Storage.Streams.InMemoryRandomAccessStream", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE memstream_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    IRandomAccessStream *stream;
    HRESULT hr;

    TRACE("instance %p\n", instance);
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = stream_create_memory(&stream))) return hr;
    *instance = (IInspectable *)stream;
    return S_OK;
}

static const IActivationFactoryVtbl memstream_factory_vtbl =
{
    memstream_factory_QueryInterface,
    memstream_factory_AddRef,
    memstream_factory_Release,
    memstream_factory_GetIids,
    memstream_factory_GetRuntimeClassName,
    memstream_factory_GetTrustLevel,
    memstream_factory_ActivateInstance,
};

static struct memstream_factory memstream_factory_object =
{
    {&memstream_factory_vtbl},
    1,
};

IActivationFactory *storage_memstream_factory = &memstream_factory_object.IActivationFactory_iface;
