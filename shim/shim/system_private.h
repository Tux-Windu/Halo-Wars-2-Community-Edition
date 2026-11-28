/* uwpshim - "system" class group (Windows.System.*, Windows.ApplicationModel.*,
 * Windows.Networking.*, Windows.Media.*, Windows.Devices.*, Windows.Gaming.*,
 * Windows.Foundation.Diagnostics.*, Windows.UI.Popups.*, Windows.Data.*, ...).
 *
 * Private header shared by shim/system_*.c: WinRT headers, the interfaces
 * Wine's IDLs lack (IIDs and ABI order from the windows-rs bindings, see
 * toolchain/winrs_vtbl.py and the comment on each block), the parameterized
 * interface IIDs the headers do not provide (computed with
 * toolchain/pinterface_iid.py) and the cross-module APIs of the objects.
 *
 * Wiring (done by main.c): uwpshim_system_get_factory() / uwpshim_system_classes[]
 * (see system_TESTING.md).  Nothing in this group depends on the storage group
 * except the optional, weakly linked uwpshim_storage_create_folder() used by
 * Package.InstalledLocation.
 */
#ifndef UWPSHIM_SYSTEM_PRIVATE_H
#define UWPSHIM_SYSTEM_PRIVATE_H

/* Short-name switches for the headers this group uses (they are pulled in
 * transitively by uwpshim_private.h, so they must be set before it). */
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_System_Threading
#define WIDL_using_Windows_System_Profile
#define WIDL_using_Windows_System_UserProfile
#define WIDL_using_Windows_Globalization
#define WIDL_using_Windows_Media_Devices
#define WIDL_using_Windows_Media_SpeechSynthesis
#define WIDL_using_Windows_Devices_Enumeration
#define WIDL_using_Windows_Gaming_Input
#define WIDL_using_Windows_Data_Xml_Dom
#define WIDL_using_Windows_Data_Json

#include "uwpshim_private.h"

#include <windows.storage.h>
#include <windows.storage.streams.h>
#include <windows.applicationmodel.h>
#include <windows.system.threading.h>
#include <windows.system.profile.h>
#include <windows.system.userprofile.h>
#include <windows.globalization.h>
#include <windows.media.devices.h>
#include <windows.media.speechsynthesis.h>
#include <windows.devices.enumeration.h>
#include <windows.gaming.input.h>
#include <windows.data.xml.dom.h>
#include <windows.data.json.h>

/* ------------------------------------------------------------------------
 * Windows.Storage.Streams.IBufferByteAccess {905a0fef-bc53-11df-8c49-001e4fc686da}
 * (COM interface, IUnknown-based; windows-rs Win32/System/WinRT/mod.rs).
 * Same definition as storage_private.h (selectany IID, identical layout).
 * ------------------------------------------------------------------------ */
DEFINE_GUID(IID_IBufferByteAccess, 0x905a0fef, 0xbc53, 0x11df, 0x8c,0x49, 0x00,0x1e,0x4f,0xc6,0x86,0xda);
#define IBufferByteAccess __x_ABI_CWindows_CStorage_CStreams_CIBufferByteAccess
typedef struct IBufferByteAccess IBufferByteAccess;
typedef struct IBufferByteAccessVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IBufferByteAccess *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IBufferByteAccess *This);
    ULONG (STDMETHODCALLTYPE *Release)(IBufferByteAccess *This);
    HRESULT (STDMETHODCALLTYPE *Buffer)(IBufferByteAccess *This, BYTE **value);
    END_INTERFACE
} IBufferByteAccessVtbl;
struct IBufferByteAccess
{
    CONST_VTBL IBufferByteAccessVtbl *lpVtbl;
};
#define IBufferByteAccess_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IBufferByteAccess_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IBufferByteAccess_Release(This) (This)->lpVtbl->Release(This)
#define IBufferByteAccess_Buffer(This,value) (This)->lpVtbl->Buffer(This,value)

/* ------------------------------------------------------------------------
 * Generic ABI shapes (same observation as storage_private.h): on x64 every
 * IAsyncOperation<T> has the vtable {IInspectable, put_Completed,
 * get_Completed, GetResults}, every IVectorView<T*> {IInspectable, GetAt,
 * get_Size, IndexOf, GetMany}, every IVector<T*> adds {GetView, SetAt,
 * InsertAt, RemoveAt, Append, RemoveAtEnd, Clear, ReplaceAll} after IndexOf,
 * every IIterable<T*> {IInspectable, First}, every IIterator<T*>
 * {IInspectable, get_Current, get_HasCurrent, MoveNext, GetMany}, every
 * IMapView<K,V*> {IInspectable, Lookup, get_Size, HasKey, Split} and every
 * IKeyValuePair<K,V*> {IInspectable, get_Key, get_Value}.  Pointer-sized
 * results are passed identically, so one implementation serves every
 * instantiation and the object is parameterized by the instantiation's IIDs.
 * The structs below are those shapes with IUnknown * elements.
 * ------------------------------------------------------------------------ */
typedef struct ISysAsyncOperation ISysAsyncOperation;
typedef struct ISysAsyncOperationVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysAsyncOperation *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysAsyncOperation *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysAsyncOperation *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysAsyncOperation *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysAsyncOperation *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysAsyncOperation *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *put_Completed)(ISysAsyncOperation *This, IUnknown *handler);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(ISysAsyncOperation *This, IUnknown **handler);
    HRESULT (STDMETHODCALLTYPE *GetResults)(ISysAsyncOperation *This, void *results);
    END_INTERFACE
} ISysAsyncOperationVtbl;
struct ISysAsyncOperation
{
    CONST_VTBL ISysAsyncOperationVtbl *lpVtbl;
};
/* Every AsyncOperationCompletedHandler<T> is Invoke(handler, operation, status). */
typedef struct ISysAsyncCompletedHandler ISysAsyncCompletedHandler;
typedef struct ISysAsyncCompletedHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysAsyncCompletedHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysAsyncCompletedHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysAsyncCompletedHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(ISysAsyncCompletedHandler *This, ISysAsyncOperation *operation, AsyncStatus status);
    END_INTERFACE
} ISysAsyncCompletedHandlerVtbl;
struct ISysAsyncCompletedHandler
{
    CONST_VTBL ISysAsyncCompletedHandlerVtbl *lpVtbl;
};

typedef struct ISysVector ISysVector;
typedef struct ISysVectorVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysVector *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysVector *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysVector *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysVector *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysVector *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysVector *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetAt)(ISysVector *This, UINT32 index, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_Size)(ISysVector *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *GetView)(ISysVector *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *IndexOf)(ISysVector *This, IUnknown *element, UINT32 *index, BOOLEAN *value);
    HRESULT (STDMETHODCALLTYPE *SetAt)(ISysVector *This, UINT32 index, IUnknown *value);
    HRESULT (STDMETHODCALLTYPE *InsertAt)(ISysVector *This, UINT32 index, IUnknown *value);
    HRESULT (STDMETHODCALLTYPE *RemoveAt)(ISysVector *This, UINT32 index);
    HRESULT (STDMETHODCALLTYPE *Append)(ISysVector *This, IUnknown *value);
    HRESULT (STDMETHODCALLTYPE *RemoveAtEnd)(ISysVector *This);
    HRESULT (STDMETHODCALLTYPE *Clear)(ISysVector *This);
    HRESULT (STDMETHODCALLTYPE *GetMany)(ISysVector *This, UINT32 start_index, UINT32 items_size, IUnknown **items, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *ReplaceAll)(ISysVector *This, UINT32 count, IUnknown **items);
    END_INTERFACE
} ISysVectorVtbl;
struct ISysVector
{
    CONST_VTBL ISysVectorVtbl *lpVtbl;
};
typedef struct ISysVectorView ISysVectorView;
typedef struct ISysVectorViewVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysVectorView *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysVectorView *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysVectorView *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysVectorView *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysVectorView *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysVectorView *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetAt)(ISysVectorView *This, UINT32 index, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_Size)(ISysVectorView *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *IndexOf)(ISysVectorView *This, IUnknown *element, UINT32 *index, BOOLEAN *value);
    HRESULT (STDMETHODCALLTYPE *GetMany)(ISysVectorView *This, UINT32 start_index, UINT32 items_size, IUnknown **items, UINT32 *value);
    END_INTERFACE
} ISysVectorViewVtbl;
struct ISysVectorView
{
    CONST_VTBL ISysVectorViewVtbl *lpVtbl;
};
typedef struct ISysIterable ISysIterable;
typedef struct ISysIterableVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysIterable *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysIterable *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysIterable *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysIterable *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysIterable *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysIterable *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *First)(ISysIterable *This, void **value);
    END_INTERFACE
} ISysIterableVtbl;
struct ISysIterable
{
    CONST_VTBL ISysIterableVtbl *lpVtbl;
};
typedef struct ISysIterator ISysIterator;
typedef struct ISysIteratorVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysIterator *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysIterator *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysIterator *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysIterator *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysIterator *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysIterator *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Current)(ISysIterator *This, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_HasCurrent)(ISysIterator *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *MoveNext)(ISysIterator *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *GetMany)(ISysIterator *This, UINT32 items_size, IUnknown **items, UINT32 *value);
    END_INTERFACE
} ISysIteratorVtbl;
struct ISysIterator
{
    CONST_VTBL ISysIteratorVtbl *lpVtbl;
};
typedef struct ISysMapView ISysMapView;
typedef struct ISysMapViewVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysMapView *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysMapView *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysMapView *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysMapView *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysMapView *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysMapView *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Lookup)(ISysMapView *This, HSTRING key, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_Size)(ISysMapView *This, UINT32 *size);
    HRESULT (STDMETHODCALLTYPE *HasKey)(ISysMapView *This, HSTRING key, boolean *found);
    HRESULT (STDMETHODCALLTYPE *Split)(ISysMapView *This, ISysMapView **first, ISysMapView **second);
    END_INTERFACE
} ISysMapViewVtbl;
struct ISysMapView
{
    CONST_VTBL ISysMapViewVtbl *lpVtbl;
};
typedef struct ISysKeyValuePair ISysKeyValuePair;
typedef struct ISysKeyValuePairVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysKeyValuePair *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysKeyValuePair *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysKeyValuePair *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISysKeyValuePair *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISysKeyValuePair *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISysKeyValuePair *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Key)(ISysKeyValuePair *This, HSTRING *key);
    HRESULT (STDMETHODCALLTYPE *get_Value)(ISysKeyValuePair *This, IUnknown **value);
    END_INTERFACE
} ISysKeyValuePairVtbl;
struct ISysKeyValuePair
{
    CONST_VTBL ISysKeyValuePairVtbl *lpVtbl;
};

/* Every EventHandler<T*> / TypedEventHandler<S*,T*> is Invoke(handler, sender, args). */
typedef struct ISysEventHandler ISysEventHandler;
typedef struct ISysEventHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISysEventHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISysEventHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISysEventHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(ISysEventHandler *This, IInspectable *sender, IInspectable *args);
    END_INTERFACE
} ISysEventHandlerVtbl;
struct ISysEventHandler
{
    CONST_VTBL ISysEventHandlerVtbl *lpVtbl;
};
#define ISysEventHandler_Invoke(This,sender,args) (This)->lpVtbl->Invoke(This,sender,args)

/* Instantiations used in the signatures below, typed with the generic shapes. */
typedef ISysVector IVector_IUICommand;                 /* IVector<IUICommand*> */
typedef ISysVectorView IVectorView_IUICommand;
typedef ISysAsyncOperation IAsyncOperation_IUICommand; /* IAsyncOperation<IUICommand*> */
typedef ISysAsyncOperation IAsyncOperation_ExtendedExecutionResult;
typedef ISysAsyncOperation IAsyncOperation_LaunchQuerySupportStatus;
typedef ISysAsyncOperation IAsyncOperation_INT64;
typedef ISysVectorView IVectorView_ConnectionProfile;
typedef ISysVectorView IVectorView_HostName;
typedef ISysVectorView IVectorView_GameSaveBlobInfo;
typedef ISysVectorView IVectorView_GameSaveContainerInfo;
typedef ISysMapView IMapView_HSTRING_IBuffer;

/* IObservableMap<HSTRING,HSTRING> / MapChangedEventHandler<HSTRING,HSTRING>: same
 * shapes as the <HSTRING,IInspectable*> instantiations in windows.foundation.h. */
typedef struct IObservableMap_HSTRING_HSTRING IObservableMap_HSTRING_HSTRING;
typedef struct IMapChangedEventHandler_HSTRING_HSTRING IMapChangedEventHandler_HSTRING_HSTRING;
typedef struct IMapChangedEventHandler_HSTRING_HSTRINGVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMapChangedEventHandler_HSTRING_HSTRING *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMapChangedEventHandler_HSTRING_HSTRING *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMapChangedEventHandler_HSTRING_HSTRING *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(IMapChangedEventHandler_HSTRING_HSTRING *This, IObservableMap_HSTRING_HSTRING *sender, IMapChangedEventArgs_HSTRING *args);
    END_INTERFACE
} IMapChangedEventHandler_HSTRING_HSTRINGVtbl;
struct IMapChangedEventHandler_HSTRING_HSTRING
{
    CONST_VTBL IMapChangedEventHandler_HSTRING_HSTRINGVtbl *lpVtbl;
};
#define IMapChangedEventHandler_HSTRING_HSTRING_Invoke(This,sender,args) (This)->lpVtbl->Invoke(This,sender,args)
typedef struct IObservableMap_HSTRING_HSTRINGVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IObservableMap_HSTRING_HSTRING *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IObservableMap_HSTRING_HSTRING *This);
    ULONG (STDMETHODCALLTYPE *Release)(IObservableMap_HSTRING_HSTRING *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IObservableMap_HSTRING_HSTRING *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IObservableMap_HSTRING_HSTRING *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IObservableMap_HSTRING_HSTRING *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *add_MapChanged)(IObservableMap_HSTRING_HSTRING *This, IMapChangedEventHandler_HSTRING_HSTRING *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_MapChanged)(IObservableMap_HSTRING_HSTRING *This, EventRegistrationToken token);
    END_INTERFACE
} IObservableMap_HSTRING_HSTRINGVtbl;
struct IObservableMap_HSTRING_HSTRING
{
    CONST_VTBL IObservableMap_HSTRING_HSTRINGVtbl *lpVtbl;
};
#define IObservableMap_HSTRING_HSTRING_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IObservableMap_HSTRING_HSTRING_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IObservableMap_HSTRING_HSTRING_Release(This) (This)->lpVtbl->Release(This)
#define IObservableMap_HSTRING_HSTRING_add_MapChanged(This,handler,token) (This)->lpVtbl->add_MapChanged(This,handler,token)
#define IObservableMap_HSTRING_HSTRING_remove_MapChanged(This,token) (This)->lpVtbl->remove_MapChanged(This,token)

/* ------------------------------------------------------------------------
 * Interfaces missing from Wine's IDLs (or whose IDL widl 9.0 cannot parse:
 * windows.networking*.idl).
 *
 * Generated with toolchain/winrs_vtbl.py from the windows-rs bindings
 * (crates/libs/windows/src/Windows/<ns>/mod.rs, master, copies in
 * toolchain/downloads/windows-rs/): the *_Vtbl structs there list the
 * methods in ABI order, define_interface!() carries the IIDs.  Interface
 * pointer parameters whose C type is not declared here are IUnknown * /
 * void **.  Same technique as toolchain/include/uwpshim_extra.h.
 * ------------------------------------------------------------------------ */
/* Forward declarations (the blocks below reference each other) */
#define IAsyncCausalityTracerStatics __x_ABI_CWindows_CFoundation_CDiagnostics_CIAsyncCausalityTracerStatics
#define IBackRequestedEventArgs __x_ABI_CWindows_CUI_CCore_CIBackRequestedEventArgs
#define IConnectionCost __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionCost
#define IConnectionCost2 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionCost2
#define IConnectionProfile __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile
#define IConnectionProfile2 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile2
#define IConnectionProfile3 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile3
#define IDateTimeFormatter __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatter
#define IDateTimeFormatter2 __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatter2
#define IDateTimeFormatterFactory __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatterFactory
#define IDateTimeFormatterStatics __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatterStatics
#define IExtendedExecutionRevokedEventArgs __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CIExtendedExecutionRevokedEventArgs
#define IExtendedExecutionSession __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CIExtendedExecutionSession
#define IGameSaveBlobGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobGetResult
#define IGameSaveBlobInfo __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfo
#define IGameSaveBlobInfoGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfoGetResult
#define IGameSaveBlobInfoQuery __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfoQuery
#define IGameSaveContainer __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainer
#define IGameSaveContainerInfo __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfo
#define IGameSaveContainerInfoGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfoGetResult
#define IGameSaveContainerInfoQuery __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfoQuery
#define IGameSaveOperationResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveOperationResult
#define IGameSaveProvider __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProvider
#define IGameSaveProviderGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProviderGetResult
#define IGameSaveProviderStatics __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProviderStatics
#define IHardwareIdentificationStatics __x_ABI_CWindows_CSystem_CProfile_CIHardwareIdentificationStatics
#define IHardwareToken __x_ABI_CWindows_CSystem_CProfile_CIHardwareToken
#define IHostName __x_ABI_CWindows_CNetworking_CIHostName
#define IHostNameFactory __x_ABI_CWindows_CNetworking_CIHostNameFactory
#define IHostNameStatics __x_ABI_CWindows_CNetworking_CIHostNameStatics
#define IJsonArrayStatics __x_ABI_CWindows_CData_CJson_CIJsonArrayStatics
#define IJsonObjectStatics __x_ABI_CWindows_CData_CJson_CIJsonObjectStatics
#define IJsonObjectWithDefaultValues __x_ABI_CWindows_CData_CJson_CIJsonObjectWithDefaultValues
#define IJsonValueStatics2 __x_ABI_CWindows_CData_CJson_CIJsonValueStatics2
#define ILauncherOptions __x_ABI_CWindows_CSystem_CILauncherOptions
#define ILauncherStatics __x_ABI_CWindows_CSystem_CILauncherStatics
#define ILauncherStatics2 __x_ABI_CWindows_CSystem_CILauncherStatics2
#define ILoggingActivity __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivity
#define ILoggingActivity2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivity2
#define ILoggingActivityFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivityFactory
#define ILoggingChannel __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannel
#define ILoggingChannel2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannel2
#define ILoggingChannelFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelFactory
#define ILoggingChannelFactory2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelFactory2
#define ILoggingChannelOptions __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelOptions
#define ILoggingChannelOptionsFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelOptionsFactory
#define ILoggingFields __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingFields
#define ILoggingOptions __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingOptions
#define ILoggingOptionsFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingOptionsFactory
#define ILoggingTarget __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingTarget
#define IMessageDialog __x_ABI_CWindows_CUI_CPopups_CIMessageDialog
#define IMessageDialogFactory __x_ABI_CWindows_CUI_CPopups_CIMessageDialogFactory
#define IMouseDevice __x_ABI_CWindows_CDevices_CInput_CIMouseDevice
#define IMouseDeviceStatics __x_ABI_CWindows_CDevices_CInput_CIMouseDeviceStatics
#define IMouseEventArgs __x_ABI_CWindows_CDevices_CInput_CIMouseEventArgs
#define INetworkAdapter __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkAdapter
#define INetworkInformationStatics __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkInformationStatics
#define INetworkInformationStatics2 __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkInformationStatics2
#define INetworkItem __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkItem
#define INetworkStatusChangedEventHandler __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkStatusChangedEventHandler
#define IResourceContext __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContext
#define IResourceContextStatics __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics
#define IResourceContextStatics2 __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics2
#define IResourceContextStatics3 __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics3
#define ISystemNavigationManager __x_ABI_CWindows_CUI_CCore_CISystemNavigationManager
#define ISystemNavigationManager2 __x_ABI_CWindows_CUI_CCore_CISystemNavigationManager2
#define ISystemNavigationManagerStatics __x_ABI_CWindows_CUI_CCore_CISystemNavigationManagerStatics
#define IThreadPoolTimer __x_ABI_CWindows_CSystem_CThreading_CIThreadPoolTimer
#define IThreadPoolTimerStatics __x_ABI_CWindows_CSystem_CThreading_CIThreadPoolTimerStatics
#define ITimerDestroyedHandler __x_ABI_CWindows_CSystem_CThreading_CITimerDestroyedHandler
#define ITimerElapsedHandler __x_ABI_CWindows_CSystem_CThreading_CITimerElapsedHandler
#define ITracingStatusChangedEventArgs __x_ABI_CWindows_CFoundation_CDiagnostics_CITracingStatusChangedEventArgs
#define IUICommand __x_ABI_CWindows_CUI_CPopups_CIUICommand
#define IUICommandFactory __x_ABI_CWindows_CUI_CPopups_CIUICommandFactory
#define IUICommandInvokedHandler __x_ABI_CWindows_CUI_CPopups_CIUICommandInvokedHandler
typedef struct IAsyncCausalityTracerStatics IAsyncCausalityTracerStatics;
typedef struct IBackRequestedEventArgs IBackRequestedEventArgs;
typedef struct IConnectionCost IConnectionCost;
typedef struct IConnectionCost2 IConnectionCost2;
typedef struct IConnectionProfile IConnectionProfile;
typedef struct IConnectionProfile2 IConnectionProfile2;
typedef struct IConnectionProfile3 IConnectionProfile3;
typedef struct IDateTimeFormatter IDateTimeFormatter;
typedef struct IDateTimeFormatter2 IDateTimeFormatter2;
typedef struct IDateTimeFormatterFactory IDateTimeFormatterFactory;
typedef struct IDateTimeFormatterStatics IDateTimeFormatterStatics;
typedef struct IExtendedExecutionRevokedEventArgs IExtendedExecutionRevokedEventArgs;
typedef struct IExtendedExecutionSession IExtendedExecutionSession;
typedef struct IGameSaveBlobGetResult IGameSaveBlobGetResult;
typedef struct IGameSaveBlobInfo IGameSaveBlobInfo;
typedef struct IGameSaveBlobInfoGetResult IGameSaveBlobInfoGetResult;
typedef struct IGameSaveBlobInfoQuery IGameSaveBlobInfoQuery;
typedef struct IGameSaveContainer IGameSaveContainer;
typedef struct IGameSaveContainerInfo IGameSaveContainerInfo;
typedef struct IGameSaveContainerInfoGetResult IGameSaveContainerInfoGetResult;
typedef struct IGameSaveContainerInfoQuery IGameSaveContainerInfoQuery;
typedef struct IGameSaveOperationResult IGameSaveOperationResult;
typedef struct IGameSaveProvider IGameSaveProvider;
typedef struct IGameSaveProviderGetResult IGameSaveProviderGetResult;
typedef struct IGameSaveProviderStatics IGameSaveProviderStatics;
typedef struct IHardwareIdentificationStatics IHardwareIdentificationStatics;
typedef struct IHardwareToken IHardwareToken;
typedef struct IHostName IHostName;
typedef struct IHostNameFactory IHostNameFactory;
typedef struct IHostNameStatics IHostNameStatics;
typedef struct IJsonArrayStatics IJsonArrayStatics;
typedef struct IJsonObjectStatics IJsonObjectStatics;
typedef struct IJsonObjectWithDefaultValues IJsonObjectWithDefaultValues;
typedef struct IJsonValueStatics2 IJsonValueStatics2;
typedef struct ILauncherOptions ILauncherOptions;
typedef struct ILauncherStatics ILauncherStatics;
typedef struct ILauncherStatics2 ILauncherStatics2;
typedef struct ILoggingActivity ILoggingActivity;
typedef struct ILoggingActivity2 ILoggingActivity2;
typedef struct ILoggingActivityFactory ILoggingActivityFactory;
typedef struct ILoggingChannel ILoggingChannel;
typedef struct ILoggingChannel2 ILoggingChannel2;
typedef struct ILoggingChannelFactory ILoggingChannelFactory;
typedef struct ILoggingChannelFactory2 ILoggingChannelFactory2;
typedef struct ILoggingChannelOptions ILoggingChannelOptions;
typedef struct ILoggingChannelOptionsFactory ILoggingChannelOptionsFactory;
typedef struct ILoggingFields ILoggingFields;
typedef struct ILoggingOptions ILoggingOptions;
typedef struct ILoggingOptionsFactory ILoggingOptionsFactory;
typedef struct ILoggingTarget ILoggingTarget;
typedef struct IMessageDialog IMessageDialog;
typedef struct IMessageDialogFactory IMessageDialogFactory;
typedef struct IMouseDevice IMouseDevice;
typedef struct IMouseDeviceStatics IMouseDeviceStatics;
typedef struct IMouseEventArgs IMouseEventArgs;
typedef struct INetworkAdapter INetworkAdapter;
typedef struct INetworkInformationStatics INetworkInformationStatics;
typedef struct INetworkInformationStatics2 INetworkInformationStatics2;
typedef struct INetworkItem INetworkItem;
typedef struct INetworkStatusChangedEventHandler INetworkStatusChangedEventHandler;
typedef struct IResourceContext IResourceContext;
typedef struct IResourceContextStatics IResourceContextStatics;
typedef struct IResourceContextStatics2 IResourceContextStatics2;
typedef struct IResourceContextStatics3 IResourceContextStatics3;
typedef struct ISystemNavigationManager ISystemNavigationManager;
typedef struct ISystemNavigationManager2 ISystemNavigationManager2;
typedef struct ISystemNavigationManagerStatics ISystemNavigationManagerStatics;
typedef struct IThreadPoolTimer IThreadPoolTimer;
typedef struct IThreadPoolTimerStatics IThreadPoolTimerStatics;
typedef struct ITimerDestroyedHandler ITimerDestroyedHandler;
typedef struct ITimerElapsedHandler ITimerElapsedHandler;
typedef struct ITracingStatusChangedEventArgs ITracingStatusChangedEventArgs;
typedef struct IUICommand IUICommand;
typedef struct IUICommandFactory IUICommandFactory;
typedef struct IUICommandInvokedHandler IUICommandInvokedHandler;

/* --- Windows.System.Threading (System_Threading_mod.rs) --- */
/* Windows.System.Threading.IThreadPoolTimer {594ebe78-55ea-4a88-a50d-3402ae1f9cf2} */
DEFINE_GUID(IID_IThreadPoolTimer, 0x594ebe78, 0x55ea, 0x4a88, 0xa5,0x0d, 0x34,0x02,0xae,0x1f,0x9c,0xf2);
#define IThreadPoolTimer __x_ABI_CWindows_CSystem_CThreading_CIThreadPoolTimer
typedef struct IThreadPoolTimer IThreadPoolTimer;
typedef struct IThreadPoolTimerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IThreadPoolTimer *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IThreadPoolTimer *This);
    ULONG (STDMETHODCALLTYPE *Release)(IThreadPoolTimer *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IThreadPoolTimer *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IThreadPoolTimer *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IThreadPoolTimer *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Period)(IThreadPoolTimer *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *get_Delay)(IThreadPoolTimer *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *Cancel)(IThreadPoolTimer *This);
    END_INTERFACE
} IThreadPoolTimerVtbl;
struct IThreadPoolTimer
{
    CONST_VTBL IThreadPoolTimerVtbl *lpVtbl;
};
#define IThreadPoolTimer_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IThreadPoolTimer_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IThreadPoolTimer_Release(This) (This)->lpVtbl->Release(This)
#define IThreadPoolTimer_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IThreadPoolTimer_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IThreadPoolTimer_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IThreadPoolTimer_get_Period(This,value) (This)->lpVtbl->get_Period(This,value)
#define IThreadPoolTimer_get_Delay(This,value) (This)->lpVtbl->get_Delay(This,value)
#define IThreadPoolTimer_Cancel(This) (This)->lpVtbl->Cancel(This)

/* Windows.System.Threading.IThreadPoolTimerStatics {1a8a9d02-e482-461b-b8c7-8efad1cce590} */
DEFINE_GUID(IID_IThreadPoolTimerStatics, 0x1a8a9d02, 0xe482, 0x461b, 0xb8,0xc7, 0x8e,0xfa,0xd1,0xcc,0xe5,0x90);
#define IThreadPoolTimerStatics __x_ABI_CWindows_CSystem_CThreading_CIThreadPoolTimerStatics
typedef struct IThreadPoolTimerStatics IThreadPoolTimerStatics;
typedef struct IThreadPoolTimerStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IThreadPoolTimerStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IThreadPoolTimerStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IThreadPoolTimerStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IThreadPoolTimerStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IThreadPoolTimerStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IThreadPoolTimerStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreatePeriodicTimer)(IThreadPoolTimerStatics *This, ITimerElapsedHandler *handler, TimeSpan period, IThreadPoolTimer **result);
    HRESULT (STDMETHODCALLTYPE *CreateTimer)(IThreadPoolTimerStatics *This, ITimerElapsedHandler *handler, TimeSpan delay, IThreadPoolTimer **result);
    HRESULT (STDMETHODCALLTYPE *CreatePeriodicTimerWithCompletion)(IThreadPoolTimerStatics *This, ITimerElapsedHandler *handler, TimeSpan period, ITimerDestroyedHandler *destroyed, IThreadPoolTimer **result);
    HRESULT (STDMETHODCALLTYPE *CreateTimerWithCompletion)(IThreadPoolTimerStatics *This, ITimerElapsedHandler *handler, TimeSpan delay, ITimerDestroyedHandler *destroyed, IThreadPoolTimer **result);
    END_INTERFACE
} IThreadPoolTimerStaticsVtbl;
struct IThreadPoolTimerStatics
{
    CONST_VTBL IThreadPoolTimerStaticsVtbl *lpVtbl;
};
#define IThreadPoolTimerStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IThreadPoolTimerStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IThreadPoolTimerStatics_Release(This) (This)->lpVtbl->Release(This)
#define IThreadPoolTimerStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IThreadPoolTimerStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IThreadPoolTimerStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IThreadPoolTimerStatics_CreatePeriodicTimer(This,handler,period,result) (This)->lpVtbl->CreatePeriodicTimer(This,handler,period,result)
#define IThreadPoolTimerStatics_CreateTimer(This,handler,delay,result) (This)->lpVtbl->CreateTimer(This,handler,delay,result)
#define IThreadPoolTimerStatics_CreatePeriodicTimerWithCompletion(This,handler,period,destroyed,result) (This)->lpVtbl->CreatePeriodicTimerWithCompletion(This,handler,period,destroyed,result)
#define IThreadPoolTimerStatics_CreateTimerWithCompletion(This,handler,delay,destroyed,result) (This)->lpVtbl->CreateTimerWithCompletion(This,handler,delay,destroyed,result)

/* Windows.System.Threading.TimerElapsedHandler {faaea667-fbeb-49cb-adb2-71184c556e43} */
DEFINE_GUID(IID_ITimerElapsedHandler, 0xfaaea667, 0xfbeb, 0x49cb, 0xad,0xb2, 0x71,0x18,0x4c,0x55,0x6e,0x43);
#define ITimerElapsedHandler __x_ABI_CWindows_CSystem_CThreading_CITimerElapsedHandler
typedef struct ITimerElapsedHandler ITimerElapsedHandler;
typedef struct ITimerElapsedHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ITimerElapsedHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ITimerElapsedHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(ITimerElapsedHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(ITimerElapsedHandler *This, IThreadPoolTimer *timer);
    END_INTERFACE
} ITimerElapsedHandlerVtbl;
struct ITimerElapsedHandler
{
    CONST_VTBL ITimerElapsedHandlerVtbl *lpVtbl;
};
#define ITimerElapsedHandler_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ITimerElapsedHandler_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ITimerElapsedHandler_Release(This) (This)->lpVtbl->Release(This)
#define ITimerElapsedHandler_Invoke(This,timer) (This)->lpVtbl->Invoke(This,timer)

