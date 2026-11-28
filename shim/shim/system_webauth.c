/* uwpshim - Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager
 * and WebTokenRequest.
 *
 * Two modes (UWPSHIM_XBL_PROFILE, default on):
 *  - on: a local "Xbox Live" account provider exists and every token request
 *    succeeds with a WebTokenResponse carrying a placeholder token and the
 *    properties the Xbox Live SDK reads (XboxUserId, Gamertag, AgeGroup,
 *    Privileges, Signature).  Gamertag / user id come from <game dir>\xbox_live.json when
 *    present ("gamertag", "userID"), else "Player" and this install's own ID (made once,
 *    kept in the prefix's registry, HKCU\Software\uwpshim, with a key the token carries so
 *    your server can tell it's really you).  UWPSHIM_XBL_GAMERTAG / UWPSHIM_XBL_USERID override
 *    them: a second entry of the same game folder is another player (its own ID).  The game
 *    then runs with a signed-in local profile; calls to xboxlive.com services
 *    still fail (no network emulation here) and the game treats them as offline.
 *  - UWPSHIM_XBL_PROFILE=0: no account provider (FindAccountProviderAsync ->
 *    NULL, requests -> AccountProviderNotAvailable), which is what Windows
 *    reports without the Xbox identity provider.
 * IIDs/ABI from the windows-rs bindings (toolchain/downloads/windows-rs/
 * Security_Authentication_Web_Core_mod.rs, Security_Credentials_mod.rs). */

#include "system_private.h"
#include <bcrypt.h>

/* IWebAccountProvider / IWebAccount are declared below with their own vtables; for the
 * statics they are passed around as plain IInspectable pointers. */
typedef IInspectable IWebAccount;
typedef IInspectable IWebAccountProvider;
#define IWebAccountProviderVtbl_ IInspectableVtbl
#define IWebAccountVtbl_ IInspectableVtbl
#define IWebTokenResponse_Release_(p) ((p)->lpVtbl->Release(p))

static const IID IID_IWebAuthenticationCoreManagerStatics = { 0x6aca7c92, 0xa581, 0x4479, { 0x9c,0x10, 0x75,0x2e,0xff,0x44,0xfd,0x34 } };
static const IID IID_IWebTokenRequestFactory = { 0x6cf2141c, 0x0ff0, 0x4c67, { 0xb8,0x4f, 0x99,0xdd,0xbe,0x4a,0x72,0xc9 } };
static const IID IID_IWebTokenRequest = { 0xb77b4d68, 0xadcb, 0x4673, { 0xb3,0x64, 0x0c,0xf7,0xb3,0x5c,0xaf,0x97 } };
static const IID IID_IWebTokenRequestResult = { 0xc12a8305, 0xd1f8, 0x4483, { 0x8d,0x54, 0x38,0xfe,0x29,0x27,0x84,0xff } };
/* IAsyncOperation<WebAccountProvider>, <WebAccount>, <WebTokenRequestResult> (pinterface_iid.py) */
static const IID IID_IAsyncOperation_WebAccountProvider = { 0xd934dc61, 0x1c44, 0x59c0, { 0x83,0xfd, 0x15,0x3b,0xdf,0xb0,0x8d,0x84 } };
static const IID IID_IAsyncOperation_WebAccount = { 0xaf647523, 0xc56f, 0x5ac8, { 0x83,0xe2, 0xbf,0x24,0x9d,0xc1,0xb6,0xe9 } };
static const IID IID_IAsyncOperation_WebTokenRequestResult = { 0x06e0210f, 0xc0ed, 0x526b, { 0xa7,0x09, 0xae,0x77,0xd2,0x82,0x74,0x03 } };
/* IVectorView/IIterable/IIterator<WebTokenResponse> */
static const IID IID_IVectorView_WebTokenResponse = { 0x199e065c, 0x8195, 0x55da, { 0x9c,0x10, 0x8a,0xea,0xf9,0xac,0x10,0x62 } };
static const IID IID_IIterable_WebTokenResponse = { 0x7e5bb7ec, 0xbbd7, 0x5575, { 0x9a,0x61, 0xf5,0x81,0x5f,0xa2,0x2a,0x0e } };
static const IID IID_IIterator_WebTokenResponse = { 0xf080b0c9, 0xa095, 0x5b3a, { 0xa1,0xdc, 0xd1,0x7e,0x7d,0x29,0x82,0xc7 } };

typedef enum WebTokenRequestStatus
{
    WebTokenRequestStatus_Success = 0,
    WebTokenRequestStatus_UserCancel = 1,
    WebTokenRequestStatus_AccountSwitch = 2,
    WebTokenRequestStatus_UserInteractionRequired = 3,
    WebTokenRequestStatus_AccountProviderNotAvailable = 4,
    WebTokenRequestStatus_ProviderError = 5,
} WebTokenRequestStatus;
typedef enum WebTokenRequestPromptType
{
    WebTokenRequestPromptType_Default = 0,
    WebTokenRequestPromptType_ForceAuthentication = 1,
} WebTokenRequestPromptType;

typedef struct IWebTokenRequest IWebTokenRequest;
typedef struct IWebTokenRequestVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebTokenRequest *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebTokenRequest *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebTokenRequest *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebTokenRequest *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebTokenRequest *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebTokenRequest *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_WebAccountProvider)(IWebTokenRequest *This, IWebAccountProvider **value);
    HRESULT (STDMETHODCALLTYPE *get_Scope)(IWebTokenRequest *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_ClientId)(IWebTokenRequest *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_PromptType)(IWebTokenRequest *This, WebTokenRequestPromptType *value);
    HRESULT (STDMETHODCALLTYPE *get_Properties)(IWebTokenRequest *This, IMap_HSTRING_HSTRING **value);
    END_INTERFACE
} IWebTokenRequestVtbl;
struct IWebTokenRequest { CONST_VTBL IWebTokenRequestVtbl *lpVtbl; };

