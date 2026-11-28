/* uwpshim - Windows.Services.Store.StoreContext and the objects it hands out
 * (StoreAppLicense, StoreLicense, StoreProductQueryResult, StoreProduct,
 * StoreSku, StorePrice, StoreProductResult, StorePurchaseResult).
 *
 * The Store itself is not reachable, so the answers come from a product table,
 * store_products.txt next to uwpshim.dll (one product per line:
 * StoreId|InAppOfferToken|Kind|Owned|Price|Title, '#' comments).  The app
 * licence is active and not a trial; AddOnLicenses lists the owned durables;
 * product queries list what the table holds; purchases are refused
 * (StorePurchaseStatus_NetworkError).  Without the file: an active app licence
 * and no add-ons.  IIDs/ABI: toolchain/downloads/windows-rs/Services_Store_mod.rs. */

#include "system_private.h"

/* ---- interfaces (hand-declared, see winrs_vtbl.py) ------------------------- */
static const IID IID_IStoreContextStatics = { 0x9c06ee5f, 0x15c0, 0x4e72, { 0x93,0x30, 0xd6,0x19,0x1c,0xeb,0xd1,0x9c } };
static const IID IID_IStoreContext = { 0xac98b6be, 0xf4fd, 0x4912, { 0xba,0xbd, 0x50,0x35,0xe5,0xe8,0xbc,0xab } };
static const IID IID_IStoreAppLicense = { 0xf389f9de, 0x73c0, 0x45ce, { 0x9b,0xab, 0xb2,0xfe,0x3e,0x5e,0xaf,0xd3 } };
static const IID IID_IStoreLicense = { 0x26dc9579, 0x4c4f, 0x4f30, { 0xbc,0x89, 0x64,0x9f,0x60,0xe3,0x60,0x55 } };
static const IID IID_IStoreProductQueryResult = { 0xd805e6c5, 0xd456, 0x4ff6, { 0x80,0x49, 0x90,0x76,0xd5,0x16,0x5f,0x73 } };
static const IID IID_IStoreProduct = { 0x320e2c52, 0xd760, 0x450a, { 0xa4,0x2b, 0x67,0xd1,0xe9,0x01,0xac,0x90 } };
static const IID IID_IStoreSku = { 0x397e6f55, 0x4440, 0x4f03, { 0x86,0x3c, 0x91,0xf3,0xfe,0xc8,0x3d,0x79 } };
static const IID IID_IStorePrice = { 0x55ba94c4, 0x15f1, 0x407c, { 0x8f,0x06, 0x00,0x63,0x80,0xf4,0xdf,0x0b } };
static const IID IID_IStoreProductResult = { 0xb7674f73, 0x3c87, 0x4ee1, { 0x82,0x01, 0xf4,0x28,0x35,0x9b,0xd3,0xaf } };
static const IID IID_IStorePurchaseResult = { 0xadd28552, 0xf96a, 0x463d, { 0xa7,0xbb, 0xc2,0x0b,0x4f,0xca,0x69,0x52 } };
/* collections / async instantiations (pinterface_iid.py) */
static const IID IID_IMapView_HSTRING_StoreLicense = { 0x7d0d74f5, 0x4020, 0x54aa, { 0x9f,0x3d, 0x0f,0x17,0x12,0x7a,0xcd,0xdf } };
static const IID IID_IIterable_KVP_HSTRING_StoreLicense = { 0xca8ba445, 0x6f4d, 0x5da9, { 0x95,0xee, 0x42,0xcf,0x11,0x8d,0xef,0x63 } };
static const IID IID_IIterator_KVP_HSTRING_StoreLicense = { 0xa1509348, 0x6522, 0x5062, { 0xae,0x86, 0xcf,0x59,0x54,0x75,0x92,0x6d } };
static const IID IID_IKeyValuePair_HSTRING_StoreLicense = { 0x33eefc64, 0xef0c, 0x5c8d, { 0xb6,0x20, 0x47,0x6e,0xdf,0x7d,0xf7,0x99 } };
static const IID IID_IMapView_HSTRING_StoreProduct = { 0xdbaac6e5, 0x61a4, 0x5c88, { 0xb5,0xd8, 0x3a,0x3e,0x16,0x1c,0x3e,0x4a } };
static const IID IID_IIterable_KVP_HSTRING_StoreProduct = { 0x78a33722, 0xabfb, 0x57c0, { 0x85,0x3f, 0x56,0x16,0xa3,0xab,0x8d,0x57 } };
static const IID IID_IIterator_KVP_HSTRING_StoreProduct = { 0x0edb142c, 0x9d04, 0x532b, { 0x81,0xe9, 0x4c,0x84,0xab,0x09,0xb3,0x4b } };
static const IID IID_IKeyValuePair_HSTRING_StoreProduct = { 0x0e89a311, 0x437a, 0x5957, { 0x95,0x93, 0x8e,0xd6,0x45,0x11,0x54,0x5b } };
static const IID IID_IVectorView_StoreSku = { 0x407c4593, 0x063d, 0x5c9b, { 0xb8,0xe0, 0x94,0x9f,0xe1,0x38,0x79,0x63 } };
static const IID IID_IIterable_StoreSku = { 0x522d34ef, 0x4b5a, 0x5b44, { 0xa0,0x46, 0x7a,0x16,0x05,0x1d,0x01,0x1e } };
static const IID IID_IIterator_StoreSku = { 0x365cde92, 0x7fe3, 0x59d5, { 0xb8,0xf8, 0x8f,0x05,0xac,0xf5,0x09,0x47 } };
static const IID IID_IVectorView_StoreImage = { 0x7e1ceace, 0x82bd, 0x5db3, { 0x8f,0x35, 0x9b,0xf0,0xc8,0x8e,0xf8,0x39 } };
static const IID IID_IIterable_StoreImage = { 0xb2da6de8, 0xad55, 0x56ce, { 0x87,0x54, 0x2c,0x96,0xf4,0xfe,0x1c,0x2e } };
static const IID IID_IIterator_StoreImage = { 0xfbe076f6, 0xc3d2, 0x5df7, { 0x83,0x9f, 0x01,0x2a,0xc0,0xf9,0x51,0xc5 } };
static const IID IID_IAsyncOperation_StoreAppLicense = { 0x191d62d5, 0xd835, 0x5771, { 0xa6,0x01, 0x04,0x51,0x45,0x1e,0xae,0x0b } };
static const IID IID_IAsyncOperation_StoreProductQueryResult = { 0x6d35f8b1, 0xd84c, 0x5d40, { 0x9c,0xd9, 0xbc,0xfb,0xea,0x37,0x79,0xd9 } };
static const IID IID_IAsyncOperation_StoreProductResult = { 0x345c5193, 0x3b9a, 0x597a, { 0x84,0x46, 0x66,0x96,0x08,0x1c,0xcb,0xde } };
/* IVectorView/IIterable/IIterator<StorePackageUpdate>, IAsyncOperation<IVectorView<StorePackageUpdate>> */
static const IID IID_IVectorView_StorePackageUpdate = { 0x971c3ea6, 0x4388, 0x5a38, { 0xae,0x13, 0x49,0x29,0xb6,0xd6,0xd7,0x80 } };
static const IID IID_IIterable_StorePackageUpdate = { 0x6b076c51, 0x849e, 0x5ec5, { 0xae,0xd5, 0x9b,0x05,0x85,0x59,0x19,0x02 } };
static const IID IID_IIterator_StorePackageUpdate = { 0xb75dd77b, 0x87ca, 0x5956, { 0x89,0x02, 0x84,0xe9,0xff,0xc9,0x7d,0x83 } };
static const IID IID_IAsyncOperation_IVectorView_StorePackageUpdate = { 0xfda35b59, 0x6a77, 0x511f, { 0xac,0x72, 0x7b,0xc6,0x29,0x8e,0x5e,0x37 } };
static const IID IID_IAsyncOperation_StorePurchaseResult = { 0x80703eab, 0x2bfc, 0x5b8f, { 0x86,0x8b, 0xf2,0x2b,0x67,0xbc,0xff,0x3b } };

typedef enum StorePurchaseStatus { StorePurchaseStatus_Succeeded = 0, StorePurchaseStatus_AlreadyPurchased = 1, StorePurchaseStatus_NotPurchased = 2, StorePurchaseStatus_NetworkError = 3, StorePurchaseStatus_ServerError = 4 } StorePurchaseStatus;

