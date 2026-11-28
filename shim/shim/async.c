/* uwpshim - IAsyncAction / IAsyncOperation<boolean> objects returned by
 * CoreDispatcher.RunAsync & co.  One struct serves both shapes; QueryInterface
 * only answers for the interface matching the object's kind. */

#include "uwpshim_private.h"

struct async_object
{
    IAsyncAction IAsyncAction_iface;
    IAsyncOperation_boolean IAsyncOperation_boolean_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    enum async_kind kind;
    UINT32 id;
    AsyncStatus status;
    HRESULT error;
    boolean result;
    boolean closed;
    IUnknown *completed; /* IAsyncActionCompletedHandler or IAsyncOperationCompletedHandler_boolean */
};

static LONG next_async_id;

static inline struct async_object *impl_from_IAsyncAction(IAsyncAction *iface)
{
    return CONTAINING_RECORD(iface, struct async_object, IAsyncAction_iface);
}
static inline struct async_object *impl_from_IAsyncOperation_boolean(IAsyncOperation_boolean *iface)
{
    return CONTAINING_RECORD(iface, struct async_object, IAsyncOperation_boolean_iface);
}
static inline struct async_object *impl_from_IAsyncInfo(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct async_object, IAsyncInfo_iface);
}

static void async_destroy(struct async_object *async)
{
    TRACE("async %p\n", async);
    if (async->completed) IUnknown_Release(async->completed);
    free(async);
}

