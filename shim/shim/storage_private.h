/* uwpshim - Windows.Storage / Windows.Storage.Streams runtime classes ("storage" group).
 *
 * Private header shared by shim/storage_*.c: WinRT headers, the interfaces
 * Wine's IDLs lack (IIDs and ABI order from the windows-rs bindings, see the
 * comments on each one), the parameterized-interface IIDs the headers do not
 * provide (computed with toolchain/pinterface_iid.py) and the cross-module
 * APIs of the storage objects.
 *
 * Wiring (done by main.c): uwpshim_storage_get_factory() / uwpshim_storage_classes[].
 */
#ifndef UWPSHIM_STORAGE_PRIVATE_H
#define UWPSHIM_STORAGE_PRIVATE_H

/* windows.storage*.h are pulled in transitively by uwpshim_private.h, so the
 * short-name switches must be set before it is included. */
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Storage_FileProperties

#include "uwpshim_private.h"

#include <windows.storage.h>
#include <windows.storage.streams.h>
#include <windows.storage.fileproperties.h>

/* ------------------------------------------------------------------------
 * Interfaces missing from Wine's IDLs.
 *
 * Source: windows-rs crates/libs/windows/src/Windows/Storage/mod.rs and
 * Storage/Streams/mod.rs (master, copies in toolchain/downloads/windows-rs/);
 * the *_Vtbl structs there list the methods in ABI order.  Same technique as
 * toolchain/include/uwpshim_extra.h and the ICoreDispatcher2 block in
 * uwpshim_private.h.
 * ------------------------------------------------------------------------ */

/* Windows.Storage.IStorageItem2 {53f926d2-083c-4283-b45b-81c007237e44} */
DEFINE_GUID(IID_IStorageItem2, 0x53f926d2, 0x083c, 0x4283, 0xb4,0x5b, 0x81,0xc0,0x07,0x23,0x7e,0x44);
#define IStorageItem2 __x_ABI_CWindows_CStorage_CIStorageItem2
typedef struct IStorageItem2 IStorageItem2;
typedef struct IStorageItem2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IStorageItem2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IStorageItem2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IStorageItem2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IStorageItem2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IStorageItem2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IStorageItem2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetParentAsync)(IStorageItem2 *This, IAsyncOperation_StorageFolder **operation);
    HRESULT (STDMETHODCALLTYPE *IsEqual)(IStorageItem2 *This, IStorageItem *item, boolean *value);
    END_INTERFACE
} IStorageItem2Vtbl;
struct IStorageItem2
{
    CONST_VTBL IStorageItem2Vtbl *lpVtbl;
};
#define IStorageItem2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IStorageItem2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IStorageItem2_Release(This) (This)->lpVtbl->Release(This)
#define IStorageItem2_GetParentAsync(This,operation) (This)->lpVtbl->GetParentAsync(This,operation)
#define IStorageItem2_IsEqual(This,item,value) (This)->lpVtbl->IsEqual(This,item,value)

/* Windows.Storage.IStorageFolder2 {e827e8b9-08d9-4a8e-a0ac-fe5ed3cbbbd3} */
DEFINE_GUID(IID_IStorageFolder2, 0xe827e8b9, 0x08d9, 0x4a8e, 0xa0,0xac, 0xfe,0x5e,0xd3,0xcb,0xbb,0xd3);
#define IStorageFolder2 __x_ABI_CWindows_CStorage_CIStorageFolder2
typedef struct IStorageFolder2 IStorageFolder2;
typedef struct IStorageFolder2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IStorageFolder2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IStorageFolder2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IStorageFolder2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IStorageFolder2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IStorageFolder2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IStorageFolder2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *TryGetItemAsync)(IStorageFolder2 *This, HSTRING name, IAsyncOperation_IStorageItem **operation);
    END_INTERFACE
} IStorageFolder2Vtbl;
struct IStorageFolder2
{
    CONST_VTBL IStorageFolder2Vtbl *lpVtbl;
};
#define IStorageFolder2_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IStorageFolder2_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IStorageFolder2_Release(This) (This)->lpVtbl->Release(This)
#define IStorageFolder2_TryGetItemAsync(This,name,operation) (This)->lpVtbl->TryGetItemAsync(This,name,operation)

/* Windows.Storage.IStorageFolderStatics {08f327ff-85d5-48b9-aee9-28511e339f9f}
 * (windows.storage.h only forward-declares the interface type) */
DEFINE_GUID(IID_IStorageFolderStatics, 0x08f327ff, 0x85d5, 0x48b9, 0xae,0xe9, 0x28,0x51,0x1e,0x33,0x9f,0x9f);
#define IStorageFolderStatics __x_ABI_CWindows_CStorage_CIStorageFolderStatics
typedef struct IStorageFolderStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IStorageFolderStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IStorageFolderStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IStorageFolderStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IStorageFolderStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IStorageFolderStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IStorageFolderStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetFolderFromPathAsync)(IStorageFolderStatics *This, HSTRING path, IAsyncOperation_StorageFolder **operation);
    END_INTERFACE
} IStorageFolderStaticsVtbl;
interface __x_ABI_CWindows_CStorage_CIStorageFolderStatics
{
    CONST_VTBL IStorageFolderStaticsVtbl *lpVtbl;
};
#define IStorageFolderStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IStorageFolderStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IStorageFolderStatics_Release(This) (This)->lpVtbl->Release(This)
#define IStorageFolderStatics_GetFolderFromPathAsync(This,path,operation) (This)->lpVtbl->GetFolderFromPathAsync(This,path,operation)

