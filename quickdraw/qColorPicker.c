/*+===================================================================
  File:      qColorPicker.c

  Summary:   Implements Macintosh GetColor using the Windows common color dialog on the Windows host.

  Classes:   None.

  Functions: C_GetColor

  Origin:    Existing repository source in executor/src/quickdraw; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1995, 1996 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#include "rsys/common.h"

#include "QuickDraw.h"
#include "CQuickDraw.h"
#include "FileMgr.h"
#include "rsys/system_resources.h"
#include "rsys/hostdialog.h"

P4(PUBLIC pascal trap, BOOLEAN, GetColor, Point, where, Str255, prompt, RGBColor*, in_color, RGBColor*, out_color)
{
    unsigned short components[3] = {CW(in_color->red), CW(in_color->green), CW(in_color->blue)};
    unsigned short custom[16][3] = {{0}}, original[16][3];
    int save_custom = ROMlib_color_picker_custom_colors(custom, 0);
    memcpy(original, custom, sizeof custom);
    char title[256];
    unsigned length = prompt ? prompt[0] : 0;
    memcpy(title, prompt ? (const char*)prompt + 1 : "", length);
    title[length] = 0;

    /* Windows positions the owned dialog. Cancellation retains all 16 input bits. */
    (void)where;
    *out_color = *in_color;
    int result = host_color_dialog(title, components, custom);
    if (result >= 0 && save_custom && memcmp(original, custom, sizeof custom))
        ROMlib_color_picker_custom_colors(custom, 1);
    if (result != 1)
        return FALSE;
    out_color->red = CW(components[0]);
    out_color->green = CW(components[1]);
    out_color->blue = CW(components[2]);
    return TRUE;
}
