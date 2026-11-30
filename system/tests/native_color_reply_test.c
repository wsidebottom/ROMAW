/*+===================================================================
  File:      native_color_reply_test.c

  Summary:   Verify Toolbox GetColor marshaling and exact cancellation through the host dialog interface.

  Classes:   None.

  Functions: host_color_dialog, ROMlib_color_picker_custom_colors, main.

  Origin:    ROMAW native color-dialog regression fixture.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/

#include "../../quickdraw/qColorPicker.c"
#undef main
#include <assert.h>

static int response;
static unsigned expected_length, palette_saves;

int ROMlib_color_picker_custom_colors(unsigned short colors[16][3], int save)
{
    if (save) {
        assert(colors[15][0] == 0xaaaa && colors[15][1] == 0xbbbb && colors[15][2] == 0xcccc);
        ++palette_saves;
    }
    else {
        colors[15][0] = 0x1111;
        colors[15][1] = 0x2222;
        colors[15][2] = 0x3333;
    }
    return 1;
}

int host_color_dialog(const char* title, unsigned short components[3], unsigned short custom[16][3])
{
    assert(strlen(title) == expected_length);
    for (unsigned i = 0; i < expected_length; ++i)
        assert((unsigned char)title[i] == 0x8e);
    assert(components[0] == 0x1234 && components[1] == 0x80ab && components[2] == 0xffff);
    assert(custom[15][0] == 0x1111 && custom[15][1] == 0x2222 && custom[15][2] == 0x3333);
    custom[15][0] = 0xaaaa;
    custom[15][1] = 0xbbbb;
    custom[15][2] = 0xcccc;
    components[0] = 0;
    components[1] = 0x8181;
    components[2] = 0xffff;
    return response;
}

int main(void)
{
    Point where = {0};
    Str255 prompt;
    memset(prompt, 0x8e, sizeof prompt);
    for (expected_length = 0; expected_length <= 255; expected_length += 255) {
        prompt[0] = expected_length;
        for (response = -1; response <= 1; ++response) {
            for (int alias = 0; alias < 2; ++alias) {
                RGBColor input = {CW(0x1234), CW(0x80ab), CW(0xffff)};
                const RGBColor original = input;
                RGBColor output = {0};
                RGBColor* result = alias ? &input : &output;
                assert(C_GetColor(where, prompt, &input, result) == (response == 1));
                if (response == 1)
                    assert(CW(result->red) == 0 && CW(result->green) == 0x8181 && CW(result->blue) == 0xffff);
                else
                    assert(!memcmp(result, &original, sizeof original));
                if (!alias)
                    assert(!memcmp(&input, &original, sizeof original));
            }
        }
    }
    assert(palette_saves == 8);
    puts(
        "Native GetColor: 16-bit endian conversion, prompt bounds, accepted/cancelled/failed and aliased replies passed");
    return 0;
}