/* Windows.System.Threading.TimerDestroyedHandler {34ed19fa-8384-4eb9-8209-fb5094eeec35} */
DEFINE_GUID(IID_ITimerDestroyedHandler, 0x34ed19fa, 0x8384, 0x4eb9, 0x82,0x09, 0xfb,0x50,0x94,0xee,0xec,0x35);
#define ITimerDestroyedHandler __x_ABI_CWindows_CSystem_CThreading_CITimerDestroyedHandler
typedef struct ITimerDestroyedHandler ITimerDestroyedHandler;
typedef struct ITimerDestroyedHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ITimerDestroyedHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ITimerDestroyedHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(ITimerDestroyedHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(ITimerDestroyedHandler *This, IThreadPoolTimer *timer);
    END_INTERFACE
} ITimerDestroyedHandlerVtbl;
struct ITimerDestroyedHandler
{
    CONST_VTBL ITimerDestroyedHandlerVtbl *lpVtbl;
};
#define ITimerDestroyedHandler_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ITimerDestroyedHandler_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ITimerDestroyedHandler_Release(This) (This)->lpVtbl->Release(This)
#define ITimerDestroyedHandler_Invoke(This,timer) (This)->lpVtbl->Invoke(This,timer)


/* Windows.ApplicationModel.PackageSignatureKind */
typedef enum __x_ABI_CWindows_CApplicationModel_CPackageSignatureKind
{
    PackageSignatureKind_None = 0,
    PackageSignatureKind_Developer = 1,
    PackageSignatureKind_Enterprise = 2,
    PackageSignatureKind_Store = 3,
    PackageSignatureKind_System = 4
} __x_ABI_CWindows_CApplicationModel_CPackageSignatureKind;
#define PackageSignatureKind __x_ABI_CWindows_CApplicationModel_CPackageSignatureKind

/* Windows.ApplicationModel.IPackage4 {65aed1ae-b95b-450c-882b-6255187f397e} (windows-rs ApplicationModel_mod.rs) */
DEFINE_GUID(IID_IPackage4, 0x65aed1ae, 0xb95b, 0x450c, 0x88,0x2b, 0x62,0x55,0x18,0x7f,0x39,0x7e);
#define IPackage4 __x_ABI_CWindows_CApplicationModel_CIPackage4
typedef struct IPackage4 IPackage4;
typedef struct IPackage4Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IPackage4 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IPackage4 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IPackage4 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IPackage4 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IPackage4 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IPackage4 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_SignatureKind)(IPackage4 *This, PackageSignatureKind *value);
    HRESULT (STDMETHODCALLTYPE *get_IsOptional)(IPackage4 *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *VerifyContentIntegrityAsync)(IPackage4 *This, void **operation); /* IAsyncOperation<bool> */
    END_INTERFACE
} IPackage4Vtbl;
struct IPackage4
{
    CONST_VTBL IPackage4Vtbl *lpVtbl;
};
#define IPackage4_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IPackage4_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IPackage4_Release(This) (This)->lpVtbl->Release(This)

/* --- Windows.System.Profile (System_Profile_mod.rs) --- */
/* Windows.System.Profile.IHardwareIdentificationStatics {971260e0-f170-4a42-bd55-a900b212dae2} */
DEFINE_GUID(IID_IHardwareIdentificationStatics, 0x971260e0, 0xf170, 0x4a42, 0xbd,0x55, 0xa9,0x00,0xb2,0x12,0xda,0xe2);
#define IHardwareIdentificationStatics __x_ABI_CWindows_CSystem_CProfile_CIHardwareIdentificationStatics
typedef struct IHardwareIdentificationStatics IHardwareIdentificationStatics;
typedef struct IHardwareIdentificationStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IHardwareIdentificationStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IHardwareIdentificationStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IHardwareIdentificationStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IHardwareIdentificationStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IHardwareIdentificationStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IHardwareIdentificationStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetPackageSpecificToken)(IHardwareIdentificationStatics *This, IBuffer *nonce, IHardwareToken **result);
    END_INTERFACE
} IHardwareIdentificationStaticsVtbl;
struct IHardwareIdentificationStatics
{
    CONST_VTBL IHardwareIdentificationStaticsVtbl *lpVtbl;
};
#define IHardwareIdentificationStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IHardwareIdentificationStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IHardwareIdentificationStatics_Release(This) (This)->lpVtbl->Release(This)
#define IHardwareIdentificationStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IHardwareIdentificationStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IHardwareIdentificationStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IHardwareIdentificationStatics_GetPackageSpecificToken(This,nonce,result) (This)->lpVtbl->GetPackageSpecificToken(This,nonce,result)

/* Windows.System.Profile.IHardwareToken {28f6d4c0-fb12-40a4-8167-7f4e03d2724c} */
DEFINE_GUID(IID_IHardwareToken, 0x28f6d4c0, 0xfb12, 0x40a4, 0x81,0x67, 0x7f,0x4e,0x03,0xd2,0x72,0x4c);
#define IHardwareToken __x_ABI_CWindows_CSystem_CProfile_CIHardwareToken
typedef struct IHardwareToken IHardwareToken;
typedef struct IHardwareTokenVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IHardwareToken *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IHardwareToken *This);
    ULONG (STDMETHODCALLTYPE *Release)(IHardwareToken *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IHardwareToken *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IHardwareToken *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IHardwareToken *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Id)(IHardwareToken *This, IBuffer **value);
    HRESULT (STDMETHODCALLTYPE *get_Signature)(IHardwareToken *This, IBuffer **value);
    HRESULT (STDMETHODCALLTYPE *get_Certificate)(IHardwareToken *This, IBuffer **value);
    END_INTERFACE
} IHardwareTokenVtbl;
struct IHardwareToken
{
    CONST_VTBL IHardwareTokenVtbl *lpVtbl;
};
#define IHardwareToken_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IHardwareToken_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IHardwareToken_Release(This) (This)->lpVtbl->Release(This)
#define IHardwareToken_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IHardwareToken_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IHardwareToken_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IHardwareToken_get_Id(This,value) (This)->lpVtbl->get_Id(This,value)
#define IHardwareToken_get_Signature(This,value) (This)->lpVtbl->get_Signature(This,value)
#define IHardwareToken_get_Certificate(This,value) (This)->lpVtbl->get_Certificate(This,value)

/* --- Windows.System (System_mod.rs) --- */
/* Windows.System.LaunchQuerySupportStatus */
typedef enum __x_ABI_CWindows_CSystem_CLaunchQuerySupportStatus
{
    LaunchQuerySupportStatus_Available = 0,
    LaunchQuerySupportStatus_AppNotInstalled = 1,
    LaunchQuerySupportStatus_AppUnavailable = 2,
    LaunchQuerySupportStatus_NotSupported = 3,
    LaunchQuerySupportStatus_Unknown = 4
} __x_ABI_CWindows_CSystem_CLaunchQuerySupportStatus;
#define LaunchQuerySupportStatus __x_ABI_CWindows_CSystem_CLaunchQuerySupportStatus

/* Windows.System.LaunchQuerySupportType */
typedef enum __x_ABI_CWindows_CSystem_CLaunchQuerySupportType
{
    LaunchQuerySupportType_Uri = 0,
    LaunchQuerySupportType_UriForResults = 1
} __x_ABI_CWindows_CSystem_CLaunchQuerySupportType;
#define LaunchQuerySupportType __x_ABI_CWindows_CSystem_CLaunchQuerySupportType

/* Windows.System.ILauncherStatics {277151c3-9e3e-42f6-91a4-5dfdeb232451} */
DEFINE_GUID(IID_ILauncherStatics, 0x277151c3, 0x9e3e, 0x42f6, 0x91,0xa4, 0x5d,0xfd,0xeb,0x23,0x24,0x51);
#define ILauncherStatics __x_ABI_CWindows_CSystem_CILauncherStatics
typedef struct ILauncherStatics ILauncherStatics;
typedef struct ILauncherStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILauncherStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILauncherStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILauncherStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILauncherStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILauncherStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILauncherStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *LaunchFileAsync)(ILauncherStatics *This, IStorageFile *file, void **result);
    HRESULT (STDMETHODCALLTYPE *LaunchFileWithOptionsAsync)(ILauncherStatics *This, IStorageFile *file, ILauncherOptions *options, void **result);
    HRESULT (STDMETHODCALLTYPE *LaunchUriAsync)(ILauncherStatics *This, IUriRuntimeClass *uri, void **result);
    HRESULT (STDMETHODCALLTYPE *LaunchUriWithOptionsAsync)(ILauncherStatics *This, IUriRuntimeClass *uri, ILauncherOptions *options, void **result);
    END_INTERFACE
} ILauncherStaticsVtbl;
struct ILauncherStatics
{
    CONST_VTBL ILauncherStaticsVtbl *lpVtbl;
};
#define ILauncherStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILauncherStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILauncherStatics_Release(This) (This)->lpVtbl->Release(This)
#define ILauncherStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILauncherStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILauncherStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILauncherStatics_LaunchFileAsync(This,file,result) (This)->lpVtbl->LaunchFileAsync(This,file,result)
#define ILauncherStatics_LaunchFileWithOptionsAsync(This,file,options,result) (This)->lpVtbl->LaunchFileWithOptionsAsync(This,file,options,result)
#define ILauncherStatics_LaunchUriAsync(This,uri,result) (This)->lpVtbl->LaunchUriAsync(This,uri,result)
#define ILauncherStatics_LaunchUriWithOptionsAsync(This,uri,options,result) (This)->lpVtbl->LaunchUriWithOptionsAsync(This,uri,options,result)

/* Windows.System.ILauncherStatics2 {59ba2fbb-24cb-4c02-a4c4-8294569d54f1} */
DEFINE_GUID(IID_ILauncherStatics2, 0x59ba2fbb, 0x24cb, 0x4c02, 0xa4,0xc4, 0x82,0x94,0x56,0x9d,0x54,0xf1);
#define ILauncherStatics2 __x_ABI_CWindows_CSystem_CILauncherStatics2
typedef struct ILauncherStatics2 ILauncherStatics2;
typedef struct ILauncherStatics2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILauncherStatics2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILauncherStatics2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILauncherStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILauncherStatics2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILauncherStatics2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILauncherStatics2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *LaunchUriForResultsAsync)(ILauncherStatics2 *This, IUriRuntimeClass *uri, ILauncherOptions *options, void **result);
    HRESULT (STDMETHODCALLTYPE *LaunchUriForResultsWithDataAsync)(ILauncherStatics2 *This, IUriRuntimeClass *uri, ILauncherOptions *options, IPropertySet *inputdata, void **result);
    HRESULT (STDMETHODCALLTYPE *LaunchUriWithDataAsync)(ILauncherStatics2 *This, IUriRuntimeClass *uri, ILauncherOptions *options, IPropertySet *inputdata, void **result);
    HRESULT (STDMETHODCALLTYPE *QueryUriSupportAsync)(ILauncherStatics2 *This, IUriRuntimeClass *uri, LaunchQuerySupportType launchquerysupporttype, void **result);
    HRESULT (STDMETHODCALLTYPE *QueryUriSupportWithPackageFamilyNameAsync)(ILauncherStatics2 *This, IUriRuntimeClass *uri, LaunchQuerySupportType launchquerysupporttype, HSTRING packagefamilyname, void **result);
    HRESULT (STDMETHODCALLTYPE *QueryFileSupportAsync)(ILauncherStatics2 *This, IStorageFile *file, void **result);
    HRESULT (STDMETHODCALLTYPE *QueryFileSupportWithPackageFamilyNameAsync)(ILauncherStatics2 *This, IStorageFile *file, HSTRING packagefamilyname, void **result);
    HRESULT (STDMETHODCALLTYPE *FindUriSchemeHandlersAsync)(ILauncherStatics2 *This, HSTRING scheme, void **result);
    HRESULT (STDMETHODCALLTYPE *FindUriSchemeHandlersWithLaunchUriTypeAsync)(ILauncherStatics2 *This, HSTRING scheme, LaunchQuerySupportType launchquerysupporttype, void **result);
    HRESULT (STDMETHODCALLTYPE *FindFileHandlersAsync)(ILauncherStatics2 *This, HSTRING extension, void **result);
    END_INTERFACE
} ILauncherStatics2Vtbl;
struct ILauncherStatics2
{
    CONST_VTBL ILauncherStatics2Vtbl *lpVtbl;
};
#define ILauncherStatics2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILauncherStatics2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILauncherStatics2_Release(This) (This)->lpVtbl->Release(This)
#define ILauncherStatics2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILauncherStatics2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILauncherStatics2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILauncherStatics2_LaunchUriForResultsAsync(This,uri,options,result) (This)->lpVtbl->LaunchUriForResultsAsync(This,uri,options,result)
#define ILauncherStatics2_LaunchUriForResultsWithDataAsync(This,uri,options,inputdata,result) (This)->lpVtbl->LaunchUriForResultsWithDataAsync(This,uri,options,inputdata,result)
#define ILauncherStatics2_LaunchUriWithDataAsync(This,uri,options,inputdata,result) (This)->lpVtbl->LaunchUriWithDataAsync(This,uri,options,inputdata,result)
#define ILauncherStatics2_QueryUriSupportAsync(This,uri,launchquerysupporttype,result) (This)->lpVtbl->QueryUriSupportAsync(This,uri,launchquerysupporttype,result)
#define ILauncherStatics2_QueryUriSupportWithPackageFamilyNameAsync(This,uri,launchquerysupporttype,packagefamilyname,result) (This)->lpVtbl->QueryUriSupportWithPackageFamilyNameAsync(This,uri,launchquerysupporttype,packagefamilyname,result)
#define ILauncherStatics2_QueryFileSupportAsync(This,file,result) (This)->lpVtbl->QueryFileSupportAsync(This,file,result)
#define ILauncherStatics2_QueryFileSupportWithPackageFamilyNameAsync(This,file,packagefamilyname,result) (This)->lpVtbl->QueryFileSupportWithPackageFamilyNameAsync(This,file,packagefamilyname,result)
#define ILauncherStatics2_FindUriSchemeHandlersAsync(This,scheme,result) (This)->lpVtbl->FindUriSchemeHandlersAsync(This,scheme,result)
#define ILauncherStatics2_FindUriSchemeHandlersWithLaunchUriTypeAsync(This,scheme,launchquerysupporttype,result) (This)->lpVtbl->FindUriSchemeHandlersWithLaunchUriTypeAsync(This,scheme,launchquerysupporttype,result)
#define ILauncherStatics2_FindFileHandlersAsync(This,extension,result) (This)->lpVtbl->FindFileHandlersAsync(This,extension,result)

/* Windows.System.ILauncherOptions {bafa21d8-b071-4cd8-853e-341203e557d3} */
DEFINE_GUID(IID_ILauncherOptions, 0xbafa21d8, 0xb071, 0x4cd8, 0x85,0x3e, 0x34,0x12,0x03,0xe5,0x57,0xd3);
#define ILauncherOptions __x_ABI_CWindows_CSystem_CILauncherOptions
typedef struct ILauncherOptions ILauncherOptions;
typedef struct ILauncherOptionsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILauncherOptions *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILauncherOptions *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILauncherOptions *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILauncherOptions *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILauncherOptions *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILauncherOptions *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_TreatAsUntrusted)(ILauncherOptions *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *put_TreatAsUntrusted)(ILauncherOptions *This, boolean value);
    HRESULT (STDMETHODCALLTYPE *get_DisplayApplicationPicker)(ILauncherOptions *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *put_DisplayApplicationPicker)(ILauncherOptions *This, boolean value);
    HRESULT (STDMETHODCALLTYPE *get_UI)(ILauncherOptions *This, void **value);
    HRESULT (STDMETHODCALLTYPE *get_PreferredApplicationPackageFamilyName)(ILauncherOptions *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_PreferredApplicationPackageFamilyName)(ILauncherOptions *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_PreferredApplicationDisplayName)(ILauncherOptions *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_PreferredApplicationDisplayName)(ILauncherOptions *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_FallbackUri)(ILauncherOptions *This, IUriRuntimeClass **value);
    HRESULT (STDMETHODCALLTYPE *put_FallbackUri)(ILauncherOptions *This, IUriRuntimeClass *value);
    HRESULT (STDMETHODCALLTYPE *get_ContentType)(ILauncherOptions *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_ContentType)(ILauncherOptions *This, HSTRING value);
    END_INTERFACE
} ILauncherOptionsVtbl;
struct ILauncherOptions
{
    CONST_VTBL ILauncherOptionsVtbl *lpVtbl;
};
#define ILauncherOptions_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILauncherOptions_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILauncherOptions_Release(This) (This)->lpVtbl->Release(This)
#define ILauncherOptions_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILauncherOptions_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILauncherOptions_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILauncherOptions_get_TreatAsUntrusted(This,value) (This)->lpVtbl->get_TreatAsUntrusted(This,value)
#define ILauncherOptions_put_TreatAsUntrusted(This,value) (This)->lpVtbl->put_TreatAsUntrusted(This,value)
#define ILauncherOptions_get_DisplayApplicationPicker(This,value) (This)->lpVtbl->get_DisplayApplicationPicker(This,value)
#define ILauncherOptions_put_DisplayApplicationPicker(This,value) (This)->lpVtbl->put_DisplayApplicationPicker(This,value)
#define ILauncherOptions_get_UI(This,value) (This)->lpVtbl->get_UI(This,value)
#define ILauncherOptions_get_PreferredApplicationPackageFamilyName(This,value) (This)->lpVtbl->get_PreferredApplicationPackageFamilyName(This,value)
#define ILauncherOptions_put_PreferredApplicationPackageFamilyName(This,value) (This)->lpVtbl->put_PreferredApplicationPackageFamilyName(This,value)
#define ILauncherOptions_get_PreferredApplicationDisplayName(This,value) (This)->lpVtbl->get_PreferredApplicationDisplayName(This,value)
#define ILauncherOptions_put_PreferredApplicationDisplayName(This,value) (This)->lpVtbl->put_PreferredApplicationDisplayName(This,value)
#define ILauncherOptions_get_FallbackUri(This,value) (This)->lpVtbl->get_FallbackUri(This,value)
#define ILauncherOptions_put_FallbackUri(This,value) (This)->lpVtbl->put_FallbackUri(This,value)
#define ILauncherOptions_get_ContentType(This,value) (This)->lpVtbl->get_ContentType(This,value)
#define ILauncherOptions_put_ContentType(This,value) (This)->lpVtbl->put_ContentType(This,value)

/* --- Windows.Foundation.Diagnostics (Foundation_Diagnostics_mod.rs) --- */
/* Windows.Foundation.Diagnostics.LoggingLevel */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingLevel
{
    LoggingLevel_Verbose = 0,
    LoggingLevel_Information = 1,
    LoggingLevel_Warning = 2,
    LoggingLevel_Error = 3,
    LoggingLevel_Critical = 4
} __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingLevel;
#define LoggingLevel __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingLevel

/* Windows.Foundation.Diagnostics.LoggingOpcode */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingOpcode
{
    LoggingOpcode_Info = 0,
    LoggingOpcode_Start = 1,
    LoggingOpcode_Stop = 2,
    LoggingOpcode_Reply = 6,
    LoggingOpcode_Resume = 7,
    LoggingOpcode_Suspend = 8,
    LoggingOpcode_Send = 9
} __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingOpcode;
#define LoggingOpcode __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingOpcode

/* Windows.Foundation.Diagnostics.LoggingFieldFormat */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingFieldFormat
{
    LoggingFieldFormat_Default = 0,
    LoggingFieldFormat_Hidden = 1,
    LoggingFieldFormat_String = 2,
    LoggingFieldFormat_Boolean = 3,
    LoggingFieldFormat_Hexadecimal = 4,
    LoggingFieldFormat_ProcessId = 5,
    LoggingFieldFormat_ThreadId = 6,
    LoggingFieldFormat_Port = 7,
    LoggingFieldFormat_Ipv4Address = 8,
    LoggingFieldFormat_Ipv6Address = 9,
    LoggingFieldFormat_SocketAddress = 10,
    LoggingFieldFormat_Xml = 11,
    LoggingFieldFormat_Json = 12,
    LoggingFieldFormat_Win32Error = 13,
    LoggingFieldFormat_NTStatus = 14,
    LoggingFieldFormat_HResult = 15,
    LoggingFieldFormat_FileTime = 16,
    LoggingFieldFormat_Signed = 17,
    LoggingFieldFormat_Unsigned = 18
} __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingFieldFormat;
#define LoggingFieldFormat __x_ABI_CWindows_CFoundation_CDiagnostics_CLoggingFieldFormat

/* Windows.Foundation.Diagnostics.CausalityTraceLevel */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityTraceLevel
{
    CausalityTraceLevel_Required = 0,
    CausalityTraceLevel_Important = 1,
    CausalityTraceLevel_Verbose = 2
} __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityTraceLevel;
#define CausalityTraceLevel __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityTraceLevel

/* Windows.Foundation.Diagnostics.CausalitySource */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySource
{
    CausalitySource_Application = 0,
    CausalitySource_Library = 1,
    CausalitySource_System = 2
} __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySource;
#define CausalitySource __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySource

/* Windows.Foundation.Diagnostics.CausalityRelation */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityRelation
{
    CausalityRelation_AssignDelegate = 0,
    CausalityRelation_Join = 1,
    CausalityRelation_Choice = 2,
    CausalityRelation_Cancel = 3,
    CausalityRelation_Error = 4
} __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityRelation;
#define CausalityRelation __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalityRelation

/* Windows.Foundation.Diagnostics.CausalitySynchronousWork */
typedef enum __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySynchronousWork
{
    CausalitySynchronousWork_CompletionNotification = 0,
    CausalitySynchronousWork_ProgressNotification = 1,
    CausalitySynchronousWork_Execution = 2
} __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySynchronousWork;
#define CausalitySynchronousWork __x_ABI_CWindows_CFoundation_CDiagnostics_CCausalitySynchronousWork

/* Windows.Foundation.Diagnostics.ILoggingChannel {e9a50343-11d7-4f01-b5ca-cf495278c0a8} */
DEFINE_GUID(IID_ILoggingChannel, 0xe9a50343, 0x11d7, 0x4f01, 0xb5,0xca, 0xcf,0x49,0x52,0x78,0xc0,0xa8);
#define ILoggingChannel __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannel
typedef struct ILoggingChannel ILoggingChannel;
typedef struct ILoggingChannelVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannel *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannel *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannel *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannel *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannel *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannel *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Name)(ILoggingChannel *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Enabled)(ILoggingChannel *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_Level)(ILoggingChannel *This, LoggingLevel *value);
    HRESULT (STDMETHODCALLTYPE *LogMessage)(ILoggingChannel *This, HSTRING eventstring);
    HRESULT (STDMETHODCALLTYPE *LogMessageWithLevel)(ILoggingChannel *This, HSTRING eventstring, LoggingLevel level);
    HRESULT (STDMETHODCALLTYPE *LogValuePair)(ILoggingChannel *This, HSTRING value1, INT32 value2);
    HRESULT (STDMETHODCALLTYPE *LogValuePairWithLevel)(ILoggingChannel *This, HSTRING value1, INT32 value2, LoggingLevel level);
    HRESULT (STDMETHODCALLTYPE *add_LoggingEnabled)(ILoggingChannel *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_LoggingEnabled)(ILoggingChannel *This, EventRegistrationToken token);
    END_INTERFACE
} ILoggingChannelVtbl;
struct ILoggingChannel
{
    CONST_VTBL ILoggingChannelVtbl *lpVtbl;
};
#define ILoggingChannel_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannel_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannel_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannel_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannel_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannel_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannel_get_Name(This,value) (This)->lpVtbl->get_Name(This,value)
#define ILoggingChannel_get_Enabled(This,value) (This)->lpVtbl->get_Enabled(This,value)
#define ILoggingChannel_get_Level(This,value) (This)->lpVtbl->get_Level(This,value)
#define ILoggingChannel_LogMessage(This,eventstring) (This)->lpVtbl->LogMessage(This,eventstring)
#define ILoggingChannel_LogMessageWithLevel(This,eventstring,level) (This)->lpVtbl->LogMessageWithLevel(This,eventstring,level)
#define ILoggingChannel_LogValuePair(This,value1,value2) (This)->lpVtbl->LogValuePair(This,value1,value2)
#define ILoggingChannel_LogValuePairWithLevel(This,value1,value2,level) (This)->lpVtbl->LogValuePairWithLevel(This,value1,value2,level)
#define ILoggingChannel_add_LoggingEnabled(This,handler,token) (This)->lpVtbl->add_LoggingEnabled(This,handler,token)
#define ILoggingChannel_remove_LoggingEnabled(This,token) (This)->lpVtbl->remove_LoggingEnabled(This,token)

/* Windows.Foundation.Diagnostics.ILoggingChannel2 {9f4c3cf3-0bac-45a5-9e33-baf3f3a246a5} */
DEFINE_GUID(IID_ILoggingChannel2, 0x9f4c3cf3, 0x0bac, 0x45a5, 0x9e,0x33, 0xba,0xf3,0xf3,0xa2,0x46,0xa5);
#define ILoggingChannel2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannel2
typedef struct ILoggingChannel2 ILoggingChannel2;
typedef struct ILoggingChannel2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannel2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannel2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannel2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannel2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannel2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannel2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Id)(ILoggingChannel2 *This, GUID *value);
    END_INTERFACE
} ILoggingChannel2Vtbl;
struct ILoggingChannel2
{
    CONST_VTBL ILoggingChannel2Vtbl *lpVtbl;
};
#define ILoggingChannel2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannel2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannel2_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannel2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannel2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannel2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannel2_get_Id(This,value) (This)->lpVtbl->get_Id(This,value)

/* Windows.Foundation.Diagnostics.ILoggingChannelFactory {4edc5b9c-af80-4a9b-b0dc-398f9ae5207b} */
DEFINE_GUID(IID_ILoggingChannelFactory, 0x4edc5b9c, 0xaf80, 0x4a9b, 0xb0,0xdc, 0x39,0x8f,0x9a,0xe5,0x20,0x7b);
#define ILoggingChannelFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelFactory
typedef struct ILoggingChannelFactory ILoggingChannelFactory;
typedef struct ILoggingChannelFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannelFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannelFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannelFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannelFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannelFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannelFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Create)(ILoggingChannelFactory *This, HSTRING name, ILoggingChannel **result);
    END_INTERFACE
} ILoggingChannelFactoryVtbl;
struct ILoggingChannelFactory
{
    CONST_VTBL ILoggingChannelFactoryVtbl *lpVtbl;
};
#define ILoggingChannelFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannelFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannelFactory_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannelFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannelFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannelFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannelFactory_Create(This,name,result) (This)->lpVtbl->Create(This,name,result)

/* Windows.Foundation.Diagnostics.ILoggingChannelFactory2 {4c6ef5dd-3b27-4dc9-99f0-299c6e4603a1} */
DEFINE_GUID(IID_ILoggingChannelFactory2, 0x4c6ef5dd, 0x3b27, 0x4dc9, 0x99,0xf0, 0x29,0x9c,0x6e,0x46,0x03,0xa1);
#define ILoggingChannelFactory2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelFactory2
typedef struct ILoggingChannelFactory2 ILoggingChannelFactory2;
typedef struct ILoggingChannelFactory2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannelFactory2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannelFactory2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannelFactory2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannelFactory2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannelFactory2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannelFactory2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateWithOptions)(ILoggingChannelFactory2 *This, HSTRING name, ILoggingChannelOptions *options, ILoggingChannel **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithOptionsAndId)(ILoggingChannelFactory2 *This, HSTRING name, ILoggingChannelOptions *options, GUID id, ILoggingChannel **result);
    END_INTERFACE
} ILoggingChannelFactory2Vtbl;
struct ILoggingChannelFactory2
{
    CONST_VTBL ILoggingChannelFactory2Vtbl *lpVtbl;
};
#define ILoggingChannelFactory2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannelFactory2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannelFactory2_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannelFactory2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannelFactory2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannelFactory2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannelFactory2_CreateWithOptions(This,name,options,result) (This)->lpVtbl->CreateWithOptions(This,name,options,result)
#define ILoggingChannelFactory2_CreateWithOptionsAndId(This,name,options,id,result) (This)->lpVtbl->CreateWithOptionsAndId(This,name,options,id,result)

/* Windows.Foundation.Diagnostics.ILoggingTarget {65f16c35-e388-4e26-b17a-f51cd3a83916} */
DEFINE_GUID(IID_ILoggingTarget, 0x65f16c35, 0xe388, 0x4e26, 0xb1,0x7a, 0xf5,0x1c,0xd3,0xa8,0x39,0x16);
#define ILoggingTarget __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingTarget
typedef struct ILoggingTarget ILoggingTarget;
typedef struct ILoggingTargetVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingTarget *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingTarget *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingTarget *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingTarget *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingTarget *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingTarget *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *IsEnabled)(ILoggingTarget *This, boolean *result);
    HRESULT (STDMETHODCALLTYPE *IsEnabledWithLevel)(ILoggingTarget *This, LoggingLevel level, boolean *result);
    HRESULT (STDMETHODCALLTYPE *IsEnabledWithLevelAndKeywords)(ILoggingTarget *This, LoggingLevel level, INT64 keywords, boolean *result);
    HRESULT (STDMETHODCALLTYPE *LogEvent)(ILoggingTarget *This, HSTRING eventname);
    HRESULT (STDMETHODCALLTYPE *LogEventWithFields)(ILoggingTarget *This, HSTRING eventname, ILoggingFields *fields);
    HRESULT (STDMETHODCALLTYPE *LogEventWithFieldsAndLevel)(ILoggingTarget *This, HSTRING eventname, ILoggingFields *fields, LoggingLevel level);
    HRESULT (STDMETHODCALLTYPE *LogEventWithFieldsAndOptions)(ILoggingTarget *This, HSTRING eventname, ILoggingFields *fields, LoggingLevel level, ILoggingOptions *options);
    HRESULT (STDMETHODCALLTYPE *StartActivity)(ILoggingTarget *This, HSTRING starteventname, ILoggingActivity **result);
    HRESULT (STDMETHODCALLTYPE *StartActivityWithFields)(ILoggingTarget *This, HSTRING starteventname, ILoggingFields *fields, ILoggingActivity **result);
    HRESULT (STDMETHODCALLTYPE *StartActivityWithFieldsAndLevel)(ILoggingTarget *This, HSTRING starteventname, ILoggingFields *fields, LoggingLevel level, ILoggingActivity **result);
    HRESULT (STDMETHODCALLTYPE *StartActivityWithFieldsAndOptions)(ILoggingTarget *This, HSTRING starteventname, ILoggingFields *fields, LoggingLevel level, ILoggingOptions *options, ILoggingActivity **result);
    END_INTERFACE
} ILoggingTargetVtbl;
struct ILoggingTarget
{
    CONST_VTBL ILoggingTargetVtbl *lpVtbl;
};
#define ILoggingTarget_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingTarget_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingTarget_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingTarget_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingTarget_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingTarget_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingTarget_IsEnabled(This,result) (This)->lpVtbl->IsEnabled(This,result)
#define ILoggingTarget_IsEnabledWithLevel(This,level,result) (This)->lpVtbl->IsEnabledWithLevel(This,level,result)
#define ILoggingTarget_IsEnabledWithLevelAndKeywords(This,level,keywords,result) (This)->lpVtbl->IsEnabledWithLevelAndKeywords(This,level,keywords,result)
#define ILoggingTarget_LogEvent(This,eventname) (This)->lpVtbl->LogEvent(This,eventname)
#define ILoggingTarget_LogEventWithFields(This,eventname,fields) (This)->lpVtbl->LogEventWithFields(This,eventname,fields)
#define ILoggingTarget_LogEventWithFieldsAndLevel(This,eventname,fields,level) (This)->lpVtbl->LogEventWithFieldsAndLevel(This,eventname,fields,level)
#define ILoggingTarget_LogEventWithFieldsAndOptions(This,eventname,fields,level,options) (This)->lpVtbl->LogEventWithFieldsAndOptions(This,eventname,fields,level,options)
#define ILoggingTarget_StartActivity(This,starteventname,result) (This)->lpVtbl->StartActivity(This,starteventname,result)
#define ILoggingTarget_StartActivityWithFields(This,starteventname,fields,result) (This)->lpVtbl->StartActivityWithFields(This,starteventname,fields,result)
#define ILoggingTarget_StartActivityWithFieldsAndLevel(This,starteventname,fields,level,result) (This)->lpVtbl->StartActivityWithFieldsAndLevel(This,starteventname,fields,level,result)
#define ILoggingTarget_StartActivityWithFieldsAndOptions(This,starteventname,fields,level,options,result) (This)->lpVtbl->StartActivityWithFieldsAndOptions(This,starteventname,fields,level,options,result)

