/* uwpshim - Windows.System.Threading.ThreadPool / ThreadPoolTimer.
 *
 * ThreadPool.RunAsync runs the IWorkItemHandler on a Win32 thread-pool thread
 * (TrySubmitThreadpoolCallback) with the returned IAsyncAction as argument and
 * completes the action (invoking its Completed handler on the pool thread)
 * when the handler returns.  ThreadPoolTimer uses CreateThreadpoolTimer;
 * TimeSpan values are in 100 ns units. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * ThreadPool work items
 * ------------------------------------------------------------------------ */
struct sys_workitem
{
    struct async_object *async;
    IWorkItemHandler *handler;
    WorkItemPriority priority;
    WorkItemOptions options;
};

static VOID CALLBACK sys_workitem_callback(PTP_CALLBACK_INSTANCE instance, void *context)
{
    struct sys_workitem *item = context;
    IAsyncAction *action = async_action_iface(item->async);
    HRESULT hr;

    (void)instance;
    TRACE("running work item %p, handler %p, action %p\n", item, item->handler, action);
    hr = IWorkItemHandler_Invoke(item->handler, action);
    TRACE("work item %p handler returned %#lx\n", item, (unsigned long)hr);
    async_complete(item->async, hr, FALSE);
    IWorkItemHandler_Release(item->handler);
    async_release(item->async);
    free(item);
}

static HRESULT sys_threadpool_run(IWorkItemHandler *handler, WorkItemPriority priority, WorkItemOptions options,
                                  IAsyncAction **operation)
{
    struct sys_workitem *item;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!handler) return E_INVALIDARG;
    if (!(item = calloc(1, sizeof(*item)))) return E_OUTOFMEMORY;
    if (FAILED(hr = async_create(ASYNC_ACTION, &item->async)))
    {
        free(item);
        return hr;
    }
    item->handler = handler;
    IWorkItemHandler_AddRef(handler);
    item->priority = priority;
    item->options = options;

    /* one reference for the caller, one for the pool thread */
    async_addref(item->async);
    *operation = async_action_iface(item->async);

    if (!TrySubmitThreadpoolCallback(sys_workitem_callback, item, NULL))
    {
        hr = sys_hr_from_last_error();
        ERR("TrySubmitThreadpoolCallback failed, hr %#lx\n", (unsigned long)hr);
        async_complete(item->async, hr, FALSE);
        IWorkItemHandler_Release(item->handler);
        async_release(item->async);
        free(item);
        /* the caller still gets the (failed) action */
    }
    TRACE("handler %p, priority %d, options %#x -> action %p\n", handler, priority, options, *operation);
    return S_OK;
}

/* --- ThreadPool factory: IActivationFactory + IThreadPoolStatics --- */
struct sys_threadpool_factory
{
    IActivationFactory IActivationFactory_iface;
    IThreadPoolStatics IThreadPoolStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_threadpool_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_threadpool_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_threadpool_factory, IThreadPoolStatics),
};

SYS_DEFINE_FACTORY(sys_threadpool, struct sys_threadpool_factory, sys_threadpool_factory_ifaces,
                   L"Windows.System.Threading.ThreadPool", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_threadpool_statics, IThreadPoolStatics, struct sys_threadpool_factory)

static HRESULT STDMETHODCALLTYPE sys_threadpool_statics_RunAsync(IThreadPoolStatics *iface, IWorkItemHandler *handler,
                                                                 IAsyncAction **operation)
{
    return sys_threadpool_run(handler, WorkItemPriority_Normal, WorkItemOptions_None, operation);
}
static HRESULT STDMETHODCALLTYPE sys_threadpool_statics_RunWithPriorityAsync(IThreadPoolStatics *iface, IWorkItemHandler *handler,
                                                                             WorkItemPriority priority, IAsyncAction **operation)
{
    return sys_threadpool_run(handler, priority, WorkItemOptions_None, operation);
}
static HRESULT STDMETHODCALLTYPE sys_threadpool_statics_RunWithPriorityAndOptionsAsync(IThreadPoolStatics *iface,
                                                                                       IWorkItemHandler *handler, WorkItemPriority priority,
                                                                                       WorkItemOptions options, IAsyncAction **operation)
{
    return sys_threadpool_run(handler, priority, options, operation);
}

static const IThreadPoolStaticsVtbl sys_threadpool_statics_vtbl =
{
    sys_threadpool_statics_QueryInterface,
    sys_threadpool_statics_AddRef,
    sys_threadpool_statics_Release,
    sys_threadpool_statics_GetIids,
    sys_threadpool_statics_GetRuntimeClassName,
    sys_threadpool_statics_GetTrustLevel,
    sys_threadpool_statics_RunAsync,
    sys_threadpool_statics_RunWithPriorityAsync,
    sys_threadpool_statics_RunWithPriorityAndOptionsAsync,
};