/* Windows.Storage.IStorageFileStatics {5984c710-daf2-43c8-8bb4-a4d3eacfd03f}
 * (forward-declared only).  StreamedFileDataRequestedHandler is not in Wine's
 * IDLs; the delegate parameters are declared as IUnknown *. */
DEFINE_GUID(IID_IStorageFileStatics, 0x5984c710, 0xdaf2, 0x43c8, 0x8b,0xb4, 0xa4,0xd3,0xea,0xcf,0xd0,0x3f);
#define IStorageFileStatics __x_ABI_CWindows_CStorage_CIStorageFileStatics
typedef struct IStorageFileStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IStorageFileStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IStorageFileStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IStorageFileStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IStorageFileStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IStorageFileStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IStorageFileStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetFileFromPathAsync)(IStorageFileStatics *This, HSTRING path, IAsyncOperation_StorageFile **operation);
    HRESULT (STDMETHODCALLTYPE *GetFileFromApplicationUriAsync)(IStorageFileStatics *This, IUriRuntimeClass *uri, IAsyncOperation_StorageFile **operation);
    HRESULT (STDMETHODCALLTYPE *CreateStreamedFileAsync)(IStorageFileStatics *This, HSTRING display_name_with_extension, IUnknown *data_requested, IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **operation);
    HRESULT (STDMETHODCALLTYPE *ReplaceWithStreamedFileAsync)(IStorageFileStatics *This, IStorageFile *file_to_replace, IUnknown *data_requested, IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **operation);
    HRESULT (STDMETHODCALLTYPE *CreateStreamedFileFromUriAsync)(IStorageFileStatics *This, HSTRING display_name_with_extension, IUriRuntimeClass *uri, IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **operation);
    HRESULT (STDMETHODCALLTYPE *ReplaceWithStreamedFileFromUriAsync)(IStorageFileStatics *This, IStorageFile *file_to_replace, IUriRuntimeClass *uri, IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **operation);
    END_INTERFACE
} IStorageFileStaticsVtbl;
interface __x_ABI_CWindows_CStorage_CIStorageFileStatics
{
    CONST_VTBL IStorageFileStaticsVtbl *lpVtbl;
};
#define IStorageFileStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IStorageFileStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IStorageFileStatics_Release(This) (This)->lpVtbl->Release(This)
#define IStorageFileStatics_GetFileFromPathAsync(This,path,operation) (This)->lpVtbl->GetFileFromPathAsync(This,path,operation)
#define IStorageFileStatics_GetFileFromApplicationUriAsync(This,uri,operation) (This)->lpVtbl->GetFileFromApplicationUriAsync(This,uri,operation)

/* Windows.Storage.IStorageItemProperties {86664478-8029-46fe-a789-1c2f3e2ffb5c}.
 * ThumbnailMode / ThumbnailOptions (Windows.Storage.FileProperties) are not in
 * Wine's IDLs: declared as INT32 / UINT32; StorageItemThumbnail operations as void **. */
DEFINE_GUID(IID_IStorageItemProperties, 0x86664478, 0x8029, 0x46fe, 0xa7,0x89, 0x1c,0x2f,0x3e,0x2f,0xfb,0x5c);
#define IStorageItemProperties __x_ABI_CWindows_CStorage_CIStorageItemProperties
typedef struct IStorageItemProperties IStorageItemProperties;
typedef struct IStorageItemPropertiesVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IStorageItemProperties *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IStorageItemProperties *This);
    ULONG (STDMETHODCALLTYPE *Release)(IStorageItemProperties *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IStorageItemProperties *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IStorageItemProperties *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IStorageItemProperties *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetThumbnailAsyncOverloadDefaultSizeDefaultOptions)(IStorageItemProperties *This, INT32 mode, void **operation);
    HRESULT (STDMETHODCALLTYPE *GetThumbnailAsyncOverloadDefaultOptions)(IStorageItemProperties *This, INT32 mode, UINT32 requested_size, void **operation);
    HRESULT (STDMETHODCALLTYPE *GetThumbnailAsync)(IStorageItemProperties *This, INT32 mode, UINT32 requested_size, UINT32 options, void **operation);
    HRESULT (STDMETHODCALLTYPE *get_DisplayName)(IStorageItemProperties *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_DisplayType)(IStorageItemProperties *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_FolderRelativeId)(IStorageItemProperties *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Properties)(IStorageItemProperties *This, IStorageItemContentProperties **value);
    END_INTERFACE
} IStorageItemPropertiesVtbl;
struct IStorageItemProperties
{
    CONST_VTBL IStorageItemPropertiesVtbl *lpVtbl;
};
#define IStorageItemProperties_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IStorageItemProperties_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IStorageItemProperties_Release(This) (This)->lpVtbl->Release(This)
#define IStorageItemProperties_get_DisplayName(This,value) (This)->lpVtbl->get_DisplayName(This,value)
#define IStorageItemProperties_get_DisplayType(This,value) (This)->lpVtbl->get_DisplayType(This,value)
#define IStorageItemProperties_get_FolderRelativeId(This,value) (This)->lpVtbl->get_FolderRelativeId(This,value)