/* Windows.Foundation.Diagnostics.ILoggingFields {d7f6b7af-762d-4579-83bd-52c23bc333bc} */
DEFINE_GUID(IID_ILoggingFields, 0xd7f6b7af, 0x762d, 0x4579, 0x83,0xbd, 0x52,0xc2,0x3b,0xc3,0x33,0xbc);
#define ILoggingFields __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingFields
typedef struct ILoggingFields ILoggingFields;
typedef struct ILoggingFieldsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingFields *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingFields *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingFields *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingFields *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingFields *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingFields *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Clear)(ILoggingFields *This);
    HRESULT (STDMETHODCALLTYPE *BeginStruct)(ILoggingFields *This, HSTRING name);
    HRESULT (STDMETHODCALLTYPE *BeginStructWithTags)(ILoggingFields *This, HSTRING name, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *EndStruct)(ILoggingFields *This);
    HRESULT (STDMETHODCALLTYPE *AddEmpty)(ILoggingFields *This, HSTRING name);
    HRESULT (STDMETHODCALLTYPE *AddEmptyWithFormat)(ILoggingFields *This, HSTRING name, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddEmptyWithFormatAndTags)(ILoggingFields *This, HSTRING name, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddUInt8)(ILoggingFields *This, HSTRING name, BYTE value);
    HRESULT (STDMETHODCALLTYPE *AddUInt8WithFormat)(ILoggingFields *This, HSTRING name, BYTE value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddUInt8WithFormatAndTags)(ILoggingFields *This, HSTRING name, BYTE value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddUInt8Array)(ILoggingFields *This, HSTRING name, UINT32 value, const BYTE *arg2);
    HRESULT (STDMETHODCALLTYPE *AddUInt8ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const BYTE *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddUInt8ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const BYTE *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddInt16)(ILoggingFields *This, HSTRING name, INT16 value);
    HRESULT (STDMETHODCALLTYPE *AddInt16WithFormat)(ILoggingFields *This, HSTRING name, INT16 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddInt16WithFormatAndTags)(ILoggingFields *This, HSTRING name, INT16 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddInt16Array)(ILoggingFields *This, HSTRING name, UINT32 value, const INT16 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddInt16ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const INT16 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddInt16ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const INT16 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddUInt16)(ILoggingFields *This, HSTRING name, UINT16 value);
    HRESULT (STDMETHODCALLTYPE *AddUInt16WithFormat)(ILoggingFields *This, HSTRING name, UINT16 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddUInt16WithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT16 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddUInt16Array)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddUInt16ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddUInt16ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddInt32)(ILoggingFields *This, HSTRING name, INT32 value);
    HRESULT (STDMETHODCALLTYPE *AddInt32WithFormat)(ILoggingFields *This, HSTRING name, INT32 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddInt32WithFormatAndTags)(ILoggingFields *This, HSTRING name, INT32 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddInt32Array)(ILoggingFields *This, HSTRING name, UINT32 value, const INT32 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddInt32ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const INT32 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddInt32ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const INT32 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddUInt32)(ILoggingFields *This, HSTRING name, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *AddUInt32WithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddUInt32WithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddUInt32Array)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT32 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddUInt32ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT32 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddUInt32ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT32 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddInt64)(ILoggingFields *This, HSTRING name, INT64 value);
    HRESULT (STDMETHODCALLTYPE *AddInt64WithFormat)(ILoggingFields *This, HSTRING name, INT64 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddInt64WithFormatAndTags)(ILoggingFields *This, HSTRING name, INT64 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddInt64Array)(ILoggingFields *This, HSTRING name, UINT32 value, const INT64 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddInt64ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const INT64 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddInt64ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const INT64 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddUInt64)(ILoggingFields *This, HSTRING name, UINT64 value);
    HRESULT (STDMETHODCALLTYPE *AddUInt64WithFormat)(ILoggingFields *This, HSTRING name, UINT64 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddUInt64WithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT64 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddUInt64Array)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT64 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddUInt64ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT64 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddUInt64ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT64 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddSingle)(ILoggingFields *This, HSTRING name, FLOAT value);
    HRESULT (STDMETHODCALLTYPE *AddSingleWithFormat)(ILoggingFields *This, HSTRING name, FLOAT value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddSingleWithFormatAndTags)(ILoggingFields *This, HSTRING name, FLOAT value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddSingleArray)(ILoggingFields *This, HSTRING name, UINT32 value, const FLOAT *arg2);
    HRESULT (STDMETHODCALLTYPE *AddSingleArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const FLOAT *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddSingleArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const FLOAT *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddDouble)(ILoggingFields *This, HSTRING name, DOUBLE value);
    HRESULT (STDMETHODCALLTYPE *AddDoubleWithFormat)(ILoggingFields *This, HSTRING name, DOUBLE value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddDoubleWithFormatAndTags)(ILoggingFields *This, HSTRING name, DOUBLE value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddDoubleArray)(ILoggingFields *This, HSTRING name, UINT32 value, const DOUBLE *arg2);
    HRESULT (STDMETHODCALLTYPE *AddDoubleArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const DOUBLE *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddDoubleArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const DOUBLE *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddChar16)(ILoggingFields *This, HSTRING name, UINT16 value);
    HRESULT (STDMETHODCALLTYPE *AddChar16WithFormat)(ILoggingFields *This, HSTRING name, UINT16 value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddChar16WithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT16 value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddChar16Array)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *arg2);
    HRESULT (STDMETHODCALLTYPE *AddChar16ArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddChar16ArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const UINT16 *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddBoolean)(ILoggingFields *This, HSTRING name, boolean value);
    HRESULT (STDMETHODCALLTYPE *AddBooleanWithFormat)(ILoggingFields *This, HSTRING name, boolean value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddBooleanWithFormatAndTags)(ILoggingFields *This, HSTRING name, boolean value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddBooleanArray)(ILoggingFields *This, HSTRING name, UINT32 value, const boolean *arg2);
    HRESULT (STDMETHODCALLTYPE *AddBooleanArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 value, const boolean *format, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddBooleanArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 value, const boolean *format, LoggingFieldFormat tags, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddString)(ILoggingFields *This, HSTRING name, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *AddStringWithFormat)(ILoggingFields *This, HSTRING name, HSTRING value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddStringWithFormatAndTags)(ILoggingFields *This, HSTRING name, HSTRING value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddStringArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const HSTRING *arg2);
    HRESULT (STDMETHODCALLTYPE *AddStringArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const HSTRING *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddStringArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const HSTRING *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddGuid)(ILoggingFields *This, HSTRING name, GUID value);
    HRESULT (STDMETHODCALLTYPE *AddGuidWithFormat)(ILoggingFields *This, HSTRING name, GUID value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddGuidWithFormatAndTags)(ILoggingFields *This, HSTRING name, GUID value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddGuidArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const GUID *arg2);
    HRESULT (STDMETHODCALLTYPE *AddGuidArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const GUID *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddGuidArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const GUID *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddDateTime)(ILoggingFields *This, HSTRING name, DateTime value);
    HRESULT (STDMETHODCALLTYPE *AddDateTimeWithFormat)(ILoggingFields *This, HSTRING name, DateTime value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddDateTimeWithFormatAndTags)(ILoggingFields *This, HSTRING name, DateTime value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddDateTimeArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const DateTime *arg2);
    HRESULT (STDMETHODCALLTYPE *AddDateTimeArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const DateTime *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddDateTimeArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const DateTime *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpan)(ILoggingFields *This, HSTRING name, TimeSpan value);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpanWithFormat)(ILoggingFields *This, HSTRING name, TimeSpan value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpanWithFormatAndTags)(ILoggingFields *This, HSTRING name, TimeSpan value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpanArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const TimeSpan *arg2);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpanArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const TimeSpan *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddTimeSpanArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const TimeSpan *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddPoint)(ILoggingFields *This, HSTRING name, Point value);
    HRESULT (STDMETHODCALLTYPE *AddPointWithFormat)(ILoggingFields *This, HSTRING name, Point value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddPointWithFormatAndTags)(ILoggingFields *This, HSTRING name, Point value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddPointArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const Point *arg2);
    HRESULT (STDMETHODCALLTYPE *AddPointArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const Point *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddPointArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const Point *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddSize)(ILoggingFields *This, HSTRING name, Size value);
    HRESULT (STDMETHODCALLTYPE *AddSizeWithFormat)(ILoggingFields *This, HSTRING name, Size value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddSizeWithFormatAndTags)(ILoggingFields *This, HSTRING name, Size value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddSizeArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const Size *arg2);
    HRESULT (STDMETHODCALLTYPE *AddSizeArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const Size *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddSizeArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const Size *tags, LoggingFieldFormat arg3, INT32 arg4);
    HRESULT (STDMETHODCALLTYPE *AddRect)(ILoggingFields *This, HSTRING name, Rect value);
    HRESULT (STDMETHODCALLTYPE *AddRectWithFormat)(ILoggingFields *This, HSTRING name, Rect value, LoggingFieldFormat format);
    HRESULT (STDMETHODCALLTYPE *AddRectWithFormatAndTags)(ILoggingFields *This, HSTRING name, Rect value, LoggingFieldFormat format, INT32 tags);
    HRESULT (STDMETHODCALLTYPE *AddRectArray)(ILoggingFields *This, HSTRING name, UINT32 arg1, const Rect *arg2);
    HRESULT (STDMETHODCALLTYPE *AddRectArrayWithFormat)(ILoggingFields *This, HSTRING name, UINT32 format, const Rect *arg2, LoggingFieldFormat arg3);
    HRESULT (STDMETHODCALLTYPE *AddRectArrayWithFormatAndTags)(ILoggingFields *This, HSTRING name, UINT32 format, const Rect *tags, LoggingFieldFormat arg3, INT32 arg4);
    END_INTERFACE
} ILoggingFieldsVtbl;
struct ILoggingFields
{
    CONST_VTBL ILoggingFieldsVtbl *lpVtbl;
};
#define ILoggingFields_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingFields_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingFields_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingFields_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingFields_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingFields_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingFields_Clear(This) (This)->lpVtbl->Clear(This)
#define ILoggingFields_BeginStruct(This,name) (This)->lpVtbl->BeginStruct(This,name)
#define ILoggingFields_BeginStructWithTags(This,name,tags) (This)->lpVtbl->BeginStructWithTags(This,name,tags)
#define ILoggingFields_EndStruct(This) (This)->lpVtbl->EndStruct(This)
#define ILoggingFields_AddEmpty(This,name) (This)->lpVtbl->AddEmpty(This,name)
#define ILoggingFields_AddEmptyWithFormat(This,name,format) (This)->lpVtbl->AddEmptyWithFormat(This,name,format)
#define ILoggingFields_AddEmptyWithFormatAndTags(This,name,format,tags) (This)->lpVtbl->AddEmptyWithFormatAndTags(This,name,format,tags)
#define ILoggingFields_AddUInt8(This,name,value) (This)->lpVtbl->AddUInt8(This,name,value)
#define ILoggingFields_AddUInt8WithFormat(This,name,value,format) (This)->lpVtbl->AddUInt8WithFormat(This,name,value,format)
#define ILoggingFields_AddUInt8WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddUInt8WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddUInt8Array(This,name,value,arg2) (This)->lpVtbl->AddUInt8Array(This,name,value,arg2)
#define ILoggingFields_AddUInt8ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddUInt8ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddUInt8ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddUInt8ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddInt16(This,name,value) (This)->lpVtbl->AddInt16(This,name,value)
#define ILoggingFields_AddInt16WithFormat(This,name,value,format) (This)->lpVtbl->AddInt16WithFormat(This,name,value,format)
#define ILoggingFields_AddInt16WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddInt16WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddInt16Array(This,name,value,arg2) (This)->lpVtbl->AddInt16Array(This,name,value,arg2)
#define ILoggingFields_AddInt16ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddInt16ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddInt16ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddInt16ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddUInt16(This,name,value) (This)->lpVtbl->AddUInt16(This,name,value)
#define ILoggingFields_AddUInt16WithFormat(This,name,value,format) (This)->lpVtbl->AddUInt16WithFormat(This,name,value,format)
#define ILoggingFields_AddUInt16WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddUInt16WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddUInt16Array(This,name,value,arg2) (This)->lpVtbl->AddUInt16Array(This,name,value,arg2)
#define ILoggingFields_AddUInt16ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddUInt16ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddUInt16ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddUInt16ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddInt32(This,name,value) (This)->lpVtbl->AddInt32(This,name,value)
#define ILoggingFields_AddInt32WithFormat(This,name,value,format) (This)->lpVtbl->AddInt32WithFormat(This,name,value,format)
#define ILoggingFields_AddInt32WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddInt32WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddInt32Array(This,name,value,arg2) (This)->lpVtbl->AddInt32Array(This,name,value,arg2)
#define ILoggingFields_AddInt32ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddInt32ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddInt32ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddInt32ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddUInt32(This,name,value) (This)->lpVtbl->AddUInt32(This,name,value)
#define ILoggingFields_AddUInt32WithFormat(This,name,value,format) (This)->lpVtbl->AddUInt32WithFormat(This,name,value,format)
#define ILoggingFields_AddUInt32WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddUInt32WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddUInt32Array(This,name,value,arg2) (This)->lpVtbl->AddUInt32Array(This,name,value,arg2)
#define ILoggingFields_AddUInt32ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddUInt32ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddUInt32ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddUInt32ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddInt64(This,name,value) (This)->lpVtbl->AddInt64(This,name,value)
#define ILoggingFields_AddInt64WithFormat(This,name,value,format) (This)->lpVtbl->AddInt64WithFormat(This,name,value,format)
#define ILoggingFields_AddInt64WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddInt64WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddInt64Array(This,name,value,arg2) (This)->lpVtbl->AddInt64Array(This,name,value,arg2)
#define ILoggingFields_AddInt64ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddInt64ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddInt64ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddInt64ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddUInt64(This,name,value) (This)->lpVtbl->AddUInt64(This,name,value)
#define ILoggingFields_AddUInt64WithFormat(This,name,value,format) (This)->lpVtbl->AddUInt64WithFormat(This,name,value,format)
#define ILoggingFields_AddUInt64WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddUInt64WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddUInt64Array(This,name,value,arg2) (This)->lpVtbl->AddUInt64Array(This,name,value,arg2)
#define ILoggingFields_AddUInt64ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddUInt64ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddUInt64ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddUInt64ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddSingle(This,name,value) (This)->lpVtbl->AddSingle(This,name,value)
#define ILoggingFields_AddSingleWithFormat(This,name,value,format) (This)->lpVtbl->AddSingleWithFormat(This,name,value,format)
#define ILoggingFields_AddSingleWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddSingleWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddSingleArray(This,name,value,arg2) (This)->lpVtbl->AddSingleArray(This,name,value,arg2)
#define ILoggingFields_AddSingleArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddSingleArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddSingleArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddSingleArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddDouble(This,name,value) (This)->lpVtbl->AddDouble(This,name,value)
#define ILoggingFields_AddDoubleWithFormat(This,name,value,format) (This)->lpVtbl->AddDoubleWithFormat(This,name,value,format)
#define ILoggingFields_AddDoubleWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddDoubleWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddDoubleArray(This,name,value,arg2) (This)->lpVtbl->AddDoubleArray(This,name,value,arg2)
#define ILoggingFields_AddDoubleArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddDoubleArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddDoubleArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddDoubleArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddChar16(This,name,value) (This)->lpVtbl->AddChar16(This,name,value)
#define ILoggingFields_AddChar16WithFormat(This,name,value,format) (This)->lpVtbl->AddChar16WithFormat(This,name,value,format)
#define ILoggingFields_AddChar16WithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddChar16WithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddChar16Array(This,name,value,arg2) (This)->lpVtbl->AddChar16Array(This,name,value,arg2)
#define ILoggingFields_AddChar16ArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddChar16ArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddChar16ArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddChar16ArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddBoolean(This,name,value) (This)->lpVtbl->AddBoolean(This,name,value)
#define ILoggingFields_AddBooleanWithFormat(This,name,value,format) (This)->lpVtbl->AddBooleanWithFormat(This,name,value,format)
#define ILoggingFields_AddBooleanWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddBooleanWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddBooleanArray(This,name,value,arg2) (This)->lpVtbl->AddBooleanArray(This,name,value,arg2)
#define ILoggingFields_AddBooleanArrayWithFormat(This,name,value,format,arg3) (This)->lpVtbl->AddBooleanArrayWithFormat(This,name,value,format,arg3)
#define ILoggingFields_AddBooleanArrayWithFormatAndTags(This,name,value,format,tags,arg4) (This)->lpVtbl->AddBooleanArrayWithFormatAndTags(This,name,value,format,tags,arg4)
#define ILoggingFields_AddString(This,name,value) (This)->lpVtbl->AddString(This,name,value)
#define ILoggingFields_AddStringWithFormat(This,name,value,format) (This)->lpVtbl->AddStringWithFormat(This,name,value,format)
#define ILoggingFields_AddStringWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddStringWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddStringArray(This,name,arg1,arg2) (This)->lpVtbl->AddStringArray(This,name,arg1,arg2)
#define ILoggingFields_AddStringArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddStringArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddStringArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddStringArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddGuid(This,name,value) (This)->lpVtbl->AddGuid(This,name,value)
#define ILoggingFields_AddGuidWithFormat(This,name,value,format) (This)->lpVtbl->AddGuidWithFormat(This,name,value,format)
#define ILoggingFields_AddGuidWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddGuidWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddGuidArray(This,name,arg1,arg2) (This)->lpVtbl->AddGuidArray(This,name,arg1,arg2)
#define ILoggingFields_AddGuidArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddGuidArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddGuidArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddGuidArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddDateTime(This,name,value) (This)->lpVtbl->AddDateTime(This,name,value)
#define ILoggingFields_AddDateTimeWithFormat(This,name,value,format) (This)->lpVtbl->AddDateTimeWithFormat(This,name,value,format)
#define ILoggingFields_AddDateTimeWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddDateTimeWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddDateTimeArray(This,name,arg1,arg2) (This)->lpVtbl->AddDateTimeArray(This,name,arg1,arg2)
#define ILoggingFields_AddDateTimeArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddDateTimeArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddDateTimeArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddDateTimeArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddTimeSpan(This,name,value) (This)->lpVtbl->AddTimeSpan(This,name,value)
#define ILoggingFields_AddTimeSpanWithFormat(This,name,value,format) (This)->lpVtbl->AddTimeSpanWithFormat(This,name,value,format)
#define ILoggingFields_AddTimeSpanWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddTimeSpanWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddTimeSpanArray(This,name,arg1,arg2) (This)->lpVtbl->AddTimeSpanArray(This,name,arg1,arg2)
#define ILoggingFields_AddTimeSpanArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddTimeSpanArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddTimeSpanArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddTimeSpanArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddPoint(This,name,value) (This)->lpVtbl->AddPoint(This,name,value)
#define ILoggingFields_AddPointWithFormat(This,name,value,format) (This)->lpVtbl->AddPointWithFormat(This,name,value,format)
#define ILoggingFields_AddPointWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddPointWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddPointArray(This,name,arg1,arg2) (This)->lpVtbl->AddPointArray(This,name,arg1,arg2)
#define ILoggingFields_AddPointArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddPointArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddPointArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddPointArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddSize(This,name,value) (This)->lpVtbl->AddSize(This,name,value)
#define ILoggingFields_AddSizeWithFormat(This,name,value,format) (This)->lpVtbl->AddSizeWithFormat(This,name,value,format)
#define ILoggingFields_AddSizeWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddSizeWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddSizeArray(This,name,arg1,arg2) (This)->lpVtbl->AddSizeArray(This,name,arg1,arg2)
#define ILoggingFields_AddSizeArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddSizeArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddSizeArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddSizeArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)
#define ILoggingFields_AddRect(This,name,value) (This)->lpVtbl->AddRect(This,name,value)
#define ILoggingFields_AddRectWithFormat(This,name,value,format) (This)->lpVtbl->AddRectWithFormat(This,name,value,format)
#define ILoggingFields_AddRectWithFormatAndTags(This,name,value,format,tags) (This)->lpVtbl->AddRectWithFormatAndTags(This,name,value,format,tags)
#define ILoggingFields_AddRectArray(This,name,arg1,arg2) (This)->lpVtbl->AddRectArray(This,name,arg1,arg2)
#define ILoggingFields_AddRectArrayWithFormat(This,name,format,arg2,arg3) (This)->lpVtbl->AddRectArrayWithFormat(This,name,format,arg2,arg3)
#define ILoggingFields_AddRectArrayWithFormatAndTags(This,name,format,tags,arg3,arg4) (This)->lpVtbl->AddRectArrayWithFormatAndTags(This,name,format,tags,arg3,arg4)

/* Windows.Foundation.Diagnostics.ILoggingOptions {90bc7850-0192-4f5d-ac26-006adaca12d8} */
DEFINE_GUID(IID_ILoggingOptions, 0x90bc7850, 0x0192, 0x4f5d, 0xac,0x26, 0x00,0x6a,0xda,0xca,0x12,0xd8);
#define ILoggingOptions __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingOptions
typedef struct ILoggingOptions ILoggingOptions;
typedef struct ILoggingOptionsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingOptions *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingOptions *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingOptions *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingOptions *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingOptions *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingOptions *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Keywords)(ILoggingOptions *This, INT64 *value);
    HRESULT (STDMETHODCALLTYPE *put_Keywords)(ILoggingOptions *This, INT64 value);
    HRESULT (STDMETHODCALLTYPE *get_Tags)(ILoggingOptions *This, INT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_Tags)(ILoggingOptions *This, INT32 value);
    HRESULT (STDMETHODCALLTYPE *get_Task)(ILoggingOptions *This, INT16 *value);
    HRESULT (STDMETHODCALLTYPE *put_Task)(ILoggingOptions *This, INT16 value);
    HRESULT (STDMETHODCALLTYPE *get_Opcode)(ILoggingOptions *This, LoggingOpcode *value);
    HRESULT (STDMETHODCALLTYPE *put_Opcode)(ILoggingOptions *This, LoggingOpcode value);
    HRESULT (STDMETHODCALLTYPE *get_ActivityId)(ILoggingOptions *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *put_ActivityId)(ILoggingOptions *This, GUID value);
    HRESULT (STDMETHODCALLTYPE *get_RelatedActivityId)(ILoggingOptions *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *put_RelatedActivityId)(ILoggingOptions *This, GUID value);
    END_INTERFACE
} ILoggingOptionsVtbl;
struct ILoggingOptions
{
    CONST_VTBL ILoggingOptionsVtbl *lpVtbl;
};
#define ILoggingOptions_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingOptions_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingOptions_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingOptions_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingOptions_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingOptions_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingOptions_get_Keywords(This,value) (This)->lpVtbl->get_Keywords(This,value)
#define ILoggingOptions_put_Keywords(This,value) (This)->lpVtbl->put_Keywords(This,value)
#define ILoggingOptions_get_Tags(This,value) (This)->lpVtbl->get_Tags(This,value)
#define ILoggingOptions_put_Tags(This,value) (This)->lpVtbl->put_Tags(This,value)
#define ILoggingOptions_get_Task(This,value) (This)->lpVtbl->get_Task(This,value)
#define ILoggingOptions_put_Task(This,value) (This)->lpVtbl->put_Task(This,value)
#define ILoggingOptions_get_Opcode(This,value) (This)->lpVtbl->get_Opcode(This,value)
#define ILoggingOptions_put_Opcode(This,value) (This)->lpVtbl->put_Opcode(This,value)
#define ILoggingOptions_get_ActivityId(This,value) (This)->lpVtbl->get_ActivityId(This,value)
#define ILoggingOptions_put_ActivityId(This,value) (This)->lpVtbl->put_ActivityId(This,value)
#define ILoggingOptions_get_RelatedActivityId(This,value) (This)->lpVtbl->get_RelatedActivityId(This,value)
#define ILoggingOptions_put_RelatedActivityId(This,value) (This)->lpVtbl->put_RelatedActivityId(This,value)

/* Windows.Foundation.Diagnostics.ILoggingOptionsFactory {d713c6cb-98ab-464b-9f22-a3268478368a} */
DEFINE_GUID(IID_ILoggingOptionsFactory, 0xd713c6cb, 0x98ab, 0x464b, 0x9f,0x22, 0xa3,0x26,0x84,0x78,0x36,0x8a);
#define ILoggingOptionsFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingOptionsFactory
typedef struct ILoggingOptionsFactory ILoggingOptionsFactory;
typedef struct ILoggingOptionsFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingOptionsFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingOptionsFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingOptionsFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingOptionsFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingOptionsFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingOptionsFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateWithKeywords)(ILoggingOptionsFactory *This, INT64 keywords, ILoggingOptions **result);
    END_INTERFACE
} ILoggingOptionsFactoryVtbl;
struct ILoggingOptionsFactory
{
    CONST_VTBL ILoggingOptionsFactoryVtbl *lpVtbl;
};
#define ILoggingOptionsFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingOptionsFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingOptionsFactory_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingOptionsFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingOptionsFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingOptionsFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingOptionsFactory_CreateWithKeywords(This,keywords,result) (This)->lpVtbl->CreateWithKeywords(This,keywords,result)

/* Windows.Foundation.Diagnostics.ILoggingChannelOptions {c3e847ff-0ebb-4a53-8c54-dec24926cb2c} */
DEFINE_GUID(IID_ILoggingChannelOptions, 0xc3e847ff, 0x0ebb, 0x4a53, 0x8c,0x54, 0xde,0xc2,0x49,0x26,0xcb,0x2c);
#define ILoggingChannelOptions __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelOptions
typedef struct ILoggingChannelOptions ILoggingChannelOptions;
typedef struct ILoggingChannelOptionsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannelOptions *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannelOptions *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannelOptions *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannelOptions *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannelOptions *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannelOptions *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Group)(ILoggingChannelOptions *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *put_Group)(ILoggingChannelOptions *This, GUID value);
    END_INTERFACE
} ILoggingChannelOptionsVtbl;
struct ILoggingChannelOptions
{
    CONST_VTBL ILoggingChannelOptionsVtbl *lpVtbl;
};
#define ILoggingChannelOptions_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannelOptions_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannelOptions_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannelOptions_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannelOptions_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannelOptions_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannelOptions_get_Group(This,value) (This)->lpVtbl->get_Group(This,value)
#define ILoggingChannelOptions_put_Group(This,value) (This)->lpVtbl->put_Group(This,value)

/* Windows.Foundation.Diagnostics.ILoggingChannelOptionsFactory {a93151da-7faf-4191-8755-5e86dc65d896} */
DEFINE_GUID(IID_ILoggingChannelOptionsFactory, 0xa93151da, 0x7faf, 0x4191, 0x87,0x55, 0x5e,0x86,0xdc,0x65,0xd8,0x96);
#define ILoggingChannelOptionsFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingChannelOptionsFactory
typedef struct ILoggingChannelOptionsFactory ILoggingChannelOptionsFactory;
typedef struct ILoggingChannelOptionsFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingChannelOptionsFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingChannelOptionsFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingChannelOptionsFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingChannelOptionsFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingChannelOptionsFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingChannelOptionsFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Create)(ILoggingChannelOptionsFactory *This, GUID group, ILoggingChannelOptions **result);
    END_INTERFACE
} ILoggingChannelOptionsFactoryVtbl;
struct ILoggingChannelOptionsFactory
{
    CONST_VTBL ILoggingChannelOptionsFactoryVtbl *lpVtbl;
};
#define ILoggingChannelOptionsFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingChannelOptionsFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingChannelOptionsFactory_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingChannelOptionsFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingChannelOptionsFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingChannelOptionsFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingChannelOptionsFactory_Create(This,group,result) (This)->lpVtbl->Create(This,group,result)

/* Windows.Foundation.Diagnostics.ILoggingActivity {bc032941-b766-4cb5-9848-97ac6ba6d60c} */
DEFINE_GUID(IID_ILoggingActivity, 0xbc032941, 0xb766, 0x4cb5, 0x98,0x48, 0x97,0xac,0x6b,0xa6,0xd6,0x0c);
#define ILoggingActivity __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivity
typedef struct ILoggingActivity ILoggingActivity;
typedef struct ILoggingActivityVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingActivity *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingActivity *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingActivity *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingActivity *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingActivity *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingActivity *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Name)(ILoggingActivity *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Id)(ILoggingActivity *This, GUID *value);
    END_INTERFACE
} ILoggingActivityVtbl;
struct ILoggingActivity
{
    CONST_VTBL ILoggingActivityVtbl *lpVtbl;
};
#define ILoggingActivity_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingActivity_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingActivity_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingActivity_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingActivity_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingActivity_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingActivity_get_Name(This,value) (This)->lpVtbl->get_Name(This,value)
#define ILoggingActivity_get_Id(This,value) (This)->lpVtbl->get_Id(This,value)

/* Windows.Foundation.Diagnostics.ILoggingActivity2 {26c29808-6322-456a-af82-80c8642f178b} */
DEFINE_GUID(IID_ILoggingActivity2, 0x26c29808, 0x6322, 0x456a, 0xaf,0x82, 0x80,0xc8,0x64,0x2f,0x17,0x8b);
#define ILoggingActivity2 __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivity2
typedef struct ILoggingActivity2 ILoggingActivity2;
typedef struct ILoggingActivity2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingActivity2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingActivity2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingActivity2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingActivity2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingActivity2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingActivity2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Channel)(ILoggingActivity2 *This, ILoggingChannel **value);
    HRESULT (STDMETHODCALLTYPE *StopActivity)(ILoggingActivity2 *This, HSTRING stopeventname);
    HRESULT (STDMETHODCALLTYPE *StopActivityWithFields)(ILoggingActivity2 *This, HSTRING stopeventname, ILoggingFields *fields);
    HRESULT (STDMETHODCALLTYPE *StopActivityWithFieldsAndOptions)(ILoggingActivity2 *This, HSTRING stopeventname, ILoggingFields *fields, ILoggingOptions *options);
    END_INTERFACE
} ILoggingActivity2Vtbl;
struct ILoggingActivity2
{
    CONST_VTBL ILoggingActivity2Vtbl *lpVtbl;
};
#define ILoggingActivity2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingActivity2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingActivity2_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingActivity2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingActivity2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingActivity2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingActivity2_get_Channel(This,value) (This)->lpVtbl->get_Channel(This,value)
#define ILoggingActivity2_StopActivity(This,stopeventname) (This)->lpVtbl->StopActivity(This,stopeventname)
#define ILoggingActivity2_StopActivityWithFields(This,stopeventname,fields) (This)->lpVtbl->StopActivityWithFields(This,stopeventname,fields)
#define ILoggingActivity2_StopActivityWithFieldsAndOptions(This,stopeventname,fields,options) (This)->lpVtbl->StopActivityWithFieldsAndOptions(This,stopeventname,fields,options)

