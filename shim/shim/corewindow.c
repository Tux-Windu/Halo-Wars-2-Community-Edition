/* uwpshim - Windows.UI.Core.CoreWindow
 *
 * The CoreWindow is a real top-level Win32 window owned by the thread that
 * called CoreApplication.Run.  The window procedure translates Win32 messages
 * into CoreWindow events; the window is stored in thread-local storage so
 * CoreWindow.GetForCurrentThread returns the same object every time. */

#include "uwpshim_private.h"

struct corewindow
{
    ICoreWindow ICoreWindow_iface;
    ICoreWindow2 ICoreWindow2_iface;
    ICoreWindow3 ICoreWindow3_iface;
    ICoreWindow4 ICoreWindow4_iface;
    ICoreWindow5 ICoreWindow5_iface;
    ICoreWindowInterop ICoreWindowInterop_iface;
    LONG ref;

    HWND hwnd;
    DWORD thread_id;
    struct dispatcher *dispatcher;
    ICoreCursor *cursor;
    boolean input_enabled;
    CoreWindowFlowDirection flow_direction;
    boolean message_handled;
    CoreWindowActivationMode activation_mode;

    BOOL activated;            /* Activate() was called at least once */
    BOOL size_event_seen;      /* WM_SIZE raised SizeChanged since the flag was cleared */
    BOOL minimized;
    BOOL mouse_inside;
    BOOL implicit_capture;     /* capture taken while a button is held */
    BOOL explicit_capture;     /* SetPointerCapture() */
    UINT32 frame_id;

    BOOL exact_size;           /* UWPSHIM_WINDOW_SIZE: do not clamp to the screen */
    BOOL fullscreen;
    DWORD saved_style, saved_exstyle;
    RECT saved_rect;
    int min_width, min_height;

    struct event_list ev_activated;
    struct event_list ev_automation_provider_requested;
    struct event_list ev_character_received;
    struct event_list ev_closed;
    struct event_list ev_input_enabled;
    struct event_list ev_key_down;
    struct event_list ev_key_up;
    struct event_list ev_pointer_capture_lost;
    struct event_list ev_pointer_entered;
    struct event_list ev_pointer_exited;
    struct event_list ev_pointer_moved;
    struct event_list ev_pointer_pressed;
    struct event_list ev_pointer_released;
    struct event_list ev_touch_hit_testing;
    struct event_list ev_pointer_wheel_changed;
    struct event_list ev_size_changed;
    struct event_list ev_visibility_changed;
    struct event_list ev_closest_interactive_bounds_requested;
    struct event_list ev_resize_started;
    struct event_list ev_resize_completed;
};

static const WCHAR window_class_name[] = L"UWPShimCoreWindow";
static struct corewindow *main_window;

static const struct iface_entry corewindow_table[] =
{
    IFACE_ENTRY(struct corewindow, ICoreWindow),
    IFACE_ENTRY(struct corewindow, ICoreWindow2),
    IFACE_ENTRY(struct corewindow, ICoreWindow3),
    IFACE_ENTRY(struct corewindow, ICoreWindow4),
    IFACE_ENTRY(struct corewindow, ICoreWindow5),
    IFACE_ENTRY(struct corewindow, ICoreWindowInterop),
};

static void corewindow_destroy(struct corewindow *window)
{
    TRACE("window %p\n", window);
    if (window->hwnd && window->thread_id == GetCurrentThreadId()) DestroyWindow(window->hwnd);
    event_list_clear(&window->ev_activated);
    event_list_clear(&window->ev_automation_provider_requested);
    event_list_clear(&window->ev_character_received);
    event_list_clear(&window->ev_closed);
    event_list_clear(&window->ev_input_enabled);
    event_list_clear(&window->ev_key_down);
    event_list_clear(&window->ev_key_up);
    event_list_clear(&window->ev_pointer_capture_lost);
    event_list_clear(&window->ev_pointer_entered);
    event_list_clear(&window->ev_pointer_exited);
    event_list_clear(&window->ev_pointer_moved);
    event_list_clear(&window->ev_pointer_pressed);
    event_list_clear(&window->ev_pointer_released);
    event_list_clear(&window->ev_touch_hit_testing);
    event_list_clear(&window->ev_pointer_wheel_changed);
    event_list_clear(&window->ev_size_changed);
    event_list_clear(&window->ev_visibility_changed);
    event_list_clear(&window->ev_closest_interactive_bounds_requested);
    event_list_clear(&window->ev_resize_started);
    event_list_clear(&window->ev_resize_completed);
    if (window->cursor) ICoreCursor_Release(window->cursor);
    if (window->dispatcher) dispatcher_release(window->dispatcher);
    free(window);
}

DEFINE_PRIMARY_IINSPECTABLE(corewindow, ICoreWindow, struct corewindow, corewindow_table,
                            L"Windows.UI.Core.CoreWindow", corewindow_destroy)

/* ------------------------------------------------------------------------
 * Event raising helpers
 * ------------------------------------------------------------------------ */
static void get_client_size(struct corewindow *window, Size *size)
{
    RECT rect = {0};
    if (window->hwnd) GetClientRect(window->hwnd, &rect);
    size->Width = (FLOAT)(rect.right - rect.left);
    size->Height = (FLOAT)(rect.bottom - rect.top);
}

static void raise_size_changed(struct corewindow *window)
{
    struct winargs *args = winargs_create(WINARGS_SIZE);

    if (!args) return;
    get_client_size(window, &args->size);
    TRACE("window %p, size %gx%g\n", window, args->size.Width, args->size.Height);
    RAISE_EVENT(&window->ev_size_changed, ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs,
                &window->ICoreWindow_iface, &args->IWindowSizeChangedEventArgs_iface);
    winargs_release(args);
}

static void raise_visibility_changed(struct corewindow *window, BOOL visible)
{
    struct winargs *args = winargs_create(WINARGS_VISIBILITY);

    if (!args) return;
    args->visible = !!visible;
    TRACE("window %p, visible %d\n", window, visible);
    RAISE_EVENT(&window->ev_visibility_changed, ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs,
                &window->ICoreWindow_iface, &args->IVisibilityChangedEventArgs_iface);
    winargs_release(args);
}

