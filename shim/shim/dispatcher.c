/* uwpshim - Windows.UI.Core.CoreDispatcher
 *
 * ProcessEvents pumps the Win32 message queue of the UI thread; RunAsync & co
 * queue delegates that are run on the UI thread (woken with WM_UWPSHIM_DISPATCH). */

#include "uwpshim_private.h"

struct dispatch_item
{
    struct dispatch_item *next;
    IUnknown *handler;           /* IDispatchedHandler or IIdleDispatchedHandler */
    BOOL idle;
    struct async_object *async;
};

struct dispatcher
{
    ICoreDispatcher ICoreDispatcher_iface;
    ICoreDispatcher2 ICoreDispatcher2_iface;
    ICoreDispatcherWithTaskPriority ICoreDispatcherWithTaskPriority_iface;
    ICoreAcceleratorKeys ICoreAcceleratorKeys_iface;
    LONG ref;
    DWORD thread_id;
    struct event_list ev_accel;   /* AcceleratorKeyActivated handlers */
    HWND hwnd;
    LONG quit;             /* WM_QUIT seen (sticky) */
    LONG stop;             /* StopProcessEvents called: ends the current ProcessEvents call */
    LONG processing;       /* nesting depth of ProcessEvents */
    CoreDispatcherPriority current_priority;
    struct dispatch_item *queue_head, *queue_tail;
};

/* IIdleDispatchedHandlerArgs passed to idle handlers. */
struct idle_args
{
    IIdleDispatchedHandlerArgs IIdleDispatchedHandlerArgs_iface;
    LONG ref;
};

static const struct iface_entry idle_args_table[] =
{
    IFACE_ENTRY(struct idle_args, IIdleDispatchedHandlerArgs),
};

static void idle_args_destroy(struct idle_args *args)
{
    free(args);
}

DEFINE_PRIMARY_IINSPECTABLE(idle_args, IIdleDispatchedHandlerArgs, struct idle_args, idle_args_table,
                            L"Windows.UI.Core.IdleDispatchedHandlerArgs", idle_args_destroy)

static HRESULT STDMETHODCALLTYPE idle_args_get_IsDispatcherIdle(IIdleDispatchedHandlerArgs *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static const IIdleDispatchedHandlerArgsVtbl idle_args_vtbl =
{
    idle_args_QueryInterface,
    idle_args_AddRef,
    idle_args_Release,
    idle_args_GetIids,
    idle_args_GetRuntimeClassName,
    idle_args_GetTrustLevel,
    idle_args_get_IsDispatcherIdle,
};

/* ------------------------------------------------------------------------ */

static const struct iface_entry dispatcher_table[] =
{
    IFACE_ENTRY(struct dispatcher, ICoreDispatcher),
    IFACE_ENTRY(struct dispatcher, ICoreDispatcher2),
    IFACE_ENTRY(struct dispatcher, ICoreDispatcherWithTaskPriority),
    IFACE_ENTRY(struct dispatcher, ICoreAcceleratorKeys),
};

static void dispatcher_destroy(struct dispatcher *dispatcher)
{
    struct dispatch_item *item, *next;

    TRACE("dispatcher %p\n", dispatcher);
    for (item = dispatcher->queue_head; item; item = next)
    {
        next = item->next;
        IUnknown_Release(item->handler);
        async_release(item->async);
        free(item);
    }
    event_list_clear(&dispatcher->ev_accel);
    free(dispatcher);
}

DEFINE_PRIMARY_IINSPECTABLE(dispatcher, ICoreDispatcher, struct dispatcher, dispatcher_table,
                            L"Windows.UI.Core.CoreDispatcher", dispatcher_destroy)

static BOOL dispatcher_has_access(struct dispatcher *dispatcher)
{
    return GetCurrentThreadId() == dispatcher->thread_id;
}

static HRESULT STDMETHODCALLTYPE dispatcher_get_HasThreadAccess(ICoreDispatcher *iface, boolean *value)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher(iface);
    if (!value) return E_POINTER;
    *value = dispatcher_has_access(dispatcher);
    return S_OK;
}

/* Dispatch one Win32 message. Returns FALSE when WM_QUIT was seen. */
static BOOL dispatch_message(struct dispatcher *dispatcher, MSG *msg)
{
    if (msg->message == WM_QUIT)
    {
        TRACE("WM_QUIT received, exit code %Iu\n", (size_t)msg->wParam);
        InterlockedExchange(&dispatcher->quit, 1);
        return FALSE;
    }
    if (!msg->hwnd && msg->message == WM_UWPSHIM_DISPATCH)
    {
        dispatcher_drain(dispatcher);
        return TRUE;
    }
    TranslateMessage(msg);
    DispatchMessageW(msg);
    return TRUE;
}

