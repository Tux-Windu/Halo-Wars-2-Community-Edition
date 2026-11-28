/* uwpshim - game invites through your own server
 *
 * Sending: the game's "Invite Players" asks Windows for Xbox's invite window (ShowGameInviteUI,
 * api-ms-win-gaming-tcui), which isn't there. Its import is pointed here instead: the players
 * online on your server are listed (just invited, when there's only one), and the invites go to
 * your server (/uwpshim/invite).
 *
 * Receiving: a thread asks your server every few seconds whether someone invited this player
 * (/uwpshim/invites). Accepting the popup opens the game with the invite's address
 * (ms-xbl-<title>://inviteHandleAccept/?invitedXuid=..&handle=..&senderXuid=..) - as Windows does
 * when you accept an Xbox invite - and the game joins the lobby.
 *
 * Xbox's other windows the game asks for (add/remove a friend, profile card, achievements) aren't
 * there either: they finish at once, with nothing to show.
 *
 * Nothing here talks to anything but your server (the "server" of xbox_live.json). */

#define COBJMACROS
#define CONST_VTABLE
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "system_private.h"

typedef void (CALLBACK *GameUICompletionRoutine)(HRESULT result, void *context);

#define POLL_MS 3000
#define MAX_PLAYERS 64

/* ------------------------------------------------------------------------
 * HTTP to your server (plain HTTP/1.0, one request per connection)
 * ------------------------------------------------------------------------ */
static INIT_ONCE wsa_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK wsa_init(INIT_ONCE *once, void *param, void **context)
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    return TRUE;
}

static char *utf8(const WCHAR *w)
{
    return sys_wide_to_utf8(w ? w : L"", -1);
}

/* status (0 = no answer); *reply: the body, malloc'd, NUL-terminated */
static int server_request(const char *method, const char *path, const char *body, char **reply)
{
    char *server = NULL, *host, *port, *xuid = NULL, *key = NULL, *name = NULL, *request = NULL, *buf = NULL, *p;
    struct addrinfo hints = { 0 }, *list = NULL, *ai;
    SOCKET s = INVALID_SOCKET;
    size_t len = 0, cap = 0, blen = body ? strlen(body) : 0;
    int status = 0, n;
    DWORD timeout = 8000;

    if (reply) *reply = NULL;
    if (!sys_xbl_server()) return 0;
    InitOnceExecuteOnce(&wsa_once, wsa_init, NULL, NULL);
    server = utf8(sys_xbl_server());
    if (!server) goto done;
    if ((p = strchr(server, '/'))) *p = 0;
    host = server;
    if ((p = strrchr(server, ':'))) { *p = 0; port = p + 1; }
    else port = "80";
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &list)) goto done;
    for (ai = list; ai; ai = ai->ai_next)
    {
        if ((s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol)) == INVALID_SOCKET) continue;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof(timeout));
        if (!connect(s, ai->ai_addr, (int)ai->ai_addrlen)) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    if (s == INVALID_SOCKET) goto done;

    xuid = utf8(sys_xbl_xuid());
    key = utf8(sys_xbl_key());
    name = utf8(sys_xbl_gamertag());
    if (!xuid || !key || !name) goto done;
    cap = strlen(path) + strlen(host) + strlen(xuid) + strlen(key) + strlen(name) + blen + 512;
    if (!(request = malloc(cap))) goto done;
    n = snprintf(request, cap, "%s %s HTTP/1.0\r\nHost: %s:%s\r\nAuthorization: XBL3.0 x=%s;%s\r\n"
                 "X-Uwpshim-Gamertag: %s\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %u\r\n"
                 "Connection: close\r\n\r\n", method, path, host, port, xuid, key, name, (unsigned)blen);
    if (n < 0 || (size_t)n + blen >= cap) goto done;
    if (blen) memcpy(request + n, body, blen);
    if (send(s, request, n + (int)blen, 0) != n + (int)blen) goto done;

    cap = 4096;
    if (!(buf = malloc(cap))) goto done;
    for (;;)
    {
        if (len + 1024 > cap)
        {
            char *grown = realloc(buf, cap * 2);
            if (!grown) goto done;
            buf = grown;
            cap *= 2;
        }
        n = recv(s, buf + len, (int)(cap - len - 1), 0);
        if (n <= 0) break;
        len += n;
    }
    buf[len] = 0;
    if (sscanf(buf, "HTTP/%*s %d", &status) != 1) status = 0;
    if (reply && (p = strstr(buf, "\r\n\r\n")))
        *reply = _strdup(p + 4);