static void raise_activated(struct corewindow *window, CoreWindowActivationState state)
{
    struct winargs *args = winargs_create(WINARGS_ACTIVATED);

    if (!args) return;
    args->activation_state = state;
    TRACE("window %p, state %d\n", window, state);
    RAISE_EVENT(&window->ev_activated, ITypedEventHandler_CoreWindow_WindowActivatedEventArgs,
                &window->ICoreWindow_iface, &args->IWindowActivatedEventArgs_iface);
    winargs_release(args);
}

static void raise_closed(struct corewindow *window)
{
    struct winargs *args = winargs_create(WINARGS_GENERIC);

    if (!args) return;
    TRACE("window %p\n", window);
    RAISE_EVENT(&window->ev_closed, ITypedEventHandler_CoreWindow_CoreWindowEventArgs,
                &window->ICoreWindow_iface, &args->ICoreWindowEventArgs_iface);
    winargs_release(args);
}

static void raise_inspectable_event(struct corewindow *window, struct event_list *list)
{
    RAISE_EVENT(list, ITypedEventHandler_CoreWindow_IInspectable, &window->ICoreWindow_iface, NULL);
}

static void key_status_from_lparam(CorePhysicalKeyStatus *status, LPARAM lparam)
{
    status->RepeatCount = (UINT32)(lparam & 0xffff);
    status->ScanCode = (UINT32)((lparam >> 16) & 0xff);
    status->IsExtendedKey = (lparam >> 24) & 1;
    status->IsMenuKeyDown = (lparam >> 29) & 1;
    status->WasKeyDown = (lparam >> 30) & 1;
    status->IsKeyReleased = (lparam >> 31) & 1;
}

static BOOL raise_key_event(struct corewindow *window, BOOL down, BOOL sys, WPARAM wparam, LPARAM lparam)
{
    struct winargs *args;
    CorePhysicalKeyStatus status;
    BOOL handled;

    key_status_from_lparam(&status, lparam);
    if (!down) status.IsKeyReleased = TRUE;
    /* AcceleratorKeyActivated fires on the dispatcher before the window's KeyDown/KeyUp; a handled
     * accelerator suppresses the window event (that is how games catch Alt+Enter). */
    if (dispatcher_raise_accelerator(window->dispatcher,
            down ? (sys ? CoreAcceleratorKeyEventType_SystemKeyDown : CoreAcceleratorKeyEventType_KeyDown)
                 : (sys ? CoreAcceleratorKeyEventType_SystemKeyUp : CoreAcceleratorKeyEventType_KeyUp),
            (VirtualKey)wparam, &status))
        return TRUE;

    if (!(args = winargs_create(WINARGS_KEY))) return FALSE;
    args->key = (VirtualKey)wparam;
    args->key_status = status;
    TRACE("window %p, %s, vk %#x, scancode %u, repeat %u\n", window, down ? "down" : "up", (unsigned int)wparam,
          args->key_status.ScanCode, args->key_status.RepeatCount);
    RAISE_EVENT(down ? &window->ev_key_down : &window->ev_key_up, ITypedEventHandler_CoreWindow_KeyEventArgs,
                &window->ICoreWindow_iface, &args->IKeyEventArgs_iface);
    handled = args->handled;
    winargs_release(args);
    return handled;
}

static BOOL raise_character_received(struct corewindow *window, BOOL sys, WPARAM wparam, LPARAM lparam)
{
    struct winargs *args;
    CorePhysicalKeyStatus status;
    BOOL handled;

    key_status_from_lparam(&status, lparam);
    if (dispatcher_raise_accelerator(window->dispatcher,
            sys ? CoreAcceleratorKeyEventType_SystemCharacter : CoreAcceleratorKeyEventType_Character,
            (VirtualKey)wparam, &status))
        return TRUE;

    if (!(args = winargs_create(WINARGS_CHAR))) return FALSE;
    args->key_code = (UINT32)wparam;
    args->key_status = status;
    TRACE("window %p, code %#x\n", window, (unsigned int)wparam);
    RAISE_EVENT(&window->ev_character_received, ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs,
                &window->ICoreWindow_iface, &args->ICharacterReceivedEventArgs_iface);
    handled = args->handled;
    winargs_release(args);
    return handled;
}

static VirtualKeyModifiers get_key_modifiers(void)
{
    VirtualKeyModifiers modifiers = VirtualKeyModifiers_None;
    if (GetKeyState(VK_CONTROL) & 0x8000) modifiers |= VirtualKeyModifiers_Control;
    if (GetKeyState(VK_MENU) & 0x8000) modifiers |= VirtualKeyModifiers_Menu;
    if (GetKeyState(VK_SHIFT) & 0x8000) modifiers |= VirtualKeyModifiers_Shift;
    if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) modifiers |= VirtualKeyModifiers_Windows;
    return modifiers;
}

/* Raises a pointer event.  "keys" are the MK_* flags, "pt" the client position. */
static BOOL raise_pointer_event(struct corewindow *window, struct event_list *list, POINT pt, WORD keys,
                                PointerUpdateKind kind, INT32 wheel_delta, BOOL horizontal_wheel)
{
    struct pointer_info info = {0};
    struct winargs *args;
    IPointerPoint *point;
    BOOL handled;

    info.position.X = (FLOAT)pt.x;
    info.position.Y = (FLOAT)pt.y;
    info.pointer_id = 1;
    info.frame_id = ++window->frame_id;
    info.timestamp = (UINT64)(DWORD)GetMessageTime() * 1000;
    info.left = !!(keys & MK_LBUTTON);
    info.right = !!(keys & MK_RBUTTON);
    info.middle = !!(keys & MK_MBUTTON);
    info.xbutton1 = !!(keys & MK_XBUTTON1);
    info.xbutton2 = !!(keys & MK_XBUTTON2);
    info.wheel_delta = wheel_delta;
    info.horizontal_wheel = !!horizontal_wheel;
    info.update_kind = kind;
    info.in_contact = info.left || info.right || info.middle || info.xbutton1 || info.xbutton2;

    if (FAILED(pointerpoint_create(&info, &point))) return FALSE;
    if (!(args = winargs_create(WINARGS_POINTER)))
    {
        IPointerPoint_Release(point);
        return FALSE;
    }
    args->point = point; /* reference owned by args */
    args->modifiers = get_key_modifiers();

    RAISE_EVENT(list, ITypedEventHandler_CoreWindow_PointerEventArgs, &window->ICoreWindow_iface,
                &args->IPointerEventArgs_iface);
    handled = args->handled;
    winargs_release(args);
    return handled;
}