typedef struct IWebTokenRequestFactory IWebTokenRequestFactory;
typedef struct IWebTokenRequestFactoryVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebTokenRequestFactory *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebTokenRequestFactory *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebTokenRequestFactory *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebTokenRequestFactory *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebTokenRequestFactory *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebTokenRequestFactory *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *Create)(IWebTokenRequestFactory *This, IWebAccountProvider *provider, HSTRING scope, HSTRING clientid, IWebTokenRequest **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithPromptType)(IWebTokenRequestFactory *This, IWebAccountProvider *provider, HSTRING scope, HSTRING clientid, WebTokenRequestPromptType prompttype, IWebTokenRequest **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithProvider)(IWebTokenRequestFactory *This, IWebAccountProvider *provider, IWebTokenRequest **result);
    HRESULT (STDMETHODCALLTYPE *CreateWithScope)(IWebTokenRequestFactory *This, IWebAccountProvider *provider, HSTRING scope, IWebTokenRequest **result);
    END_INTERFACE
} IWebTokenRequestFactoryVtbl;
struct IWebTokenRequestFactory { CONST_VTBL IWebTokenRequestFactoryVtbl *lpVtbl; };

typedef struct IWebTokenRequestResult IWebTokenRequestResult;
typedef struct IWebTokenRequestResultVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebTokenRequestResult *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebTokenRequestResult *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebTokenRequestResult *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebTokenRequestResult *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebTokenRequestResult *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebTokenRequestResult *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_ResponseData)(IWebTokenRequestResult *This, ISysVector **value);   /* IVectorView<WebTokenResponse> */
    HRESULT (STDMETHODCALLTYPE *get_ResponseStatus)(IWebTokenRequestResult *This, WebTokenRequestStatus *value);
    HRESULT (STDMETHODCALLTYPE *get_ResponseError)(IWebTokenRequestResult *This, IInspectable **value);  /* WebProviderError */
    HRESULT (STDMETHODCALLTYPE *InvalidateCacheAsync)(IWebTokenRequestResult *This, IAsyncAction **value);
    END_INTERFACE
} IWebTokenRequestResultVtbl;
struct IWebTokenRequestResult { CONST_VTBL IWebTokenRequestResultVtbl *lpVtbl; };

typedef struct IWebAuthenticationCoreManagerStatics IWebAuthenticationCoreManagerStatics;
typedef struct IWebAuthenticationCoreManagerStaticsVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebAuthenticationCoreManagerStatics *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebAuthenticationCoreManagerStatics *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebAuthenticationCoreManagerStatics *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebAuthenticationCoreManagerStatics *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebAuthenticationCoreManagerStatics *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebAuthenticationCoreManagerStatics *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *GetTokenSilentlyAsync)(IWebAuthenticationCoreManagerStatics *This, IWebTokenRequest *request, void **result);
    HRESULT (STDMETHODCALLTYPE *GetTokenSilentlyWithWebAccountAsync)(IWebAuthenticationCoreManagerStatics *This, IWebTokenRequest *request, IWebAccount *webaccount, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestTokenAsync)(IWebAuthenticationCoreManagerStatics *This, IWebTokenRequest *request, void **result);
    HRESULT (STDMETHODCALLTYPE *RequestTokenWithWebAccountAsync)(IWebAuthenticationCoreManagerStatics *This, IWebTokenRequest *request, IWebAccount *webaccount, void **result);
    HRESULT (STDMETHODCALLTYPE *FindAccountAsync)(IWebAuthenticationCoreManagerStatics *This, IWebAccountProvider *provider, HSTRING webaccountid, void **result);
    HRESULT (STDMETHODCALLTYPE *FindAccountProviderAsync)(IWebAuthenticationCoreManagerStatics *This, HSTRING webaccountproviderid, void **result);
    HRESULT (STDMETHODCALLTYPE *FindAccountProviderWithAuthorityAsync)(IWebAuthenticationCoreManagerStatics *This, HSTRING webaccountproviderid, HSTRING authority, void **result);
    END_INTERFACE
} IWebAuthenticationCoreManagerStaticsVtbl;
struct IWebAuthenticationCoreManagerStatics { CONST_VTBL IWebAuthenticationCoreManagerStaticsVtbl *lpVtbl; };

/* Windows.Security.Credentials.IWebAccountProvider {29dcc8c3-7ab9-4a7c-a336-b942f9dbf7c7} */
static const IID IID_IWebAccountProvider = { 0x29dcc8c3, 0x7ab9, 0x4a7c, { 0xa3,0x36, 0xb9,0x42,0xf9,0xdb,0xf7,0xc7 } };
typedef struct IWebAccountProviderVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebAccountProvider *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebAccountProvider *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebAccountProvider *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebAccountProvider *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebAccountProvider *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebAccountProvider *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Id)(IWebAccountProvider *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_DisplayName)(IWebAccountProvider *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_IconUri)(IWebAccountProvider *This, IUriRuntimeClass **value);
    END_INTERFACE
} IWebAccountProviderVtbl;
typedef struct IWebAccountProviderC { CONST_VTBL IWebAccountProviderVtbl *lpVtbl; } IWebAccountProviderC;

/* Windows.Security.Credentials.IWebAccount {69473eb2-8031-49be-80bb-96cb46d99aba}, IWebAccount2 {7b56d6f8-990b-4eb5-94a7-5621f3a8b824} */
static const IID IID_IWebAccount = { 0x69473eb2, 0x8031, 0x49be, { 0x80,0xbb, 0x96,0xcb,0x46,0xd9,0x9a,0xba } };
static const IID IID_IWebAccount2 = { 0x7b56d6f8, 0x990b, 0x4eb5, { 0x94,0xa7, 0x56,0x21,0xf3,0xa8,0xb8,0x24 } };
typedef enum WebAccountState { WebAccountState_None = 0, WebAccountState_Connected = 1, WebAccountState_Error = 2 } WebAccountState;
typedef struct IWebAccountVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebAccount *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebAccount *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebAccount *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebAccount *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebAccount *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebAccount *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_WebAccountProvider)(IWebAccount *This, IWebAccountProvider **value);
    HRESULT (STDMETHODCALLTYPE *get_UserName)(IWebAccount *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_State)(IWebAccount *This, WebAccountState *value);
    END_INTERFACE
} IWebAccountVtbl;
typedef struct IWebAccountC { CONST_VTBL IWebAccountVtbl *lpVtbl; } IWebAccountC;
typedef struct IWebAccount2 IWebAccount2;
typedef struct IWebAccount2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebAccount2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebAccount2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebAccount2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebAccount2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebAccount2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebAccount2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Id)(IWebAccount2 *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_Properties)(IWebAccount2 *This, void **value);           /* IPropertySet */
    HRESULT (STDMETHODCALLTYPE *GetPictureAsync)(IWebAccount2 *This, INT32 size, void **result);
    HRESULT (STDMETHODCALLTYPE *SignOutAsync)(IWebAccount2 *This, IAsyncAction **result);
    HRESULT (STDMETHODCALLTYPE *SignOutWithClientIdAsync)(IWebAccount2 *This, HSTRING client_id, IAsyncAction **result);
    END_INTERFACE
} IWebAccount2Vtbl;
struct IWebAccount2 { CONST_VTBL IWebAccount2Vtbl *lpVtbl; };