done:
    if (s != INVALID_SOCKET) closesocket(s);
    if (list) freeaddrinfo(list);
    free(server); free(xuid); free(key); free(name); free(request); free(buf);
    return status;
}

/* ------------------------------------------------------------------------
 * the invite window: who to invite, of the players online on your server
 * ------------------------------------------------------------------------ */
struct players
{
    int count;
    char *xuid[MAX_PLAYERS];
    WCHAR *name[MAX_PLAYERS];
    BOOL chosen[MAX_PLAYERS];
};

static void players_free(struct players *pl)
{
    int i;
    for (i = 0; i < pl->count; i++) { free(pl->xuid[i]); free(pl->name[i]); }
    pl->count = 0;
}

/* "xuid<TAB>name" lines */
static void players_parse(struct players *pl, char *text)
{
    char *line, *next, *tab;
    for (line = text; line && *line && pl->count < MAX_PLAYERS; line = next)
    {
        if ((next = strchr(line, '\n'))) *next++ = 0;
        if (!(tab = strchr(line, '\t'))) continue;
        *tab = 0;
        if (tab[1] && tab[strlen(tab + 1)] == '\r') tab[strlen(tab + 1)] = 0;
        pl->xuid[pl->count] = _strdup(line);
        pl->name[pl->count] = sys_utf8_to_wide(tab + 1, -1);
        pl->chosen[pl->count] = FALSE;
        pl->count++;
    }
}

#define ID_LIST 100

struct picker
{
    struct players *players;
    HWND list;
    BOOL done, ok;
};

static LRESULT CALLBACK picker_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    struct picker *pk = (struct picker *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    int i;

    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
        HWND w;
        pk = cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)pk);
        w = CreateWindowExW(0, L"STATIC", L"Who do you want to invite? (click to select)", WS_CHILD | WS_VISIBLE,
                            12, 10, 336, 20, hwnd, NULL, NULL, NULL);
        SendMessageW(w, WM_SETFONT, (WPARAM)font, TRUE);
        pk->list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL,
                                   WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_MULTIPLESEL | LBS_NOINTEGRALHEIGHT,
                                   12, 34, 336, 190, hwnd, (HMENU)ID_LIST, NULL, NULL);
        SendMessageW(pk->list, WM_SETFONT, (WPARAM)font, TRUE);
        for (i = 0; i < pk->players->count; i++)
            SendMessageW(pk->list, LB_ADDSTRING, 0, (LPARAM)pk->players->name[i]);
        w = CreateWindowExW(0, L"BUTTON", L"Invite", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                            176, 234, 82, 26, hwnd, (HMENU)IDOK, NULL, NULL);
        SendMessageW(w, WM_SETFONT, (WPARAM)font, TRUE);
        w = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                            266, 234, 82, 26, hwnd, (HMENU)IDCANCEL, NULL, NULL);
        SendMessageW(w, WM_SETFONT, (WPARAM)font, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wparam) == IDOK)
        {
            for (i = 0; i < pk->players->count; i++)
                pk->players->chosen[i] = SendMessageW(pk->list, LB_GETSEL, i, 0) > 0;
            pk->ok = TRUE;
            DestroyWindow(hwnd);
        }
        else if (LOWORD(wparam) == IDCANCEL) DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (pk) pk->done = TRUE;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