static POINT client_point_from_lparam(LPARAM lparam)
{
    POINT pt = { (short)LOWORD(lparam), (short)HIWORD(lparam) };
    return pt;
}

static void apply_cursor(struct corewindow *window)
{
    SetCursor(window->cursor ? corecursor_get_hcursor(window->cursor) : NULL);
}

static void update_implicit_capture(struct corewindow *window, BOOL button_down, WORD keys)
{
    if (button_down)
    {
        if (!window->implicit_capture && !window->explicit_capture)
        {
            SetCapture(window->hwnd);
            window->implicit_capture = TRUE;
        }
    }
    else if (window->implicit_capture && !(keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2)))
    {
        window->implicit_capture = FALSE;
        if (GetCapture() == window->hwnd) ReleaseCapture();
    }
}

/* ------------------------------------------------------------------------
 * Window procedure
 * ------------------------------------------------------------------------ */
static LRESULT CALLBACK corewindow_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    struct corewindow *window = (struct corewindow *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    POINT pt;

    if (msg == WM_NCCREATE)
    {
        window = ((CREATESTRUCTW *)lparam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)window);
        window->hwnd = hwnd;
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
    if (!window)
    {
        /* WM_GETMINMAXINFO arrives before WM_NCCREATE: use the window being created on this thread. */
        window = corewindow_for_current_thread();
        if (!window || (window->hwnd && window->hwnd != hwnd)) return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    switch (msg)
    {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (raise_key_event(window, TRUE, msg == WM_SYSKEYDOWN, wparam, lparam)) return 0;
        break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (raise_key_event(window, FALSE, msg == WM_SYSKEYUP, wparam, lparam)) return 0;
        break;

    case WM_CHAR:
    case WM_SYSCHAR:
        if (raise_character_received(window, msg == WM_SYSCHAR, wparam, lparam)) return 0;
        break;

    case WM_MOUSEMOVE:
        pt = client_point_from_lparam(lparam);
        if (!window->mouse_inside)
        {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            window->mouse_inside = TRUE;
            TrackMouseEvent(&tme);
            raise_pointer_event(window, &window->ev_pointer_entered, pt, LOWORD(wparam), PointerUpdateKind_Other, 0, FALSE);
        }
        raise_pointer_event(window, &window->ev_pointer_moved, pt, LOWORD(wparam), PointerUpdateKind_Other, 0, FALSE);
        return 0;

    case WM_MOUSELEAVE:
        window->mouse_inside = FALSE;
        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        raise_pointer_event(window, &window->ev_pointer_exited, pt, 0, PointerUpdateKind_Other, 0, FALSE);
        return 0;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
    {
        PointerUpdateKind kind;
        pt = client_point_from_lparam(lparam);
        if (msg == WM_LBUTTONDOWN) kind = PointerUpdateKind_LeftButtonPressed;
        else if (msg == WM_RBUTTONDOWN) kind = PointerUpdateKind_RightButtonPressed;
        else if (msg == WM_MBUTTONDOWN) kind = PointerUpdateKind_MiddleButtonPressed;
        else kind = HIWORD(wparam) == XBUTTON1 ? PointerUpdateKind_XButton1Pressed : PointerUpdateKind_XButton2Pressed;
        update_implicit_capture(window, TRUE, LOWORD(wparam));
        raise_pointer_event(window, &window->ev_pointer_pressed, pt, LOWORD(wparam), kind, 0, FALSE);
        return msg == WM_XBUTTONDOWN ? TRUE : 0;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP:
    {
        PointerUpdateKind kind;
        pt = client_point_from_lparam(lparam);
        if (msg == WM_LBUTTONUP) kind = PointerUpdateKind_LeftButtonReleased;
        else if (msg == WM_RBUTTONUP) kind = PointerUpdateKind_RightButtonReleased;
        else if (msg == WM_MBUTTONUP) kind = PointerUpdateKind_MiddleButtonReleased;
        else kind = HIWORD(wparam) == XBUTTON1 ? PointerUpdateKind_XButton1Released : PointerUpdateKind_XButton2Released;
        raise_pointer_event(window, &window->ev_pointer_released, pt, LOWORD(wparam), kind, 0, FALSE);
        update_implicit_capture(window, FALSE, LOWORD(wparam));
        return msg == WM_XBUTTONUP ? TRUE : 0;
    }

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
        pt = client_point_from_lparam(lparam); /* screen coordinates for wheel messages */
        ScreenToClient(hwnd, &pt);
        raise_pointer_event(window, &window->ev_pointer_wheel_changed, pt, LOWORD(wparam), PointerUpdateKind_Other,
                            (short)HIWORD(wparam), msg == WM_MOUSEHWHEEL);
        return 0;

    case WM_CAPTURECHANGED:
        if ((HWND)lparam != hwnd && (window->implicit_capture || window->explicit_capture))
        {
            window->implicit_capture = window->explicit_capture = FALSE;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            raise_pointer_event(window, &window->ev_pointer_capture_lost, pt, 0, PointerUpdateKind_Other, 0, FALSE);
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lparam) == HTCLIENT)
        {
            apply_cursor(window);
            return TRUE;
        }
        break;

    case WM_SIZE:
        if (wparam == SIZE_MINIMIZED)
        {
            if (!window->minimized)
            {
                window->minimized = TRUE;
                raise_visibility_changed(window, FALSE);
            }
            return 0;
        }
        if (window->minimized)
        {
            window->minimized = FALSE;
            raise_visibility_changed(window, TRUE);
        }
        window->size_event_seen = TRUE;
        raise_size_changed(window);
        return 0;

    case WM_SHOWWINDOW:
        raise_visibility_changed(window, wparam != 0);
        break;

    case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE)
        {
            window->activation_mode = CoreWindowActivationMode_Deactivated;
            raise_activated(window, CoreWindowActivationState_Deactivated);
        }
        else
        {
            window->activation_mode = CoreWindowActivationMode_ActivatedInForeground;
            raise_activated(window, LOWORD(wparam) == WA_CLICKACTIVE ? CoreWindowActivationState_PointerActivated
                                                                     : CoreWindowActivationState_CodeActivated);
        }
        return 0;

    case WM_ENTERSIZEMOVE:
        raise_inspectable_event(window, &window->ev_resize_started);
        break;

    case WM_EXITSIZEMOVE:
        raise_inspectable_event(window, &window->ev_resize_completed);
        break;

    case WM_GETMINMAXINFO:
    {
        MINMAXINFO *info = (MINMAXINFO *)lparam;
        DefWindowProcW(hwnd, msg, wparam, lparam);
        if (window->exact_size)
        {
            /* Allow windows larger than the screen (Win32 clamps to the screen by default). */
            info->ptMaxTrackSize.x = info->ptMaxSize.x = 32767;
            info->ptMaxTrackSize.y = info->ptMaxSize.y = 32767;
        }
        if (window->min_width || window->min_height)
        {
            RECT rect = { 0, 0, window->min_width, window->min_height };
            AdjustWindowRectEx(&rect, GetWindowLongW(hwnd, GWL_STYLE), FALSE, GetWindowLongW(hwnd, GWL_EXSTYLE));
            info->ptMinTrackSize.x = rect.right - rect.left;
            info->ptMinTrackSize.y = rect.bottom - rect.top;
        }
        return 0;
    }

    case WM_SYSCOMMAND:
        /* Swallow Alt / F10 alone: games use Alt as a modifier and a menu loop would eat input. */
        if ((wparam & 0xfff0) == SC_KEYMENU && LOWORD(lparam) == 0) return 0;
        break;

    case WM_ERASEBKGND:
        return 1;

    case WM_UWPSHIM_DISPATCH:
        if (window->dispatcher) dispatcher_drain(window->dispatcher);
        return 0;

    case WM_CLOSE:
        TRACE("window %p closing\n", window);
        raise_closed(window);
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        TRACE("window %p destroyed\n", window);
        if (window->dispatcher) dispatcher_request_quit(window->dispatcher);
        PostQuitMessage(0);
        return 0;

    case WM_NCDESTROY:
        window->hwnd = NULL;
        if (window->dispatcher) dispatcher_set_hwnd(window->dispatcher, NULL);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        break;
    }

    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

/* ------------------------------------------------------------------------
 * ICoreWindow
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE corewindow_get_AutomationHostProvider(ICoreWindow *iface, IInspectable **value)
{
    FIXME("UI automation is not supported, returning NULL\n");
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_Bounds(ICoreWindow *iface, Rect *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    corewindow_get_bounds(window, value);
    TRACE("window %p, bounds %g,%g %gx%g\n", window, value->X, value->Y, value->Width, value->Height);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_CustomProperties(ICoreWindow *iface, IPropertySet **value)
{
    FIXME("returning NULL\n");
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_Dispatcher(ICoreWindow *iface, ICoreDispatcher **value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    *value = dispatcher_iface(window->dispatcher);
    ICoreDispatcher_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_FlowDirection(ICoreWindow *iface, CoreWindowFlowDirection *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    *value = window->flow_direction;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_put_FlowDirection(ICoreWindow *iface, CoreWindowFlowDirection value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p, value %d\n", window, value);
    window->flow_direction = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_IsInputEnabled(ICoreWindow *iface, boolean *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    *value = window->input_enabled;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_put_IsInputEnabled(ICoreWindow *iface, boolean value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p, value %d\n", window, value);
    window->input_enabled = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_PointerCursor(ICoreWindow *iface, ICoreCursor **value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&uwpshim_cs);
    *value = window->cursor;
    if (*value) ICoreCursor_AddRef(*value);
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_put_PointerCursor(ICoreWindow *iface, ICoreCursor *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    ICoreCursor *old;
    POINT pt;

    TRACE("window %p, cursor %p\n", window, value);

    EnterCriticalSection(&uwpshim_cs);
    old = window->cursor;
    window->cursor = value;
    if (value) ICoreCursor_AddRef(value);
    LeaveCriticalSection(&uwpshim_cs);
    if (old) ICoreCursor_Release(old);

    /* Apply immediately when the pointer is over the client area. */
    if (window->hwnd && window->thread_id == GetCurrentThreadId() && GetCursorPos(&pt))
    {
        RECT rect;
        ScreenToClient(window->hwnd, &pt);
        GetClientRect(window->hwnd, &rect);
        if (PtInRect(&rect, pt) && IsWindowVisible(window->hwnd)) apply_cursor(window);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_PointerPosition(ICoreWindow *iface, Point *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    POINT pt = {0, 0};

    if (!value) return E_POINTER;
    GetCursorPos(&pt);
    if (window->hwnd) ScreenToClient(window->hwnd, &pt);
    value->X = (FLOAT)pt.x;
    value->Y = (FLOAT)pt.y;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_get_Visible(ICoreWindow *iface, boolean *value)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    if (!value) return E_POINTER;
    *value = window->hwnd && IsWindowVisible(window->hwnd) && !IsIconic(window->hwnd);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_Activate(ICoreWindow *iface)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p\n", window);
    return corewindow_activate(window);
}

static HRESULT STDMETHODCALLTYPE corewindow_Close(ICoreWindow *iface)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p\n", window);
    if (!window->hwnd) return S_OK;
    if (window->thread_id == GetCurrentThreadId()) SendMessageW(window->hwnd, WM_CLOSE, 0, 0);
    else PostMessageW(window->hwnd, WM_CLOSE, 0, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_GetAsyncKeyState(ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state)
{
    SHORT value;
    if (!state) return E_POINTER;
    value = GetAsyncKeyState((int)key);
    *state = CoreVirtualKeyStates_None;
    if (value & 0x8000) *state |= CoreVirtualKeyStates_Down;
    if (GetKeyState((int)key) & 1) *state |= CoreVirtualKeyStates_Locked;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_GetKeyState(ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state)
{
    SHORT value;
    if (!state) return E_POINTER;
    value = GetKeyState((int)key);
    *state = CoreVirtualKeyStates_None;
    if (value & 0x8000) *state |= CoreVirtualKeyStates_Down;
    if (value & 1) *state |= CoreVirtualKeyStates_Locked;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_ReleasePointerCapture(ICoreWindow *iface)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p\n", window);
    window->explicit_capture = window->implicit_capture = FALSE;
    if (window->hwnd && GetCapture() == window->hwnd) ReleaseCapture();
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow_SetPointerCapture(ICoreWindow *iface)
{
    struct corewindow *window = impl_from_ICoreWindow(iface);
    TRACE("window %p\n", window);
    if (!window->hwnd) return S_OK;
    window->explicit_capture = TRUE;
    SetCapture(window->hwnd);
    return S_OK;
}

DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, Activated, ITypedEventHandler_CoreWindow_WindowActivatedEventArgs, ev_activated)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, AutomationProviderRequested, ITypedEventHandler_CoreWindow_AutomationProviderRequestedEventArgs, ev_automation_provider_requested)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, CharacterReceived, ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs, ev_character_received)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, Closed, ITypedEventHandler_CoreWindow_CoreWindowEventArgs, ev_closed)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, InputEnabled, ITypedEventHandler_CoreWindow_InputEnabledEventArgs, ev_input_enabled)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, KeyDown, ITypedEventHandler_CoreWindow_KeyEventArgs, ev_key_down)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, KeyUp, ITypedEventHandler_CoreWindow_KeyEventArgs, ev_key_up)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerCaptureLost, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_capture_lost)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerEntered, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_entered)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerExited, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_exited)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerMoved, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_moved)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerPressed, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_pressed)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerReleased, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_released)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, TouchHitTesting, ITypedEventHandler_CoreWindow_TouchHitTestingEventArgs, ev_touch_hit_testing)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, PointerWheelChanged, ITypedEventHandler_CoreWindow_PointerEventArgs, ev_pointer_wheel_changed)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, SizeChanged, ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs, ev_size_changed)
DEFINE_EVENT_ADD_REMOVE(corewindow, ICoreWindow, struct corewindow, VisibilityChanged, ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs, ev_visibility_changed)

