/* uwpshim - Windows.Data.Xml.Dom.XmlDocument (+ XmlElement, XmlAttribute, XmlText,
 * XmlComment, XmlCDataSection, XmlNodeList, XmlNamedNodeMap) on top of msxml6.
 *
 * Every WinRT node is a thin wrapper around an IXMLDOMNode (DOMDocument60,
 * falling back to DOMDocument30); a new wrapper is created for every node
 * returned, so wrappers are not identity-comparable (callers must not rely on
 * pointer equality, which the WinRT contract does not promise either).
 * oleaut32 (BSTR / VARIANT helpers) is bound at run time because the shim does
 * not link against it. */

#include "system_private.h"
#include <initguid.h>     /* instantiate the msxml GUIDs here: the shim does not link libuuid */
#include <msxml2.h>
#include <roapi.h>

/* ------------------------------------------------------------------------
 * oleaut32 / PropertyValue helpers
 * ------------------------------------------------------------------------ */
static BSTR (WINAPI *p_SysAllocStringLen)(const OLECHAR *, UINT);
static void (WINAPI *p_SysFreeString)(BSTR);
static UINT (WINAPI *p_SysStringLen)(BSTR);
static HRESULT (WINAPI *p_VariantClear)(VARIANTARG *);

static BOOL sys_xml_init_oleaut(void)
{
    static HMODULE oleaut;
    if (!oleaut)
    {
        HMODULE module = LoadLibraryW(L"oleaut32.dll");
        if (!module)
        {
            ERR("cannot load oleaut32.dll\n");
            return FALSE;
        }
        p_SysAllocStringLen = (void *)GetProcAddress(module, "SysAllocStringLen");
        p_SysFreeString = (void *)GetProcAddress(module, "SysFreeString");
        p_SysStringLen = (void *)GetProcAddress(module, "SysStringLen");
        p_VariantClear = (void *)GetProcAddress(module, "VariantClear");
        if (!p_SysAllocStringLen || !p_SysFreeString || !p_SysStringLen || !p_VariantClear)
        {
            ERR("oleaut32.dll lacks the BSTR / VARIANT exports\n");
            return FALSE;
        }
        oleaut = module;
    }
    return TRUE;
}

static BSTR sys_bstr_from_hstring(HSTRING str)
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer(str, &len);
    return p_SysAllocStringLen(buf ? buf : L"", len);
}

/* converts and frees the BSTR (NULL -> "") */
static HRESULT sys_hstring_from_bstr(BSTR bstr, HSTRING *out)
{
    HRESULT hr = WindowsCreateString(bstr ? bstr : L"", bstr ? p_SysStringLen(bstr) : 0, out);
    if (bstr) p_SysFreeString(bstr);
    return hr;
}

/* VARIANT (BSTR / NULL / EMPTY) -> HSTRING, clears the variant */
static HRESULT sys_hstring_from_variant(VARIANT *var, HSTRING *out)
{
    HRESULT hr;
    if (V_VT(var) == VT_BSTR) hr = WindowsCreateString(V_BSTR(var) ? V_BSTR(var) : L"", V_BSTR(var) ? p_SysStringLen(V_BSTR(var)) : 0, out);
    else hr = WindowsCreateString(L"", 0, out);
    p_VariantClear(var);
    return hr;
}

static IPropertyValueStatics *sys_propertyvalue_statics(void)
{
    static IPropertyValueStatics *statics;
    if (!statics)
    {
        IPropertyValueStatics *s = NULL;
        HSTRING name;
        if (SUCCEEDED(hstring_from_wide(L"Windows.Foundation.PropertyValue", &name)))
        {
            HRESULT hr = RoGetActivationFactory(name, &IID_IPropertyValueStatics, (void **)&s);
            if (FAILED(hr)) WARN("no Windows.Foundation.PropertyValue (hr %#lx)\n", (unsigned long)hr);
            WindowsDeleteString(name);
        }
        if (s && InterlockedCompareExchangePointer((void **)&statics, s, NULL)) IPropertyValueStatics_Release(s);
    }
    return statics;
}

/* boxes a string as IInspectable (PropertyValue.CreateString); NULL on failure */
static HRESULT sys_box_string(HSTRING str, IInspectable **out)
{
    IPropertyValueStatics *statics = sys_propertyvalue_statics();
    *out = NULL;
    if (!statics) return S_OK;
    return IPropertyValueStatics_CreateString(statics, str, out);
}

/* unboxes an IInspectable holding a string (PropertyValue / IStringable) */
static HRESULT sys_unbox_string(IInspectable *value, HSTRING *out)
{
    IPropertyValue *pv;
    IStringable *stringable;
    HRESULT hr;

    *out = NULL;
    if (!value) return WindowsCreateString(L"", 0, out);
    if (SUCCEEDED(IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&pv)))
    {
        hr = IPropertyValue_GetString(pv, out);
        IPropertyValue_Release(pv);
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface(value, &IID_IStringable, (void **)&stringable)))
    {
        hr = IStringable_ToString(stringable, out);
        IStringable_Release(stringable);
        return hr;
    }
    return E_INVALIDARG;
}

/* ------------------------------------------------------------------------
 * Node wrapper
 * ------------------------------------------------------------------------ */
struct sys_xmlnode
{
    IXmlNode IXmlNode_iface;
    IXmlNodeSerializer IXmlNodeSerializer_iface;
    IXmlNodeSelector IXmlNodeSelector_iface;
    IXmlElement IXmlElement_iface;
    IXmlAttribute IXmlAttribute_iface;
    IXmlText IXmlText_iface;
    IXmlCharacterData IXmlCharacterData_iface;
    IXmlComment IXmlComment_iface;
    IXmlCDataSection IXmlCDataSection_iface;
    IXmlDocument IXmlDocument_iface;
    IXmlDocumentIO IXmlDocumentIO_iface;
    LONG ref;
    NodeType type;
    IXMLDOMNode *node;
    IXMLDOMDocument2 *doc; /* documents only */
};

static const IXmlNodeVtbl sys_xmlnode_vtbl;
static const IXmlNodeSerializerVtbl sys_xmlser_vtbl;
static const IXmlNodeSelectorVtbl sys_xmlsel_vtbl;
static const IXmlElementVtbl sys_xmlelem_vtbl;
static const IXmlAttributeVtbl sys_xmlattr_vtbl;
static const IXmlTextVtbl sys_xmltext_vtbl;
static const IXmlCharacterDataVtbl sys_xmlchar_vtbl;
static const IXmlCommentVtbl sys_xmlcomment_vtbl;
static const IXmlCDataSectionVtbl sys_xmlcdata_vtbl;
static const IXmlDocumentVtbl sys_xmldoc_vtbl;
static const IXmlDocumentIOVtbl sys_xmldocio_vtbl;

/* which interfaces each node type exposes */
#define XT(t) (1u << (t))
static const struct
{
    const IID *iid;
    size_t offset;
    unsigned int types;
}
sys_xmlnode_qi_table[] =
{
    { &IID_IXmlNode, offsetof(struct sys_xmlnode, IXmlNode_iface), ~0u },
    { &IID_IXmlNodeSerializer, offsetof(struct sys_xmlnode, IXmlNodeSerializer_iface), ~0u },
    { &IID_IXmlNodeSelector, offsetof(struct sys_xmlnode, IXmlNodeSelector_iface), ~0u },
    { &IID_IXmlElement, offsetof(struct sys_xmlnode, IXmlElement_iface), XT(NodeType_ElementNode) },
    { &IID_IXmlAttribute, offsetof(struct sys_xmlnode, IXmlAttribute_iface), XT(NodeType_AttributeNode) },
    { &IID_IXmlText, offsetof(struct sys_xmlnode, IXmlText_iface), XT(NodeType_TextNode) | XT(NodeType_DataSectionNode) },
    { &IID_IXmlCharacterData, offsetof(struct sys_xmlnode, IXmlCharacterData_iface),
      XT(NodeType_TextNode) | XT(NodeType_DataSectionNode) | XT(NodeType_CommentNode) },
    { &IID_IXmlComment, offsetof(struct sys_xmlnode, IXmlComment_iface), XT(NodeType_CommentNode) },
    { &IID_IXmlCDataSection, offsetof(struct sys_xmlnode, IXmlCDataSection_iface), XT(NodeType_DataSectionNode) },
    { &IID_IXmlDocument, offsetof(struct sys_xmlnode, IXmlDocument_iface), XT(NodeType_DocumentNode) },
    { &IID_IXmlDocumentIO, offsetof(struct sys_xmlnode, IXmlDocumentIO_iface), XT(NodeType_DocumentNode) },
};

static const WCHAR *sys_xmlnode_class_name(NodeType type)
{
    switch (type)
    {
    case NodeType_ElementNode: return L"Windows.Data.Xml.Dom.XmlElement";
    case NodeType_AttributeNode: return L"Windows.Data.Xml.Dom.XmlAttribute";
    case NodeType_TextNode: return L"Windows.Data.Xml.Dom.XmlText";
    case NodeType_DataSectionNode: return L"Windows.Data.Xml.Dom.XmlCDataSection";
    case NodeType_CommentNode: return L"Windows.Data.Xml.Dom.XmlComment";
    case NodeType_DocumentNode: return L"Windows.Data.Xml.Dom.XmlDocument";
    case NodeType_ProcessingInstructionNode: return L"Windows.Data.Xml.Dom.XmlProcessingInstruction";
    case NodeType_DocumentTypeNode: return L"Windows.Data.Xml.Dom.XmlDocumentType";
    case NodeType_DocumentFragmentNode: return L"Windows.Data.Xml.Dom.XmlDocumentFragment";
    case NodeType_EntityReferenceNode: return L"Windows.Data.Xml.Dom.XmlEntityReference";
    default: return L"Windows.Data.Xml.Dom.IXmlNode";
    }
}

