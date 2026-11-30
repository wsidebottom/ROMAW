/*+===================================================================
  File:      menuV.c

  Summary:   Implements menu v support for Macintosh Menu Manager operations.

  Classes:   None.

  Functions: No externally linked function definitions.

  Origin:    Existing repository source in executor/src/menus; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1990, 1995 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

/* Forward declarations in MenuMgr.h (DO NOT DELETE THIS LINE) */

#include "rsys/common.h"
#include "QuickDraw.h"
#include "MenuMgr.h"
#include "WindowMgr.h"
#include "ResourceMgr.h"
#include "MemoryMgr.h"

#include "rsys/file.h"
#include "rsys/cquick.h"
#include "rsys/desk.h"
#include "rsys/menu.h"
#include "rsys/wind.h"
#include "rsys/prefs.h"
#include "rsys/vdriver.h"

P1(PUBLIC pascal trap, void, InitProcMenu, INTEGER, mbid)
{
    fprintf(stderr, "trace: InitProcMenu entered mbid=%d MenuList=%p\n", CW(mbid), (void*)MenuList);
    fflush(stderr);
    if (!MenuList)
        InitMenus();

    /* NOTE: even though the docs imply that the low three bits of the
     * mbid should be masked off, Microsoft PowerPoint showed that
     * this is not the case.  They try to get mbid 300, and there is a
     * 300 in the resource file but not a 296, so masking causes the
     * GetResource to fail.  A small test program then confirmed that
     * the bits are not masked off.
     */
    fprintf(stderr, "trace: InitProcMenu GetResource begin\n");
    fflush(stderr);
    HIDDEN_RAW_SET(MBDFHndl_H, RM(GetResource(TICK("MBDF"), mbid)));
    fprintf(stderr, "trace: InitProcMenu GetResource complete MBDFHndl=%p host=%p\n", (void*)MBDFHndl,
            (void*)MR(MBDFHndl));
    fflush(stderr);
    HxX(MENULIST, mufu) = CW(mbid);
    fprintf(stderr, "trace: InitProcMenu MBDFCALL mbInit begin\n");
    fflush(stderr);
    MBDFCALL(mbInit, 0, 0L);
    fprintf(stderr, "trace: InitProcMenu MBDFCALL mbInit complete\n");
    fflush(stderr);
}

P0(PUBLIC pascal trap, LONGINT, MenuChoice)
{
    return Cx(MenuDisable);
}

P3(PUBLIC pascal trap, void, GetItemCmd, MenuHandle, mh, INTEGER, item, CHAR*, cmdp)
{
    mextp mep;

    if ((mep = ROMlib_mitemtop(mh, item, (StringPtr*)0)))
        *cmdp = CW((unsigned short)(unsigned char)mep->mkeyeq);
}

P3(PUBLIC pascal trap, void, SetItemCmd, MenuHandle, mh, INTEGER, item, CHAR, cmd)
{
    mextp mep;

    if ((mep = ROMlib_mitemtop(mh, item, (StringPtr*)0))) {
        mep->mkeyeq = cmd;
        CalcMenuSize(mh);
    }
}

P4(PUBLIC pascal trap, LONGINT, PopUpMenuSelect, MenuHandle, mh, INTEGER, top, INTEGER, left, INTEGER, item)
{
    Point p;
    Rect saver;
    INTEGER tempi;
    LONGINT where;
    RgnHandle saveclip;
    int count;

    /*
     * The following call to ROMlib_destroy_blocks is only here because
     * CompuServe Information Manager creates code on the fly right before
     * calling PopUpMenuSelect.  How does this work on a Quadra?  I suspect
     * that the particular code in question isn't hit if color QuickDraw is
     * present (they call Gestalt for "qd  " before doing this goofy stuff).
     */
    if (ROMlib_flushoften)
        ROMlib_destroy_blocks(0, ~0, TRUE); /* For CIM 2.1.4 */
    p.h = top;                              /* MacWriteII seems to use these in this fashion */
    p.v = left;

    /* ### what to do if `mh' is empty -- is this correct? */
    count = CountMItems(mh);

    /* if item is zero, it means no menu item was previously selected,
       and a `default' should be chosen */
    if (!item)
        item = 1;
    else if (item > count) {
        warning_unexpected("menu item exceeds number of items in menu");
        item = count;
    }

    tempi = item;
    THEPORT_SAVE_EXCURSION(MR(wmgr_port), {
        tempi = CW(tempi);
        MENUCALL(mPopUpRect, mh, &saver, p, &tempi);
        if (ROMlib_desk_host_active) {
            /* Even a custom MDEF may keep its selected row under the pointer
               by scrolling off earlier entries. Fit short hosted menus in full. */
            int height = Hx(mh, menuHeight);
            int bottom = vdriver_height - 2;
            int top_limit = CW(MBarHeight);
            if (height > 0 && height <= bottom - top_limit) {
                int top = MIN(MAX(CW(tempi), top_limit), bottom - height);
                saver.top = tempi = CW(top);
                saver.bottom = CW(top + height);
            }
        }
        TopMenuItem = tempi;
        where = ROMlib_mentosix(Hx(mh, menuID));

        MBDFCALL(mbSave, where, (intptr_t)&saver);

        FIELD_ASSIGN_RAW(saveclip, PORT_CLIP_REGION_X(thePort)); /* ick */
        FIELD_ASSIGN_RAW(PORT_CLIP_REGION_X(thePort), RM(NewRgn()));
        RectRgn(PORT_CLIP_REGION(thePort), &saver);
        MENUCALL(mDrawMsg, mh, &saver, p, (INTEGER*)0);
        DisposeRgn(PORT_CLIP_REGION(thePort));
        FIELD_ASSIGN_RAW(PORT_CLIP_REGION_X(thePort), saveclip);
        MBDFCALL(mbSaveAlt, 0, where);
    });
    return ROMlib_menuhelper(mh, &saver, where, TRUE, 1);
}
