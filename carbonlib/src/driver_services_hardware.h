/*+===================================================================
  File:      driver_services_hardware.h

  Summary:   Implements classic Driver Services initialization and timing.

  Classes:   None.

  Functions: Private PowerPC frame adapters for driver startup and timing.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and Universal
             Interfaces 3.4.2 DriverServices.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_HARDWARE_H
#define ROMAW_CARBON_DRIVER_SERVICES_HARDWARE_H

static int carbon_driver_DSL_Init(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("DSL_Init", 0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 clock_slot;
    if (!cfp_get(toc - 0xe0, &clock_slot) || !clock_slot)
        return 0;
    const uint32 uptime[] = {clock_slot};
    if (!cfp_import(&reference, 0x49c8, "InterfaceLib", "UpTime", uptime, NELEM(uptime), NULL))
        return 0;

    /* Secondary dispatch, timers and interrupt vectors share the authentic
       DSLGlobalsLib slots. Their original workers own hardware registration. */
    const uint32 setup[] = {0x3190, 0x3968, 0x3198, 0x20a0};
    uint32 status;
    for (unsigned i = 0; i < NELEM(setup); ++i) {
        if (!cfp_private(&reference, setup[i], NULL, 0, &status))
            return 0;
        if (status)
            return driver_interrupt_status(call, status);
    }
    uint32 software_slot, available;
    if (!cfp_get(toc - 0xf4, &software_slot) || !software_slot || !cfp_get(software_slot, &available))
        return 0;
    if (!available) {
        if (!cfp_private(&reference, 0xcf4, NULL, 0, &status))
            return 0;
        if (status)
            return driver_interrupt_status(call, status);
    }
    return cfp_private(&reference, 0x200c, NULL, 0, &status) && driver_interrupt_status(call, status);
}

static void driver_hardware_delay(uint64 ticks)
{
    const uint64 deadline = ROMlib_ppc_clock_ticks() + ticks;
    while (ROMlib_ppc_clock_ticks() <= deadline)
        ;
}

static int carbon_driver_DelayForHardware(ROMlib_carbon_ppc_frame* call)
{
    driver_hardware_delay((uint64)call->words[0] << 32 | call->words[1]);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_DelayFor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("DelayFor", 0xe5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    if (level)
        return driver_interrupt_status(call, -1);
    _Alignas(8) uint32 time[2] = {0};
    const uint32 arguments[] = {US_TO_SYN68K(time), call->words[0]};
    if (!cfp_import(&reference, 0x4ae8, "InterfaceLib", "DurationToAbsolute", arguments, NELEM(arguments), NULL))
        return 0;
    driver_hardware_delay((uint64)CL(time[0]) << 32 | CL(time[1]));
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_DeviceProbe(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("DeviceProbe", 0x1114, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 access = call->words[2];
    const unsigned width = access == 2 ? 4 : access == 1 ? 2 : 1;
    const Byte* source = driver_interrupt_read(call->words[0], width);
    Byte* output = driver_queue_memory(call->words[1], width);

    /* Direct guest memory can be sampled without installing a handler.
       Device bus accesses keep the original exception-protected path. */
    if (!source || !output)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 flag;
    if (!cfp_get(US_TO_SYN68K(reference.toc) - 0x104, &flag) || !flag || !cfp_write(flag, 0))
        return 0;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    memmove(output, source, width);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_SynchronizeIO(ROMlib_carbon_ppc_frame* call)
{
    (void)call;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return 1;
}

#endif