/* Windows.Foundation.Diagnostics.ILoggingActivityFactory {6b33b483-e10a-4c58-97d5-10fb451074fb} */
DEFINE_GUID(IID_ILoggingActivityFactory, 0x6b33b483, 0xe10a, 0x4c58, 0x97,0xd5, 0x10,0xfb,0x45,0x10,0x74,0xfb);
#define ILoggingActivityFactory __x_ABI_CWindows_CFoundation_CDiagnostics_CILoggingActivityFactory
typedef struct ILoggingActivityFactory ILoggingActivityFactory;
typedef struct ILoggingActivityFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILoggingActivityFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILoggingActivityFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(ILoggingActivityFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILoggingActivityFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILoggingActivityFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILoggingActivityFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateLoggingActivity)(ILoggingActivityFactory *This, HSTRING activityname, ILoggingChannel *loggingchannel, ILoggingActivity **result);
    HRESULT (STDMETHODCALLTYPE *CreateLoggingActivityWithLevel)(ILoggingActivityFactory *This, HSTRING activityname, ILoggingChannel *loggingchannel, LoggingLevel level, ILoggingActivity **result);
    END_INTERFACE
} ILoggingActivityFactoryVtbl;
struct ILoggingActivityFactory
{
    CONST_VTBL ILoggingActivityFactoryVtbl *lpVtbl;
};
#define ILoggingActivityFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ILoggingActivityFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ILoggingActivityFactory_Release(This) (This)->lpVtbl->Release(This)
#define ILoggingActivityFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ILoggingActivityFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ILoggingActivityFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ILoggingActivityFactory_CreateLoggingActivity(This,activityname,loggingchannel,result) (This)->lpVtbl->CreateLoggingActivity(This,activityname,loggingchannel,result)
#define ILoggingActivityFactory_CreateLoggingActivityWithLevel(This,activityname,loggingchannel,level,result) (This)->lpVtbl->CreateLoggingActivityWithLevel(This,activityname,loggingchannel,level,result)

/* Windows.Foundation.Diagnostics.IAsyncCausalityTracerStatics {50850b26-267e-451b-a890-ab6a370245ee} */
DEFINE_GUID(IID_IAsyncCausalityTracerStatics, 0x50850b26, 0x267e, 0x451b, 0xa8,0x90, 0xab,0x6a,0x37,0x02,0x45,0xee);
#define IAsyncCausalityTracerStatics __x_ABI_CWindows_CFoundation_CDiagnostics_CIAsyncCausalityTracerStatics
typedef struct IAsyncCausalityTracerStatics IAsyncCausalityTracerStatics;
typedef struct IAsyncCausalityTracerStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IAsyncCausalityTracerStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IAsyncCausalityTracerStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IAsyncCausalityTracerStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IAsyncCausalityTracerStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IAsyncCausalityTracerStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IAsyncCausalityTracerStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *TraceOperationCreation)(IAsyncCausalityTracerStatics *This, CausalityTraceLevel tracelevel, CausalitySource source, GUID platformid, UINT64 operationid, HSTRING operationname, UINT64 relatedcontext);
    HRESULT (STDMETHODCALLTYPE *TraceOperationCompletion)(IAsyncCausalityTracerStatics *This, CausalityTraceLevel tracelevel, CausalitySource source, GUID platformid, UINT64 operationid, AsyncStatus status);
    HRESULT (STDMETHODCALLTYPE *TraceOperationRelation)(IAsyncCausalityTracerStatics *This, CausalityTraceLevel tracelevel, CausalitySource source, GUID platformid, UINT64 operationid, CausalityRelation relation);
    HRESULT (STDMETHODCALLTYPE *TraceSynchronousWorkStart)(IAsyncCausalityTracerStatics *This, CausalityTraceLevel tracelevel, CausalitySource source, GUID platformid, UINT64 operationid, CausalitySynchronousWork work);
    HRESULT (STDMETHODCALLTYPE *TraceSynchronousWorkCompletion)(IAsyncCausalityTracerStatics *This, CausalityTraceLevel tracelevel, CausalitySource source, CausalitySynchronousWork work);
    HRESULT (STDMETHODCALLTYPE *add_TracingStatusChanged)(IAsyncCausalityTracerStatics *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_TracingStatusChanged)(IAsyncCausalityTracerStatics *This, EventRegistrationToken token);
    END_INTERFACE
} IAsyncCausalityTracerStaticsVtbl;
struct IAsyncCausalityTracerStatics
{
    CONST_VTBL IAsyncCausalityTracerStaticsVtbl *lpVtbl;
};
#define IAsyncCausalityTracerStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IAsyncCausalityTracerStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IAsyncCausalityTracerStatics_Release(This) (This)->lpVtbl->Release(This)
#define IAsyncCausalityTracerStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IAsyncCausalityTracerStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IAsyncCausalityTracerStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IAsyncCausalityTracerStatics_TraceOperationCreation(This,tracelevel,source,platformid,operationid,operationname,relatedcontext) (This)->lpVtbl->TraceOperationCreation(This,tracelevel,source,platformid,operationid,operationname,relatedcontext)
#define IAsyncCausalityTracerStatics_TraceOperationCompletion(This,tracelevel,source,platformid,operationid,status) (This)->lpVtbl->TraceOperationCompletion(This,tracelevel,source,platformid,operationid,status)
#define IAsyncCausalityTracerStatics_TraceOperationRelation(This,tracelevel,source,platformid,operationid,relation) (This)->lpVtbl->TraceOperationRelation(This,tracelevel,source,platformid,operationid,relation)
#define IAsyncCausalityTracerStatics_TraceSynchronousWorkStart(This,tracelevel,source,platformid,operationid,work) (This)->lpVtbl->TraceSynchronousWorkStart(This,tracelevel,source,platformid,operationid,work)
#define IAsyncCausalityTracerStatics_TraceSynchronousWorkCompletion(This,tracelevel,source,work) (This)->lpVtbl->TraceSynchronousWorkCompletion(This,tracelevel,source,work)
#define IAsyncCausalityTracerStatics_add_TracingStatusChanged(This,handler,token) (This)->lpVtbl->add_TracingStatusChanged(This,handler,token)
#define IAsyncCausalityTracerStatics_remove_TracingStatusChanged(This,token) (This)->lpVtbl->remove_TracingStatusChanged(This,token)

/* Windows.Foundation.Diagnostics.ITracingStatusChangedEventArgs {410b7711-ff3b-477f-9c9a-d2efda302dc3} */
DEFINE_GUID(IID_ITracingStatusChangedEventArgs, 0x410b7711, 0xff3b, 0x477f, 0x9c,0x9a, 0xd2,0xef,0xda,0x30,0x2d,0xc3);
#define ITracingStatusChangedEventArgs __x_ABI_CWindows_CFoundation_CDiagnostics_CITracingStatusChangedEventArgs
typedef struct ITracingStatusChangedEventArgs ITracingStatusChangedEventArgs;
typedef struct ITracingStatusChangedEventArgsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ITracingStatusChangedEventArgs *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ITracingStatusChangedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(ITracingStatusChangedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ITracingStatusChangedEventArgs *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ITracingStatusChangedEventArgs *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ITracingStatusChangedEventArgs *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Enabled)(ITracingStatusChangedEventArgs *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *TraceLevel)(ITracingStatusChangedEventArgs *This, CausalityTraceLevel *result);
    END_INTERFACE
} ITracingStatusChangedEventArgsVtbl;
struct ITracingStatusChangedEventArgs
{
    CONST_VTBL ITracingStatusChangedEventArgsVtbl *lpVtbl;
};
#define ITracingStatusChangedEventArgs_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ITracingStatusChangedEventArgs_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ITracingStatusChangedEventArgs_Release(This) (This)->lpVtbl->Release(This)
#define ITracingStatusChangedEventArgs_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ITracingStatusChangedEventArgs_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ITracingStatusChangedEventArgs_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ITracingStatusChangedEventArgs_get_Enabled(This,value) (This)->lpVtbl->get_Enabled(This,value)
#define ITracingStatusChangedEventArgs_TraceLevel(This,result) (This)->lpVtbl->TraceLevel(This,result)

/* --- Windows.ApplicationModel.ExtendedExecution (ApplicationModel_ExtendedExecution_mod.rs) --- */
/* Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionReason */
typedef enum __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionReason
{
    ExtendedExecutionReason_Unspecified = 0,
    ExtendedExecutionReason_LocationTracking = 1,
    ExtendedExecutionReason_SavingData = 2
} __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionReason;
#define ExtendedExecutionReason __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionReason

/* Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionResult */
typedef enum __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionResult
{
    ExtendedExecutionResult_Allowed = 0,
    ExtendedExecutionResult_Denied = 1
} __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionResult;
#define ExtendedExecutionResult __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionResult

/* Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionRevokedReason */
typedef enum __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionRevokedReason
{
    ExtendedExecutionRevokedReason_Resumed = 0,
    ExtendedExecutionRevokedReason_SystemPolicy = 1
} __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionRevokedReason;
#define ExtendedExecutionRevokedReason __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CExtendedExecutionRevokedReason

/* Windows.ApplicationModel.ExtendedExecution.IExtendedExecutionSession {af908a2d-118b-48f1-9308-0c4fc41e200f} */
DEFINE_GUID(IID_IExtendedExecutionSession, 0xaf908a2d, 0x118b, 0x48f1, 0x93,0x08, 0x0c,0x4f,0xc4,0x1e,0x20,0x0f);
#define IExtendedExecutionSession __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CIExtendedExecutionSession
typedef struct IExtendedExecutionSession IExtendedExecutionSession;
typedef struct IExtendedExecutionSessionVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IExtendedExecutionSession *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IExtendedExecutionSession *This);
    ULONG (STDMETHODCALLTYPE *Release)(IExtendedExecutionSession *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IExtendedExecutionSession *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IExtendedExecutionSession *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IExtendedExecutionSession *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Reason)(IExtendedExecutionSession *This, ExtendedExecutionReason *value);
    HRESULT (STDMETHODCALLTYPE *put_Reason)(IExtendedExecutionSession *This, ExtendedExecutionReason value);
    HRESULT (STDMETHODCALLTYPE *get_Description)(IExtendedExecutionSession *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_Description)(IExtendedExecutionSession *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_PercentProgress)(IExtendedExecutionSession *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_PercentProgress)(IExtendedExecutionSession *This, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *add_Revoked)(IExtendedExecutionSession *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_Revoked)(IExtendedExecutionSession *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *RequestExtensionAsync)(IExtendedExecutionSession *This, void **result);
    END_INTERFACE
} IExtendedExecutionSessionVtbl;
struct IExtendedExecutionSession
{
    CONST_VTBL IExtendedExecutionSessionVtbl *lpVtbl;
};
#define IExtendedExecutionSession_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IExtendedExecutionSession_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IExtendedExecutionSession_Release(This) (This)->lpVtbl->Release(This)
#define IExtendedExecutionSession_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IExtendedExecutionSession_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IExtendedExecutionSession_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IExtendedExecutionSession_get_Reason(This,value) (This)->lpVtbl->get_Reason(This,value)
#define IExtendedExecutionSession_put_Reason(This,value) (This)->lpVtbl->put_Reason(This,value)
#define IExtendedExecutionSession_get_Description(This,value) (This)->lpVtbl->get_Description(This,value)
#define IExtendedExecutionSession_put_Description(This,value) (This)->lpVtbl->put_Description(This,value)
#define IExtendedExecutionSession_get_PercentProgress(This,value) (This)->lpVtbl->get_PercentProgress(This,value)
#define IExtendedExecutionSession_put_PercentProgress(This,value) (This)->lpVtbl->put_PercentProgress(This,value)
#define IExtendedExecutionSession_add_Revoked(This,handler,token) (This)->lpVtbl->add_Revoked(This,handler,token)
#define IExtendedExecutionSession_remove_Revoked(This,token) (This)->lpVtbl->remove_Revoked(This,token)
#define IExtendedExecutionSession_RequestExtensionAsync(This,result) (This)->lpVtbl->RequestExtensionAsync(This,result)

/* Windows.ApplicationModel.ExtendedExecution.IExtendedExecutionRevokedEventArgs {bfbc9f16-63b5-4c0b-aad6-828af5373ec3} */
DEFINE_GUID(IID_IExtendedExecutionRevokedEventArgs, 0xbfbc9f16, 0x63b5, 0x4c0b, 0xaa,0xd6, 0x82,0x8a,0xf5,0x37,0x3e,0xc3);
#define IExtendedExecutionRevokedEventArgs __x_ABI_CWindows_CApplicationModel_CExtendedExecution_CIExtendedExecutionRevokedEventArgs
typedef struct IExtendedExecutionRevokedEventArgs IExtendedExecutionRevokedEventArgs;
typedef struct IExtendedExecutionRevokedEventArgsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IExtendedExecutionRevokedEventArgs *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IExtendedExecutionRevokedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(IExtendedExecutionRevokedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IExtendedExecutionRevokedEventArgs *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IExtendedExecutionRevokedEventArgs *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IExtendedExecutionRevokedEventArgs *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Reason)(IExtendedExecutionRevokedEventArgs *This, ExtendedExecutionRevokedReason *value);
    END_INTERFACE
} IExtendedExecutionRevokedEventArgsVtbl;
struct IExtendedExecutionRevokedEventArgs
{
    CONST_VTBL IExtendedExecutionRevokedEventArgsVtbl *lpVtbl;
};
#define IExtendedExecutionRevokedEventArgs_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IExtendedExecutionRevokedEventArgs_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IExtendedExecutionRevokedEventArgs_Release(This) (This)->lpVtbl->Release(This)
#define IExtendedExecutionRevokedEventArgs_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IExtendedExecutionRevokedEventArgs_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IExtendedExecutionRevokedEventArgs_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IExtendedExecutionRevokedEventArgs_get_Reason(This,value) (This)->lpVtbl->get_Reason(This,value)

/* --- Windows.ApplicationModel.Resources.Core (ApplicationModel_Resources_Core_mod.rs) --- */
/* Windows.ApplicationModel.Resources.Core.ResourceQualifierPersistence */
typedef enum __x_ABI_CWindows_CApplicationModel_CResources_CCore_CResourceQualifierPersistence
{
    ResourceQualifierPersistence_None = 0,
    ResourceQualifierPersistence_LocalMachine = 1
} __x_ABI_CWindows_CApplicationModel_CResources_CCore_CResourceQualifierPersistence;
#define ResourceQualifierPersistence __x_ABI_CWindows_CApplicationModel_CResources_CCore_CResourceQualifierPersistence

/* Windows.ApplicationModel.Resources.Core.IResourceContext {2fa22f4b-707e-4b27-ad0d-d0d8cd468fd2} */
DEFINE_GUID(IID_IResourceContext, 0x2fa22f4b, 0x707e, 0x4b27, 0xad,0x0d, 0xd0,0xd8,0xcd,0x46,0x8f,0xd2);
#define IResourceContext __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContext
typedef struct IResourceContext IResourceContext;
typedef struct IResourceContextVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IResourceContext *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IResourceContext *This);
    ULONG (STDMETHODCALLTYPE *Release)(IResourceContext *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IResourceContext *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IResourceContext *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IResourceContext *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_QualifierValues)(IResourceContext *This, IObservableMap_HSTRING_HSTRING **value);
    HRESULT (STDMETHODCALLTYPE *Reset)(IResourceContext *This);
    HRESULT (STDMETHODCALLTYPE *ResetQualifierValues)(IResourceContext *This, IIterable_HSTRING *qualifiernames);
    HRESULT (STDMETHODCALLTYPE *OverrideToMatch)(IResourceContext *This, IUnknown *qualifiers);
    HRESULT (STDMETHODCALLTYPE *Clone)(IResourceContext *This, IResourceContext **result);
    HRESULT (STDMETHODCALLTYPE *get_Languages)(IResourceContext *This, IVectorView_HSTRING **value);
    HRESULT (STDMETHODCALLTYPE *put_Languages)(IResourceContext *This, IVectorView_HSTRING *value);
    END_INTERFACE
} IResourceContextVtbl;
struct IResourceContext
{
    CONST_VTBL IResourceContextVtbl *lpVtbl;
};
#define IResourceContext_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IResourceContext_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IResourceContext_Release(This) (This)->lpVtbl->Release(This)
#define IResourceContext_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IResourceContext_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IResourceContext_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IResourceContext_get_QualifierValues(This,value) (This)->lpVtbl->get_QualifierValues(This,value)
#define IResourceContext_Reset(This) (This)->lpVtbl->Reset(This)
#define IResourceContext_ResetQualifierValues(This,qualifiernames) (This)->lpVtbl->ResetQualifierValues(This,qualifiernames)
#define IResourceContext_OverrideToMatch(This,qualifiers) (This)->lpVtbl->OverrideToMatch(This,qualifiers)
#define IResourceContext_Clone(This,result) (This)->lpVtbl->Clone(This,result)
#define IResourceContext_get_Languages(This,value) (This)->lpVtbl->get_Languages(This,value)
#define IResourceContext_put_Languages(This,value) (This)->lpVtbl->put_Languages(This,value)

/* Windows.ApplicationModel.Resources.Core.IResourceContextStatics {98be9d6c-6338-4b31-99df-b2b442f17149} */
DEFINE_GUID(IID_IResourceContextStatics, 0x98be9d6c, 0x6338, 0x4b31, 0x99,0xdf, 0xb2,0xb4,0x42,0xf1,0x71,0x49);
#define IResourceContextStatics __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics
typedef struct IResourceContextStatics IResourceContextStatics;
typedef struct IResourceContextStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IResourceContextStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IResourceContextStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IResourceContextStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IResourceContextStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IResourceContextStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IResourceContextStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateMatchingContext)(IResourceContextStatics *This, IUnknown *result, IResourceContext **result1);
    END_INTERFACE
} IResourceContextStaticsVtbl;
struct IResourceContextStatics
{
    CONST_VTBL IResourceContextStaticsVtbl *lpVtbl;
};
#define IResourceContextStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IResourceContextStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IResourceContextStatics_Release(This) (This)->lpVtbl->Release(This)
#define IResourceContextStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IResourceContextStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IResourceContextStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IResourceContextStatics_CreateMatchingContext(This,result,result1) (This)->lpVtbl->CreateMatchingContext(This,result,result1)

/* Windows.ApplicationModel.Resources.Core.IResourceContextStatics2 {41f752ef-12af-41b9-ab36-b1eb4b512460} */
DEFINE_GUID(IID_IResourceContextStatics2, 0x41f752ef, 0x12af, 0x41b9, 0xab,0x36, 0xb1,0xeb,0x4b,0x51,0x24,0x60);
#define IResourceContextStatics2 __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics2
typedef struct IResourceContextStatics2 IResourceContextStatics2;
typedef struct IResourceContextStatics2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IResourceContextStatics2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IResourceContextStatics2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IResourceContextStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IResourceContextStatics2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IResourceContextStatics2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IResourceContextStatics2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetForCurrentView)(IResourceContextStatics2 *This, IResourceContext **result);
    HRESULT (STDMETHODCALLTYPE *SetGlobalQualifierValue)(IResourceContextStatics2 *This, HSTRING key, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *ResetGlobalQualifierValues)(IResourceContextStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *ResetGlobalQualifierValuesForSpecifiedQualifiers)(IResourceContextStatics2 *This, IIterable_HSTRING *qualifiernames);
    HRESULT (STDMETHODCALLTYPE *GetForViewIndependentUse)(IResourceContextStatics2 *This, IResourceContext **result);
    END_INTERFACE
} IResourceContextStatics2Vtbl;
struct IResourceContextStatics2
{
    CONST_VTBL IResourceContextStatics2Vtbl *lpVtbl;
};
#define IResourceContextStatics2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IResourceContextStatics2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IResourceContextStatics2_Release(This) (This)->lpVtbl->Release(This)
#define IResourceContextStatics2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IResourceContextStatics2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IResourceContextStatics2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IResourceContextStatics2_GetForCurrentView(This,result) (This)->lpVtbl->GetForCurrentView(This,result)
#define IResourceContextStatics2_SetGlobalQualifierValue(This,key,value) (This)->lpVtbl->SetGlobalQualifierValue(This,key,value)
#define IResourceContextStatics2_ResetGlobalQualifierValues(This) (This)->lpVtbl->ResetGlobalQualifierValues(This)
#define IResourceContextStatics2_ResetGlobalQualifierValuesForSpecifiedQualifiers(This,qualifiernames) (This)->lpVtbl->ResetGlobalQualifierValuesForSpecifiedQualifiers(This,qualifiernames)
#define IResourceContextStatics2_GetForViewIndependentUse(This,result) (This)->lpVtbl->GetForViewIndependentUse(This,result)

/* Windows.ApplicationModel.Resources.Core.IResourceContextStatics3 {20cf492c-af0f-450b-9da6-106dd0c29a39} */
DEFINE_GUID(IID_IResourceContextStatics3, 0x20cf492c, 0xaf0f, 0x450b, 0x9d,0xa6, 0x10,0x6d,0xd0,0xc2,0x9a,0x39);
#define IResourceContextStatics3 __x_ABI_CWindows_CApplicationModel_CResources_CCore_CIResourceContextStatics3
typedef struct IResourceContextStatics3 IResourceContextStatics3;
typedef struct IResourceContextStatics3Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IResourceContextStatics3 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IResourceContextStatics3 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IResourceContextStatics3 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IResourceContextStatics3 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IResourceContextStatics3 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IResourceContextStatics3 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *SetGlobalQualifierValueWithPersistence)(IResourceContextStatics3 *This, HSTRING key, HSTRING value, ResourceQualifierPersistence persistence);
    END_INTERFACE
} IResourceContextStatics3Vtbl;
struct IResourceContextStatics3
{
    CONST_VTBL IResourceContextStatics3Vtbl *lpVtbl;
};
#define IResourceContextStatics3_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IResourceContextStatics3_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IResourceContextStatics3_Release(This) (This)->lpVtbl->Release(This)
#define IResourceContextStatics3_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IResourceContextStatics3_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IResourceContextStatics3_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IResourceContextStatics3_SetGlobalQualifierValueWithPersistence(This,key,value,persistence) (This)->lpVtbl->SetGlobalQualifierValueWithPersistence(This,key,value,persistence)

/* --- Windows.UI.Popups (UI_Popups_mod.rs) --- */
/* Windows.UI.Popups.MessageDialogOptions */
typedef enum __x_ABI_CWindows_CUI_CPopups_CMessageDialogOptions
{
    MessageDialogOptions_None = 0,
    MessageDialogOptions_AcceptUserInputAfterDelay = 1
} __x_ABI_CWindows_CUI_CPopups_CMessageDialogOptions;
#define MessageDialogOptions __x_ABI_CWindows_CUI_CPopups_CMessageDialogOptions

/* Windows.UI.Popups.IMessageDialog {33f59b01-5325-43ab-9ab3-bdae440e4121} */
DEFINE_GUID(IID_IMessageDialog, 0x33f59b01, 0x5325, 0x43ab, 0x9a,0xb3, 0xbd,0xae,0x44,0x0e,0x41,0x21);
#define IMessageDialog __x_ABI_CWindows_CUI_CPopups_CIMessageDialog
typedef struct IMessageDialog IMessageDialog;
typedef struct IMessageDialogVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMessageDialog *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMessageDialog *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMessageDialog *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IMessageDialog *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IMessageDialog *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IMessageDialog *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Title)(IMessageDialog *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_Title)(IMessageDialog *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_Commands)(IMessageDialog *This, IVector_IUICommand **value);
    HRESULT (STDMETHODCALLTYPE *get_DefaultCommandIndex)(IMessageDialog *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_DefaultCommandIndex)(IMessageDialog *This, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *get_CancelCommandIndex)(IMessageDialog *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *put_CancelCommandIndex)(IMessageDialog *This, UINT32 value);
    HRESULT (STDMETHODCALLTYPE *get_Content)(IMessageDialog *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_Content)(IMessageDialog *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *ShowAsync)(IMessageDialog *This, IAsyncOperation_IUICommand **result);
    HRESULT (STDMETHODCALLTYPE *get_Options)(IMessageDialog *This, MessageDialogOptions *value);
    HRESULT (STDMETHODCALLTYPE *put_Options)(IMessageDialog *This, MessageDialogOptions value);
    END_INTERFACE
} IMessageDialogVtbl;
struct IMessageDialog
{
    CONST_VTBL IMessageDialogVtbl *lpVtbl;
};
#define IMessageDialog_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IMessageDialog_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IMessageDialog_Release(This) (This)->lpVtbl->Release(This)
#define IMessageDialog_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IMessageDialog_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IMessageDialog_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IMessageDialog_get_Title(This,value) (This)->lpVtbl->get_Title(This,value)
#define IMessageDialog_put_Title(This,value) (This)->lpVtbl->put_Title(This,value)
#define IMessageDialog_get_Commands(This,value) (This)->lpVtbl->get_Commands(This,value)
#define IMessageDialog_get_DefaultCommandIndex(This,value) (This)->lpVtbl->get_DefaultCommandIndex(This,value)
#define IMessageDialog_put_DefaultCommandIndex(This,value) (This)->lpVtbl->put_DefaultCommandIndex(This,value)
#define IMessageDialog_get_CancelCommandIndex(This,value) (This)->lpVtbl->get_CancelCommandIndex(This,value)
#define IMessageDialog_put_CancelCommandIndex(This,value) (This)->lpVtbl->put_CancelCommandIndex(This,value)
#define IMessageDialog_get_Content(This,value) (This)->lpVtbl->get_Content(This,value)
#define IMessageDialog_put_Content(This,value) (This)->lpVtbl->put_Content(This,value)
#define IMessageDialog_ShowAsync(This,result) (This)->lpVtbl->ShowAsync(This,result)
#define IMessageDialog_get_Options(This,value) (This)->lpVtbl->get_Options(This,value)
#define IMessageDialog_put_Options(This,value) (This)->lpVtbl->put_Options(This,value)

/* Windows.UI.Popups.IMessageDialogFactory {2d161777-a66f-4ea5-bb87-793ffa4941f2} */
DEFINE_GUID(IID_IMessageDialogFactory, 0x2d161777, 0xa66f, 0x4ea5, 0xbb,0x87, 0x79,0x3f,0xfa,0x49,0x41,0xf2);
#define IMessageDialogFactory __x_ABI_CWindows_CUI_CPopups_CIMessageDialogFactory
typedef struct IMessageDialogFactory IMessageDialogFactory;
typedef struct IMessageDialogFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMessageDialogFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMessageDialogFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMessageDialogFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IMessageDialogFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IMessageDialogFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IMessageDialogFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Create)(IMessageDialogFactory *This, HSTRING content, IMessageDialog **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithTitle)(IMessageDialogFactory *This, HSTRING content, HSTRING title, IMessageDialog **result);
    END_INTERFACE
} IMessageDialogFactoryVtbl;
struct IMessageDialogFactory
{
    CONST_VTBL IMessageDialogFactoryVtbl *lpVtbl;
};
#define IMessageDialogFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IMessageDialogFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IMessageDialogFactory_Release(This) (This)->lpVtbl->Release(This)
#define IMessageDialogFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IMessageDialogFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IMessageDialogFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IMessageDialogFactory_Create(This,content,result) (This)->lpVtbl->Create(This,content,result)
#define IMessageDialogFactory_CreateWithTitle(This,content,title,result) (This)->lpVtbl->CreateWithTitle(This,content,title,result)

/* Windows.UI.Popups.IUICommand {4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f} */
DEFINE_GUID(IID_IUICommand, 0x4ff93a75, 0x4145, 0x47ff, 0xac,0x7f, 0xdf,0xf1,0xc1,0xfa,0x5b,0x0f);
#define IUICommand __x_ABI_CWindows_CUI_CPopups_CIUICommand
typedef struct IUICommand IUICommand;
typedef struct IUICommandVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUICommand *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUICommand *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUICommand *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IUICommand *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IUICommand *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IUICommand *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Label)(IUICommand *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_Label)(IUICommand *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_Invoked)(IUICommand *This, IUICommandInvokedHandler **value);
    HRESULT (STDMETHODCALLTYPE *put_Invoked)(IUICommand *This, IUICommandInvokedHandler *value);
    HRESULT (STDMETHODCALLTYPE *get_Id)(IUICommand *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *put_Id)(IUICommand *This, IInspectable *value);
    END_INTERFACE
} IUICommandVtbl;
struct IUICommand
{
    CONST_VTBL IUICommandVtbl *lpVtbl;
};
#define IUICommand_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IUICommand_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IUICommand_Release(This) (This)->lpVtbl->Release(This)
#define IUICommand_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IUICommand_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IUICommand_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IUICommand_get_Label(This,value) (This)->lpVtbl->get_Label(This,value)
#define IUICommand_put_Label(This,value) (This)->lpVtbl->put_Label(This,value)
#define IUICommand_get_Invoked(This,value) (This)->lpVtbl->get_Invoked(This,value)
#define IUICommand_put_Invoked(This,value) (This)->lpVtbl->put_Invoked(This,value)
#define IUICommand_get_Id(This,value) (This)->lpVtbl->get_Id(This,value)
#define IUICommand_put_Id(This,value) (This)->lpVtbl->put_Id(This,value)

/* Windows.UI.Popups.IUICommandFactory {a21a8189-26b0-4676-ae94-54041bc125e8} */
DEFINE_GUID(IID_IUICommandFactory, 0xa21a8189, 0x26b0, 0x4676, 0xae,0x94, 0x54,0x04,0x1b,0xc1,0x25,0xe8);
#define IUICommandFactory __x_ABI_CWindows_CUI_CPopups_CIUICommandFactory
typedef struct IUICommandFactory IUICommandFactory;
typedef struct IUICommandFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUICommandFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUICommandFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUICommandFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IUICommandFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IUICommandFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IUICommandFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Create)(IUICommandFactory *This, HSTRING label, IUICommand **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithHandler)(IUICommandFactory *This, HSTRING label, IUICommandInvokedHandler *action, IUICommand **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithHandlerAndId)(IUICommandFactory *This, HSTRING label, IUICommandInvokedHandler *action, IInspectable *commandid, IUICommand **result);
    END_INTERFACE
} IUICommandFactoryVtbl;
struct IUICommandFactory
{
    CONST_VTBL IUICommandFactoryVtbl *lpVtbl;
};
#define IUICommandFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IUICommandFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IUICommandFactory_Release(This) (This)->lpVtbl->Release(This)
#define IUICommandFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IUICommandFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IUICommandFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IUICommandFactory_Create(This,label,result) (This)->lpVtbl->Create(This,label,result)
#define IUICommandFactory_CreateWithHandler(This,label,action,result) (This)->lpVtbl->CreateWithHandler(This,label,action,result)
#define IUICommandFactory_CreateWithHandlerAndId(This,label,action,commandid,result) (This)->lpVtbl->CreateWithHandlerAndId(This,label,action,commandid,result)