/* Windows.Storage.IFileIOStatics {887411eb-7f54-4732-a5f0-5e43e3b8c2f5}.
 * ReadLinesAsync returns IAsyncOperation<IVector<HSTRING>> (see IID below);
 * declared here as the generic async shape (void **). */
DEFINE_GUID(IID_IFileIOStatics, 0x887411eb, 0x7f54, 0x4732, 0xa5,0xf0, 0x5e,0x43,0xe3,0xb8,0xc2,0xf5);
#define IFileIOStatics __x_ABI_CWindows_CStorage_CIFileIOStatics
typedef struct IFileIOStatics IFileIOStatics;
typedef struct IFileIOStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IFileIOStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IFileIOStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IFileIOStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IFileIOStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IFileIOStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IFileIOStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *ReadTextAsync)(IFileIOStatics *This, IStorageFile *file, IAsyncOperation_HSTRING **operation);
    HRESULT (STDMETHODCALLTYPE *ReadTextWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, UnicodeEncoding encoding, IAsyncOperation_HSTRING **operation);
    HRESULT (STDMETHODCALLTYPE *WriteTextAsync)(IFileIOStatics *This, IStorageFile *file, HSTRING contents, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *WriteTextWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, HSTRING contents, UnicodeEncoding encoding, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *AppendTextAsync)(IFileIOStatics *This, IStorageFile *file, HSTRING contents, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *AppendTextWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, HSTRING contents, UnicodeEncoding encoding, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *ReadLinesAsync)(IFileIOStatics *This, IStorageFile *file, void **operation);
    HRESULT (STDMETHODCALLTYPE *ReadLinesWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, UnicodeEncoding encoding, void **operation);
    HRESULT (STDMETHODCALLTYPE *WriteLinesAsync)(IFileIOStatics *This, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *WriteLinesWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, IIterable_HSTRING *lines, UnicodeEncoding encoding, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *AppendLinesAsync)(IFileIOStatics *This, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *AppendLinesWithEncodingAsync)(IFileIOStatics *This, IStorageFile *file, IIterable_HSTRING *lines, UnicodeEncoding encoding, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *ReadBufferAsync)(IFileIOStatics *This, IStorageFile *file, IAsyncOperation_IBuffer **operation);
    HRESULT (STDMETHODCALLTYPE *WriteBufferAsync)(IFileIOStatics *This, IStorageFile *file, IBuffer *buffer, IAsyncAction **operation);
    HRESULT (STDMETHODCALLTYPE *WriteBytesAsync)(IFileIOStatics *This, IStorageFile *file, UINT32 buffer_size, BYTE *buffer, IAsyncAction **operation);
    END_INTERFACE
} IFileIOStaticsVtbl;
struct IFileIOStatics
{
    CONST_VTBL IFileIOStaticsVtbl *lpVtbl;
};
#define IFileIOStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IFileIOStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IFileIOStatics_Release(This) (This)->lpVtbl->Release(This)
#define IFileIOStatics_ReadTextAsync(This,file,operation) (This)->lpVtbl->ReadTextAsync(This,file,operation)
#define IFileIOStatics_WriteTextAsync(This,file,contents,operation) (This)->lpVtbl->WriteTextAsync(This,file,contents,operation)
#define IFileIOStatics_AppendTextAsync(This,file,contents,operation) (This)->lpVtbl->AppendTextAsync(This,file,contents,operation)
#define IFileIOStatics_ReadLinesAsync(This,file,operation) (This)->lpVtbl->ReadLinesAsync(This,file,operation)
#define IFileIOStatics_ReadBufferAsync(This,file,operation) (This)->lpVtbl->ReadBufferAsync(This,file,operation)
#define IFileIOStatics_WriteBufferAsync(This,file,buffer,operation) (This)->lpVtbl->WriteBufferAsync(This,file,buffer,operation)
#define IFileIOStatics_WriteBytesAsync(This,file,size,buffer,operation) (This)->lpVtbl->WriteBytesAsync(This,file,size,buffer,operation)

/* Windows.Storage.Streams.IBufferByteAccess {905a0fef-bc53-11df-8c49-001e4fc686da}
 * (COM interface, IUnknown-based; windows-rs Win32/System/WinRT/mod.rs) */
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