/* TRUE when the player picked someone */
static BOOL pick_players(struct players *pl)
{
    static ATOM atom;
    struct picker pk = { pl };
    WNDCLASSW wc = { 0 };
    RECT area;
    HWND hwnd;
    MSG msg;
    int i, w = 368, h = 300;

    if (!atom)
    {
        wc.lpfnWndProc = picker_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"uwpshim_invite";
        atom = RegisterClassW(&wc);
    }
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, L"uwpshim_invite", L"Invite players",
                           WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                           area.left + (area.right - area.left - w) / 2, area.top + (area.bottom - area.top - h) / 2,
                           w, h, NULL, NULL, GetModuleHandleW(NULL), &pk);
    if (!hwnd) return FALSE;
    SetForegroundWindow(hwnd);
    while (!pk.done && GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (!pk.ok) return FALSE;
    for (i = 0; i < pl->count; i++) if (pl->chosen[i]) return TRUE;
    return FALSE;
}

/* ------------------------------------------------------------------------
 * ShowGameInviteUI(ForUser) / ProcessPendingGameUI
 * ------------------------------------------------------------------------ */
struct invite_request
{
    char *scid, *template_name, *session;
    GameUICompletionRoutine done;
    void *context;
};

static HANDLE invite_thread;

static DWORD WINAPI invite_thread_proc(void *param)
{
    struct invite_request *req = param;
    struct players pl = { 0 };
    char *reply = NULL, *body = NULL;
    size_t len;
    int status, i, chosen = 0;
    HRESULT hr = S_OK;

    status = server_request("GET", "/uwpshim/players", NULL, &reply);
    if (status != 200)
    {
        uwpshim_log("invite", "your server didn't answer (%d)\n", status);
        MessageBoxW(NULL, L"Your server didn't answer, so nobody could be invited.", L"Invite players",
                    MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
        hr = HRESULT_FROM_WIN32(ERROR_CONNECTION_REFUSED);
        goto done;
    }
    players_parse(&pl, reply);
    if (!pl.count)
    {
        uwpshim_log("invite", "nobody else is online on your server\n");
        MessageBoxW(NULL, L"Nobody else is on your server right now.", L"Invite players",
                    MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
        goto done;
    }
    if (pl.count == 1) pl.chosen[0] = TRUE;          /* (just them: no need to ask) */
    else if (!pick_players(&pl)) goto done;

    len = strlen(req->scid) + strlen(req->template_name) + strlen(req->session) + 8;
    for (i = 0; i < pl.count; i++) if (pl.chosen[i]) len += strlen(pl.xuid[i]) + 1;
    if (!(body = malloc(len))) { hr = E_OUTOFMEMORY; goto done; }
    snprintf(body, len, "%s\n%s\n%s\n", req->scid, req->template_name, req->session);
    for (i = 0; i < pl.count; i++)
        if (pl.chosen[i])
        {
            strcat(body, pl.xuid[i]);
            strcat(body, "\n");
            uwpshim_log("invite", "inviting %ls to %s\n", pl.name[i], req->session);
            chosen++;
        }
    free(reply);
    reply = NULL;
    status = server_request("POST", "/uwpshim/invite", body, &reply);
    if (status != 200)
    {
        uwpshim_log("invite", "your server refused the invite (%d)\n", status);
        hr = E_FAIL;
    }

done:
    if (req->done) req->done(hr, req->context);
    players_free(&pl);
    free(reply); free(body);
    free(req->scid); free(req->template_name); free(req->session); free(req);
    return 0;
}

static HRESULT WINAPI my_ShowGameInviteUI(HSTRING scid, HSTRING template_name, HSTRING session, HSTRING text,
                                          GameUICompletionRoutine done, void *context)
{
    struct invite_request *req;
    HANDLE thread;

    if (!(req = calloc(1, sizeof(*req)))) return E_OUTOFMEMORY;
    req->scid = utf8(hstring_wide(scid));
    req->template_name = utf8(hstring_wide(template_name));
    req->session = utf8(hstring_wide(session));
    req->done = done;
    req->context = context;
    if (!(thread = CreateThread(NULL, 0, invite_thread_proc, req, 0, NULL)))
    {
        free(req->scid); free(req->template_name); free(req->session); free(req);
        return HRESULT_FROM_WIN32(GetLastError());
    }
    EnterCriticalSection(&uwpshim_cs);
    if (invite_thread) CloseHandle(invite_thread);
    invite_thread = thread;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT WINAPI my_ShowGameInviteUIForUser(IInspectable *user, HSTRING scid, HSTRING template_name, HSTRING session,
                                                 HSTRING text, GameUICompletionRoutine done, void *context)
{
    return my_ShowGameInviteUI(scid, template_name, session, text, done, context);
}

static HRESULT WINAPI my_ProcessPendingGameUI(BOOL wait)
{
    HANDLE thread = NULL;

    EnterCriticalSection(&uwpshim_cs);
    if (invite_thread) DuplicateHandle(GetCurrentProcess(), invite_thread, GetCurrentProcess(), &thread, 0, FALSE,
                                       DUPLICATE_SAME_ACCESS);
    LeaveCriticalSection(&uwpshim_cs);
    if (thread)
    {
        if (wait) WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    return S_OK;
}

/* ------------------------------------------------------------------------
 * Xbox's other windows the game asks for - add/remove a friend (selecting someone on its Friends
 * page), a player's profile card, the achievements list - which Wine doesn't have either (the
 * game stopped on the first).  Nothing to show for them here: everyone online on your server is
 * on everyone's friends list already.  Each finishes at once, calling the game back from a thread
 * of its own (as Windows does, later) - which ProcessPendingGameUI waits for like an invite's.
 * ------------------------------------------------------------------------ */
struct ui_finish_request
{
    GameUICompletionRoutine done;
    void *context;
};

static DWORD WINAPI ui_finish_proc(void *param)
{
    struct ui_finish_request *req = param;
    if (req->done) req->done(S_OK, req->context);
    free(req);
    return 0;
}

static HRESULT ui_finish(GameUICompletionRoutine done, void *context)
{
    struct ui_finish_request *req;
    HANDLE thread;

    if (!(req = calloc(1, sizeof(*req)))) return E_OUTOFMEMORY;
    req->done = done;
    req->context = context;
    if (!(thread = CreateThread(NULL, 0, ui_finish_proc, req, 0, NULL)))
    {
        free(req);
        return HRESULT_FROM_WIN32(GetLastError());
    }
    EnterCriticalSection(&uwpshim_cs);
    if (invite_thread) CloseHandle(invite_thread);
    invite_thread = thread;
    LeaveCriticalSection(&uwpshim_cs);
    return S_OK;
}

static HRESULT WINAPI my_ShowChangeFriendRelationshipUI(HSTRING target, GameUICompletionRoutine done, void *context)
{
    uwpshim_log("invite", "the game asked to add or remove player %ls as a friend: everyone online on your server "
                "is on your list already\n", hstring_wide(target));
    return ui_finish(done, context);
}

static HRESULT WINAPI my_ShowChangeFriendRelationshipUIForUser(IInspectable *user, HSTRING target,
                                                               GameUICompletionRoutine done, void *context)
{
    return my_ShowChangeFriendRelationshipUI(target, done, context);
}

static HRESULT WINAPI my_ShowProfileCardUI(HSTRING target, GameUICompletionRoutine done, void *context)
{
    uwpshim_log("invite", "the game asked for player %ls's Xbox profile card: there's none here\n", hstring_wide(target));
    return ui_finish(done, context);
}

static HRESULT WINAPI my_ShowProfileCardUIForUser(IInspectable *user, HSTRING target, GameUICompletionRoutine done,
                                                  void *context)
{
    return my_ShowProfileCardUI(target, done, context);
}

static HRESULT WINAPI my_ShowTitleAchievementsUI(UINT32 title, GameUICompletionRoutine done, void *context)
{
    uwpshim_log("invite", "the game asked for Xbox's achievements window: there's none here\n");
    return ui_finish(done, context);
}

static HRESULT WINAPI my_ShowTitleAchievementsUIForUser(IInspectable *user, UINT32 title, GameUICompletionRoutine done,
                                                        void *context)
{
    return my_ShowTitleAchievementsUI(title, done, context);
}

/* ------------------------------------------------------------------------
 * receiving: invites for this player, from your server
 * ------------------------------------------------------------------------ */
static DWORD WINAPI invites_poll_proc(void *param)
{
    Sleep(10000);
    for (;;)
    {
        char *reply = NULL, *line, *next;
        struct corewindow *window = corewindow_main();

        if (window && sys_xbl_server() && server_request("GET", "/uwpshim/invites", NULL, &reply) == 200 && reply)
        {
            for (line = reply; line && *line; line = next)
            {
                char *f[3] = { 0 };
                WCHAR *who, *uri, question[256];
                int i;

                if ((next = strchr(line, '\n'))) *next++ = 0;
                /* "sender name<TAB>activation address" */
                f[0] = line;
                for (i = 1; i < 2 && f[i - 1]; i++)
                    if ((f[i] = strchr(f[i - 1], '\t'))) *f[i]++ = 0;
                if (!f[1]) continue;
                who = sys_utf8_to_wide(f[0], -1);
                uri = sys_utf8_to_wide(f[1], -1);
                if (who && uri)
                {
                    uwpshim_log("invite", "%ls invited you\n", who);
                    swprintf(question, ARRAY_SIZE(question), L"%ls invited you to their game.\n\nJoin them?", who);
                    if (MessageBoxW(NULL, question, L"Halo Wars 2 invite",
                                    MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES)
                    {
                        HWND game = corewindow_hwnd(window);
                        if (game) SetForegroundWindow(game);
                        uwpshim_activate_protocol(uri);
                    }
                    else uwpshim_log("invite", "declined\n");
                }
                free(who); free(uri);
            }
        }
        free(reply);
        Sleep(window ? POLL_MS : 5000);
    }
    return 0;
}

/* ------------------------------------------------------------------------
 * pointing the game's imports of Xbox's invite window here
 * ------------------------------------------------------------------------ */
static void hook_imports(void)
{
    static const struct { const char *name; void *fn; } hooks[] =
    {
        { "ShowGameInviteUI", (void *)my_ShowGameInviteUI },
        { "ShowGameInviteUIForUser", (void *)my_ShowGameInviteUIForUser },
        { "ProcessPendingGameUI", (void *)my_ProcessPendingGameUI },
        { "ShowChangeFriendRelationshipUI", (void *)my_ShowChangeFriendRelationshipUI },
        { "ShowChangeFriendRelationshipUIForUser", (void *)my_ShowChangeFriendRelationshipUIForUser },
        { "ShowProfileCardUI", (void *)my_ShowProfileCardUI },
        { "ShowProfileCardUIForUser", (void *)my_ShowProfileCardUIForUser },
        { "ShowTitleAchievementsUI", (void *)my_ShowTitleAchievementsUI },
        { "ShowTitleAchievementsUIForUser", (void *)my_ShowTitleAchievementsUIForUser },
    };
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    IMAGE_DATA_DIRECTORY *dir;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    int hooked = 0;

    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); imp->Name; imp++)
    {
        const char *dll = (const char *)(base + imp->Name);
        IMAGE_THUNK_DATA *names, *slots;
        if (_strnicmp(dll, "api-ms-win-gaming-tcui", 22) && _stricmp(dll, "gamingtcui.dll")) continue;
        if (!imp->OriginalFirstThunk) continue;
        names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
        slots = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++)
        {
            IMAGE_IMPORT_BY_NAME *by_name;
            size_t i;
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            by_name = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            for (i = 0; i < ARRAY_SIZE(hooks); i++)
            {
                DWORD old;
                if (strcmp((const char *)by_name->Name, hooks[i].name)) continue;
                if (VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), PAGE_READWRITE, &old))
                {
                    slots->u1.Function = (ULONG_PTR)hooks[i].fn;
                    VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), old, &old);
                    hooked++;
                }
            }
        }
    }
    if (hooked) uwpshim_log("invite", "the game's Xbox windows (invite, friend, profile card, achievements) are the shim's (%d imports)\n", hooked);
}