/* Windows.UI.Popups.UICommandInvokedHandler {daf77a4f-c27a-4298-9ac6-2922c45e7da6} */
DEFINE_GUID(IID_IUICommandInvokedHandler, 0xdaf77a4f, 0xc27a, 0x4298, 0x9a,0xc6, 0x29,0x22,0xc4,0x5e,0x7d,0xa6);
#define IUICommandInvokedHandler __x_ABI_CWindows_CUI_CPopups_CIUICommandInvokedHandler
typedef struct IUICommandInvokedHandler IUICommandInvokedHandler;
typedef struct IUICommandInvokedHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUICommandInvokedHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUICommandInvokedHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUICommandInvokedHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(IUICommandInvokedHandler *This, IUICommand *command);
    END_INTERFACE
} IUICommandInvokedHandlerVtbl;
struct IUICommandInvokedHandler
{
    CONST_VTBL IUICommandInvokedHandlerVtbl *lpVtbl;
};
#define IUICommandInvokedHandler_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IUICommandInvokedHandler_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IUICommandInvokedHandler_Release(This) (This)->lpVtbl->Release(This)
#define IUICommandInvokedHandler_Invoke(This,command) (This)->lpVtbl->Invoke(This,command)

/* --- Windows.UI.Core (UI_Core_mod.rs) --- */
/* Windows.UI.Core.AppViewBackButtonVisibility */
typedef enum __x_ABI_CWindows_CUI_CCore_CAppViewBackButtonVisibility
{
    AppViewBackButtonVisibility_Visible = 0,
    AppViewBackButtonVisibility_Collapsed = 1,
    AppViewBackButtonVisibility_Disabled = 2
} __x_ABI_CWindows_CUI_CCore_CAppViewBackButtonVisibility;
#define AppViewBackButtonVisibility __x_ABI_CWindows_CUI_CCore_CAppViewBackButtonVisibility

/* Windows.UI.Core.ISystemNavigationManager {93023118-cf50-42a6-9706-69107fa122e1} */
DEFINE_GUID(IID_ISystemNavigationManager, 0x93023118, 0xcf50, 0x42a6, 0x97,0x06, 0x69,0x10,0x7f,0xa1,0x22,0xe1);
#define ISystemNavigationManager __x_ABI_CWindows_CUI_CCore_CISystemNavigationManager
typedef struct ISystemNavigationManager ISystemNavigationManager;
typedef struct ISystemNavigationManagerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISystemNavigationManager *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISystemNavigationManager *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISystemNavigationManager *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISystemNavigationManager *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISystemNavigationManager *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISystemNavigationManager *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *add_BackRequested)(ISystemNavigationManager *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_BackRequested)(ISystemNavigationManager *This, EventRegistrationToken token);
    END_INTERFACE
} ISystemNavigationManagerVtbl;
struct ISystemNavigationManager
{
    CONST_VTBL ISystemNavigationManagerVtbl *lpVtbl;
};
#define ISystemNavigationManager_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ISystemNavigationManager_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ISystemNavigationManager_Release(This) (This)->lpVtbl->Release(This)
#define ISystemNavigationManager_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ISystemNavigationManager_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ISystemNavigationManager_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ISystemNavigationManager_add_BackRequested(This,handler,token) (This)->lpVtbl->add_BackRequested(This,handler,token)
#define ISystemNavigationManager_remove_BackRequested(This,token) (This)->lpVtbl->remove_BackRequested(This,token)

/* Windows.UI.Core.ISystemNavigationManager2 {8c510401-67be-49ae-9509-671c1e54a389} */
DEFINE_GUID(IID_ISystemNavigationManager2, 0x8c510401, 0x67be, 0x49ae, 0x95,0x09, 0x67,0x1c,0x1e,0x54,0xa3,0x89);
#define ISystemNavigationManager2 __x_ABI_CWindows_CUI_CCore_CISystemNavigationManager2
typedef struct ISystemNavigationManager2 ISystemNavigationManager2;
typedef struct ISystemNavigationManager2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISystemNavigationManager2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISystemNavigationManager2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISystemNavigationManager2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISystemNavigationManager2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISystemNavigationManager2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISystemNavigationManager2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_AppViewBackButtonVisibility)(ISystemNavigationManager2 *This, AppViewBackButtonVisibility *value);
    HRESULT (STDMETHODCALLTYPE *put_AppViewBackButtonVisibility)(ISystemNavigationManager2 *This, AppViewBackButtonVisibility value);
    END_INTERFACE
} ISystemNavigationManager2Vtbl;
struct ISystemNavigationManager2
{
    CONST_VTBL ISystemNavigationManager2Vtbl *lpVtbl;
};
#define ISystemNavigationManager2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ISystemNavigationManager2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ISystemNavigationManager2_Release(This) (This)->lpVtbl->Release(This)
#define ISystemNavigationManager2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ISystemNavigationManager2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ISystemNavigationManager2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ISystemNavigationManager2_get_AppViewBackButtonVisibility(This,value) (This)->lpVtbl->get_AppViewBackButtonVisibility(This,value)
#define ISystemNavigationManager2_put_AppViewBackButtonVisibility(This,value) (This)->lpVtbl->put_AppViewBackButtonVisibility(This,value)

/* Windows.UI.Core.ISystemNavigationManagerStatics {dc52b5ce-bee0-4305-8c54-68228ed683b5} */
DEFINE_GUID(IID_ISystemNavigationManagerStatics, 0xdc52b5ce, 0xbee0, 0x4305, 0x8c,0x54, 0x68,0x22,0x8e,0xd6,0x83,0xb5);
#define ISystemNavigationManagerStatics __x_ABI_CWindows_CUI_CCore_CISystemNavigationManagerStatics
typedef struct ISystemNavigationManagerStatics ISystemNavigationManagerStatics;
typedef struct ISystemNavigationManagerStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISystemNavigationManagerStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISystemNavigationManagerStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(ISystemNavigationManagerStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISystemNavigationManagerStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISystemNavigationManagerStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISystemNavigationManagerStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetForCurrentView)(ISystemNavigationManagerStatics *This, ISystemNavigationManager **result);
    END_INTERFACE
} ISystemNavigationManagerStaticsVtbl;
struct ISystemNavigationManagerStatics
{
    CONST_VTBL ISystemNavigationManagerStaticsVtbl *lpVtbl;
};
#define ISystemNavigationManagerStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define ISystemNavigationManagerStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ISystemNavigationManagerStatics_Release(This) (This)->lpVtbl->Release(This)
#define ISystemNavigationManagerStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define ISystemNavigationManagerStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define ISystemNavigationManagerStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define ISystemNavigationManagerStatics_GetForCurrentView(This,result) (This)->lpVtbl->GetForCurrentView(This,result)

/* Windows.UI.Core.IBackRequestedEventArgs {d603d28a-e411-4a4e-ba41-6a327a8675bc} */
DEFINE_GUID(IID_IBackRequestedEventArgs, 0xd603d28a, 0xe411, 0x4a4e, 0xba,0x41, 0x6a,0x32,0x7a,0x86,0x75,0xbc);
#define IBackRequestedEventArgs __x_ABI_CWindows_CUI_CCore_CIBackRequestedEventArgs
typedef struct IBackRequestedEventArgs IBackRequestedEventArgs;
typedef struct IBackRequestedEventArgsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IBackRequestedEventArgs *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IBackRequestedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(IBackRequestedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IBackRequestedEventArgs *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IBackRequestedEventArgs *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IBackRequestedEventArgs *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Handled)(IBackRequestedEventArgs *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *put_Handled)(IBackRequestedEventArgs *This, boolean value);
    END_INTERFACE
} IBackRequestedEventArgsVtbl;
struct IBackRequestedEventArgs
{
    CONST_VTBL IBackRequestedEventArgsVtbl *lpVtbl;
};
#define IBackRequestedEventArgs_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IBackRequestedEventArgs_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IBackRequestedEventArgs_Release(This) (This)->lpVtbl->Release(This)
#define IBackRequestedEventArgs_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IBackRequestedEventArgs_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IBackRequestedEventArgs_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IBackRequestedEventArgs_get_Handled(This,value) (This)->lpVtbl->get_Handled(This,value)
#define IBackRequestedEventArgs_put_Handled(This,value) (This)->lpVtbl->put_Handled(This,value)

/* --- Windows.Devices.Input (Devices_Input_mod.rs) --- */
/* Windows.Devices.Input.MouseDelta */
typedef struct __x_ABI_CWindows_CDevices_CInput_CMouseDelta
{
    INT32 X;
    INT32 Y;
} __x_ABI_CWindows_CDevices_CInput_CMouseDelta;
#define MouseDelta __x_ABI_CWindows_CDevices_CInput_CMouseDelta

/* Windows.Devices.Input.IMouseDeviceStatics {484a9045-6d70-49db-8e68-46ffbd17d38d} */
DEFINE_GUID(IID_IMouseDeviceStatics, 0x484a9045, 0x6d70, 0x49db, 0x8e,0x68, 0x46,0xff,0xbd,0x17,0xd3,0x8d);
#define IMouseDeviceStatics __x_ABI_CWindows_CDevices_CInput_CIMouseDeviceStatics
typedef struct IMouseDeviceStatics IMouseDeviceStatics;
typedef struct IMouseDeviceStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMouseDeviceStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMouseDeviceStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMouseDeviceStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IMouseDeviceStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IMouseDeviceStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IMouseDeviceStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetForCurrentView)(IMouseDeviceStatics *This, IMouseDevice **result);
    END_INTERFACE
} IMouseDeviceStaticsVtbl;
struct IMouseDeviceStatics
{
    CONST_VTBL IMouseDeviceStaticsVtbl *lpVtbl;
};
#define IMouseDeviceStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IMouseDeviceStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IMouseDeviceStatics_Release(This) (This)->lpVtbl->Release(This)
#define IMouseDeviceStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IMouseDeviceStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IMouseDeviceStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IMouseDeviceStatics_GetForCurrentView(This,result) (This)->lpVtbl->GetForCurrentView(This,result)

/* Windows.Devices.Input.IMouseDevice {88edf458-f2c8-49f4-be1f-c256b388bc11} */
DEFINE_GUID(IID_IMouseDevice, 0x88edf458, 0xf2c8, 0x49f4, 0xbe,0x1f, 0xc2,0x56,0xb3,0x88,0xbc,0x11);
#define IMouseDevice __x_ABI_CWindows_CDevices_CInput_CIMouseDevice
typedef struct IMouseDevice IMouseDevice;
typedef struct IMouseDeviceVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMouseDevice *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMouseDevice *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMouseDevice *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IMouseDevice *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IMouseDevice *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IMouseDevice *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *add_MouseMoved)(IMouseDevice *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_MouseMoved)(IMouseDevice *This, EventRegistrationToken token);
    END_INTERFACE
} IMouseDeviceVtbl;
struct IMouseDevice
{
    CONST_VTBL IMouseDeviceVtbl *lpVtbl;
};
#define IMouseDevice_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IMouseDevice_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IMouseDevice_Release(This) (This)->lpVtbl->Release(This)
#define IMouseDevice_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IMouseDevice_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IMouseDevice_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IMouseDevice_add_MouseMoved(This,handler,token) (This)->lpVtbl->add_MouseMoved(This,handler,token)
#define IMouseDevice_remove_MouseMoved(This,token) (This)->lpVtbl->remove_MouseMoved(This,token)

/* Windows.Devices.Input.IMouseEventArgs {f625aa5d-2354-4cc7-9230-96941c969fde} */
DEFINE_GUID(IID_IMouseEventArgs, 0xf625aa5d, 0x2354, 0x4cc7, 0x92,0x30, 0x96,0x94,0x1c,0x96,0x9f,0xde);
#define IMouseEventArgs __x_ABI_CWindows_CDevices_CInput_CIMouseEventArgs
typedef struct IMouseEventArgs IMouseEventArgs;
typedef struct IMouseEventArgsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMouseEventArgs *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMouseEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(IMouseEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IMouseEventArgs *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IMouseEventArgs *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IMouseEventArgs *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_MouseDelta)(IMouseEventArgs *This, MouseDelta *value);
    END_INTERFACE
} IMouseEventArgsVtbl;
struct IMouseEventArgs
{
    CONST_VTBL IMouseEventArgsVtbl *lpVtbl;
};
#define IMouseEventArgs_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IMouseEventArgs_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IMouseEventArgs_Release(This) (This)->lpVtbl->Release(This)
#define IMouseEventArgs_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IMouseEventArgs_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IMouseEventArgs_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IMouseEventArgs_get_MouseDelta(This,value) (This)->lpVtbl->get_MouseDelta(This,value)

/* --- Windows.Globalization.DateTimeFormatting (Globalization_DateTimeFormatting_mod.rs) --- */
/* Windows.Globalization.DateTimeFormatting.YearFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CYearFormat
{
    YearFormat_None = 0,
    YearFormat_Default = 1,
    YearFormat_Abbreviated = 2,
    YearFormat_Full = 3
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CYearFormat;
#define YearFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CYearFormat

/* Windows.Globalization.DateTimeFormatting.MonthFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMonthFormat
{
    MonthFormat_None = 0,
    MonthFormat_Default = 1,
    MonthFormat_Abbreviated = 2,
    MonthFormat_Full = 3,
    MonthFormat_Numeric = 4
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMonthFormat;
#define MonthFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMonthFormat

/* Windows.Globalization.DateTimeFormatting.DayFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayFormat
{
    DayFormat_None = 0,
    DayFormat_Default = 1
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayFormat;
#define DayFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayFormat

/* Windows.Globalization.DateTimeFormatting.DayOfWeekFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayOfWeekFormat
{
    DayOfWeekFormat_None = 0,
    DayOfWeekFormat_Default = 1,
    DayOfWeekFormat_Abbreviated = 2,
    DayOfWeekFormat_Full = 3
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayOfWeekFormat;
#define DayOfWeekFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CDayOfWeekFormat

/* Windows.Globalization.DateTimeFormatting.HourFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CHourFormat
{
    HourFormat_None = 0,
    HourFormat_Default = 1
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CHourFormat;
#define HourFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CHourFormat

/* Windows.Globalization.DateTimeFormatting.MinuteFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMinuteFormat
{
    MinuteFormat_None = 0,
    MinuteFormat_Default = 1
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMinuteFormat;
#define MinuteFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CMinuteFormat

/* Windows.Globalization.DateTimeFormatting.SecondFormat */
typedef enum __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CSecondFormat
{
    SecondFormat_None = 0,
    SecondFormat_Default = 1
} __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CSecondFormat;
#define SecondFormat __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CSecondFormat

/* Windows.Globalization.DateTimeFormatting.IDateTimeFormatter {95eeca10-73e0-4e4b-a183-3d6ad0ba35ec} */
DEFINE_GUID(IID_IDateTimeFormatter, 0x95eeca10, 0x73e0, 0x4e4b, 0xa1,0x83, 0x3d,0x6a,0xd0,0xba,0x35,0xec);
#define IDateTimeFormatter __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatter
typedef struct IDateTimeFormatter IDateTimeFormatter;
typedef struct IDateTimeFormatterVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDateTimeFormatter *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDateTimeFormatter *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDateTimeFormatter *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDateTimeFormatter *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDateTimeFormatter *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDateTimeFormatter *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Languages)(IDateTimeFormatter *This, IVectorView_HSTRING **value);
    HRESULT (STDMETHODCALLTYPE *get_GeographicRegion)(IDateTimeFormatter *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Calendar)(IDateTimeFormatter *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Clock)(IDateTimeFormatter *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_NumeralSystem)(IDateTimeFormatter *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *put_NumeralSystem)(IDateTimeFormatter *This, HSTRING value);
    HRESULT (STDMETHODCALLTYPE *get_Patterns)(IDateTimeFormatter *This, IVectorView_HSTRING **value);
    HRESULT (STDMETHODCALLTYPE *get_Template)(IDateTimeFormatter *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *Format)(IDateTimeFormatter *This, DateTime value, HSTRING *result);
    HRESULT (STDMETHODCALLTYPE *get_IncludeYear)(IDateTimeFormatter *This, YearFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeMonth)(IDateTimeFormatter *This, MonthFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeDayOfWeek)(IDateTimeFormatter *This, DayOfWeekFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeDay)(IDateTimeFormatter *This, DayFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeHour)(IDateTimeFormatter *This, HourFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeMinute)(IDateTimeFormatter *This, MinuteFormat *value);
    HRESULT (STDMETHODCALLTYPE *get_IncludeSecond)(IDateTimeFormatter *This, SecondFormat *value);
    HRESULT (STDMETHODCALLTYPE *ResolvedLanguage)(IDateTimeFormatter *This, HSTRING *result);
    HRESULT (STDMETHODCALLTYPE *ResolvedGeographicRegion)(IDateTimeFormatter *This, HSTRING *result);
    END_INTERFACE
} IDateTimeFormatterVtbl;
struct IDateTimeFormatter
{
    CONST_VTBL IDateTimeFormatterVtbl *lpVtbl;
};
#define IDateTimeFormatter_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDateTimeFormatter_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDateTimeFormatter_Release(This) (This)->lpVtbl->Release(This)
#define IDateTimeFormatter_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IDateTimeFormatter_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IDateTimeFormatter_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IDateTimeFormatter_get_Languages(This,value) (This)->lpVtbl->get_Languages(This,value)
#define IDateTimeFormatter_get_GeographicRegion(This,value) (This)->lpVtbl->get_GeographicRegion(This,value)
#define IDateTimeFormatter_get_Calendar(This,value) (This)->lpVtbl->get_Calendar(This,value)
#define IDateTimeFormatter_get_Clock(This,value) (This)->lpVtbl->get_Clock(This,value)
#define IDateTimeFormatter_get_NumeralSystem(This,value) (This)->lpVtbl->get_NumeralSystem(This,value)
#define IDateTimeFormatter_put_NumeralSystem(This,value) (This)->lpVtbl->put_NumeralSystem(This,value)
#define IDateTimeFormatter_get_Patterns(This,value) (This)->lpVtbl->get_Patterns(This,value)
#define IDateTimeFormatter_get_Template(This,value) (This)->lpVtbl->get_Template(This,value)
#define IDateTimeFormatter_Format(This,value,result) (This)->lpVtbl->Format(This,value,result)
#define IDateTimeFormatter_get_IncludeYear(This,value) (This)->lpVtbl->get_IncludeYear(This,value)
#define IDateTimeFormatter_get_IncludeMonth(This,value) (This)->lpVtbl->get_IncludeMonth(This,value)
#define IDateTimeFormatter_get_IncludeDayOfWeek(This,value) (This)->lpVtbl->get_IncludeDayOfWeek(This,value)
#define IDateTimeFormatter_get_IncludeDay(This,value) (This)->lpVtbl->get_IncludeDay(This,value)
#define IDateTimeFormatter_get_IncludeHour(This,value) (This)->lpVtbl->get_IncludeHour(This,value)
#define IDateTimeFormatter_get_IncludeMinute(This,value) (This)->lpVtbl->get_IncludeMinute(This,value)
#define IDateTimeFormatter_get_IncludeSecond(This,value) (This)->lpVtbl->get_IncludeSecond(This,value)
#define IDateTimeFormatter_ResolvedLanguage(This,result) (This)->lpVtbl->ResolvedLanguage(This,result)
#define IDateTimeFormatter_ResolvedGeographicRegion(This,result) (This)->lpVtbl->ResolvedGeographicRegion(This,result)

/* Windows.Globalization.DateTimeFormatting.IDateTimeFormatter2 {27c91a86-bdaa-4fd0-9e36-671d5aa5ee03} */
DEFINE_GUID(IID_IDateTimeFormatter2, 0x27c91a86, 0xbdaa, 0x4fd0, 0x9e,0x36, 0x67,0x1d,0x5a,0xa5,0xee,0x03);
#define IDateTimeFormatter2 __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatter2
typedef struct IDateTimeFormatter2 IDateTimeFormatter2;
typedef struct IDateTimeFormatter2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDateTimeFormatter2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDateTimeFormatter2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDateTimeFormatter2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDateTimeFormatter2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDateTimeFormatter2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDateTimeFormatter2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *FormatUsingTimeZone)(IDateTimeFormatter2 *This, DateTime datetime, HSTRING timezoneid, HSTRING *result);
    END_INTERFACE
} IDateTimeFormatter2Vtbl;
struct IDateTimeFormatter2
{
    CONST_VTBL IDateTimeFormatter2Vtbl *lpVtbl;
};
#define IDateTimeFormatter2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDateTimeFormatter2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDateTimeFormatter2_Release(This) (This)->lpVtbl->Release(This)
#define IDateTimeFormatter2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IDateTimeFormatter2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IDateTimeFormatter2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IDateTimeFormatter2_FormatUsingTimeZone(This,datetime,timezoneid,result) (This)->lpVtbl->FormatUsingTimeZone(This,datetime,timezoneid,result)

/* Windows.Globalization.DateTimeFormatting.IDateTimeFormatterFactory {ec8d8a53-1a2e-412d-8815-3b745fb1a2a0} */
DEFINE_GUID(IID_IDateTimeFormatterFactory, 0xec8d8a53, 0x1a2e, 0x412d, 0x88,0x15, 0x3b,0x74,0x5f,0xb1,0xa2,0xa0);
#define IDateTimeFormatterFactory __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatterFactory
typedef struct IDateTimeFormatterFactory IDateTimeFormatterFactory;
typedef struct IDateTimeFormatterFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDateTimeFormatterFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDateTimeFormatterFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDateTimeFormatterFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDateTimeFormatterFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDateTimeFormatterFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDateTimeFormatterFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatter)(IDateTimeFormatterFactory *This, HSTRING formattemplate, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterLanguages)(IDateTimeFormatterFactory *This, HSTRING formattemplate, IIterable_HSTRING *languages, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterContext)(IDateTimeFormatterFactory *This, HSTRING formattemplate, IIterable_HSTRING *languages, HSTRING geographicregion, HSTRING calendar, HSTRING clock, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterDate)(IDateTimeFormatterFactory *This, YearFormat yearformat, MonthFormat monthformat, DayFormat dayformat, DayOfWeekFormat dayofweekformat, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterTime)(IDateTimeFormatterFactory *This, HourFormat hourformat, MinuteFormat minuteformat, SecondFormat secondformat, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterDateTimeLanguages)(IDateTimeFormatterFactory *This, YearFormat yearformat, MonthFormat monthformat, DayFormat dayformat, DayOfWeekFormat dayofweekformat, HourFormat hourformat, MinuteFormat minuteformat, SecondFormat secondformat, IIterable_HSTRING *languages, IDateTimeFormatter **result);
    HRESULT (STDMETHODCALLTYPE *CreateDateTimeFormatterDateTimeContext)(IDateTimeFormatterFactory *This, YearFormat yearformat, MonthFormat monthformat, DayFormat dayformat, DayOfWeekFormat dayofweekformat, HourFormat hourformat, MinuteFormat minuteformat, SecondFormat secondformat, IIterable_HSTRING *languages, HSTRING geographicregion, HSTRING calendar, HSTRING clock, IDateTimeFormatter **result);
    END_INTERFACE
} IDateTimeFormatterFactoryVtbl;
struct IDateTimeFormatterFactory
{
    CONST_VTBL IDateTimeFormatterFactoryVtbl *lpVtbl;
};
#define IDateTimeFormatterFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDateTimeFormatterFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDateTimeFormatterFactory_Release(This) (This)->lpVtbl->Release(This)
#define IDateTimeFormatterFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IDateTimeFormatterFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IDateTimeFormatterFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IDateTimeFormatterFactory_CreateDateTimeFormatter(This,formattemplate,result) (This)->lpVtbl->CreateDateTimeFormatter(This,formattemplate,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterLanguages(This,formattemplate,languages,result) (This)->lpVtbl->CreateDateTimeFormatterLanguages(This,formattemplate,languages,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterContext(This,formattemplate,languages,geographicregion,calendar,clock,result) (This)->lpVtbl->CreateDateTimeFormatterContext(This,formattemplate,languages,geographicregion,calendar,clock,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterDate(This,yearformat,monthformat,dayformat,dayofweekformat,result) (This)->lpVtbl->CreateDateTimeFormatterDate(This,yearformat,monthformat,dayformat,dayofweekformat,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterTime(This,hourformat,minuteformat,secondformat,result) (This)->lpVtbl->CreateDateTimeFormatterTime(This,hourformat,minuteformat,secondformat,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterDateTimeLanguages(This,yearformat,monthformat,dayformat,dayofweekformat,hourformat,minuteformat,secondformat,languages,result) (This)->lpVtbl->CreateDateTimeFormatterDateTimeLanguages(This,yearformat,monthformat,dayformat,dayofweekformat,hourformat,minuteformat,secondformat,languages,result)
#define IDateTimeFormatterFactory_CreateDateTimeFormatterDateTimeContext(This,yearformat,monthformat,dayformat,dayofweekformat,hourformat,minuteformat,secondformat,languages,geographicregion,calendar,clock,result) (This)->lpVtbl->CreateDateTimeFormatterDateTimeContext(This,yearformat,monthformat,dayformat,dayofweekformat,hourformat,minuteformat,secondformat,languages,geographicregion,calendar,clock,result)

/* Windows.Globalization.DateTimeFormatting.IDateTimeFormatterStatics {bfcde7c0-df4c-4a2e-9012-f47daf3f1212} */
DEFINE_GUID(IID_IDateTimeFormatterStatics, 0xbfcde7c0, 0xdf4c, 0x4a2e, 0x90,0x12, 0xf4,0x7d,0xaf,0x3f,0x12,0x12);
#define IDateTimeFormatterStatics __x_ABI_CWindows_CGlobalization_CDateTimeFormatting_CIDateTimeFormatterStatics
typedef struct IDateTimeFormatterStatics IDateTimeFormatterStatics;
typedef struct IDateTimeFormatterStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDateTimeFormatterStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDateTimeFormatterStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDateTimeFormatterStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDateTimeFormatterStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDateTimeFormatterStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDateTimeFormatterStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_LongDate)(IDateTimeFormatterStatics *This, IDateTimeFormatter **value);
    HRESULT (STDMETHODCALLTYPE *get_LongTime)(IDateTimeFormatterStatics *This, IDateTimeFormatter **value);
    HRESULT (STDMETHODCALLTYPE *get_ShortDate)(IDateTimeFormatterStatics *This, IDateTimeFormatter **value);
    HRESULT (STDMETHODCALLTYPE *get_ShortTime)(IDateTimeFormatterStatics *This, IDateTimeFormatter **value);
    END_INTERFACE
} IDateTimeFormatterStaticsVtbl;
struct IDateTimeFormatterStatics
{
    CONST_VTBL IDateTimeFormatterStaticsVtbl *lpVtbl;
};
#define IDateTimeFormatterStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDateTimeFormatterStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDateTimeFormatterStatics_Release(This) (This)->lpVtbl->Release(This)
#define IDateTimeFormatterStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IDateTimeFormatterStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IDateTimeFormatterStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IDateTimeFormatterStatics_get_LongDate(This,value) (This)->lpVtbl->get_LongDate(This,value)
#define IDateTimeFormatterStatics_get_LongTime(This,value) (This)->lpVtbl->get_LongTime(This,value)
#define IDateTimeFormatterStatics_get_ShortDate(This,value) (This)->lpVtbl->get_ShortDate(This,value)
#define IDateTimeFormatterStatics_get_ShortTime(This,value) (This)->lpVtbl->get_ShortTime(This,value)

/* --- Windows.Networking (Networking_mod.rs; widl 9.0 cannot parse Wine's windows.networking*.idl) --- */
/* Windows.Networking.HostNameType */
typedef enum __x_ABI_CWindows_CNetworking_CHostNameType
{
    HostNameType_DomainName = 0,
    HostNameType_Ipv4 = 1,
    HostNameType_Ipv6 = 2,
    HostNameType_Bluetooth = 3
} __x_ABI_CWindows_CNetworking_CHostNameType;
#define HostNameType __x_ABI_CWindows_CNetworking_CHostNameType

/* Windows.Networking.HostNameSortOptions */
typedef enum __x_ABI_CWindows_CNetworking_CHostNameSortOptions
{
    HostNameSortOptions_None = 0,
    HostNameSortOptions_OptimizeForLongConnections = 2
} __x_ABI_CWindows_CNetworking_CHostNameSortOptions;
#define HostNameSortOptions __x_ABI_CWindows_CNetworking_CHostNameSortOptions

/* Windows.Networking.IHostName {bf8ecaad-ed96-49a7-9084-d416cae88dcb} */
DEFINE_GUID(IID_IHostName, 0xbf8ecaad, 0xed96, 0x49a7, 0x90,0x84, 0xd4,0x16,0xca,0xe8,0x8d,0xcb);
#define IHostName __x_ABI_CWindows_CNetworking_CIHostName
typedef struct IHostName IHostName;
typedef struct IHostNameVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IHostName *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IHostName *This);
    ULONG (STDMETHODCALLTYPE *Release)(IHostName *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IHostName *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IHostName *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IHostName *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_IPInformation)(IHostName *This, void **value);
    HRESULT (STDMETHODCALLTYPE *get_RawName)(IHostName *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_DisplayName)(IHostName *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_CanonicalName)(IHostName *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Type)(IHostName *This, HostNameType *value);
    HRESULT (STDMETHODCALLTYPE *IsEqual)(IHostName *This, IHostName *hostname, boolean *result);
    END_INTERFACE
} IHostNameVtbl;
struct IHostName
{
    CONST_VTBL IHostNameVtbl *lpVtbl;
};
#define IHostName_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IHostName_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IHostName_Release(This) (This)->lpVtbl->Release(This)
#define IHostName_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IHostName_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IHostName_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IHostName_get_IPInformation(This,value) (This)->lpVtbl->get_IPInformation(This,value)
#define IHostName_get_RawName(This,value) (This)->lpVtbl->get_RawName(This,value)
#define IHostName_get_DisplayName(This,value) (This)->lpVtbl->get_DisplayName(This,value)
#define IHostName_get_CanonicalName(This,value) (This)->lpVtbl->get_CanonicalName(This,value)
#define IHostName_get_Type(This,value) (This)->lpVtbl->get_Type(This,value)
#define IHostName_IsEqual(This,hostname,result) (This)->lpVtbl->IsEqual(This,hostname,result)

/* Windows.Networking.IHostNameFactory {458c23ed-712f-4576-adf1-c20b2c643558} */
DEFINE_GUID(IID_IHostNameFactory, 0x458c23ed, 0x712f, 0x4576, 0xad,0xf1, 0xc2,0x0b,0x2c,0x64,0x35,0x58);
#define IHostNameFactory __x_ABI_CWindows_CNetworking_CIHostNameFactory
typedef struct IHostNameFactory IHostNameFactory;
typedef struct IHostNameFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IHostNameFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IHostNameFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IHostNameFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IHostNameFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IHostNameFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IHostNameFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateHostName)(IHostNameFactory *This, HSTRING hostname, IHostName **result);
    END_INTERFACE
} IHostNameFactoryVtbl;
struct IHostNameFactory
{
    CONST_VTBL IHostNameFactoryVtbl *lpVtbl;
};
#define IHostNameFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IHostNameFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IHostNameFactory_Release(This) (This)->lpVtbl->Release(This)
#define IHostNameFactory_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IHostNameFactory_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IHostNameFactory_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IHostNameFactory_CreateHostName(This,hostname,result) (This)->lpVtbl->CreateHostName(This,hostname,result)