static HRESULT STDMETHODCALLTYPE dispatcher_ProcessEvents(ICoreDispatcher *iface, CoreProcessEventsOption options)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher(iface);
    MSG msg;

    if (!dispatcher_has_access(dispatcher))
    {
        WARN("ProcessEvents called from thread %#lx, UI thread is %#lx\n", (unsigned long)GetCurrentThreadId(),
             (unsigned long)dispatcher->thread_id);
        return RPC_E_WRONG_THREAD;
    }

    InterlockedIncrement(&dispatcher->processing);
    InterlockedExchange(&dispatcher->stop, 0);
    dispatcher_drain(dispatcher);

    switch (options)
    {
    case CoreProcessEventsOption_ProcessOneIfPresent:
        if (!dispatcher->quit && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) dispatch_message(dispatcher, &msg);
        break;

    case CoreProcessEventsOption_ProcessOneAndAllPending:
        /* Block until at least one event is available, then drain the queue. */
        if (!dispatcher->quit && !PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE))
        {
            BOOL ret = GetMessageW(&msg, NULL, 0, 0);
            if (ret == -1) break;
            if (!ret) msg.message = WM_QUIT;
            dispatch_message(dispatcher, &msg);
        }
        /* fall through */
    case CoreProcessEventsOption_ProcessAllIfPresent:
        while (!dispatcher->quit && !dispatcher->stop && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (!dispatch_message(dispatcher, &msg)) break;
        }
        break;

    case CoreProcessEventsOption_ProcessUntilQuit:
        while (!dispatcher->quit && !dispatcher->stop)
        {
            BOOL ret = GetMessageW(&msg, NULL, 0, 0);
            if (ret == -1) break;
            if (!ret) msg.message = WM_QUIT;
            if (!dispatch_message(dispatcher, &msg)) break;
            dispatcher_drain(dispatcher);
        }
        break;

    default:
        FIXME("unknown option %d\n", options);
        InterlockedDecrement(&dispatcher->processing);
        return E_INVALIDARG;
    }

    dispatcher_drain(dispatcher);
    InterlockedDecrement(&dispatcher->processing);
    return S_OK;
}

static HRESULT dispatcher_enqueue(struct dispatcher *dispatcher, IUnknown *handler, BOOL idle,
                                  enum async_kind kind, struct async_object **async_out)
{
    struct dispatch_item *item;
    HRESULT hr;

    *async_out = NULL;
    if (!handler) return E_INVALIDARG;
    if (!(item = calloc(1, sizeof(*item)))) return E_OUTOFMEMORY;
    if (FAILED(hr = async_create(kind, &item->async)))
    {
        free(item);
        return hr;
    }
    item->handler = handler;
    IUnknown_AddRef(handler);
    item->idle = idle;
    async_addref(item->async);
    *async_out = item->async;

    EnterCriticalSection(&uwpshim_cs);
    if (dispatcher->queue_tail) dispatcher->queue_tail->next = item;
    else dispatcher->queue_head = item;
    dispatcher->queue_tail = item;
    LeaveCriticalSection(&uwpshim_cs);

    /* Wake the UI thread. */
    if (!dispatcher->hwnd || !PostMessageW(dispatcher->hwnd, WM_UWPSHIM_DISPATCH, 0, 0))
        PostThreadMessageW(dispatcher->thread_id, WM_UWPSHIM_DISPATCH, 0, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_RunAsync(ICoreDispatcher *iface, CoreDispatcherPriority priority,
                                                     IDispatchedHandler *callback, IAsyncAction **action)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher(iface);
    struct async_object *async;
    HRESULT hr;

    TRACE("dispatcher %p, priority %d, callback %p, action %p\n", dispatcher, priority, callback, action);

    if (!action) return E_POINTER;
    *action = NULL;
    if (FAILED(hr = dispatcher_enqueue(dispatcher, (IUnknown *)callback, FALSE, ASYNC_ACTION, &async))) return hr;
    *action = async_action_iface(async); /* reference transferred to the caller */
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_RunIdleAsync(ICoreDispatcher *iface, IIdleDispatchedHandler *callback,
                                                         IAsyncAction **action)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher(iface);
    struct async_object *async;
    HRESULT hr;

    TRACE("dispatcher %p, callback %p, action %p\n", dispatcher, callback, action);

    if (!action) return E_POINTER;
    *action = NULL;
    if (FAILED(hr = dispatcher_enqueue(dispatcher, (IUnknown *)callback, TRUE, ASYNC_ACTION, &async))) return hr;
    *action = async_action_iface(async);
    return S_OK;
}

static const ICoreDispatcherVtbl dispatcher_vtbl =
{
    dispatcher_QueryInterface,
    dispatcher_AddRef,
    dispatcher_Release,
    dispatcher_GetIids,
    dispatcher_GetRuntimeClassName,
    dispatcher_GetTrustLevel,
    dispatcher_get_HasThreadAccess,
    dispatcher_ProcessEvents,
    dispatcher_RunAsync,
    dispatcher_RunIdleAsync,
};

/* --- ICoreDispatcher2 --- */
DEFINE_IINSPECTABLE(dispatcher2, ICoreDispatcher2, struct dispatcher, ICoreDispatcher_iface)

static HRESULT STDMETHODCALLTYPE dispatcher2_TryRunAsync(ICoreDispatcher2 *iface, CoreDispatcherPriority priority,
                                                         IDispatchedHandler *callback, IAsyncOperation_boolean **result)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher2(iface);
    struct async_object *async;
    HRESULT hr;