static struct sys_threadpool_factory sys_threadpool_factory_object =
{
    { &sys_threadpool_factory_vtbl },
    { &sys_threadpool_statics_vtbl },
    1,
};
IActivationFactory *sys_threadpool_factory = &sys_threadpool_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * ThreadPoolTimer
 * ------------------------------------------------------------------------ */
struct sys_timer
{
    IThreadPoolTimer IThreadPoolTimer_iface;
    LONG ref;
    PTP_TIMER timer;
    ITimerElapsedHandler *handler;
    ITimerDestroyedHandler *destroyed;
    TimeSpan period;
    TimeSpan delay;
    BOOL periodic;
    LONG finished;        /* Cancel() called or one-shot timer fired */
    DWORD callback_tid;   /* thread currently inside the callback, 0 otherwise */
};

static const struct iface_entry sys_timer_ifaces[] =
{
    IFACE_ENTRY(struct sys_timer, IThreadPoolTimer),
};

static void sys_timer_destroy(struct sys_timer *timer)
{
    TRACE("timer %p\n", timer);
    if (timer->timer) CloseThreadpoolTimer(timer->timer);
    if (timer->handler) ITimerElapsedHandler_Release(timer->handler);
    if (timer->destroyed) ITimerDestroyedHandler_Release(timer->destroyed);
    free(timer);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_timer, IThreadPoolTimer, struct sys_timer, sys_timer_ifaces,
                            L"Windows.System.Threading.ThreadPoolTimer", sys_timer_destroy)

/* Stops the Win32 timer, fires the destroyed handler once and drops the
 * reference held on behalf of the Win32 timer. */
static void sys_timer_finish(struct sys_timer *timer)
{
    if (InterlockedExchange(&timer->finished, 1)) return;
    SetThreadpoolTimer(timer->timer, NULL, 0, 0);
    if (timer->callback_tid != GetCurrentThreadId()) WaitForThreadpoolTimerCallbacks(timer->timer, TRUE);
    if (timer->destroyed)
    {
        TRACE("timer %p: invoking destroyed handler %p\n", timer, timer->destroyed);
        ITimerDestroyedHandler_Invoke(timer->destroyed, &timer->IThreadPoolTimer_iface);
    }
    IThreadPoolTimer_Release(&timer->IThreadPoolTimer_iface);
}

static VOID CALLBACK sys_timer_callback(PTP_CALLBACK_INSTANCE instance, void *context, PTP_TIMER tp_timer)
{
    struct sys_timer *timer = context;
    HRESULT hr;

    (void)instance;
    (void)tp_timer;
    if (timer->finished) return;
    IThreadPoolTimer_AddRef(&timer->IThreadPoolTimer_iface);
    timer->callback_tid = GetCurrentThreadId();
    TRACE("timer %p elapsed, handler %p\n", timer, timer->handler);
    hr = ITimerElapsedHandler_Invoke(timer->handler, &timer->IThreadPoolTimer_iface);
    if (FAILED(hr)) WARN("timer %p handler returned %#lx\n", timer, (unsigned long)hr);
    if (!timer->periodic) sys_timer_finish(timer);
    timer->callback_tid = 0;
    IThreadPoolTimer_Release(&timer->IThreadPoolTimer_iface);
}