/* Windows.Storage.Streams.IDataReader {e2b50029-b4c1-4314-a4b8-fb813a2f275e} */
DEFINE_GUID(IID_IDataReader, 0xe2b50029, 0xb4c1, 0x4314, 0xa4,0xb8, 0xfb,0x81,0x3a,0x2f,0x27,0x5e);
#define IDataReader __x_ABI_CWindows_CStorage_CStreams_CIDataReader
typedef struct IDataReader IDataReader;
typedef struct IDataReaderVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReader *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDataReader *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDataReader *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReader *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReader *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReader *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_UnconsumedBufferLength)(IDataReader *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *get_UnicodeEncoding)(IDataReader *This, UnicodeEncoding *value);
    HRESULT (STDMETHODCALLTYPE *put_UnicodeEncoding)(IDataReader *This, UnicodeEncoding value);
    HRESULT (STDMETHODCALLTYPE *get_ByteOrder)(IDataReader *This, ByteOrder *value);
    HRESULT (STDMETHODCALLTYPE *put_ByteOrder)(IDataReader *This, ByteOrder value);
    HRESULT (STDMETHODCALLTYPE *get_InputStreamOptions)(IDataReader *This, InputStreamOptions *value);
    HRESULT (STDMETHODCALLTYPE *put_InputStreamOptions)(IDataReader *This, InputStreamOptions value);
    HRESULT (STDMETHODCALLTYPE *ReadByte)(IDataReader *This, BYTE *value);
    HRESULT (STDMETHODCALLTYPE *ReadBytes)(IDataReader *This, UINT32 value_size, BYTE *value);
    HRESULT (STDMETHODCALLTYPE *ReadBuffer)(IDataReader *This, UINT32 length, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *ReadBoolean)(IDataReader *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *ReadGuid)(IDataReader *This, GUID *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt16)(IDataReader *This, INT16 *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt32)(IDataReader *This, INT32 *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt64)(IDataReader *This, INT64 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt16)(IDataReader *This, UINT16 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt32)(IDataReader *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt64)(IDataReader *This, UINT64 *value);
    HRESULT (STDMETHODCALLTYPE *ReadSingle)(IDataReader *This, FLOAT *value);
    HRESULT (STDMETHODCALLTYPE *ReadDouble)(IDataReader *This, DOUBLE *value);
    HRESULT (STDMETHODCALLTYPE *ReadString)(IDataReader *This, UINT32 code_unit_count, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *ReadDateTime)(IDataReader *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *ReadTimeSpan)(IDataReader *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *LoadAsync)(IDataReader *This, UINT32 count, IAsyncOperation_UINT32 **operation);
    HRESULT (STDMETHODCALLTYPE *DetachBuffer)(IDataReader *This, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *DetachStream)(IDataReader *This, IInputStream **stream);
    END_INTERFACE
} IDataReaderVtbl;
struct IDataReader
{
    CONST_VTBL IDataReaderVtbl *lpVtbl;
};
#define IDataReader_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDataReader_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDataReader_Release(This) (This)->lpVtbl->Release(This)
#define IDataReader_get_UnconsumedBufferLength(This,value) (This)->lpVtbl->get_UnconsumedBufferLength(This,value)
#define IDataReader_put_UnicodeEncoding(This,value) (This)->lpVtbl->put_UnicodeEncoding(This,value)
#define IDataReader_put_ByteOrder(This,value) (This)->lpVtbl->put_ByteOrder(This,value)
#define IDataReader_ReadByte(This,value) (This)->lpVtbl->ReadByte(This,value)
#define IDataReader_ReadBytes(This,size,value) (This)->lpVtbl->ReadBytes(This,size,value)
#define IDataReader_ReadBuffer(This,length,buffer) (This)->lpVtbl->ReadBuffer(This,length,buffer)
#define IDataReader_ReadInt32(This,value) (This)->lpVtbl->ReadInt32(This,value)
#define IDataReader_ReadUInt32(This,value) (This)->lpVtbl->ReadUInt32(This,value)
#define IDataReader_ReadString(This,count,value) (This)->lpVtbl->ReadString(This,count,value)
#define IDataReader_LoadAsync(This,count,operation) (This)->lpVtbl->LoadAsync(This,count,operation)
#define IDataReader_DetachBuffer(This,buffer) (This)->lpVtbl->DetachBuffer(This,buffer)
#define IDataReader_DetachStream(This,stream) (This)->lpVtbl->DetachStream(This,stream)

/* Windows.Storage.Streams.IDataReaderFactory {d7527847-57da-4e15-914c-06806699a098} */
DEFINE_GUID(IID_IDataReaderFactory, 0xd7527847, 0x57da, 0x4e15, 0x91,0x4c, 0x06,0x80,0x66,0x99,0xa0,0x98);
#define IDataReaderFactory __x_ABI_CWindows_CStorage_CStreams_CIDataReaderFactory
typedef struct IDataReaderFactory IDataReaderFactory;
typedef struct IDataReaderFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReaderFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDataReaderFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDataReaderFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReaderFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReaderFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReaderFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateDataReader)(IDataReaderFactory *This, IInputStream *input_stream, IDataReader **data_reader);
    END_INTERFACE
} IDataReaderFactoryVtbl;
struct IDataReaderFactory
{
    CONST_VTBL IDataReaderFactoryVtbl *lpVtbl;
};
#define IDataReaderFactory_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDataReaderFactory_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDataReaderFactory_Release(This) (This)->lpVtbl->Release(This)
#define IDataReaderFactory_CreateDataReader(This,stream,reader) (This)->lpVtbl->CreateDataReader(This,stream,reader)

