/* uwpshim - two copies of a game on one computer, each with its own relay port.
 *
 * Halo Wars 2's connection to its relay (BXUDPSocket) binds UDP port 13530, without sharing it.
 * A second copy on the same computer - a second player entry, for trying multiplayer alone -
 * then can't bind at all ("connectToServer - mRelayClient->join failed") and never reaches the
 * relay. The relay only answers whatever address a game's packets come from, so the port itself
 * doesn't matter: when 13530 is taken, the bind is made again with another port.
 *
 * The same other port each time, as far as it can be: when its socket fails the game makes a new
 * one and carries on the same relay connection - on Windows from 13530 again, so the relay sees
 * nothing change. A new random port looked like a stranger to the relay instead (Player 2 cut off
 * from the squad as the match was started: "Could not start the game").
 *
 * Only that case is touched (the game's own import of bind, port 13530, address already in
 * use); every other bind is passed on as it is.
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include "uwpshim_private.h"

#define RELAY_LOCAL_PORT 13530

typedef int (WSAAPI *bind_fn)(SOCKET, const struct sockaddr *, int);
static bind_fn real_bind;
static LONG last_port;          /* the other port the last time: tried first */

static int WSAAPI my_bind(SOCKET s, const struct sockaddr *addr, int len)
{
    int ret = real_bind(s, addr, len);

    if (ret == SOCKET_ERROR && WSAGetLastError() == WSAEADDRINUSE && addr && len >= (int)sizeof(struct sockaddr_in)
        && addr->sa_family == AF_INET && ntohs(((const struct sockaddr_in *)addr)->sin_port) == RELAY_LOCAL_PORT)
    {
        struct sockaddr_in any = *(const struct sockaddr_in *)addr, got;
        int got_len = sizeof(got);
        LONG again = InterlockedCompareExchange(&last_port, 0, 0);

        ret = SOCKET_ERROR;
        if (again)
        {
            any.sin_port = htons((u_short)again);
            ret = real_bind(s, (const struct sockaddr *)&any, sizeof(any));
        }
        if (ret == SOCKET_ERROR)
        {
            any.sin_port = 0;
            ret = real_bind(s, (const struct sockaddr *)&any, sizeof(any));
        }
        if (ret == SOCKET_ERROR)
            uwpshim_log("net", "UDP port %d is taken (another copy of the game on this computer?), and so was "
                        "every other\n", RELAY_LOCAL_PORT);
        else
        {
            int port = getsockname(s, (struct sockaddr *)&got, &got_len) ? 0 : ntohs(got.sin_port);
            if (port) InterlockedExchange(&last_port, port);
            uwpshim_log("net", "UDP port %d is taken (another copy of the game on this computer?): this one's relay "
                        "connection uses %d%s\n", RELAY_LOCAL_PORT, port, port && port == again ? ", as before" : "");
            WSASetLastError(0);
        }
    }
    return ret;
}

/* The main program's import of ws2_32's bind (by name, or by ordinal 2) pointed at my_bind */
void uwpshim_relayport_start(void)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    IMAGE_DATA_DIRECTORY *dir;
    IMAGE_IMPORT_DESCRIPTOR *imp;

    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); imp->Name; imp++)
    {
        IMAGE_THUNK_DATA *names, *slots;
        if (_stricmp((const char *)(base + imp->Name), "ws2_32.dll") || !imp->OriginalFirstThunk) continue;
        names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
        slots = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++)
        {
            BOOL is_bind;
            DWORD old;
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) is_bind = IMAGE_ORDINAL(names->u1.Ordinal) == 2;
            else is_bind = !strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name, "bind");
            if (!is_bind) continue;
            if (!VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), PAGE_READWRITE, &old)) continue;
            real_bind = (bind_fn)slots->u1.Function;
            slots->u1.Function = (ULONG_PTR)my_bind;
            VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), old, &old);
            return;
        }
    }
}
