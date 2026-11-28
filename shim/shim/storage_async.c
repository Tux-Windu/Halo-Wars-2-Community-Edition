/* uwpshim - completed IAsyncOperation<T> / IAsyncOperationWithProgress<T,P>
 * objects for the storage classes (async.c only knows IAsyncAction and
 * IAsyncOperation<boolean>).
 *
 * All storage operations do their work synchronously inside the call, so the
 * object is created already in the Completed (or Error) state; the result is
 * stored as a variant (IUnknown* / HSTRING / UINT32 / boolean / enum) and the
 * Completed handler is invoked from put_Completed.  Which IAsyncOperation<T>
 * instantiation the object represents is a per-object IID (the vtable shape is
 * the same for every T, see storage_private.h). */

#include "storage_private.h"

struct storage_async
{
    IAsyncGeneric IAsyncGeneric_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IID iid;
    const WCHAR *class_name;
    BOOL with_progress;
    enum storage_async_kind kind;
    union storage_async_result result;
    HRESULT error;
    AsyncStatus status;
    UINT32 id;
    IUnknown *completed;
    IUnknown *progress;
    boolean closed;
};

static LONG next_storage_async_id;

static inline struct storage_async *impl_from_IAsyncGeneric(IAsyncGeneric *iface)
{
    return CONTAINING_RECORD(iface, struct storage_async, IAsyncGeneric_iface);
}
static inline struct storage_async *impl_from_IAsyncInfo(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct storage_async, IAsyncInfo_iface);
}

static void storage_async_destroy(struct storage_async *async)
{
    TRACE("async %p\n", async);
    if (async->completed) IUnknown_Release(async->completed);
    if (async->progress) IUnknown_Release(async->progress);
    switch (async->kind)
    {
    case STORAGE_ASYNC_UNKNOWN:
        if (async->result.unknown) IUnknown_Release(async->result.unknown);
        break;
    case STORAGE_ASYNC_HSTRING:
        WindowsDeleteString(async->result.string);
        break;
    default:
        break;
    }
    free(async);
}

