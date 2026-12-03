/*+===================================================================
  File:      AE_coercion.c

  Summary:   Implements ae coercion support for Macintosh AppleEvent handling.

  Classes:   None.

  Functions: ROMlib_AECoerceBuiltin.

  Origin:    Existing repository source in executor/src/appleevents; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1986, 1989, 1990 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

/* default coercion handlers */

#include "rsys/common.h"

#include "AppleEvents.h"
#include "rsys/apple_events.h"

/* Scalar descriptors carry their payload in Macintosh byte order. */
static OSErr scalar_value(DescType type, const void* data, Size size, int64_t* number)
{
    const Byte* bytes = data;
    if (type == TICK("true") || type == TICK("fals")) {
        if (size != 0)
            return errAECoercionFail;
        *number = type == TICK("true");
        return noErr;
    }
    if (!bytes)
        return errAECoercionFail;

    switch (type) {
    case T('b', 'o', 'o', 'l'):
        if (size != 1)
            return errAECoercionFail;
        *number = bytes[0] != 0;
        return noErr;
    case T('s', 'h', 'o', 'r'): {
        uint16 value;
        if (size != sizeof value)
            return errAECoercionFail;
        memcpy(&value, bytes, sizeof value);
        *number = (int16)CW(value);
        return noErr;
    }
    case T('l', 'o', 'n', 'g'):
    case T('m', 'a', 'g', 'n'): {
        uint32 value;
        if (size != sizeof value)
            return errAECoercionFail;
        memcpy(&value, bytes, sizeof value);
        *number = type == TICK("long") ? (int64_t)(int32)CL(value) : (int64_t)CL(value);
        return noErr;
    }
    default:
        return errAECoercionFail;
    }
}

OSErr ROMlib_AECoerceBuiltin(DescType from, const void* data, Size size, DescType to, AEDesc* output)
{
    int64_t number;
    const OSErr status = scalar_value(from, data, size, &number);
    if (status)
        return status;
    switch (to) {
    case T('b', 'o', 'o', 'l'): {
        Byte value = number != 0;
        return AECreateDesc(to, (Ptr)&value, sizeof value, output);
    }
    case T('s', 'h', 'o', 'r'): {
        if (number < INT16_MIN || number > INT16_MAX)
            return errAECoercionFail;
        uint16 value = CW((uint16)number);
        return AECreateDesc(to, (Ptr)&value, sizeof value, output);
    }
    case T('l', 'o', 'n', 'g'):
    case T('m', 'a', 'g', 'n'): {
        if (to == TICK("long") ? number < INT32_MIN || number > INT32_MAX : number < 0 || number > UINT32_MAX)
            return errAECoercionFail;
        uint32 value = CL((uint32)number);
        return AECreateDesc(to, (Ptr)&value, sizeof value, output);
    }
    default:
        return errAECoercionFail;
    }
}
