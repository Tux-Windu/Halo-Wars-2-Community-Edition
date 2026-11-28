/* uwpshim - Windows.Storage.Streams.Buffer (IBuffer + IBufferByteAccess) and its
 * factory (IBufferFactory.Create, IBufferStatics). */

#include "storage_private.h"

struct buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
};

static const struct iface_entry buffer_table[] =
{
    IFACE_ENTRY(struct buffer, IBuffer),
    IFACE_ENTRY(struct buffer, IBufferByteAccess),
};

static void buffer_destroy(struct buffer *buffer)
{
    TRACE("buffer %p\n", buffer);
    free(buffer->data);
    free(buffer);
}

DEFINE_PRIMARY_IINSPECTABLE(buffer, IBuffer, struct buffer, buffer_table, L"Windows.Storage.Streams.Buffer", buffer_destroy)

static HRESULT STDMETHODCALLTYPE buffer_get_Capacity(IBuffer *iface, UINT32 *value)
{
    struct buffer *buffer = impl_from_IBuffer(iface);
    if (!value) return E_POINTER;
    *value = buffer->capacity;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE buffer_get_Length(IBuffer *iface, UINT32 *value)
{
    struct buffer *buffer = impl_from_IBuffer(iface);
    if (!value) return E_POINTER;
    *value = buffer->length;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE buffer_put_Length(IBuffer *iface, UINT32 value)
{
    struct buffer *buffer = impl_from_IBuffer(iface);
    TRACE("buffer %p, value %u\n", buffer, value);
    if (value > buffer->capacity) return E_INVALIDARG;
    buffer->length = value;
    return S_OK;
}

static const IBufferVtbl buffer_vtbl =
{
    buffer_QueryInterface,
    buffer_AddRef,
    buffer_Release,
    buffer_GetIids,
    buffer_GetRuntimeClassName,
    buffer_GetTrustLevel,
    buffer_get_Capacity,
    buffer_get_Length,
    buffer_put_Length,
};

/* --- IBufferByteAccess (plain COM, forwards to the IBuffer identity) --- */
static inline struct buffer *impl_from_IBufferByteAccess(IBufferByteAccess *iface)
{
    return CONTAINING_RECORD(iface, struct buffer, IBufferByteAccess_iface);
}

static HRESULT STDMETHODCALLTYPE byteaccess_QueryInterface(IBufferByteAccess *iface, REFIID iid, void **out)
{
    struct buffer *buffer = impl_from_IBufferByteAccess(iface);
    return IBuffer_QueryInterface(&buffer->IBuffer_iface, iid, out);
}
static ULONG STDMETHODCALLTYPE byteaccess_AddRef(IBufferByteAccess *iface)
{
    struct buffer *buffer = impl_from_IBufferByteAccess(iface);
    return IBuffer_AddRef(&buffer->IBuffer_iface);
}
static ULONG STDMETHODCALLTYPE byteaccess_Release(IBufferByteAccess *iface)
{
    struct buffer *buffer = impl_from_IBufferByteAccess(iface);
    return IBuffer_Release(&buffer->IBuffer_iface);
}
static HRESULT STDMETHODCALLTYPE byteaccess_Buffer(IBufferByteAccess *iface, BYTE **value)
{
    struct buffer *buffer = impl_from_IBufferByteAccess(iface);
    if (!value) return E_POINTER;
    *value = buffer->data;
    return S_OK;
}

static const IBufferByteAccessVtbl byteaccess_vtbl =
{
    byteaccess_QueryInterface,
    byteaccess_AddRef,
    byteaccess_Release,
    byteaccess_Buffer,
};

HRESULT buffer_create(UINT32 capacity, IBuffer **out)
{
    struct buffer *buffer;

    *out = NULL;
    if (!(buffer = calloc(1, sizeof(*buffer)))) return E_OUTOFMEMORY;
    /* always allocate at least one byte so Buffer() never returns NULL */
    if (!(buffer->data = calloc(1, capacity ? capacity : 1)))
    {
        free(buffer);
        return E_OUTOFMEMORY;
    }
    buffer->IBuffer_iface.lpVtbl = &buffer_vtbl;
    buffer->IBufferByteAccess_iface.lpVtbl = &byteaccess_vtbl;
    buffer->ref = 1;
    buffer->capacity = capacity;
    TRACE("created buffer %p, capacity %u\n", buffer, capacity);
    *out = &buffer->IBuffer_iface;
    return S_OK;
}

HRESULT buffer_bytes(IBuffer *buffer, BYTE **data, UINT32 *length, UINT32 *capacity)
{
    IBufferByteAccess *access;
    HRESULT hr;

    *data = NULL;
    if (length) *length = 0;
    if (capacity) *capacity = 0;
    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access)))
    {
        FIXME("IBuffer %p does not implement IBufferByteAccess, hr %#lx\n", buffer, (unsigned long)hr);
        return hr;
    }
    hr = IBufferByteAccess_Buffer(access, data);
    IBufferByteAccess_Release(access);
    if (FAILED(hr)) return hr;
    if (length && FAILED(hr = IBuffer_get_Length(buffer, length))) return hr;
    if (capacity && FAILED(hr = IBuffer_get_Capacity(buffer, capacity))) return hr;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Factory: IActivationFactory + IBufferFactory + IBufferStatics
 * ------------------------------------------------------------------------ */
