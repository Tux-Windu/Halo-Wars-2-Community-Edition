/* uwpshim - Windows.UI.Core.CoreCursor and its activation factory. */

#include "uwpshim_private.h"

struct corecursor
{
    ICoreCursor ICoreCursor_iface;
    LONG ref;
    CoreCursorType type;
    UINT32 id;
};

static const struct iface_entry corecursor_table[] =
{
    IFACE_ENTRY(struct corecursor, ICoreCursor),
};

static void corecursor_destroy(struct corecursor *cursor)
{
    TRACE("cursor %p\n", cursor);
    free(cursor);
}

DEFINE_PRIMARY_IINSPECTABLE(corecursor, ICoreCursor, struct corecursor, corecursor_table,
                            L"Windows.UI.Core.CoreCursor", corecursor_destroy)

static HRESULT STDMETHODCALLTYPE corecursor_get_Id(ICoreCursor *iface, UINT32 *value)
{
    struct corecursor *cursor = impl_from_ICoreCursor(iface);
    if (!value) return E_POINTER;
    *value = cursor->id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE corecursor_get_Type(ICoreCursor *iface, CoreCursorType *value)
{
    struct corecursor *cursor = impl_from_ICoreCursor(iface);
    if (!value) return E_POINTER;
    *value = cursor->type;
    return S_OK;
}

static const ICoreCursorVtbl corecursor_vtbl =
{
    corecursor_QueryInterface,
    corecursor_AddRef,
    corecursor_Release,
    corecursor_GetIids,
    corecursor_GetRuntimeClassName,
    corecursor_GetTrustLevel,
    corecursor_get_Id,
    corecursor_get_Type,
};

HRESULT corecursor_create(CoreCursorType type, UINT32 id, ICoreCursor **out)
{
    struct corecursor *cursor;

    *out = NULL;
    if (!(cursor = calloc(1, sizeof(*cursor)))) return E_OUTOFMEMORY;
    cursor->ICoreCursor_iface.lpVtbl = &corecursor_vtbl;
    cursor->ref = 1;
    cursor->type = type;
    cursor->id = id;
    TRACE("created cursor %p, type %d, id %u\n", cursor, type, id);
    *out = &cursor->ICoreCursor_iface;
    return S_OK;
}

/* Maps a CoreCursor to a Win32 system cursor. NULL means "hide". */
HCURSOR corecursor_get_hcursor(ICoreCursor *iface)
{
    CoreCursorType type;
    const WCHAR *name;

    if (!iface) return NULL;
    if (FAILED(ICoreCursor_get_Type(iface, &type))) type = CoreCursorType_Arrow;

    switch (type)
    {
    case CoreCursorType_Arrow: name = IDC_ARROW; break;
    case CoreCursorType_Cross: name = IDC_CROSS; break;
    case CoreCursorType_Hand: name = IDC_HAND; break;
    case CoreCursorType_Help: name = IDC_HELP; break;
    case CoreCursorType_IBeam: name = IDC_IBEAM; break;
    case CoreCursorType_SizeAll: name = IDC_SIZEALL; break;
    case CoreCursorType_SizeNortheastSouthwest: name = IDC_SIZENESW; break;
    case CoreCursorType_SizeNorthSouth: name = IDC_SIZENS; break;
    case CoreCursorType_SizeNorthwestSoutheast: name = IDC_SIZENWSE; break;
    case CoreCursorType_SizeWestEast: name = IDC_SIZEWE; break;
    case CoreCursorType_UniversalNo: name = IDC_NO; break;
    case CoreCursorType_UpArrow: name = IDC_UPARROW; break;
    case CoreCursorType_Wait: name = IDC_WAIT; break;
    case CoreCursorType_Custom:
        FIXME("custom cursor resources are not supported, using the arrow cursor\n");
        name = IDC_ARROW;
        break;
    default:
        FIXME("cursor type %d not mapped, using the arrow cursor\n", type);
        name = IDC_ARROW;
        break;
    }
    return LoadCursorW(NULL, name);
}

/* ------------------------------------------------------------------------
 * Activation factory: IActivationFactory + ICoreCursorFactory
 * ------------------------------------------------------------------------ */
struct corecursor_factory
{
    IActivationFactory IActivationFactory_iface;
    ICoreCursorFactory ICoreCursorFactory_iface;
    LONG ref;
};

static const struct iface_entry corecursor_factory_table[] =
{
    IFACE_ENTRY(struct corecursor_factory, IActivationFactory),
    IFACE_ENTRY(struct corecursor_factory, ICoreCursorFactory),
};

DEFINE_PRIMARY_IINSPECTABLE(cursor_factory, IActivationFactory, struct corecursor_factory, corecursor_factory_table,
                            L"Windows.UI.Core.CoreCursor", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE cursor_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("CoreCursor has no default constructor, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl cursor_factory_vtbl =
{
    cursor_factory_QueryInterface,
    cursor_factory_AddRef,
    cursor_factory_Release,
    cursor_factory_GetIids,
    cursor_factory_GetRuntimeClassName,
    cursor_factory_GetTrustLevel,
    cursor_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(cursor_statics, ICoreCursorFactory, struct corecursor_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE cursor_statics_CreateCursor(ICoreCursorFactory *iface, CoreCursorType type, UINT32 id,
                                                             ICoreCursor **cursor)
{
    TRACE("type %d, id %u, cursor %p\n", type, id, cursor);
    if (!cursor) return E_POINTER;
    return corecursor_create(type, id, cursor);
}

static const ICoreCursorFactoryVtbl cursor_statics_vtbl =
{
    cursor_statics_QueryInterface,
    cursor_statics_AddRef,
    cursor_statics_Release,
    cursor_statics_GetIids,
    cursor_statics_GetRuntimeClassName,
    cursor_statics_GetTrustLevel,
    cursor_statics_CreateCursor,
};

static struct corecursor_factory corecursor_factory_object =
{
    {&cursor_factory_vtbl},
    {&cursor_statics_vtbl},
    1,
};

IActivationFactory *corecursor_factory = &corecursor_factory_object.IActivationFactory_iface;
