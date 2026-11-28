/* uwpshim - Halo Wars 2: a flaw in how the game keeps its relay encryption keys, mended.
 *
 * The game keeps one AES key per relay address (its KeyStore, by ip:port). When it leaves a
 * party it removes that address's key, then sends one last packet there anyway; encrypt_data,
 * finding no key, makes an empty entry for the address on its way to failing - and from then on
 * that empty entry is what it finds: the next party's key (the "default key", taken up for an
 * address not in the store) is never used, and every packet to that address fails
 * ("KeyStore::encrypt_data() Encryption failed [UNKNOWN]"). Not even Multiplayer's own reset
 * clears it: the game resets the store first and sends its last packet after. With 343's relays
 * every party was somewhere new, so it never showed; with your own server, leaving a squad and
 * joining it again (or anything else back on the same relay port) could never connect.
 *
 * Mended in the game's code - build 30591 only, checked byte for byte, and only in an executable
 * section: an address not in the store now fails at once, as before, but without leaving the
 * empty entry. Five bytes: a jump to the failure the game already had.
 */

#include "uwpshim_private.h"

#define KS_SITE  0x1d63bfu      /* RVA: encrypt_data's second look-up of the address */
#define KS_PATCH 0x1d63cau      /* RVA: "not in the store": the empty entry made (lea rax, [rsp+0x88] ...) */
#define KS_FAIL  0x1d6494u      /* RVA: the game's own "Encryption failed [UNKNOWN]" */

static const BYTE ks_site[] =   /* cmp rbx, rax; je +6; cmp rdi, [rbx+0x20]; jae ...; lea rax, [rsp+0x88];
                                   mov [rsp+0x80], rax; lea r8, [rsp+0x80]; mov rcx, r14; call (map insert) */
{
    0x48, 0x3b, 0xd8, 0x74, 0x06, 0x48, 0x3b, 0x7b, 0x20, 0x73, 0x4c, 0x48, 0x8d, 0x84, 0x24, 0x88,
    0x00, 0x00, 0x00, 0x48, 0x89, 0x84, 0x24, 0x80, 0x00, 0x00, 0x00, 0x4c, 0x8d, 0x84, 0x24, 0x80,
    0x00, 0x00, 0x00, 0x49, 0x8b, 0xce, 0xe8, 0xe6, 0x86, 0x01, 0x00,
};
static const BYTE ks_fail[] =   /* mov rdi, [rsp+0x88]; mov [rsp+0x20], rdi; lea r9, ["...Encryption failed [UNKNOWN]..."] */
{
    0x48, 0x8b, 0xbc, 0x24, 0x88, 0x00, 0x00, 0x00, 0x48, 0x89, 0x7c, 0x24, 0x20, 0x4c, 0x8d, 0x0d,
    0x48, 0x19, 0xcf, 0x01,
};
static const BYTE ks_jump[] =   /* jmp KS_FAIL (KS_FAIL - (KS_PATCH + 5) = 0xc5); nop; nop; nop */
{
    0xe9, 0xc5, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90,
};

/* [rva, rva + len) inside one executable section of the image at BASE */
static BOOL ks_in_code(BYTE *base, DWORD rva, DWORD len)
{
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    WORD i;

    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++)
        if ((sec->Characteristics & IMAGE_SCN_MEM_EXECUTE) && rva >= sec->VirtualAddress
            && rva + len <= sec->VirtualAddress + sec->Misc.VirtualSize)
            return TRUE;
    return FALSE;
}

/* 1 mended, 2 already, 0 not this game (or not this build), -1 couldn't write */
int uwpshim_keystore_patch(BYTE *base)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    DWORD old;

    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) return 0;
    if (!ks_in_code(base, KS_SITE, sizeof(ks_site)) || !ks_in_code(base, KS_FAIL, sizeof(ks_fail))) return 0;
    if (!memcmp(base + KS_PATCH, ks_jump, sizeof(ks_jump))) return 2;
    if (memcmp(base + KS_SITE, ks_site, sizeof(ks_site)) || memcmp(base + KS_FAIL, ks_fail, sizeof(ks_fail))) return 0;
    if (!VirtualProtect(base + KS_PATCH, sizeof(ks_jump), PAGE_EXECUTE_READWRITE, &old)) return -1;
    memcpy(base + KS_PATCH, ks_jump, sizeof(ks_jump));
    VirtualProtect(base + KS_PATCH, sizeof(ks_jump), old, &old);
    FlushInstructionCache(GetCurrentProcess(), base + KS_PATCH, sizeof(ks_jump));
    return 1;
}

/* From DllMain, before the game runs: its main program, if it's Halo Wars 2 build 30591 */
void uwpshim_keystore_start(void)
{
    int ret = uwpshim_keystore_patch((BYTE *)GetModuleHandleW(NULL));

    if (ret == 1)
        uwpshim_log("net", "Halo Wars 2's relay keys mended: an address it leaves no longer stays broken "
                    "(a squad left can be joined again)\n");
    else if (ret < 0)
        uwpshim_log("net", "Halo Wars 2's relay keys couldn't be mended (%lu)\n", GetLastError());
}
