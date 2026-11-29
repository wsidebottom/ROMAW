/*+===================================================================
  File:      script_globals.h

  Summary:   Native access to the guest Script Manager globals. ifndef RSYS_SCRIPT_GLOBALS_H

  Classes:   None.

  Functions: Interface declarations and inline definitions; see the declarations below.

  Origin:    Existing repository source in executor/src/include/rsys; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Native access to the guest Script Manager globals. */
#ifndef RSYS_SCRIPT_GLOBALS_H
#define RSYS_SCRIPT_GLOBALS_H
enum { ROMLIB_SCRIPT_MANAGER_VERSION = 0x0700 };
extern Ptr ROMlib_script_globals(void);
#endif