static inline struct sys_xmlnode *impl_from_IXmlNode(IXmlNode *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmlnode, IXmlNode_iface);
}

static void sys_xmlnode_destroy(struct sys_xmlnode *node)
{
    if (node->doc) IXMLDOMDocument2_Release(node->doc);
    if (node->node) IXMLDOMNode_Release(node->node);
    free(node);
}

static HRESULT STDMETHODCALLTYPE sys_xmlnode_QueryInterface(IXmlNode *iface, REFIID iid, void **out)
{
    struct sys_xmlnode *node = impl_from_IXmlNode(iface);
    size_t i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = node->type == NodeType_DocumentNode ? (void *)&node->IXmlDocument_iface : (void *)&node->IXmlNode_iface;
    else
    {
        for (i = 0; i < ARRAY_SIZE(sys_xmlnode_qi_table); i++)
        {
            if (IsEqualGUID(iid, sys_xmlnode_qi_table[i].iid) && (sys_xmlnode_qi_table[i].types & XT(node->type)))
            {
                *out = (char *)node + sys_xmlnode_qi_table[i].offset;
                break;
            }
        }
    }
    if (!*out)
    {
        TRACE("xmlnode (type %d): %s not supported, returning E_NOINTERFACE\n", node->type, debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG STDMETHODCALLTYPE sys_xmlnode_AddRef(IXmlNode *iface)
{
    return InterlockedIncrement(&impl_from_IXmlNode(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_xmlnode_Release(IXmlNode *iface)
{
    struct sys_xmlnode *node = impl_from_IXmlNode(iface);
    ULONG ref = InterlockedDecrement(&node->ref);
    if (!ref) sys_xmlnode_destroy(node);
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_GetIids(IXmlNode *iface, ULONG *iid_count, IID **iids)
{
    struct sys_xmlnode *node = impl_from_IXmlNode(iface);
    size_t i;
    ULONG n = 0;

    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(ARRAY_SIZE(sys_xmlnode_qi_table) * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    for (i = 0; i < ARRAY_SIZE(sys_xmlnode_qi_table); i++)
        if (sys_xmlnode_qi_table[i].types & XT(node->type)) (*iids)[n++] = *sys_xmlnode_qi_table[i].iid;
    *iid_count = n;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_GetRuntimeClassName(IXmlNode *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(sys_xmlnode_class_name(impl_from_IXmlNode(iface)->type), class_name);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_GetTrustLevel(IXmlNode *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

/* Wraps an IXMLDOMNode (takes over the reference); NULL node -> NULL wrapper, S_OK. */
static HRESULT sys_xml_wrap(IXMLDOMNode *dom_node, struct sys_xmlnode **out)
{
    struct sys_xmlnode *node;
    DOMNodeType type = NODE_INVALID;

    *out = NULL;
    if (!dom_node) return S_OK;
    if (!(node = calloc(1, sizeof(*node))))
    {
        IXMLDOMNode_Release(dom_node);
        return E_OUTOFMEMORY;
    }
    node->IXmlNode_iface.lpVtbl = &sys_xmlnode_vtbl;
    node->IXmlNodeSerializer_iface.lpVtbl = &sys_xmlser_vtbl;
    node->IXmlNodeSelector_iface.lpVtbl = &sys_xmlsel_vtbl;
    node->IXmlElement_iface.lpVtbl = &sys_xmlelem_vtbl;
    node->IXmlAttribute_iface.lpVtbl = &sys_xmlattr_vtbl;
    node->IXmlText_iface.lpVtbl = &sys_xmltext_vtbl;
    node->IXmlCharacterData_iface.lpVtbl = &sys_xmlchar_vtbl;
    node->IXmlComment_iface.lpVtbl = &sys_xmlcomment_vtbl;
    node->IXmlCDataSection_iface.lpVtbl = &sys_xmlcdata_vtbl;
    node->IXmlDocument_iface.lpVtbl = &sys_xmldoc_vtbl;
    node->IXmlDocumentIO_iface.lpVtbl = &sys_xmldocio_vtbl;
    node->ref = 1;
    node->node = dom_node;
    IXMLDOMNode_get_nodeType(dom_node, &type);
    node->type = (NodeType)type;
    if (type == NODE_DOCUMENT) IXMLDOMNode_QueryInterface(dom_node, &IID_IXMLDOMDocument2, (void **)&node->doc);
    *out = node;
    return S_OK;
}

/* Wraps and returns the requested interface of the wrapper (NULL for a NULL node). */
static HRESULT sys_xml_wrap_as(IXMLDOMNode *dom_node, REFIID iid, void **out)
{
    struct sys_xmlnode *node;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = sys_xml_wrap(dom_node, &node)) || !node) return hr;
    hr = IXmlNode_QueryInterface(&node->IXmlNode_iface, iid, out);
    IXmlNode_Release(&node->IXmlNode_iface);
    return hr;
}

/* IXMLDOMNode of any IXmlNode implementation of ours (not AddRef'd) */
static IXMLDOMNode *sys_xml_unwrap(IXmlNode *iface)
{
    struct sys_xmlnode *node;
    if (!iface) return NULL;
    if (FAILED(IXmlNode_QueryInterface(iface, &IID_IXmlNode, (void **)&iface))) return NULL;
    node = impl_from_IXmlNode(iface);
    IXmlNode_Release(iface);
    return node->IXmlNode_iface.lpVtbl == &sys_xmlnode_vtbl ? node->node : NULL;
}

/* ------------------------------------------------------------------------
 * Node list / named node map wrappers (IXmlNodeList / IXmlNamedNodeMap +
 * IVectorView<IXmlNode> + IIterable<IXmlNode>)
 * ------------------------------------------------------------------------ */
struct sys_xmllist
{
    IXmlNodeList IXmlNodeList_iface;
    IXmlNamedNodeMap IXmlNamedNodeMap_iface;
    IVectorView_IXmlNode IVectorView_IXmlNode_iface;
    IIterable_IXmlNode IIterable_IXmlNode_iface;
    LONG ref;
    IXMLDOMNodeList *list;      /* one of the two is set */
    IXMLDOMNamedNodeMap *map;
};

struct sys_xmliter
{
    IIterator_IXmlNode IIterator_IXmlNode_iface;
    LONG ref;
    struct sys_xmllist *list;
    UINT32 index;
};

static inline struct sys_xmllist *impl_from_IXmlNodeList(IXmlNodeList *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmllist, IXmlNodeList_iface);
}
static inline struct sys_xmllist *impl_from_IXmlNamedNodeMap(IXmlNamedNodeMap *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmllist, IXmlNamedNodeMap_iface);
}
static inline struct sys_xmllist *impl_from_IVectorView_IXmlNode(IVectorView_IXmlNode *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmllist, IVectorView_IXmlNode_iface);
}
static inline struct sys_xmllist *impl_from_IIterable_IXmlNode(IIterable_IXmlNode *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmllist, IIterable_IXmlNode_iface);
}
static inline struct sys_xmliter *impl_from_IIterator_IXmlNode(IIterator_IXmlNode *iface)
{
    return CONTAINING_RECORD(iface, struct sys_xmliter, IIterator_IXmlNode_iface);
}

static void sys_xmllist_destroy(struct sys_xmllist *list)
{
    if (list->list) IXMLDOMNodeList_Release(list->list);
    if (list->map) IXMLDOMNamedNodeMap_Release(list->map);
    free(list);
}

static HRESULT sys_xmllist_qi(struct sys_xmllist *list, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = list->map ? (void *)&list->IXmlNamedNodeMap_iface : (void *)&list->IXmlNodeList_iface;
    else if (list->list && IsEqualGUID(iid, &IID_IXmlNodeList)) *out = &list->IXmlNodeList_iface;
    else if (list->map && IsEqualGUID(iid, &IID_IXmlNamedNodeMap)) *out = &list->IXmlNamedNodeMap_iface;
    else if (IsEqualGUID(iid, &IID_IVectorView_IXmlNode)) *out = &list->IVectorView_IXmlNode_iface;
    else if (IsEqualGUID(iid, &IID_IIterable_IXmlNode)) *out = &list->IIterable_IXmlNode_iface;
    else
    {
        TRACE("xmllist: %s not supported, returning E_NOINTERFACE\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}
static ULONG sys_xmllist_addref(struct sys_xmllist *list)
{
    return InterlockedIncrement(&list->ref);
}
static ULONG sys_xmllist_release(struct sys_xmllist *list)
{
    ULONG ref = InterlockedDecrement(&list->ref);
    if (!ref) sys_xmllist_destroy(list);
    return ref;
}
static HRESULT sys_xmllist_get_iids(struct sys_xmllist *list, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(3 * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = list->map ? IID_IXmlNamedNodeMap : IID_IXmlNodeList;
    (*iids)[1] = IID_IVectorView_IXmlNode;
    (*iids)[2] = IID_IIterable_IXmlNode;
    *iid_count = 3;
    return S_OK;
}
static HRESULT sys_xmllist_class_name(struct sys_xmllist *list, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(list->map ? L"Windows.Data.Xml.Dom.XmlNamedNodeMap" : L"Windows.Data.Xml.Dom.XmlNodeList", class_name);
}
static HRESULT sys_xmllist_length(struct sys_xmllist *list, UINT32 *value)
{
    LONG length = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    hr = list->map ? IXMLDOMNamedNodeMap_get_length(list->map, &length) : IXMLDOMNodeList_get_length(list->list, &length);
    if (SUCCEEDED(hr)) *value = (UINT32)length;
    return hr;
}
static HRESULT sys_xmllist_item(struct sys_xmllist *list, UINT32 index, IXmlNode **node)
{
    IXMLDOMNode *dom_node = NULL;
    HRESULT hr;
    if (!node) return E_POINTER;
    *node = NULL;
    hr = list->map ? IXMLDOMNamedNodeMap_get_item(list->map, (LONG)index, &dom_node) : IXMLDOMNodeList_get_item(list->list, (LONG)index, &dom_node);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as(dom_node, &IID_IXmlNode, (void **)node);
}

#define SYS_XMLLIST_INSPECTABLE(pfx, iface_type)                                                                   \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)              \
    {                                                                                                             \
        return sys_xmllist_qi(impl_from_##iface_type(iface), iid, out);                                           \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                                \
    {                                                                                                             \
        return sys_xmllist_addref(impl_from_##iface_type(iface));                                                 \
    }                                                                                                             \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                               \
    {                                                                                                             \
        return sys_xmllist_release(impl_from_##iface_type(iface));                                                \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)               \
    {                                                                                                             \
        return sys_xmllist_get_iids(impl_from_##iface_type(iface), iid_count, iids);                              \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)            \
    {                                                                                                             \
        return sys_xmllist_class_name(impl_from_##iface_type(iface), class_name);                                 \
    }                                                                                                             \
    static HRESULT STDMETHODCALLTYPE pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)              \
    {                                                                                                             \
        if (!trust_level) return E_POINTER;                                                                       \
        *trust_level = BaseTrust;                                                                                 \
        return S_OK;                                                                                              \
    }

SYS_XMLLIST_INSPECTABLE(sys_xmlnodelist, IXmlNodeList)
SYS_XMLLIST_INSPECTABLE(sys_xmlnodemap, IXmlNamedNodeMap)
SYS_XMLLIST_INSPECTABLE(sys_xmlvector, IVectorView_IXmlNode)
SYS_XMLLIST_INSPECTABLE(sys_xmliterable, IIterable_IXmlNode)

static HRESULT STDMETHODCALLTYPE sys_xmlnodelist_get_Length(IXmlNodeList *iface, UINT32 *value)
{
    return sys_xmllist_length(impl_from_IXmlNodeList(iface), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodelist_Item(IXmlNodeList *iface, UINT32 index, IXmlNode **node)
{
    return sys_xmllist_item(impl_from_IXmlNodeList(iface), index, node);
}

static const IXmlNodeListVtbl sys_xmlnodelist_vtbl =
{
    sys_xmlnodelist_QueryInterface,
    sys_xmlnodelist_AddRef,
    sys_xmlnodelist_Release,
    sys_xmlnodelist_GetIids,
    sys_xmlnodelist_GetRuntimeClassName,
    sys_xmlnodelist_GetTrustLevel,
    sys_xmlnodelist_get_Length,
    sys_xmlnodelist_Item,
};

static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_get_Length(IXmlNamedNodeMap *iface, UINT32 *value)
{
    return sys_xmllist_length(impl_from_IXmlNamedNodeMap(iface), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_Item(IXmlNamedNodeMap *iface, UINT32 index, IXmlNode **node)
{
    return sys_xmllist_item(impl_from_IXmlNamedNodeMap(iface), index, node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_GetNamedItem(IXmlNamedNodeMap *iface, HSTRING name, IXmlNode **node)
{
    struct sys_xmllist *list = impl_from_IXmlNamedNodeMap(iface);
    IXMLDOMNode *dom_node = NULL;
    BSTR bname;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMNamedNodeMap_getNamedItem(list->map, bname, &dom_node);
    p_SysFreeString(bname);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as(dom_node, &IID_IXmlNode, (void **)node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_SetNamedItem(IXmlNamedNodeMap *iface, IXmlNode *node, IXmlNode **previous)
{
    struct sys_xmllist *list = impl_from_IXmlNamedNodeMap(iface);
    IXMLDOMNode *dom_node = sys_xml_unwrap(node), *prev = NULL;
    HRESULT hr;

    if (!previous) return E_POINTER;
    *previous = NULL;
    if (!dom_node) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNamedNodeMap_setNamedItem(list->map, dom_node, &prev))) return hr;
    return sys_xml_wrap_as(prev, &IID_IXmlNode, (void **)previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_RemoveNamedItem(IXmlNamedNodeMap *iface, HSTRING name, IXmlNode **previous)
{
    struct sys_xmllist *list = impl_from_IXmlNamedNodeMap(iface);
    IXMLDOMNode *prev = NULL;
    BSTR bname;
    HRESULT hr;

    if (!previous) return E_POINTER;
    *previous = NULL;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMNamedNodeMap_removeNamedItem(list->map, bname, &prev);
    p_SysFreeString(bname);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as(prev, &IID_IXmlNode, (void **)previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_GetNamedItemNS(IXmlNamedNodeMap *iface, IInspectable *ns, HSTRING name, IXmlNode **node)
{
    FIXME("namespace ignored\n");
    return sys_xmlnodemap_GetNamedItem(iface, name, node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_RemoveNamedItemNS(IXmlNamedNodeMap *iface, IInspectable *ns, HSTRING name, IXmlNode **previous)
{
    FIXME("namespace ignored\n");
    return sys_xmlnodemap_RemoveNamedItem(iface, name, previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnodemap_SetNamedItemNS(IXmlNamedNodeMap *iface, IXmlNode *node, IXmlNode **previous)
{
    return sys_xmlnodemap_SetNamedItem(iface, node, previous);
}

static const IXmlNamedNodeMapVtbl sys_xmlnodemap_vtbl =
{
    sys_xmlnodemap_QueryInterface,
    sys_xmlnodemap_AddRef,
    sys_xmlnodemap_Release,
    sys_xmlnodemap_GetIids,
    sys_xmlnodemap_GetRuntimeClassName,
    sys_xmlnodemap_GetTrustLevel,
    sys_xmlnodemap_get_Length,
    sys_xmlnodemap_Item,
    sys_xmlnodemap_GetNamedItem,
    sys_xmlnodemap_SetNamedItem,
    sys_xmlnodemap_RemoveNamedItem,
    sys_xmlnodemap_GetNamedItemNS,
    sys_xmlnodemap_RemoveNamedItemNS,
    sys_xmlnodemap_SetNamedItemNS,
};

static HRESULT STDMETHODCALLTYPE sys_xmlvector_GetAt(IVectorView_IXmlNode *iface, UINT32 index, IXmlNode **value)
{
    struct sys_xmllist *list = impl_from_IVectorView_IXmlNode(iface);
    UINT32 length;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = sys_xmllist_length(list, &length))) return hr;
    if (index >= length) return E_BOUNDS;
    return sys_xmllist_item(list, index, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlvector_get_Size(IVectorView_IXmlNode *iface, UINT32 *value)
{
    return sys_xmllist_length(impl_from_IVectorView_IXmlNode(iface), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlvector_IndexOf(IVectorView_IXmlNode *iface, IXmlNode *element, UINT32 *index, BOOLEAN *found)
{
    struct sys_xmllist *list = impl_from_IVectorView_IXmlNode(iface);
    IXMLDOMNode *wanted = sys_xml_unwrap(element);
    UINT32 i, length;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    if (!wanted || FAILED(sys_xmllist_length(list, &length))) return S_OK;
    for (i = 0; i < length; i++)
    {
        IXMLDOMNode *dom_node = NULL;
        HRESULT hr = list->map ? IXMLDOMNamedNodeMap_get_item(list->map, (LONG)i, &dom_node) : IXMLDOMNodeList_get_item(list->list, (LONG)i, &dom_node);
        if (SUCCEEDED(hr) && dom_node)
        {
            BOOL same = dom_node == wanted;
            IXMLDOMNode_Release(dom_node);
            if (same)
            {
                *index = i;
                *found = TRUE;
                break;
            }
        }
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlvector_GetMany(IVectorView_IXmlNode *iface, UINT32 start, UINT32 size, IXmlNode **items, UINT32 *count)
{
    struct sys_xmllist *list = impl_from_IVectorView_IXmlNode(iface);
    UINT32 length, n = 0;
    HRESULT hr;

    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    if (FAILED(hr = sys_xmllist_length(list, &length))) return hr;
    if (start > length) return E_BOUNDS;
    while (start + n < length && n < size)
    {
        if (FAILED(sys_xmllist_item(list, start + n, &items[n]))) break;
        n++;
    }
    *count = n;
    return S_OK;
}

static const IVectorView_IXmlNodeVtbl sys_xmlvector_vtbl =
{
    sys_xmlvector_QueryInterface,
    sys_xmlvector_AddRef,
    sys_xmlvector_Release,
    sys_xmlvector_GetIids,
    sys_xmlvector_GetRuntimeClassName,
    sys_xmlvector_GetTrustLevel,
    sys_xmlvector_GetAt,
    sys_xmlvector_get_Size,
    sys_xmlvector_IndexOf,
    sys_xmlvector_GetMany,
};

/* --- IIterator<IXmlNode> --- */
static HRESULT STDMETHODCALLTYPE sys_xmliter_QueryInterface(IIterator_IXmlNode *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IIterator_IXmlNode))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE sys_xmliter_AddRef(IIterator_IXmlNode *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_IXmlNode(iface)->ref);
}
static ULONG STDMETHODCALLTYPE sys_xmliter_Release(IIterator_IXmlNode *iface)
{
    struct sys_xmliter *iter = impl_from_IIterator_IXmlNode(iface);
    ULONG ref = InterlockedDecrement(&iter->ref);
    if (!ref)
    {
        sys_xmllist_release(iter->list);
        free(iter);
    }
    return ref;
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_GetIids(IIterator_IXmlNode *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IIterator_IXmlNode;
    *iid_count = 1;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_GetRuntimeClassName(IIterator_IXmlNode *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return hstring_from_wide(L"Windows.Foundation.Collections.IIterator`1<Windows.Data.Xml.Dom.IXmlNode>", class_name);
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_GetTrustLevel(IIterator_IXmlNode *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_get_Current(IIterator_IXmlNode *iface, IXmlNode **value)
{
    struct sys_xmliter *iter = impl_from_IIterator_IXmlNode(iface);
    return sys_xmlvector_GetAt(&iter->list->IVectorView_IXmlNode_iface, iter->index, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_get_HasCurrent(IIterator_IXmlNode *iface, boolean *value)
{
    struct sys_xmliter *iter = impl_from_IIterator_IXmlNode(iface);
    UINT32 length = 0;
    if (!value) return E_POINTER;
    sys_xmllist_length(iter->list, &length);
    *value = iter->index < length;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_MoveNext(IIterator_IXmlNode *iface, boolean *value)
{
    struct sys_xmliter *iter = impl_from_IIterator_IXmlNode(iface);
    UINT32 length = 0;
    if (!value) return E_POINTER;
    sys_xmllist_length(iter->list, &length);
    if (iter->index < length) iter->index++;
    *value = iter->index < length;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmliter_GetMany(IIterator_IXmlNode *iface, UINT32 size, IXmlNode **items, UINT32 *count)
{
    struct sys_xmliter *iter = impl_from_IIterator_IXmlNode(iface);
    HRESULT hr = sys_xmlvector_GetMany(&iter->list->IVectorView_IXmlNode_iface, iter->index, size, items, count);
    if (SUCCEEDED(hr)) iter->index += *count;
    return hr;
}

static const IIterator_IXmlNodeVtbl sys_xmliter_vtbl =
{
    sys_xmliter_QueryInterface,
    sys_xmliter_AddRef,
    sys_xmliter_Release,
    sys_xmliter_GetIids,
    sys_xmliter_GetRuntimeClassName,
    sys_xmliter_GetTrustLevel,
    sys_xmliter_get_Current,
    sys_xmliter_get_HasCurrent,
    sys_xmliter_MoveNext,
    sys_xmliter_GetMany,
};

static HRESULT STDMETHODCALLTYPE sys_xmliterable_First(IIterable_IXmlNode *iface, IIterator_IXmlNode **value)
{
    struct sys_xmllist *list = impl_from_IIterable_IXmlNode(iface);
    struct sys_xmliter *iter;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_IXmlNode_iface.lpVtbl = &sys_xmliter_vtbl;
    iter->ref = 1;
    iter->list = list;
    sys_xmllist_addref(list);
    *value = &iter->IIterator_IXmlNode_iface;
    return S_OK;
}

static const IIterable_IXmlNodeVtbl sys_xmliterable_vtbl =
{
    sys_xmliterable_QueryInterface,
    sys_xmliterable_AddRef,
    sys_xmliterable_Release,
    sys_xmliterable_GetIids,
    sys_xmliterable_GetRuntimeClassName,
    sys_xmliterable_GetTrustLevel,
    sys_xmliterable_First,
};

/* takes over the references */
static HRESULT sys_xmllist_create(IXMLDOMNodeList *dom_list, IXMLDOMNamedNodeMap *dom_map, struct sys_xmllist **out)
{
    struct sys_xmllist *list;

    *out = NULL;
    if (!(list = calloc(1, sizeof(*list))))
    {
        if (dom_list) IXMLDOMNodeList_Release(dom_list);
        if (dom_map) IXMLDOMNamedNodeMap_Release(dom_map);
        return E_OUTOFMEMORY;
    }
    list->IXmlNodeList_iface.lpVtbl = &sys_xmlnodelist_vtbl;
    list->IXmlNamedNodeMap_iface.lpVtbl = &sys_xmlnodemap_vtbl;
    list->IVectorView_IXmlNode_iface.lpVtbl = &sys_xmlvector_vtbl;
    list->IIterable_IXmlNode_iface.lpVtbl = &sys_xmliterable_vtbl;
    list->ref = 1;
    list->list = dom_list;
    list->map = dom_map;
    *out = list;
    return S_OK;
}

static HRESULT sys_xml_wrap_list(IXMLDOMNodeList *dom_list, IXmlNodeList **out)
{
    struct sys_xmllist *list;
    HRESULT hr;
    *out = NULL;
    if (!dom_list) return S_OK;
    if (FAILED(hr = sys_xmllist_create(dom_list, NULL, &list))) return hr;
    *out = &list->IXmlNodeList_iface;
    return S_OK;
}

static HRESULT sys_xml_wrap_map(IXMLDOMNamedNodeMap *dom_map, IXmlNamedNodeMap **out)
{
    struct sys_xmllist *list;
    HRESULT hr;
    *out = NULL;
    if (!dom_map) return S_OK;
    if (FAILED(hr = sys_xmllist_create(NULL, dom_map, &list))) return hr;
    *out = &list->IXmlNamedNodeMap_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * IXmlNode
 * ------------------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_NodeValue(IXmlNode *iface, IInspectable **value)
{
    struct sys_xmlnode *node = impl_from_IXmlNode(iface);
    VARIANT var;
    HSTRING str;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    V_VT(&var) = VT_EMPTY;
    if (FAILED(hr = IXMLDOMNode_get_nodeValue(node->node, &var))) return hr;
    if (V_VT(&var) != VT_BSTR)
    {
        p_VariantClear(&var);
        return S_OK; /* NULL for nodes without a value */
    }
    if (FAILED(hr = sys_hstring_from_variant(&var, &str))) return hr;
    hr = sys_box_string(str, value);
    WindowsDeleteString(str);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_put_NodeValue(IXmlNode *iface, IInspectable *value)
{
    struct sys_xmlnode *node = impl_from_IXmlNode(iface);
    VARIANT var;
    HSTRING str;
    HRESULT hr;

    if (FAILED(hr = sys_unbox_string(value, &str))) return hr;
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = sys_bstr_from_hstring(str);
    WindowsDeleteString(str);
    hr = IXMLDOMNode_put_nodeValue(node->node, var);
    p_VariantClear(&var);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_NodeType(IXmlNode *iface, NodeType *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IXmlNode(iface)->type;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_NodeName(IXmlNode *iface, HSTRING *value)
{
    BSTR name = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_get_nodeName(impl_from_IXmlNode(iface)->node, &name))) return hr;
    return sys_hstring_from_bstr(name, value);
}
#define SYS_XMLNODE_RELATED(name, method)                                                              \
    static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_##name(IXmlNode *iface, IXmlNode **value)         \
    {                                                                                                  \
        IXMLDOMNode *dom_node = NULL;                                                                  \
        HRESULT hr;                                                                                    \
        if (!value) return E_POINTER;                                                                  \
        *value = NULL;                                                                                 \
        hr = IXMLDOMNode_##method(impl_from_IXmlNode(iface)->node, &dom_node);                         \
        if (hr != S_OK) return SUCCEEDED(hr) ? S_OK : hr;                                              \
        return sys_xml_wrap_as(dom_node, &IID_IXmlNode, (void **)value);                               \
    }
SYS_XMLNODE_RELATED(ParentNode, get_parentNode)
SYS_XMLNODE_RELATED(FirstChild, get_firstChild)
SYS_XMLNODE_RELATED(LastChild, get_lastChild)
SYS_XMLNODE_RELATED(PreviousSibling, get_previousSibling)
SYS_XMLNODE_RELATED(NextSibling, get_nextSibling)

static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_ChildNodes(IXmlNode *iface, IXmlNodeList **value)
{
    IXMLDOMNodeList *dom_list = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_get_childNodes(impl_from_IXmlNode(iface)->node, &dom_list))) return hr;
    return sys_xml_wrap_list(dom_list, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_Attributes(IXmlNode *iface, IXmlNamedNodeMap **value)
{
    IXMLDOMNamedNodeMap *dom_map = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_attributes(impl_from_IXmlNode(iface)->node, &dom_map);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_map(dom_map, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_HasChildNodes(IXmlNode *iface, boolean *value)
{
    VARIANT_BOOL has = VARIANT_FALSE;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = FALSE;
    hr = IXMLDOMNode_hasChildNodes(impl_from_IXmlNode(iface)->node, &has);
    if (FAILED(hr)) return hr;
    *value = has == VARIANT_TRUE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_OwnerDocument(IXmlNode *iface, IXmlDocument **value)
{
    IXMLDOMDocument *dom_doc = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_ownerDocument(impl_from_IXmlNode(iface)->node, &dom_doc);
    if (hr != S_OK) return SUCCEEDED(hr) ? S_OK : hr;
    return sys_xml_wrap_as((IXMLDOMNode *)dom_doc, &IID_IXmlDocument, (void **)value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_InsertBefore(IXmlNode *iface, IXmlNode *new_child, IXmlNode *reference, IXmlNode **inserted)
{
    IXMLDOMNode *dom_new = sys_xml_unwrap(new_child), *dom_ref = sys_xml_unwrap(reference), *result = NULL;
    VARIANT ref_var;
    HRESULT hr;

    if (!inserted) return E_POINTER;
    *inserted = NULL;
    if (!dom_new) return E_INVALIDARG;
    if (dom_ref)
    {
        V_VT(&ref_var) = VT_UNKNOWN;
        V_UNKNOWN(&ref_var) = (IUnknown *)dom_ref;
    }
    else V_VT(&ref_var) = VT_NULL;
    if (FAILED(hr = IXMLDOMNode_insertBefore(impl_from_IXmlNode(iface)->node, dom_new, ref_var, &result))) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)inserted);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_ReplaceChild(IXmlNode *iface, IXmlNode *new_child, IXmlNode *reference, IXmlNode **previous)
{
    IXMLDOMNode *dom_new = sys_xml_unwrap(new_child), *dom_ref = sys_xml_unwrap(reference), *result = NULL;
    HRESULT hr;

    if (!previous) return E_POINTER;
    *previous = NULL;
    if (!dom_new || !dom_ref) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_replaceChild(impl_from_IXmlNode(iface)->node, dom_new, dom_ref, &result))) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_RemoveChild(IXmlNode *iface, IXmlNode *child, IXmlNode **removed)
{
    IXMLDOMNode *dom_child = sys_xml_unwrap(child), *result = NULL;
    HRESULT hr;

    if (!removed) return E_POINTER;
    *removed = NULL;
    if (!dom_child) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_removeChild(impl_from_IXmlNode(iface)->node, dom_child, &result))) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)removed);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_AppendChild(IXmlNode *iface, IXmlNode *new_child, IXmlNode **appended)
{
    IXMLDOMNode *dom_new = sys_xml_unwrap(new_child), *result = NULL;
    HRESULT hr;

    if (!appended) return E_POINTER;
    *appended = NULL;
    if (!dom_new) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_appendChild(impl_from_IXmlNode(iface)->node, dom_new, &result))) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)appended);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_CloneNode(IXmlNode *iface, boolean deep, IXmlNode **new_node)
{
    IXMLDOMNode *result = NULL;
    HRESULT hr;
    if (!new_node) return E_POINTER;
    *new_node = NULL;
    if (FAILED(hr = IXMLDOMNode_cloneNode(impl_from_IXmlNode(iface)->node, deep ? VARIANT_TRUE : VARIANT_FALSE, &result))) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)new_node);
}
static HRESULT sys_xmlnode_boxed_bstr(BSTR bstr, HRESULT hr, IInspectable **value)
{
    HSTRING str;
    if (FAILED(hr)) return hr;
    if (hr != S_OK || !bstr) return S_OK; /* S_FALSE: no value */
    if (FAILED(hr = sys_hstring_from_bstr(bstr, &str))) return hr;
    hr = sys_box_string(str, value);
    WindowsDeleteString(str);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_NamespaceUri(IXmlNode *iface, IInspectable **value)
{
    BSTR bstr = NULL;
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_xmlnode_boxed_bstr(bstr, IXMLDOMNode_get_namespaceURI(impl_from_IXmlNode(iface)->node, &bstr), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_LocalName(IXmlNode *iface, IInspectable **value)
{
    BSTR bstr = NULL;
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_xmlnode_boxed_bstr(bstr, IXMLDOMNode_get_baseName(impl_from_IXmlNode(iface)->node, &bstr), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_get_Prefix(IXmlNode *iface, IInspectable **value)
{
    BSTR bstr = NULL;
    if (!value) return E_POINTER;
    *value = NULL;
    return sys_xmlnode_boxed_bstr(bstr, IXMLDOMNode_get_prefix(impl_from_IXmlNode(iface)->node, &bstr), value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_Normalize(IXmlNode *iface)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlnode_put_Prefix(IXmlNode *iface, IInspectable *value)
{
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IXmlNodeVtbl sys_xmlnode_vtbl =
{
    sys_xmlnode_QueryInterface,
    sys_xmlnode_AddRef,
    sys_xmlnode_Release,
    sys_xmlnode_GetIids,
    sys_xmlnode_GetRuntimeClassName,
    sys_xmlnode_GetTrustLevel,
    sys_xmlnode_get_NodeValue,
    sys_xmlnode_put_NodeValue,
    sys_xmlnode_get_NodeType,
    sys_xmlnode_get_NodeName,
    sys_xmlnode_get_ParentNode,
    sys_xmlnode_get_ChildNodes,
    sys_xmlnode_get_FirstChild,
    sys_xmlnode_get_LastChild,
    sys_xmlnode_get_PreviousSibling,
    sys_xmlnode_get_NextSibling,
    sys_xmlnode_get_Attributes,
    sys_xmlnode_HasChildNodes,
    sys_xmlnode_get_OwnerDocument,
    sys_xmlnode_InsertBefore,
    sys_xmlnode_ReplaceChild,
    sys_xmlnode_RemoveChild,
    sys_xmlnode_AppendChild,
    sys_xmlnode_CloneNode,
    sys_xmlnode_get_NamespaceUri,
    sys_xmlnode_get_LocalName,
    sys_xmlnode_get_Prefix,
    sys_xmlnode_Normalize,
    sys_xmlnode_put_Prefix,
};

/* secondary interfaces forward IUnknown / IInspectable to IXmlNode */
DEFINE_IINSPECTABLE(sys_xmlser, IXmlNodeSerializer, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlsel, IXmlNodeSelector, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlelem, IXmlElement, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlattr, IXmlAttribute, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmltext, IXmlText, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlchar, IXmlCharacterData, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlcomment, IXmlComment, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmlcdata, IXmlCDataSection, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmldoc, IXmlDocument, struct sys_xmlnode, IXmlNode_iface)
DEFINE_IINSPECTABLE(sys_xmldocio, IXmlDocumentIO, struct sys_xmlnode, IXmlNode_iface)

/* --- IXmlNodeSerializer --- */
static HRESULT STDMETHODCALLTYPE sys_xmlser_GetXml(IXmlNodeSerializer *iface, HSTRING *outer_xml)
{
    BSTR xml = NULL;
    HRESULT hr;
    if (!outer_xml) return E_POINTER;
    *outer_xml = NULL;
    if (FAILED(hr = IXMLDOMNode_get_xml(impl_from_IXmlNodeSerializer(iface)->node, &xml))) return hr;
    return sys_hstring_from_bstr(xml, outer_xml);
}
static HRESULT STDMETHODCALLTYPE sys_xmlser_get_InnerText(IXmlNodeSerializer *iface, HSTRING *value)
{
    BSTR text = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_get_text(impl_from_IXmlNodeSerializer(iface)->node, &text))) return hr;
    return sys_hstring_from_bstr(text, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlser_put_InnerText(IXmlNodeSerializer *iface, HSTRING value)
{
    BSTR text = sys_bstr_from_hstring(value);
    HRESULT hr = IXMLDOMNode_put_text(impl_from_IXmlNodeSerializer(iface)->node, text);
    p_SysFreeString(text);
    return hr;
}

static const IXmlNodeSerializerVtbl sys_xmlser_vtbl =
{
    sys_xmlser_QueryInterface,
    sys_xmlser_AddRef,
    sys_xmlser_Release,
    sys_xmlser_GetIids,
    sys_xmlser_GetRuntimeClassName,
    sys_xmlser_GetTrustLevel,
    sys_xmlser_GetXml,
    sys_xmlser_get_InnerText,
    sys_xmlser_put_InnerText,
};

/* --- IXmlNodeSelector --- */
static HRESULT STDMETHODCALLTYPE sys_xmlsel_SelectSingleNode(IXmlNodeSelector *iface, HSTRING xpath, IXmlNode **node)
{
    IXMLDOMNode *result = NULL;
    BSTR query;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    query = sys_bstr_from_hstring(xpath);
    hr = IXMLDOMNode_selectSingleNode(impl_from_IXmlNodeSelector(iface)->node, query, &result);
    p_SysFreeString(query);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as(result, &IID_IXmlNode, (void **)node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlsel_SelectNodes(IXmlNodeSelector *iface, HSTRING xpath, IXmlNodeList **node_list)
{
    IXMLDOMNodeList *result = NULL;
    BSTR query;
    HRESULT hr;

    if (!node_list) return E_POINTER;
    *node_list = NULL;
    query = sys_bstr_from_hstring(xpath);
    hr = IXMLDOMNode_selectNodes(impl_from_IXmlNodeSelector(iface)->node, query, &result);
    p_SysFreeString(query);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_list(result, node_list);
}
static HRESULT STDMETHODCALLTYPE sys_xmlsel_SelectSingleNodeNS(IXmlNodeSelector *iface, HSTRING xpath, IInspectable *namespaces, IXmlNode **node)
{
    FIXME("namespaces ignored\n");
    return sys_xmlsel_SelectSingleNode(iface, xpath, node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlsel_SelectNodesNS(IXmlNodeSelector *iface, HSTRING xpath, IInspectable *namespaces, IXmlNodeList **node_list)
{
    FIXME("namespaces ignored\n");
    return sys_xmlsel_SelectNodes(iface, xpath, node_list);
}

static const IXmlNodeSelectorVtbl sys_xmlsel_vtbl =
{
    sys_xmlsel_QueryInterface,
    sys_xmlsel_AddRef,
    sys_xmlsel_Release,
    sys_xmlsel_GetIids,
    sys_xmlsel_GetRuntimeClassName,
    sys_xmlsel_GetTrustLevel,
    sys_xmlsel_SelectSingleNode,
    sys_xmlsel_SelectNodes,
    sys_xmlsel_SelectSingleNodeNS,
    sys_xmlsel_SelectNodesNS,
};

/* --- IXmlElement --- */
static IXMLDOMElement *sys_xml_element(struct sys_xmlnode *node)
{
    IXMLDOMElement *element = NULL;
    IXMLDOMNode_QueryInterface(node->node, &IID_IXMLDOMElement, (void **)&element);
    return element; /* caller releases */
}

static HRESULT STDMETHODCALLTYPE sys_xmlelem_get_TagName(IXmlElement *iface, HSTRING *value)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    BSTR name = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!element) return E_NOINTERFACE;
    hr = IXMLDOMElement_get_tagName(element, &name);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_bstr(name, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_GetAttribute(IXmlElement *iface, HSTRING name, HSTRING *value)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    VARIANT var;
    BSTR bname;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!element) return E_NOINTERFACE;
    V_VT(&var) = VT_EMPTY;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMElement_getAttribute(element, bname, &var);
    p_SysFreeString(bname);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_variant(&var, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_SetAttribute(IXmlElement *iface, HSTRING name, HSTRING value)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    VARIANT var;
    BSTR bname;
    HRESULT hr;

    if (!element) return E_NOINTERFACE;
    bname = sys_bstr_from_hstring(name);
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = sys_bstr_from_hstring(value);
    hr = IXMLDOMElement_setAttribute(element, bname, var);
    p_VariantClear(&var);
    p_SysFreeString(bname);
    IXMLDOMElement_Release(element);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_RemoveAttribute(IXmlElement *iface, HSTRING name)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    BSTR bname;
    HRESULT hr;

    if (!element) return E_NOINTERFACE;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMElement_removeAttribute(element, bname);
    p_SysFreeString(bname);
    IXMLDOMElement_Release(element);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_GetAttributeNode(IXmlElement *iface, HSTRING name, IXmlAttribute **node)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    IXMLDOMAttribute *attr = NULL;
    BSTR bname;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!element) return E_NOINTERFACE;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMElement_getAttributeNode(element, bname, &attr);
    p_SysFreeString(bname);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)attr, &IID_IXmlAttribute, (void **)node);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_SetAttributeNode(IXmlElement *iface, IXmlAttribute *new_attr, IXmlAttribute **previous)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    IXMLDOMNode *dom_attr = sys_xml_unwrap((IXmlNode *)new_attr);
    IXMLDOMAttribute *attr = NULL, *prev = NULL;
    HRESULT hr;

    if (!previous) return E_POINTER;
    *previous = NULL;
    if (!element) return E_NOINTERFACE;
    if (!dom_attr || FAILED(IXMLDOMNode_QueryInterface(dom_attr, &IID_IXMLDOMAttribute, (void **)&attr)))
    {
        IXMLDOMElement_Release(element);
        return E_INVALIDARG;
    }
    hr = IXMLDOMElement_setAttributeNode(element, attr, &prev);
    IXMLDOMAttribute_Release(attr);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)prev, &IID_IXmlAttribute, (void **)previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_RemoveAttributeNode(IXmlElement *iface, IXmlAttribute *attr_node, IXmlAttribute **removed)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    IXMLDOMNode *dom_attr = sys_xml_unwrap((IXmlNode *)attr_node);
    IXMLDOMAttribute *attr = NULL, *prev = NULL;
    HRESULT hr;

    if (!removed) return E_POINTER;
    *removed = NULL;
    if (!element) return E_NOINTERFACE;
    if (!dom_attr || FAILED(IXMLDOMNode_QueryInterface(dom_attr, &IID_IXMLDOMAttribute, (void **)&attr)))
    {
        IXMLDOMElement_Release(element);
        return E_INVALIDARG;
    }
    hr = IXMLDOMElement_removeAttributeNode(element, attr, &prev);
    IXMLDOMAttribute_Release(attr);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)prev, &IID_IXmlAttribute, (void **)removed);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_GetElementsByTagName(IXmlElement *iface, HSTRING tag_name, IXmlNodeList **elements)
{
    IXMLDOMElement *element = sys_xml_element(impl_from_IXmlElement(iface));
    IXMLDOMNodeList *list = NULL;
    BSTR bname;
    HRESULT hr;

    if (!elements) return E_POINTER;
    *elements = NULL;
    if (!element) return E_NOINTERFACE;
    bname = sys_bstr_from_hstring(tag_name);
    hr = IXMLDOMElement_getElementsByTagName(element, bname, &list);
    p_SysFreeString(bname);
    IXMLDOMElement_Release(element);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_list(list, elements);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_SetAttributeNS(IXmlElement *iface, IInspectable *ns, HSTRING name, HSTRING value)
{
    FIXME("namespace ignored\n");
    return sys_xmlelem_SetAttribute(iface, name, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_GetAttributeNS(IXmlElement *iface, IInspectable *ns, HSTRING name, HSTRING *value)
{
    FIXME("namespace ignored\n");
    return sys_xmlelem_GetAttribute(iface, name, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_RemoveAttributeNS(IXmlElement *iface, IInspectable *ns, HSTRING name)
{
    FIXME("namespace ignored\n");
    return sys_xmlelem_RemoveAttribute(iface, name);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_SetAttributeNodeNS(IXmlElement *iface, IXmlAttribute *new_attr, IXmlAttribute **previous)
{
    return sys_xmlelem_SetAttributeNode(iface, new_attr, previous);
}
static HRESULT STDMETHODCALLTYPE sys_xmlelem_GetAttributeNodeNS(IXmlElement *iface, IInspectable *ns, HSTRING name, IXmlAttribute **node)
{
    FIXME("namespace ignored\n");
    return sys_xmlelem_GetAttributeNode(iface, name, node);
}

static const IXmlElementVtbl sys_xmlelem_vtbl =
{
    sys_xmlelem_QueryInterface,
    sys_xmlelem_AddRef,
    sys_xmlelem_Release,
    sys_xmlelem_GetIids,
    sys_xmlelem_GetRuntimeClassName,
    sys_xmlelem_GetTrustLevel,
    sys_xmlelem_get_TagName,
    sys_xmlelem_GetAttribute,
    sys_xmlelem_SetAttribute,
    sys_xmlelem_RemoveAttribute,
    sys_xmlelem_GetAttributeNode,
    sys_xmlelem_SetAttributeNode,
    sys_xmlelem_RemoveAttributeNode,
    sys_xmlelem_GetElementsByTagName,
    sys_xmlelem_SetAttributeNS,
    sys_xmlelem_GetAttributeNS,
    sys_xmlelem_RemoveAttributeNS,
    sys_xmlelem_SetAttributeNodeNS,
    sys_xmlelem_GetAttributeNodeNS,
};

/* --- IXmlAttribute --- */
static IXMLDOMAttribute *sys_xml_attribute(struct sys_xmlnode *node)
{
    IXMLDOMAttribute *attr = NULL;
    IXMLDOMNode_QueryInterface(node->node, &IID_IXMLDOMAttribute, (void **)&attr);
    return attr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlattr_get_Name(IXmlAttribute *iface, HSTRING *value)
{
    IXMLDOMAttribute *attr = sys_xml_attribute(impl_from_IXmlAttribute(iface));
    BSTR name = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!attr) return E_NOINTERFACE;
    hr = IXMLDOMAttribute_get_name(attr, &name);
    IXMLDOMAttribute_Release(attr);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_bstr(name, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlattr_get_Specified(IXmlAttribute *iface, boolean *value)
{
    VARIANT_BOOL specified = VARIANT_TRUE;
    if (!value) return E_POINTER;
    IXMLDOMNode_get_specified(impl_from_IXmlAttribute(iface)->node, &specified);
    *value = specified == VARIANT_TRUE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmlattr_get_Value(IXmlAttribute *iface, HSTRING *value)
{
    IXMLDOMAttribute *attr = sys_xml_attribute(impl_from_IXmlAttribute(iface));
    VARIANT var;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!attr) return E_NOINTERFACE;
    V_VT(&var) = VT_EMPTY;
    hr = IXMLDOMAttribute_get_value(attr, &var);
    IXMLDOMAttribute_Release(attr);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_variant(&var, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlattr_put_Value(IXmlAttribute *iface, HSTRING value)
{
    IXMLDOMAttribute *attr = sys_xml_attribute(impl_from_IXmlAttribute(iface));
    VARIANT var;
    HRESULT hr;
    if (!attr) return E_NOINTERFACE;
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = sys_bstr_from_hstring(value);
    hr = IXMLDOMAttribute_put_value(attr, var);
    p_VariantClear(&var);
    IXMLDOMAttribute_Release(attr);
    return hr;
}

static const IXmlAttributeVtbl sys_xmlattr_vtbl =
{
    sys_xmlattr_QueryInterface,
    sys_xmlattr_AddRef,
    sys_xmlattr_Release,
    sys_xmlattr_GetIids,
    sys_xmlattr_GetRuntimeClassName,
    sys_xmlattr_GetTrustLevel,
    sys_xmlattr_get_Name,
    sys_xmlattr_get_Specified,
    sys_xmlattr_get_Value,
    sys_xmlattr_put_Value,
};

/* --- IXmlText / IXmlCharacterData --- */
static IXMLDOMCharacterData *sys_xml_chardata(struct sys_xmlnode *node)
{
    IXMLDOMCharacterData *data = NULL;
    IXMLDOMNode_QueryInterface(node->node, &IID_IXMLDOMCharacterData, (void **)&data);
    return data;
}
static HRESULT STDMETHODCALLTYPE sys_xmltext_SplitText(IXmlText *iface, UINT32 offset, IXmlText **second)
{
    IXMLDOMText *text = NULL, *result = NULL;
    HRESULT hr;
    if (!second) return E_POINTER;
    *second = NULL;
    if (FAILED(IXMLDOMNode_QueryInterface(impl_from_IXmlText(iface)->node, &IID_IXMLDOMText, (void **)&text))) return E_NOINTERFACE;
    hr = IXMLDOMText_splitText(text, (LONG)offset, &result);
    IXMLDOMText_Release(text);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)result, &IID_IXmlText, (void **)second);
}

static const IXmlTextVtbl sys_xmltext_vtbl =
{
    sys_xmltext_QueryInterface,
    sys_xmltext_AddRef,
    sys_xmltext_Release,
    sys_xmltext_GetIids,
    sys_xmltext_GetRuntimeClassName,
    sys_xmltext_GetTrustLevel,
    sys_xmltext_SplitText,
};

static HRESULT STDMETHODCALLTYPE sys_xmlchar_get_Data(IXmlCharacterData *iface, HSTRING *value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!data) return E_NOINTERFACE;
    hr = IXMLDOMCharacterData_get_data(data, &text);
    IXMLDOMCharacterData_Release(data);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_bstr(text, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_put_Data(IXmlCharacterData *iface, HSTRING value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text;
    HRESULT hr;
    if (!data) return E_NOINTERFACE;
    text = sys_bstr_from_hstring(value);
    hr = IXMLDOMCharacterData_put_data(data, text);
    p_SysFreeString(text);
    IXMLDOMCharacterData_Release(data);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_get_Length(IXmlCharacterData *iface, UINT32 *value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    LONG length = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    if (!data) return E_NOINTERFACE;
    hr = IXMLDOMCharacterData_get_length(data, &length);
    IXMLDOMCharacterData_Release(data);
    *value = (UINT32)length;
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_SubstringData(IXmlCharacterData *iface, UINT32 offset, UINT32 count, HSTRING *value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!data) return E_NOINTERFACE;
    hr = IXMLDOMCharacterData_substringData(data, (LONG)offset, (LONG)count, &text);
    IXMLDOMCharacterData_Release(data);
    if (FAILED(hr)) return hr;
    return sys_hstring_from_bstr(text, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_AppendData(IXmlCharacterData *iface, HSTRING value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text;
    HRESULT hr;
    if (!data) return E_NOINTERFACE;
    text = sys_bstr_from_hstring(value);
    hr = IXMLDOMCharacterData_appendData(data, text);
    p_SysFreeString(text);
    IXMLDOMCharacterData_Release(data);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_InsertData(IXmlCharacterData *iface, UINT32 offset, HSTRING value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text;
    HRESULT hr;
    if (!data) return E_NOINTERFACE;
    text = sys_bstr_from_hstring(value);
    hr = IXMLDOMCharacterData_insertData(data, (LONG)offset, text);
    p_SysFreeString(text);
    IXMLDOMCharacterData_Release(data);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_DeleteData(IXmlCharacterData *iface, UINT32 offset, UINT32 count)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    HRESULT hr;
    if (!data) return E_NOINTERFACE;
    hr = IXMLDOMCharacterData_deleteData(data, (LONG)offset, (LONG)count);
    IXMLDOMCharacterData_Release(data);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_xmlchar_ReplaceData(IXmlCharacterData *iface, UINT32 offset, UINT32 count, HSTRING value)
{
    IXMLDOMCharacterData *data = sys_xml_chardata(impl_from_IXmlCharacterData(iface));
    BSTR text;
    HRESULT hr;
    if (!data) return E_NOINTERFACE;
    text = sys_bstr_from_hstring(value);
    hr = IXMLDOMCharacterData_replaceData(data, (LONG)offset, (LONG)count, text);
    p_SysFreeString(text);
    IXMLDOMCharacterData_Release(data);
    return hr;
}

static const IXmlCharacterDataVtbl sys_xmlchar_vtbl =
{
    sys_xmlchar_QueryInterface,
    sys_xmlchar_AddRef,
    sys_xmlchar_Release,
    sys_xmlchar_GetIids,
    sys_xmlchar_GetRuntimeClassName,
    sys_xmlchar_GetTrustLevel,
    sys_xmlchar_get_Data,
    sys_xmlchar_put_Data,
    sys_xmlchar_get_Length,
    sys_xmlchar_SubstringData,
    sys_xmlchar_AppendData,
    sys_xmlchar_InsertData,
    sys_xmlchar_DeleteData,
    sys_xmlchar_ReplaceData,
};

/* IXmlComment / IXmlCDataSection add no methods beyond IInspectable */
static const IXmlCommentVtbl sys_xmlcomment_vtbl =
{
    sys_xmlcomment_QueryInterface,
    sys_xmlcomment_AddRef,
    sys_xmlcomment_Release,
    sys_xmlcomment_GetIids,
    sys_xmlcomment_GetRuntimeClassName,
    sys_xmlcomment_GetTrustLevel,
};
static const IXmlCDataSectionVtbl sys_xmlcdata_vtbl =
{
    sys_xmlcdata_QueryInterface,
    sys_xmlcdata_AddRef,
    sys_xmlcdata_Release,
    sys_xmlcdata_GetIids,
    sys_xmlcdata_GetRuntimeClassName,
    sys_xmlcdata_GetTrustLevel,
};

/* --- IXmlDocument --- */
static HRESULT STDMETHODCALLTYPE sys_xmldoc_get_Doctype(IXmlDocument *iface, IXmlDocumentType **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_get_Implementation(IXmlDocument *iface, IXmlDomImplementation **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_get_DocumentElement(IXmlDocument *iface, IXmlElement **value)
{
    IXMLDOMElement *element = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_documentElement(impl_from_IXmlDocument(iface)->doc, &element);
    if (hr != S_OK) return SUCCEEDED(hr) ? S_OK : hr;
    return sys_xml_wrap_as((IXMLDOMNode *)element, &IID_IXmlElement, (void **)value);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateElement(IXmlDocument *iface, HSTRING tag_name, IXmlElement **new_element)
{
    IXMLDOMElement *element = NULL;
    BSTR bname;
    HRESULT hr;
    if (!new_element) return E_POINTER;
    *new_element = NULL;
    bname = sys_bstr_from_hstring(tag_name);
    hr = IXMLDOMDocument2_createElement(impl_from_IXmlDocument(iface)->doc, bname, &element);
    p_SysFreeString(bname);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)element, &IID_IXmlElement, (void **)new_element);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateDocumentFragment(IXmlDocument *iface, IXmlDocumentFragment **fragment)
{
    if (!fragment) return E_POINTER;
    *fragment = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateTextNode(IXmlDocument *iface, HSTRING data, IXmlText **new_text)
{
    IXMLDOMText *text = NULL;
    BSTR bdata;
    HRESULT hr;
    if (!new_text) return E_POINTER;
    *new_text = NULL;
    bdata = sys_bstr_from_hstring(data);
    hr = IXMLDOMDocument2_createTextNode(impl_from_IXmlDocument(iface)->doc, bdata, &text);
    p_SysFreeString(bdata);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)text, &IID_IXmlText, (void **)new_text);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateComment(IXmlDocument *iface, HSTRING data, IXmlComment **new_comment)
{
    IXMLDOMComment *comment = NULL;
    BSTR bdata;
    HRESULT hr;
    if (!new_comment) return E_POINTER;
    *new_comment = NULL;
    bdata = sys_bstr_from_hstring(data);
    hr = IXMLDOMDocument2_createComment(impl_from_IXmlDocument(iface)->doc, bdata, &comment);
    p_SysFreeString(bdata);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)comment, &IID_IXmlComment, (void **)new_comment);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateProcessingInstruction(IXmlDocument *iface, HSTRING target, HSTRING data,
                                                                        IXmlProcessingInstruction **new_pi)
{
    if (!new_pi) return E_POINTER;
    *new_pi = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateAttribute(IXmlDocument *iface, HSTRING name, IXmlAttribute **new_attribute)
{
    IXMLDOMAttribute *attr = NULL;
    BSTR bname;
    HRESULT hr;
    if (!new_attribute) return E_POINTER;
    *new_attribute = NULL;
    bname = sys_bstr_from_hstring(name);
    hr = IXMLDOMDocument2_createAttribute(impl_from_IXmlDocument(iface)->doc, bname, &attr);
    p_SysFreeString(bname);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)attr, &IID_IXmlAttribute, (void **)new_attribute);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateEntityReference(IXmlDocument *iface, HSTRING name, IXmlEntityReference **new_ref)
{
    if (!new_ref) return E_POINTER;
    *new_ref = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_GetElementsByTagName(IXmlDocument *iface, HSTRING tag_name, IXmlNodeList **elements)
{
    IXMLDOMNodeList *list = NULL;
    BSTR bname;
    HRESULT hr;
    if (!elements) return E_POINTER;
    *elements = NULL;
    bname = sys_bstr_from_hstring(tag_name);
    hr = IXMLDOMDocument2_getElementsByTagName(impl_from_IXmlDocument(iface)->doc, bname, &list);
    p_SysFreeString(bname);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_list(list, elements);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateCDataSection(IXmlDocument *iface, HSTRING data, IXmlCDataSection **new_cdata)
{
    IXMLDOMCDATASection *cdata = NULL;
    BSTR bdata;
    HRESULT hr;
    if (!new_cdata) return E_POINTER;
    *new_cdata = NULL;
    bdata = sys_bstr_from_hstring(data);
    hr = IXMLDOMDocument2_createCDATASection(impl_from_IXmlDocument(iface)->doc, bdata, &cdata);
    p_SysFreeString(bdata);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as((IXMLDOMNode *)cdata, &IID_IXmlCDataSection, (void **)new_cdata);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_get_DocumentUri(IXmlDocument *iface, HSTRING *value)
{
    BSTR url = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_url(impl_from_IXmlDocument(iface)->doc, &url);
    if (FAILED(hr)) return hstring_from_wide(L"", value);
    return sys_hstring_from_bstr(url, value);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateAttributeNS(IXmlDocument *iface, IInspectable *ns, HSTRING name, IXmlAttribute **new_attribute)
{
    FIXME("namespace ignored\n");
    return sys_xmldoc_CreateAttribute(iface, name, new_attribute);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_CreateElementNS(IXmlDocument *iface, IInspectable *ns, HSTRING name, IXmlElement **new_element)
{
    FIXME("namespace ignored\n");
    return sys_xmldoc_CreateElement(iface, name, new_element);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_GetElementById(IXmlDocument *iface, HSTRING id, IXmlElement **element)
{
    IXMLDOMNode *node = NULL;
    BSTR bid;
    HRESULT hr;
    if (!element) return E_POINTER;
    *element = NULL;
    bid = sys_bstr_from_hstring(id);
    hr = IXMLDOMDocument2_nodeFromID(impl_from_IXmlDocument(iface)->doc, bid, &node);
    p_SysFreeString(bid);
    if (FAILED(hr)) return hr;
    return sys_xml_wrap_as(node, &IID_IXmlElement, (void **)element);
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_ImportNode(IXmlDocument *iface, IXmlNode *node, boolean deep, IXmlNode **new_node)
{
    if (!new_node) return E_POINTER;
    *new_node = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IXmlDocumentVtbl sys_xmldoc_vtbl =
{
    sys_xmldoc_QueryInterface,
    sys_xmldoc_AddRef,
    sys_xmldoc_Release,
    sys_xmldoc_GetIids,
    sys_xmldoc_GetRuntimeClassName,
    sys_xmldoc_GetTrustLevel,
    sys_xmldoc_get_Doctype,
    sys_xmldoc_get_Implementation,
    sys_xmldoc_get_DocumentElement,
    sys_xmldoc_CreateElement,
    sys_xmldoc_CreateDocumentFragment,
    sys_xmldoc_CreateTextNode,
    sys_xmldoc_CreateComment,
    sys_xmldoc_CreateProcessingInstruction,
    sys_xmldoc_CreateAttribute,
    sys_xmldoc_CreateEntityReference,
    sys_xmldoc_GetElementsByTagName,
    sys_xmldoc_CreateCDataSection,
    sys_xmldoc_get_DocumentUri,
    sys_xmldoc_CreateAttributeNS,
    sys_xmldoc_CreateElementNS,
    sys_xmldoc_GetElementById,
    sys_xmldoc_ImportNode,
};

/* --- IXmlDocumentIO --- */
static HRESULT STDMETHODCALLTYPE sys_xmldocio_LoadXml(IXmlDocumentIO *iface, HSTRING xml)
{
    struct sys_xmlnode *node = impl_from_IXmlDocumentIO(iface);
    VARIANT_BOOL ok = VARIANT_FALSE;
    BSTR bxml = sys_bstr_from_hstring(xml);
    HRESULT hr;

    hr = IXMLDOMDocument2_loadXML(node->doc, bxml, &ok);
    p_SysFreeString(bxml);
    if (FAILED(hr)) return hr;
    if (ok != VARIANT_TRUE)
    {
        IXMLDOMParseError *error = NULL;
        LONG code = 0;
        if (SUCCEEDED(IXMLDOMDocument2_get_parseError(node->doc, &error)) && error)
        {
            IXMLDOMParseError_get_errorCode(error, &code);
            IXMLDOMParseError_Release(error);
        }
        WARN("loadXML failed, parse error %#lx\n", (unsigned long)code);
        return code ? (HRESULT)code : E_FAIL;
    }
    TRACE("document %p loaded (%u chars)\n", node, WindowsGetStringLen(xml));
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_xmldocio_LoadXmlWithSettings(IXmlDocumentIO *iface, HSTRING xml, IXmlLoadSettings *settings)
{
    return sys_xmldocio_LoadXml(iface, xml);
}
static HRESULT STDMETHODCALLTYPE sys_xmldocio_SaveToFileAsync(IXmlDocumentIO *iface, IStorageFile *file, IAsyncAction **action)
{
    if (!action) return E_POINTER;
    *action = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IXmlDocumentIOVtbl sys_xmldocio_vtbl =
{
    sys_xmldocio_QueryInterface,
    sys_xmldocio_AddRef,
    sys_xmldocio_Release,
    sys_xmldocio_GetIids,
    sys_xmldocio_GetRuntimeClassName,
    sys_xmldocio_GetTrustLevel,
    sys_xmldocio_LoadXml,
    sys_xmldocio_LoadXmlWithSettings,
    sys_xmldocio_SaveToFileAsync,
};

/* ------------------------------------------------------------------------
 * XmlDocument factory: IActivationFactory (default constructor) + IXmlDocumentStatics
 * ------------------------------------------------------------------------ */
static HRESULT sys_xmldoc_create(IXmlDocument **out)
{
    IXMLDOMDocument2 *doc = NULL;
    HRESULT hr, init;

    *out = NULL;
    if (!sys_xml_init_oleaut()) return E_FAIL;
    init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    hr = CoCreateInstance(&CLSID_DOMDocument60, NULL, CLSCTX_INPROC_SERVER, &IID_IXMLDOMDocument2, (void **)&doc);
    if (FAILED(hr))
    {
        WARN("DOMDocument60 unavailable (hr %#lx), trying DOMDocument30\n", (unsigned long)hr);
        hr = CoCreateInstance(&CLSID_DOMDocument30, NULL, CLSCTX_INPROC_SERVER, &IID_IXMLDOMDocument2, (void **)&doc);
    }
    if (SUCCEEDED(init)) CoUninitialize();
    if (FAILED(hr))
    {
        ERR("cannot create an msxml document (hr %#lx)\n", (unsigned long)hr);
        return hr;
    }
    IXMLDOMDocument2_put_async(doc, VARIANT_FALSE);
    IXMLDOMDocument2_put_validateOnParse(doc, VARIANT_FALSE);
    IXMLDOMDocument2_put_resolveExternals(doc, VARIANT_FALSE);
    hr = sys_xml_wrap_as((IXMLDOMNode *)doc, &IID_IXmlDocument, (void **)out);
    TRACE("-> %p\n", *out);
    return hr;
}

struct sys_xmldoc_factory
{
    IActivationFactory IActivationFactory_iface;
    IXmlDocumentStatics IXmlDocumentStatics_iface;
    LONG ref;
};

static const struct iface_entry sys_xmldoc_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_xmldoc_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_xmldoc_factory, IXmlDocumentStatics),
};

static HRESULT STDMETHODCALLTYPE sys_xmldoc_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    return sys_xmldoc_create((IXmlDocument **)instance);
}

SYS_DEFINE_FACTORY(sys_xmldoc, struct sys_xmldoc_factory, sys_xmldoc_factory_ifaces,
                   L"Windows.Data.Xml.Dom.XmlDocument", sys_xmldoc_factory_ActivateInstance)
SYS_DEFINE_STATICS(sys_xmldoc_statics, IXmlDocumentStatics, struct sys_xmldoc_factory)

static HRESULT STDMETHODCALLTYPE sys_xmldoc_statics_LoadFromUriAsync(IXmlDocumentStatics *iface, IUriRuntimeClass *uri,
                                                                     IAsyncOperation_XmlDocument **async_info)
{
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_statics_LoadFromUriWithSettingsAsync(IXmlDocumentStatics *iface, IUriRuntimeClass *uri,
                                                                                 IXmlLoadSettings *settings, IAsyncOperation_XmlDocument **async_info)
{
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_statics_LoadFromFileAsync(IXmlDocumentStatics *iface, IStorageFile *file,
                                                                      IAsyncOperation_XmlDocument **async_info)
{
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_xmldoc_statics_LoadFromFileWithSettingsAsync(IXmlDocumentStatics *iface, IStorageFile *file,
                                                                                  IXmlLoadSettings *settings, IAsyncOperation_XmlDocument **async_info)
{
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}

static const IXmlDocumentStaticsVtbl sys_xmldoc_statics_vtbl =
{
    sys_xmldoc_statics_QueryInterface,
    sys_xmldoc_statics_AddRef,
    sys_xmldoc_statics_Release,
    sys_xmldoc_statics_GetIids,
    sys_xmldoc_statics_GetRuntimeClassName,
    sys_xmldoc_statics_GetTrustLevel,
    sys_xmldoc_statics_LoadFromUriAsync,
    sys_xmldoc_statics_LoadFromUriWithSettingsAsync,
    sys_xmldoc_statics_LoadFromFileAsync,
    sys_xmldoc_statics_LoadFromFileWithSettingsAsync,
};

static struct sys_xmldoc_factory sys_xmldoc_factory_object =
{
    { &sys_xmldoc_factory_vtbl },
    { &sys_xmldoc_statics_vtbl },
    1,
};
IActivationFactory *sys_xmldocument_factory = &sys_xmldoc_factory_object.IActivationFactory_iface;