/* Windows.Storage.Streams.IDataReaderStatics {11fcbfc8-f93a-471b-b121-f379e349313c} */
DEFINE_GUID(IID_IDataReaderStatics, 0x11fcbfc8, 0xf93a, 0x471b, 0xb1,0x21, 0xf3,0x79,0xe3,0x49,0x31,0x3c);
#define IDataReaderStatics __x_ABI_CWindows_CStorage_CStreams_CIDataReaderStatics
typedef struct IDataReaderStatics IDataReaderStatics;
typedef struct IDataReaderStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReaderStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDataReaderStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDataReaderStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReaderStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReaderStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReaderStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *FromBuffer)(IDataReaderStatics *This, IBuffer *buffer, IDataReader **data_reader);
    END_INTERFACE
} IDataReaderStaticsVtbl;
struct IDataReaderStatics
{
    CONST_VTBL IDataReaderStaticsVtbl *lpVtbl;
};
#define IDataReaderStatics_QueryInterface(This,riid,ppvObject) (This)->lpVtbl->QueryInterface(This,riid,ppvObject)
#define IDataReaderStatics_AddRef(This) (This)->lpVtbl->AddRef(This)
#define IDataReaderStatics_Release(This) (This)->lpVtbl->Release(This)
#define IDataReaderStatics_FromBuffer(This,buffer,reader) (This)->lpVtbl->FromBuffer(This,buffer,reader)

/* ------------------------------------------------------------------------
 * Parameterized interface IIDs the headers do not provide.
 *
 * Computed with toolchain/pinterface_iid.py (version-5 UUID over the WinRT
 * pinterface namespace 11f47ad5-7b73-42c0-abae-878b1e16adee + UTF-8 signature;
 * cross-checked: the script reproduces the widl-generated IIDs of
 * IAsyncOperation<StorageFolder>, IVectorView<HSTRING>, IAsyncOperation<UINT32>,
 * IAsyncOperation<boolean>, IMapView<HSTRING,IInspectable*> and
 * IAsyncOperationWithProgress<IBuffer*,UINT32>, and windows-rs
 * crates/libs/core/src/guid.rs + collections/future bindings use the same
 * namespace bytes, base IIDs and "pinterface({..};..)" signature strings).
 *
 *   IAsyncOperation<IVector<HSTRING>>
 *     pinterface({9fc2b0bb-e446-44e2-aa61-9cab8f636af2};pinterface({913337e9-11a1-4345-a3a2-4e7f956e222d};string))
 *     = 92b02cd3-aa6e-573d-bc03-8d2309cba3eb
 *   AsyncOperationCompletedHandler<IVector<HSTRING>>
 *     pinterface({fcdcf02c-e5d8-4478-915a-4d90b74b83a5};pinterface({913337e9-11a1-4345-a3a2-4e7f956e222d};string))
 *     = fae4b396-97c8-5cc3-bf88-ea3098edf6b2
 * ------------------------------------------------------------------------ */
DEFINE_GUID(IID_IAsyncOperation_IVector_HSTRING, 0x92b02cd3, 0xaa6e, 0x573d, 0xbc,0x03, 0x8d,0x23,0x09,0xcb,0xa3,0xeb);
DEFINE_GUID(IID_IAsyncOperationCompletedHandler_IVector_HSTRING, 0xfae4b396, 0x97c8, 0x5cc3, 0xbf,0x88, 0xea,0x30,0x98,0xed,0xf6,0xb2);
/*   IIterable<StorageFile>
 *     pinterface({faa585ea-6214-4217-afda-7f46de5869b3};rc(Windows.Storage.StorageFile;{fa3f6186-4214-428c-a64c-14c9ac7315ea}))
 *     = 9ac00304-83ea-5688-87b6-ae38aab65d0b
 *   IIterator<StorageFile>
 *     pinterface({6a79e863-4300-459a-9966-cbb660963ee1};rc(Windows.Storage.StorageFile;{fa3f6186-4214-428c-a64c-14c9ac7315ea}))
 *     = 43e29f53-0298-55aa-a6c8-4edd323d9598
 *   IIterable<StorageFolder>
 *     pinterface({faa585ea-6214-4217-afda-7f46de5869b3};rc(Windows.Storage.StorageFolder;{72d1cb78-b3ef-4f75-a80b-6fd9dae2944b}))
 *     = 4669befc-ae5c-52b1-8a97-5466ce61e94e
 *   IIterator<StorageFolder>
 *     pinterface({6a79e863-4300-459a-9966-cbb660963ee1};rc(Windows.Storage.StorageFolder;{72d1cb78-b3ef-4f75-a80b-6fd9dae2944b}))
 *     = 5aac96fb-b3b9-5a7f-a920-4b5a8df81168
 *   (the same script reproduces the header's IIterable/IIterator<IStorageItem>
 *   bb8b8418-65d1-544b-b083-6d172f568c73 / 05b487c2-3830-5d3c-98da-25fa11542dbd) */