    TRACE("dispatcher %p, priority %d, callback %p, result %p\n", dispatcher, priority, callback, result);

    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = dispatcher_enqueue(dispatcher, (IUnknown *)callback, FALSE, ASYNC_OPERATION_BOOL, &async))) return hr;
    *result = async_operation_iface(async);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher2_TryRunIdleAsync(ICoreDispatcher2 *iface, IIdleDispatchedHandler *callback,
                                                             IAsyncOperation_boolean **result)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcher2(iface);
    struct async_object *async;
    HRESULT hr;

    TRACE("dispatcher %p, callback %p, result %p\n", dispatcher, callback, result);

    if (!result) return E_POINTER;
    *result = NULL;
    if (FAILED(hr = dispatcher_enqueue(dispatcher, (IUnknown *)callback, TRUE, ASYNC_OPERATION_BOOL, &async))) return hr;
    *result = async_operation_iface(async);
    return S_OK;
}

static const ICoreDispatcher2Vtbl dispatcher2_vtbl =
{
    dispatcher2_QueryInterface,
    dispatcher2_AddRef,
    dispatcher2_Release,
    dispatcher2_GetIids,
    dispatcher2_GetRuntimeClassName,
    dispatcher2_GetTrustLevel,
    dispatcher2_TryRunAsync,
    dispatcher2_TryRunIdleAsync,
};

/* --- ICoreDispatcherWithTaskPriority --- */
DEFINE_IINSPECTABLE(dispatcher_prio, ICoreDispatcherWithTaskPriority, struct dispatcher, ICoreDispatcher_iface)