#define IINSPECTABLE_METHODS(T) \
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(T *This, REFIID riid, void **ppvObject); \
    ULONG (STDMETHODCALLTYPE *AddRef)(T *This); \
    ULONG (STDMETHODCALLTYPE *Release)(T *This); \
    HRESULT (STDMETHODCALLTYPE *GetIids)(T *This, ULONG *iidCount, IID **iids); \
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(T *This, HSTRING *className); \
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(T *This, TrustLevel *trustLevel);

typedef struct IStorePrice IStorePrice;
typedef struct IStorePriceVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStorePrice)
    HRESULT (STDMETHODCALLTYPE *get_FormattedBasePrice)(IStorePrice *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_FormattedPrice)(IStorePrice *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IsOnSale)(IStorePrice *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_SaleEndDate)(IStorePrice *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_CurrencyCode)(IStorePrice *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_FormattedRecurrencePrice)(IStorePrice *This, HSTRING *value);
    END_INTERFACE } IStorePriceVtbl;
struct IStorePrice { CONST_VTBL IStorePriceVtbl *lpVtbl; };

typedef struct IStoreLicense IStoreLicense;
typedef struct IStoreLicenseVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreLicense)
    HRESULT (STDMETHODCALLTYPE *get_SkuStoreId)(IStoreLicense *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IsActive)(IStoreLicense *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_ExpirationDate)(IStoreLicense *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedJsonData)(IStoreLicense *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_InAppOfferToken)(IStoreLicense *This, HSTRING *value);
    END_INTERFACE } IStoreLicenseVtbl;
struct IStoreLicense { CONST_VTBL IStoreLicenseVtbl *lpVtbl; };

typedef struct IStoreAppLicense IStoreAppLicense;
typedef struct IStoreAppLicenseVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreAppLicense)
    HRESULT (STDMETHODCALLTYPE *get_SkuStoreId)(IStoreAppLicense *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IsActive)(IStoreAppLicense *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_IsTrial)(IStoreAppLicense *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_ExpirationDate)(IStoreAppLicense *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedJsonData)(IStoreAppLicense *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_AddOnLicenses)(IStoreAppLicense *This, ISysMapView **value);
    HRESULT (STDMETHODCALLTYPE *get_TrialTimeRemaining)(IStoreAppLicense *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *get_IsTrialOwnedByThisUser)(IStoreAppLicense *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_TrialUniqueId)(IStoreAppLicense *This, HSTRING *value);
    END_INTERFACE } IStoreAppLicenseVtbl;
struct IStoreAppLicense { CONST_VTBL IStoreAppLicenseVtbl *lpVtbl; };

typedef struct IStoreSku IStoreSku;
typedef struct IStoreSkuVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreSku)
    HRESULT (STDMETHODCALLTYPE *get_StoreId)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Language)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Title)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Description)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IsTrial)(IStoreSku *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_CustomDeveloperData)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Images)(IStoreSku *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_Videos)(IStoreSku *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_Availabilities)(IStoreSku *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_Price)(IStoreSku *This, IStorePrice **value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedJsonData)(IStoreSku *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IsInUserCollection)(IStoreSku *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_BundledSkus)(IStoreSku *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_CollectionData)(IStoreSku *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *GetIsInstalledAsync)(IStoreSku *This, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseAsync)(IStoreSku *This, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseWithPurchasePropertiesAsync)(IStoreSku *This, IInspectable *props, void **result);
    HRESULT (STDMETHODCALLTYPE *get_IsSubscription)(IStoreSku *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_SubscriptionInfo)(IStoreSku *This, IInspectable **value);
    END_INTERFACE } IStoreSkuVtbl;
struct IStoreSku { CONST_VTBL IStoreSkuVtbl *lpVtbl; };

typedef struct IStoreProduct IStoreProduct;
typedef struct IStoreProductVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreProduct)
    HRESULT (STDMETHODCALLTYPE *get_StoreId)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Language)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Title)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Description)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_ProductKind)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_HasDigitalDownload)(IStoreProduct *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_Keywords)(IStoreProduct *This, IVector_HSTRING **value);
    HRESULT (STDMETHODCALLTYPE *get_Images)(IStoreProduct *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_Videos)(IStoreProduct *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_Skus)(IStoreProduct *This, ISysVector **value);
    HRESULT (STDMETHODCALLTYPE *get_IsInUserCollection)(IStoreProduct *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_Price)(IStoreProduct *This, IStorePrice **value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedJsonData)(IStoreProduct *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_LinkUri)(IStoreProduct *This, IUriRuntimeClass **value);
    HRESULT (STDMETHODCALLTYPE *GetIsAnySkuInstalledAsync)(IStoreProduct *This, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseAsync)(IStoreProduct *This, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseWithPurchasePropertiesAsync)(IStoreProduct *This, IInspectable *props, void **result);
    HRESULT (STDMETHODCALLTYPE *get_InAppOfferToken)(IStoreProduct *This, HSTRING *value);
    END_INTERFACE } IStoreProductVtbl;
struct IStoreProduct { CONST_VTBL IStoreProductVtbl *lpVtbl; };

typedef struct IStoreProductQueryResult IStoreProductQueryResult;
typedef struct IStoreProductQueryResultVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreProductQueryResult)
    HRESULT (STDMETHODCALLTYPE *get_Products)(IStoreProductQueryResult *This, ISysMapView **value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedError)(IStoreProductQueryResult *This, HRESULT *value);
    END_INTERFACE } IStoreProductQueryResultVtbl;
struct IStoreProductQueryResult { CONST_VTBL IStoreProductQueryResultVtbl *lpVtbl; };

typedef struct IStoreProductResult IStoreProductResult;
typedef struct IStoreProductResultVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreProductResult)
    HRESULT (STDMETHODCALLTYPE *get_Product)(IStoreProductResult *This, IStoreProduct **value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedError)(IStoreProductResult *This, HRESULT *value);
    END_INTERFACE } IStoreProductResultVtbl;
struct IStoreProductResult { CONST_VTBL IStoreProductResultVtbl *lpVtbl; };

typedef struct IStorePurchaseResult IStorePurchaseResult;
typedef struct IStorePurchaseResultVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStorePurchaseResult)
    HRESULT (STDMETHODCALLTYPE *get_Status)(IStorePurchaseResult *This, StorePurchaseStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedError)(IStorePurchaseResult *This, HRESULT *value);
    END_INTERFACE } IStorePurchaseResultVtbl;
struct IStorePurchaseResult { CONST_VTBL IStorePurchaseResultVtbl *lpVtbl; };

typedef struct IStoreContext IStoreContext;
typedef struct IStoreContextVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreContext)
    HRESULT (STDMETHODCALLTYPE *get_User)(IStoreContext *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *add_OfflineLicensesChanged)(IStoreContext *This, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (STDMETHODCALLTYPE *remove_OfflineLicensesChanged)(IStoreContext *This, EventRegistrationToken token);
    HRESULT (STDMETHODCALLTYPE *GetCustomerPurchaseIdAsync)(IStoreContext *This, HSTRING ticket, HSTRING publisher_user_id, void **result);
    HRESULT (STDMETHODCALLTYPE *GetCustomerCollectionsIdAsync)(IStoreContext *This, HSTRING ticket, HSTRING publisher_user_id, void **result);
    HRESULT (STDMETHODCALLTYPE *GetAppLicenseAsync)(IStoreContext *This, void **result);
    HRESULT (STDMETHODCALLTYPE *GetStoreProductForCurrentAppAsync)(IStoreContext *This, void **result);
    HRESULT (STDMETHODCALLTYPE *GetStoreProductsAsync)(IStoreContext *This, IIterable_HSTRING *kinds, IIterable_HSTRING *store_ids, void **result);
    HRESULT (STDMETHODCALLTYPE *GetAssociatedStoreProductsAsync)(IStoreContext *This, IIterable_HSTRING *kinds, void **result);
    HRESULT (STDMETHODCALLTYPE *GetAssociatedStoreProductsWithPagingAsync)(IStoreContext *This, IIterable_HSTRING *kinds, UINT32 per_page, void **result);
    HRESULT (STDMETHODCALLTYPE *GetUserCollectionAsync)(IStoreContext *This, IIterable_HSTRING *kinds, void **result);
    HRESULT (STDMETHODCALLTYPE *GetUserCollectionWithPagingAsync)(IStoreContext *This, IIterable_HSTRING *kinds, UINT32 per_page, void **result);
    HRESULT (STDMETHODCALLTYPE *ReportConsumableFulfillmentAsync)(IStoreContext *This, HSTRING store_id, UINT32 quantity, GUID tracking_id, void **result);
    HRESULT (STDMETHODCALLTYPE *GetConsumableBalanceRemainingAsync)(IStoreContext *This, HSTRING store_id, void **result);
    HRESULT (STDMETHODCALLTYPE *AcquireStoreLicenseForOptionalPackageAsync)(IStoreContext *This, IInspectable *package, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseAsync)(IStoreContext *This, HSTRING store_id, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestPurchaseWithPurchasePropertiesAsync)(IStoreContext *This, HSTRING store_id, IInspectable *props, void **result);
    HRESULT (STDMETHODCALLTYPE *GetAppAndOptionalStorePackageUpdatesAsync)(IStoreContext *This, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestDownloadStorePackageUpdatesAsync)(IStoreContext *This, IInspectable *updates, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestDownloadAndInstallStorePackageUpdatesAsync)(IStoreContext *This, IInspectable *updates, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestDownloadAndInstallStorePackagesAsync)(IStoreContext *This, IIterable_HSTRING *store_ids, void **result);
    END_INTERFACE } IStoreContextVtbl;
