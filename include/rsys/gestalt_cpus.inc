/*+===================================================================
  File:      gestalt_cpus.inc

  Summary:   Gestalt CPU model IDs, 68K processor numbers and Finder labels.

  Classes:   None.

  Functions: None.

  Origin:    ROMAW and Apple CarbonCore Gestalt.h CPU definitions.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/

ROMAW_M68K_CPU(gestaltCPU68000, 0, 68000, gestaltNoFPU, gestaltNoMMU, L"68000")
ROMAW_M68K_CPU(gestaltCPU68010, 1, 68010, gestaltNoFPU, gestaltNoMMU, L"68010")
ROMAW_M68K_CPU(gestaltCPU68020, 2, 68020, gestalt68881, gestalt68851, L"68020")
ROMAW_M68K_CPU(gestaltCPU68030, 3, 68030, gestalt68882, gestalt68030MMU, L"68030")
ROMAW_M68K_CPU(gestaltCPU68040, 4, 68040, gestalt68040FPU, gestalt68040MMU, L"68040")
ROMAW_POWERPC_CPU(gestaltCPU601, 0x101, gestaltCPU601, L"PPC 601")
ROMAW_POWERPC_CPU(gestaltCPU603, 0x103, gestaltCPU603, L"PPC 603")
ROMAW_POWERPC_CPU(gestaltCPU604, 0x104, gestaltCPU604, L"PPC 604")
ROMAW_POWERPC_CPU(gestaltCPU603e, 0x106, gestaltCPU603, L"PPC 603e")
ROMAW_POWERPC_CPU(gestaltCPU603ev, 0x107, gestaltCPU603, L"PPC 603ev")
ROMAW_POWERPC_CPU(gestaltCPU750, 0x108, gestaltCPU750, L"PPC 750")
ROMAW_POWERPC_CPU(gestaltCPU604e, 0x109, gestaltCPU604, L"PPC 604e")
ROMAW_POWERPC_CPU(gestaltCPU604ev, 0x10A, gestaltCPU604, L"PPC 604ev")
ROMAW_POWERPC_CPU(gestaltCPUG4, 0x10C, gestaltCPUG4, L"PPC G4")