DEFINE_GUID(IID_IIterable_StorageFile, 0x9ac00304, 0x83ea, 0x5688, 0x87,0xb6, 0xae,0x38,0xaa,0xb6,0x5d,0x0b);
DEFINE_GUID(IID_IIterator_StorageFile, 0x43e29f53, 0x0298, 0x55aa, 0xa6,0xc8, 0x4e,0xdd,0x32,0x3d,0x95,0x98);
DEFINE_GUID(IID_IIterable_StorageFolder, 0x4669befc, 0xae5c, 0x52b1, 0x8a,0x97, 0x54,0x66,0xce,0x61,0xe9,0x4e);
DEFINE_GUID(IID_IIterator_StorageFolder, 0x5aac96fb, 0xb3b9, 0x5a7f, 0xa9,0x20, 0x4b,0x5a,0x8d,0xf8,0x11,0x68);

/* ------------------------------------------------------------------------
 * Generic ABI shapes.  Every IAsyncOperation<T> has the vtable
 * {IInspectable, put_Completed, get_Completed, GetResults}, every
 * IAsyncOperationWithProgress<T,P> {IInspectable, put_Progress, get_Progress,
 * put_Completed, get_Completed, GetResults}, every IVectorView<T*>
 * {IInspectable, GetAt, get_Size, IndexOf, GetMany}, every IIterable<T*>
 * {IInspectable, First} and every IIterator<T*> {IInspectable, get_Current,
 * get_HasCurrent, MoveNext, GetMany}; pointer-sized results are passed
 * identically on x64, so one implementation serves every instantiation and
 * the object is parameterized by the instantiation's IID.
 * ------------------------------------------------------------------------ */
typedef struct IAsyncGeneric IAsyncGeneric;
typedef struct IAsyncGenericVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IAsyncGeneric *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IAsyncGeneric *This);
    ULONG (STDMETHODCALLTYPE *Release)(IAsyncGeneric *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IAsyncGeneric *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IAsyncGeneric *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IAsyncGeneric *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *put_Completed)(IAsyncGeneric *This, IUnknown *handler);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(IAsyncGeneric *This, IUnknown **handler);
    HRESULT (STDMETHODCALLTYPE *GetResults)(IAsyncGeneric *This, void *results);
    END_INTERFACE
} IAsyncGenericVtbl;
typedef struct IAsyncGenericWithProgressVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IAsyncGeneric *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IAsyncGeneric *This);
    ULONG (STDMETHODCALLTYPE *Release)(IAsyncGeneric *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IAsyncGeneric *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IAsyncGeneric *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IAsyncGeneric *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *put_Progress)(IAsyncGeneric *This, IUnknown *handler);
    HRESULT (STDMETHODCALLTYPE *get_Progress)(IAsyncGeneric *This, IUnknown **handler);
    HRESULT (STDMETHODCALLTYPE *put_Completed)(IAsyncGeneric *This, IUnknown *handler);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(IAsyncGeneric *This, IUnknown **handler);
    HRESULT (STDMETHODCALLTYPE *GetResults)(IAsyncGeneric *This, void *results);
    END_INTERFACE
} IAsyncGenericWithProgressVtbl;
struct IAsyncGeneric
{
    CONST_VTBL IAsyncGenericVtbl *lpVtbl;
};
/* The completed delegates all have the shape Invoke(handler, operation, status). */
typedef struct IAsyncGenericCompletedHandler IAsyncGenericCompletedHandler;
typedef struct IAsyncGenericCompletedHandlerVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IAsyncGenericCompletedHandler *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IAsyncGenericCompletedHandler *This);
    ULONG (STDMETHODCALLTYPE *Release)(IAsyncGenericCompletedHandler *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(IAsyncGenericCompletedHandler *This, IAsyncGeneric *operation, AsyncStatus status);
    END_INTERFACE
} IAsyncGenericCompletedHandlerVtbl;
struct IAsyncGenericCompletedHandler
{
    CONST_VTBL IAsyncGenericCompletedHandlerVtbl *lpVtbl;
};