struct IStoreContext { CONST_VTBL IStoreContextVtbl *lpVtbl; };

typedef struct IStoreContextStatics IStoreContextStatics;
typedef struct IStoreContextStaticsVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreContextStatics)
    HRESULT (STDMETHODCALLTYPE *GetDefault)(IStoreContextStatics *This, IStoreContext **result);
    HRESULT (STDMETHODCALLTYPE *GetForUser)(IStoreContextStatics *This, IInspectable *user, IStoreContext **result);
    END_INTERFACE } IStoreContextStaticsVtbl;
struct IStoreContextStatics { CONST_VTBL IStoreContextStaticsVtbl *lpVtbl; };

/* ------------------------------------------------------------------------
 * Product table: store_products.txt next to uwpshim.dll
 * ------------------------------------------------------------------------ */
struct store_product
{
    WCHAR store_id[32];
    WCHAR offer_token[64];
    WCHAR kind[24];        /* Durable, Consumable, UnmanagedConsumable */
    WCHAR price[32];       /* formatted, "" = free */
    WCHAR title[128];
    BOOL owned;
};
static struct store_product *store_products;
static UINT32 store_product_count;
static BOOL store_loaded;
static const WCHAR store_app_sku[] = L"9NBLGGH4R315/0010";   /* Halo Wars 2 */

static void store_field(WCHAR **cursor, WCHAR *out, size_t out_len)
{
    WCHAR *p = *cursor, *end;
    size_t n;
    end = wcschr(p, '|');
    if (!end) end = p + wcslen(p);
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    n = end - p;
    while (n && (p[n - 1] == ' ' || p[n - 1] == '\t' || p[n - 1] == '\r')) n--;
    if (n >= out_len) n = out_len - 1;
    memcpy(out, p, n * sizeof(WCHAR));
    out[n] = 0;
    *cursor = *end ? end + 1 : end;
}

static void store_load(void)
{
    WCHAR path[MAX_PATH], *text, *line, *next, *slash;
    HANDLE file;
    DWORD size, read;
    char *raw;
    int chars;

    if (store_loaded) return;
    store_loaded = TRUE;
    if (!GetModuleFileNameW(uwpshim_instance, path, ARRAY_SIZE(path))) return;
    if ((slash = wcsrchr(path, '\\'))) slash[1] = 0;
    wcscat(path, L"store_products.txt");
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        TRACE("no %ls: app licence only, no add-ons\n", path);
        return;
    }
    size = GetFileSize(file, NULL);
    if (size == INVALID_FILE_SIZE || size > 1024 * 1024 || !(raw = calloc(size + 1, 1))) { CloseHandle(file); return; }
    if (!ReadFile(file, raw, size, &read, NULL)) { free(raw); CloseHandle(file); return; }
    CloseHandle(file);
    chars = MultiByteToWideChar(CP_UTF8, 0, raw, (int)read, NULL, 0);
    if (chars <= 0 || !(text = calloc(chars + 1, sizeof(WCHAR)))) { free(raw); return; }
    MultiByteToWideChar(CP_UTF8, 0, raw, (int)read, text, chars);
    free(raw);
    for (line = text; line && *line; line = next)
    {
        struct store_product p, *grown;
        WCHAR owned[8], *cursor = line;
        next = wcschr(line, '\n');
        if (next) *next++ = 0;
        while (*cursor == ' ' || *cursor == '\t') cursor++;
        if (!*cursor || *cursor == '#' || *cursor == '\r') continue;
        memset(&p, 0, sizeof(p));
        store_field(&cursor, p.store_id, ARRAY_SIZE(p.store_id));
        store_field(&cursor, p.offer_token, ARRAY_SIZE(p.offer_token));
        store_field(&cursor, p.kind, ARRAY_SIZE(p.kind));
        store_field(&cursor, owned, ARRAY_SIZE(owned));
        store_field(&cursor, p.price, ARRAY_SIZE(p.price));
        store_field(&cursor, p.title, ARRAY_SIZE(p.title));
        if (!p.store_id[0]) continue;
        if (!p.kind[0]) wcscpy(p.kind, L"Durable");
        p.owned = owned[0] == '1' || owned[0] == 'y' || owned[0] == 'Y' || owned[0] == 't' || owned[0] == 'T';
        if (!(grown = realloc(store_products, (store_product_count + 1) * sizeof(*store_products)))) break;
        store_products = grown;
        store_products[store_product_count++] = p;
    }
    free(text);
    TRACE("%ls: %u products\n", path, store_product_count);
}

static const struct store_product *store_find(const WCHAR *store_id)
{
    UINT32 i;
    store_load();
    for (i = 0; i < store_product_count; i++)
        if (!_wcsicmp(store_products[i].store_id, store_id)) return &store_products[i];
    return NULL;
}

/* ------------------------------------------------------------------------
 * StorePrice
 * ------------------------------------------------------------------------ */
