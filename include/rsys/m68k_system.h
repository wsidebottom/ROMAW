/*+===================================================================
  File:      m68k_system.h

  Summary:   Declares the mapped 68040 RAM-image launcher.
  Classes:   None.
  Functions: Interface declarations; see below.
  Origin:    Original ROMAW mapped-system launcher.
  Copyright and Legal notices: Applicable license: COPYING.
===================================================================+*/

#ifndef ROMAW_M68K_SYSTEM_H
#define ROMAW_M68K_SYSTEM_H

int ROMlib_run_m68k_system(const char* image, unsigned steps, int native, int toolbox);
int ROMlib_run_m68k_command(int argc, char** argv);

#endif