/* Windows.Security.Authentication.Web.Core.IWebTokenResponse {67a7c5ca-83f6-44c6-a3b1-0eb69e41fa8a} */
static const IID IID_IWebTokenResponse = { 0x67a7c5ca, 0x83f6, 0x44c6, { 0xa3,0xb1, 0x0e,0xb6,0x9e,0x41,0xfa,0x8a } };
typedef struct IWebTokenResponse IWebTokenResponse;
typedef struct IWebTokenResponseVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebTokenResponse *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebTokenResponse *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebTokenResponse *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebTokenResponse *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebTokenResponse *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebTokenResponse *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_Token)(IWebTokenResponse *This, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *get_ProviderError)(IWebTokenResponse *This, IInspectable **value);
    HRESULT (STDMETHODCALLTYPE *get_WebAccount)(IWebTokenResponse *This, IWebAccount **value);
    HRESULT (STDMETHODCALLTYPE *get_Properties)(IWebTokenResponse *This, IMapView_HSTRING_HSTRING **value);
    END_INTERFACE
} IWebTokenResponseVtbl;
struct IWebTokenResponse { CONST_VTBL IWebTokenResponseVtbl *lpVtbl; };

/* ------------------------------------------------------------------------
 * Local profile (gamertag / xuid), UWPSHIM_XBL_PROFILE
 * ------------------------------------------------------------------------ */
static WCHAR xbl_gamertag[64] = L"Player";
static WCHAR xbl_xuid[32] = L"2535400000000001";
static WCHAR xbl_server[256];       /* "host:port" of your own server (net_xblroute.c), "" = none */
static WCHAR xbl_key[40] = L"uwpshim-local-profile";   /* this install's key (the token's second part) */
#define XBL_NAME_MAX 15             /* what Xbox gamertags (and the game's screens) allow */
static BOOL xbl_enabled = TRUE;
static BOOL xbl_loaded;

/* "key" : "value" out of a small JSON text (enough for xbox_live.json) */
static BOOL xbl_json_string(const char *json, const char *key, WCHAR *out, size_t out_len)
{
    const char *p = strstr(json, key);
    size_t n = 0;
    if (!p) return FALSE;
    p = strchr(p + strlen(key), ':');
    if (!p) return FALSE;
    p = strchr(p, '"');
    if (!p) return FALSE;
    for (p++; *p && *p != '"' && n + 1 < out_len; p++) out[n++] = (WCHAR)(unsigned char)*p;
    out[n] = 0;
    return n > 0;
}

