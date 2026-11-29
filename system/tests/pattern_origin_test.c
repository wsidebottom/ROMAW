/*+===================================================================
  File:      pattern_origin_test.c

  Summary:   Exercises pattern origins and indexed-color pattern transfers.

  Classes:   None.

  Functions: main, nonspecial_rgn_to_special_rgn, syn68k_guest_to_host, syn68k_host_to_guest

  Origin:    Original regression fixture for the Resplendence resource-view crash.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/
#define NDEBUG 1
#include "../../quickdraw/xdblt.c"
#include "../../quickdraw/rawpatblt.c"
#undef main
#undef NDEBUG
#include <assert.h>

#if defined(__MINGW32__)
uint64 ROMlib_offset;
uint32 syn68k_address_mask = 0xffffffff;
unsigned syn68k_host_alias_count;
uint32 syn68k_host_alias_base, syn68k_host_alias_size;
const int ROMlib_log2[9] = {[8] = 3};

void* syn68k_guest_to_host(uint32 address)
{
    return (void*)(uintptr_t)(ROMlib_offset + address);
}

uint32 syn68k_host_to_guest(ptr_sized_uint address)
{
    return address - ROMlib_offset;
}

void nonspecial_rgn_to_special_rgn(const INTEGER* source, INTEGER* destination)
{
    abort();
}

static void check_indexed_pattern_transfer(void)
{
    struct {
        uint32 padding;
        Region region;
        HIDDEN_RgnPtr handle;
        uint8 pixels[4];
    } guest = {0};
    ROMlib_offset = (uintptr_t)&guest;
    guest.region.rgnSize = CWC(10);
    guest.region.rgnBBox = (Rect){0, 0, CWC(1), CWC(4)};
    PP_ASSIGN(guest.handle, &guest.region);
    PixMap dst = {.rowBytes = CWC(4), .bounds = {0, 0, CWC(1), CWC(4)}, .pixelSize = CWC(8)};
    PP_ASSIGN(dst.baseAddr, (Ptr)guest.pixels);
    const Pattern pattern = {0xa0};
    const struct {
        int mode;
        uint8 ink, blank;
    } cases[] = {
        {patCopy, 0xf9, 0x03}, {patOr, 0xf9, 0x86}, {patXor, 0x79, 0x86}, {patBic, 0x03, 0x86},
        {notPatOr, 0x86, 0xf9},
    };
    for (unsigned i = 0; i < NELEM(cases); ++i) {
        memset(guest.pixels, 0x86, sizeof guest.pixels);
        assert(win32_xdblt_pattern_8bpp((RgnHandle)&guest.handle, cases[i].mode, 0, 0, pattern, &dst, 0xf9, 0x03));
        assert(guest.pixels[0] == cases[i].ink && guest.pixels[1] == cases[i].blank);
        assert(guest.pixels[2] == cases[i].ink && guest.pixels[3] == cases[i].blank);
    }
}
#endif

int main(void)
{
    uint32 pixels[8][16];
    for (int top = -3; top <= 3; ++top) {
        memset(pixels, 0xa5, sizeof pixels);
        INTEGER region[] = {CW(top), 1, 7, RGNSTOP, CW(top + 3), RGNSTOP, RGNSTOPX};
        /* Logical row zero is inside the allocation, even when drawing starts
           at a negative logical coordinate. Preserve untouched guard rows. */
        xdblt_dst_baseaddr = &pixels[3 - top][0];
        xdblt_dst_row_bytes = sizeof pixels[0];
        xdblt_log2_bpp = 5;
        xdblt_x_offset = 0;
        xdblt_pattern_value = 0x12345678;
        xdblt_stub_table = xdblt_short_narrow_stubs[XDBLT_COPY];
        xdblt_rgn_start = region;
        xdblt_canon_pattern();
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 16; ++x)
                assert(pixels[y][x] == (y >= 3 && y < 6 && x >= 1 && x < 7 ? 0x12345678 : 0xa5a5a5a5));
    }
#if defined(__MINGW32__)
    check_indexed_pattern_transfer();
#endif
    puts("Pattern blits: negative, zero and positive row origins preserve guards");
    return 0;
}