static const ICoreWindowVtbl corewindow_vtbl =
{
    corewindow_QueryInterface,
    corewindow_AddRef,
    corewindow_Release,
    corewindow_GetIids,
    corewindow_GetRuntimeClassName,
    corewindow_GetTrustLevel,
    corewindow_get_AutomationHostProvider,
    corewindow_get_Bounds,
    corewindow_get_CustomProperties,
    corewindow_get_Dispatcher,
    corewindow_get_FlowDirection,
    corewindow_put_FlowDirection,
    corewindow_get_IsInputEnabled,
    corewindow_put_IsInputEnabled,
    corewindow_get_PointerCursor,
    corewindow_put_PointerCursor,
    corewindow_get_PointerPosition,
    corewindow_get_Visible,
    corewindow_Activate,
    corewindow_Close,
    corewindow_GetAsyncKeyState,
    corewindow_GetKeyState,
    corewindow_ReleasePointerCapture,
    corewindow_SetPointerCapture,
    corewindow_add_Activated,
    corewindow_remove_Activated,
    corewindow_add_AutomationProviderRequested,
    corewindow_remove_AutomationProviderRequested,
    corewindow_add_CharacterReceived,
    corewindow_remove_CharacterReceived,
    corewindow_add_Closed,
    corewindow_remove_Closed,
    corewindow_add_InputEnabled,
    corewindow_remove_InputEnabled,
    corewindow_add_KeyDown,
    corewindow_remove_KeyDown,
    corewindow_add_KeyUp,
    corewindow_remove_KeyUp,
    corewindow_add_PointerCaptureLost,
    corewindow_remove_PointerCaptureLost,
    corewindow_add_PointerEntered,
    corewindow_remove_PointerEntered,
    corewindow_add_PointerExited,
    corewindow_remove_PointerExited,
    corewindow_add_PointerMoved,
    corewindow_remove_PointerMoved,
    corewindow_add_PointerPressed,
    corewindow_remove_PointerPressed,
    corewindow_add_PointerReleased,
    corewindow_remove_PointerReleased,
    corewindow_add_TouchHitTesting,
    corewindow_remove_TouchHitTesting,
    corewindow_add_PointerWheelChanged,
    corewindow_remove_PointerWheelChanged,
    corewindow_add_SizeChanged,
    corewindow_remove_SizeChanged,
    corewindow_add_VisibilityChanged,
    corewindow_remove_VisibilityChanged,
};