/* Windows.Networking.IHostNameStatics {f68cd4bf-a388-4e8b-91ea-54dd6dd901c0} */
DEFINE_GUID(IID_IHostNameStatics, 0xf68cd4bf, 0xa388, 0x4e8b, 0x91,0xea, 0x54,0xdd,0x6d,0xd9,0x01,0xc0);
#define IHostNameStatics __x_ABI_CWindows_CNetworking_CIHostNameStatics
typedef struct IHostNameStatics IHostNameStatics;
typedef struct IHostNameStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IHostNameStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IHostNameStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IHostNameStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IHostNameStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IHostNameStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IHostNameStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Compare)(IHostNameStatics *This, HSTRING value1, HSTRING value2, INT32 *result);
    END_INTERFACE
} IHostNameStaticsVtbl;
struct IHostNameStatics
{
    CONST_VTBL IHostNameStaticsVtbl *lpVtbl;
};
#define IHostNameStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IHostNameStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IHostNameStatics_Release(This) (This)->lpVtbl->Release(This)
#define IHostNameStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IHostNameStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IHostNameStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IHostNameStatics_Compare(This,value1,value2,result) (This)->lpVtbl->Compare(This,value1,value2,result)

/* --- Windows.Networking.Connectivity (Networking_Connectivity_mod.rs) --- */
/* Windows.Networking.Connectivity.NetworkConnectivityLevel */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkConnectivityLevel
{
    NetworkConnectivityLevel_None = 0,
    NetworkConnectivityLevel_LocalAccess = 1,
    NetworkConnectivityLevel_ConstrainedInternetAccess = 2,
    NetworkConnectivityLevel_InternetAccess = 3
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkConnectivityLevel;
#define NetworkConnectivityLevel __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkConnectivityLevel

/* Windows.Networking.Connectivity.NetworkCostType */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkCostType
{
    NetworkCostType_Unknown = 0,
    NetworkCostType_Unrestricted = 1,
    NetworkCostType_Fixed = 2,
    NetworkCostType_Variable = 3
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkCostType;
#define NetworkCostType __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkCostType

/* Windows.Networking.Connectivity.DomainConnectivityLevel */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CDomainConnectivityLevel
{
    DomainConnectivityLevel_None = 0,
    DomainConnectivityLevel_Unauthenticated = 1,
    DomainConnectivityLevel_Authenticated = 2
} __x_ABI_CWindows_CNetworking_CConnectivity_CDomainConnectivityLevel;
#define DomainConnectivityLevel __x_ABI_CWindows_CNetworking_CConnectivity_CDomainConnectivityLevel

/* Windows.Networking.Connectivity.NetworkAuthenticationType */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkAuthenticationType
{
    NetworkAuthenticationType_None = 0,
    NetworkAuthenticationType_Unknown = 1,
    NetworkAuthenticationType_Open80211 = 2,
    NetworkAuthenticationType_SharedKey80211 = 3,
    NetworkAuthenticationType_Wpa = 4,
    NetworkAuthenticationType_WpaPsk = 5,
    NetworkAuthenticationType_WpaNone = 6,
    NetworkAuthenticationType_Rsna = 7,
    NetworkAuthenticationType_RsnaPsk = 8,
    NetworkAuthenticationType_Ihv = 9,
    NetworkAuthenticationType_Wpa3 = 10,
    NetworkAuthenticationType_Wpa3Enterprise192Bits = 10,
    NetworkAuthenticationType_Wpa3Sae = 11,
    NetworkAuthenticationType_Owe = 12,
    NetworkAuthenticationType_Wpa3Enterprise = 13
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkAuthenticationType;
#define NetworkAuthenticationType __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkAuthenticationType

/* Windows.Networking.Connectivity.NetworkEncryptionType */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkEncryptionType
{
    NetworkEncryptionType_None = 0,
    NetworkEncryptionType_Unknown = 1,
    NetworkEncryptionType_Wep = 2,
    NetworkEncryptionType_Wep40 = 3,
    NetworkEncryptionType_Wep104 = 4,
    NetworkEncryptionType_Tkip = 5,
    NetworkEncryptionType_Ccmp = 6,
    NetworkEncryptionType_WpaUseGroup = 7,
    NetworkEncryptionType_RsnUseGroup = 8,
    NetworkEncryptionType_Ihv = 9,
    NetworkEncryptionType_Gcmp = 10,
    NetworkEncryptionType_Gcmp256 = 11
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkEncryptionType;
#define NetworkEncryptionType __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkEncryptionType

/* Windows.Networking.Connectivity.NetworkTypes */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkTypes
{
    NetworkTypes_None = 0,
    NetworkTypes_Internet = 1,
    NetworkTypes_PrivateNetwork = 2
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkTypes;
#define NetworkTypes __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkTypes

/* Windows.Networking.Connectivity.RoamingStates */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CRoamingStates
{
    RoamingStates_None = 0,
    RoamingStates_NotRoaming = 1,
    RoamingStates_Roaming = 2
} __x_ABI_CWindows_CNetworking_CConnectivity_CRoamingStates;
#define RoamingStates __x_ABI_CWindows_CNetworking_CConnectivity_CRoamingStates

/* Windows.Networking.Connectivity.DataUsageGranularity */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CDataUsageGranularity
{
    DataUsageGranularity_PerMinute = 0,
    DataUsageGranularity_PerHour = 1,
    DataUsageGranularity_PerDay = 2,
    DataUsageGranularity_Total = 3
} __x_ABI_CWindows_CNetworking_CConnectivity_CDataUsageGranularity;
#define DataUsageGranularity __x_ABI_CWindows_CNetworking_CConnectivity_CDataUsageGranularity

/* Windows.Networking.Connectivity.TriStates */
typedef enum __x_ABI_CWindows_CNetworking_CConnectivity_CTriStates
{
    TriStates_DoNotCare = 0,
    TriStates_No = 1,
    TriStates_Yes = 2
} __x_ABI_CWindows_CNetworking_CConnectivity_CTriStates;
#define TriStates __x_ABI_CWindows_CNetworking_CConnectivity_CTriStates

/* Windows.Networking.Connectivity.NetworkUsageStates */
typedef struct __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkUsageStates
{
    TriStates Roaming;
    TriStates Shared;
} __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkUsageStates;
#define NetworkUsageStates __x_ABI_CWindows_CNetworking_CConnectivity_CNetworkUsageStates

/* Windows.Networking.Connectivity.INetworkInformationStatics {5074f851-950d-4165-9c15-365619481eea} */
DEFINE_GUID(IID_INetworkInformationStatics, 0x5074f851, 0x950d, 0x4165, 0x9c,0x15, 0x36,0x56,0x19,0x48,0x1e,0xea);
#define INetworkInformationStatics __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkInformationStatics
typedef struct INetworkInformationStatics INetworkInformationStatics;
typedef struct INetworkInformationStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(INetworkInformationStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(INetworkInformationStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(INetworkInformationStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(INetworkInformationStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(INetworkInformationStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(INetworkInformationStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetConnectionProfiles)(INetworkInformationStatics *This, ISysVectorView **result);
    HRESULT (STDMETHODCALLTYPE *GetInternetConnectionProfile)(INetworkInformationStatics *This, IConnectionProfile **result);
    HRESULT (STDMETHODCALLTYPE *GetLanIdentifiers)(INetworkInformationStatics *This, void **result);
    HRESULT (STDMETHODCALLTYPE *GetHostNames)(INetworkInformationStatics *This, ISysVectorView **result);
    HRESULT (STDMETHODCALLTYPE *GetProxyConfigurationAsync)(INetworkInformationStatics *This, IUriRuntimeClass *uri, void **result);
    HRESULT (STDMETHODCALLTYPE *GetSortedEndpointPairs)(INetworkInformationStatics *This, IUnknown *destinationlist, HostNameSortOptions sortoptions, void **result);
    HRESULT (STDMETHODCALLTYPE *add_NetworkStatusChanged)(INetworkInformationStatics *This, INetworkStatusChangedEventHandler *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_NetworkStatusChanged)(INetworkInformationStatics *This, EventRegistrationToken token);
    END_INTERFACE
} INetworkInformationStaticsVtbl;
struct INetworkInformationStatics
{
    CONST_VTBL INetworkInformationStaticsVtbl *lpVtbl;
};
#define INetworkInformationStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define INetworkInformationStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define INetworkInformationStatics_Release(This) (This)->lpVtbl->Release(This)
#define INetworkInformationStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define INetworkInformationStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define INetworkInformationStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define INetworkInformationStatics_GetConnectionProfiles(This,result) (This)->lpVtbl->GetConnectionProfiles(This,result)
#define INetworkInformationStatics_GetInternetConnectionProfile(This,result) (This)->lpVtbl->GetInternetConnectionProfile(This,result)
#define INetworkInformationStatics_GetLanIdentifiers(This,result) (This)->lpVtbl->GetLanIdentifiers(This,result)
#define INetworkInformationStatics_GetHostNames(This,result) (This)->lpVtbl->GetHostNames(This,result)
#define INetworkInformationStatics_GetProxyConfigurationAsync(This,uri,result) (This)->lpVtbl->GetProxyConfigurationAsync(This,uri,result)
#define INetworkInformationStatics_GetSortedEndpointPairs(This,destinationlist,sortoptions,result) (This)->lpVtbl->GetSortedEndpointPairs(This,destinationlist,sortoptions,result)
#define INetworkInformationStatics_add_NetworkStatusChanged(This,handler,token) (This)->lpVtbl->add_NetworkStatusChanged(This,handler,token)
#define INetworkInformationStatics_remove_NetworkStatusChanged(This,token) (This)->lpVtbl->remove_NetworkStatusChanged(This,token)

/* Windows.Networking.Connectivity.INetworkInformationStatics2 {459ced14-2832-49b6-ba6e-e265f04786a8} */
DEFINE_GUID(IID_INetworkInformationStatics2, 0x459ced14, 0x2832, 0x49b6, 0xba,0x6e, 0xe2,0x65,0xf0,0x47,0x86,0xa8);
#define INetworkInformationStatics2 __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkInformationStatics2
typedef struct INetworkInformationStatics2 INetworkInformationStatics2;
typedef struct INetworkInformationStatics2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(INetworkInformationStatics2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(INetworkInformationStatics2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(INetworkInformationStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(INetworkInformationStatics2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(INetworkInformationStatics2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(INetworkInformationStatics2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *FindConnectionProfilesAsync)(INetworkInformationStatics2 *This, IUnknown *pprofilefilter, void **result);
    END_INTERFACE
} INetworkInformationStatics2Vtbl;
struct INetworkInformationStatics2
{
    CONST_VTBL INetworkInformationStatics2Vtbl *lpVtbl;
};
#define INetworkInformationStatics2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define INetworkInformationStatics2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define INetworkInformationStatics2_Release(This) (This)->lpVtbl->Release(This)
#define INetworkInformationStatics2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define INetworkInformationStatics2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define INetworkInformationStatics2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define INetworkInformationStatics2_FindConnectionProfilesAsync(This,pprofilefilter,result) (This)->lpVtbl->FindConnectionProfilesAsync(This,pprofilefilter,result)

/* Windows.Networking.Connectivity.IConnectionProfile {71ba143c-598e-49d0-84eb-8febaedcc195} */
DEFINE_GUID(IID_IConnectionProfile, 0x71ba143c, 0x598e, 0x49d0, 0x84,0xeb, 0x8f,0xeb,0xae,0xdc,0xc1,0x95);
#define IConnectionProfile __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile
typedef struct IConnectionProfile IConnectionProfile;
typedef struct IConnectionProfileVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IConnectionProfile *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IConnectionProfile *This);
    ULONG (STDMETHODCALLTYPE *Release)(IConnectionProfile *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IConnectionProfile *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IConnectionProfile *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IConnectionProfile *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_ProfileName)(IConnectionProfile *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *GetNetworkConnectivityLevel)(IConnectionProfile *This, NetworkConnectivityLevel *result);
    HRESULT (STDMETHODCALLTYPE *GetNetworkNames)(IConnectionProfile *This, IVectorView_HSTRING **result);
    HRESULT (STDMETHODCALLTYPE *GetConnectionCost)(IConnectionProfile *This, IConnectionCost **result);
    HRESULT (STDMETHODCALLTYPE *GetDataPlanStatus)(IConnectionProfile *This, void **result);
    HRESULT (STDMETHODCALLTYPE *get_NetworkAdapter)(IConnectionProfile *This, INetworkAdapter **value);
    HRESULT (STDMETHODCALLTYPE *GetLocalUsage)(IConnectionProfile *This, DateTime starttime, DateTime endtime, void **result);
    HRESULT (STDMETHODCALLTYPE *GetLocalUsagePerRoamingStates)(IConnectionProfile *This, DateTime starttime, DateTime endtime, RoamingStates states, void **result);
    HRESULT (STDMETHODCALLTYPE *get_NetworkSecuritySettings)(IConnectionProfile *This, void **value);
    END_INTERFACE
} IConnectionProfileVtbl;
struct IConnectionProfile
{
    CONST_VTBL IConnectionProfileVtbl *lpVtbl;
};
#define IConnectionProfile_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IConnectionProfile_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IConnectionProfile_Release(This) (This)->lpVtbl->Release(This)
#define IConnectionProfile_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IConnectionProfile_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IConnectionProfile_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IConnectionProfile_get_ProfileName(This,value) (This)->lpVtbl->get_ProfileName(This,value)
#define IConnectionProfile_GetNetworkConnectivityLevel(This,result) (This)->lpVtbl->GetNetworkConnectivityLevel(This,result)
#define IConnectionProfile_GetNetworkNames(This,result) (This)->lpVtbl->GetNetworkNames(This,result)
#define IConnectionProfile_GetConnectionCost(This,result) (This)->lpVtbl->GetConnectionCost(This,result)
#define IConnectionProfile_GetDataPlanStatus(This,result) (This)->lpVtbl->GetDataPlanStatus(This,result)
#define IConnectionProfile_get_NetworkAdapter(This,value) (This)->lpVtbl->get_NetworkAdapter(This,value)
#define IConnectionProfile_GetLocalUsage(This,starttime,endtime,result) (This)->lpVtbl->GetLocalUsage(This,starttime,endtime,result)
#define IConnectionProfile_GetLocalUsagePerRoamingStates(This,starttime,endtime,states,result) (This)->lpVtbl->GetLocalUsagePerRoamingStates(This,starttime,endtime,states,result)
#define IConnectionProfile_get_NetworkSecuritySettings(This,value) (This)->lpVtbl->get_NetworkSecuritySettings(This,value)

/* Windows.Networking.Connectivity.IConnectionProfile2 {e2045145-4c9f-400c-9150-7ec7d6e2888a} */
DEFINE_GUID(IID_IConnectionProfile2, 0xe2045145, 0x4c9f, 0x400c, 0x91,0x50, 0x7e,0xc7,0xd6,0xe2,0x88,0x8a);
#define IConnectionProfile2 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile2
typedef struct IConnectionProfile2 IConnectionProfile2;
typedef struct IConnectionProfile2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IConnectionProfile2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IConnectionProfile2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IConnectionProfile2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IConnectionProfile2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IConnectionProfile2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IConnectionProfile2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *IsWwanConnectionProfile)(IConnectionProfile2 *This, boolean *result);
    HRESULT (STDMETHODCALLTYPE *IsWlanConnectionProfile)(IConnectionProfile2 *This, boolean *result);
    HRESULT (STDMETHODCALLTYPE *get_WwanConnectionProfileDetails)(IConnectionProfile2 *This, void **value);
    HRESULT (STDMETHODCALLTYPE *get_WlanConnectionProfileDetails)(IConnectionProfile2 *This, void **value);
    HRESULT (STDMETHODCALLTYPE *get_ServiceProviderGuid)(IConnectionProfile2 *This, IReference_GUID **value);
    HRESULT (STDMETHODCALLTYPE *GetSignalBars)(IConnectionProfile2 *This, IReference_BYTE **result);
    HRESULT (STDMETHODCALLTYPE *GetDomainConnectivityLevel)(IConnectionProfile2 *This, DomainConnectivityLevel *result);
    HRESULT (STDMETHODCALLTYPE *GetNetworkUsageAsync)(IConnectionProfile2 *This, DateTime starttime, DateTime endtime, DataUsageGranularity granularity, NetworkUsageStates states, void **result);
    HRESULT (STDMETHODCALLTYPE *GetConnectivityIntervalsAsync)(IConnectionProfile2 *This, DateTime starttime, DateTime endtime, NetworkUsageStates states, void **result);
    END_INTERFACE
} IConnectionProfile2Vtbl;
struct IConnectionProfile2
{
    CONST_VTBL IConnectionProfile2Vtbl *lpVtbl;
};
#define IConnectionProfile2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IConnectionProfile2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IConnectionProfile2_Release(This) (This)->lpVtbl->Release(This)
#define IConnectionProfile2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IConnectionProfile2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IConnectionProfile2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IConnectionProfile2_IsWwanConnectionProfile(This,result) (This)->lpVtbl->IsWwanConnectionProfile(This,result)
#define IConnectionProfile2_IsWlanConnectionProfile(This,result) (This)->lpVtbl->IsWlanConnectionProfile(This,result)
#define IConnectionProfile2_get_WwanConnectionProfileDetails(This,value) (This)->lpVtbl->get_WwanConnectionProfileDetails(This,value)
#define IConnectionProfile2_get_WlanConnectionProfileDetails(This,value) (This)->lpVtbl->get_WlanConnectionProfileDetails(This,value)
#define IConnectionProfile2_get_ServiceProviderGuid(This,value) (This)->lpVtbl->get_ServiceProviderGuid(This,value)
#define IConnectionProfile2_GetSignalBars(This,result) (This)->lpVtbl->GetSignalBars(This,result)
#define IConnectionProfile2_GetDomainConnectivityLevel(This,result) (This)->lpVtbl->GetDomainConnectivityLevel(This,result)
#define IConnectionProfile2_GetNetworkUsageAsync(This,starttime,endtime,granularity,states,result) (This)->lpVtbl->GetNetworkUsageAsync(This,starttime,endtime,granularity,states,result)
#define IConnectionProfile2_GetConnectivityIntervalsAsync(This,starttime,endtime,states,result) (This)->lpVtbl->GetConnectivityIntervalsAsync(This,starttime,endtime,states,result)

/* Windows.Networking.Connectivity.IConnectionProfile3 {578c2528-4cd9-4161-8045-201cfd5b115c} */
DEFINE_GUID(IID_IConnectionProfile3, 0x578c2528, 0x4cd9, 0x4161, 0x80,0x45, 0x20,0x1c,0xfd,0x5b,0x11,0x5c);
#define IConnectionProfile3 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionProfile3
typedef struct IConnectionProfile3 IConnectionProfile3;
typedef struct IConnectionProfile3Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IConnectionProfile3 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IConnectionProfile3 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IConnectionProfile3 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IConnectionProfile3 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IConnectionProfile3 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IConnectionProfile3 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetAttributedNetworkUsageAsync)(IConnectionProfile3 *This, DateTime starttime, DateTime endtime, NetworkUsageStates states, void **result);
    END_INTERFACE
} IConnectionProfile3Vtbl;
struct IConnectionProfile3
{
    CONST_VTBL IConnectionProfile3Vtbl *lpVtbl;
};
#define IConnectionProfile3_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IConnectionProfile3_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IConnectionProfile3_Release(This) (This)->lpVtbl->Release(This)
#define IConnectionProfile3_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IConnectionProfile3_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IConnectionProfile3_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IConnectionProfile3_GetAttributedNetworkUsageAsync(This,starttime,endtime,states,result) (This)->lpVtbl->GetAttributedNetworkUsageAsync(This,starttime,endtime,states,result)

/* Windows.Networking.Connectivity.IConnectionCost {bad7d829-3416-4b10-a202-bac0b075bdae} */
DEFINE_GUID(IID_IConnectionCost, 0xbad7d829, 0x3416, 0x4b10, 0xa2,0x02, 0xba,0xc0,0xb0,0x75,0xbd,0xae);
#define IConnectionCost __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionCost
typedef struct IConnectionCost IConnectionCost;
typedef struct IConnectionCostVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IConnectionCost *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IConnectionCost *This);
    ULONG (STDMETHODCALLTYPE *Release)(IConnectionCost *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IConnectionCost *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IConnectionCost *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IConnectionCost *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_NetworkCostType)(IConnectionCost *This, NetworkCostType *value);
    HRESULT (STDMETHODCALLTYPE *get_Roaming)(IConnectionCost *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_OverDataLimit)(IConnectionCost *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_ApproachingDataLimit)(IConnectionCost *This, boolean *value);
    END_INTERFACE
} IConnectionCostVtbl;
struct IConnectionCost
{
    CONST_VTBL IConnectionCostVtbl *lpVtbl;
};
#define IConnectionCost_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IConnectionCost_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IConnectionCost_Release(This) (This)->lpVtbl->Release(This)
#define IConnectionCost_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IConnectionCost_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IConnectionCost_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IConnectionCost_get_NetworkCostType(This,value) (This)->lpVtbl->get_NetworkCostType(This,value)
#define IConnectionCost_get_Roaming(This,value) (This)->lpVtbl->get_Roaming(This,value)
#define IConnectionCost_get_OverDataLimit(This,value) (This)->lpVtbl->get_OverDataLimit(This,value)
#define IConnectionCost_get_ApproachingDataLimit(This,value) (This)->lpVtbl->get_ApproachingDataLimit(This,value)

/* Windows.Networking.Connectivity.IConnectionCost2 {8e113a05-e209-4549-bb25-5e0db691cb05} */
DEFINE_GUID(IID_IConnectionCost2, 0x8e113a05, 0xe209, 0x4549, 0xbb,0x25, 0x5e,0x0d,0xb6,0x91,0xcb,0x05);
#define IConnectionCost2 __x_ABI_CWindows_CNetworking_CConnectivity_CIConnectionCost2
typedef struct IConnectionCost2 IConnectionCost2;
typedef struct IConnectionCost2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IConnectionCost2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IConnectionCost2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IConnectionCost2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IConnectionCost2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IConnectionCost2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IConnectionCost2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_BackgroundDataUsageRestricted)(IConnectionCost2 *This, boolean *value);
    END_INTERFACE
} IConnectionCost2Vtbl;
struct IConnectionCost2
{
    CONST_VTBL IConnectionCost2Vtbl *lpVtbl;
};
#define IConnectionCost2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IConnectionCost2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IConnectionCost2_Release(This) (This)->lpVtbl->Release(This)
#define IConnectionCost2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IConnectionCost2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IConnectionCost2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IConnectionCost2_get_BackgroundDataUsageRestricted(This,value) (This)->lpVtbl->get_BackgroundDataUsageRestricted(This,value)

/* Windows.Networking.Connectivity.NetworkStatusChangedEventHandler {71ba143f-598e-49d0-84eb-8febaedcc195} */
DEFINE_GUID(IID_INetworkStatusChangedEventHandler, 0x71ba143f, 0x598e, 0x49d0, 0x84,0xeb, 0x8f,0xeb,0xae,0xdc,0xc1,0x95);
#define INetworkStatusChangedEventHandler __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkStatusChangedEventHandler
typedef struct INetworkStatusChangedEventHandler INetworkStatusChangedEventHandler;
typedef struct INetworkStatusChangedEventHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(INetworkStatusChangedEventHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(INetworkStatusChangedEventHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(INetworkStatusChangedEventHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(INetworkStatusChangedEventHandler *This, IInspectable *sender);
    END_INTERFACE
} INetworkStatusChangedEventHandlerVtbl;
struct INetworkStatusChangedEventHandler
{
    CONST_VTBL INetworkStatusChangedEventHandlerVtbl *lpVtbl;
};
#define INetworkStatusChangedEventHandler_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define INetworkStatusChangedEventHandler_AddRef(This) (This)->lpVtbl->AddRef(This)
#define INetworkStatusChangedEventHandler_Release(This) (This)->lpVtbl->Release(This)
#define INetworkStatusChangedEventHandler_Invoke(This,sender) (This)->lpVtbl->Invoke(This,sender)

/* Windows.Networking.Connectivity.INetworkAdapter {3b542e03-5388-496c-a8a3-affd39aec2e6} */
DEFINE_GUID(IID_INetworkAdapter, 0x3b542e03, 0x5388, 0x496c, 0xa8,0xa3, 0xaf,0xfd,0x39,0xae,0xc2,0xe6);
#define INetworkAdapter __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkAdapter
typedef struct INetworkAdapter INetworkAdapter;
typedef struct INetworkAdapterVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(INetworkAdapter *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(INetworkAdapter *This);
    ULONG (STDMETHODCALLTYPE *Release)(INetworkAdapter *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(INetworkAdapter *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(INetworkAdapter *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(INetworkAdapter *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_OutboundMaxBitsPerSecond)(INetworkAdapter *This, UINT64 *value);
    HRESULT (STDMETHODCALLTYPE *get_InboundMaxBitsPerSecond)(INetworkAdapter *This, UINT64 *value);
    HRESULT (STDMETHODCALLTYPE *get_IanaInterfaceType)(INetworkAdapter *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *get_NetworkItem)(INetworkAdapter *This, INetworkItem **value);
    HRESULT (STDMETHODCALLTYPE *get_NetworkAdapterId)(INetworkAdapter *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *GetConnectedProfileAsync)(INetworkAdapter *This, void **result);
    END_INTERFACE
} INetworkAdapterVtbl;
struct INetworkAdapter
{
    CONST_VTBL INetworkAdapterVtbl *lpVtbl;
};
#define INetworkAdapter_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define INetworkAdapter_AddRef(This) (This)->lpVtbl->AddRef(This)
#define INetworkAdapter_Release(This) (This)->lpVtbl->Release(This)
#define INetworkAdapter_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define INetworkAdapter_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define INetworkAdapter_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define INetworkAdapter_get_OutboundMaxBitsPerSecond(This,value) (This)->lpVtbl->get_OutboundMaxBitsPerSecond(This,value)
#define INetworkAdapter_get_InboundMaxBitsPerSecond(This,value) (This)->lpVtbl->get_InboundMaxBitsPerSecond(This,value)
#define INetworkAdapter_get_IanaInterfaceType(This,value) (This)->lpVtbl->get_IanaInterfaceType(This,value)
#define INetworkAdapter_get_NetworkItem(This,value) (This)->lpVtbl->get_NetworkItem(This,value)
#define INetworkAdapter_get_NetworkAdapterId(This,value) (This)->lpVtbl->get_NetworkAdapterId(This,value)
#define INetworkAdapter_GetConnectedProfileAsync(This,result) (This)->lpVtbl->GetConnectedProfileAsync(This,result)

/* Windows.Networking.Connectivity.INetworkItem {01bc4d39-f5e0-4567-a28c-42080c831b2b} */
DEFINE_GUID(IID_INetworkItem, 0x01bc4d39, 0xf5e0, 0x4567, 0xa2,0x8c, 0x42,0x08,0x0c,0x83,0x1b,0x2b);
#define INetworkItem __x_ABI_CWindows_CNetworking_CConnectivity_CINetworkItem
typedef struct INetworkItem INetworkItem;
typedef struct INetworkItemVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(INetworkItem *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(INetworkItem *This);
    ULONG (STDMETHODCALLTYPE *Release)(INetworkItem *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(INetworkItem *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(INetworkItem *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(INetworkItem *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_NetworkId)(INetworkItem *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *GetNetworkTypes)(INetworkItem *This, NetworkTypes *result);
    END_INTERFACE
} INetworkItemVtbl;
struct INetworkItem
{
    CONST_VTBL INetworkItemVtbl *lpVtbl;
};
#define INetworkItem_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define INetworkItem_AddRef(This) (This)->lpVtbl->AddRef(This)
#define INetworkItem_Release(This) (This)->lpVtbl->Release(This)
#define INetworkItem_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define INetworkItem_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define INetworkItem_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define INetworkItem_get_NetworkId(This,value) (This)->lpVtbl->get_NetworkId(This,value)
#define INetworkItem_GetNetworkTypes(This,result) (This)->lpVtbl->GetNetworkTypes(This,result)

/* --- Windows.Data.Json (Data_Json_mod.rs) --- */
/* Windows.Data.Json.IJsonValueStatics2 {1d9ecbe4-3fe8-4335-8392-93d8e36865f0} */
DEFINE_GUID(IID_IJsonValueStatics2, 0x1d9ecbe4, 0x3fe8, 0x4335, 0x83,0x92, 0x93,0xd8,0xe3,0x68,0x65,0xf0);
#define IJsonValueStatics2 __x_ABI_CWindows_CData_CJson_CIJsonValueStatics2
typedef struct IJsonValueStatics2 IJsonValueStatics2;
typedef struct IJsonValueStatics2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IJsonValueStatics2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IJsonValueStatics2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IJsonValueStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IJsonValueStatics2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IJsonValueStatics2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IJsonValueStatics2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateNullValue)(IJsonValueStatics2 *This, IJsonValue **result);
    END_INTERFACE
} IJsonValueStatics2Vtbl;
struct IJsonValueStatics2
{
    CONST_VTBL IJsonValueStatics2Vtbl *lpVtbl;
};
#define IJsonValueStatics2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IJsonValueStatics2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IJsonValueStatics2_Release(This) (This)->lpVtbl->Release(This)
#define IJsonValueStatics2_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IJsonValueStatics2_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IJsonValueStatics2_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IJsonValueStatics2_CreateNullValue(This,result) (This)->lpVtbl->CreateNullValue(This,result)

/* Windows.Data.Json.IJsonObjectStatics {2289f159-54de-45d8-abcc-22603fa066a0} */
DEFINE_GUID(IID_IJsonObjectStatics, 0x2289f159, 0x54de, 0x45d8, 0xab,0xcc, 0x22,0x60,0x3f,0xa0,0x66,0xa0);
#define IJsonObjectStatics __x_ABI_CWindows_CData_CJson_CIJsonObjectStatics
typedef struct IJsonObjectStatics IJsonObjectStatics;
typedef struct IJsonObjectStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IJsonObjectStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IJsonObjectStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IJsonObjectStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IJsonObjectStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IJsonObjectStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IJsonObjectStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Parse)(IJsonObjectStatics *This, HSTRING input, IJsonObject **result);
    HRESULT (STDMETHODCALLTYPE *TryParse)(IJsonObjectStatics *This, HSTRING input, IJsonObject **result, boolean *succeeded);
    END_INTERFACE
} IJsonObjectStaticsVtbl;
struct IJsonObjectStatics
{
    CONST_VTBL IJsonObjectStaticsVtbl *lpVtbl;
};
#define IJsonObjectStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IJsonObjectStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IJsonObjectStatics_Release(This) (This)->lpVtbl->Release(This)
#define IJsonObjectStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IJsonObjectStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IJsonObjectStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IJsonObjectStatics_Parse(This,input,result) (This)->lpVtbl->Parse(This,input,result)
#define IJsonObjectStatics_TryParse(This,input,result,result2) (This)->lpVtbl->TryParse(This,input,result,result2)

/* Windows.Data.Json.IJsonArrayStatics {db1434a9-e164-499f-93e2-8a8f49bb90ba} */
DEFINE_GUID(IID_IJsonArrayStatics, 0xdb1434a9, 0xe164, 0x499f, 0x93,0xe2, 0x8a,0x8f,0x49,0xbb,0x90,0xba);
#define IJsonArrayStatics __x_ABI_CWindows_CData_CJson_CIJsonArrayStatics
typedef struct IJsonArrayStatics IJsonArrayStatics;
typedef struct IJsonArrayStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IJsonArrayStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IJsonArrayStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IJsonArrayStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IJsonArrayStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IJsonArrayStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IJsonArrayStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Parse)(IJsonArrayStatics *This, HSTRING input, IJsonArray **result);
    HRESULT (STDMETHODCALLTYPE *TryParse)(IJsonArrayStatics *This, HSTRING input, IJsonArray **result, boolean *succeeded);
    END_INTERFACE
} IJsonArrayStaticsVtbl;
struct IJsonArrayStatics
{
    CONST_VTBL IJsonArrayStaticsVtbl *lpVtbl;
};
#define IJsonArrayStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IJsonArrayStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IJsonArrayStatics_Release(This) (This)->lpVtbl->Release(This)
#define IJsonArrayStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IJsonArrayStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IJsonArrayStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IJsonArrayStatics_Parse(This,input,result) (This)->lpVtbl->Parse(This,input,result)
#define IJsonArrayStatics_TryParse(This,input,result,result2) (This)->lpVtbl->TryParse(This,input,result,result2)

/* Windows.Data.Json.IJsonObjectWithDefaultValues {d960d2a2-b7f0-4f00-8e44-d82cf415ea13} */
DEFINE_GUID(IID_IJsonObjectWithDefaultValues, 0xd960d2a2, 0xb7f0, 0x4f00, 0x8e,0x44, 0xd8,0x2c,0xf4,0x15,0xea,0x13);
#define IJsonObjectWithDefaultValues __x_ABI_CWindows_CData_CJson_CIJsonObjectWithDefaultValues
typedef struct IJsonObjectWithDefaultValues IJsonObjectWithDefaultValues;
typedef struct IJsonObjectWithDefaultValuesVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IJsonObjectWithDefaultValues *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IJsonObjectWithDefaultValues *This);
    ULONG (STDMETHODCALLTYPE *Release)(IJsonObjectWithDefaultValues *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IJsonObjectWithDefaultValues *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IJsonObjectWithDefaultValues *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IJsonObjectWithDefaultValues *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetNamedValueOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, IJsonValue *defaultvalue, IJsonValue **result);
    HRESULT (STDMETHODCALLTYPE *GetNamedObjectOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, IJsonObject *defaultvalue, IJsonObject **result);
    HRESULT (STDMETHODCALLTYPE *GetNamedStringOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, HSTRING defaultvalue, HSTRING *result);
    HRESULT (STDMETHODCALLTYPE *GetNamedArrayOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, IJsonArray *defaultvalue, IJsonArray **result);
    HRESULT (STDMETHODCALLTYPE *GetNamedNumberOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, DOUBLE defaultvalue, DOUBLE *result);
    HRESULT (STDMETHODCALLTYPE *GetNamedBooleanOrDefault)(IJsonObjectWithDefaultValues *This, HSTRING name, boolean defaultvalue, boolean *result);
    END_INTERFACE
} IJsonObjectWithDefaultValuesVtbl;
struct IJsonObjectWithDefaultValues
{
    CONST_VTBL IJsonObjectWithDefaultValuesVtbl *lpVtbl;
};
#define IJsonObjectWithDefaultValues_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IJsonObjectWithDefaultValues_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IJsonObjectWithDefaultValues_Release(This) (This)->lpVtbl->Release(This)
#define IJsonObjectWithDefaultValues_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IJsonObjectWithDefaultValues_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IJsonObjectWithDefaultValues_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IJsonObjectWithDefaultValues_GetNamedValueOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedValueOrDefault(This,name,defaultvalue,result)
#define IJsonObjectWithDefaultValues_GetNamedObjectOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedObjectOrDefault(This,name,defaultvalue,result)
#define IJsonObjectWithDefaultValues_GetNamedStringOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedStringOrDefault(This,name,defaultvalue,result)
#define IJsonObjectWithDefaultValues_GetNamedArrayOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedArrayOrDefault(This,name,defaultvalue,result)
#define IJsonObjectWithDefaultValues_GetNamedNumberOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedNumberOrDefault(This,name,defaultvalue,result)
#define IJsonObjectWithDefaultValues_GetNamedBooleanOrDefault(This,name,defaultvalue,result) (This)->lpVtbl->GetNamedBooleanOrDefault(This,name,defaultvalue,result)

/* --- Windows.Gaming.XboxLive.Storage (Gaming_XboxLive_Storage_mod.rs) --- */
/* Windows.Gaming.XboxLive.Storage.GameSaveErrorStatus */
typedef enum __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CGameSaveErrorStatus
{
    GameSaveErrorStatus_Ok = 0,
    GameSaveErrorStatus_Abort = -2147467260,
    GameSaveErrorStatus_InvalidContainerName = -2138898431,
    GameSaveErrorStatus_NoAccess = -2138898430,
    GameSaveErrorStatus_OutOfLocalStorage = -2138898429,
    GameSaveErrorStatus_UserCanceled = -2138898428,
    GameSaveErrorStatus_UpdateTooBig = -2138898427,
    GameSaveErrorStatus_QuotaExceeded = -2138898426,
    GameSaveErrorStatus_ProvidedBufferTooSmall = -2138898425,
    GameSaveErrorStatus_BlobNotFound = -2138898424,
    GameSaveErrorStatus_NoXboxLiveInfo = -2138898423,
    GameSaveErrorStatus_ContainerNotInSync = -2138898422,
    GameSaveErrorStatus_ContainerSyncFailed = -2138898421,
    GameSaveErrorStatus_UserHasNoXboxLiveInfo = -2138898420,
    GameSaveErrorStatus_ObjectExpired = -2138898419
} __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CGameSaveErrorStatus;
#define GameSaveErrorStatus __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CGameSaveErrorStatus

/* Windows.Gaming.XboxLive.Storage.IGameSaveProviderStatics {d01d3ed0-7b03-449d-8cbd-3402842a1048} */
DEFINE_GUID(IID_IGameSaveProviderStatics, 0xd01d3ed0, 0x7b03, 0x449d, 0x8c,0xbd, 0x34,0x02,0x84,0x2a,0x10,0x48);
#define IGameSaveProviderStatics __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProviderStatics
typedef struct IGameSaveProviderStatics IGameSaveProviderStatics;
typedef struct IGameSaveProviderStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveProviderStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveProviderStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveProviderStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveProviderStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveProviderStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveProviderStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetForUserAsync)(IGameSaveProviderStatics *This, IUser *user, HSTRING serviceconfigid, void **result);
    HRESULT (STDMETHODCALLTYPE *GetSyncOnDemandForUserAsync)(IGameSaveProviderStatics *This, IUser *user, HSTRING serviceconfigid, void **result);
    END_INTERFACE
} IGameSaveProviderStaticsVtbl;
struct IGameSaveProviderStatics
{
    CONST_VTBL IGameSaveProviderStaticsVtbl *lpVtbl;
};
#define IGameSaveProviderStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveProviderStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveProviderStatics_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveProviderStatics_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveProviderStatics_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveProviderStatics_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveProviderStatics_GetForUserAsync(This,user,serviceconfigid,result) (This)->lpVtbl->GetForUserAsync(This,user,serviceconfigid,result)
#define IGameSaveProviderStatics_GetSyncOnDemandForUserAsync(This,user,serviceconfigid,result) (This)->lpVtbl->GetSyncOnDemandForUserAsync(This,user,serviceconfigid,result)

/* Windows.Gaming.XboxLive.Storage.IGameSaveProvider {90a60394-80fe-4211-97f8-a5de14dd95d2} */
DEFINE_GUID(IID_IGameSaveProvider, 0x90a60394, 0x80fe, 0x4211, 0x97,0xf8, 0xa5,0xde,0x14,0xdd,0x95,0xd2);
#define IGameSaveProvider __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProvider
typedef struct IGameSaveProvider IGameSaveProvider;
typedef struct IGameSaveProviderVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveProvider *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveProvider *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveProvider *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveProvider *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveProvider *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveProvider *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_User)(IGameSaveProvider *This, IUser **value);
    HRESULT (STDMETHODCALLTYPE *CreateContainer)(IGameSaveProvider *This, HSTRING name, IGameSaveContainer **result);
    HRESULT (STDMETHODCALLTYPE *DeleteContainerAsync)(IGameSaveProvider *This, HSTRING name, void **result);
    HRESULT (STDMETHODCALLTYPE *CreateContainerInfoQuery)(IGameSaveProvider *This, IGameSaveContainerInfoQuery **result);
    HRESULT (STDMETHODCALLTYPE *CreateContainerInfoQueryWithName)(IGameSaveProvider *This, HSTRING containernameprefix, IGameSaveContainerInfoQuery **result);
    HRESULT (STDMETHODCALLTYPE *GetRemainingBytesInQuotaAsync)(IGameSaveProvider *This, void **result);
    HRESULT (STDMETHODCALLTYPE *get_ContainersChangedSinceLastSync)(IGameSaveProvider *This, void **value);
    END_INTERFACE
} IGameSaveProviderVtbl;
struct IGameSaveProvider
{
    CONST_VTBL IGameSaveProviderVtbl *lpVtbl;
};
#define IGameSaveProvider_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveProvider_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveProvider_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveProvider_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveProvider_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveProvider_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveProvider_get_User(This,value) (This)->lpVtbl->get_User(This,value)
#define IGameSaveProvider_CreateContainer(This,name,result) (This)->lpVtbl->CreateContainer(This,name,result)
#define IGameSaveProvider_DeleteContainerAsync(This,name,result) (This)->lpVtbl->DeleteContainerAsync(This,name,result)
#define IGameSaveProvider_CreateContainerInfoQuery(This,result) (This)->lpVtbl->CreateContainerInfoQuery(This,result)
#define IGameSaveProvider_CreateContainerInfoQueryWithName(This,containernameprefix,result) (This)->lpVtbl->CreateContainerInfoQueryWithName(This,containernameprefix,result)
#define IGameSaveProvider_GetRemainingBytesInQuotaAsync(This,result) (This)->lpVtbl->GetRemainingBytesInQuotaAsync(This,result)
#define IGameSaveProvider_get_ContainersChangedSinceLastSync(This,value) (This)->lpVtbl->get_ContainersChangedSinceLastSync(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveProviderGetResult {3ab90816-d393-4d65-ac16-41c3e67ab945} */
DEFINE_GUID(IID_IGameSaveProviderGetResult, 0x3ab90816, 0xd393, 0x4d65, 0xac,0x16, 0x41,0xc3,0xe6,0x7a,0xb9,0x45);
#define IGameSaveProviderGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveProviderGetResult
typedef struct IGameSaveProviderGetResult IGameSaveProviderGetResult;
typedef struct IGameSaveProviderGetResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveProviderGetResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveProviderGetResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveProviderGetResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveProviderGetResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveProviderGetResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveProviderGetResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IGameSaveProviderGetResult *This, GameSaveErrorStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_Value)(IGameSaveProviderGetResult *This, void **value);
    END_INTERFACE
} IGameSaveProviderGetResultVtbl;
struct IGameSaveProviderGetResult
{
    CONST_VTBL IGameSaveProviderGetResultVtbl *lpVtbl;
};
#define IGameSaveProviderGetResult_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveProviderGetResult_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveProviderGetResult_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveProviderGetResult_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveProviderGetResult_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveProviderGetResult_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveProviderGetResult_get_Status(This,value) (This)->lpVtbl->get_Status(This,value)
#define IGameSaveProviderGetResult_get_Value(This,value) (This)->lpVtbl->get_Value(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveContainer {c3c08f89-563f-4ecd-9c6f-33fd0e323d10} */
DEFINE_GUID(IID_IGameSaveContainer, 0xc3c08f89, 0x563f, 0x4ecd, 0x9c,0x6f, 0x33,0xfd,0x0e,0x32,0x3d,0x10);
#define IGameSaveContainer __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainer
typedef struct IGameSaveContainer IGameSaveContainer;
typedef struct IGameSaveContainerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveContainer *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveContainer *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveContainer *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveContainer *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveContainer *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveContainer *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Name)(IGameSaveContainer *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Provider)(IGameSaveContainer *This, IGameSaveProvider **value);
    HRESULT (STDMETHODCALLTYPE *SubmitUpdatesAsync)(IGameSaveContainer *This, IUnknown *blobstowrite, IIterable_HSTRING *blobstodelete, HSTRING displayname, void **result);
    HRESULT (STDMETHODCALLTYPE *ReadAsync)(IGameSaveContainer *This, IUnknown *blobstoread, void **result);
    HRESULT (STDMETHODCALLTYPE *GetAsync)(IGameSaveContainer *This, IIterable_HSTRING *blobstoread, void **result);
    HRESULT (STDMETHODCALLTYPE *SubmitPropertySetUpdatesAsync)(IGameSaveContainer *This, IPropertySet *blobstowrite, IIterable_HSTRING *blobstodelete, HSTRING displayname, void **result);
    HRESULT (STDMETHODCALLTYPE *CreateBlobInfoQuery)(IGameSaveContainer *This, HSTRING blobnameprefix, IGameSaveBlobInfoQuery **result);
    END_INTERFACE
} IGameSaveContainerVtbl;
struct IGameSaveContainer
{
    CONST_VTBL IGameSaveContainerVtbl *lpVtbl;
};
#define IGameSaveContainer_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveContainer_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveContainer_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveContainer_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveContainer_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveContainer_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveContainer_get_Name(This,value) (This)->lpVtbl->get_Name(This,value)
#define IGameSaveContainer_get_Provider(This,value) (This)->lpVtbl->get_Provider(This,value)
#define IGameSaveContainer_SubmitUpdatesAsync(This,blobstowrite,blobstodelete,displayname,result) (This)->lpVtbl->SubmitUpdatesAsync(This,blobstowrite,blobstodelete,displayname,result)
#define IGameSaveContainer_ReadAsync(This,blobstoread,result) (This)->lpVtbl->ReadAsync(This,blobstoread,result)
#define IGameSaveContainer_GetAsync(This,blobstoread,result) (This)->lpVtbl->GetAsync(This,blobstoread,result)
#define IGameSaveContainer_SubmitPropertySetUpdatesAsync(This,blobstowrite,blobstodelete,displayname,result) (This)->lpVtbl->SubmitPropertySetUpdatesAsync(This,blobstowrite,blobstodelete,displayname,result)
#define IGameSaveContainer_CreateBlobInfoQuery(This,blobnameprefix,result) (This)->lpVtbl->CreateBlobInfoQuery(This,blobnameprefix,result)