typedef struct IVectorViewGeneric IVectorViewGeneric;
typedef struct IVectorViewGenericVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IVectorViewGeneric *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IVectorViewGeneric *This);
    ULONG (STDMETHODCALLTYPE *Release)(IVectorViewGeneric *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IVectorViewGeneric *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IVectorViewGeneric *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IVectorViewGeneric *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetAt)(IVectorViewGeneric *This, UINT32 index, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_Size)(IVectorViewGeneric *This, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *IndexOf)(IVectorViewGeneric *This, IUnknown *element, UINT32 *index, BOOLEAN *value);
    HRESULT (STDMETHODCALLTYPE *GetMany)(IVectorViewGeneric *This, UINT32 start_index, UINT32 items_size, IUnknown **items, UINT32 *value);
    END_INTERFACE
} IVectorViewGenericVtbl;
struct IVectorViewGeneric
{
    CONST_VTBL IVectorViewGenericVtbl *lpVtbl;
};
typedef struct IIterableGeneric IIterableGeneric;
typedef struct IIterableGenericVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IIterableGeneric *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IIterableGeneric *This);
    ULONG (STDMETHODCALLTYPE *Release)(IIterableGeneric *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IIterableGeneric *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IIterableGeneric *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IIterableGeneric *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *First)(IIterableGeneric *This, void **value);
    END_INTERFACE
} IIterableGenericVtbl;
struct IIterableGeneric
{
    CONST_VTBL IIterableGenericVtbl *lpVtbl;
};
typedef struct IIteratorGeneric IIteratorGeneric;
typedef struct IIteratorGenericVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IIteratorGeneric *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IIteratorGeneric *This);
    ULONG (STDMETHODCALLTYPE *Release)(IIteratorGeneric *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IIteratorGeneric *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IIteratorGeneric *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IIteratorGeneric *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Current)(IIteratorGeneric *This, IUnknown **value);
    HRESULT (STDMETHODCALLTYPE *get_HasCurrent)(IIteratorGeneric *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *MoveNext)(IIteratorGeneric *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *GetMany)(IIteratorGeneric *This, UINT32 items_size, IUnknown **items, UINT32 *value);
    END_INTERFACE
} IIteratorGenericVtbl;
struct IIteratorGeneric
{
    CONST_VTBL IIteratorGenericVtbl *lpVtbl;
};

/* DEFINE_PRIMARY_IINSPECTABLE with an explicit impl_from name, for files that
 * hold two objects exposing the same primary interface (two factories). */