/* ------------------------------------------------------------------------
 * Halo Wars 2's own log (build 30591): its network and online code - the multiplayer login,
 * Halo Waypoint, the friends list, sessions, the relay - reports through one function
 * (RVA 0x1c7290: logger, category, level, printf format, ...), whose outputs (a file next to the
 * game, a debug console) don't exist here. It's pointed at the shim's log ("uwpshim:game:"
 * lines), only when the bytes there are that function's (any other build or game: left alone).
 * UWPSHIM_GAME_LOG=0 turns it off.
 * ------------------------------------------------------------------------ */
/* (_vsnprintf: msvcrt's, which reads the game's formats as it does: %S, %I64u) */

static void __cdecl game_log(void *logger, unsigned int category, unsigned int level, const char *format, ...)
{
    static char last[512];
    static DWORD last_time;
    static LONG busy;
    char buffer[1024];
    va_list args;
    size_t len;

    if (!format) return;
    va_start(args, format);
    _vsnprintf(buffer, sizeof(buffer) - 1, format, args);
    va_end(args);
    buffer[sizeof(buffer) - 1] = 0;
    len = strlen(buffer);
    while (len && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) buffer[--len] = 0;
    /* (a message repeated within a second: once) */
    if (InterlockedExchange(&busy, 1)) return;
    if (!strncmp(buffer, last, sizeof(last) - 1) && GetTickCount() - last_time < 1000)
    {
        InterlockedExchange(&busy, 0);
        return;
    }
    lstrcpynA(last, buffer, sizeof(last));
    last_time = GetTickCount();
    InterlockedExchange(&busy, 0);
    uwpshim_log("game", "[%u] %s\n", level & 0xff, buffer);
}