/* Windows.Gaming.XboxLive.Storage.IGameSaveOperationResult {cf0f1a05-24a0-4582-9a55-b1bbbb9388d8} */
DEFINE_GUID(IID_IGameSaveOperationResult, 0xcf0f1a05, 0x24a0, 0x4582, 0x9a,0x55, 0xb1,0xbb,0xbb,0x93,0x88,0xd8);
#define IGameSaveOperationResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveOperationResult
typedef struct IGameSaveOperationResult IGameSaveOperationResult;
typedef struct IGameSaveOperationResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveOperationResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveOperationResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveOperationResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveOperationResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveOperationResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveOperationResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IGameSaveOperationResult *This, GameSaveErrorStatus *value);
    END_INTERFACE
} IGameSaveOperationResultVtbl;
struct IGameSaveOperationResult
{
    CONST_VTBL IGameSaveOperationResultVtbl *lpVtbl;
};
#define IGameSaveOperationResult_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveOperationResult_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveOperationResult_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveOperationResult_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveOperationResult_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveOperationResult_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveOperationResult_get_Status(This,value) (This)->lpVtbl->get_Status(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveBlobGetResult {917281e0-7201-4953-aa2c-4008f03aef45} */
DEFINE_GUID(IID_IGameSaveBlobGetResult, 0x917281e0, 0x7201, 0x4953, 0xaa,0x2c, 0x40,0x08,0xf0,0x3a,0xef,0x45);
#define IGameSaveBlobGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobGetResult
typedef struct IGameSaveBlobGetResult IGameSaveBlobGetResult;
typedef struct IGameSaveBlobGetResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveBlobGetResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveBlobGetResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveBlobGetResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveBlobGetResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveBlobGetResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveBlobGetResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IGameSaveBlobGetResult *This, GameSaveErrorStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_Value)(IGameSaveBlobGetResult *This, void **value);
    END_INTERFACE
} IGameSaveBlobGetResultVtbl;
struct IGameSaveBlobGetResult
{
    CONST_VTBL IGameSaveBlobGetResultVtbl *lpVtbl;
};
#define IGameSaveBlobGetResult_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveBlobGetResult_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveBlobGetResult_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveBlobGetResult_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveBlobGetResult_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveBlobGetResult_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveBlobGetResult_get_Status(This,value) (This)->lpVtbl->get_Status(This,value)
#define IGameSaveBlobGetResult_get_Value(This,value) (This)->lpVtbl->get_Value(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveBlobInfoQuery {9fdd74b2-eeee-447b-a9d2-7f96c0f83208} */
DEFINE_GUID(IID_IGameSaveBlobInfoQuery, 0x9fdd74b2, 0xeeee, 0x447b, 0xa9,0xd2, 0x7f,0x96,0xc0,0xf8,0x32,0x08);
#define IGameSaveBlobInfoQuery __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfoQuery
typedef struct IGameSaveBlobInfoQuery IGameSaveBlobInfoQuery;
typedef struct IGameSaveBlobInfoQueryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveBlobInfoQuery *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveBlobInfoQuery *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveBlobInfoQuery *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveBlobInfoQuery *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveBlobInfoQuery *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveBlobInfoQuery *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetBlobInfoAsync)(IGameSaveBlobInfoQuery *This, void **result);
    HRESULT (STDMETHODCALLTYPE *GetBlobInfoWithIndexAndMaxAsync)(IGameSaveBlobInfoQuery *This, UINT32 startindex, UINT32 maxnumberofitems, void **result);
    HRESULT (STDMETHODCALLTYPE *GetItemCountAsync)(IGameSaveBlobInfoQuery *This, void **result);
    END_INTERFACE
} IGameSaveBlobInfoQueryVtbl;
struct IGameSaveBlobInfoQuery
{
    CONST_VTBL IGameSaveBlobInfoQueryVtbl *lpVtbl;
};
#define IGameSaveBlobInfoQuery_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveBlobInfoQuery_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveBlobInfoQuery_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveBlobInfoQuery_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveBlobInfoQuery_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveBlobInfoQuery_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveBlobInfoQuery_GetBlobInfoAsync(This,result) (This)->lpVtbl->GetBlobInfoAsync(This,result)
#define IGameSaveBlobInfoQuery_GetBlobInfoWithIndexAndMaxAsync(This,startindex,maxnumberofitems,result) (This)->lpVtbl->GetBlobInfoWithIndexAndMaxAsync(This,startindex,maxnumberofitems,result)
#define IGameSaveBlobInfoQuery_GetItemCountAsync(This,result) (This)->lpVtbl->GetItemCountAsync(This,result)

/* Windows.Gaming.XboxLive.Storage.IGameSaveBlobInfo {add38034-baf0-4645-b6d0-46edaffb3c2b} */
DEFINE_GUID(IID_IGameSaveBlobInfo, 0xadd38034, 0xbaf0, 0x4645, 0xb6,0xd0, 0x46,0xed,0xaf,0xfb,0x3c,0x2b);
#define IGameSaveBlobInfo __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfo
typedef struct IGameSaveBlobInfo IGameSaveBlobInfo;
typedef struct IGameSaveBlobInfoVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveBlobInfo *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveBlobInfo *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveBlobInfo *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveBlobInfo *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveBlobInfo *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveBlobInfo *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Name)(IGameSaveBlobInfo *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Size)(IGameSaveBlobInfo *This, UINT32 *value);
    END_INTERFACE
} IGameSaveBlobInfoVtbl;
struct IGameSaveBlobInfo
{
    CONST_VTBL IGameSaveBlobInfoVtbl *lpVtbl;
};
#define IGameSaveBlobInfo_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveBlobInfo_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveBlobInfo_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveBlobInfo_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveBlobInfo_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveBlobInfo_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveBlobInfo_get_Name(This,value) (This)->lpVtbl->get_Name(This,value)
#define IGameSaveBlobInfo_get_Size(This,value) (This)->lpVtbl->get_Size(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveBlobInfoGetResult {c7578582-3697-42bf-989c-665d923b5231} */
DEFINE_GUID(IID_IGameSaveBlobInfoGetResult, 0xc7578582, 0x3697, 0x42bf, 0x98,0x9c, 0x66,0x5d,0x92,0x3b,0x52,0x31);
#define IGameSaveBlobInfoGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveBlobInfoGetResult
typedef struct IGameSaveBlobInfoGetResult IGameSaveBlobInfoGetResult;
typedef struct IGameSaveBlobInfoGetResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveBlobInfoGetResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveBlobInfoGetResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveBlobInfoGetResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveBlobInfoGetResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveBlobInfoGetResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveBlobInfoGetResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IGameSaveBlobInfoGetResult *This, GameSaveErrorStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_Value)(IGameSaveBlobInfoGetResult *This, void **value);
    END_INTERFACE
} IGameSaveBlobInfoGetResultVtbl;
struct IGameSaveBlobInfoGetResult
{
    CONST_VTBL IGameSaveBlobInfoGetResultVtbl *lpVtbl;
};
#define IGameSaveBlobInfoGetResult_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveBlobInfoGetResult_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveBlobInfoGetResult_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveBlobInfoGetResult_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveBlobInfoGetResult_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveBlobInfoGetResult_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveBlobInfoGetResult_get_Status(This,value) (This)->lpVtbl->get_Status(This,value)
#define IGameSaveBlobInfoGetResult_get_Value(This,value) (This)->lpVtbl->get_Value(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveContainerInfoQuery {3c94e863-6f80-4327-9327-ffc11afd42b3} */
DEFINE_GUID(IID_IGameSaveContainerInfoQuery, 0x3c94e863, 0x6f80, 0x4327, 0x93,0x27, 0xff,0xc1,0x1a,0xfd,0x42,0xb3);
#define IGameSaveContainerInfoQuery __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfoQuery
typedef struct IGameSaveContainerInfoQuery IGameSaveContainerInfoQuery;
typedef struct IGameSaveContainerInfoQueryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveContainerInfoQuery *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveContainerInfoQuery *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveContainerInfoQuery *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveContainerInfoQuery *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveContainerInfoQuery *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveContainerInfoQuery *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetContainerInfoAsync)(IGameSaveContainerInfoQuery *This, void **result);
    HRESULT (STDMETHODCALLTYPE *GetContainerInfoWithIndexAndMaxAsync)(IGameSaveContainerInfoQuery *This, UINT32 startindex, UINT32 maxnumberofitems, void **result);
    HRESULT (STDMETHODCALLTYPE *GetItemCountAsync)(IGameSaveContainerInfoQuery *This, void **result);
    END_INTERFACE
} IGameSaveContainerInfoQueryVtbl;
struct IGameSaveContainerInfoQuery
{
    CONST_VTBL IGameSaveContainerInfoQueryVtbl *lpVtbl;
};
#define IGameSaveContainerInfoQuery_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveContainerInfoQuery_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveContainerInfoQuery_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveContainerInfoQuery_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveContainerInfoQuery_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveContainerInfoQuery_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveContainerInfoQuery_GetContainerInfoAsync(This,result) (This)->lpVtbl->GetContainerInfoAsync(This,result)
#define IGameSaveContainerInfoQuery_GetContainerInfoWithIndexAndMaxAsync(This,startindex,maxnumberofitems,result) (This)->lpVtbl->GetContainerInfoWithIndexAndMaxAsync(This,startindex,maxnumberofitems,result)
#define IGameSaveContainerInfoQuery_GetItemCountAsync(This,result) (This)->lpVtbl->GetItemCountAsync(This,result)

/* Windows.Gaming.XboxLive.Storage.IGameSaveContainerInfo {b7e27300-155d-4bb4-b2ba-930306f391b5} */
DEFINE_GUID(IID_IGameSaveContainerInfo, 0xb7e27300, 0x155d, 0x4bb4, 0xb2,0xba, 0x93,0x03,0x06,0xf3,0x91,0xb5);
#define IGameSaveContainerInfo __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfo
typedef struct IGameSaveContainerInfo IGameSaveContainerInfo;
typedef struct IGameSaveContainerInfoVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveContainerInfo *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveContainerInfo *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveContainerInfo *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveContainerInfo *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveContainerInfo *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveContainerInfo *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Name)(IGameSaveContainerInfo *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *TotalSize)(IGameSaveContainerInfo *This, UINT64 *result);
    HRESULT (STDMETHODCALLTYPE *get_DisplayName)(IGameSaveContainerInfo *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_LastModifiedTime)(IGameSaveContainerInfo *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_NeedsSync)(IGameSaveContainerInfo *This, boolean *value);
    END_INTERFACE
} IGameSaveContainerInfoVtbl;
struct IGameSaveContainerInfo
{
    CONST_VTBL IGameSaveContainerInfoVtbl *lpVtbl;
};
#define IGameSaveContainerInfo_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveContainerInfo_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveContainerInfo_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveContainerInfo_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveContainerInfo_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveContainerInfo_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveContainerInfo_get_Name(This,value) (This)->lpVtbl->get_Name(This,value)
#define IGameSaveContainerInfo_TotalSize(This,result) (This)->lpVtbl->TotalSize(This,result)
#define IGameSaveContainerInfo_get_DisplayName(This,value) (This)->lpVtbl->get_DisplayName(This,value)
#define IGameSaveContainerInfo_get_LastModifiedTime(This,value) (This)->lpVtbl->get_LastModifiedTime(This,value)
#define IGameSaveContainerInfo_get_NeedsSync(This,value) (This)->lpVtbl->get_NeedsSync(This,value)

/* Windows.Gaming.XboxLive.Storage.IGameSaveContainerInfoGetResult {ffc50d74-c581-4f9d-9e39-30a10c1e4c50} */
DEFINE_GUID(IID_IGameSaveContainerInfoGetResult, 0xffc50d74, 0xc581, 0x4f9d, 0x9e,0x39, 0x30,0xa1,0x0c,0x1e,0x4c,0x50);
#define IGameSaveContainerInfoGetResult __x_ABI_CWindows_CGaming_CXboxLive_CStorage_CIGameSaveContainerInfoGetResult
typedef struct IGameSaveContainerInfoGetResult IGameSaveContainerInfoGetResult;
typedef struct IGameSaveContainerInfoGetResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGameSaveContainerInfoGetResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGameSaveContainerInfoGetResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IGameSaveContainerInfoGetResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IGameSaveContainerInfoGetResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IGameSaveContainerInfoGetResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IGameSaveContainerInfoGetResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Status)(IGameSaveContainerInfoGetResult *This, GameSaveErrorStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_Value)(IGameSaveContainerInfoGetResult *This, void **value);
    END_INTERFACE
} IGameSaveContainerInfoGetResultVtbl;
struct IGameSaveContainerInfoGetResult
{
    CONST_VTBL IGameSaveContainerInfoGetResultVtbl *lpVtbl;
};
#define IGameSaveContainerInfoGetResult_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IGameSaveContainerInfoGetResult_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IGameSaveContainerInfoGetResult_Release(This) (This)->lpVtbl->Release(This)
#define IGameSaveContainerInfoGetResult_GetIids(This,iidCount,iids) (This)->lpVtbl->GetIids(This,iidCount,iids)
#define IGameSaveContainerInfoGetResult_GetRuntimeClassName(This,className) (This)->lpVtbl->GetRuntimeClassName(This,className)
#define IGameSaveContainerInfoGetResult_GetTrustLevel(This,trustLevel) (This)->lpVtbl->GetTrustLevel(This,trustLevel)
#define IGameSaveContainerInfoGetResult_get_Status(This,value) (This)->lpVtbl->get_Status(This,value)
#define IGameSaveContainerInfoGetResult_get_Value(This,value) (This)->lpVtbl->get_Value(This,value)

/* ------------------------------------------------------------------------
 * Parameterized interface IIDs the headers do not provide.
 *
 * Computed with toolchain/pinterface_iid.py (version-5 UUID over the WinRT
 * pinterface namespace 11f47ad5-7b73-42c0-abae-878b1e16adee + UTF-8 signature).
 * Cross-checked against the Windows SDK 10.0.16299.0 headers
 * (toolchain/downloads/winsdk-10-files/windows.ui.popups.h, windows.networking.h):
 * IVector<IUICommand*> 105139a1-..., IAsyncOperation<IUICommand*> b8770535-...,
 * IVectorView<HostName*> f4706ab1-... and IIterable<HostName*> 9e5f3ed0-... match;
 * the script's --selftest also reproduces the widl-generated IIDs of
 * IVectorView<HSTRING>, IAsyncOperation<StorageFolder*>, IAsyncOperation<UINT32>,
 * IAsyncOperation<boolean>, IMapView<HSTRING,IInspectable*> and
 * IAsyncOperationWithProgress<IBuffer*,UINT32>.  Base IIDs: IVector
 * 913337e9-11a1-4345-a3a2-4e7f956e222d, IVectorView bbe1fa4c-b0e3-4583-baef-1f1b2e483e56,
 * IIterable faa585ea-6214-4217-afda-7f46de5869b3, IIterator 6a79e863-4300-459a-9966-cbb660963ee1,
 * IMapView e480ce40-a338-4ada-adcf-272272e48cb9, IKeyValuePair 02b51929-c1c4-4a7e-8940-0312b5c18500,
 * IObservableMap 65df2bf5-bf39-41b5-aebc-5a9d865e472b, MapChangedEventHandler 179517f3-94ee-41f8-bddc-768a895544f3,
 * IAsyncOperation 9fc2b0bb-e446-44e2-aa61-9cab8f636af2, AsyncOperationCompletedHandler fcdcf02c-e5d8-4478-915a-4d90b74b83a5,
 * TypedEventHandler 9de1c534-6ae1-11e0-84e1-18a905bcc53f, EventHandler 9de1c535-6ae1-11e0-84e1-18a905bcc53f.
 * ------------------------------------------------------------------------ */
/* IVector<IUICommand*>       pinterface({913337e9-11a1-4345-a3a2-4e7f956e222d};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IVector_IUICommand, 0x105139a1, 0xdcb8, 0x5f65, 0x97,0xef, 0xcb,0x1b,0xf0,0xb7,0x5f,0x9d);
/* IVectorView<IUICommand*>   pinterface({bbe1fa4c-b0e3-4583-baef-1f1b2e483e56};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IVectorView_IUICommand, 0xed1165e6, 0xf377, 0x5b00, 0x81,0x72, 0x93,0xc1,0xbd,0x04,0xde,0xb4);
/* IIterable<IUICommand*>     pinterface({faa585ea-6214-4217-afda-7f46de5869b3};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IIterable_IUICommand, 0xe63de42b, 0x53c3, 0x5e07, 0x90,0xd3, 0x98,0x17,0x2d,0x54,0x54,0x12);
/* IIterator<IUICommand*>     pinterface({6a79e863-4300-459a-9966-cbb660963ee1};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IIterator_IUICommand, 0xf45db3d3, 0x7299, 0x57ce, 0xa7,0x3e, 0x29,0x7c,0xf0,0xaf,0x30,0x83);
/* IAsyncOperation<IUICommand*>  pinterface({9fc2b0bb-e446-44e2-aa61-9cab8f636af2};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IAsyncOperation_IUICommand, 0xb8770535, 0x6a4b, 0x52b1, 0xb5,0x78, 0xf3,0xcd,0xc5,0x00,0x7a,0x1f);
/* AsyncOperationCompletedHandler<IUICommand*>  pinterface({fcdcf02c-e5d8-4478-915a-4d90b74b83a5};{4ff93a75-4145-47ff-ac7f-dff1c1fa5b0f}) */
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_IUICommand, 0xdd33fd5b, 0xa24d, 0x5a44, 0x91,0xfe, 0xdd,0x64,0x41,0x77,0x01,0x03);
/* IAsyncOperation<ExtendedExecutionResult>  pinterface({9fc2b0bb-...};enum(Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionResult;i4)) */
DEFINE_GUID(IID_IAsyncOperation_ExtendedExecutionResult, 0x1dbb1bc9, 0x6cd7, 0x5947, 0x8c,0xd1, 0x29,0x63,0x2b,0x5a,0xa9,0x50);
/* AsyncOperationCompletedHandler<ExtendedExecutionResult>  pinterface({fcdcf02c-...};enum(Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionResult;i4)) */
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_ExtendedExecutionResult, 0x873c5c7a, 0xc638, 0x5a33, 0x9b,0x03, 0x21,0x5c,0x72,0x47,0x16,0x63);
/* TypedEventHandler<IInspectable*,ExtendedExecutionRevokedEventArgs*>
 *   pinterface({9de1c534-...};cinterface(IInspectable);rc(Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionRevokedEventArgs;{bfbc9f16-63b5-4c0b-aad6-828af5373ec3})) */
