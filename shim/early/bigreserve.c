/*
 * bigreserve.c - the game's huge address-space reservations, put at the top (under Wine).
 *
 * Halo Wars 2 reserves about 2 TB of address space as it starts (VirtualAllocFromApp, MEM_RESERVE:
 * two of 1 TB, and some of a few GB) - room it holds, not memory it uses. Under Wine on an NVIDIA
 * computer its DirectX 12 device then couldn't be made: the game said "below minimum spec - does
 * not support DirectX 12" and quit (vkd3d-proton: vkCreateDevice -> VK_ERROR_INITIALIZATION_FAILED),
 * while a small program asking the same of the same card worked. With these reservations made
 * top-down instead (MEM_TOP_DOWN) the device is made and the game runs: where Wine put them
 * otherwise left NVIDIA's driver without the room it needs for a device. (AMD's needs far less:
 * the game ran there either way.) Windows lets any program reserve top-down, and the game can't
 * tell the difference.
 *
 * So each reservation of 1 GB or more that leaves the place to Windows (no address asked for) is
 * made top-down; the first are written to the log, with where they went. Only under Wine, and only
 * the main program's own import of VirtualAllocFromApp / VirtualAlloc. UWPSHIM_TOPDOWN=0 turns it
 * off.
 */
#include <windows.h>
#include "early.h"

#define BIG ((SIZE_T)1 << 30)        /* 1 GB */
#define LOG_FIRST 12

typedef PVOID (WINAPI *alloc_app_fn)(PVOID, SIZE_T, ULONG, ULONG);
typedef LPVOID (WINAPI *alloc_fn)(LPVOID, SIZE_T, DWORD, DWORD);
static alloc_app_fn real_alloc_app;
static alloc_fn real_alloc;
static volatile LONG logged;
static volatile LONG64 moved_bytes;

static void note(PVOID p, SIZE_T size)
{
    LONG n = InterlockedIncrement(&logged);
    InterlockedAdd64(&moved_bytes, (LONG64)size);
    if (n <= LOG_FIRST)
        ui_log("topdown: the game reserves %u MB: put at the top of the address space (%p)", (UINT32)(size >> 20), p);
    else if (n == LOG_FIRST + 1)
        ui_log("topdown: (the reservations after these aren't logged one by one)");
}

static PVOID WINAPI hook_VirtualAllocFromApp(PVOID addr, SIZE_T size, ULONG type, ULONG prot)
{
    PVOID p;
    if (addr || !(type & MEM_RESERVE) || size < BIG) return real_alloc_app(addr, size, type, prot);
    p = real_alloc_app(addr, size, type | MEM_TOP_DOWN, prot);
    if (!p) return real_alloc_app(addr, size, type, prot);   /* (top-down refused: as it asked) */
    note(p, size);
    return p;
}

static LPVOID WINAPI hook_VirtualAlloc(LPVOID addr, SIZE_T size, DWORD type, DWORD prot)
{
    LPVOID p;
    if (addr || !(type & MEM_RESERVE) || size < BIG) return real_alloc(addr, size, type, prot);
    p = real_alloc(addr, size, type | MEM_TOP_DOWN, prot);
    if (!p) return real_alloc(addr, size, type, prot);
    note(p, size);
    return p;
}

static BOOL set_slot(ULONG_PTR *slot, void *value)
{
    DWORD old;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) return FALSE;
    *(volatile ULONG_PTR *)slot = (ULONG_PTR)value;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    return TRUE;
}

/* from DllMain: the main program's imports of the two pointed here */
void ui_bigreserve_start(void)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS64 *nt;
    IMAGE_DATA_DIRECTORY *dir;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll"), kernel32 = GetModuleHandleW(L"kernel32.dll");
    void *app_k = NULL, *app_b = NULL, *va_k = NULL, *va_b = NULL;
    WCHAR env[8];
    UINT32 slots = 0;

    if (!ui_is_wine()) return;
    if (GetEnvironmentVariableW(L"UWPSHIM_TOPDOWN", env, 8) && env[0] == '0')
    {
        ui_log("topdown: UWPSHIM_TOPDOWN=0: the game's reservations go where Wine puts them");
        return;
    }
    if (kernelbase) { app_b = (void *)GetProcAddress(kernelbase, "VirtualAllocFromApp"); va_b = (void *)GetProcAddress(kernelbase, "VirtualAlloc"); }
    if (kernel32) { app_k = (void *)GetProcAddress(kernel32, "VirtualAllocFromApp"); va_k = (void *)GetProcAddress(kernel32, "VirtualAlloc"); }
    real_alloc_app = (alloc_app_fn)(app_b ? app_b : app_k);
    real_alloc = (alloc_fn)(va_b ? va_b : va_k);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return;
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); imp->Name; imp++)
    {
        IMAGE_THUNK_DATA64 *slot;
        if (!imp->FirstThunk) continue;
        for (slot = (IMAGE_THUNK_DATA64 *)(base + imp->FirstThunk); slot->u1.Function; slot++)
        {
            void *v = (void *)(ULONG_PTR)slot->u1.Function;
            if (real_alloc_app && (v == app_b || v == app_k) && set_slot((ULONG_PTR *)&slot->u1.Function, (void *)hook_VirtualAllocFromApp))
                slots++;
            else if (real_alloc && (v == va_b || v == va_k) && set_slot((ULONG_PTR *)&slot->u1.Function, (void *)hook_VirtualAlloc))
                slots++;
        }
    }
    if (slots) ui_log("topdown: the game's reservations of 1 GB or more go to the top of the address space (%u import(s))", slots);
}
