/*+===================================================================
  File:      condition040.h

  Summary:   Shared 68040 integer condition evaluation.
  Classes:   None.
  Functions: condition_true.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
static int condition_true(unsigned condition)
{
    int c = !!cpu_state.ccc, v = !!cpu_state.ccv, n = !!cpu_state.ccn;
    int z = !cpu_state.ccnz;
    switch (condition) {
    case 0:
        return 1;
    case 1:
        return 0;
    case 2:
        return !c && !z;
    case 3:
        return c || z;
    case 4:
        return !c;
    case 5:
        return c;
    case 6:
        return !z;
    case 7:
        return z;
    case 8:
        return !v;
    case 9:
        return v;
    case 10:
        return !n;
    case 11:
        return n;
    case 12:
        return n == v;
    case 13:
        return n != v;
    case 14:
        return !z && n == v;
    default:
        return z || n != v;
    }
}