/* ------------------------------------------------------------------------
 * ICoreWindow2
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE(corewindow2, ICoreWindow2, struct corewindow, ICoreWindow_iface)

static HRESULT STDMETHODCALLTYPE corewindow2_put_PointerPosition(ICoreWindow2 *iface, Point value)
{
    struct corewindow *window = impl_from_ICoreWindow2(iface);
    POINT pt = { (LONG)value.X, (LONG)value.Y };

    TRACE("window %p, position %g,%g\n", window, value.X, value.Y);
    if (window->hwnd) ClientToScreen(window->hwnd, &pt);
    SetCursorPos(pt.x, pt.y);
    return S_OK;
}

static const ICoreWindow2Vtbl corewindow2_vtbl =
{
    corewindow2_QueryInterface,
    corewindow2_AddRef,
    corewindow2_Release,
    corewindow2_GetIids,
    corewindow2_GetRuntimeClassName,
    corewindow2_GetTrustLevel,
    corewindow2_put_PointerPosition,
};

/* ------------------------------------------------------------------------
 * ICoreWindow3
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE(corewindow3, ICoreWindow3, struct corewindow, ICoreWindow_iface)

DEFINE_EVENT_ADD_REMOVE(corewindow3, ICoreWindow3, struct corewindow, ClosestInteractiveBoundsRequested, ITypedEventHandler_CoreWindow_ClosestInteractiveBoundsRequestedEventArgs, ev_closest_interactive_bounds_requested)

static HRESULT STDMETHODCALLTYPE corewindow3_GetCurrentKeyEventDeviceId(ICoreWindow3 *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"", value);
}

static const ICoreWindow3Vtbl corewindow3_vtbl =
{
    corewindow3_QueryInterface,
    corewindow3_AddRef,
    corewindow3_Release,
    corewindow3_GetIids,
    corewindow3_GetRuntimeClassName,
    corewindow3_GetTrustLevel,
    corewindow3_add_ClosestInteractiveBoundsRequested,
    corewindow3_remove_ClosestInteractiveBoundsRequested,
    corewindow3_GetCurrentKeyEventDeviceId,
};

/* ------------------------------------------------------------------------
 * ICoreWindow4
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE(corewindow4, ICoreWindow4, struct corewindow, ICoreWindow_iface)

DEFINE_EVENT_ADD_REMOVE(corewindow4, ICoreWindow4, struct corewindow, ResizeStarted, ITypedEventHandler_CoreWindow_IInspectable, ev_resize_started)
DEFINE_EVENT_ADD_REMOVE(corewindow4, ICoreWindow4, struct corewindow, ResizeCompleted, ITypedEventHandler_CoreWindow_IInspectable, ev_resize_completed)

static const ICoreWindow4Vtbl corewindow4_vtbl =
{
    corewindow4_QueryInterface,
    corewindow4_AddRef,
    corewindow4_Release,
    corewindow4_GetIids,
    corewindow4_GetRuntimeClassName,
    corewindow4_GetTrustLevel,
    corewindow4_add_ResizeStarted,
    corewindow4_remove_ResizeStarted,
    corewindow4_add_ResizeCompleted,
    corewindow4_remove_ResizeCompleted,
};

/* ------------------------------------------------------------------------
 * ICoreWindow5
 * ------------------------------------------------------------------------ */