/* this install's own player ID and key: made the first time, kept in the prefix's registry */
static void xbl_install_identity(WCHAR *id, size_t id_len, WCHAR *key, size_t key_len)
{
    WCHAR value[40];
    DWORD type, size;
    HKEY hkey;
    BYTE r[16];
    UINT64 v;
    int i;

    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\uwpshim", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &hkey, NULL))
        return;
    size = sizeof(value) - sizeof(WCHAR);
    memset(value, 0, sizeof(value));
    if (RegQueryValueExW(hkey, L"PlayerID", NULL, &type, (BYTE *)value, &size) || type != REG_SZ || !value[0])
    {
        BCryptGenRandom(NULL, r, 8, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        memcpy(&v, r, sizeof(v));
        swprintf(value, ARRAY_SIZE(value), L"%llu", 2535400000000000ull + v % 99999999999ull);
        RegSetValueExW(hkey, L"PlayerID", 0, REG_SZ, (const BYTE *)value, (DWORD)((wcslen(value) + 1) * sizeof(WCHAR)));
    }
    if (id) lstrcpynW(id, value, (int)id_len);
    size = sizeof(value) - sizeof(WCHAR);
    memset(value, 0, sizeof(value));
    if (RegQueryValueExW(hkey, L"PlayerKey", NULL, &type, (BYTE *)value, &size) || type != REG_SZ || wcslen(value) < 16)
    {
        BCryptGenRandom(NULL, r, sizeof(r), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        for (i = 0; i < 16; i++) swprintf(value + 2 * i, 3, L"%02x", r[i]);
        RegSetValueExW(hkey, L"PlayerKey", 0, REG_SZ, (const BYTE *)value, (DWORD)((wcslen(value) + 1) * sizeof(WCHAR)));
    }
    if (key && wcslen(value) >= 16) lstrcpynW(key, value, (int)key_len);
    RegCloseKey(hkey);
}

static void xbl_load_profile(void)
{
    WCHAR env[8], path[MAX_PATH];
    BOOL json_id = FALSE, own_name = FALSE;
    HANDLE file;
    char *json;
    DWORD size, read;

    if (xbl_loaded) return;
    xbl_loaded = TRUE;
    if (GetEnvironmentVariableW(L"UWPSHIM_XBL_PROFILE", env, ARRAY_SIZE(env)) && env[0] == '0')
    {
        xbl_enabled = FALSE;
        TRACE("UWPSHIM_XBL_PROFILE=0: no account provider\n");
        return;
    }
    swprintf(path, ARRAY_SIZE(path), L"%ls\\xbox_live.json", sys_exe_directory());
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file != INVALID_HANDLE_VALUE)
    {
        size = GetFileSize(file, NULL);
        if (size != INVALID_FILE_SIZE && size < 65536 && (json = calloc(size + 1, 1)))
        {
            if (ReadFile(file, json, size, &read, NULL))
            {
                xbl_json_string(json, "\"gamertag\"", xbl_gamertag, ARRAY_SIZE(xbl_gamertag));
                json_id = xbl_json_string(json, "\"userID\"", xbl_xuid, ARRAY_SIZE(xbl_xuid));
                xbl_json_string(json, "\"server\"", xbl_server, ARRAY_SIZE(xbl_server));
            }
            free(json);
        }
        CloseHandle(file);
    }
    /* UWPSHIM_XBL_SERVER overrides xbox_live.json's "server" */
    if (GetEnvironmentVariableW(L"UWPSHIM_XBL_SERVER", path, ARRAY_SIZE(path)) && path[0])
        lstrcpynW(xbl_server, path, ARRAY_SIZE(xbl_server));
    /* another player on the same game folder: their own name (and, unless given, this install's
     * own ID - xbox_live.json's belongs with its name) */
    if (GetEnvironmentVariableW(L"UWPSHIM_XBL_GAMERTAG", path, ARRAY_SIZE(path)) && path[0])
    {
        lstrcpynW(xbl_gamertag, path, ARRAY_SIZE(xbl_gamertag));
        own_name = TRUE;
    }
    xbl_install_identity((!json_id || own_name) ? xbl_xuid : NULL, ARRAY_SIZE(xbl_xuid), xbl_key, ARRAY_SIZE(xbl_key));
    if (GetEnvironmentVariableW(L"UWPSHIM_XBL_USERID", path, ARRAY_SIZE(path)) && path[0])
        lstrcpynW(xbl_xuid, path, ARRAY_SIZE(xbl_xuid));
    if (wcslen(xbl_gamertag) > XBL_NAME_MAX)
    {
        uwpshim_log("xbl", "the name %ls is longer than %d characters: cut to fit\n", xbl_gamertag, XBL_NAME_MAX);
        xbl_gamertag[XBL_NAME_MAX] = 0;
    }
    uwpshim_log("xbl", "player %ls, ID %ls\n", xbl_gamertag, xbl_xuid);
    TRACE("local profile: gamertag %ls, xuid %ls, server %ls\n", xbl_gamertag, xbl_xuid,
          xbl_server[0] ? xbl_server : L"(none)");
}

const WCHAR *sys_xbl_gamertag(void) { xbl_load_profile(); return xbl_enabled ? xbl_gamertag : NULL; }
const WCHAR *sys_xbl_xuid(void) { xbl_load_profile(); return xbl_enabled ? xbl_xuid : NULL; }
/* the server Xbox Live web requests are routed to (net_xblroute.c), NULL for none */
const WCHAR *sys_xbl_server(void) { xbl_load_profile(); return xbl_server[0] ? xbl_server : NULL; }
/* this install's key (the token's second part: your server tells players apart by it) */
const WCHAR *sys_xbl_key(void) { xbl_load_profile(); return xbl_key; }

/* --- WebAccountProvider: the local "Xbox Live" provider (static singleton) --- */
struct sys_webprovider
{
    IWebAccountProvider IWebAccountProvider_iface;
    LONG ref;
};
static const struct iface_entry sys_webprovider_ifaces[] =
{
    IFACE_ENTRY(struct sys_webprovider, IWebAccountProvider),
};
DEFINE_PRIMARY_IINSPECTABLE(sys_webprovider, IWebAccountProvider, struct sys_webprovider, sys_webprovider_ifaces,
                            L"Windows.Security.Credentials.WebAccountProvider", STATIC_OBJECT_DESTROY)
static HRESULT STDMETHODCALLTYPE sys_webprovider_get_Id(IWebAccountProvider *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"https://xsts.auth.xboxlive.com", value);
}
static HRESULT STDMETHODCALLTYPE sys_webprovider_get_DisplayName(IWebAccountProvider *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return hstring_from_wide(L"Xbox Live", value);
}
static HRESULT STDMETHODCALLTYPE sys_webprovider_get_IconUri(IWebAccountProvider *iface, IUriRuntimeClass **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const IWebAccountProviderVtbl sys_webprovider_vtbl =
{
    sys_webprovider_QueryInterface, sys_webprovider_AddRef, sys_webprovider_Release,
    sys_webprovider_GetIids, sys_webprovider_GetRuntimeClassName, sys_webprovider_GetTrustLevel,
    sys_webprovider_get_Id, sys_webprovider_get_DisplayName, sys_webprovider_get_IconUri,
};
static struct sys_webprovider sys_webprovider_object = { { (const IWebAccountProviderVtbl_ *)&sys_webprovider_vtbl }, 1 };

/* --- WebAccount: the local user (static singleton) --- */
struct sys_webaccount
{
    IWebAccount IWebAccount_iface;
    IWebAccount2 IWebAccount2_iface;
    LONG ref;
};
static const struct iface_entry sys_webaccount_ifaces[] =
{
    IFACE_ENTRY(struct sys_webaccount, IWebAccount),
    IFACE_ENTRY(struct sys_webaccount, IWebAccount2),
};
DEFINE_PRIMARY_IINSPECTABLE(sys_webaccount, IWebAccount, struct sys_webaccount, sys_webaccount_ifaces,
                            L"Windows.Security.Credentials.WebAccount", STATIC_OBJECT_DESTROY)
DEFINE_IINSPECTABLE(sys_webaccount2, IWebAccount2, struct sys_webaccount, IWebAccount_iface)
static HRESULT STDMETHODCALLTYPE sys_webaccount_get_WebAccountProvider(IWebAccount *iface, IWebAccountProvider **value)
{
    if (!value) return E_POINTER;
    *value = &sys_webprovider_object.IWebAccountProvider_iface;
    IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_webaccount_get_UserName(IWebAccount *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    xbl_load_profile();
    return hstring_from_wide(xbl_gamertag, value);
}
static HRESULT STDMETHODCALLTYPE sys_webaccount_get_State(IWebAccount *iface, WebAccountState *value)
{
    if (!value) return E_POINTER;
    *value = WebAccountState_Connected;
    return S_OK;
}
static const IWebAccountVtbl sys_webaccount_vtbl =
{
    sys_webaccount_QueryInterface, sys_webaccount_AddRef, sys_webaccount_Release,
    sys_webaccount_GetIids, sys_webaccount_GetRuntimeClassName, sys_webaccount_GetTrustLevel,
    sys_webaccount_get_WebAccountProvider, sys_webaccount_get_UserName, sys_webaccount_get_State,
};
static HRESULT STDMETHODCALLTYPE sys_webaccount2_get_Id(IWebAccount2 *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    xbl_load_profile();
    return hstring_from_wide(xbl_xuid, value);
}
static HRESULT STDMETHODCALLTYPE sys_webaccount2_get_Properties(IWebAccount2 *iface, void **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    FIXME("returning E_NOTIMPL\n");
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_webaccount2_GetPictureAsync(IWebAccount2 *iface, INT32 size, void **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    FIXME("size %d: returning E_NOTIMPL\n", size);
    return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE sys_webaccount2_SignOutAsync(IWebAccount2 *iface, IAsyncAction **result)
{
    TRACE("\n");
    return sys_async_action(S_OK, result);
}
static HRESULT STDMETHODCALLTYPE sys_webaccount2_SignOutWithClientIdAsync(IWebAccount2 *iface, HSTRING client_id, IAsyncAction **result)
{
    TRACE("client id %s\n", debugstr_hstring(client_id));
    return sys_async_action(S_OK, result);
}
static const IWebAccount2Vtbl sys_webaccount2_vtbl =
{
    sys_webaccount2_QueryInterface, sys_webaccount2_AddRef, sys_webaccount2_Release,
    sys_webaccount2_GetIids, sys_webaccount2_GetRuntimeClassName, sys_webaccount2_GetTrustLevel,
    sys_webaccount2_get_Id, sys_webaccount2_get_Properties, sys_webaccount2_GetPictureAsync,
    sys_webaccount2_SignOutAsync, sys_webaccount2_SignOutWithClientIdAsync,
};
static struct sys_webaccount sys_webaccount_object =
{
    { (const IWebAccountVtbl_ *)&sys_webaccount_vtbl }, { &sys_webaccount2_vtbl }, 1,
};

/* --- WebTokenResponse: placeholder token + the properties the Xbox Live SDK reads --- */
struct sys_tokenresponse
{
    IWebTokenResponse IWebTokenResponse_iface;
    LONG ref;
    IMap_HSTRING_HSTRING *properties;
};
static const struct iface_entry sys_tokenresponse_ifaces[] =
{
    IFACE_ENTRY(struct sys_tokenresponse, IWebTokenResponse),
};
static void sys_tokenresponse_destroy(struct sys_tokenresponse *response)
{
    if (response->properties) IMap_HSTRING_HSTRING_Release(response->properties);
    free(response);
}
DEFINE_PRIMARY_IINSPECTABLE(sys_tokenresponse, IWebTokenResponse, struct sys_tokenresponse, sys_tokenresponse_ifaces,
                            L"Windows.Security.Authentication.Web.Core.WebTokenResponse", sys_tokenresponse_destroy)
static HRESULT STDMETHODCALLTYPE sys_tokenresponse_get_Token(IWebTokenResponse *iface, HSTRING *value)
{
    WCHAR token[128];
    if (!value) return E_POINTER;
    xbl_load_profile();
    swprintf(token, ARRAY_SIZE(token), L"XBL3.0 x=%ls;%ls", xbl_xuid, xbl_key);
    TRACE("-> %ls\n", token);
    return hstring_from_wide(token, value);
}
static HRESULT STDMETHODCALLTYPE sys_tokenresponse_get_ProviderError(IWebTokenResponse *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenresponse_get_WebAccount(IWebTokenResponse *iface, IWebAccount **value)
{
    if (!value) return E_POINTER;
    *value = &sys_webaccount_object.IWebAccount_iface;
    IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenresponse_get_Properties(IWebTokenResponse *iface, IMapView_HSTRING_HSTRING **value)
{
    struct sys_tokenresponse *response = impl_from_IWebTokenResponse(iface);
    if (!value) return E_POINTER;
    return IMap_HSTRING_HSTRING_QueryInterface(response->properties, &IID_IMapView_HSTRING_HSTRING, (void **)value);
}
static const IWebTokenResponseVtbl sys_tokenresponse_vtbl =
{
    sys_tokenresponse_QueryInterface, sys_tokenresponse_AddRef, sys_tokenresponse_Release,
    sys_tokenresponse_GetIids, sys_tokenresponse_GetRuntimeClassName, sys_tokenresponse_GetTrustLevel,
    sys_tokenresponse_get_Token, sys_tokenresponse_get_ProviderError, sys_tokenresponse_get_WebAccount,
    sys_tokenresponse_get_Properties,
};
/* version 1, no time, no signature: nothing checks it (your server doesn't) */
static const WCHAR xbl_signature[] = L"AAAAAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA==";

static HRESULT sys_tokenresponse_create(IWebTokenResponse **out)
{
    static const WCHAR privileges[] = L"254 253 252 251 250 249 248 247 246 245 244 243 242 241 240 "
                                      L"239 238 237 236 235 234 233 232 231 230 229 228 227 226 225 224 223 222 221 220 "
                                      L"219 218 217 216 215 214 213 212 211 210 209 208 207 206 205 204 203 202 201 200 "
                                      L"199 198 197 196 195 194 193 192 191 190 189 188 187 186 185 184 183 182 181 180";
    struct sys_tokenresponse *response;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    xbl_load_profile();
    if (!(response = calloc(1, sizeof(*response)))) return E_OUTOFMEMORY;
    response->IWebTokenResponse_iface.lpVtbl = &sys_tokenresponse_vtbl;
    response->ref = 1;
    if (FAILED(hr = sys_string_map_create(&response->properties))
        || FAILED(hr = sys_string_map_set(response->properties, L"XboxUserId", xbl_xuid))
        || FAILED(hr = sys_string_map_set(response->properties, L"Gamertag", xbl_gamertag))
        || FAILED(hr = sys_string_map_set(response->properties, L"AgeGroup", L"Adult"))
        || FAILED(hr = sys_string_map_set(response->properties, L"Privileges", privileges))
        || FAILED(hr = sys_string_map_set(response->properties, L"WebAccountId", xbl_xuid))
        || FAILED(hr = sys_string_map_set(response->properties, L"UserSettingsRestrictions", L""))
        || FAILED(hr = sys_string_map_set(response->properties, L"Environment", L""))
        || FAILED(hr = sys_string_map_set(response->properties, L"Sandbox", L"RETAIL"))
        /* (a request signature: the Xbox Live SDK only passes it on, but Halo Wars 2's own client
           for 343's services refuses to send anything without one) */
        || FAILED(hr = sys_string_map_set(response->properties, L"Signature", xbl_signature)))
    {
        sys_tokenresponse_destroy(response);
        return hr;
    }
    *out = &response->IWebTokenResponse_iface;
    return S_OK;
}

/* ------------------------------------------------------------------------
 * WebTokenRequest object
 * ------------------------------------------------------------------------ */
struct sys_tokenreq
{
    IWebTokenRequest IWebTokenRequest_iface;
    LONG ref;
    IWebAccountProvider *provider;
    HSTRING scope;
    HSTRING client_id;
    WebTokenRequestPromptType prompt_type;
    IMap_HSTRING_HSTRING *properties;
};

static const struct iface_entry sys_tokenreq_ifaces[] =
{
    IFACE_ENTRY(struct sys_tokenreq, IWebTokenRequest),
};

static void sys_tokenreq_destroy(struct sys_tokenreq *req)
{
    if (req->provider) IInspectable_Release(req->provider);
    WindowsDeleteString(req->scope);
    WindowsDeleteString(req->client_id);
    if (req->properties) IMap_HSTRING_HSTRING_Release(req->properties);
    free(req);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_tokenreq, IWebTokenRequest, struct sys_tokenreq, sys_tokenreq_ifaces,
                            L"Windows.Security.Authentication.Web.Core.WebTokenRequest", sys_tokenreq_destroy)

static HRESULT STDMETHODCALLTYPE sys_tokenreq_get_WebAccountProvider(IWebTokenRequest *iface, IWebAccountProvider **value)
{
    struct sys_tokenreq *req = impl_from_IWebTokenRequest(iface);
    if (!value) return E_POINTER;
    *value = req->provider;
    if (*value) IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_get_Scope(IWebTokenRequest *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl_from_IWebTokenRequest(iface)->scope, value);
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_get_ClientId(IWebTokenRequest *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl_from_IWebTokenRequest(iface)->client_id, value);
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_get_PromptType(IWebTokenRequest *iface, WebTokenRequestPromptType *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IWebTokenRequest(iface)->prompt_type;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_get_Properties(IWebTokenRequest *iface, IMap_HSTRING_HSTRING **value)
{
    struct sys_tokenreq *req = impl_from_IWebTokenRequest(iface);
    if (!value) return E_POINTER;
    *value = req->properties;
    IMap_HSTRING_HSTRING_AddRef(*value);
    return S_OK;
}

static const IWebTokenRequestVtbl sys_tokenreq_vtbl =
{
    sys_tokenreq_QueryInterface,
    sys_tokenreq_AddRef,
    sys_tokenreq_Release,
    sys_tokenreq_GetIids,
    sys_tokenreq_GetRuntimeClassName,
    sys_tokenreq_GetTrustLevel,
    sys_tokenreq_get_WebAccountProvider,
    sys_tokenreq_get_Scope,
    sys_tokenreq_get_ClientId,
    sys_tokenreq_get_PromptType,
    sys_tokenreq_get_Properties,
};

static HRESULT sys_tokenreq_create(IWebAccountProvider *provider, HSTRING scope, HSTRING client_id,
                                   WebTokenRequestPromptType prompt_type, IWebTokenRequest **out)
{
    struct sys_tokenreq *req;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(req = calloc(1, sizeof(*req)))) return E_OUTOFMEMORY;
    req->IWebTokenRequest_iface.lpVtbl = &sys_tokenreq_vtbl;
    req->ref = 1;
    req->prompt_type = prompt_type;
    if ((req->provider = provider)) IInspectable_AddRef(provider);
    if (FAILED(hr = WindowsDuplicateString(scope, &req->scope)) || FAILED(hr = WindowsDuplicateString(client_id, &req->client_id))
        || FAILED(hr = sys_string_map_create(&req->properties)))
    {
        sys_tokenreq_destroy(req);
        return hr;
    }
    TRACE("provider %p, scope %s, client id %s, prompt %d -> %p\n", provider, debugstr_hstring(scope),
          debugstr_hstring(client_id), prompt_type, req);
    *out = &req->IWebTokenRequest_iface;
    return S_OK;
}

/* --- WebTokenRequest factory: IActivationFactory + IWebTokenRequestFactory --- */
struct sys_tokenreq_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebTokenRequestFactory IWebTokenRequestFactory_iface;
    LONG ref;
};

static const struct iface_entry sys_tokenreq_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_tokenreq_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_tokenreq_factory, IWebTokenRequestFactory),
};

SYS_DEFINE_FACTORY(sys_tokenreq, struct sys_tokenreq_factory, sys_tokenreq_factory_ifaces,
                   L"Windows.Security.Authentication.Web.Core.WebTokenRequest", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_tokenreq_statics, IWebTokenRequestFactory, struct sys_tokenreq_factory)

static HRESULT STDMETHODCALLTYPE sys_tokenreq_factory_Create(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                             HSTRING scope, HSTRING client_id, IWebTokenRequest **result)
{
    return sys_tokenreq_create(provider, scope, client_id, WebTokenRequestPromptType_Default, result);
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_factory_CreateWithPromptType(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                                           HSTRING scope, HSTRING client_id, WebTokenRequestPromptType prompt_type,
                                                                           IWebTokenRequest **result)
{
    return sys_tokenreq_create(provider, scope, client_id, prompt_type, result);
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_factory_CreateWithProvider(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                                         IWebTokenRequest **result)
{
    return sys_tokenreq_create(provider, NULL, NULL, WebTokenRequestPromptType_Default, result);
}
static HRESULT STDMETHODCALLTYPE sys_tokenreq_factory_CreateWithScope(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                                      HSTRING scope, IWebTokenRequest **result)
{
    return sys_tokenreq_create(provider, scope, NULL, WebTokenRequestPromptType_Default, result);
}

static const IWebTokenRequestFactoryVtbl sys_tokenreq_statics_vtbl =
{
    sys_tokenreq_statics_QueryInterface,
    sys_tokenreq_statics_AddRef,
    sys_tokenreq_statics_Release,
    sys_tokenreq_statics_GetIids,
    sys_tokenreq_statics_GetRuntimeClassName,
    sys_tokenreq_statics_GetTrustLevel,
    sys_tokenreq_factory_Create,
    sys_tokenreq_factory_CreateWithPromptType,
    sys_tokenreq_factory_CreateWithProvider,
    sys_tokenreq_factory_CreateWithScope,
};

static struct sys_tokenreq_factory sys_tokenreq_factory_object =
{
    { &sys_tokenreq_factory_vtbl },
    { &sys_tokenreq_statics_vtbl },
    1,
};
IActivationFactory *sys_webtokenrequest_factory = &sys_tokenreq_factory_object.IActivationFactory_iface;

/* ------------------------------------------------------------------------
 * WebTokenRequestResult object (status only, no responses, no error object)
 * ------------------------------------------------------------------------ */
struct sys_tokenresult
{
    IWebTokenRequestResult IWebTokenRequestResult_iface;
    LONG ref;
    WebTokenRequestStatus status;
    IWebTokenResponse *response;   /* set when status == Success */
};

static const struct iface_entry sys_tokenresult_ifaces[] =
{
    IFACE_ENTRY(struct sys_tokenresult, IWebTokenRequestResult),
};

static void sys_tokenresult_destroy(struct sys_tokenresult *result)
{
    if (result->response) IWebTokenResponse_Release_(result->response);
    free(result);
}

DEFINE_PRIMARY_IINSPECTABLE(sys_tokenresult, IWebTokenRequestResult, struct sys_tokenresult, sys_tokenresult_ifaces,
                            L"Windows.Security.Authentication.Web.Core.WebTokenRequestResult", sys_tokenresult_destroy)

static const struct sys_vector_type sys_vector_type_webtokenresponse =
{
    NULL, &IID_IVectorView_WebTokenResponse, &IID_IIterable_WebTokenResponse, &IID_IIterator_WebTokenResponse,
    L"Windows.Foundation.Collections.IVectorView`1<Windows.Security.Authentication.Web.Core.WebTokenResponse>",
};

static HRESULT STDMETHODCALLTYPE sys_tokenresult_get_ResponseData(IWebTokenRequestResult *iface, ISysVector **value)
{
    struct sys_tokenresult *result = impl_from_IWebTokenRequestResult(iface);
    IUnknown *items[1];
    if (!value) return E_POINTER;
    items[0] = (IUnknown *)result->response;
    TRACE("result %p: %u response(s)\n", iface, result->response ? 1 : 0);
    return sys_vector_create(&sys_vector_type_webtokenresponse, items, result->response ? 1 : 0, value);
}
static HRESULT STDMETHODCALLTYPE sys_tokenresult_get_ResponseStatus(IWebTokenRequestResult *iface, WebTokenRequestStatus *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IWebTokenRequestResult(iface)->status;
    TRACE("result %p: status %d\n", iface, *value);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenresult_get_ResponseError(IWebTokenRequestResult *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;   /* no WebProviderError: the status says it all */
    TRACE("result %p: no error object\n", iface);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sys_tokenresult_InvalidateCacheAsync(IWebTokenRequestResult *iface, IAsyncAction **value)
{
    TRACE("result %p\n", iface);
    return sys_async_action(S_OK, value);
}

static const IWebTokenRequestResultVtbl sys_tokenresult_vtbl =
{
    sys_tokenresult_QueryInterface,
    sys_tokenresult_AddRef,
    sys_tokenresult_Release,
    sys_tokenresult_GetIids,
    sys_tokenresult_GetRuntimeClassName,
    sys_tokenresult_GetTrustLevel,
    sys_tokenresult_get_ResponseData,
    sys_tokenresult_get_ResponseStatus,
    sys_tokenresult_get_ResponseError,
    sys_tokenresult_InvalidateCacheAsync,
};

/* completed IAsyncOperation<WebTokenRequestResult> carrying a result with the given status */
static HRESULT sys_tokenresult_async(const char *what, IWebTokenRequest *request, WebTokenRequestStatus status, void **out)
{
    struct sys_tokenresult *result;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!request) return E_INVALIDARG;
    if (!(result = calloc(1, sizeof(*result)))) return E_OUTOFMEMORY;
    result->IWebTokenRequestResult_iface.lpVtbl = &sys_tokenresult_vtbl;
    result->ref = 1;
    result->status = status;
    if (status == WebTokenRequestStatus_Success && FAILED(sys_tokenresponse_create(&result->response)))
        result->status = status = WebTokenRequestStatus_ProviderError;
    TRACE("%s: request %p -> status %d%s\n", what, request, status,
          status == WebTokenRequestStatus_Success ? " (local profile)" : " (no account provider on this machine)");
    return sys_async_unknown(&IID_IAsyncOperation_WebTokenRequestResult,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Security.Authentication.Web.Core.WebTokenRequestResult>",
                             S_OK, (IUnknown *)&result->IWebTokenRequestResult_iface, out);
}

/* ------------------------------------------------------------------------
 * WebAuthenticationCoreManager statics
 * ------------------------------------------------------------------------ */
/* IWebAuthenticationCoreManagerStatics2 {f584184a-8b57-4820-b6a4-70a5b6fcf44a}: the per-user overload */
static const IID IID_IWebAuthenticationCoreManagerStatics2 = { 0xf584184a, 0x8b57, 0x4820, { 0xb6,0xa4, 0x70,0xa5,0xb6,0xfc,0xf4,0x4a } };
typedef struct IWebAuthenticationCoreManagerStatics2 IWebAuthenticationCoreManagerStatics2;
typedef struct IWebAuthenticationCoreManagerStatics2Vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWebAuthenticationCoreManagerStatics2 *This, REFIID riid, void **ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(IWebAuthenticationCoreManagerStatics2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IWebAuthenticationCoreManagerStatics2 *This);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IWebAuthenticationCoreManagerStatics2 *This, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IWebAuthenticationCoreManagerStatics2 *This, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IWebAuthenticationCoreManagerStatics2 *This, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *FindAccountProviderWithAuthorityForUserAsync)(IWebAuthenticationCoreManagerStatics2 *This, HSTRING provider_id, HSTRING authority, IInspectable *user, void **result);
    END_INTERFACE
} IWebAuthenticationCoreManagerStatics2Vtbl;
struct IWebAuthenticationCoreManagerStatics2 { CONST_VTBL IWebAuthenticationCoreManagerStatics2Vtbl *lpVtbl; };

struct sys_webauth_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAuthenticationCoreManagerStatics IWebAuthenticationCoreManagerStatics_iface;
    IWebAuthenticationCoreManagerStatics2 IWebAuthenticationCoreManagerStatics2_iface;
    LONG ref;
};

static const struct iface_entry sys_webauth_factory_ifaces[] =
{
    IFACE_ENTRY(struct sys_webauth_factory, IActivationFactory),
    IFACE_ENTRY(struct sys_webauth_factory, IWebAuthenticationCoreManagerStatics),
    IFACE_ENTRY(struct sys_webauth_factory, IWebAuthenticationCoreManagerStatics2),
};

SYS_DEFINE_FACTORY(sys_webauth, struct sys_webauth_factory, sys_webauth_factory_ifaces,
                   L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager", sys_factory_no_activate)
SYS_DEFINE_STATICS(sys_webauth_statics, IWebAuthenticationCoreManagerStatics, struct sys_webauth_factory)
SYS_DEFINE_STATICS(sys_webauth_statics2, IWebAuthenticationCoreManagerStatics2, struct sys_webauth_factory)

static WebTokenRequestStatus sys_webauth_status(void)
{
    xbl_load_profile();
    return xbl_enabled ? WebTokenRequestStatus_Success : WebTokenRequestStatus_AccountProviderNotAvailable;
}
static HRESULT sys_webauth_provider_async(const char *what, HSTRING provider_id, void **result)
{
    IUnknown *provider = NULL;
    if (!result) return E_POINTER;
    *result = NULL;
    xbl_load_profile();
    if (xbl_enabled)
    {
        provider = (IUnknown *)&sys_webprovider_object.IWebAccountProvider_iface;
        IUnknown_AddRef(provider);
    }
    TRACE("%s: provider id %s -> %s\n", what, debugstr_hstring(provider_id), provider ? "local Xbox Live provider" : "NULL (no account provider)");
    return sys_async_unknown(&IID_IAsyncOperation_WebAccountProvider,
                             L"Windows.Foundation.IAsyncOperation`1<Windows.Security.Credentials.WebAccountProvider>", S_OK, provider, result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_GetTokenSilentlyAsync(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request, void **result)
{
    return sys_tokenresult_async("GetTokenSilentlyAsync", request, sys_webauth_status(), result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_GetTokenSilentlyWithWebAccountAsync(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
                                                                                 IWebAccount *account, void **result)
{
    return sys_tokenresult_async("GetTokenSilentlyWithWebAccountAsync", request, sys_webauth_status(), result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_RequestTokenAsync(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request, void **result)
{
    return sys_tokenresult_async("RequestTokenAsync", request, sys_webauth_status(), result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_RequestTokenWithWebAccountAsync(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
                                                                             IWebAccount *account, void **result)
{
    return sys_tokenresult_async("RequestTokenWithWebAccountAsync", request, sys_webauth_status(), result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_FindAccountAsync(IWebAuthenticationCoreManagerStatics *iface, IWebAccountProvider *provider,
                                                              HSTRING account_id, void **result)
{
    IUnknown *account = NULL;
    if (!result) return E_POINTER;
    *result = NULL;
    xbl_load_profile();
    if (xbl_enabled)
    {
        account = (IUnknown *)&sys_webaccount_object.IWebAccount_iface;
        IUnknown_AddRef(account);
    }
    TRACE("provider %p, account %s -> %p\n", provider, debugstr_hstring(account_id), account);
    return sys_async_unknown(&IID_IAsyncOperation_WebAccount, L"Windows.Foundation.IAsyncOperation`1<Windows.Security.Credentials.WebAccount>",
                             S_OK, account, result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_FindAccountProviderAsync(IWebAuthenticationCoreManagerStatics *iface, HSTRING provider_id, void **result)
{
    return sys_webauth_provider_async("FindAccountProviderAsync", provider_id, result);
}
static HRESULT STDMETHODCALLTYPE sys_webauth_FindAccountProviderWithAuthorityAsync(IWebAuthenticationCoreManagerStatics *iface, HSTRING provider_id,
                                                                                   HSTRING authority, void **result)
{
    return sys_webauth_provider_async("FindAccountProviderWithAuthorityAsync", provider_id, result);
}

static const IWebAuthenticationCoreManagerStaticsVtbl sys_webauth_statics_vtbl =
{
    sys_webauth_statics_QueryInterface,
    sys_webauth_statics_AddRef,
    sys_webauth_statics_Release,
    sys_webauth_statics_GetIids,
    sys_webauth_statics_GetRuntimeClassName,
    sys_webauth_statics_GetTrustLevel,
    sys_webauth_GetTokenSilentlyAsync,
    sys_webauth_GetTokenSilentlyWithWebAccountAsync,
    sys_webauth_RequestTokenAsync,
    sys_webauth_RequestTokenWithWebAccountAsync,
    sys_webauth_FindAccountAsync,
    sys_webauth_FindAccountProviderAsync,
    sys_webauth_FindAccountProviderWithAuthorityAsync,
};

static HRESULT STDMETHODCALLTYPE sys_webauth2_FindAccountProviderWithAuthorityForUserAsync(IWebAuthenticationCoreManagerStatics2 *iface,
        HSTRING provider_id, HSTRING authority, IInspectable *user, void **result)
{
    TRACE("user %p\n", user);
    return sys_webauth_provider_async("FindAccountProviderWithAuthorityForUserAsync", provider_id, result);
}

static const IWebAuthenticationCoreManagerStatics2Vtbl sys_webauth_statics2_vtbl =
{
    sys_webauth_statics2_QueryInterface,
    sys_webauth_statics2_AddRef,
    sys_webauth_statics2_Release,
    sys_webauth_statics2_GetIids,
    sys_webauth_statics2_GetRuntimeClassName,
    sys_webauth_statics2_GetTrustLevel,
    sys_webauth2_FindAccountProviderWithAuthorityForUserAsync,
};

static struct sys_webauth_factory sys_webauth_factory_object =
{
    { &sys_webauth_factory_vtbl },
    { &sys_webauth_statics_vtbl },
    { &sys_webauth_statics2_vtbl },
    1,
};
IActivationFactory *sys_webauthmanager_factory = &sys_webauth_factory_object.IActivationFactory_iface;