static HRESULT STDMETHODCALLTYPE dispatcher_prio_get_CurrentPriority(ICoreDispatcherWithTaskPriority *iface,
                                                                     CoreDispatcherPriority *value)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcherWithTaskPriority(iface);
    if (!value) return E_POINTER;
    *value = dispatcher->current_priority;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_prio_put_CurrentPriority(ICoreDispatcherWithTaskPriority *iface,
                                                                     CoreDispatcherPriority value)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcherWithTaskPriority(iface);
    TRACE("dispatcher %p, value %d\n", dispatcher, value);
    dispatcher->current_priority = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_prio_ShouldYield(ICoreDispatcherWithTaskPriority *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_prio_ShouldYieldToPriority(ICoreDispatcherWithTaskPriority *iface,
                                                                       CoreDispatcherPriority priority, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dispatcher_prio_StopProcessEvents(ICoreDispatcherWithTaskPriority *iface)
{
    struct dispatcher *dispatcher = impl_from_ICoreDispatcherWithTaskPriority(iface);
    TRACE("dispatcher %p\n", dispatcher);
    InterlockedExchange(&dispatcher->stop, 1);
    /* Wake a blocking GetMessage loop. */
    if (!dispatcher->hwnd || !PostMessageW(dispatcher->hwnd, WM_UWPSHIM_DISPATCH, 0, 0))
        PostThreadMessageW(dispatcher->thread_id, WM_UWPSHIM_DISPATCH, 0, 0);
    return S_OK;
}

static const ICoreDispatcherWithTaskPriorityVtbl dispatcher_prio_vtbl =
{
    dispatcher_prio_QueryInterface,
    dispatcher_prio_AddRef,
    dispatcher_prio_Release,
    dispatcher_prio_GetIids,
    dispatcher_prio_GetRuntimeClassName,
    dispatcher_prio_GetTrustLevel,
    dispatcher_prio_get_CurrentPriority,
    dispatcher_prio_put_CurrentPriority,
    dispatcher_prio_ShouldYield,
    dispatcher_prio_ShouldYieldToPriority,
    dispatcher_prio_StopProcessEvents,
};

/* --- internal API --- */
/* ------------------------------------------------------------------------
 * ICoreAcceleratorKeys (AcceleratorKeyActivated)
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE(dispatcher_accel, ICoreAcceleratorKeys, struct dispatcher, ICoreDispatcher_iface)
DEFINE_EVENT_ADD_REMOVE(dispatcher_accel, ICoreAcceleratorKeys, struct dispatcher, AcceleratorKeyActivated,
                        ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs, ev_accel)

static const ICoreAcceleratorKeysVtbl dispatcher_accel_vtbl =
{
    dispatcher_accel_QueryInterface,
    dispatcher_accel_AddRef,
    dispatcher_accel_Release,
    dispatcher_accel_GetIids,
    dispatcher_accel_GetRuntimeClassName,
    dispatcher_accel_GetTrustLevel,
    dispatcher_accel_add_AcceleratorKeyActivated,
    dispatcher_accel_remove_AcceleratorKeyActivated,
};

BOOL dispatcher_raise_accelerator(struct dispatcher *dispatcher, CoreAcceleratorKeyEventType type, VirtualKey key,
                                  const CorePhysicalKeyStatus *status)
{
    struct winargs *args;
    BOOL handled;

    if (!dispatcher || !dispatcher->ev_accel.count) return FALSE;
    if (!(args = winargs_create(WINARGS_ACCEL))) return FALSE;
    args->accel_type = type;
    args->key = key;
    args->key_status = *status;
    TRACE("dispatcher %p, type %d, vk %#x\n", dispatcher, type, key);
    RAISE_EVENT(&dispatcher->ev_accel, ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs,
                &dispatcher->ICoreDispatcher_iface, &args->IAcceleratorKeyEventArgs_iface);
    handled = args->handled;
    winargs_release(args);
    return handled;
}

HRESULT dispatcher_create(DWORD thread_id, struct dispatcher **out)
{
    struct dispatcher *dispatcher;

    *out = NULL;
    if (!(dispatcher = calloc(1, sizeof(*dispatcher)))) return E_OUTOFMEMORY;
    dispatcher->ICoreDispatcher_iface.lpVtbl = &dispatcher_vtbl;
    dispatcher->ICoreDispatcher2_iface.lpVtbl = &dispatcher2_vtbl;
    dispatcher->ICoreDispatcherWithTaskPriority_iface.lpVtbl = &dispatcher_prio_vtbl;
    dispatcher->ICoreAcceleratorKeys_iface.lpVtbl = &dispatcher_accel_vtbl;
    dispatcher->ref = 1;
    dispatcher->thread_id = thread_id;
    dispatcher->current_priority = CoreDispatcherPriority_Normal;
    TRACE("created dispatcher %p for thread %#lx\n", dispatcher, (unsigned long)thread_id);
    *out = dispatcher;
    return S_OK;
}

ICoreDispatcher *dispatcher_iface(struct dispatcher *dispatcher)
{
    return &dispatcher->ICoreDispatcher_iface;
}

void dispatcher_set_hwnd(struct dispatcher *dispatcher, HWND hwnd)
{
    dispatcher->hwnd = hwnd;
}

void dispatcher_drain(struct dispatcher *dispatcher)
{
    struct dispatch_item *item;

    for (;;)
    {
        HRESULT hr;

        EnterCriticalSection(&uwpshim_cs);
        item = dispatcher->queue_head;
        if (item)
        {
            dispatcher->queue_head = item->next;
            if (!dispatcher->queue_head) dispatcher->queue_tail = NULL;
        }
        LeaveCriticalSection(&uwpshim_cs);
        if (!item) break;

        TRACE("invoking %s handler %p\n", item->idle ? "idle" : "dispatched", item->handler);
        if (item->idle)
        {
            struct idle_args *args = calloc(1, sizeof(*args));
            if (args)
            {
                args->IIdleDispatchedHandlerArgs_iface.lpVtbl = &idle_args_vtbl;
                args->ref = 1;
                hr = IIdleDispatchedHandler_Invoke((IIdleDispatchedHandler *)item->handler, &args->IIdleDispatchedHandlerArgs_iface);
                IIdleDispatchedHandlerArgs_Release(&args->IIdleDispatchedHandlerArgs_iface);
            }
            else hr = E_OUTOFMEMORY;
        }
        else hr = IDispatchedHandler_Invoke((IDispatchedHandler *)item->handler);
        if (FAILED(hr)) WARN("dispatched handler %p returned %#lx\n", item->handler, (unsigned long)hr);

        /* The async object always completes successfully once the handler ran
         * (a failing handler is the app's own unhandled error, not ours). */
        async_complete(item->async, S_OK, TRUE);
        IUnknown_Release(item->handler);
        async_release(item->async);
        free(item);
    }
}

void dispatcher_request_quit(struct dispatcher *dispatcher)
{
    InterlockedExchange(&dispatcher->quit, 1);
}

BOOL dispatcher_quit_requested(struct dispatcher *dispatcher)
{
    return dispatcher->quit != 0;
}

void dispatcher_release(struct dispatcher *dispatcher)
{
    ICoreDispatcher_Release(&dispatcher->ICoreDispatcher_iface);
}