#define DEFINE_PRIMARY_IINSPECTABLE_(pfx, iface_type, impl_type, impl_from, table, classname, destroy_fn)  \
    static inline impl_type *impl_from(iface_type *iface)                                                \
    {                                                                                                    \
        return CONTAINING_RECORD(iface, impl_type, iface_type##_iface);                                  \
    }                                                                                                    \
    static HRESULT STDMETHODCALLTYPE pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)     \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return uwpshim_qi(impl, table, ARRAY_SIZE(table), iid, out, #impl_type);                         \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_AddRef(iface_type *iface)                                       \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
        return InterlockedIncrement(&impl->ref);                                                         \
    }                                                                                                    \
    static ULONG STDMETHODCALLTYPE pfx##_Release(iface_type *iface)                                      \
    {                                                                                                    \
        impl_type *impl = impl_from(iface);                                                              \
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

/* ------------------------------------------------------------------------
 * Small helpers (storage_main.c)
 * ------------------------------------------------------------------------ */
static inline HRESULT hr_from_last_error(void)
{
    DWORD error = GetLastError();
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}
static inline void filetime_to_datetime(const FILETIME *ft, DateTime *dt)
{
    dt->UniversalTime = ((INT64)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
}
WCHAR *wide_dup(const WCHAR *str);                       /* malloc'd copy */
WCHAR *wide_concat(const WCHAR *a, const WCHAR *b);     /* malloc'd a+b */
WCHAR *path_join(const WCHAR *dir, const WCHAR *name);  /* malloc'd dir\name */
const WCHAR *path_basename(const WCHAR *path);          /* after the last (back)slash */
BOOL storage_name_valid(const WCHAR *name);             /* a single path component, no separators */
HRESULT storage_full_path(const WCHAR *path, WCHAR **out); /* GetFullPathNameW, trailing separators stripped */
DWORD storage_file_attributes(const WCHAR *path);       /* INVALID_FILE_ATTRIBUTES when missing */
HRESULT storage_create_directory_tree(const WCHAR *path);
HRESULT storage_delete_tree(const WCHAR *path);         /* file or folder (recursive) */
HRESULT storage_read_file(const WCHAR *path, BYTE **data, UINT32 *size); /* whole file, malloc'd (+1 NUL byte) */
HRESULT storage_write_file(const WCHAR *path, const void *data, UINT32 size, BOOL append);
HRESULT storage_item_path(IUnknown *item, WCHAR **path); /* IStorageItem::get_Path of any implementation */
HRESULT storage_content_type(const WCHAR *path, WCHAR **type); /* MIME type from HKCR\<ext> "Content Type", malloc'd */
HRESULT storage_unique_path(const WCHAR *dir, const WCHAR *name, WCHAR **path); /* first free "name", "name (2)", ... */

#ifndef RO_E_CLOSED
#define RO_E_CLOSED ((HRESULT)0x80000013L)
#endif

/* ------------------------------------------------------------------------
 * storage_async.c - completed IAsyncOperation<T> / IAsyncOperationWithProgress<T,P>
 * objects (+ IAsyncInfo).  The work is done synchronously by the caller; the
 * object is created already Completed (or in the Error state when FAILED(error))
 * and invokes the Completed handler as soon as put_Completed is called.
 * The functions return S_OK when the object was created; `error` is reported
 * through IAsyncInfo::ErrorCode / GetResults.
 * ------------------------------------------------------------------------ */
enum storage_async_kind
{
    STORAGE_ASYNC_UNKNOWN,   /* IUnknown *: interface / runtime class / collection results */
    STORAGE_ASYNC_HSTRING,
    STORAGE_ASYNC_UINT32,
    STORAGE_ASYNC_BOOLEAN,
    STORAGE_ASYNC_ENUM,      /* INT32 */
};
union storage_async_result
{
    IUnknown *unknown;
    HSTRING string;
    UINT32 u32;
    boolean b;
    INT32 e;
};
HRESULT storage_async_completed(REFIID iid, const WCHAR *class_name, BOOL with_progress, enum storage_async_kind kind,
                                HRESULT error, const union storage_async_result *result, void **out);
/* Convenience wrappers.  storage_async_unknown / storage_async_hstring take over
 * the caller's reference / string (released when the async object dies). */
HRESULT storage_async_unknown(REFIID iid, const WCHAR *class_name, HRESULT error, IUnknown *result, void **out);
HRESULT storage_async_hstring(REFIID iid, const WCHAR *class_name, HRESULT error, HSTRING result, void **out);
HRESULT storage_async_uint32(REFIID iid, const WCHAR *class_name, BOOL with_progress, HRESULT error, UINT32 result, void **out);
HRESULT storage_async_boolean(REFIID iid, const WCHAR *class_name, HRESULT error, boolean result, void **out);
HRESULT storage_async_action(HRESULT error, IAsyncAction **out); /* completed IAsyncAction via async.c */

/* ------------------------------------------------------------------------
 * storage_buffer.c - Windows.Storage.Streams.Buffer
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_buffer_factory;
HRESULT buffer_create(UINT32 capacity, IBuffer **out);
/* Bytes of any IBuffer that implements IBufferByteAccess (data stays valid while
 * the buffer lives). */
HRESULT buffer_bytes(IBuffer *buffer, BYTE **data, UINT32 *length, UINT32 *capacity);

/* ------------------------------------------------------------------------
 * storage_stream.c - file-backed / in-memory IRandomAccessStream
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_memstream_factory;
HRESULT stream_open_file(const WCHAR *path, FileAccessMode mode, IRandomAccessStream **out); /* existing file */
HRESULT stream_create_memory(IRandomAccessStream **out);

/* ------------------------------------------------------------------------
 * storage_datarw.c - DataReader / DataWriter
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_datareader_factory;
extern IActivationFactory *storage_datawriter_factory;

/* ------------------------------------------------------------------------
 * storage_collections.c - IVectorView<T*> (+IIterable/IIterator) over
 * AddRef'd items and IVector<HSTRING> (+view/iterable/iterator).
 * ------------------------------------------------------------------------ */
enum item_vector_kind
{
    ITEM_VECTOR_STORAGEFILE,   /* IVectorView<StorageFile> */
    ITEM_VECTOR_STORAGEFOLDER, /* IVectorView<StorageFolder> */
    ITEM_VECTOR_ISTORAGEITEM,  /* IVectorView<IStorageItem> */
};
HRESULT item_vector_create(enum item_vector_kind kind, IUnknown **items, UINT32 count, IVectorViewGeneric **out); /* AddRefs items */
HRESULT hstring_vector_create(HSTRING *items, UINT32 count, IVector_HSTRING **out); /* duplicates the strings */

/* ------------------------------------------------------------------------
 * storage_folder.c - StorageFolder / StorageFile / BasicProperties
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_folder_factory;
extern IActivationFactory *storage_file_factory;
HRESULT storage_folder_create(const WCHAR *path, IStorageFolder **out); /* must exist and be a directory */
HRESULT storage_file_create(const WCHAR *path, IStorageFile **out);     /* must exist and be a file */

/* ------------------------------------------------------------------------
 * storage_fileio.c - FileIO statics
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_fileio_factory;

/* ------------------------------------------------------------------------
 * storage_appdata.c - ApplicationData / ApplicationDataContainer
 * ------------------------------------------------------------------------ */
extern IActivationFactory *storage_appdata_factory;
const WCHAR *appdata_package_family(void);   /* "Name_publisherid" */
const WCHAR *appdata_exe_directory(void);     /* no trailing backslash */
/* Full path of a state folder (created on demand); locality is one of
 * ApplicationDataLocality_Local/Roaming/Temporary/LocalCache. */
HRESULT appdata_folder_path(ApplicationDataLocality locality, WCHAR **path);

/* ------------------------------------------------------------------------
 * storage_main.c - wiring
 * ------------------------------------------------------------------------ */
HRESULT uwpshim_storage_get_factory(const WCHAR *classname, IActivationFactory **out);
extern const WCHAR *uwpshim_storage_classes[];

#endif /* UWPSHIM_STORAGE_PRIVATE_H */
