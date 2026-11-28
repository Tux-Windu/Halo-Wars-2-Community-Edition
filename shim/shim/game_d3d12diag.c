/* uwpshim - the game's DirectX 12 device request, written down (a diagnostic).
 *
 * Halo Wars 2 says "Graphics Card '...' is below minimum spec. - Does not support DirectX 12" and
 * quits when D3D12CreateDevice fails - as it did under Wine on an NVIDIA computer, until its huge
 * address-space reservations were put at the top (early/bigreserve.c). So the game's own call is
 * caught (its import of d3d12.dll's D3D12CreateDevice, by name or by ordinal 101 as Halo Wars 2
 * has it) and written to the log: the adapter it passes, the feature level, the answer - and when
 * it fails, how the address space stands (reserved, committed, free, the largest free stretch).
 * Nothing is changed: the game gets the answer it got.
 */

#define COBJMACROS
#include "uwpshim_private.h"
#include <dxgi.h>
#include <d3d12.h>

typedef HRESULT (WINAPI *create_device_fn)(IUnknown *adapter, D3D_FEATURE_LEVEL level, REFIID riid, void **device);
static create_device_fn real_create_device;

static const IID IID_IDXGIAdapter_ = { 0x2411e7e1, 0x12ac, 0x4ccf, { 0xbd,0x14, 0x97,0x98,0xe8,0x53,0x4d,0xc0 } };

static void describe_adapter(IUnknown *adapter, char *out, size_t cap)
{
    IDXGIAdapter *dxgi = NULL;
    DXGI_ADAPTER_DESC desc;

    if (!adapter) { snprintf(out, cap, "the default adapter"); return; }
    if (FAILED(IUnknown_QueryInterface(adapter, &IID_IDXGIAdapter_, (void **)&dxgi)) || !dxgi)
    {
        snprintf(out, cap, "adapter %p (not an IDXGIAdapter)", (void *)adapter);
        return;
    }
    if (SUCCEEDED(IDXGIAdapter_GetDesc(dxgi, &desc)))
        snprintf(out, cap, "'%ls' (vendor %04x, device %04x, %llu MB dedicated)", desc.Description,
                 desc.VendorId, desc.DeviceId, (unsigned long long)(desc.DedicatedVideoMemory >> 20));
    else
        snprintf(out, cap, "adapter %p (no description)", (void *)adapter);
    IDXGIAdapter_Release(dxgi);
}

/* the process's address space, summed up: what a driver would find when it wants room */
static void log_address_space(void)
{
    MEMORY_BASIC_INFORMATION mbi;
    BYTE *p = (BYTE *)0x10000, *end = (BYTE *)0x7ffffffe0000;
    UINT64 reserved = 0, committed = 0, free_total = 0, largest_free = 0;
    unsigned long regions = 0;

    while (p < end && VirtualQuery(p, &mbi, sizeof(mbi)) == sizeof(mbi))
    {
        UINT64 size = mbi.RegionSize;
        if (!size) break;
        regions++;
        if (mbi.State == MEM_FREE) { free_total += size; if (size > largest_free) largest_free = size; }
        else if (mbi.State == MEM_RESERVE) reserved += size;
        else if (mbi.State == MEM_COMMIT) committed += size;
        p = (BYTE *)mbi.BaseAddress + size;
    }
    uwpshim_log("d3d12", "  address space: %llu GB reserved, %llu MB committed, %llu GB free (largest free stretch %llu GB), "
                "%lu regions\n", (unsigned long long)(reserved >> 30), (unsigned long long)(committed >> 20),
                (unsigned long long)(free_total >> 30), (unsigned long long)(largest_free >> 30), regions);
}

static HRESULT WINAPI diag_D3D12CreateDevice(IUnknown *adapter, D3D_FEATURE_LEVEL level, REFIID riid, void **device)
{
    char desc[256];
    HRESULT hr = real_create_device(adapter, level, riid, device);

    describe_adapter(adapter, desc, sizeof(desc));
    uwpshim_log("d3d12", "the game's D3D12CreateDevice: %s, feature level %#x, %s -> %#lx%s\n", desc, (unsigned)level,
                device ? "for a device" : "a check only", (unsigned long)hr, SUCCEEDED(hr) ? " (works)" : " (FAILED)");
    if (SUCCEEDED(hr)) return hr;

    log_address_space();
    return hr;
}

/* the main program's import of D3D12CreateDevice (by name, or ordinal 101) pointed here */
void uwpshim_d3d12diag_start(void)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    IMAGE_DATA_DIRECTORY *dir;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    HMODULE d3d12;
    FARPROC real;

    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    if (!(d3d12 = GetModuleHandleW(L"d3d12.dll")) || !(real = GetProcAddress(d3d12, "D3D12CreateDevice"))) return;
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); imp->Name; imp++)
    {
        IMAGE_THUNK_DATA *slot;
        if (_stricmp((const char *)(base + imp->Name), "d3d12.dll") || !imp->FirstThunk) continue;
        for (slot = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk); slot->u1.Function; slot++)
        {
            DWORD old;
            if (slot->u1.Function != (ULONG_PTR)real) continue;
            if (!VirtualProtect(&slot->u1.Function, sizeof(slot->u1.Function), PAGE_READWRITE, &old)) return;
            real_create_device = (create_device_fn)(void *)real;
            slot->u1.Function = (ULONG_PTR)diag_D3D12CreateDevice;
            VirtualProtect(&slot->u1.Function, sizeof(slot->u1.Function), old, &old);
            uwpshim_log("d3d12", "watching the game's D3D12CreateDevice (what it asks for, and why it fails if it does)\n");
            return;
        }
    }
}