static void hook_game_log(void)
{
    static const BYTE expected[] = { 0x4c,0x89,0x4c,0x24,0x20, 0x55, 0x53, 0x56, 0x57, 0x41,0x54, 0x41,0x56, 0x41,0x57 };
    WCHAR exe[MAX_PATH], env[8];
    const WCHAR *name;
    BYTE *target, patch[14] = { 0xff, 0x25, 0, 0, 0, 0 };
    void *fn = (void *)game_log;
    DWORD old;

    if (GetEnvironmentVariableW(L"UWPSHIM_GAME_LOG", env, ARRAY_SIZE(env)) && env[0] == '0') return;
    if (!GetModuleFileNameW(NULL, exe, ARRAY_SIZE(exe))) return;
    name = wcsrchr(exe, '\\') ? wcsrchr(exe, '\\') + 1 : exe;
    if (_wcsicmp(name, L"HaloWars2_WinAppDX12Final.exe")) return;
    target = (BYTE *)GetModuleHandleW(NULL) + 0x1c7290;
    if (memcmp(target, expected, sizeof(expected))) return;
    memcpy(patch + 6, &fn, sizeof(fn));       /* jmp [rip+0] ; the address */
    if (!VirtualProtect(target, sizeof(patch), PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(target, patch, sizeof(patch));
    VirtualProtect(target, sizeof(patch), old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, sizeof(patch));
    uwpshim_log("game", "Halo Wars 2's own log comes here now\n");
}

void uwpshim_invites_start(void)
{
    HANDLE thread;

    hook_game_log();
    hook_imports();
    if ((thread = CreateThread(NULL, 0, invites_poll_proc, NULL, 0, NULL))) CloseHandle(thread);
}
