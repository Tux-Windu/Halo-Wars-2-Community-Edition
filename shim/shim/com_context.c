/* uwpshim - COM context callbacks: IContextCallback::ContextCallback, which Wine leaves as a stub.
 *
 * C++/CX tasks (ppltasks) begun on a single-threaded apartment remember it (CoGetObjectContext)
 * and run their continuations back in it through IContextCallback::ContextCallback.  Wine's only
 * says E_NOTIMPL: the task then fails with that, and a failed task nobody waits on ends the
 * process (__debugbreak).  Halo Wars 2's voice chat (Microsoft.Xbox.GameChat) does exactly that
 * as soon as a Multiplayer party is made: both games stopped at gamechat+0x2793b.
 *
 * So the callback is made here instead, at once, on the calling thread - what a task begun
 * anywhere but a single-threaded apartment gets anyway.  Every thread's context object in Wine
 * shares one method table; that table's ContextCallback entry is the one changed, so all of them
 * are covered.  It's changed only when Wine's own answers E_NOTIMPL without calling back: a Wine
 * that implements it is left alone.
 */

#define COBJMACROS
#include "uwpshim_private.h"
#include <ctxtcall.h>

/* {0a299774-3e4e-fc42-1d9d-72cee105ca57}: what ppltasks asks for */
static const IID IID_ICallbackWithNoReentrancyToApplicationSTA_ =
    { 0x0a299774, 0x3e4e, 0xfc42, { 0x1d, 0x9d, 0x72, 0xce, 0xe1, 0x05, 0xca, 0x57 } };

static HRESULT STDMETHODCALLTYPE context_callback(IContextCallback *iface, PFNCONTEXTCALL callback,
                                                  ComCallData *param, REFIID riid, int method, IUnknown *unk)
{
    if (!callback) return E_INVALIDARG;
    return callback(param);
}

static HRESULT CALLBACK context_probe(ComCallData *param)
{
    *(BOOL *)param->pUserDefined = TRUE;
    return S_OK;
}

static DWORD WINAPI context_fix_proc(void *arg)
{
    HRESULT com = CoInitializeEx(NULL, COINIT_MULTITHREADED), hr;
    IContextCallback *context;
    ComCallData data = { 0 };
    BOOL called = FALSE;

    if (FAILED(hr = CoGetObjectContext(&IID_IContextCallback, (void **)&context)))
    {
        uwpshim_log("com", "no context object to look at (%#lx)\n", (unsigned long)hr);
        goto done;
    }
    data.pUserDefined = &called;
    hr = context->lpVtbl->ContextCallback(context, context_probe, &data,
                                          &IID_ICallbackWithNoReentrancyToApplicationSTA_, 5, NULL);
    if (hr == E_NOTIMPL && !called)
    {
        void **entry = (void **)&context->lpVtbl->ContextCallback;
        DWORD old;

        if (VirtualProtect(entry, sizeof(*entry), PAGE_READWRITE, &old)
            || VirtualProtect(entry, sizeof(*entry), PAGE_EXECUTE_READWRITE, &old))
        {
            *entry = (void *)context_callback;
            VirtualProtect(entry, sizeof(*entry), old, &old);
            uwpshim_log("com", "Wine's ContextCallback is a stub: tasks now call back on the thread they finish on\n");
        }
        else uwpshim_log("com", "Wine's ContextCallback is a stub and couldn't be replaced (%lu)\n", GetLastError());
    }
    IContextCallback_Release(context);
done:
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

/* From DllMain: the look happens on a thread of its own (COM can't be started under the loader
 * lock), long before the game makes its first party */
void uwpshim_context_fix_start(void)
{
    HANDLE thread = CreateThread(NULL, 0, context_fix_proc, NULL, 0, NULL);
    if (thread) CloseHandle(thread);
}