static HRESULT STDMETHODCALLTYPE sys_timer_get_Period(IThreadPoolTimer *iface, TimeSpan *value)
{
    struct sys_timer *timer = impl_from_IThreadPoolTimer(iface);
    if (!value) return E_POINTER;
    *value = timer->period;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_timer_get_Delay(IThreadPoolTimer *iface, TimeSpan *value)
{
    struct sys_timer *timer = impl_from_IThreadPoolTimer(iface);
    if (!value) return E_POINTER;
    *value = timer->delay;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_timer_Cancel(IThreadPoolTimer *iface)
{
    struct sys_timer *timer = impl_from_IThreadPoolTimer(iface);
    TRACE("timer %p\n", timer);
    sys_timer_finish(timer);
    return S_OK;
}

static const IThreadPoolTimerVtbl sys_timer_vtbl =
{
    sys_timer_QueryInterface,
    sys_timer_AddRef,
    sys_timer_Release,
    sys_timer_GetIids,
    sys_timer_GetRuntimeClassName,
    sys_timer_GetTrustLevel,
    sys_timer_get_Period,
    sys_timer_get_Delay,
    sys_timer_Cancel,
};

static HRESULT sys_timer_create(ITimerElapsedHandler *handler, TimeSpan interval, BOOL periodic,
                                ITimerDestroyedHandler *destroyed, IThreadPoolTimer **out)
{
    struct sys_timer *timer;
    FILETIME due;
    LONGLONG relative;
    DWORD period_ms = 0;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!handler) return E_INVALIDARG;
    if (interval.Duration < 0) return E_INVALIDARG;
    if (!(timer = calloc(1, sizeof(*timer)))) return E_OUTOFMEMORY;
    timer->IThreadPoolTimer_iface.lpVtbl = &sys_timer_vtbl;
    timer->ref = 2; /* caller + Win32 timer (released by sys_timer_finish) */
    timer->handler = handler;
    ITimerElapsedHandler_AddRef(handler);
    if ((timer->destroyed = destroyed)) ITimerDestroyedHandler_AddRef(destroyed);
    timer->periodic = periodic;
    if (periodic) timer->period = interval;
    else timer->delay = interval;

    if (!(timer->timer = CreateThreadpoolTimer(sys_timer_callback, timer, NULL)))
    {
        HRESULT hr = sys_hr_from_last_error();
        ERR("CreateThreadpoolTimer failed, hr %#lx\n", (unsigned long)hr);
        timer->ref = 1;
        IThreadPoolTimer_Release(&timer->IThreadPoolTimer_iface);
        return hr;
    }
    relative = -interval.Duration; /* negative FILETIME = relative, 100 ns units */
    if (!relative) relative = -1;
    due.dwLowDateTime = (DWORD)(relative & 0xffffffff);
    due.dwHighDateTime = (DWORD)(relative >> 32);
    if (periodic)
    {
        period_ms = (DWORD)(interval.Duration / 10000);
        if (!period_ms) period_ms = 1;
    }
    SetThreadpoolTimer(timer->timer, &due, period_ms, 0);
    TRACE("handler %p, interval %lld (100ns), periodic %d, destroyed %p -> timer %p\n", handler,
          (long long)interval.Duration, periodic, destroyed, timer);
    *out = &timer->IThreadPoolTimer_iface;
    return S_OK;
}

/* --- ThreadPoolTimer factory: IActivationFactory + IThreadPoolTimerStatics --- */
struct sys_timer_factory
{
    IActivationFactory IActivationFactory_iface;
    IThreadPoolTimerStatics IThreadPoolTimerStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_timer_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_timer_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_timer_factory, IThreadPoolTimerStatics),
};

SYS_DEFINE_FACTORY(sys_timer, struct sys_timer_factory, sys_timer_factory_ifaces,
                   L"Windows.System.Threading.ThreadPoolTimer", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_timer_statics, IThreadPoolTimerStatics, struct sys_timer_factory)

static HRESULT STDMETHODCALLTYPE sys_timer_statics_CreatePeriodicTimer(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler,
                                                                       TimeSpan period, IThreadPoolTimer **result)
{
    return sys_timer_create(handler, period, TRUE, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_timer_statics_CreateTimer(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler,
                                                               TimeSpan delay, IThreadPoolTimer **result)
{
    return sys_timer_create(handler, delay, FALSE, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_timer_statics_CreatePeriodicTimerWithCompletion(IThreadPoolTimerStatics *iface,
                                                                                     ITimerElapsedHandler *handler, TimeSpan period,
                                                                                     ITimerDestroyedHandler *destroyed,
                                                                                     IThreadPoolTimer **result)
{
    return sys_timer_create(handler, period, TRUE, destroyed, result);
}
static HRESULT STDMETHODCALLTYPE sys_timer_statics_CreateTimerWithCompletion(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler,
                                                                             TimeSpan delay, ITimerDestroyedHandler *destroyed,
                                                                             IThreadPoolTimer **result)
{
    return sys_timer_create(handler, delay, FALSE, destroyed, result);
}

static const IThreadPoolTimerStaticsVtbl sys_timer_statics_vtbl =
{
    sys_timer_statics_QueryInterface,
    sys_timer_statics_AddRef,
    sys_timer_statics_Release,
    sys_timer_statics_GetIids,
    sys_timer_statics_GetRuntimeClassName,
    sys_timer_statics_GetTrustLevel,
    sys_timer_statics_CreatePeriodicTimer,
    sys_timer_statics_CreateTimer,
    sys_timer_statics_CreatePeriodicTimerWithCompletion,
    sys_timer_statics_CreateTimerWithCompletion,
};

static struct sys_timer_factory sys_timer_factory_object =
{
    { &sys_timer_factory_vtbl },
    { &sys_timer_statics_vtbl },
    1,
};
IActivationFactory *sys_threadpooltimer_factory = &sys_timer_factory_object.IActivationFactory_iface;