struct buffer_factory
{
    IActivationFactory IActivationFactory_iface;
    IBufferFactory IBufferFactory_iface;
    IBufferStatics IBufferStatics_iface;
    LONG ref;
};

static const struct iface_entry buffer_factory_table[] =
{
    IFACE_ENTRY(struct buffer_factory, IActivationFactory),
    IFACE_ENTRY(struct buffer_factory, IBufferFactory),
    IFACE_ENTRY(struct buffer_factory, IBufferStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(buf_factory, IActivationFactory, struct buffer_factory, buffer_factory_table,
                            L"Windows.Storage.Streams.Buffer", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE buf_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("Buffer has no default constructor (use IBufferFactory.Create), returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl buf_factory_vtbl =
{
    buf_factory_QueryInterface,
    buf_factory_AddRef,
    buf_factory_Release,
    buf_factory_GetIids,
    buf_factory_GetRuntimeClassName,
    buf_factory_GetTrustLevel,
    buf_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(buf_bfactory, IBufferFactory, struct buffer_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE buf_bfactory_Create(IBufferFactory *iface, UINT32 capacity, IBuffer **value)
{
    TRACE("capacity %u, value %p\n", capacity, value);
    if (!value) return E_POINTER;
    return buffer_create(capacity, value);
}

static const IBufferFactoryVtbl buf_bfactory_vtbl =
{
    buf_bfactory_QueryInterface,
    buf_bfactory_AddRef,
    buf_bfactory_Release,
    buf_bfactory_GetIids,
    buf_bfactory_GetRuntimeClassName,
    buf_bfactory_GetTrustLevel,
    buf_bfactory_Create,
};

DEFINE_IINSPECTABLE(buf_statics, IBufferStatics, struct buffer_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE buf_statics_CreateCopyFromMemoryBuffer(IBufferStatics *iface, IMemoryBuffer *input, IBuffer **value)
{
    FIXME("input %p: IMemoryBuffer is not supported, returning E_NOTIMPL\n", input);
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE buf_statics_CreateMemoryBufferOverIBuffer(IBufferStatics *iface, IBuffer *input, IMemoryBuffer **value)
{
    FIXME("input %p: IMemoryBuffer is not supported, returning E_NOTIMPL\n", input);
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static const IBufferStaticsVtbl buf_statics_vtbl =
{
    buf_statics_QueryInterface,
    buf_statics_AddRef,
    buf_statics_Release,
    buf_statics_GetIids,
    buf_statics_GetRuntimeClassName,
    buf_statics_GetTrustLevel,
    buf_statics_CreateCopyFromMemoryBuffer,
    buf_statics_CreateMemoryBufferOverIBuffer,
};

static struct buffer_factory buffer_factory_object =
{
    {&buf_factory_vtbl},
    {&buf_bfactory_vtbl},
    {&buf_statics_vtbl},
    1,
};

IActivationFactory *storage_buffer_factory = &buffer_factory_object.IActivationFactory_iface;
