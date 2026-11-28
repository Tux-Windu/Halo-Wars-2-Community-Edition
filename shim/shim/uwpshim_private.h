/* uwpshim - UWP application-model layer for Wine (out-of-tree WinRT DLL).
 *
 * Common private header: includes, logging, object boilerplate and the
 * cross-module interfaces of the objects implemented in the other files.
 */
#ifndef UWPSHIM_PRIVATE_H
#define UWPSHIM_PRIVATE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#define CONST_VTABLE
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
/* All WIDL_using_* macros must be defined before the first WinRT header is
 * included: the headers include each other transitively and the short-name
 * sections live behind the include guards. */
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_Devices_Input
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_ViewManagement
#define WIDL_using_Windows_UI_WindowManagement
#define WIDL_using_Windows_Graphics_Display
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core

#include <windows.h>
#include <winstring.h>
#include <inspectable.h>
#include <activation.h>
#include <asyncinfo.h>
#include <eventtoken.h>
#include <windows.foundation.h>
#include <windows.system.h>
#include <windows.ui.h>
#include <windows.devices.input.h>
#include <windows.ui.input.h>
#include <windows.ui.core.h>
#include <windows.ui.viewmanagement.h>
#include <windows.graphics.display.h>
#include <windows.applicationmodel.activation.h>
#include <windows.applicationmodel.core.h>
#include <uwpshim_extra.h>

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

/* WinRT HRESULTs missing from mingw-w64's winerror.h */
#ifndef E_BOUNDS
#define E_BOUNDS ((HRESULT)0x8000000BL)
#endif
#ifndef E_ILLEGAL_STATE_CHANGE
#define E_ILLEGAL_STATE_CHANGE ((HRESULT)0x8000000DL)
#endif
#ifndef E_ILLEGAL_METHOD_CALL
#define E_ILLEGAL_METHOD_CALL ((HRESULT)0x8000000EL)
#endif
#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018L)
#endif

/* ------------------------------------------------------------------------
 * Interfaces that Wine's IDLs only forward-declare (IIDs and vtable order
 * from windows-rs crates/libs/windows/src/Windows/UI/Core/mod.rs).
 * ------------------------------------------------------------------------ */

/* Windows.UI.Core.ICoreDispatcher2 */
DEFINE_GUID(IID_ICoreDispatcher2, 0x6f5e63c7, 0xe3aa, 0x4eae, 0xb0,0xe0, 0xdc,0xf3,0x21,0xca,0x4b,0x2f);
#define ICoreDispatcher2 __x_ABI_CWindows_CUI_CCore_CICoreDispatcher2
typedef struct ICoreDispatcher2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreDispatcher2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreDispatcher2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreDispatcher2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ICoreDispatcher2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ICoreDispatcher2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ICoreDispatcher2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *TryRunAsync)(ICoreDispatcher2 *This, CoreDispatcherPriority priority,
                                             IDispatchedHandler *callback, IAsyncOperation_boolean **result);
    HRESULT (STDMETHODCALLTYPE *TryRunIdleAsync)(ICoreDispatcher2 *This, IIdleDispatchedHandler *callback,
                                                 IAsyncOperation_boolean **result);
    END_INTERFACE
} ICoreDispatcher2Vtbl;
interface __x_ABI_CWindows_CUI_CCore_CICoreDispatcher2
{
    CONST_VTBL ICoreDispatcher2Vtbl *lpVtbl;
};
#define ICoreDispatcher2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ICoreDispatcher2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ICoreDispatcher2_Release(This) (This)->lpVtbl->Release(This)
#define ICoreDispatcher2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ICoreDispatcher2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ICoreDispatcher2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ICoreDispatcher2_TryRunAsync(This,priority,callback,result) (This)->lpVtbl->TryRunAsync(This,priority,callback,result)
#define ICoreDispatcher2_TryRunIdleAsync(This,callback,result) (This)->lpVtbl->TryRunIdleAsync(This,callback,result)