DEFINE_IINSPECTABLE(corewindow5, ICoreWindow5, struct corewindow, ICoreWindow_iface)

static HRESULT STDMETHODCALLTYPE corewindow5_get_DispatcherQueue(ICoreWindow5 *iface, IDispatcherQueue **value)
{
    FIXME("Windows.System.DispatcherQueue is not implemented, returning NULL\n");
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corewindow5_get_ActivationMode(ICoreWindow5 *iface, CoreWindowActivationMode *value)
{
    struct corewindow *window = impl_from_ICoreWindow5(iface);
    if (!value) return E_POINTER;
    *value = window->activation_mode;
    return S_OK;
}

static const ICoreWindow5Vtbl corewindow5_vtbl =
{
    corewindow5_QueryInterface,
    corewindow5_AddRef,
    corewindow5_Release,
    corewindow5_GetIids,
    corewindow5_GetRuntimeClassName,
    corewindow5_GetTrustLevel,
    corewindow5_get_DispatcherQueue,
    corewindow5_get_ActivationMode,
};

/* ------------------------------------------------------------------------
 * ICoreWindowInterop (used by DXGI to find the HWND behind the CoreWindow)
 * ------------------------------------------------------------------------ */
static inline struct corewindow *impl_from_ICoreWindowInterop(ICoreWindowInterop *iface)
{
    return CONTAINING_RECORD(iface, struct corewindow, ICoreWindowInterop_iface);
}

static HRESULT STDMETHODCALLTYPE interop_QueryInterface(ICoreWindowInterop *iface, REFIID iid, void **out)
{
    struct corewindow *window = impl_from_ICoreWindowInterop(iface);
    return ICoreWindow_QueryInterface(&window->ICoreWindow_iface, iid, out);
}

static ULONG STDMETHODCALLTYPE interop_AddRef(ICoreWindowInterop *iface)
{
    struct corewindow *window = impl_from_ICoreWindowInterop(iface);
    return ICoreWindow_AddRef(&window->ICoreWindow_iface);
}

static ULONG STDMETHODCALLTYPE interop_Release(ICoreWindowInterop *iface)
{
    struct corewindow *window = impl_from_ICoreWindowInterop(iface);
    return ICoreWindow_Release(&window->ICoreWindow_iface);
}

static HRESULT STDMETHODCALLTYPE interop_get_WindowHandle(ICoreWindowInterop *iface, HWND *hwnd)
{
    struct corewindow *window = impl_from_ICoreWindowInterop(iface);
    if (!hwnd) return E_POINTER;
    *hwnd = window->hwnd;
    TRACE("window %p, hwnd %p\n", window, window->hwnd);
    if (!window->hwnd) WARN("window %p has no HWND (already closed)\n", window);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE interop_put_MessageHandled(ICoreWindowInterop *iface, boolean value)
{
    struct corewindow *window = impl_from_ICoreWindowInterop(iface);
    TRACE("window %p, value %d\n", window, value);
    window->message_handled = value;
    return S_OK;
}

static const ICoreWindowInteropVtbl corewindow_interop_vtbl =
{
    interop_QueryInterface,
    interop_AddRef,
    interop_Release,
    interop_get_WindowHandle,
    interop_put_MessageHandled,
};

/* ------------------------------------------------------------------------
 * Window creation
 * ------------------------------------------------------------------------ */
static BOOL register_window_class(void)
{
    static LONG registered;
    WNDCLASSEXW wc = {0};

    if (InterlockedCompareExchange(&registered, 1, 0)) return TRUE;
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = corewindow_proc;
    wc.hInstance = uwpshim_instance;
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hCursor = NULL; /* WM_SETCURSOR applies CoreWindow.PointerCursor */
    wc.hbrBackground = GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = window_class_name;
    if (!RegisterClassExW(&wc))
    {
        ERR("RegisterClassExW failed, error %lu\n", (unsigned long)GetLastError());
        InterlockedExchange(&registered, 0);
        return FALSE;
    }
    return TRUE;
}

static void get_default_title(WCHAR *title, size_t size)
{
    WCHAR path[MAX_PATH];
    const WCHAR *base;
    WCHAR *dot;

    if (!GetModuleFileNameW(NULL, path, ARRAY_SIZE(path)))
    {
        wcsncpy(title, L"UWP Application", size);
        title[size - 1] = 0;
        return;
    }
    base = wcsrchr(path, '\\');
    base = base ? base + 1 : path;
    wcsncpy(title, base, size);
    title[size - 1] = 0;
    if ((dot = wcsrchr(title, '.'))) *dot = 0;
}

HRESULT corewindow_create(struct corewindow **out)
{
    struct corewindow *window;
    WCHAR title[MAX_PATH];
    const WCHAR *app_title;
    DWORD style = WS_OVERLAPPEDWINDOW, exstyle = 0;
    RECT rect, work_area;
    WCHAR env[64];
    int width = 1280, height = 720, x, y;
    BOOL force_fullscreen = FALSE;
    HRESULT hr;

    *out = NULL;

    if ((window = corewindow_for_current_thread()))
    {
        TRACE("thread %#lx already has window %p\n", (unsigned long)GetCurrentThreadId(), window);
        ICoreWindow_AddRef(&window->ICoreWindow_iface);
        *out = window;
        return S_OK;
    }

    if (!register_window_class()) return E_FAIL;
    if (!(window = calloc(1, sizeof(*window)))) return E_OUTOFMEMORY;

    window->ref = 1;
    window->thread_id = GetCurrentThreadId();
    window->input_enabled = TRUE;
    window->flow_direction = CoreWindowFlowDirection_LeftToRight;
    window->activation_mode = CoreWindowActivationMode_None;

    if (FAILED(hr = dispatcher_create(window->thread_id, &window->dispatcher)))
    {
        free(window);
        return hr;
    }
    corecursor_create(CoreCursorType_Arrow, 0, &window->cursor);

    window->ICoreWindow_iface.lpVtbl = &corewindow_vtbl;
    window->ICoreWindow2_iface.lpVtbl = &corewindow2_vtbl;
    window->ICoreWindow3_iface.lpVtbl = &corewindow3_vtbl;
    window->ICoreWindow4_iface.lpVtbl = &corewindow4_vtbl;
    window->ICoreWindow5_iface.lpVtbl = &corewindow5_vtbl;
    window->ICoreWindowInterop_iface.lpVtbl = &corewindow_interop_vtbl;

    /* Title: ApplicationView.Title if the app already set one, else the exe base name. */
    if ((app_title = appview_get_title()) && *app_title)
    {
        wcsncpy(title, app_title, ARRAY_SIZE(title));
        title[ARRAY_SIZE(title) - 1] = 0;
    }
    else get_default_title(title, ARRAY_SIZE(title));

    /* Client size: 1280x720 unless ApplicationView.PreferredLaunchViewSize asks otherwise.
     * Environment overrides for test harnesses: UWPSHIM_WINDOW_SIZE=WxH (exact client size,
     * even larger than the screen) and UWPSHIM_FULLSCREEN=1 (borderless, screen sized). */
    if (appview_preferred_launch_mode == ApplicationViewWindowingMode_PreferredLaunchViewSize &&
        appview_preferred_launch_size.Width >= 1.0f && appview_preferred_launch_size.Height >= 1.0f)
    {
        width = (int)appview_preferred_launch_size.Width;
        height = (int)appview_preferred_launch_size.Height;
    }
    if (GetEnvironmentVariableW(L"UWPSHIM_WINDOW_SIZE", env, ARRAY_SIZE(env)))
    {
        int w = 0, h = 0;
        if (swscanf(env, L"%dx%d", &w, &h) == 2 && w > 0 && h > 0)
        {
            width = w;
            height = h;
            window->exact_size = TRUE;
        }
        else WARN("ignoring malformed UWPSHIM_WINDOW_SIZE \"%ls\" (expected WxH)\n", env);
    }
    if (GetEnvironmentVariableW(L"UWPSHIM_FULLSCREEN", env, ARRAY_SIZE(env)) && env[0] && env[0] != '0')
        force_fullscreen = TRUE;

    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0))
        SetRect(&work_area, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    SetRect(&rect, 0, 0, width, height);
    AdjustWindowRectEx(&rect, style, FALSE, exstyle);
    if (!window->exact_size)
    {
        /* Shrink the client area so the whole frame fits on the screen (Win32 would
         * otherwise clamp the window to the screen size plus borders, off-screen). */
        int frame_w = rect.right - rect.left, frame_h = rect.bottom - rect.top;
        int avail_w = work_area.right - work_area.left, avail_h = work_area.bottom - work_area.top;
        if (frame_w > avail_w) width -= frame_w - avail_w;
        if (frame_h > avail_h) height -= frame_h - avail_h;
        if (width < 64) width = 64;
        if (height < 64) height = 64;
        SetRect(&rect, 0, 0, width, height);
        AdjustWindowRectEx(&rect, style, FALSE, exstyle);
    }

    /* Center on the work area; fall back to the top-left corner when larger than the screen. */
    x = work_area.left + ((work_area.right - work_area.left) - (rect.right - rect.left)) / 2;
    y = work_area.top + ((work_area.bottom - work_area.top) - (rect.bottom - rect.top)) / 2;
    if (x < work_area.left) x = work_area.left;
    if (y < work_area.top) y = work_area.top;

    TRACE("creating window \"%ls\", client %dx%d at %d,%d on thread %#lx\n", title, width, height, x, y,
          (unsigned long)window->thread_id);

    /* The thread-local slot keeps its own reference for the lifetime of the thread.
     * It is set before CreateWindowExW so the window procedure can find the object
     * for the messages that precede WM_NCCREATE. */
    ICoreWindow_AddRef(&window->ICoreWindow_iface);
    TlsSetValue(uwpshim_tls_window, window);

    /* The window is created hidden; CoreWindow.Activate() shows it. */
    if (!CreateWindowExW(exstyle, window_class_name, title, style, x, y, rect.right - rect.left,
                         rect.bottom - rect.top, NULL, NULL, uwpshim_instance, window))
    {
        ERR("CreateWindowExW failed, error %lu\n", (unsigned long)GetLastError());
        TlsSetValue(uwpshim_tls_window, NULL);
        ICoreWindow_Release(&window->ICoreWindow_iface);
        ICoreWindow_Release(&window->ICoreWindow_iface);
        return E_FAIL;
    }
    dispatcher_set_hwnd(window->dispatcher, window->hwnd);
    if (!main_window) main_window = window;

    if (force_fullscreen || appview_preferred_launch_mode == ApplicationViewWindowingMode_FullScreen)
        corewindow_set_fullscreen(window, TRUE);

    TRACE("created window %p, hwnd %p\n", window, window->hwnd);
    *out = window;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Internal API used by the other modules
 * ------------------------------------------------------------------------ */
ICoreWindow *corewindow_iface(struct corewindow *window)
{
    return &window->ICoreWindow_iface;
}

struct dispatcher *corewindow_dispatcher(struct corewindow *window)
{
    return window->dispatcher;
}

HWND corewindow_hwnd(struct corewindow *window)
{
    return window->hwnd;
}

struct corewindow *corewindow_for_current_thread(void)
{
    if (uwpshim_tls_window == TLS_OUT_OF_INDEXES) return NULL;
    return TlsGetValue(uwpshim_tls_window);
}

struct corewindow *corewindow_main(void)
{
    return main_window;
}

BOOL corewindow_is_activated(struct corewindow *window)
{
    return window->activated;
}

HRESULT corewindow_activate(struct corewindow *window)
{
    if (!window->hwnd)
    {
        WARN("window %p was already closed\n", window);
        return S_OK;
    }
    TRACE("window %p, hwnd %p\n", window, window->hwnd);
    window->size_event_seen = FALSE;
    ShowWindow(window->hwnd, SW_SHOW);
    SetForegroundWindow(window->hwnd);
    SetFocus(window->hwnd);
    window->activated = TRUE;
    /* Apps size their swap chain from SizeChanged: make sure it was raised at least once. */
    if (!window->size_event_seen) raise_size_changed(window);
    return S_OK;
}

void corewindow_get_bounds(struct corewindow *window, Rect *bounds)
{
    RECT rect = {0};
    POINT origin = {0, 0};

    if (window->hwnd)
    {
        GetClientRect(window->hwnd, &rect);
        ClientToScreen(window->hwnd, &origin);
    }
    bounds->X = (FLOAT)origin.x;
    bounds->Y = (FLOAT)origin.y;
    bounds->Width = (FLOAT)(rect.right - rect.left);
    bounds->Height = (FLOAT)(rect.bottom - rect.top);
}

BOOL corewindow_is_fullscreen(struct corewindow *window)
{
    return window->fullscreen;
}

BOOL corewindow_set_fullscreen(struct corewindow *window, BOOL fullscreen)
{
    HWND hwnd = window->hwnd;

    if (!hwnd) return FALSE;
    if (!fullscreen == !window->fullscreen) return TRUE;

    if (fullscreen)
    {
        MONITORINFO info = { sizeof(info) };
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);

        if (!GetMonitorInfoW(monitor, &info))
            SetRect(&info.rcMonitor, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        window->saved_style = GetWindowLongW(hwnd, GWL_STYLE);
        window->saved_exstyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
        GetWindowRect(hwnd, &window->saved_rect);
        window->fullscreen = TRUE;
        TRACE("window %p entering fullscreen %ldx%ld\n", window, (long)(info.rcMonitor.right - info.rcMonitor.left),
              (long)(info.rcMonitor.bottom - info.rcMonitor.top));
        SetWindowLongW(hwnd, GWL_STYLE, (window->saved_style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        SetWindowPos(hwnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
                     info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE);
    }
    else
    {
        TRACE("window %p leaving fullscreen\n", window);
        window->fullscreen = FALSE;
        SetWindowLongW(hwnd, GWL_STYLE, window->saved_style);
        SetWindowLongW(hwnd, GWL_EXSTYLE, window->saved_exstyle);
        SetWindowPos(hwnd, NULL, window->saved_rect.left, window->saved_rect.top,
                     window->saved_rect.right - window->saved_rect.left,
                     window->saved_rect.bottom - window->saved_rect.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    return TRUE;
}

BOOL corewindow_resize_client(struct corewindow *window, int width, int height)
{
    RECT rect;

    if (!window->hwnd || window->fullscreen || width <= 0 || height <= 0) return FALSE;
    SetRect(&rect, 0, 0, width, height);
    AdjustWindowRectEx(&rect, GetWindowLongW(window->hwnd, GWL_STYLE), FALSE, GetWindowLongW(window->hwnd, GWL_EXSTYLE));
    TRACE("window %p, client %dx%d\n", window, width, height);
    return SetWindowPos(window->hwnd, NULL, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void corewindow_set_min_size(struct corewindow *window, int width, int height)
{
    window->min_width = width;
    window->min_height = height;
}

void corewindow_set_title(struct corewindow *window, const WCHAR *title)
{
    if (window->hwnd) SetWindowTextW(window->hwnd, title);
}

void corewindow_destroy_window(struct corewindow *window)
{
    if (!window->hwnd) return;
    if (window->thread_id == GetCurrentThreadId()) DestroyWindow(window->hwnd);
    else PostMessageW(window->hwnd, WM_CLOSE, 0, 0);
}

void corewindow_addref(struct corewindow *window)
{
    ICoreWindow_AddRef(&window->ICoreWindow_iface);
}

void corewindow_release(struct corewindow *window)
{
    ICoreWindow_Release(&window->ICoreWindow_iface);
}

/* ------------------------------------------------------------------------
 * Activation factory: IActivationFactory + ICoreWindowStatic
 * ------------------------------------------------------------------------ */
struct corewindow_factory
{
    IActivationFactory IActivationFactory_iface;
    ICoreWindowStatic ICoreWindowStatic_iface;
    LONG ref;
};

static const struct iface_entry corewindow_factory_table[] =
{
    IFACE_ENTRY(struct corewindow_factory, IActivationFactory),
    IFACE_ENTRY(struct corewindow_factory, ICoreWindowStatic),
};

DEFINE_PRIMARY_IINSPECTABLE(window_factory, IActivationFactory, struct corewindow_factory, corewindow_factory_table,
                            L"Windows.UI.Core.CoreWindow", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE window_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("CoreWindow cannot be activated directly, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl window_factory_vtbl =
{
    window_factory_QueryInterface,
    window_factory_AddRef,
    window_factory_Release,
    window_factory_GetIids,
    window_factory_GetRuntimeClassName,
    window_factory_GetTrustLevel,
    window_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(window_statics, ICoreWindowStatic, struct corewindow_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE window_statics_GetForCurrentThread(ICoreWindowStatic *iface, ICoreWindow **windows)
{
    struct corewindow *window;

    if (!windows) return E_POINTER;
    *windows = NULL;
    if (!(window = corewindow_for_current_thread()))
    {
        FIXME("no CoreWindow on thread %#lx, returning NULL\n", (unsigned long)GetCurrentThreadId());
        return S_OK;
    }
    TRACE("thread %#lx, window %p\n", (unsigned long)GetCurrentThreadId(), window);
    *windows = &window->ICoreWindow_iface;
    ICoreWindow_AddRef(*windows);
    return S_OK;
}

static const ICoreWindowStaticVtbl window_statics_vtbl =
{
    window_statics_QueryInterface,
    window_statics_AddRef,
    window_statics_Release,
    window_statics_GetIids,
    window_statics_GetRuntimeClassName,
    window_statics_GetTrustLevel,
    window_statics_GetForCurrentThread,
};

static struct corewindow_factory corewindow_factory_object =
{
    {&window_factory_vtbl},
    {&window_statics_vtbl},
    1,
};

IActivationFactory *corewindow_factory = &corewindow_factory_object.IActivationFactory_iface;