struct sys_storeprice { IStorePrice IStorePrice_iface; LONG ref; WCHAR formatted[32]; };
static const struct iface_entry sys_storeprice_ifaces[] = { IFACE_ENTRY(struct sys_storeprice, IStorePrice) };
static void sys_storeprice_destroy(struct sys_storeprice *p) { free(p); }
DEFINE_PRIMARY_IINSPECTABLE(sys_storeprice, IStorePrice, struct sys_storeprice, sys_storeprice_ifaces, L"Windows.Services.Store.StorePrice", sys_storeprice_destroy)
static HRESULT STDMETHODCALLTYPE sys_storeprice_get_FormattedPrice(IStorePrice *iface, HSTRING *value)
{
    struct sys_storeprice *p = impl_from_IStorePrice(iface);
    if (!value) return E_POINTER;
    return hstring_from_wide(p->formatted[0] ? p->formatted : L"Free", value);
}
static HRESULT STDMETHODCALLTYPE sys_storeprice_get_IsOnSale(IStorePrice *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storeprice_get_SaleEndDate(IStorePrice *iface, DateTime *value) { if (!value) return E_POINTER; value->UniversalTime = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storeprice_get_CurrencyCode(IStorePrice *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"USD", value); }
static HRESULT STDMETHODCALLTYPE sys_storeprice_get_FormattedRecurrencePrice(IStorePrice *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static const IStorePriceVtbl sys_storeprice_vtbl =
{
    sys_storeprice_QueryInterface, sys_storeprice_AddRef, sys_storeprice_Release, sys_storeprice_GetIids, sys_storeprice_GetRuntimeClassName, sys_storeprice_GetTrustLevel,
    sys_storeprice_get_FormattedPrice, sys_storeprice_get_FormattedPrice, sys_storeprice_get_IsOnSale, sys_storeprice_get_SaleEndDate,
    sys_storeprice_get_CurrencyCode, sys_storeprice_get_FormattedRecurrencePrice,
};
static HRESULT sys_storeprice_create(const WCHAR *formatted, IStorePrice **out)
{
    struct sys_storeprice *p;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY;
    p->IStorePrice_iface.lpVtbl = &sys_storeprice_vtbl;
    p->ref = 1;
    if (formatted) wcsncpy(p->formatted, formatted, ARRAY_SIZE(p->formatted) - 1);
    *out = &p->IStorePrice_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * StoreLicense (one per owned add-on)
 * ------------------------------------------------------------------------ */
struct sys_storelicense { IStoreLicense IStoreLicense_iface; LONG ref; const struct store_product *product; };
static const struct iface_entry sys_storelicense_ifaces[] = { IFACE_ENTRY(struct sys_storelicense, IStoreLicense) };
static void sys_storelicense_destroy(struct sys_storelicense *l) { free(l); }
DEFINE_PRIMARY_IINSPECTABLE(sys_storelicense, IStoreLicense, struct sys_storelicense, sys_storelicense_ifaces, L"Windows.Services.Store.StoreLicense", sys_storelicense_destroy)
static HRESULT STDMETHODCALLTYPE sys_storelicense_get_SkuStoreId(IStoreLicense *iface, HSTRING *value)
{
    WCHAR buf[48];
    if (!value) return E_POINTER;
    swprintf(buf, ARRAY_SIZE(buf), L"%ls/0010", impl_from_IStoreLicense(iface)->product->store_id);
    return hstring_from_wide(buf, value);
}
static HRESULT STDMETHODCALLTYPE sys_storelicense_get_IsActive(IStoreLicense *iface, boolean *value) { if (!value) return E_POINTER; *value = TRUE; TRACE("%ls -> active\n", impl_from_IStoreLicense(iface)->product->store_id); return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storelicense_get_ExpirationDate(IStoreLicense *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    value->UniversalTime = 0x7fffffffffffffffLL;   /* never */
    return S_OK;
}
/* The game parses this JSON and matches "productId" against its own product list (it ignores the
 * map keys and SkuStoreId), so this is what makes an add-on count as owned. Shape as the Store
 * collections service returns it. */
static HRESULT STDMETHODCALLTYPE sys_storelicense_get_ExtendedJsonData(IStoreLicense *iface, HSTRING *value)
{
    const struct store_product *p = impl_from_IStoreLicense(iface)->product;
    WCHAR json[512];
    if (!value) return E_POINTER;
    swprintf(json, ARRAY_SIZE(json),
             L"{\"productId\":\"%ls\",\"skuId\":\"0010\",\"productKind\":\"%ls\",\"isActive\":true,\"status\":\"Active\","
             L"\"inAppOfferToken\":\"%ls\",\"acquiredDate\":\"2020-12-02T00:00:00.0000000Z\",\"startDate\":\"2020-12-02T00:00:00.0000000Z\","
             L"\"endDate\":\"9999-12-31T23:59:59.9999999Z\",\"expirationDate\":\"9999-12-31T23:59:59.9999999Z\",\"quantity\":1,"
             L"\"satisfiedByProductIds\":[\"%ls\"],\"tags\":[],\"productFamily\":\"Games\"}",
             p->store_id, p->kind, p->offer_token, p->store_id);
    TRACE("%ls -> %ls\n", p->store_id, json);
    return hstring_from_wide(json, value);
}
static HRESULT STDMETHODCALLTYPE sys_storelicense_get_InAppOfferToken(IStoreLicense *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    TRACE("%ls -> %ls\n", impl_from_IStoreLicense(iface)->product->store_id, impl_from_IStoreLicense(iface)->product->offer_token);
    return hstring_from_wide(impl_from_IStoreLicense(iface)->product->offer_token, value);
}
static const IStoreLicenseVtbl sys_storelicense_vtbl =
{
    sys_storelicense_QueryInterface, sys_storelicense_AddRef, sys_storelicense_Release, sys_storelicense_GetIids, sys_storelicense_GetRuntimeClassName, sys_storelicense_GetTrustLevel,
    sys_storelicense_get_SkuStoreId, sys_storelicense_get_IsActive, sys_storelicense_get_ExpirationDate, sys_storelicense_get_ExtendedJsonData, sys_storelicense_get_InAppOfferToken,
};

/* ------------------------------------------------------------------------
 * StoreAppLicense (static singleton)
 * ------------------------------------------------------------------------ */
struct sys_applicense { IStoreAppLicense IStoreAppLicense_iface; LONG ref; };
static const struct iface_entry sys_applicense_ifaces[] = { IFACE_ENTRY(struct sys_applicense, IStoreAppLicense) };
DEFINE_PRIMARY_IINSPECTABLE(sys_applicense, IStoreAppLicense, struct sys_applicense, sys_applicense_ifaces, L"Windows.Services.Store.StoreAppLicense", STATIC_OBJECT_DESTROY)
static HRESULT STDMETHODCALLTYPE sys_applicense_get_SkuStoreId(IStoreAppLicense *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(store_app_sku, value); }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_IsActive(IStoreAppLicense *iface, boolean *value) { if (!value) return E_POINTER; *value = TRUE; TRACE("-> active\n"); return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_IsTrial(IStoreAppLicense *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_ExpirationDate(IStoreAppLicense *iface, DateTime *value) { if (!value) return E_POINTER; value->UniversalTime = 0x7fffffffffffffffLL; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_ExtendedJsonData(IStoreAppLicense *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"{\"productId\":\"9NBLGGH4R315\",\"skuId\":\"0010\",\"productKind\":\"Game\",\"isActive\":true,\"isTrial\":false,"
                             L"\"status\":\"Active\",\"expirationDate\":\"9999-12-31T23:59:59.9999999Z\",\"satisfiedByProductIds\":[\"9NBLGGH4R315\"],\"tags\":[]}", value);
}
static const struct sys_mapview_type sys_mapview_type_storelicense =
{
    &IID_IMapView_HSTRING_StoreLicense, &IID_IIterable_KVP_HSTRING_StoreLicense, &IID_IIterator_KVP_HSTRING_StoreLicense, &IID_IKeyValuePair_HSTRING_StoreLicense,
    L"Windows.Foundation.Collections.IMapView`2<String, Windows.Services.Store.StoreLicense>",
};
static HRESULT STDMETHODCALLTYPE sys_applicense_get_AddOnLicenses(IStoreAppLicense *iface, ISysMapView **value)
{
    HSTRING *keys = NULL;
    IUnknown **values = NULL;
    UINT32 i, n = 0;
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = NULL;
    store_load();
    if (store_product_count && (!(keys = calloc(store_product_count, sizeof(*keys))) || !(values = calloc(store_product_count, sizeof(*values)))))
    {
        free(keys); free(values);
        return E_OUTOFMEMORY;
    }
    for (i = 0; i < store_product_count && SUCCEEDED(hr); i++)
    {
        struct sys_storelicense *l;
        WCHAR key[48];
        if (!store_products[i].owned || _wcsicmp(store_products[i].kind, L"Durable")) continue;
        if (!(l = calloc(1, sizeof(*l)))) { hr = E_OUTOFMEMORY; break; }
        l->IStoreLicense_iface.lpVtbl = &sys_storelicense_vtbl;
        l->ref = 1;
        l->product = &store_products[i];
        swprintf(key, ARRAY_SIZE(key), L"%ls/0010", store_products[i].store_id);
        hr = WindowsCreateString(key, (UINT32)wcslen(key), &keys[n]);
        values[n++] = (IUnknown *)&l->IStoreLicense_iface;
        TRACE("add-on licence %ls (%ls) %ls\n", store_products[i].store_id, store_products[i].offer_token, store_products[i].title);
    }
    if (SUCCEEDED(hr)) hr = sys_mapview_create(&sys_mapview_type_storelicense, keys, values, n, value);
    /* the key is "<StoreId>/0010" like on Windows; also answer lookups by the bare StoreId and by the offer token */
    for (i = 0; SUCCEEDED(hr) && i < n; i++)
    {
        const struct store_product *p = impl_from_IStoreLicense((IStoreLicense *)values[i])->product;
        sys_mapview_set_aliases(*value, i, p->store_id, p->offer_token[0] ? p->offer_token : NULL);
    }
    for (i = 0; i < n; i++) { WindowsDeleteString(keys[i]); IUnknown_Release(values[i]); }
    free(keys); free(values);
    TRACE("-> %u add-on licence(s), hr %#lx\n", n, (unsigned long)hr);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_applicense_get_TrialTimeRemaining(IStoreAppLicense *iface, TimeSpan *value) { if (!value) return E_POINTER; value->Duration = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_IsTrialOwnedByThisUser(IStoreAppLicense *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_applicense_get_TrialUniqueId(IStoreAppLicense *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static const IStoreAppLicenseVtbl sys_applicense_vtbl =
{
    sys_applicense_QueryInterface, sys_applicense_AddRef, sys_applicense_Release, sys_applicense_GetIids, sys_applicense_GetRuntimeClassName, sys_applicense_GetTrustLevel,
    sys_applicense_get_SkuStoreId, sys_applicense_get_IsActive, sys_applicense_get_IsTrial, sys_applicense_get_ExpirationDate, sys_applicense_get_ExtendedJsonData,
    sys_applicense_get_AddOnLicenses, sys_applicense_get_TrialTimeRemaining, sys_applicense_get_IsTrialOwnedByThisUser, sys_applicense_get_TrialUniqueId,
};
static struct sys_applicense sys_applicense_object = { { &sys_applicense_vtbl }, 1 };

/* ------------------------------------------------------------------------
 * StorePurchaseResult (always a refusal) and the purchase async
 * ------------------------------------------------------------------------ */
struct sys_purchaseresult { IStorePurchaseResult IStorePurchaseResult_iface; LONG ref; StorePurchaseStatus status; };
static const struct iface_entry sys_purchaseresult_ifaces[] = { IFACE_ENTRY(struct sys_purchaseresult, IStorePurchaseResult) };
static void sys_purchaseresult_destroy(struct sys_purchaseresult *r) { free(r); }
DEFINE_PRIMARY_IINSPECTABLE(sys_purchaseresult, IStorePurchaseResult, struct sys_purchaseresult, sys_purchaseresult_ifaces, L"Windows.Services.Store.StorePurchaseResult", sys_purchaseresult_destroy)
static HRESULT STDMETHODCALLTYPE sys_purchaseresult_get_Status(IStorePurchaseResult *iface, StorePurchaseStatus *value) { if (!value) return E_POINTER; *value = impl_from_IStorePurchaseResult(iface)->status; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_purchaseresult_get_ExtendedError(IStorePurchaseResult *iface, HRESULT *value) { if (!value) return E_POINTER; *value = impl_from_IStorePurchaseResult(iface)->status == StorePurchaseStatus_AlreadyPurchased ? S_OK : E_FAIL; return S_OK; }
static const IStorePurchaseResultVtbl sys_purchaseresult_vtbl =
{
    sys_purchaseresult_QueryInterface, sys_purchaseresult_AddRef, sys_purchaseresult_Release, sys_purchaseresult_GetIids, sys_purchaseresult_GetRuntimeClassName, sys_purchaseresult_GetTrustLevel,
    sys_purchaseresult_get_Status, sys_purchaseresult_get_ExtendedError,
};
static HRESULT sys_purchase_async(const WCHAR *store_id, void **out)
{
    struct sys_purchaseresult *r;
    const struct store_product *p = store_id ? store_find(store_id) : NULL;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(r = calloc(1, sizeof(*r)))) return E_OUTOFMEMORY;
    r->IStorePurchaseResult_iface.lpVtbl = &sys_purchaseresult_vtbl;
    r->ref = 1;
    r->status = (p && p->owned) ? StorePurchaseStatus_AlreadyPurchased : StorePurchaseStatus_NetworkError;
    TRACE("%ls -> status %d (no Store here)\n", store_id ? store_id : L"?", r->status);
    return sys_async_unknown(&IID_IAsyncOperation_StorePurchaseResult, L"Windows.Foundation.IAsyncOperation`1<Windows.Services.Store.StorePurchaseResult>",
                             S_OK, (IUnknown *)&r->IStorePurchaseResult_iface, out);
}

/* ------------------------------------------------------------------------
 * StoreSku / StoreProduct (one object per table row, created on demand)
 * ------------------------------------------------------------------------ */
static const struct sys_vector_type sys_vector_type_storesku = { NULL, &IID_IVectorView_StoreSku, &IID_IIterable_StoreSku, &IID_IIterator_StoreSku, L"Windows.Foundation.Collections.IVectorView`1<Windows.Services.Store.StoreSku>" };
static const struct sys_vector_type sys_vector_type_storeimage = { NULL, &IID_IVectorView_StoreImage, &IID_IIterable_StoreImage, &IID_IIterator_StoreImage, L"Windows.Foundation.Collections.IVectorView`1<Windows.Services.Store.StoreImage>" };

/* StoreCollectionData: how/when an owned SKU was acquired */
static const IID IID_IStoreCollectionData = { 0x8aa4c3b3, 0x5bb3, 0x441a, { 0x2a,0xb4, 0x4d,0xab,0x73,0xd5,0xce,0x67 } };
typedef struct IStoreCollectionData IStoreCollectionData;
typedef struct IStoreCollectionDataVtbl { BEGIN_INTERFACE IINSPECTABLE_METHODS(IStoreCollectionData)
    HRESULT (STDMETHODCALLTYPE *get_IsTrial)(IStoreCollectionData *This, boolean *value);
    HRESULT (STDMETHODCALLTYPE *get_CampaignId)(IStoreCollectionData *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_DeveloperOfferId)(IStoreCollectionData *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_AcquiredDate)(IStoreCollectionData *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_StartDate)(IStoreCollectionData *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_EndDate)(IStoreCollectionData *This, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *get_TrialTimeRemaining)(IStoreCollectionData *This, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *get_ExtendedJsonData)(IStoreCollectionData *This, HSTRING *value);
    END_INTERFACE } IStoreCollectionDataVtbl;
struct IStoreCollectionData { CONST_VTBL IStoreCollectionDataVtbl *lpVtbl; };
struct sys_colldata { IStoreCollectionData IStoreCollectionData_iface; LONG ref; };
static const struct iface_entry sys_colldata_ifaces[] = { IFACE_ENTRY(struct sys_colldata, IStoreCollectionData) };
static void sys_colldata_destroy(struct sys_colldata *c) { free(c); }
DEFINE_PRIMARY_IINSPECTABLE(sys_colldata, IStoreCollectionData, struct sys_colldata, sys_colldata_ifaces, L"Windows.Services.Store.StoreCollectionData", sys_colldata_destroy)
static HRESULT STDMETHODCALLTYPE sys_colldata_get_IsTrial(IStoreCollectionData *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_colldata_get_CampaignId(IStoreCollectionData *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static HRESULT STDMETHODCALLTYPE sys_colldata_get_AcquiredDate(IStoreCollectionData *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    value->UniversalTime = 132515136000000000LL;   /* 2020-12-02 */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_colldata_get_EndDate(IStoreCollectionData *iface, DateTime *value) { if (!value) return E_POINTER; value->UniversalTime = 0x7fffffffffffffffLL; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_colldata_get_TrialTimeRemaining(IStoreCollectionData *iface, TimeSpan *value) { if (!value) return E_POINTER; value->Duration = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_colldata_get_ExtendedJsonData(IStoreCollectionData *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"{}", value); }
static const IStoreCollectionDataVtbl sys_colldata_vtbl =
{
    sys_colldata_QueryInterface, sys_colldata_AddRef, sys_colldata_Release, sys_colldata_GetIids, sys_colldata_GetRuntimeClassName, sys_colldata_GetTrustLevel,
    sys_colldata_get_IsTrial, sys_colldata_get_CampaignId, sys_colldata_get_CampaignId, sys_colldata_get_AcquiredDate, sys_colldata_get_AcquiredDate,
    sys_colldata_get_EndDate, sys_colldata_get_TrialTimeRemaining, sys_colldata_get_ExtendedJsonData,
};

struct sys_storesku { IStoreSku IStoreSku_iface; LONG ref; const struct store_product *product; };
static const struct iface_entry sys_storesku_ifaces[] = { IFACE_ENTRY(struct sys_storesku, IStoreSku) };
static void sys_storesku_destroy(struct sys_storesku *s) { free(s); }
DEFINE_PRIMARY_IINSPECTABLE(sys_storesku, IStoreSku, struct sys_storesku, sys_storesku_ifaces, L"Windows.Services.Store.StoreSku", sys_storesku_destroy)
static HRESULT STDMETHODCALLTYPE sys_storesku_get_StoreId(IStoreSku *iface, HSTRING *value)
{
    WCHAR buf[48];
    if (!value) return E_POINTER;
    swprintf(buf, ARRAY_SIZE(buf), L"%ls/0010", impl_from_IStoreSku(iface)->product->store_id);
    return hstring_from_wide(buf, value);
}
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Language(IStoreSku *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"en-us", value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Title(IStoreSku *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(impl_from_IStoreSku(iface)->product->title, value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Description(IStoreSku *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_IsTrial(IStoreSku *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_CustomDeveloperData(IStoreSku *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Images(IStoreSku *iface, ISysVector **value) { return sys_vector_create(&sys_vector_type_storeimage, NULL, 0, value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Availabilities(IStoreSku *iface, ISysVector **value)
{
    TRACE("sku %ls -> empty\n", impl_from_IStoreSku(iface)->product->store_id);
    return sys_vector_create(&sys_vector_type_storeimage, NULL, 0, value);
}
static HRESULT STDMETHODCALLTYPE sys_storesku_get_Price(IStoreSku *iface, IStorePrice **value) { return sys_storeprice_create(impl_from_IStoreSku(iface)->product->price, value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_ExtendedJsonData(IStoreSku *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"{}", value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_IsInUserCollection(IStoreSku *iface, boolean *value)
{
    const struct store_product *p = impl_from_IStoreSku(iface)->product;
    if (!value) return E_POINTER;
    *value = p->owned;
    TRACE("sku %ls -> %d\n", p->store_id, *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_storesku_get_BundledSkus(IStoreSku *iface, ISysVector **value) { return sys_vector_create(&sys_vector_type_storesku, NULL, 0, value); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_CollectionData(IStoreSku *iface, IInspectable **value)
{
    const struct store_product *p = impl_from_IStoreSku(iface)->product;
    struct sys_colldata *c;
    if (!value) return E_POINTER;
    *value = NULL;
    TRACE("%ls -> %s\n", p->store_id, p->owned ? "collection data" : "NULL (not owned)");
    if (!p->owned) return S_OK;
    if (!(c = calloc(1, sizeof(*c)))) return E_OUTOFMEMORY;
    c->IStoreCollectionData_iface.lpVtbl = &sys_colldata_vtbl;
    c->ref = 1;
    *value = (IInspectable *)&c->IStoreCollectionData_iface;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_storesku_GetIsInstalledAsync(IStoreSku *iface, void **result)
{
    return sys_async_boolean(&IID___FIAsyncOperation_1_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, impl_from_IStoreSku(iface)->product->owned, result);
}
static HRESULT STDMETHODCALLTYPE sys_storesku_RequestPurchaseAsync(IStoreSku *iface, void **result) { return sys_purchase_async(impl_from_IStoreSku(iface)->product->store_id, result); }
static HRESULT STDMETHODCALLTYPE sys_storesku_RequestPurchaseWithPurchasePropertiesAsync(IStoreSku *iface, IInspectable *props, void **result) { return sys_purchase_async(impl_from_IStoreSku(iface)->product->store_id, result); }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_IsSubscription(IStoreSku *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storesku_get_SubscriptionInfo(IStoreSku *iface, IInspectable **value) { if (!value) return E_POINTER; *value = NULL; return S_OK; }
static const IStoreSkuVtbl sys_storesku_vtbl =
{
    sys_storesku_QueryInterface, sys_storesku_AddRef, sys_storesku_Release, sys_storesku_GetIids, sys_storesku_GetRuntimeClassName, sys_storesku_GetTrustLevel,
    sys_storesku_get_StoreId, sys_storesku_get_Language, sys_storesku_get_Title, sys_storesku_get_Description, sys_storesku_get_IsTrial, sys_storesku_get_CustomDeveloperData,
    sys_storesku_get_Images, sys_storesku_get_Images, sys_storesku_get_Availabilities, sys_storesku_get_Price, sys_storesku_get_ExtendedJsonData, sys_storesku_get_IsInUserCollection,
    sys_storesku_get_BundledSkus, sys_storesku_get_CollectionData, sys_storesku_GetIsInstalledAsync, sys_storesku_RequestPurchaseAsync, sys_storesku_RequestPurchaseWithPurchasePropertiesAsync,
    sys_storesku_get_IsSubscription, sys_storesku_get_SubscriptionInfo,
};

struct sys_storeproduct { IStoreProduct IStoreProduct_iface; LONG ref; const struct store_product *product; };
static const struct iface_entry sys_storeproduct_ifaces[] = { IFACE_ENTRY(struct sys_storeproduct, IStoreProduct) };
static void sys_storeproduct_destroy(struct sys_storeproduct *p) { free(p); }
DEFINE_PRIMARY_IINSPECTABLE(sys_storeproduct, IStoreProduct, struct sys_storeproduct, sys_storeproduct_ifaces, L"Windows.Services.Store.StoreProduct", sys_storeproduct_destroy)
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_StoreId(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(impl_from_IStoreProduct(iface)->product->store_id, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Language(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"en-us", value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Title(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(impl_from_IStoreProduct(iface)->product->title, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Description(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(L"", value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_ProductKind(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(impl_from_IStoreProduct(iface)->product->kind, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_HasDigitalDownload(IStoreProduct *iface, boolean *value) { if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Keywords(IStoreProduct *iface, IVector_HSTRING **value) { return sys_string_vector_create(NULL, 0, FALSE, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Images(IStoreProduct *iface, ISysVector **value) { return sys_vector_create(&sys_vector_type_storeimage, NULL, 0, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Skus(IStoreProduct *iface, ISysVector **value)
{
    struct sys_storesku *sku;
    TRACE("%ls\n", impl_from_IStoreProduct(iface)->product->store_id);
    IUnknown *items[1];
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(sku = calloc(1, sizeof(*sku)))) return E_OUTOFMEMORY;
    sku->IStoreSku_iface.lpVtbl = &sys_storesku_vtbl;
    sku->ref = 1;
    sku->product = impl_from_IStoreProduct(iface)->product;
    items[0] = (IUnknown *)&sku->IStoreSku_iface;
    hr = sys_vector_create(&sys_vector_type_storesku, items, 1, value);
    IUnknown_Release(items[0]);
    return hr;
}
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_IsInUserCollection(IStoreProduct *iface, boolean *value)
{
    const struct store_product *p = impl_from_IStoreProduct(iface)->product;
    if (!value) return E_POINTER;
    *value = p->owned;
    TRACE("%ls (%ls) -> %d\n", p->store_id, p->offer_token, *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_Price(IStoreProduct *iface, IStorePrice **value) { return sys_storeprice_create(impl_from_IStoreProduct(iface)->product->price, value); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_ExtendedJsonData(IStoreProduct *iface, HSTRING *value)
{
    const struct store_product *p = impl_from_IStoreProduct(iface)->product;
    WCHAR json[384];
    if (!value) return E_POINTER;
    swprintf(json, ARRAY_SIZE(json), L"{\"ProductId\":\"%ls\",\"ProductKind\":\"%ls\",\"IsInUserCollection\":%ls,\"InAppOfferToken\":\"%ls\",\"Title\":\"%ls\"}",
             p->store_id, p->kind, p->owned ? L"true" : L"false", p->offer_token, p->title);
    return hstring_from_wide(json, value);
}
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_LinkUri(IStoreProduct *iface, IUriRuntimeClass **value)
{
    WCHAR buf[96];
    if (!value) return E_POINTER;
    swprintf(buf, ARRAY_SIZE(buf), L"ms-windows-store://pdp/?productid=%ls", impl_from_IStoreProduct(iface)->product->store_id);
    return sys_uri_create(buf, value);
}
static HRESULT STDMETHODCALLTYPE sys_storeproduct_GetIsAnySkuInstalledAsync(IStoreProduct *iface, void **result)
{
    return sys_async_boolean(&IID___FIAsyncOperation_1_boolean, L"Windows.Foundation.IAsyncOperation`1<Boolean>", S_OK, impl_from_IStoreProduct(iface)->product->owned, result);
}
static HRESULT STDMETHODCALLTYPE sys_storeproduct_RequestPurchaseAsync(IStoreProduct *iface, void **result) { return sys_purchase_async(impl_from_IStoreProduct(iface)->product->store_id, result); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_RequestPurchaseWithPurchasePropertiesAsync(IStoreProduct *iface, IInspectable *props, void **result) { return sys_purchase_async(impl_from_IStoreProduct(iface)->product->store_id, result); }
static HRESULT STDMETHODCALLTYPE sys_storeproduct_get_InAppOfferToken(IStoreProduct *iface, HSTRING *value) { if (!value) return E_POINTER; return hstring_from_wide(impl_from_IStoreProduct(iface)->product->offer_token, value); }
static const IStoreProductVtbl sys_storeproduct_vtbl =
{
    sys_storeproduct_QueryInterface, sys_storeproduct_AddRef, sys_storeproduct_Release, sys_storeproduct_GetIids, sys_storeproduct_GetRuntimeClassName, sys_storeproduct_GetTrustLevel,
    sys_storeproduct_get_StoreId, sys_storeproduct_get_Language, sys_storeproduct_get_Title, sys_storeproduct_get_Description, sys_storeproduct_get_ProductKind, sys_storeproduct_get_HasDigitalDownload,
    sys_storeproduct_get_Keywords, sys_storeproduct_get_Images, sys_storeproduct_get_Images, sys_storeproduct_get_Skus, sys_storeproduct_get_IsInUserCollection, sys_storeproduct_get_Price,
    sys_storeproduct_get_ExtendedJsonData, sys_storeproduct_get_LinkUri, sys_storeproduct_GetIsAnySkuInstalledAsync, sys_storeproduct_RequestPurchaseAsync,
    sys_storeproduct_RequestPurchaseWithPurchasePropertiesAsync, sys_storeproduct_get_InAppOfferToken,
};
static HRESULT sys_storeproduct_create(const struct store_product *product, IStoreProduct **out)
{
    struct sys_storeproduct *p;
    if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY;
    p->IStoreProduct_iface.lpVtbl = &sys_storeproduct_vtbl;
    p->ref = 1;
    p->product = product;
    *out = &p->IStoreProduct_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * StoreProductQueryResult + the query asyncs
 * ------------------------------------------------------------------------ */
struct sys_productquery { IStoreProductQueryResult IStoreProductQueryResult_iface; LONG ref; ISysMapView *products; };
static const struct iface_entry sys_productquery_ifaces[] = { IFACE_ENTRY(struct sys_productquery, IStoreProductQueryResult) };
static void sys_productquery_destroy(struct sys_productquery *q) { if (q->products) IUnknown_Release((IUnknown *)q->products); free(q); }
DEFINE_PRIMARY_IINSPECTABLE(sys_productquery, IStoreProductQueryResult, struct sys_productquery, sys_productquery_ifaces, L"Windows.Services.Store.StoreProductQueryResult", sys_productquery_destroy)
static HRESULT STDMETHODCALLTYPE sys_productquery_get_Products(IStoreProductQueryResult *iface, ISysMapView **value)
{
    struct sys_productquery *q = impl_from_IStoreProductQueryResult(iface);
    if (!value) return E_POINTER;
    *value = q->products;
    IUnknown_AddRef((IUnknown *)*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_productquery_get_ExtendedError(IStoreProductQueryResult *iface, HRESULT *value) { if (!value) return E_POINTER; *value = S_OK; return S_OK; }
static const IStoreProductQueryResultVtbl sys_productquery_vtbl =
{
    sys_productquery_QueryInterface, sys_productquery_AddRef, sys_productquery_Release, sys_productquery_GetIids, sys_productquery_GetRuntimeClassName, sys_productquery_GetTrustLevel,
    sys_productquery_get_Products, sys_productquery_get_ExtendedError,
};
static const struct sys_mapview_type sys_mapview_type_storeproduct =
{
    &IID_IMapView_HSTRING_StoreProduct, &IID_IIterable_KVP_HSTRING_StoreProduct, &IID_IIterator_KVP_HSTRING_StoreProduct, &IID_IKeyValuePair_HSTRING_StoreProduct,
    L"Windows.Foundation.Collections.IMapView`2<String, Windows.Services.Store.StoreProduct>",
};

static BOOL kinds_match(HSTRING *kinds, UINT32 kind_count, const WCHAR *kind)
{
    UINT32 i;
    if (!kind_count) return TRUE;
    for (i = 0; i < kind_count; i++)
        if (!_wcsicmp(hstring_wide(kinds[i]), kind)) return TRUE;
    return FALSE;
}

/* products of the given kinds, optionally restricted to store_ids, optionally owned only */
static HRESULT sys_product_query_async(const char *what, IIterable_HSTRING *kinds, IIterable_HSTRING *store_ids, BOOL owned_only, void **out)
{
    struct sys_productquery *q;
    HSTRING *kind_list = NULL, *id_list = NULL, *keys = NULL;
    IUnknown **values = NULL;
    UINT32 kind_count = 0, id_count = 0, i, j, n = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    store_load();
    if (kinds && FAILED(hr = sys_iterable_strings(kinds, &kind_list, &kind_count))) return hr;
    if (store_ids && FAILED(hr = sys_iterable_strings(store_ids, &id_list, &id_count))) { sys_strings_free(kind_list, kind_count); return hr; }
    if (store_product_count && (!(keys = calloc(store_product_count, sizeof(*keys))) || !(values = calloc(store_product_count, sizeof(*values)))))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    for (i = 0; i < store_product_count; i++)
    {
        const struct store_product *p = &store_products[i];
        IStoreProduct *product;
        if (!kinds_match(kind_list, kind_count, p->kind)) continue;
        if (owned_only && !p->owned) continue;
        if (id_count)
        {
            for (j = 0; j < id_count; j++) if (!_wcsicmp(hstring_wide(id_list[j]), p->store_id)) break;
            if (j == id_count) continue;
        }
        if (FAILED(hr = sys_storeproduct_create(p, &product))) goto done;
        if (FAILED(hr = WindowsCreateString(p->store_id, (UINT32)wcslen(p->store_id), &keys[n]))) { IUnknown_Release((IUnknown *)product); goto done; }
        values[n++] = (IUnknown *)product;
    }
    if (!(q = calloc(1, sizeof(*q)))) { hr = E_OUTOFMEMORY; goto done; }
    q->IStoreProductQueryResult_iface.lpVtbl = &sys_productquery_vtbl;
    q->ref = 1;
    if (FAILED(hr = sys_mapview_create(&sys_mapview_type_storeproduct, keys, values, n, &q->products))) { free(q); goto done; }
    TRACE("%s: %u kind(s), %u id(s), owned only %d -> %u product(s)\n", what, kind_count, id_count, owned_only, n);
    hr = sys_async_unknown(&IID_IAsyncOperation_StoreProductQueryResult, L"Windows.Foundation.IAsyncOperation`1<Windows.Services.Store.StoreProductQueryResult>",
                           S_OK, (IUnknown *)&q->IStoreProductQueryResult_iface, out);
done:
    for (i = 0; i < n; i++) { WindowsDeleteString(keys[i]); IUnknown_Release(values[i]); }
    free(keys); free(values);
    sys_strings_free(kind_list, kind_count);
    sys_strings_free(id_list, id_count);
    return hr;
}

/* StoreProductResult for the app itself */
struct sys_productresult { IStoreProductResult IStoreProductResult_iface; LONG ref; IStoreProduct *product; };
static const struct iface_entry sys_productresult_ifaces[] = { IFACE_ENTRY(struct sys_productresult, IStoreProductResult) };
static void sys_productresult_destroy(struct sys_productresult *r) { if (r->product) IUnknown_Release((IUnknown *)r->product); free(r); }
DEFINE_PRIMARY_IINSPECTABLE(sys_productresult, IStoreProductResult, struct sys_productresult, sys_productresult_ifaces, L"Windows.Services.Store.StoreProductResult", sys_productresult_destroy)
static HRESULT STDMETHODCALLTYPE sys_productresult_get_Product(IStoreProductResult *iface, IStoreProduct **value)
{
    struct sys_productresult *r = impl_from_IStoreProductResult(iface);
    if (!value) return E_POINTER;
    *value = r->product;
    if (*value) IUnknown_AddRef((IUnknown *)*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_productresult_get_ExtendedError(IStoreProductResult *iface, HRESULT *value) { if (!value) return E_POINTER; *value = S_OK; return S_OK; }
static const IStoreProductResultVtbl sys_productresult_vtbl =
{
    sys_productresult_QueryInterface, sys_productresult_AddRef, sys_productresult_Release, sys_productresult_GetIids, sys_productresult_GetRuntimeClassName, sys_productresult_GetTrustLevel,
    sys_productresult_get_Product, sys_productresult_get_ExtendedError,
};
static const struct store_product store_app_product = { L"9NBLGGH4R315", L"", L"Game", L"", L"Halo Wars 2", TRUE };

/* ------------------------------------------------------------------------
 * StoreContext (static singleton) and its statics
 * ------------------------------------------------------------------------ */
struct sys_storecontext { IStoreContext IStoreContext_iface; LONG ref; struct event_list licenses_changed; };
static const struct iface_entry sys_storecontext_ifaces[] = { IFACE_ENTRY(struct sys_storecontext, IStoreContext) };
DEFINE_PRIMARY_IINSPECTABLE(sys_storecontext, IStoreContext, struct sys_storecontext, sys_storecontext_ifaces, L"Windows.Services.Store.StoreContext", STATIC_OBJECT_DESTROY)
DEFINE_EVENT_ADD_REMOVE(sys_storecontext, IStoreContext, struct sys_storecontext, OfflineLicensesChanged, IUnknown, licenses_changed)

static HRESULT STDMETHODCALLTYPE sys_storecontext_get_User(IStoreContext *iface, IInspectable **value) { if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetCustomerPurchaseIdAsync(IStoreContext *iface, HSTRING ticket, HSTRING publisher_user_id, void **result)
{
    HSTRING empty;
    TRACE("-> empty id\n");
    WindowsCreateString(L"", 0, &empty);
    return sys_async_hstring(&IID_IAsyncOperation_HSTRING, L"Windows.Foundation.IAsyncOperation`1<String>", S_OK, empty, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetAppLicenseAsync(IStoreContext *iface, void **result)
{
    if (!result) return E_POINTER;
    TRACE("-> active app licence\n");
    sys_applicense_AddRef(&sys_applicense_object.IStoreAppLicense_iface);
    return sys_async_unknown(&IID_IAsyncOperation_StoreAppLicense, L"Windows.Foundation.IAsyncOperation`1<Windows.Services.Store.StoreAppLicense>",
                             S_OK, (IUnknown *)&sys_applicense_object.IStoreAppLicense_iface, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetStoreProductForCurrentAppAsync(IStoreContext *iface, void **result)
{
    struct sys_productresult *r;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = NULL;
    if (!(r = calloc(1, sizeof(*r)))) return E_OUTOFMEMORY;
    r->IStoreProductResult_iface.lpVtbl = &sys_productresult_vtbl;
    r->ref = 1;
    if (FAILED(hr = sys_storeproduct_create(&store_app_product, &r->product))) { free(r); return hr; }
    TRACE("-> the app product\n");
    return sys_async_unknown(&IID_IAsyncOperation_StoreProductResult, L"Windows.Foundation.IAsyncOperation`1<Windows.Services.Store.StoreProductResult>",
                             S_OK, (IUnknown *)&r->IStoreProductResult_iface, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetStoreProductsAsync(IStoreContext *iface, IIterable_HSTRING *kinds, IIterable_HSTRING *store_ids, void **result)
{
    return sys_product_query_async("GetStoreProductsAsync", kinds, store_ids, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetAssociatedStoreProductsAsync(IStoreContext *iface, IIterable_HSTRING *kinds, void **result)
{
    return sys_product_query_async("GetAssociatedStoreProductsAsync", kinds, NULL, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetAssociatedStoreProductsWithPagingAsync(IStoreContext *iface, IIterable_HSTRING *kinds, UINT32 per_page, void **result)
{
    FIXME("paged query answered as one page\n");
    return sys_product_query_async("GetAssociatedStoreProductsWithPagingAsync", kinds, NULL, FALSE, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetUserCollectionAsync(IStoreContext *iface, IIterable_HSTRING *kinds, void **result)
{
    return sys_product_query_async("GetUserCollectionAsync", kinds, NULL, TRUE, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetUserCollectionWithPagingAsync(IStoreContext *iface, IIterable_HSTRING *kinds, UINT32 per_page, void **result)
{
    FIXME("paged query answered as one page\n");
    return sys_product_query_async("GetUserCollectionWithPagingAsync", kinds, NULL, TRUE, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_ReportConsumableFulfillmentAsync(IStoreContext *iface, HSTRING store_id, UINT32 quantity, GUID tracking_id, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("%s x%u: returning E_NOTIMPL\n", debugstr_hstring(store_id), quantity);
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetConsumableBalanceRemainingAsync(IStoreContext *iface, HSTRING store_id, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("%s: returning E_NOTIMPL\n", debugstr_hstring(store_id));
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_AcquireStoreLicenseForOptionalPackageAsync(IStoreContext *iface, IInspectable *package, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_RequestPurchaseAsync(IStoreContext *iface, HSTRING store_id, void **result) { return sys_purchase_async(hstring_wide(store_id), result); }
static HRESULT STDMETHODCALLTYPE sys_storecontext_RequestPurchaseWithPurchasePropertiesAsync(IStoreContext *iface, HSTRING store_id, IInspectable *props, void **result) { return sys_purchase_async(hstring_wide(store_id), result); }
static const struct sys_vector_type sys_vector_type_pkgupdate = { NULL, &IID_IVectorView_StorePackageUpdate, &IID_IIterable_StorePackageUpdate, &IID_IIterator_StorePackageUpdate, L"Windows.Foundation.Collections.IVectorView`1<Windows.Services.Store.StorePackageUpdate>" };
/* GetAppAndOptionalStorePackageUpdatesAsync: nothing to update */
static HRESULT STDMETHODCALLTYPE sys_storecontext_GetAppAndOptionalStorePackageUpdatesAsync(IStoreContext *iface, void **result)
{
    ISysVector *updates;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = NULL;
    TRACE("-> no updates\n");
    if (FAILED(hr = sys_vector_create(&sys_vector_type_pkgupdate, NULL, 0, &updates))) return hr;
    return sys_async_unknown(&IID_IAsyncOperation_IVectorView_StorePackageUpdate,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Services.Store.StorePackageUpdate>>",
                             S_OK, (IUnknown *)updates, result);
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_notimpl_async(IStoreContext *iface, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("package download/install: returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_storecontext_notimpl_async_arg(IStoreContext *iface, IInspectable *arg, void **result) { return sys_storecontext_notimpl_async(iface, result); }
static HRESULT STDMETHODCALLTYPE sys_storecontext_notimpl_async_ids(IStoreContext *iface, IIterable_HSTRING *arg, void **result) { return sys_storecontext_notimpl_async(iface, result); }
static const IStoreContextVtbl sys_storecontext_vtbl =
{
    sys_storecontext_QueryInterface, sys_storecontext_AddRef, sys_storecontext_Release, sys_storecontext_GetIids, sys_storecontext_GetRuntimeClassName, sys_storecontext_GetTrustLevel,
    sys_storecontext_get_User, sys_storecontext_add_OfflineLicensesChanged, sys_storecontext_remove_OfflineLicensesChanged,
    sys_storecontext_GetCustomerPurchaseIdAsync, sys_storecontext_GetCustomerPurchaseIdAsync,
    sys_storecontext_GetAppLicenseAsync, sys_storecontext_GetStoreProductForCurrentAppAsync, sys_storecontext_GetStoreProductsAsync,
    sys_storecontext_GetAssociatedStoreProductsAsync, sys_storecontext_GetAssociatedStoreProductsWithPagingAsync,
    sys_storecontext_GetUserCollectionAsync, sys_storecontext_GetUserCollectionWithPagingAsync,
    sys_storecontext_ReportConsumableFulfillmentAsync, sys_storecontext_GetConsumableBalanceRemainingAsync, sys_storecontext_AcquireStoreLicenseForOptionalPackageAsync,
    sys_storecontext_RequestPurchaseAsync, sys_storecontext_RequestPurchaseWithPurchasePropertiesAsync,
    sys_storecontext_GetAppAndOptionalStorePackageUpdatesAsync, sys_storecontext_notimpl_async_arg, sys_storecontext_notimpl_async_arg, sys_storecontext_notimpl_async_ids,
};
static struct sys_storecontext sys_storecontext_object = { { &sys_storecontext_vtbl }, 1 };

struct sys_store_factory { IActivationFactory IActivationFactory_iface; IStoreContextStatics IStoreContextStatics_iface; LONG ref; };
static const struct iface_entry sys_store_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_store_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_store_factory, IStoreContextStatics),
};
SYS_DEFINE_FACTORY(sys_store, struct sys_store_factory, sys_store_factory_ifaces, L"Windows.Services.Store.StoreContext", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_store_statics, IStoreContextStatics, struct sys_store_factory)
static HRESULT STDMETHODCALLTYPE sys_store_statics_GetDefault(IStoreContextStatics *iface, IStoreContext **result)
{
    if (!result) return E_POINTER;
    store_load();
    TRACE("-> %p (%u products in the table)\n", &sys_storecontext_object, store_product_count);
    *result = &sys_storecontext_object.IStoreContext_iface;
    sys_storecontext_AddRef(*result);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_store_statics_GetForUser(IStoreContextStatics *iface, IInspectable *user, IStoreContext **result)
{
    TRACE("user %p\n", user);
    return sys_store_statics_GetDefault(iface, result);
}
static const IStoreContextStaticsVtbl sys_store_statics_vtbl =
{
    sys_store_statics_QueryInterface, sys_store_statics_AddRef, sys_store_statics_Release, sys_store_statics_GetIids, sys_store_statics_GetRuntimeClassName, sys_store_statics_GetTrustLevel,
    sys_store_statics_GetDefault, sys_store_statics_GetForUser,
};
static struct sys_store_factory sys_store_factory_object = { { &sys_store_factory_vtbl }, { &sys_store_statics_vtbl }, 1 };
IActivationFactory *sys_storecontext_factory = &sys_store_factory_object.IActivationFactory_iface;