DEFINE_GUID(IID_ITypedEventHandler_IInspectable_ExtendedExecutionRevokedEventArgs, 0xb6d68d9c, 0x9546, 0x50b3, 0x8a,0xf6, 0x9c,0x98,0x5a,0x37,0x2b,0xa8);
/* IVectorView<ConnectionProfile*>  pinterface({bbe1fa4c-...};rc(Windows.Networking.Connectivity.ConnectionProfile;{71ba143c-598e-49d0-84eb-8febaedcc195})) */
DEFINE_GUID(IID_IVectorView_ConnectionProfile, 0x6db1b492, 0x3852, 0x5df8, 0xa2,0x9d, 0x69,0x44,0x00,0x2f,0x58,0xd4);
/* IIterable<ConnectionProfile*>    pinterface({faa585ea-...};rc(Windows.Networking.Connectivity.ConnectionProfile;{71ba143c-...})) */
DEFINE_GUID(IID_IIterable_ConnectionProfile, 0x34dabef9, 0x87d0, 0x5b1c, 0xa7,0xac, 0x9d,0x29,0x0a,0xde,0xb0,0xc8);
/* IIterator<ConnectionProfile*>    pinterface({6a79e863-...};rc(Windows.Networking.Connectivity.ConnectionProfile;{71ba143c-...})) */
DEFINE_GUID(IID_IIterator_ConnectionProfile, 0x89913732, 0xa08b, 0x5cb2, 0xaf,0x16, 0xbb,0xbb,0x22,0x23,0x83,0x9e);
/* IVectorView<HostName*>  pinterface({bbe1fa4c-...};rc(Windows.Networking.HostName;{bf8ecaad-ed96-49a7-9084-d416cae88dcb})) */
DEFINE_GUID(IID_IVectorView_HostName, 0xf4706ab1, 0x55a3, 0x5270, 0xaf,0xb2, 0x73,0x29,0x88,0xfe,0x82,0x27);
/* IIterable<HostName*>    pinterface({faa585ea-...};rc(Windows.Networking.HostName;{bf8ecaad-...})) */
DEFINE_GUID(IID_IIterable_HostName, 0x9e5f3ed0, 0xcf1c, 0x5d38, 0x83,0x2c, 0xac,0xea,0x61,0x64,0xbf,0x5c);
/* IIterator<HostName*>    pinterface({6a79e863-...};rc(Windows.Networking.HostName;{bf8ecaad-...})) */
DEFINE_GUID(IID_IIterator_HostName, 0x557bf83c, 0xa428, 0x5dbd, 0xa0,0xfe, 0x05,0xf6,0xee,0x54,0x3d,0x45);
/* IAsyncOperation<LaunchQuerySupportStatus>  pinterface({9fc2b0bb-...};enum(Windows.System.LaunchQuerySupportStatus;i4)) */
DEFINE_GUID(IID_IAsyncOperation_LaunchQuerySupportStatus, 0xe7539992, 0x2220, 0x5d2d, 0x82,0xc4, 0x3d,0x44,0xf8,0x75,0x0d,0x91);
/* AsyncOperationCompletedHandler<LaunchQuerySupportStatus>  pinterface({fcdcf02c-...};enum(Windows.System.LaunchQuerySupportStatus;i4)) */
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_LaunchQuerySupportStatus, 0x198cac52, 0xabcd, 0x5529, 0x93,0x3f, 0x07,0x1c,0xc9,0x3f,0xd6,0x35);
/* TypedEventHandler<MouseDevice*,MouseEventArgs*>
 *   pinterface({9de1c534-...};rc(Windows.Devices.Input.MouseDevice;{88edf458-f2c8-49f4-be1f-c256b388bc11});rc(Windows.Devices.Input.MouseEventArgs;{f625aa5d-2354-4cc7-9230-96941c969fde})) */
DEFINE_GUID(IID_ITypedEventHandler_MouseDevice_MouseEventArgs, 0x5d72e594, 0x28e4, 0x5895, 0xa3,0x4b, 0xea,0x91,0x0f,0x70,0xfd,0xbb);
/* EventHandler<BackRequestedEventArgs*>  pinterface({9de1c535-...};rc(Windows.UI.Core.BackRequestedEventArgs;{d603d28a-e411-4a4e-ba41-6a327a8675bc})) */
DEFINE_GUID(IID_IEventHandler_BackRequestedEventArgs, 0xca821060, 0x002b, 0x526d, 0x81,0x22, 0x98,0x26,0x30,0xd7,0xcd,0xbe);
/* TypedEventHandler<LoggingChannel*,IInspectable*>  pinterface({9de1c534-...};rc(Windows.Foundation.Diagnostics.LoggingChannel;{e9a50343-11d7-4f01-b5ca-cf495278c0a8});cinterface(IInspectable)) */
DEFINE_GUID(IID_ITypedEventHandler_LoggingChannel_IInspectable, 0x5bf778b9, 0xea5c, 0x55b5, 0x9b,0x52, 0xcc,0x83,0xd2,0xe3,0x49,0x89);
/* EventHandler<TracingStatusChangedEventArgs*>  pinterface({9de1c535-...};rc(Windows.Foundation.Diagnostics.TracingStatusChangedEventArgs;{410b7711-ff3b-477f-9c9a-d2efda302dc3})) */
DEFINE_GUID(IID_IEventHandler_TracingStatusChangedEventArgs, 0x2bf27008, 0x2eb4, 0x5675, 0xb1,0xcd, 0xe9,0x90,0x6c,0xc5,0xce,0x64);
/* IObservableMap<HSTRING,HSTRING>  pinterface({65df2bf5-bf39-41b5-aebc-5a9d865e472b};string;string) */
DEFINE_GUID(IID_IObservableMap_HSTRING_HSTRING, 0x1e036276, 0x2f60, 0x55f6, 0xb7,0xf3, 0xf8,0x60,0x79,0xe6,0x90,0x0b);
/* MapChangedEventHandler<HSTRING,HSTRING>  pinterface({179517f3-94ee-41f8-bddc-768a895544f3};string;string) */
DEFINE_GUID(IID_IMapChangedEventHandler_HSTRING_HSTRING, 0xe2663f37, 0x2e1b, 0x500c, 0xad,0x68, 0xc3,0xed,0x7a,0x8f,0x74,0xc8);
/* IAsyncOperation<INT64>  pinterface({9fc2b0bb-...};i8) */
DEFINE_GUID(IID_IAsyncOperation_INT64, 0xcc468085, 0x4bef, 0x5584, 0x90,0x7c, 0x92,0x23,0xd2,0x67,0x90,0x19);
/* AsyncOperationCompletedHandler<INT64>  pinterface({fcdcf02c-...};i8) */
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_INT64, 0xd3ef5872, 0x7d4e, 0x59bb, 0x95,0xed, 0x79,0xfe,0x0f,0x0d,0xbe,0x89);
/* IMapView<HSTRING,IBuffer*>  pinterface({e480ce40-...};string;{905a0fe0-bc53-11df-8c49-001e4fc686da}) */
DEFINE_GUID(IID_IMapView_HSTRING_IBuffer, 0x2cfeec4f, 0xe261, 0x5f4c, 0xae,0xe1, 0xc7,0x85,0x18,0xe9,0xd5,0xb9);
/* IKeyValuePair<HSTRING,IBuffer*>  pinterface({02b51929-...};string;{905a0fe0-...}) */
DEFINE_GUID(IID_IKeyValuePair_HSTRING_IBuffer, 0x9114f794, 0x2ceb, 0x5b03, 0x9b,0x22, 0x36,0x88,0x4e,0x1f,0x58,0xb3);
/* IIterable<IKeyValuePair<HSTRING,IBuffer*>>  pinterface({faa585ea-...};pinterface({02b51929-...};string;{905a0fe0-...})) */
DEFINE_GUID(IID_IIterable_IKeyValuePair_HSTRING_IBuffer, 0x3c9ffa92, 0x5123, 0x5ac4, 0xb1,0x11, 0x03,0xc2,0x15,0xf0,0xc5,0x1c);
/* IIterator<IKeyValuePair<HSTRING,IBuffer*>>  pinterface({6a79e863-...};pinterface({02b51929-...};string;{905a0fe0-...})) */
DEFINE_GUID(IID_IIterator_IKeyValuePair_HSTRING_IBuffer, 0x790acb62, 0xc4b3, 0x57ea, 0xa1,0x52, 0x9e,0x21,0x93,0x71,0xc6,0xdc);
/* IAsyncOperation<GameSaveProviderGetResult*>  pinterface({9fc2b0bb-...};rc(Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult;{3ab90816-d393-4d65-ac16-41c3e67ab945})) */
DEFINE_GUID(IID_IAsyncOperation_GameSaveProviderGetResult, 0x3dc36085, 0x5fec, 0x541b, 0x96,0xcf, 0x62,0x7b,0x2a,0xd8,0x0d,0x36);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_GameSaveProviderGetResult, 0x7617548d, 0x8e60, 0x50cb, 0xa1,0x1e, 0x12,0x0f,0xa2,0x08,0x2e,0x5b);
/* IAsyncOperation<GameSaveOperationResult*>  (rc(...GameSaveOperationResult;{cf0f1a05-24a0-4582-9a55-b1bbbb9388d8})) */
DEFINE_GUID(IID_IAsyncOperation_GameSaveOperationResult, 0x1c27fb97, 0x1e1a, 0x516f, 0xab,0xb2, 0x12,0xc1,0x8e,0x18,0x21,0x8d);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_GameSaveOperationResult, 0xee53e64f, 0x5319, 0x56fd, 0xa2,0x8a, 0x2c,0x47,0x4f,0xc4,0x2e,0x48);
/* IAsyncOperation<GameSaveBlobGetResult*>  (rc(...GameSaveBlobGetResult;{917281e0-7201-4953-aa2c-4008f03aef45})) */
DEFINE_GUID(IID_IAsyncOperation_GameSaveBlobGetResult, 0x7023b023, 0x7aed, 0x526c, 0xb3,0xbc, 0xbe,0x12,0xe3,0x5c,0xe1,0xcf);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_GameSaveBlobGetResult, 0x9d96282c, 0xb6ab, 0x5cd3, 0x99,0x1b, 0xa3,0x58,0xc5,0x31,0xbc,0xb6);
/* IAsyncOperation<GameSaveBlobInfoGetResult*>  (rc(...GameSaveBlobInfoGetResult;{c7578582-3697-42bf-989c-665d923b5231})) */
DEFINE_GUID(IID_IAsyncOperation_GameSaveBlobInfoGetResult, 0xd7b7f3b4, 0x6028, 0x522f, 0x84,0x9d, 0xa6,0x94,0x95,0xe4,0xdc,0xd0);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_GameSaveBlobInfoGetResult, 0x9331e53a, 0xa414, 0x51e7, 0xbf,0xbc, 0x77,0x84,0xdf,0x83,0xdc,0x8e);
/* IAsyncOperation<GameSaveContainerInfoGetResult*>  (rc(...GameSaveContainerInfoGetResult;{ffc50d74-c581-4f9d-9e39-30a10c1e4c50})) */
DEFINE_GUID(IID_IAsyncOperation_GameSaveContainerInfoGetResult, 0xcff8afeb, 0x5a18, 0x5f51, 0xb6,0x1b, 0x94,0x38,0x87,0xf7,0x29,0xee);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_GameSaveContainerInfoGetResult, 0x05f86a80, 0xbe5b, 0x5e7e, 0xb9,0x77, 0x82,0x57,0xc5,0xe4,0x8a,0xcc);
/* IVectorView/IIterable/IIterator<GameSaveBlobInfo*>  (rc(...GameSaveBlobInfo;{add38034-baf0-4645-b6d0-46edaffb3c2b})) */
DEFINE_GUID(IID_IVectorView_GameSaveBlobInfo, 0xb9c466a0, 0x2a3f, 0x5f28, 0xa1,0xc1, 0x9c,0xb1,0x92,0xf6,0xc7,0x86);
DEFINE_GUID(IID_IIterable_GameSaveBlobInfo, 0xa7c456d7, 0xfa9f, 0x536f, 0x8e,0xd2, 0x45,0x95,0x45,0x81,0x1e,0xd4);
DEFINE_GUID(IID_IIterator_GameSaveBlobInfo, 0xaaaf545b, 0xf5e9, 0x5da6, 0xaf,0x70, 0x9d,0x90,0x4c,0x7a,0x4d,0x37);
/* IVectorView/IIterable/IIterator<LanIdentifier*>  (rc(Windows.Networking.Connectivity.LanIdentifier;{48aa53aa-1108-4546-a6cb-9a74da4b7ba0})) */
DEFINE_GUID(IID_IVectorView_LanIdentifier, 0x41286159, 0xb91d, 0x5736, 0xad,0x8b, 0xe1,0x6f,0xcf,0x8a,0xce,0xd0);
DEFINE_GUID(IID_IIterable_LanIdentifier, 0xaccef3cd, 0x5d92, 0x5c01, 0x8a,0xc4, 0x79,0xfe,0x74,0xcd,0x73,0x3e);
DEFINE_GUID(IID_IIterator_LanIdentifier, 0x2c5d2f7e, 0xce9c, 0x5253, 0xa0,0xf4, 0x01,0xe5,0xbd,0xc1,0x19,0x88);
/* IVectorView/IIterable/IIterator<GameSaveContainerInfo*>  (rc(...GameSaveContainerInfo;{b7e27300-155d-4bb4-b2ba-930306f391b5})) */
DEFINE_GUID(IID_IVectorView_GameSaveContainerInfo, 0x9c490594, 0x0846, 0x50f5, 0xb2,0xef, 0xc6,0xf0,0x3e,0xe6,0x86,0x8a);
DEFINE_GUID(IID_IIterable_GameSaveContainerInfo, 0x55e4d98f, 0x0889, 0x5c06, 0xa8,0x57, 0x7d,0xd1,0x68,0xc2,0xd8,0x52);
DEFINE_GUID(IID_IIterator_GameSaveContainerInfo, 0x0ecd9756, 0x3e0d, 0x523f, 0xa5,0x49, 0x2b,0x65,0x04,0xdb,0x52,0x02);

/* ------------------------------------------------------------------------
 * system_main.c - wiring, string / buffer helpers, generic async operations,
 * collections.
 * ------------------------------------------------------------------------ */
HRESULT uwpshim_system_get_factory(const WCHAR *classname, IActivationFactory **out);
extern const WCHAR *uwpshim_system_classes[];

/* Provided by the storage group (storage_folder.c: storage_folder_create()).
 * Declared weak so this group links before the wiring agent connects the two;
 * Package.InstalledLocation returns E_NOTIMPL while the symbol is NULL. */
HRESULT uwpshim_storage_create_folder(const WCHAR *path, IStorageFolder **out) __attribute__((weak));

static inline HRESULT sys_hr_from_last_error(void)
{
    DWORD error = GetLastError();
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}
static inline HRESULT sys_hstring_dup(HSTRING str, HSTRING *out)
{
    return WindowsDuplicateString(str, out);
}
WCHAR *sys_wide_dup(const WCHAR *str);                                   /* malloc'd copy ("" for NULL) */
WCHAR *sys_wide_concat(const WCHAR *a, const WCHAR *b);                  /* malloc'd a+b */
WCHAR *sys_path_join(const WCHAR *dir, const WCHAR *name);               /* malloc'd dir\name */
const WCHAR *sys_exe_directory(void);                                    /* directory of the process exe, no trailing backslash */
HRESULT sys_create_directory_tree(const WCHAR *path);
HRESULT sys_read_file(const WCHAR *path, BYTE **data, UINT32 *size);     /* whole file, malloc'd (+1 NUL byte) */
HRESULT sys_write_file(const WCHAR *path, const void *data, UINT32 size);
WCHAR *sys_utf8_to_wide(const char *utf8, int len);                      /* malloc'd; len -1 for NUL-terminated */
char *sys_wide_to_utf8(const WCHAR *wide, int len);                      /* malloc'd; len -1 for NUL-terminated */
BOOL sys_env_set(const WCHAR *name);                                      /* environment variable set and not "0" */

/* Windows.Storage.Streams.IBuffer (+ IBufferByteAccess), self-contained. */
HRESULT sys_buffer_create(const BYTE *data, UINT32 length, IBuffer **out);          /* capacity == length, copies data (may be NULL) */
HRESULT sys_buffer_bytes(IBuffer *buffer, BYTE **data, UINT32 *length, UINT32 *capacity); /* any IBuffer with IBufferByteAccess */

/* IAsyncOperation<T> (+ IAsyncInfo).  The object is created already
 * Completed (or Error when FAILED(error)) and invokes the Completed handler as
 * soon as put_Completed is called.  The functions return S_OK when the object
 * was created; `error` is reported through IAsyncInfo::ErrorCode / GetResults.
 * sys_async_unknown / sys_async_hstring take over the caller's reference /
 * string.  `iid` is the IAsyncOperation<T> instantiation; the completed
 * handler is accepted with any IID. */
enum sys_async_kind
{
    SYS_ASYNC_UNKNOWN,   /* IUnknown *: interface / runtime class / collection results */
    SYS_ASYNC_HSTRING,
    SYS_ASYNC_UINT32,
    SYS_ASYNC_INT64,
    SYS_ASYNC_BOOLEAN,
    SYS_ASYNC_ENUM,      /* INT32 */
};
union sys_async_result
{
    IUnknown *unknown;
    HSTRING string;
    UINT32 u32;
    INT64 i64;
    boolean b;
    INT32 e;
};
HRESULT sys_async_completed(REFIID iid, const WCHAR *class_name, enum sys_async_kind kind, HRESULT error,
                            const union sys_async_result *result, void **out);
HRESULT sys_async_unknown(REFIID iid, const WCHAR *class_name, HRESULT error, IUnknown *result, void **out);
HRESULT sys_async_hstring(REFIID iid, const WCHAR *class_name, HRESULT error, HSTRING result, void **out);
HRESULT sys_async_boolean(REFIID iid, const WCHAR *class_name, HRESULT error, boolean result, void **out);
HRESULT sys_async_enum(REFIID iid, const WCHAR *class_name, HRESULT error, INT32 result, void **out);
HRESULT sys_async_uint32(REFIID iid, const WCHAR *class_name, HRESULT error, UINT32 result, void **out);
HRESULT sys_async_int64(REFIID iid, const WCHAR *class_name, HRESULT error, INT64 result, void **out);
HRESULT sys_async_action(HRESULT error, IAsyncAction **out); /* completed IAsyncAction via async.c */

/* IVector<T*> / IVectorView<T*> (+ IIterable<T*>, IIterator<T*>) over
 * AddRef'd IUnknown items.  `type` describes the instantiation: the IIDs may
 * be NULL (then that interface is not exposed; a view has vector == NULL). */
struct sys_vector_type
{
    const IID *vector;    /* IVector<T*>, NULL for a read-only view */
    const IID *view;      /* IVectorView<T*> */
    const IID *iterable;  /* IIterable<T*> */
    const IID *iterator;  /* IIterator<T*> */
    const WCHAR *class_name;
};
HRESULT sys_vector_create(const struct sys_vector_type *type, IUnknown **items, UINT32 count, ISysVector **out); /* AddRefs items */
/* IVector<HSTRING> / IVectorView<HSTRING> (+ IIterable/IIterator<HSTRING>); duplicates the strings.
 * A read-only vector (mutable == FALSE) answers IVectorView/IIterable only. */
HRESULT sys_string_vector_create(const WCHAR *const *items, UINT32 count, BOOL mutable, IVector_HSTRING **out);
/* IMap<HSTRING,HSTRING> + IMapView<HSTRING,HSTRING> + IObservableMap<HSTRING,HSTRING>
 * + IIterable<IKeyValuePair<HSTRING,HSTRING>>, in memory. */
HRESULT sys_string_map_create(IMap_HSTRING_HSTRING **out);
HRESULT sys_string_map_set(IMap_HSTRING_HSTRING *map, const WCHAR *key, const WCHAR *value);
/* IMapView<HSTRING,T*> + IIterable<IKeyValuePair<HSTRING,T*>> (+ iterator, pairs) over AddRef'd values. */
struct sys_mapview_type
{
    const IID *view;      /* IMapView<HSTRING,T*> */
    const IID *iterable;  /* IIterable<IKeyValuePair<HSTRING,T*>> */
    const IID *iterator;  /* IIterator<IKeyValuePair<HSTRING,T*>> */
    const IID *pair;      /* IKeyValuePair<HSTRING,T*> */
    const WCHAR *class_name;
};
HRESULT sys_mapview_create(const struct sys_mapview_type *type, const HSTRING *keys, IUnknown **values, UINT32 count, ISysMapView **out);
/* extra keys that Lookup/HasKey also accept for entry `index` (case-insensitive); not visible when iterating */
HRESULT sys_mapview_set_aliases(ISysMapView *map, UINT32 index, const WCHAR *alias1, const WCHAR *alias2);
/* Reads any IMapView<HSTRING,T*> implementation (ours or the app's) through
 * its IIterable<IKeyValuePair<HSTRING,T*>>: keys/values are returned AddRef'd /
 * duplicated, free with sys_mapview_free_entries. */
HRESULT sys_mapview_entries(IUnknown *mapview, REFIID iterable_iid, HSTRING **keys, IUnknown ***values, UINT32 *count);
void sys_mapview_free_entries(HSTRING *keys, IUnknown **values, UINT32 count);
/* Reads any IIterable<HSTRING>: strings duplicated, free with sys_strings_free. */
HRESULT sys_iterable_strings(IIterable_HSTRING *iterable, HSTRING **strings, UINT32 *count);
void sys_strings_free(HSTRING *strings, UINT32 count);

/* Shared vector / map instantiations */
extern const struct sys_vector_type sys_vector_type_uicommand;         /* IVector<IUICommand*> */
extern const struct sys_vector_type sys_vector_type_deviceinformation; /* IVectorView<DeviceInformation*> */
extern const struct sys_vector_type sys_vector_type_package;           /* IVectorView<Package*> */
extern const struct sys_vector_type sys_vector_type_pointerdevice;     /* IVectorView<PointerDevice*> */
extern const struct sys_vector_type sys_vector_type_connectionprofile; /* IVectorView<ConnectionProfile*> */
extern const struct sys_vector_type sys_vector_type_hostname;          /* IVectorView<HostName*> */
extern const struct sys_vector_type sys_vector_type_voiceinformation;  /* IVectorView<VoiceInformation*> */
extern const struct sys_vector_type sys_vector_type_language;          /* IVectorView<Language*> */
extern const struct sys_vector_type sys_vector_type_gamesaveblobinfo;  /* IVectorView<GameSaveBlobInfo*> */
extern const struct sys_vector_type sys_vector_type_gamesavecontainerinfo; /* IVectorView<GameSaveContainerInfo*> */
extern const struct sys_mapview_type sys_mapview_type_buffer;          /* IMapView<HSTRING,IBuffer*> */

/* ------------------------------------------------------------------------
 * Activation factories (static singletons, one per runtime class)
 * ------------------------------------------------------------------------ */
extern IActivationFactory *sys_threadpool_factory;          /* system_threading.c */
extern IActivationFactory *sys_threadpooltimer_factory;
extern IActivationFactory *sys_package_factory;             /* system_package.c */
extern IActivationFactory *sys_analyticsinfo_factory;       /* system_profile.c */
extern IActivationFactory *sys_hardwareid_factory;
extern IActivationFactory *sys_apiinformation_factory;      /* system_apiinfo.c */
extern IActivationFactory *sys_cryptobuffer_factory;        /* system_apiinfo.c */
extern IActivationFactory *sys_webauthmanager_factory;      /* system_webauth.c */
extern IActivationFactory *sys_webtokenrequest_factory;     /* system_webauth.c */
extern IActivationFactory *sys_pushchannelmanager_factory;  /* system_push.c */
extern IActivationFactory *sys_user_factory;                /* system_user.c */
extern IActivationFactory *sys_storecontext_factory;        /* system_store.c */
HRESULT uwpshim_propertyvalue_string(const WCHAR *str, IInspectable **out); /* foundation_propertyvalue.c */
/* system_webauth.c: the local profile (UWPSHIM_XBL_PROFILE); NULL gamertag when disabled */
const WCHAR *sys_xbl_gamertag(void);
const WCHAR *sys_xbl_xuid(void);
const WCHAR *sys_xbl_server(void);                                       /* your own server for Xbox Live web requests, or NULL */
const WCHAR *sys_xbl_key(void);                                          /* this install's key (system_webauth.c) */
void uwpshim_invites_start(void);                                        /* net_invites.c: from DllMain */
extern IActivationFactory *sys_globalizationprefs_factory;
extern IActivationFactory *sys_datetimeformatter_factory;   /* system_datetime.c */
extern IActivationFactory *sys_networkinfo_factory;         /* system_network.c */
extern IActivationFactory *sys_hostname_factory;
extern IActivationFactory *sys_xbldeviceaddress_factory;     /* system_xboxlive.c */
extern IActivationFactory *sys_messagewebsocket_factory;     /* system_websocket.c */
extern IActivationFactory *sys_mediadevice_factory;         /* system_media.c */
extern IActivationFactory *sys_speechsynth_factory;
extern IActivationFactory *sys_deviceinfo_factory;          /* system_devices.c */
extern IActivationFactory *sys_gamepad_factory;
extern IActivationFactory *sys_rawgamecontroller_factory;
extern IActivationFactory *sys_arcadestick_factory;
extern IActivationFactory *sys_racingwheel_factory;
extern IActivationFactory *sys_flightstick_factory;
extern IActivationFactory *sys_mousedevice_factory;
extern IActivationFactory *sys_pointerdevice_factory;
extern IActivationFactory *sys_loggingchannel_factory;      /* system_diagnostics.c */
extern IActivationFactory *sys_loggingfields_factory;
extern IActivationFactory *sys_loggingoptions_factory;
extern IActivationFactory *sys_loggingchanneloptions_factory;
extern IActivationFactory *sys_loggingactivity_factory;
extern IActivationFactory *sys_causalitytracer_factory;
extern IActivationFactory *sys_extendedexecution_factory;   /* system_appmodel.c */
extern IActivationFactory *sys_resourcecontext_factory;
extern IActivationFactory *sys_launcher_factory;
extern IActivationFactory *sys_launcheroptions_factory;
extern IActivationFactory *sys_sysnavmanager_factory;
extern IActivationFactory *sys_messagedialog_factory;       /* system_popups.c */
extern IActivationFactory *sys_uicommand_factory;
extern IActivationFactory *sys_uri_factory;                 /* system_uri.c */
extern IActivationFactory *sys_xmldocument_factory;         /* system_xml.c */
extern IActivationFactory *sys_jsonobject_factory;          /* system_json.c */
extern IActivationFactory *sys_jsonarray_factory;
extern IActivationFactory *sys_jsonvalue_factory;
extern IActivationFactory *sys_gamesaveprovider_factory;    /* system_gamesave.c */

/* ActivateInstance for classes without a default constructor (logs, E_NOTIMPL). */
HRESULT STDMETHODCALLTYPE sys_factory_no_activate(IActivationFactory *iface, IInspectable **instance);

/* Factory boilerplate: a static singleton exposing IActivationFactory plus
 * the statics interfaces listed in its iface table (the first entry must be
 * IActivationFactory).  ActivateInstance is supplied by the class file
 * (sys_factory_no_activate for static-only classes).  Unlike
 * DEFINE_PRIMARY_IINSPECTABLE the helper names are prefixed, so several
 * factories can live in one file. */
#define SYS_DEFINE_FACTORY(pfx, impl_type, table, classname, activate_fn)                               \
    static inline impl_type *pfx##_factory_impl(IActivationFactory *iface)                             \
    {                                                                                                  \
        return CONTAINING_RECORD(iface, impl_type, IActivationFactory_iface);                          \
    }                                                                                                  \
    static HRESULT STDMETHODCALLTYPE pfx##_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out) \
    {                                                                                                  \
        return uwpshim_qi(pfx##_factory_impl(iface), table, ARRAY_SIZE(table), iid, out, #impl_type);  \
    }                                                                                                  \
    static ULONG STDMETHODCALLTYPE pfx##_factory_AddRef(IActivationFactory *iface)                     \
    {                                                                                                  \
        return InterlockedIncrement(&pfx##_factory_impl(iface)->ref);                                  \
    }                                                                                                  \
    static ULONG STDMETHODCALLTYPE pfx##_factory_Release(IActivationFactory *iface)                    \
    {                                                                                                  \
        return InterlockedDecrement(&pfx##_factory_impl(iface)->ref); /* static object, never freed */ \
    }                                                                                                  \
    static HRESULT STDMETHODCALLTYPE pfx##_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids) \
    {                                                                                                  \
        (void)iface;                                                                                   \
        return uwpshim_get_iids(table, ARRAY_SIZE(table), iid_count, iids);                            \
    }                                                                                                  \
    static HRESULT STDMETHODCALLTYPE pfx##_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name) \
    {                                                                                                  \
        (void)iface;                                                                                   \
        if (!class_name) return E_POINTER;                                                             \
        return hstring_from_wide(classname, class_name);                                               \
    }                                                                                                  \
    static HRESULT STDMETHODCALLTYPE pfx##_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level) \
    {                                                                                                  \
        (void)iface;                                                                                   \
        if (!trust_level) return E_POINTER;                                                            \
        *trust_level = BaseTrust;                                                                      \
        return S_OK;                                                                                   \
    }                                                                                                  \
    static const IActivationFactoryVtbl pfx##_factory_vtbl =                                           \
    {                                                                                                  \
        pfx##_factory_QueryInterface,                                                                  \
        pfx##_factory_AddRef,                                                                          \
        pfx##_factory_Release,                                                                         \
        pfx##_factory_GetIids,                                                                         \
        pfx##_factory_GetRuntimeClassName,                                                             \
        pfx##_factory_GetTrustLevel,                                                                   \
        activate_fn,                                                                                   \
    };
/* Statics interface of a factory: forwards IUnknown/IInspectable to the
 * IActivationFactory (prefixed helper names, see above). */
#define SYS_DEFINE_STATICS(pfx, iface_type, impl_type) \
    DEFINE_IINSPECTABLE_(pfx, iface_type, impl_type, pfx##_impl, iface_type##_iface, &impl->IActivationFactory_iface)

/* ------------------------------------------------------------------------
 * Cross-module hooks
 * ------------------------------------------------------------------------ */
/* system_devices.c: raise MouseDevice.MouseMoved with the given relative
 * motion.  The wiring agent calls this from the CoreWindow window proc on
 * WM_INPUT (after RegisterRawInputDevices(RIM_TYPEMOUSE) on the CoreWindow). */
void uwpshim_mouse_moved(int dx, int dy);
/* system_uri.c: parse a URI string (NULL out on failure, same rules as Uri(String)). */
HRESULT sys_uri_create(const WCHAR *uri, IUriRuntimeClass **out);
/* system_popups.c */
HRESULT sys_uicommand_create(HSTRING label, IUICommandInvokedHandler *handler, IInspectable *id, IUICommand **out);
/* system_package.c: values parsed from AppxManifest.xml (never NULL after the first call) */
void sys_sha256(const void *data, size_t size, BYTE digest[32]);
const WCHAR *sys_package_name(void);
const WCHAR *sys_package_family_name(void);
const WCHAR *sys_package_publisher_id(void);
const WCHAR *sys_package_local_state(void);  /* %LOCALAPPDATA%\Packages\<family>\LocalState (created on demand), NULL on failure */

#endif /* UWPSHIM_SYSTEM_PRIVATE_H */
