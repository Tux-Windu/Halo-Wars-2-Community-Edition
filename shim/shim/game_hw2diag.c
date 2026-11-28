/* uwpshim - Halo Wars 2: why a custom match won't start (a diagnostic - build 30591 only).
 *
 * When the squad leader presses Start, the game checks that its squad is ready (MPHub's
 * try_start_custom_game asks the party) and, when it isn't, says only "Could not start the game"
 * - the check has a dozen reasons and logs none of them. This logs what it answered and what it
 * looked at: the match settings and every squad member's record. Nothing is changed: the game's
 * own check runs, and its answer goes back to the game as it was.
 *
 * The one call, in try_start_custom_game, is pointed at a small jump placed next to the game
 * (a call there can only reach 2 GB): from there to diag_check here, which calls the real check.
 */

#include "uwpshim_private.h"

#define DIAG_SITE   0x9231c9u   /* RVA: mov r8b, 1; mov edx, edi; mov rcx, rsi; call <check>; mov ebx, eax; cmp eax, 7 */
#define DIAG_CALL   0x9231d1u   /* RVA: that call */
#define DIAG_CHECK  0x2bf6c0u   /* RVA: the party's readiness check */

static const BYTE diag_site[] =
{
    0x41, 0xb0, 0x01, 0x8b, 0xd7, 0x48, 0x8b, 0xce, 0xe8, 0xea, 0xc4, 0x99, 0xff, 0x8b, 0xd8, 0x83, 0xf8, 0x07,
};
static const BYTE diag_check_start[] =
{
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x40, 0x44, 0x8b, 0x99, 0xbc, 0x07, 0x00,
};

typedef int (*check_fn)(BYTE *party, int what, unsigned char flag);
static check_fn real_check;

static void diag_hex(char *out, size_t cap, const BYTE *p, size_t n)
{
    size_t i;
    for (i = 0; i < n && i * 2 + 3 < cap; i++) snprintf(out + i * 2, 3, "%02x", p[i]);
}

static int diag_check(BYTE *party, int what, unsigned char flag)
{
    int ret = real_check(party, what, flag);
    BYTE *member = *(BYTE **)(party + 0x4f0), *end = *(BYTE **)(party + 0x4f8);
    char hex[0x100 * 2 + 4];
    int i;

    uwpshim_log("hw2", "the squad's readiness check (for Start): %d%s [what %d, flag %u, party+7bc %lu]\n", ret,
                ret == 0 ? " (ready)" : " (not ready)", what, flag, (unsigned long)*(DWORD *)(party + 0x7bc));
    diag_hex(hex, sizeof(hex), party + 0x310, 0x48);
    uwpshim_log("hw2", "  settings 310: %s\n", hex);
    diag_hex(hex, sizeof(hex), party + 0x358, 0x48);
    uwpshim_log("hw2", "  settings 358: %s\n", hex);
    for (i = 0; member && member < end && i < 8; member += 0xe0, i++)
    {
        uwpshim_log("hw2", "  member %d: xuid %llu, state %u, team %lu, flags %02x, c5 %02x, c6 %02x\n", i,
                    (unsigned long long)*(UINT64 *)(member + 0xd0), member[0xbd], (unsigned long)*(DWORD *)(member + 0xb8),
                    member[0xc3], member[0xc5], member[0xc6]);
        diag_hex(hex, sizeof(hex), member, 0x70);
        uwpshim_log("hw2", "    00: %s\n", hex);
        diag_hex(hex, sizeof(hex), member + 0x70, 0x70);
        uwpshim_log("hw2", "    70: %s\n", hex);
    }
    return ret;
}

/* a page within reach of a call from the game's code (below it, in 64 KB steps) */
static BYTE *diag_alloc_near(BYTE *base)
{
    ULONG_PTR k;
    for (k = 1; k < 0x7000; k++)
    {
        BYTE *want = base - k * 0x10000, *got;
        if ((ULONG_PTR)want < 0x10000 || want > base) break;
        if ((got = VirtualAlloc(want, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) return got;
    }
    return NULL;
}

/* 1 in place, 0 not this game or build, -1 couldn't */
int uwpshim_hw2diag_patch(BYTE *base)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    BYTE *stub, *site;
    LONG_PTR rel;
    INT32 rel32;
    DWORD old;

    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) return 0;
    if (nt->OptionalHeader.SizeOfImage < DIAG_SITE + sizeof(diag_site) + 0x1000) return 0;
    {
        IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
        WORD i;
        BOOL in = FALSE;
        for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++)
            if ((sec->Characteristics & IMAGE_SCN_MEM_EXECUTE) && DIAG_CHECK >= sec->VirtualAddress
                && DIAG_SITE + sizeof(diag_site) <= sec->VirtualAddress + sec->Misc.VirtualSize)
                in = TRUE;
        if (!in) return 0;
    }
    if (memcmp(base + DIAG_SITE, diag_site, sizeof(diag_site))
        || memcmp(base + DIAG_CHECK, diag_check_start, sizeof(diag_check_start)))
        return 0;
    if (!(stub = diag_alloc_near(base))) return -1;
    stub[0] = 0xff; stub[1] = 0x25; stub[2] = stub[3] = stub[4] = stub[5] = 0;      /* jmp [rip+0] */
    *(void **)(stub + 6) = (void *)diag_check;
    FlushInstructionCache(GetCurrentProcess(), stub, 14);
    rel = stub - (base + DIAG_CALL + 5);
    if (rel != (INT32)rel) return -1;
    rel32 = (INT32)rel;
    real_check = (check_fn)(base + DIAG_CHECK);
    site = base + DIAG_CALL + 1;
    if (!VirtualProtect(site, 4, PAGE_EXECUTE_READWRITE, &old)) return -1;
    memcpy(site, &rel32, 4);
    VirtualProtect(site, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 4);
    return 1;
}

#ifdef UWPSHIM_DIAG_TEST
void uwpshim_hw2diag_test_set_check(check_fn fn) { real_check = fn; }
#endif

void uwpshim_hw2diag_start(void)
{
    int ret = uwpshim_hw2diag_patch((BYTE *)GetModuleHandleW(NULL));
    if (ret == 1) uwpshim_log("hw2", "watching the squad's readiness check (why a match won't start)\n");
    else if (ret < 0) uwpshim_log("hw2", "couldn't watch the squad's readiness check (%lu)\n", GetLastError());
}
