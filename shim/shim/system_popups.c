/* uwpshim - Windows.UI.Popups.MessageDialog and Windows.UI.Popups.UICommand.
 *
 * ShowAsync never blocks: the message is logged (a non-modal Win32 MessageBox
 * is shown on a helper thread only when UWPSHIM_DIALOGS=1), the default
 * command's Invoked handler runs and the operation completes with that
 * command right away. */

#include "system_private.h"

/* ------------------------------------------------------------------------
 * UICommand
 * ------------------------------------------------------------------------ */
struct sys_uicommand
{
    IUICommand IUICommand_iface;
    LONG ref;
    HSTRING label;
    IUICommandInvokedHandler *invoked;
    IInspectable *id;
};

static const struct iface_entry sys_uicommand_ifaces[] =
{
    IFACE_ENTRY(struct sys_uicommand, IUICommand),
};

static void sys_uicommand_destroy(struct sys_uicommand *command)
{
    WindowsDeleteString(command->label);
    if (command->invoked) IUICommandInvokedHandler_Release(command->invoked);
    if (command->id) IInspectable_Release(command->id);
    free(command);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_uicommand, IUICommand, struct sys_uicommand, sys_uicommand_ifaces,
                            L"Windows.UI.Popups.UICommand", sys_uicommand_destroy)

static HRESULT STDMETHODCALLTYPE sys_uicommand_get_Label(IUICommand *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IUICommand(iface)->label, value);
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_put_Label(IUICommand *iface, HSTRING value)
{
    struct sys_uicommand *command = impl_from_IUICommand(iface);
    HSTRING copy;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(command->label);
    command->label = copy;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_get_Invoked(IUICommand *iface, IUICommandInvokedHandler **value)
{
    struct sys_uicommand *command = impl_from_IUICommand(iface);
    if (!value) return E_POINTER;
    *value = command->invoked;
    if (*value) IUICommandInvokedHandler_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_put_Invoked(IUICommand *iface, IUICommandInvokedHandler *value)
{
    struct sys_uicommand *command = impl_from_IUICommand(iface);
    if (value) IUICommandInvokedHandler_AddRef(value);
    if (command->invoked) IUICommandInvokedHandler_Release(command->invoked);
    command->invoked = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_get_Id(IUICommand *iface, IInspectable **value)
{
    struct sys_uicommand *command = impl_from_IUICommand(iface);
    if (!value) return E_POINTER;
    *value = command->id;
    if (*value) IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_put_Id(IUICommand *iface, IInspectable *value)
{
    struct sys_uicommand *command = impl_from_IUICommand(iface);
    if (value) IInspectable_AddRef(value);
    if (command->id) IInspectable_Release(command->id);
    command->id = value;
    return S_OK;
}

static const IUICommandVtbl sys_uicommand_vtbl =
{
    sys_uicommand_QueryInterface,
    sys_uicommand_AddRef,
    sys_uicommand_Release,
    sys_uicommand_GetIids,
    sys_uicommand_GetRuntimeClassName,
    sys_uicommand_GetTrustLevel,
    sys_uicommand_get_Label,
    sys_uicommand_put_Label,
    sys_uicommand_get_Invoked,
    sys_uicommand_put_Invoked,
    sys_uicommand_get_Id,
    sys_uicommand_put_Id,
};

HRESULT sys_uicommand_create(HSTRING label, IUICommandInvokedHandler *handler, IInspectable *id, IUICommand **out)
{
    struct sys_uicommand *command;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(command = calloc(1, sizeof(*command)))) return E_OUTOFMEMORY;
    command->IUICommand_iface.lpVtbl = &sys_uicommand_vtbl;
    command->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(label, &command->label)))
    {
        free(command);
        return hr;
    }
    if ((command->invoked = handler)) IUICommandInvokedHandler_AddRef(handler);
    if ((command->id = id)) IInspectable_AddRef(id);
    TRACE("%s, handler %p, id %p -> %p\n", debugstr_hstring(label), handler, id, command);
    *out = &command->IUICommand_iface;
    return S_OK;
}

struct sys_uicommand_factory
{
    IActivationFactory IActivationFactory_iface;
    IUICommandFactory IUICommandFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_uicommand_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_uicommand_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_uicommand_factory, IUICommandFactory),
};

static HRESULT STDMETHODCALLTYPE sys_uicommand_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_uicommand_create(NULL, NULL, NULL, (IUICommand **)instance);
}

SYS_DEFINE_FACTORY(sys_uicommand, struct sys_uicommand_factory, sys_uicommand_factory_ifaces,
                   L"Windows.UI.Popups.UICommand", sys_uicommand_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_uicommand_fac, IUICommandFactory, struct sys_uicommand_factory)

