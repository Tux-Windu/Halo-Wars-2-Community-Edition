/* uwpshim - collections returned by the storage classes:
 *   - IVectorView<StorageFile> / <StorageFolder> / <IStorageItem> (+ IIterable / IIterator)
 *     as one generic implementation over AddRef'd items, parameterized by the
 *     instantiation's IIDs (vtable shapes are identical, see storage_private.h);
 *   - IVector<HSTRING> (+ IVectorView / IIterable / IIterator <HSTRING>) for
 *     FileIO.ReadLinesAsync, using the real typed vtables from the headers. */

#include "storage_private.h"

/* ------------------------------------------------------------------------
 * IVectorView<T*> over runtime-class / interface pointers
 * ------------------------------------------------------------------------ */
struct item_vector_info
{
    const IID *view_iid;
    const IID *iterable_iid;
    const IID *iterator_iid;
    const WCHAR *view_class;
    const WCHAR *iterator_class;
};

static const struct item_vector_info item_vector_infos[] =
{
    { &IID_IVectorView_StorageFile, &IID_IIterable_StorageFile, &IID_IIterator_StorageFile,
      L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFile>",
      L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.StorageFile>" },
    { &IID_IVectorView_StorageFolder, &IID_IIterable_StorageFolder, &IID_IIterator_StorageFolder,
      L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFolder>",
      L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.StorageFolder>" },
    { &IID_IVectorView_IStorageItem, &IID_IIterable_IStorageItem, &IID_IIterator_IStorageItem,
      L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>",
      L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.IStorageItem>" },
};

struct item_vector
{
    IVectorViewGeneric IVectorViewGeneric_iface;
    IIterableGeneric IIterableGeneric_iface;
    LONG ref;
    const struct item_vector_info *info;
    IUnknown **items;
    UINT32 count;
};

struct item_iterator
{
    IIteratorGeneric IIteratorGeneric_iface;
    LONG ref;
    struct item_vector *vector;
    UINT32 index;
};

static inline struct item_vector *impl_from_IVectorViewGeneric(IVectorViewGeneric *iface)
{
    return CONTAINING_RECORD(iface, struct item_vector, IVectorViewGeneric_iface);
}
static inline struct item_vector *impl_from_IIterableGeneric(IIterableGeneric *iface)
{
    return CONTAINING_RECORD(iface, struct item_vector, IIterableGeneric_iface);
}
static inline struct item_iterator *impl_from_IIteratorGeneric(IIteratorGeneric *iface)
{
    return CONTAINING_RECORD(iface, struct item_iterator, IIteratorGeneric_iface);
}

static void item_vector_destroy(struct item_vector *vector)
{
    UINT32 i;
    TRACE("vector %p\n", vector);
    for (i = 0; i < vector->count; i++) IUnknown_Release(vector->items[i]);
    free(vector->items);
    free(vector);
}

static HRESULT item_vector_qi(struct item_vector *vector, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, vector->info->view_iid))
        *out = &vector->IVectorViewGeneric_iface;
    else if (IsEqualGUID(iid, vector->info->iterable_iid))
        *out = &vector->IIterableGeneric_iface;
    else
    {
        TRACE("item_vector %p: %s not supported, returning E_NOINTERFACE\n", vector, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG item_vector_addref(struct item_vector *vector)
{
    return InterlockedIncrement(&vector->ref);
}

static ULONG item_vector_release(struct item_vector *vector)
{
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) item_vector_destroy(vector);
    return ref;
}

static HRESULT item_vector_get_iids(struct item_vector *vector, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = *vector->info->view_iid;
    (*iids)[1] = *vector->info->iterable_iid;
    *iid_count = 2;
    return S_OK;
}

static HRESULT trust_level(TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

/* --- IVectorView<T*> --- */
static HRESULT STDMETHODCALLTYPE ivec_QueryInterface(IVectorViewGeneric *iface, REFIID iid, void **out)
{
    return item_vector_qi(impl_from_IVectorViewGeneric(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE ivec_AddRef(IVectorViewGeneric *iface)
{
    return item_vector_addref(impl_from_IVectorViewGeneric(iface));
}
static ULONG STDMETHODCALLTYPE ivec_Release(IVectorViewGeneric *iface)
{
    return item_vector_release(impl_from_IVectorViewGeneric(iface));
}
static HRESULT STDMETHODCALLTYPE ivec_GetIids(IVectorViewGeneric *iface, ULONG *iid_count, IID **iids)
{
    return item_vector_get_iids(impl_from_IVectorViewGeneric(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE ivec_GetRuntimeClassName(IVectorViewGeneric *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_IVectorViewGeneric(iface)->info->view_class, class_name);
}
static HRESULT STDMETHODCALLTYPE ivec_GetTrustLevel(IVectorViewGeneric *iface, TrustLevel *level)
{
    return trust_level(level);
}
static HRESULT STDMETHODCALLTYPE ivec_GetAt(IVectorViewGeneric *iface, UINT32 index, IUnknown **value)
{
    struct item_vector *vector = impl_from_IVectorViewGeneric(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (index >= vector->count) return E_BOUNDS;
    *value = vector->items[index];
    IUnknown_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ivec_get_Size(IVectorViewGeneric *iface, UINT32 *value)
{
    struct item_vector *vector = impl_from_IVectorViewGeneric(iface);
    if (!value) return E_POINTER;
    *value = vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ivec_IndexOf(IVectorViewGeneric *iface, IUnknown *element, UINT32 *index, BOOLEAN *found)
{
    struct item_vector *vector = impl_from_IVectorViewGeneric(iface);
    UINT32 i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < vector->count; i++)
    {
        if (vector->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ivec_GetMany(IVectorViewGeneric *iface, UINT32 start, UINT32 size, IUnknown **items, UINT32 *count)
{
    struct item_vector *vector = impl_from_IVectorViewGeneric(iface);
    UINT32 i, n = 0;

    if (!count) return E_POINTER;
    *count = 0;
    if (start > vector->count) return E_BOUNDS;
    if (!items && size) return E_POINTER;
    for (i = start; i < vector->count && n < size; i++, n++)
    {
        items[n] = vector->items[i];
        IUnknown_AddRef(items[n]);
    }
    *count = n;
    return S_OK;
}

static const IVectorViewGenericVtbl ivec_vtbl =
{
    ivec_QueryInterface,
    ivec_AddRef,
    ivec_Release,
    ivec_GetIids,
    ivec_GetRuntimeClassName,
    ivec_GetTrustLevel,
    ivec_GetAt,
    ivec_get_Size,
    ivec_IndexOf,
    ivec_GetMany,
};

/* --- IIterator<T*> --- */
static void item_iterator_destroy(struct item_iterator *iterator)
{
    item_vector_release(iterator->vector);
    free(iterator);
}

static HRESULT STDMETHODCALLTYPE iiter_QueryInterface(IIteratorGeneric *iface, REFIID iid, void **out)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, iterator->vector->info->iterator_iid))
    {
        *out = &iterator->IIteratorGeneric_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    TRACE("item_iterator %p: %s not supported, returning E_NOINTERFACE\n", iterator, debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE iiter_AddRef(IIteratorGeneric *iface)
{
    return InterlockedIncrement(&impl_from_IIteratorGeneric(iface)->ref);
}
static ULONG STDMETHODCALLTYPE iiter_Release(IIteratorGeneric *iface)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    ULONG ref = InterlockedDecrement(&iterator->ref);
    if (!ref) item_iterator_destroy(iterator);
    return ref;
}
static HRESULT STDMETHODCALLTYPE iiter_GetIids(IIteratorGeneric *iface, ULONG *iid_count, IID **iids)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = *iterator->vector->info->iterator_iid;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE iiter_GetRuntimeClassName(IIteratorGeneric *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_IIteratorGeneric(iface)->vector->info->iterator_class, class_name);
}
static HRESULT STDMETHODCALLTYPE iiter_GetTrustLevel(IIteratorGeneric *iface, TrustLevel *level)
{
    return trust_level(level);
}
static HRESULT STDMETHODCALLTYPE iiter_get_Current(IIteratorGeneric *iface, IUnknown **value)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (iterator->index >= iterator->vector->count) return E_BOUNDS;
    *value = iterator->vector->items[iterator->index];
    IUnknown_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE iiter_get_HasCurrent(IIteratorGeneric *iface, boolean *value)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    if (!value) return E_POINTER;
    *value = iterator->index < iterator->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE iiter_MoveNext(IIteratorGeneric *iface, boolean *value)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    if (!value) return E_POINTER;
    if (iterator->index < iterator->vector->count) iterator->index++;
    *value = iterator->index < iterator->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE iiter_GetMany(IIteratorGeneric *iface, UINT32 size, IUnknown **items, UINT32 *count)
{
    struct item_iterator *iterator = impl_from_IIteratorGeneric(iface);
    UINT32 n = 0;

    if (!count) return E_POINTER;
    *count = 0;
    if (!items && size) return E_POINTER;
    while (iterator->index < iterator->vector->count && n < size)
    {
        items[n] = iterator->vector->items[iterator->index++];
        IUnknown_AddRef(items[n]);
        n++;
    }
    *count = n;
    return S_OK;
}

static const IIteratorGenericVtbl iiter_vtbl =
{
    iiter_QueryInterface,
    iiter_AddRef,
    iiter_Release,
    iiter_GetIids,
    iiter_GetRuntimeClassName,
    iiter_GetTrustLevel,
    iiter_get_Current,
    iiter_get_HasCurrent,
    iiter_MoveNext,
    iiter_GetMany,
};

/* --- IIterable<T*> --- */
static HRESULT STDMETHODCALLTYPE iiterable_QueryInterface(IIterableGeneric *iface, REFIID iid, void **out)
{
    return item_vector_qi(impl_from_IIterableGeneric(iface), iid, out);
}
static ULONG STDMETHODCALLTYPE iiterable_AddRef(IIterableGeneric *iface)
{
    return item_vector_addref(impl_from_IIterableGeneric(iface));
}
static ULONG STDMETHODCALLTYPE iiterable_Release(IIterableGeneric *iface)
{
    return item_vector_release(impl_from_IIterableGeneric(iface));
}
static HRESULT STDMETHODCALLTYPE iiterable_GetIids(IIterableGeneric *iface, ULONG *iid_count, IID **iids)
{
    return item_vector_get_iids(impl_from_IIterableGeneric(iface), iid_count, iids);
}
static HRESULT STDMETHODCALLTYPE iiterable_GetRuntimeClassName(IIterableGeneric *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(impl_from_IIterableGeneric(iface)->info->view_class, class_name);
}
static HRESULT STDMETHODCALLTYPE iiterable_GetTrustLevel(IIterableGeneric *iface, TrustLevel *level)
{
    return trust_level(level);
}
static HRESULT STDMETHODCALLTYPE iiterable_First(IIterableGeneric *iface, void **value)
{
    struct item_vector *vector = impl_from_IIterableGeneric(iface);
    struct item_iterator *iterator;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->IIteratorGeneric_iface.lpVtbl = &iiter_vtbl;
    iterator->ref = 1;
    iterator->vector = vector;
    item_vector_addref(vector);
    *value = &iterator->IIteratorGeneric_iface;
    return S_OK;
}

static const IIterableGenericVtbl iiterable_vtbl =
{
    iiterable_QueryInterface,
    iiterable_AddRef,
    iiterable_Release,
    iiterable_GetIids,
    iiterable_GetRuntimeClassName,
    iiterable_GetTrustLevel,
    iiterable_First,
};

HRESULT item_vector_create(enum item_vector_kind kind, IUnknown **items, UINT32 count, IVectorViewGeneric **out)
{
    struct item_vector *vector;
    UINT32 i;

    *out = NULL;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    if (count && !(vector->items = malloc(count * sizeof(*vector->items))))
    {
        free(vector);
        return E_OUTOFMEMORY;
    }
    vector->IVectorViewGeneric_iface.lpVtbl = &ivec_vtbl;
    vector->IIterableGeneric_iface.lpVtbl = &iiterable_vtbl;
    vector->ref = 1;
    vector->info = &item_vector_infos[kind];
    for (i = 0; i < count; i++)
    {
        vector->items[i] = items[i];
        IUnknown_AddRef(items[i]);
    }
    vector->count = count;
    TRACE("created vector %p (%ls), %u items\n", vector, vector->info->view_class, count);
    *out = &vector->IVectorViewGeneric_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * IVector<HSTRING> + IVectorView<HSTRING> + IIterable<HSTRING>
 * ------------------------------------------------------------------------ */
struct hstring_vector
{
    IVector_HSTRING IVector_HSTRING_iface;
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    LONG ref;
    HSTRING *items;
    UINT32 count, capacity;
};

struct hstring_iterator
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    LONG ref;
    struct hstring_vector *vector;
    UINT32 index;
};

static const struct iface_entry hvector_table[] =
{
    IFACE_ENTRY(struct hstring_vector, IVector_HSTRING),
    IFACE_ENTRY(struct hstring_vector, IVectorView_HSTRING),
    IFACE_ENTRY(struct hstring_vector, IIterable_HSTRING),
};

static void hvector_destroy(struct hstring_vector *vector)
{
    UINT32 i;
    TRACE("vector %p\n", vector);
    for (i = 0; i < vector->count; i++) WindowsDeleteString(vector->items[i]);
    free(vector->items);
    free(vector);
}

DEFINE_PRIMARY_IINSPECTABLE(hvector, IVector_HSTRING, struct hstring_vector, hvector_table,
                            L"Windows.Foundation.Collections.IVector`1<String>", hvector_destroy)

static HRESULT hvector_reserve(struct hstring_vector *vector, UINT32 count)
{
    HSTRING *items;
    UINT32 capacity;

    if (count <= vector->capacity) return S_OK;
    capacity = vector->capacity ? vector->capacity * 2 : 8;
    if (capacity < count) capacity = count;
    if (!(items = realloc(vector->items, capacity * sizeof(*items)))) return E_OUTOFMEMORY;
    vector->items = items;
    vector->capacity = capacity;
    return S_OK;
}

static HRESULT hvector_get_at(struct hstring_vector *vector, UINT32 index, HSTRING *value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    if (index >= vector->count) return E_BOUNDS;
    return WindowsDuplicateString(vector->items[index], value);
}

static HRESULT hvector_index_of(struct hstring_vector *vector, HSTRING element, UINT32 *index, BOOLEAN *found)
{
    UINT32 i;
    INT32 order;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < vector->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(vector->items[i], element, &order)) && !order)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT hvector_get_many(struct hstring_vector *vector, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    UINT32 i, n = 0;
    HRESULT hr;

    if (!count) return E_POINTER;
    *count = 0;
    if (start > vector->count) return E_BOUNDS;
    if (!items && size) return E_POINTER;
    for (i = start; i < vector->count && n < size; i++, n++)
    {
        if (FAILED(hr = WindowsDuplicateString(vector->items[i], &items[n])))
        {
            while (n) WindowsDeleteString(items[--n]);
            return hr;
        }
    }
    *count = n;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hvector_GetAt(IVector_HSTRING *iface, UINT32 index, HSTRING *value)
{
    return hvector_get_at(impl_from_IVector_HSTRING(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE hvector_get_Size(IVector_HSTRING *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVector_HSTRING(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_GetView(IVector_HSTRING *iface, IVectorView_HSTRING **value)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    if (!value) return E_POINTER;
    *value = &vector->IVectorView_HSTRING_iface;
    IVectorView_HSTRING_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_IndexOf(IVector_HSTRING *iface, HSTRING element, UINT32 *index, BOOLEAN *found)
{
    return hvector_index_of(impl_from_IVector_HSTRING(iface), element, index, found);
}
static HRESULT STDMETHODCALLTYPE hvector_SetAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    HSTRING copy;
    HRESULT hr;

    if (index >= vector->count) return E_BOUNDS;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    WindowsDeleteString(vector->items[index]);
    vector->items[index] = copy;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_InsertAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    HSTRING copy;
    HRESULT hr;

    if (index > vector->count) return E_BOUNDS;
    if (FAILED(hr = hvector_reserve(vector, vector->count + 1))) return hr;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    memmove(&vector->items[index + 1], &vector->items[index], (vector->count - index) * sizeof(*vector->items));
    vector->items[index] = copy;
    vector->count++;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_RemoveAt(IVector_HSTRING *iface, UINT32 index)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);

    if (index >= vector->count) return E_BOUNDS;
    WindowsDeleteString(vector->items[index]);
    memmove(&vector->items[index], &vector->items[index + 1], (vector->count - index - 1) * sizeof(*vector->items));
    vector->count--;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_Append(IVector_HSTRING *iface, HSTRING value)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    return hvector_InsertAt(iface, vector->count, value);
}
static HRESULT STDMETHODCALLTYPE hvector_RemoveAtEnd(IVector_HSTRING *iface)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    if (!vector->count) return E_BOUNDS;
    return hvector_RemoveAt(iface, vector->count - 1);
}
static HRESULT STDMETHODCALLTYPE hvector_Clear(IVector_HSTRING *iface)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    UINT32 i;
    for (i = 0; i < vector->count; i++) WindowsDeleteString(vector->items[i]);
    vector->count = 0;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hvector_GetMany(IVector_HSTRING *iface, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    return hvector_get_many(impl_from_IVector_HSTRING(iface), start, size, items, count);
}
static HRESULT STDMETHODCALLTYPE hvector_ReplaceAll(IVector_HSTRING *iface, UINT32 count, HSTRING *items)
{
    struct hstring_vector *vector = impl_from_IVector_HSTRING(iface);
    UINT32 i;
    HRESULT hr;

    if (count && !items) return E_POINTER;
    hvector_Clear(iface);
    if (FAILED(hr = hvector_reserve(vector, count))) return hr;
    for (i = 0; i < count; i++)
    {
        if (FAILED(hr = WindowsDuplicateString(items[i], &vector->items[i]))) return hr;
        vector->count++;
    }
    return S_OK;
}

static const IVector_HSTRINGVtbl hvector_vtbl =
{
    hvector_QueryInterface,
    hvector_AddRef,
    hvector_Release,
    hvector_GetIids,
    hvector_GetRuntimeClassName,
    hvector_GetTrustLevel,
    hvector_GetAt,
    hvector_get_Size,
    hvector_GetView,
    hvector_IndexOf,
    hvector_SetAt,
    hvector_InsertAt,
    hvector_RemoveAt,
    hvector_Append,
    hvector_RemoveAtEnd,
    hvector_Clear,
    hvector_GetMany,
    hvector_ReplaceAll,
};

/* --- IVectorView<HSTRING> (a live view of the vector) --- */
DEFINE_IINSPECTABLE(hview, IVectorView_HSTRING, struct hstring_vector, IVector_HSTRING_iface)

static HRESULT STDMETHODCALLTYPE hview_GetAt(IVectorView_HSTRING *iface, UINT32 index, HSTRING *value)
{
    return hvector_get_at(impl_from_IVectorView_HSTRING(iface), index, value);
}
static HRESULT STDMETHODCALLTYPE hview_get_Size(IVectorView_HSTRING *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IVectorView_HSTRING(iface)->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hview_IndexOf(IVectorView_HSTRING *iface, HSTRING element, UINT32 *index, BOOLEAN *found)
{
    return hvector_index_of(impl_from_IVectorView_HSTRING(iface), element, index, found);
}
static HRESULT STDMETHODCALLTYPE hview_GetMany(IVectorView_HSTRING *iface, UINT32 start, UINT32 size, HSTRING *items, UINT32 *count)
{
    return hvector_get_many(impl_from_IVectorView_HSTRING(iface), start, size, items, count);
}

static const IVectorView_HSTRINGVtbl hview_vtbl =
{
    hview_QueryInterface,
    hview_AddRef,
    hview_Release,
    hview_GetIids,
    hview_GetRuntimeClassName,
    hview_GetTrustLevel,
    hview_GetAt,
    hview_get_Size,
    hview_IndexOf,
    hview_GetMany,
};

/* --- IIterator<HSTRING> --- */
static const struct iface_entry hiter_table[] =
{
    IFACE_ENTRY(struct hstring_iterator, IIterator_HSTRING),
};

static void hiter_destroy(struct hstring_iterator *iterator)
{
    IVector_HSTRING_Release(&iterator->vector->IVector_HSTRING_iface);
    free(iterator);
}

DEFINE_PRIMARY_IINSPECTABLE(hiter, IIterator_HSTRING, struct hstring_iterator, hiter_table,
                            L"Windows.Foundation.Collections.IIterator`1<String>", hiter_destroy)

static HRESULT STDMETHODCALLTYPE hiter_get_Current(IIterator_HSTRING *iface, HSTRING *value)
{
    struct hstring_iterator *iterator = impl_from_IIterator_HSTRING(iface);
    return hvector_get_at(iterator->vector, iterator->index, value);
}
static HRESULT STDMETHODCALLTYPE hiter_get_HasCurrent(IIterator_HSTRING *iface, boolean *value)
{
    struct hstring_iterator *iterator = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_POINTER;
    *value = iterator->index < iterator->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hiter_MoveNext(IIterator_HSTRING *iface, boolean *value)
{
    struct hstring_iterator *iterator = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_POINTER;
    if (iterator->index < iterator->vector->count) iterator->index++;
    *value = iterator->index < iterator->vector->count;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE hiter_GetMany(IIterator_HSTRING *iface, UINT32 size, HSTRING *items, UINT32 *count)
{
    struct hstring_iterator *iterator = impl_from_IIterator_HSTRING(iface);
    HRESULT hr = hvector_get_many(iterator->vector, iterator->index, size, items, count);
    if (SUCCEEDED(hr)) iterator->index += *count;
    return hr;
}

static const IIterator_HSTRINGVtbl hiter_vtbl =
{
    hiter_QueryInterface,
    hiter_AddRef,
    hiter_Release,
    hiter_GetIids,
    hiter_GetRuntimeClassName,
    hiter_GetTrustLevel,
    hiter_get_Current,
    hiter_get_HasCurrent,
    hiter_MoveNext,
    hiter_GetMany,
};

/* --- IIterable<HSTRING> --- */
DEFINE_IINSPECTABLE(hiterable, IIterable_HSTRING, struct hstring_vector, IVector_HSTRING_iface)

static HRESULT STDMETHODCALLTYPE hiterable_First(IIterable_HSTRING *iface, IIterator_HSTRING **value)
{
    struct hstring_vector *vector = impl_from_IIterable_HSTRING(iface);
    struct hstring_iterator *iterator;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->IIterator_HSTRING_iface.lpVtbl = &hiter_vtbl;
    iterator->ref = 1;
    iterator->vector = vector;
    IVector_HSTRING_AddRef(&vector->IVector_HSTRING_iface);
    *value = &iterator->IIterator_HSTRING_iface;
    return S_OK;
}

static const IIterable_HSTRINGVtbl hiterable_vtbl =
{
    hiterable_QueryInterface,
    hiterable_AddRef,
    hiterable_Release,
    hiterable_GetIids,
    hiterable_GetRuntimeClassName,
    hiterable_GetTrustLevel,
    hiterable_First,
};

HRESULT hstring_vector_create(HSTRING *items, UINT32 count, IVector_HSTRING **out)
{
    struct hstring_vector *vector;
    HRESULT hr;

    *out = NULL;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    vector->IVector_HSTRING_iface.lpVtbl = &hvector_vtbl;
    vector->IVectorView_HSTRING_iface.lpVtbl = &hview_vtbl;
    vector->IIterable_HSTRING_iface.lpVtbl = &hiterable_vtbl;
    vector->ref = 1;
    if (FAILED(hr = hvector_ReplaceAll(&vector->IVector_HSTRING_iface, count, items)))
    {
        hvector_destroy(vector);
        return hr;
    }
    TRACE("created vector %p, %u strings\n", vector, count);
    *out = &vector->IVector_HSTRING_iface;
    return S_OK;
}
