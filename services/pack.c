/*+===================================================================
  File:      pack.c

  Summary:   Implements pack support for Macintosh Toolbox services.

  Classes:   None.

  Functions: C_InitPack, C_InitAllPacks.

  Origin:    Existing repository source in executor/src/services; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1986, 1988, 1989, 1990 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

/* Forward declarations in Package.h (DO NOT DELETE THIS LINE) */

#include "rsys/common.h"
#include "MemoryMgr.h"
#include "OSUtil.h"
#include "Package.h"

P1(PUBLIC pascal trap, void, InitPack, INTEGER, packid)
{
    if (packid != bdConv || HIDDEN_RAW(AppPacks_H[bdConv]))
        return;

    /* The binary-decimal package entry keeps the caller's selector and
       return address intact while tail-calling the native Pack7 trap. */
    LONGINT target = NGetTrapAddress(0xa9ee, ToolTrap);
    if (!target)
        return;
    Handle package = NewHandleSys(6);
    if (!package)
        return;
    HLock(package);
    Byte* code = (Byte*)STARH(package);
    code[0] = 0x4e;
    code[1] = 0xf9;
    memcpy(code + 2, &target, sizeof target);
    HIDDEN_RAW_SET(AppPacks_H[bdConv], RM(package));
}

P0(PUBLIC pascal trap, void, InitAllPacks)
{
    C_InitPack(bdConv);
}