static HRESULT STDMETHODCALLTYPE sys_uicommand_fac_Create(IUICommandFactory *iface, HSTRING label, IUICommand **result)
{
    return sys_uicommand_create(label, NULL, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_fac_CreateWithHandler(IUICommandFactory *iface, HSTRING label,
                                                                     IUICommandInvokedHandler *action, IUICommand **result)
{
    return sys_uicommand_create(label, action, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_uicommand_fac_CreateWithHandlerAndId(IUICommandFactory *iface, HSTRING label,
                                                                          IUICommandInvokedHandler *action, IInspectable *id,
                                                                          IUICommand **result)
{
    return sys_uicommand_create(label, action, id, result);
}

static const IUICommandFactoryVtbl sys_uicommand_fac_vtbl =
{
    sys_uicommand_fac_QueryInterface,
    sys_uicommand_fac_AddRef,
    sys_uicommand_fac_Release,
    sys_uicommand_fac_GetIids,
    sys_uicommand_fac_GetRuntimeClassName,
    sys_uicommand_fac_GetTrustLevel,
    sys_uicommand_fac_Create,
    sys_uicommand_fac_CreateWithHandler,
    sys_uicommand_fac_CreateWithHandlerAndId,
};

static struct sys_uicommand_factory sys_uicommand_factory_object =
{
    { &sys_uicommand_factory_vtbl },
    { &sys_uicommand_fac_vtbl },
    1,
};
IActivationFactory *sys_uicommand_factory = &sys_uicommand_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * MessageDialog
 * ------------------------------------------------------------------------ */
struct sys_msgdialog
{
    IMessageDialog IMessageDialog_iface;
    LONG ref;
    HSTRING title;
    HSTRING content;
    ISysVector *commands; /* IVector<IUICommand*> */
    UINT32 default_index;
    UINT32 cancel_index;
    MessageDialogOptions options;
};

static const struct iface_entry sys_msgdialog_ifaces[] =
{
    IFACE_ENTRY(struct sys_msgdialog, IMessageDialog),
};

static void sys_msgdialog_destroy(struct sys_msgdialog *dialog)
{
    WindowsDeleteString(dialog->title);
    WindowsDeleteString(dialog->content);
    if (dialog->commands) dialog->commands->lpVtbl->Release(dialog->commands);
    free(dialog);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_msgdialog, IMessageDialog, struct sys_msgdialog, sys_msgdialog_ifaces,
                            L"Windows.UI.Popups.MessageDialog", sys_msgdialog_destroy)

static HRESULT sys_msgdialog_put_string(HSTRING *field, HSTRING value)
{
    HSTRING copy;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(*field);
    *field = copy;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_Title(IMessageDialog *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IMessageDialog(iface)->title, value);
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_put_Title(IMessageDialog *iface, HSTRING value)
{
    return sys_msgdialog_put_string(&impl_from_IMessageDialog(iface)->title, value);
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_Commands(IMessageDialog *iface, IVector_IUICommand **value)
{
    struct sys_msgdialog *dialog = impl_from_IMessageDialog(iface);
    if (!value) return E_POINTER;
    *value = dialog->commands;
    dialog->commands->lpVtbl->AddRef(dialog->commands);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_DefaultCommandIndex(IMessageDialog *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageDialog(iface)->default_index;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_put_DefaultCommandIndex(IMessageDialog *iface, UINT32 value)
{
    impl_from_IMessageDialog(iface)->default_index = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_CancelCommandIndex(IMessageDialog *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageDialog(iface)->cancel_index;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_put_CancelCommandIndex(IMessageDialog *iface, UINT32 value)
{
    impl_from_IMessageDialog(iface)->cancel_index = value;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_Content(IMessageDialog *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return WindowsDuplicateString(impl_from_IMessageDialog(iface)->content, value);
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_put_Content(IMessageDialog *iface, HSTRING value)
{
    return sys_msgdialog_put_string(&impl_from_IMessageDialog(iface)->content, value);
}

struct sys_msgbox_params
{
    WCHAR *title;
    WCHAR *content;
};

static DWORD WINAPI sys_msgbox_thread(void *param)
{
    struct sys_msgbox_params *params = param;
    MessageBoxW(NULL, params->content, params->title, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    free(params->title);
    free(params->content);
    free(params);
    return 0;
}

static HRESULT STDMETHODCALLTYPE sys_msgdialog_ShowAsync(IMessageDialog *iface, IAsyncOperation_IUICommand **result)
{
    struct sys_msgdialog *dialog = impl_from_IMessageDialog(iface);
    IUnknown *chosen = NULL;
    UINT32 count = 0, index;

    if (!result) return E_POINTER;
    *result = NULL;
    uwpshim_log("warn", "MessageDialog.ShowAsync: [%ls] %ls\n", hstring_wide(dialog->title), hstring_wide(dialog->content));

    if (sys_env_set(L"UWPSHIM_DIALOGS"))
    {
        struct sys_msgbox_params *params = calloc(1, sizeof(*params));
        HANDLE thread;
        if (params)
        {
            params->title = sys_wide_dup(hstring_wide(dialog->title));
            params->content = sys_wide_dup(hstring_wide(dialog->content));
            if ((thread = CreateThread(NULL, 0, sys_msgbox_thread, params, 0, NULL))) CloseHandle(thread);
            else
            {
                free(params->title);
                free(params->content);
                free(params);
            }
        }
    }

    dialog->commands->lpVtbl->get_Size(dialog->commands, &count);
    if (count)
    {
        IUICommand *command;
        IUICommandInvokedHandler *handler = NULL;

        index = dialog->default_index < count ? dialog->default_index : 0;
        if (SUCCEEDED(dialog->commands->lpVtbl->GetAt(dialog->commands, index, &chosen)) && chosen)
        {
            command = (IUICommand *)chosen;
            TRACE("invoking command %u (%p)\n", index, command);
            if (SUCCEEDED(IUICommand_get_Invoked(command, &handler)) && handler)
            {
                IUICommandInvokedHandler_Invoke(handler, command);
                IUICommandInvokedHandler_Release(handler);
            }
        }
    }
    /* chosen (AddRef'd by GetAt, may be NULL) is handed to the async object */
    return sys_async_unknown(&IID_IAsyncOperation_IUICommand, L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Popups.IUICommand>",
                             S_OK, chosen, (void **)result);
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_get_Options(IMessageDialog *iface, MessageDialogOptions *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IMessageDialog(iface)->options;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_put_Options(IMessageDialog *iface, MessageDialogOptions value)
{
    impl_from_IMessageDialog(iface)->options = value;
    return S_OK;
}

static const IMessageDialogVtbl sys_msgdialog_vtbl =
{
    sys_msgdialog_QueryInterface,
    sys_msgdialog_AddRef,
    sys_msgdialog_Release,
    sys_msgdialog_GetIids,
    sys_msgdialog_GetRuntimeClassName,
    sys_msgdialog_GetTrustLevel,
    sys_msgdialog_get_Title,
    sys_msgdialog_put_Title,
    sys_msgdialog_get_Commands,
    sys_msgdialog_get_DefaultCommandIndex,
    sys_msgdialog_put_DefaultCommandIndex,
    sys_msgdialog_get_CancelCommandIndex,
    sys_msgdialog_put_CancelCommandIndex,
    sys_msgdialog_get_Content,
    sys_msgdialog_put_Content,
    sys_msgdialog_ShowAsync,
    sys_msgdialog_get_Options,
    sys_msgdialog_put_Options,
};

static HRESULT sys_msgdialog_create(HSTRING content, HSTRING title, IMessageDialog **out)
{
    struct sys_msgdialog *dialog;
    HRESULT hr;

    *out = NULL;
    if (!(dialog = calloc(1, sizeof(*dialog)))) return E_OUTOFMEMORY;
    dialog->IMessageDialog_iface.lpVtbl = &sys_msgdialog_vtbl;
    dialog->ref = 1;
    dialog->cancel_index = ~0u;
    if (FAILED(hr = WindowsDuplicateString(content, &dialog->content))
        || FAILED(hr = WindowsDuplicateString(title, &dialog->title))
        || FAILED(hr = sys_vector_create(&sys_vector_type_uicommand, NULL, 0, &dialog->commands)))
    {
        sys_msgdialog_destroy(dialog);
        return hr;
    }
    TRACE("%s / %s -> %p\n", debugstr_hstring(title), debugstr_hstring(content), dialog);
    *out = &dialog->IMessageDialog_iface;
    return S_OK;
}

struct sys_msgdialog_factory
{
    IActivationFactory IActivationFactory_iface;
    IMessageDialogFactory IMessageDialogFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_msgdialog_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_msgdialog_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_msgdialog_factory, IMessageDialogFactory),
};

SYS_DEFINE_FACTORY(sys_msgdialog, struct sys_msgdialog_factory, sys_msgdialog_factory_ifaces,
                   L"Windows.UI.Popups.MessageDialog", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_msgdialog_fac, IMessageDialogFactory, struct sys_msgdialog_factory)

static HRESULT STDMETHODCALLTYPE sys_msgdialog_fac_Create(IMessageDialogFactory *iface, HSTRING content, IMessageDialog **result)
{
    if (!result) return E_POINTER;
    return sys_msgdialog_create(content, NULL, result);
}
static HRESULT STDMETHODCALLTYPE sys_msgdialog_fac_CreateWithTitle(IMessageDialogFactory *iface, HSTRING content, HSTRING title,
                                                                   IMessageDialog **result)
{
    if (!result) return E_POINTER;
    return sys_msgdialog_create(content, title, result);
}

static const IMessageDialogFactoryVtbl sys_msgdialog_fac_vtbl =
{
    sys_msgdialog_fac_QueryInterface,
    sys_msgdialog_fac_AddRef,
    sys_msgdialog_fac_Release,
    sys_msgdialog_fac_GetIids,
    sys_msgdialog_fac_GetRuntimeClassName,
    sys_msgdialog_fac_GetTrustLevel,
    sys_msgdialog_fac_Create,
    sys_msgdialog_fac_CreateWithTitle,
};

static struct sys_msgdialog_factory sys_msgdialog_factory_object =
{
    { &sys_msgdialog_factory_vtbl },
    { &sys_msgdialog_fac_vtbl },
    1,
};
IActivationFactory *sys_messagedialog_factory = &sys_msgdialog_factory_object.IActivationFactory_iface;