/* Windows.UI.Core.ICoreDispatcherWithTaskPriority */
DEFINE_GUID(IID_ICoreDispatcherWithTaskPriority, 0xbafaecad, 0x484d, 0x41be, 0xba,0x80, 0x1d,0x58,0xc6,0x52,0x63,0xea);
#define ICoreDispatcherWithTaskPriority __x_ABI_CWindows_CUI_CCore_CICoreDispatcherWithTaskPriority
typedef struct ICoreDispatcherWithTaskPriorityVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreDispatcherWithTaskPriority *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreDispatcherWithTaskPriority *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreDispatcherWithTaskPriority *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ICoreDispatcherWithTaskPriority *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ICoreDispatcherWithTaskPriority *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ICoreDispatcherWithTaskPriority *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_CurrentPriority)(ICoreDispatcherWithTaskPriority *This, CoreDispatcherPriority *value);
    HRESULT (STDMETHODCALLTYPE *put_CurrentPriority)(ICoreDispatcherWithTaskPriority *This, CoreDispatcherPriority value);
    HRESULT (STDMETHODCALLTYPE *ShouldYield)(ICoreDispatcherWithTaskPriority *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *ShouldYieldToPriority)(ICoreDispatcherWithTaskPriority *This, CoreDispatcherPriority priority, boolean *value);
    HRESULT (STDMETHODCALLTYPE *StopProcessEvents)(ICoreDispatcherWithTaskPriority *This);
    END_INTERFACE
} ICoreDispatcherWithTaskPriorityVtbl;
interface __x_ABI_CWindows_CUI_CCore_CICoreDispatcherWithTaskPriority
{
    CONST_VTBL ICoreDispatcherWithTaskPriorityVtbl *lpVtbl;
};
#define ICoreDispatcherWithTaskPriority_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ICoreDispatcherWithTaskPriority_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ICoreDispatcherWithTaskPriority_Release(This) (This)->lpVtbl->Release(This)
#define ICoreDispatcherWithTaskPriority_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ICoreDispatcherWithTaskPriority_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ICoreDispatcherWithTaskPriority_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ICoreDispatcherWithTaskPriority_get_CurrentPriority(This,value) (This)->lpVtbl->get_CurrentPriority(This,value)
#define ICoreDispatcherWithTaskPriority_put_CurrentPriority(This,value) (This)->lpVtbl->put_CurrentPriority(This,value)
#define ICoreDispatcherWithTaskPriority_ShouldYield(This,value) (This)->lpVtbl->ShouldYield(This,value)
#define ICoreDispatcherWithTaskPriority_ShouldYieldToPriority(This,priority,value) (This)->lpVtbl->ShouldYieldToPriority(This,priority,value)
#define ICoreDispatcherWithTaskPriority_StopProcessEvents(This) (This)->lpVtbl->StopProcessEvents(This)

/* ------------------------------------------------------------------------
 * Logging.  "uwpshim:fixme:" lines are always printed (once per call site),
 * "uwpshim:trace:" lines only when UWPSHIM_DEBUG is set in the environment.
 * ------------------------------------------------------------------------ */
extern BOOL uwpshim_debug;
void uwpshim_log(const char *level, const char *fmt, ...);
const char *debugstr_guid(const GUID *guid);
const char *debugstr_hstring(HSTRING str);

#define TRACE(fmt, ...) do { if (uwpshim_debug) uwpshim_log("trace", "%s: " fmt, __func__, ##__VA_ARGS__); } while (0)
#define WARN(fmt, ...) uwpshim_log("warn", "%s: " fmt, __func__, ##__VA_ARGS__)
#define ERR(fmt, ...) uwpshim_log("err", "%s: " fmt, __func__, ##__VA_ARGS__)
#define FIXME(fmt, ...) do { static LONG once__; if (!InterlockedExchange(&once__, 1)) uwpshim_log("fixme", "%s: " fmt, __func__, ##__VA_ARGS__); } while (0)

/* ------------------------------------------------------------------------
 * HSTRING helpers
 * ------------------------------------------------------------------------ */
static inline HRESULT hstring_from_wide(const WCHAR *str, HSTRING *out)
{
    return WindowsCreateString(str, str ? (UINT32)wcslen(str) : 0, out);
}
static inline const WCHAR *hstring_wide(HSTRING str)
{
    const WCHAR *buf = WindowsGetStringRawBuffer(str, NULL);
    return buf ? buf : L"";
}

/* ------------------------------------------------------------------------
 * Object boilerplate.
 *
 * Every object is one struct holding one "<Iface>_iface" member per exposed
 * interface and a LONG ref.  A table of {IID, offset} describes the exposed
 * interfaces; the first entry is the primary interface which also answers
 * for IUnknown, IInspectable and IAgileObject.
 * ------------------------------------------------------------------------ */
struct iface_entry
{
    const IID *iid;
    size_t offset;
};
#define IFACE_ENTRY(impl_type, iface_type) { &IID_##iface_type, offsetof(impl_type, iface_type##_iface) }

