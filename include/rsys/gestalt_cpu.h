/*+===================================================================
  File:      gestalt_cpu.h

  Summary:   Native CPU type values reported by Gestalt.

  Classes:   None.

  Functions: ROMlib_sys_environs_cpu_code, ROMlib_is_powerpc_gestalt_cpu, ROMlib_gestalt_cpu_family.

  Origin:    ROMAW Gestalt declarations and Apple CarbonCore Gestalt.h.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/

#ifndef RSYS_GESTALT_CPU_H
#define RSYS_GESTALT_CPU_H

enum {
#define ROMAW_M68K_CPU(symbol, value, processor, fpu, mmu, label) symbol = value,
#define ROMAW_POWERPC_CPU(symbol, value, family, label) symbol = value,
#include "gestalt_cpus.inc"
#undef ROMAW_POWERPC_CPU
#undef ROMAW_M68K_CPU
};

enum {
    gestaltNoFPU = 0,
    gestalt68881 = 1,
    gestalt68882 = 2,
    gestalt68040FPU = 3,
    gestaltNoMMU = 0,
    gestalt68851 = 2,
    gestalt68030MMU = 3,
    gestalt68040MMU = 4,
};

/* SysEnvirons numbers the 68K processors from one, reserving zero for default. */
static inline int ROMlib_sys_environs_cpu_code(long long processor)
{
    switch (processor) {
    case 0:
        return 0;
#define ROMAW_M68K_CPU(symbol, value, processor, fpu, mmu, label) case processor: return symbol + 1;
#define ROMAW_POWERPC_CPU(symbol, value, family, label)
#include "gestalt_cpus.inc"
#undef ROMAW_POWERPC_CPU
#undef ROMAW_M68K_CPU
    default:
        return -1;
    }
}

static inline int ROMlib_is_powerpc_gestalt_cpu(long long cpu)
{
    switch (cpu) {
#define ROMAW_M68K_CPU(symbol, value, processor, fpu, mmu, label)
#define ROMAW_POWERPC_CPU(symbol, value, family, label) case symbol:
#include "gestalt_cpus.inc"
#undef ROMAW_POWERPC_CPU
#undef ROMAW_M68K_CPU
        return 1;
    default:
        return 0;
    }
}

static inline int ROMlib_gestalt_cpu_family(int cpu)
{
    switch (cpu) {
#define ROMAW_M68K_CPU(symbol, value, processor, fpu, mmu, label)
#define ROMAW_POWERPC_CPU(symbol, value, family, label) case symbol: return family;
#include "gestalt_cpus.inc"
#undef ROMAW_POWERPC_CPU
#undef ROMAW_M68K_CPU
    default:
        return cpu;
    }
}

#endif
