/*+===================================================================
  File:      qStdPic.c

  Summary:   Implements q std pic support for Macintosh QuickDraw graphics.

  Classes:   None.

  Functions: No externally linked function definitions.

  Origin:    Existing repository source in executor/src/quickdraw; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1986-1996 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

/* Forward declarations in QuickDraw.h (DO NOT DELETE THIS LINE) */

#include "rsys/common.h"
#include "QuickDraw.h"
#include "MemoryMgr.h"
#include "OSUtil.h"

#include "rsys/cquick.h"
#include "rsys/picture.h"
#include "rsys/print.h"
#include "rsys/text.h"

P3(PUBLIC pascal trap, void, StdComment, INTEGER, kind, INTEGER, size, Handle, hand)
{
    SignedByte state;
    INTEGER swappedsize;

    switch (kind) {
    case textbegin:
        disable_stdtext();
        break;
    case textend:
        enable_stdtext();
        break;
    }

    kind = CW(kind);
    if (size) {
        PICSAVEBEGIN(OP_LongComment);
        PICWRITE(&kind, sizeof(kind));
        swappedsize = CW(size);
        PICWRITE(&swappedsize, sizeof(swappedsize));
        state = HGetState(hand);
        HLock(hand);
        PICWRITE(STARH(hand), size);
        if (size & 1)
            PICWRITE("", 1);
        HSetState(hand, state);
        PICSAVEEND;
    }
    else {
        PICSAVEBEGIN(OP_ShortComment);
        PICWRITE(&kind, sizeof(kind));
        PICSAVEEND;
    }
}

P2(PUBLIC pascal trap, void, StdGetPic, Ptr, dp, INTEGER, bc) /* TODO */
{
    warning_unimplemented(NULL_STRING);
}

P2(PUBLIC pascal trap, void, StdPutPic, Ptr, sp, INTEGER, bc)
{
    piccachehand pch;
    PicHandle ph;
    LONGINT oldhowfar, newhowfar;
    Size newsize;

    pch = (piccachehand)PORT_PIC_SAVE(thePort);

    if (pch) {
        if (Hx(pch, picsize) < 0) {
            MemErr = CWC(memFullErr);
            return;
        }
        oldhowfar = Hx(pch, pichowfar);
        ph = HxP(pch, pichandle);
        newhowfar = oldhowfar + bc;
        if (newhowfar > Hx(pch, picsize)) {
            newsize = (newhowfar + 0xFF) & ~(LONGINT)0xFF;
            SetHandleSize((Handle)ph, newsize);
            if (MemErr != CWC(noErr)) {
                HxX(pch, picsize) = CLC(-1);
                return;
            }
            HxX(pch, picsize) = CL(newsize);
        }
        HxX(pch, pichowfar) = CL(newhowfar);
        HxX(ph, picSize) = CW((INTEGER)MIN(newhowfar, 32766));
        memmove((char*)STARH(ph) + oldhowfar, sp, bc);
    }
}