static HRESULT async_qi(struct async_object *async, REFIID iid, void **out)
{
    IUnknown *primary = async->kind == ASYNC_ACTION ? (IUnknown *)&async->IAsyncAction_iface
                                                    : (IUnknown *)&async->IAsyncOperation_boolean_iface;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = primary;
    else if (async->kind == ASYNC_ACTION && IsEqualGUID(iid, &IID_IAsyncAction))
        *out = &async->IAsyncAction_iface;
    else if (async->kind == ASYNC_OPERATION_BOOL && IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
        *out = &async->IAsyncOperation_boolean_iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo))
        *out = &async->IAsyncInfo_iface;
    else
    {
        TRACE("async_object: %s not supported, returning E_NOINTERFACE\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG async_addref_impl(struct async_object *async)
{
    return InterlockedIncrement(&async->ref);
}

static ULONG async_release_impl(struct async_object *async)
{
    ULONG ref = InterlockedDecrement(&async->ref);
    if (!ref) async_destroy(async);
    return ref;
}

static HRESULT async_get_iids(struct async_object *async, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = async->kind == ASYNC_ACTION ? IID_IAsyncAction : IID_IAsyncOperation_boolean;
    (*iids)[1] = IID_IAsyncInfo;
    *iid_count = 2;
    return S_OK;
}

static HRESULT async_get_class_name(struct async_object *async, HSTRING *name)
{
    if (!name) return E_POINTER;
    return hstring_from_wide(async->kind == ASYNC_ACTION ? L"Windows.Foundation.IAsyncAction"
                                                         : L"Windows.Foundation.IAsyncOperation`1<Boolean>", name);
}

static HRESULT async_get_trust_level(TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

/* Stores the completed handler; invokes it immediately when already completed. */
static HRESULT async_put_completed(struct async_object *async, IUnknown *handler)
{
    BOOL invoke_now = FALSE;

    TRACE("async %p, handler %p\n", async, handler);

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
        invoke_now = async->status != Started;
    }
    LeaveCriticalSection(&uwpshim_cs);

    if (invoke_now)
    {
        if (async->kind == ASYNC_ACTION)
            IAsyncActionCompletedHandler_Invoke((IAsyncActionCompletedHandler *)handler, &async->IAsyncAction_iface, async->status);
        else
            IAsyncOperationCompletedHandler_boolean_Invoke((IAsyncOperationCompletedHandler_boolean *)handler,
                                                           &async->IAsyncOperation_boolean_iface, async->status);
    }
    return S_OK;
}

static HRESULT async_get_completed(struct async_object *async, IUnknown **handler)
{
    if (!handler) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *handler = async->completed;
    if (*handler) IUnknown_AddRef(*handler);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT async_get_results(struct async_object *async, boolean *result)
{
    HRESULT hr;

    EnterCriticalSection(&uwpshim_cs);
    switch (async->status)
    {
    case Completed:
        if (result) *result = async->result;
        hr = S_OK;
        break;
    case Error:
        hr = async->error;
        break;
    case Canceled:
        hr = E_ABORT;
        break;
    default:
        hr = E_ILLEGAL_METHOD_CALL;
        break;
    }
    LeaveCriticalSection(&uwpshim_cs);
    return hr;
}

/* --- IAsyncAction --- */
static HRESULT STDMETHODCALLTYPE action_QueryInterface(IAsyncAction *iface, REFIID iid, void **out)
{
    return async_qi(impl_from_IAsyncAction(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE action_AddRef(IAsyncAction *iface)
{
    return async_addref_impl(impl_from_IAsyncAction(iface));
}
static ULONG STDMETHODCALLTYPE action_Release(IAsyncAction *iface)
{
    return async_release_impl(impl_from_IAsyncAction(iface));
}
static HRESULT STDMETHODCALLTYPE action_GetIids(IAsyncAction *iface, ULONG *iid_count, IID **iids)
{
    return async_get_iids(impl_from_IAsyncAction(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE action_GetRuntimeClassName(IAsyncAction *iface, HSTRING *class_name)
{
    return async_get_class_name(impl_from_IAsyncAction(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE action_GetTrustLevel(IAsyncAction *iface, TrustLevel *trust_level)
{
    return async_get_trust_level(trust_level);
}
static HRESULT STDMETHODCALLTYPE action_put_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler *handler)
{
    return async_put_completed(impl_from_IAsyncAction(iface), (IUnknown *)handler);
}
static HRESULT STDMETHODCALLTYPE action_get_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler **handler)
{
    return async_get_completed(impl_from_IAsyncAction(iface), (IUnknown **)handler);
}
static HRESULT STDMETHODCALLTYPE action_GetResults(IAsyncAction *iface)
{
    return async_get_results(impl_from_IAsyncAction(iface), NULL);
}

static const IAsyncActionVtbl action_vtbl =
{
    action_QueryInterface,
    action_AddRef,
    action_Release,
    action_GetIids,
    action_GetRuntimeClassName,
    action_GetTrustLevel,
    action_put_Completed,
    action_get_Completed,
    action_GetResults,
};

/* --- IAsyncOperation<boolean> --- */
static HRESULT STDMETHODCALLTYPE operation_QueryInterface(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    return async_qi(impl_from_IAsyncOperation_boolean(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE operation_AddRef(IAsyncOperation_boolean *iface)
{
    return async_addref_impl(impl_from_IAsyncOperation_boolean(iface));
}
static ULONG STDMETHODCALLTYPE operation_Release(IAsyncOperation_boolean *iface)
{
    return async_release_impl(impl_from_IAsyncOperation_boolean(iface));
}
static HRESULT STDMETHODCALLTYPE operation_GetIids(IAsyncOperation_boolean *iface, ULONG *iid_count, IID **iids)
{
    return async_get_iids(impl_from_IAsyncOperation_boolean(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE operation_GetRuntimeClassName(IAsyncOperation_boolean *iface, HSTRING *class_name)
{
    return async_get_class_name(impl_from_IAsyncOperation_boolean(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE operation_GetTrustLevel(IAsyncOperation_boolean *iface, TrustLevel *trust_level)
{
    return async_get_trust_level(trust_level);
}
static HRESULT STDMETHODCALLTYPE operation_put_Completed(IAsyncOperation_boolean *iface, IAsyncOperationCompletedHandler_boolean *handler)
{
    return async_put_completed(impl_from_IAsyncOperation_boolean(iface), (IUnknown *)handler);
}
static HRESULT STDMETHODCALLTYPE operation_get_Completed(IAsyncOperation_boolean *iface, IAsyncOperationCompletedHandler_boolean **handler)
{
    return async_get_completed(impl_from_IAsyncOperation_boolean(iface), (IUnknown **)handler);
}
static HRESULT STDMETHODCALLTYPE operation_GetResults(IAsyncOperation_boolean *iface, boolean *results)
{
    if (!results) return E_POINTER;
    *results = FALSE;
    return async_get_results(impl_from_IAsyncOperation_boolean(iface), results);
}

static const IAsyncOperation_booleanVtbl operation_vtbl =
{
    operation_QueryInterface,
    operation_AddRef,
    operation_Release,
    operation_GetIids,
    operation_GetRuntimeClassName,
    operation_GetTrustLevel,
    operation_put_Completed,
    operation_get_Completed,
    operation_GetResults,
};

/* --- IAsyncInfo --- */
static HRESULT STDMETHODCALLTYPE info_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    return async_qi(impl_from_IAsyncInfo(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE info_AddRef(IAsyncInfo *iface)
{
    return async_addref_impl(impl_from_IAsyncInfo(iface));
}
static ULONG STDMETHODCALLTYPE info_Release(IAsyncInfo *iface)
{
    return async_release_impl(impl_from_IAsyncInfo(iface));
}
static HRESULT STDMETHODCALLTYPE info_GetIids(IAsyncInfo *iface, ULONG *iid_count, IID **iids)
{
    return async_get_iids(impl_from_IAsyncInfo(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE info_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *class_name)
{
    return async_get_class_name(impl_from_IAsyncInfo(iface), class_name);
}
static HRESULT STDMETHODCALLTYPE info_GetTrustLevel(IAsyncInfo *iface, TrustLevel *trust_level)
{
    return async_get_trust_level(trust_level);
}
static HRESULT STDMETHODCALLTYPE info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct async_object *async = impl_from_IAsyncInfo(iface);
    if (!id) return E_POINTER;
    *id = async->id;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct async_object *async = impl_from_IAsyncInfo(iface);
    if (!status) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *status = async->status;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct async_object *async = impl_from_IAsyncInfo(iface);
    if (!error_code) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *error_code = async->error;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE info_Cancel(IAsyncInfo *iface)
{
    struct async_object *async = impl_from_IAsyncInfo(iface);
    TRACE("async %p (no-op: dispatched handlers cannot be cancelled)\n", async);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE info_Close(IAsyncInfo *iface)
{
    struct async_object *async = impl_from_IAsyncInfo(iface);
    TRACE("async %p\n", async);
    async->closed = TRUE;
    return S_OK;
}

static const IAsyncInfoVtbl info_vtbl =
{
    info_QueryInterface,
    info_AddRef,
    info_Release,
    info_GetIids,
    info_GetRuntimeClassName,
    info_GetTrustLevel,
    info_get_Id,
    info_get_Status,
    info_get_ErrorCode,
    info_Cancel,
    info_Close,
};

/* --- internal API --- */
HRESULT async_create(enum async_kind kind, struct async_object **out)
{
    struct async_object *async;

    *out = NULL;
    if (!(async = calloc(1, sizeof(*async)))) return E_OUTOFMEMORY;
    async->IAsyncAction_iface.lpVtbl = &action_vtbl;
    async->IAsyncOperation_boolean_iface.lpVtbl = &operation_vtbl;
    async->IAsyncInfo_iface.lpVtbl = &info_vtbl;
    async->ref = 1;
    async->kind = kind;
    async->id = (UINT32)InterlockedIncrement(&next_async_id);
    async->status = Started;
    async->error = S_OK;
    TRACE("created async %p, kind %d, id %u\n", async, kind, async->id);
    *out = async;
    return S_OK;
}

IAsyncAction *async_action_iface(struct async_object *async)
{
    return &async->IAsyncAction_iface;
}

IAsyncOperation_boolean *async_operation_iface(struct async_object *async)
{
    return &async->IAsyncOperation_boolean_iface;
}

IInspectable *async_inspectable(struct async_object *async)
{
    return async->kind == ASYNC_ACTION ? (IInspectable *)&async->IAsyncAction_iface
                                       : (IInspectable *)&async->IAsyncOperation_boolean_iface;
}

void async_complete(struct async_object *async, HRESULT error, boolean result)
{
    IUnknown *handler;

    EnterCriticalSection(&uwpshim_cs);
    if (async->status != Started)
    {
        LeaveCriticalSection(&uwpshim_cs);
        return;
    }
    async->error = error;
    async->result = result;
    async->status = FAILED(error) ? Error : Completed;
    handler = async->completed;
    if (handler) IUnknown_AddRef(handler);
    LeaveCriticalSection(&uwpshim_cs);

    TRACE("async %p completed, status %d, hr %#lx\n", async, async->status, (unsigned long)error);

    if (handler)
    {
        if (async->kind == ASYNC_ACTION)
            IAsyncActionCompletedHandler_Invoke((IAsyncActionCompletedHandler *)handler, &async->IAsyncAction_iface, async->status);
        else
            IAsyncOperationCompletedHandler_boolean_Invoke((IAsyncOperationCompletedHandler_boolean *)handler,
                                                           &async->IAsyncOperation_boolean_iface, async->status);
        IUnknown_Release(handler);
    }
}

void async_addref(struct async_object *async)
{
    async_addref_impl(async);
}

void async_release(struct async_object *async)
{
    async_release_impl(async);
}