HRESULT uwpshim_qi(void *impl, const struct iface_entry *table, size_t count, REFIID iid, void **out, const char *what);
HRESULT uwpshim_get_iids(const struct iface_entry *table, size_t count, ULONG *iid_count, IID **iids);

/* Primary interface: real QueryInterface / refcount.  destroy_fn(impl) is
 * called when the last reference goes away. */
#define DEFINE_PRIMARY_IINSPECTABLE(pfx, iface_type, impl_type, table, classname, destroy_fn)             \
    static inline impl_type *impl_from_##iface_type(iface_type *iface)                                   \
    {                                                                                                    \
        return CONTAINING_RECORD(iface, impl_type, iface_type##_iface);                                  \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)     \
    {                                                                                                    \
        impl_type *impl = impl_from_##iface_type(iface);                                                 \
        return uwpshim_qi(impl, table, ARRAY_SIZE(table), iid, out, #impl_type);                         \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                       \
    {                                                                                                    \
        impl_type *impl = impl_from_##iface_type(iface);                                                 \
        return InterlockedIncrement(&impl->ref);                                                         \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                      \
    {                                                                                                    \
        impl_type *impl = impl_from_##iface_type(iface);                                                 \
        ULONG ref = InterlockedDecrement(&impl->ref);                                                    \
        if (!ref) destroy_fn(impl);                                                                      \
        return ref;                                                                                      \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)      \
    {                                                                                                    \
        (void)iface;                                                                                     \
        return uwpshim_get_iids(table, ARRAY_SIZE(table), iid_count, iids);                              \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)   \
    {                                                                                                    \
        (void)iface;                                                                                     \
        if (!class_name) return E_POINTER;                                                               \
        return hstring_from_wide(classname, class_name);                                                 \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)     \
    {                                                                                                    \
        (void)iface;                                                                                     \
        if (!trust_level) return E_POINTER;                                                              \
        *trust_level = BaseTrust;                                                                        \
        return S_OK;                                                                                     \
    }

/* Secondary interfaces: forward IUnknown/IInspectable to the primary one
 * (same pattern as Wine's dlls/windows.*). */
#define DEFINE_IINSPECTABLE_(pfx, iface_type, impl_type, impl_from, iface_mem, expr)                      \
    static inline impl_type *impl_from(iface_type *iface)                                                \
    {                                                                                                    \
        return CONTAINING_RECORD(iface, impl_type, iface_mem);                                           \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)     \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_QueryInterface((IInspectable *)(expr), iid, out);                            \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                       \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_AddRef((IInspectable *)(expr));                                              \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                      \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_Release((IInspectable *)(expr));                                             \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)      \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_GetIids((IInspectable *)(expr), iid_count, iids);                            \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)   \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_GetRuntimeClassName((IInspectable *)(expr), class_name);                     \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)     \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return IInspectable_GetTrustLevel((IInspectable *)(expr), trust_level);                          \
    }
#define DEFINE_IINSPECTABLE(pfx, iface_type, impl_type, base_iface) \
    DEFINE_IINSPECTABLE_(pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface)

/* Statics / singletons live in static storage and are never freed. */
#define STATIC_OBJECT_DESTROY(impl) (void)(impl)

/* ------------------------------------------------------------------------
 * Event handler registration tables.
 * ------------------------------------------------------------------------ */
struct event_entry
{
    EventRegistrationToken token;
    IUnknown *handler;
};
struct event_list
{
    struct event_entry *entries;
    unsigned int count;
    unsigned int capacity;
};

extern CRITICAL_SECTION uwpshim_cs;

HRESULT event_list_add(struct event_list *list, IUnknown *handler, EventRegistrationToken *token);
HRESULT event_list_remove(struct event_list *list, EventRegistrationToken token);
void event_list_clear(struct event_list *list);
/* Returns AddRef'd copies of the handlers (release with event_list_release_snapshot). */
unsigned int event_list_snapshot(struct event_list *list, IUnknown ***handlers);
void event_list_release_snapshot(IUnknown **handlers, unsigned int count);

/* Invoke every handler of a list: handler_type is the delegate's C type,
 * sender/args are passed verbatim to <handler_type>_Invoke. */
#define RAISE_EVENT(list, handler_type, sender, args)                                   \
    do                                                                                  \
    {                                                                                   \
        IUnknown **handlers__;                                                          \
        unsigned int i__, count__ = event_list_snapshot((list), &handlers__);           \
        for (i__ = 0; i__ < count__; i__++)                                             \
            handler_type##_Invoke((handler_type *)handlers__[i__], (sender), (args));   \
        event_list_release_snapshot(handlers__, count__);                               \
    } while (0)

/* Event add/remove boilerplate for "stored only" events. */
#define DEFINE_EVENT_ADD_REMOVE(pfx, iface_type, impl_type, name, handler_type, list_member)             \
    static HRESULT STDMETHODCALLTYPE pfx##_add_##name(iface_type *iface, handler_type *handler,          \
                                                      EventRegistrationToken *token)                     \
    {                                                                                                    \
        impl_type *impl = impl_from_##iface_type(iface);                                                 \
        TRACE("iface %p, handler %p, token %p\n", iface, handler, token);                                \
        return event_list_add(&impl->list_member, (IUnknown *)handler, token);                           \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_remove_##name(iface_type *iface, EventRegistrationToken token) \
    {                                                                                                    \
        impl_type *impl = impl_from_##iface_type(iface);                                                 \
        TRACE("iface %p, token %lld\n", iface, (long long)token.value);                                   \
        return event_list_remove(&impl->list_member, token);                                             \
    }

/* ------------------------------------------------------------------------
 * main.c
 * ------------------------------------------------------------------------ */
extern HINSTANCE uwpshim_instance;
extern DWORD uwpshim_tls_window; /* TLS slot holding the thread's struct corewindow * */

/* Activation factories (static singletons). */
extern IActivationFactory *coreapp_factory;
extern IActivationFactory *corewindow_factory;
extern IActivationFactory *corecursor_factory;
extern IActivationFactory *display_factory;
extern IActivationFactory *appview_factory;

/* ------------------------------------------------------------------------
 * cursor.c
 * ------------------------------------------------------------------------ */
HRESULT corecursor_create(CoreCursorType type, UINT32 id, ICoreCursor **out);
HCURSOR corecursor_get_hcursor(ICoreCursor *cursor);

/* ------------------------------------------------------------------------
 * async.c - IAsyncAction / IAsyncOperation<boolean> (+ IAsyncInfo)
 * ------------------------------------------------------------------------ */
enum async_kind
{
    ASYNC_ACTION,
    ASYNC_OPERATION_BOOL,
};
struct async_object;
HRESULT async_create(enum async_kind kind, struct async_object **out);
IAsyncAction *async_action_iface(struct async_object *async);
IAsyncOperation_boolean *async_operation_iface(struct async_object *async);
IInspectable *async_inspectable(struct async_object *async);
/* Completes the operation (status Completed, or Error when FAILED(error))
 * and invokes the Completed handler, if any, on the calling thread. */
void async_complete(struct async_object *async, HRESULT error, boolean result);
void async_addref(struct async_object *async);
void async_release(struct async_object *async);

/* ------------------------------------------------------------------------
 * dispatcher.c - Windows.UI.Core.CoreDispatcher
 * ------------------------------------------------------------------------ */
#define WM_UWPSHIM_DISPATCH (WM_USER + 1)

struct dispatcher;
HRESULT dispatcher_create(DWORD thread_id, struct dispatcher **out);
ICoreDispatcher *dispatcher_iface(struct dispatcher *dispatcher);
void dispatcher_set_hwnd(struct dispatcher *dispatcher, HWND hwnd);
void dispatcher_drain(struct dispatcher *dispatcher);   /* run queued RunAsync handlers (UI thread) */
void dispatcher_request_quit(struct dispatcher *dispatcher);
BOOL dispatcher_quit_requested(struct dispatcher *dispatcher);
void dispatcher_release(struct dispatcher *dispatcher);
/* Raises CoreDispatcher.AcceleratorKeyActivated; returns TRUE if a handler set Handled. */
BOOL dispatcher_raise_accelerator(struct dispatcher *dispatcher, CoreAcceleratorKeyEventType type, VirtualKey key,
                                  const CorePhysicalKeyStatus *status);

/* ------------------------------------------------------------------------
 * eventargs.c - CoreWindow event args, PointerPoint, PointerDevice
 * ------------------------------------------------------------------------ */
enum winargs_kind
{
    WINARGS_GENERIC,      /* CoreWindowEventArgs */
    WINARGS_KEY,          /* KeyEventArgs */
    WINARGS_CHAR,         /* CharacterReceivedEventArgs */
    WINARGS_POINTER,      /* PointerEventArgs */
    WINARGS_SIZE,         /* WindowSizeChangedEventArgs */
    WINARGS_VISIBILITY,   /* VisibilityChangedEventArgs */
    WINARGS_ACTIVATED,    /* WindowActivatedEventArgs */
    WINARGS_ACCEL,        /* AcceleratorKeyEventArgs (CoreDispatcher.AcceleratorKeyActivated) */
};

struct winargs
{
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    IKeyEventArgs IKeyEventArgs_iface;
    IKeyEventArgs2 IKeyEventArgs2_iface;
    ICharacterReceivedEventArgs ICharacterReceivedEventArgs_iface;
    IPointerEventArgs IPointerEventArgs_iface;
    IWindowSizeChangedEventArgs IWindowSizeChangedEventArgs_iface;
    IVisibilityChangedEventArgs IVisibilityChangedEventArgs_iface;
    IWindowActivatedEventArgs IWindowActivatedEventArgs_iface;
    IAcceleratorKeyEventArgs IAcceleratorKeyEventArgs_iface;
    LONG ref;
    enum winargs_kind kind;
    boolean handled;
    /* key / char */
    VirtualKey key;
    UINT32 key_code;
    CorePhysicalKeyStatus key_status;
    CoreAcceleratorKeyEventType accel_type;
    /* pointer */
    IPointerPoint *point;
    VirtualKeyModifiers modifiers;
    /* size */
    Size size;
    /* visibility */
    boolean visible;
    /* activation */
    CoreWindowActivationState activation_state;
};

struct winargs *winargs_create(enum winargs_kind kind);
void winargs_release(struct winargs *args);

struct pointer_info
{
    Point position;          /* client coordinates, DIPs */
    UINT32 pointer_id;
    UINT32 frame_id;
    UINT64 timestamp;        /* microseconds */
    boolean left, right, middle, xbutton1, xbutton2;
    INT32 wheel_delta;
    boolean horizontal_wheel;
    PointerUpdateKind update_kind;
    boolean in_contact;
};
HRESULT pointerpoint_create(const struct pointer_info *info, IPointerPoint **out);
IPointerDevice *pointerdevice_get(void); /* AddRef'd mouse PointerDevice singleton */

/* ------------------------------------------------------------------------
 * corewindow.c - Windows.UI.Core.CoreWindow
 * ------------------------------------------------------------------------ */
struct corewindow;
HRESULT corewindow_create(struct corewindow **out);          /* creates the Win32 window on the calling thread */
ICoreWindow *corewindow_iface(struct corewindow *window);
struct dispatcher *corewindow_dispatcher(struct corewindow *window);
HWND corewindow_hwnd(struct corewindow *window);
struct corewindow *corewindow_for_current_thread(void);      /* not AddRef'd, may be NULL */
struct corewindow *corewindow_main(void);                    /* first window created, not AddRef'd, may be NULL */
HRESULT uwpshim_activate_protocol(const WCHAR *uri);         /* coreapp.c: Activated with this address, on the UI thread */
BOOL corewindow_is_activated(struct corewindow *window);
HRESULT corewindow_activate(struct corewindow *window);
void corewindow_get_bounds(struct corewindow *window, Rect *bounds);
BOOL corewindow_is_fullscreen(struct corewindow *window);
BOOL corewindow_set_fullscreen(struct corewindow *window, BOOL fullscreen);
BOOL corewindow_resize_client(struct corewindow *window, int width, int height);
void corewindow_set_min_size(struct corewindow *window, int width, int height);
void corewindow_set_title(struct corewindow *window, const WCHAR *title);
void corewindow_destroy_window(struct corewindow *window);
void corewindow_addref(struct corewindow *window);
void corewindow_release(struct corewindow *window);

/* ------------------------------------------------------------------------
 * coreapp.c - CoreApplication / CoreApplicationView / LaunchActivatedEventArgs / PropertySet
 * ------------------------------------------------------------------------ */
HRESULT propertyset_create(IPropertySet **out);

/* ------------------------------------------------------------------------
 * appview.c - ApplicationView statics state consulted when the window is created
 * ------------------------------------------------------------------------ */
extern ApplicationViewWindowingMode appview_preferred_launch_mode;
extern Size appview_preferred_launch_size;
const WCHAR *appview_get_title(void); /* NULL when the app never set a title */

#endif /* UWPSHIM_PRIVATE_H */