static HRESULT storage_async_qi(struct storage_async *async, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &async->iid))
        *out = &async->IAsyncGeneric_iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo))
        *out = &async->IAsyncInfo_iface;
    else
    {
        TRACE("storage_async %p (%ls): %s not supported, returning E_NOINTERFACE\n", async, async->class_name, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG storage_async_addref(struct storage_async *async)
{
    return InterlockedIncrement(&async->ref);
}

static ULONG storage_async_release(struct storage_async *async)
{
    ULONG ref = InterlockedDecrement(&async->ref);
    if (!ref) storage_async_destroy(async);
    return ref;
}

static HRESULT storage_async_get_iids(struct storage_async *async, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = async->iid;
    (*iids)[1] = IID_IAsyncInfo;
    *iid_count = 2;
    return S_OK;
}

static HRESULT storage_async_class_name(struct storage_async *async, HSTRING *name)
{
    if (!name) return E_POINTER;
    return hstring_from_wide(async->class_name, name);
}

static HRESULT storage_async_trust_level(TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

/* Stores the Completed handler and, since the operation is already finished,
 * invokes it right away (same semantics as async.c). */
static HRESULT storage_async_put_completed(struct storage_async *async, IUnknown *handler)
{
    TRACE("async %p (%ls), handler %p\n", async, async->class_name, handler);

    EnterCriticalSection(&uwpshim_cs);
    if (async->completed)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    if (handler)
    {
        async->completed = handler;
        IUnknown_AddRef(handler);
    }
    LeaveCriticalSection(&uwpshim_cs);

    if (handler)
        ((IAsyncGenericCompletedHandler *)handler)->lpVtbl->Invoke((IAsyncGenericCompletedHandler *)handler,
                                                                   &async->IAsyncGeneric_iface, async->status);
    return S_OK;
}

static HRESULT storage_async_get_handler(IUnknown **slot, IUnknown **handler)
{
    if (!handler) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *handler = *slot;
    if (*handler) IUnknown_AddRef(*handler);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT storage_async_get_results(struct storage_async *async, void *results)
{
    if (!results) return E_POINTER;

    switch (async->kind)
    {
    case STORAGE_ASYNC_UNKNOWN: *(IUnknown **)results = NULL; break;
    case STORAGE_ASYNC_HSTRING: *(HSTRING *)results = NULL; break;
    case STORAGE_ASYNC_UINT32: *(UINT32 *)results = 0; break;
    case STORAGE_ASYNC_BOOLEAN: *(boolean *)results = FALSE; break;
    case STORAGE_ASYNC_ENUM: *(INT32 *)results = 0; break;
    }

    switch (async->status)
    {
    case Completed:
        break;
    case Error:
        return async->error;
    case Canceled:
        return E_ABORT;
    default:
        return E_ILLEGAL_METHOD_CALL;
    }

    switch (async->kind)
    {
    case STORAGE_ASYNC_UNKNOWN:
        if (async->result.unknown) IUnknown_AddRef(async->result.unknown);
        *(IUnknown **)results = async->result.unknown;
        return S_OK;
    case STORAGE_ASYNC_HSTRING:
        return WindowsDuplicateString(async->result.string, (HSTRING *)results);
    case STORAGE_ASYNC_UINT32:
        *(UINT32 *)results = async->result.u32;
        return S_OK;
    case STORAGE_ASYNC_BOOLEAN:
        *(boolean *)results = async->result.b;
        return S_OK;
    case STORAGE_ASYNC_ENUM:
        *(INT32 *)results = async->result.e;
        return S_OK;
    }
    return E_FAIL;
}

/* --- IAsyncOperation<T> shape --- */
static HRESULT STDMETHODCALLTYPE op_QueryInterface(IAsyncGeneric *iface, REFIID iid, void **out)
{
    return storage_async_qi(impl_from_IAsyncGeneric(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE op_AddRef(IAsyncGeneric *iface)
{
    return storage_async_addref(impl_from_IAsyncGeneric(iface));
}
static ULONG STDMETHODCALLTYPE op_Release(IAsyncGeneric *iface)
{
    return storage_async_release(impl_from_IAsyncGeneric(iface));
}
static HRESULT STDMETHODCALLTYPE op_GetIids(IAsyncGeneric *iface, ULONG *iid_count, IID **iids)
{
    return storage_async_get_iids(impl_from_IAsyncGeneric(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE op_GetRuntimeClassName(IAsyncGeneric *iface, HSTRING *class_name)
{
    return storage_async_class_name(impl_from_IAsyncGeneric(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE op_GetTrustLevel(IAsyncGeneric *iface, TrustLevel *trust_level)
{
    return storage_async_trust_level(trust_level);
}
static HRESULT STDMETHODCALLTYPE op_put_Progress(IAsyncGeneric *iface, IUnknown *handler)
{
    struct storage_async *async = impl_from_IAsyncGeneric(iface);
    TRACE("async %p, handler %p (never invoked: the operation is already complete)\n", async, handler);
    EnterCriticalSection(&uwpshim_cs);
    if (async->progress) IUnknown_Release(async->progress);
    async->progress = handler;
    if (handler) IUnknown_AddRef(handler);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE op_get_Progress(IAsyncGeneric *iface, IUnknown **handler)
{
    return storage_async_get_handler(&impl_from_IAsyncGeneric(iface)->progress, handler);
}
static HRESULT STDMETHODCALLTYPE op_put_Completed(IAsyncGeneric *iface, IUnknown *handler)
{
    return storage_async_put_completed(impl_from_IAsyncGeneric(iface), handler);
}
static HRESULT STDMETHODCALLTYPE op_get_Completed(IAsyncGeneric *iface, IUnknown **handler)
{
    return storage_async_get_handler(&impl_from_IAsyncGeneric(iface)->completed, handler);
}
static HRESULT STDMETHODCALLTYPE op_GetResults(IAsyncGeneric *iface, void *results)
{
    return storage_async_get_results(impl_from_IAsyncGeneric(iface), results);
}

static const IAsyncGenericVtbl op_vtbl =
{
    op_QueryInterface,
    op_AddRef,
    op_Release,
    op_GetIids,
    op_GetRuntimeClassName,
    op_GetTrustLevel,
    op_put_Completed,
    op_get_Completed,
    op_GetResults,
};

static const IAsyncGenericWithProgressVtbl op_progress_vtbl =
{
    op_QueryInterface,
    op_AddRef,
    op_Release,
    op_GetIids,
    op_GetRuntimeClassName,
    op_GetTrustLevel,
    op_put_Progress,
    op_get_Progress,
    op_put_Completed,
    op_get_Completed,
    op_GetResults,
};

/* --- IAsyncInfo --- */
static HRESULT STDMETHODCALLTYPE sinfo_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    return storage_async_qi(impl_from_IAsyncInfo(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE sinfo_AddRef(IAsyncInfo *iface)
{
    return storage_async_addref(impl_from_IAsyncInfo(iface));
}
static ULONG STDMETHODCALLTYPE sinfo_Release(IAsyncInfo *iface)
{
    return storage_async_release(impl_from_IAsyncInfo(iface));
}
static HRESULT STDMETHODCALLTYPE sinfo_GetIids(IAsyncInfo *iface, ULONG *iid_count, IID **iids)
{
    return storage_async_get_iids(impl_from_IAsyncInfo(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE sinfo_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *class_name)
{
    return storage_async_class_name(impl_from_IAsyncInfo(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE sinfo_GetTrustLevel(IAsyncInfo *iface, TrustLevel *trust_level)
{
    return storage_async_trust_level(trust_level);
}
static HRESULT STDMETHODCALLTYPE sinfo_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct storage_async *async = impl_from_IAsyncInfo(iface);
    if (!id) return E_POINTER;
    *id = async->id;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sinfo_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct storage_async *async = impl_from_IAsyncInfo(iface);
    if (!status) return E_POINTER;
    *status = async->status;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sinfo_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct storage_async *async = impl_from_IAsyncInfo(iface);
    if (!error_code) return E_POINTER;
    *error_code = async->error;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sinfo_Cancel(IAsyncInfo *iface)
{
    struct storage_async *async = impl_from_IAsyncInfo(iface);
    TRACE("async %p (no-op: already complete)\n", async);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sinfo_Close(IAsyncInfo *iface)
{
    struct storage_async *async = impl_from_IAsyncInfo(iface);
    TRACE("async %p\n", async);
    async->closed = TRUE;
    return S_OK;
}

static const IAsyncInfoVtbl sinfo_vtbl =
{
    sinfo_QueryInterface,
    sinfo_AddRef,
    sinfo_Release,
    sinfo_GetIids,
    sinfo_GetRuntimeClassName,
    sinfo_GetTrustLevel,
    sinfo_get_Id,
    sinfo_get_Status,
    sinfo_get_ErrorCode,
    sinfo_Cancel,
    sinfo_Close,
};

/* --- internal API --- */
HRESULT storage_async_completed(REFIID iid, const WCHAR *class_name, BOOL with_progress, enum storage_async_kind kind,
                                HRESULT error, const union storage_async_result *result, void **out)
{
    struct storage_async *async;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(async = calloc(1, sizeof(*async)))) return E_OUTOFMEMORY;
    async->IAsyncGeneric_iface.lpVtbl = with_progress ? (const IAsyncGenericVtbl *)&op_progress_vtbl : &op_vtbl;
    async->IAsyncInfo_iface.lpVtbl = &sinfo_vtbl;
    async->ref = 1;
    async->iid = *iid;
    async->class_name = class_name ? class_name : L"Windows.Foundation.IAsyncOperation`1";
    async->with_progress = with_progress;
    async->kind = kind;
    async->id = (UINT32)InterlockedIncrement(&next_storage_async_id);
    async->error = error;
    if (FAILED(error))
    {
        async->status = Error;
        /* a failed operation carries no result; release what the caller handed over */
        if (result)
        {
            if (kind == STORAGE_ASYNC_UNKNOWN && result->unknown) IUnknown_Release(result->unknown);
            else if (kind == STORAGE_ASYNC_HSTRING) WindowsDeleteString(result->string);
        }
    }
    else
    {
        async->status = Completed;
        if (result) async->result = *result;
    }
    TRACE("created async %p (%ls), id %u, status %d, hr %#lx\n", async, async->class_name, async->id, async->status,
          (unsigned long)error);
    *out = &async->IAsyncGeneric_iface;
    return S_OK;
}

HRESULT storage_async_unknown(REFIID iid, const WCHAR *class_name, HRESULT error, IUnknown *result, void **out)
{
    union storage_async_result r;
    r.unknown = result;
    return storage_async_completed(iid, class_name, FALSE, STORAGE_ASYNC_UNKNOWN, error, &r, out);
}

HRESULT storage_async_hstring(REFIID iid, const WCHAR *class_name, HRESULT error, HSTRING result, void **out)
{
    union storage_async_result r;
    r.string = result;
    return storage_async_completed(iid, class_name, FALSE, STORAGE_ASYNC_HSTRING, error, &r, out);
}

HRESULT storage_async_uint32(REFIID iid, const WCHAR *class_name, BOOL with_progress, HRESULT error, UINT32 result, void **out)
{
    union storage_async_result r;
    r.u32 = result;
    return storage_async_completed(iid, class_name, with_progress, STORAGE_ASYNC_UINT32, error, &r, out);
}

HRESULT storage_async_boolean(REFIID iid, const WCHAR *class_name, HRESULT error, boolean result, void **out)
{
    union storage_async_result r;
    r.b = result;
    return storage_async_completed(iid, class_name, FALSE, STORAGE_ASYNC_BOOLEAN, error, &r, out);
}

HRESULT storage_async_action(HRESULT error, IAsyncAction **out)
{
    struct async_object *async;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = async_create(ASYNC_ACTION, &async))) return hr;
    async_complete(async, error, FALSE);
    *out = async_action_iface(async);
    return S_OK;
}
