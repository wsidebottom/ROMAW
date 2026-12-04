/*+===================================================================
  File:      mp_runtime_companion.h

  Summary:   Implements classic MPLibrary pool queries and task records.

  Classes:   None.

  Functions: Private PowerPC frame adapters for MPLibrary pool and task services.

  Origin:    Mac OS 9 MPLibrary 'ncod' 3 and MPSharedGlobals 'ncod' 2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MP_RUNTIME_COMPANION_H
#define ROMAW_CARBON_MP_RUNTIME_COMPANION_H

static bool mp_library_available(const ROMlib_carbon_reference* reference, bool* available)
{
    uint32 slot;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 0x188, &slot))
        return false;
    const Byte* flag = mp_oid_memory(slot, 1, false);
    if (!flag)
        return false;
    *available = *flag != 0;
    return true;
}

static int carbon_mp_MPGetStandardPoolRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("MPGetStandardPoolRef", 0x2370, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc), options = call->words[0];
    uint32 pool = 0, status = 0;
    if (options & 6) {
        uint32 globals;
        if (!cfp_get(toc - 0x18c, &globals) || !globals || !cfp_get(globals + ((options & 4) ? 4 : 0), &pool))
            return 0;
    }
    else {
        if (!cfp_get(toc + 0x4c0, &pool))
            return 0;
        if (!pool) {
            uint32 limit, grow, encoded = 0;
            if (!cfp_get(toc - 0x3c, &grow) || !cfp_get(0x2aa, &limit))
                return 0;
            const uint32 arguments[] = {0, 0x1000, grow, limit, 0x1000, 0, 0, US_TO_SYN68K(&encoded)};
            if (!mp_oid_vector(&reference, 0x54, arguments, NELEM(arguments), &status))
                return 0;
            if (!status) {
                pool = CL(encoded);
                if (!cfp_write(toc + 0x4c0, pool))
                    return 0;
            }
        }
    }
    bool available;
    if (!mp_library_available(&reference, &available))
        return 0;
    const uint32 output = call->words[1];
    if (!output)
        return mp_oid_status(call, available ? paramErr : mp_oid_full);
    if (!cfp_write(output, available ? pool : 0))
        return 0;
    return mp_oid_status(call, !available ? mp_oid_full : !pool ? paramErr : noErr);
}

static int carbon_mp_MPGetPoolStatistics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("MPGetPoolStatistics", 0x2664, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    if (!mp_library_available(&reference, &available))
        return 0;
    if (!available)
        return mp_oid_status(call, mp_oid_full);
    if (!call->words[0] || !call->words[1] || call->words[2] != 0x20002)
        return mp_oid_status(call, paramErr);
    const Byte* pool = mp_oid_memory(call->words[0], 0xe0, false);
    Byte* result = mp_oid_memory(call->words[1], 0x40, true);
    if (!pool || !result)
        return 0;
    const uint32 lock = mp_oid_read(pool);
    const uint32 arguments[] = {lock, INT32_MAX};
    uint32 status;
    if (!mp_oid_vector(&reference, 0x174, arguments, NELEM(arguments), &status))
        return 0;
    if (status)
        return mp_oid_status(call, status);
    memmove(result, pool + 0xa0, 0x40);
    return mp_oid_vector(&reference, 0x17c, &lock, 1, NULL) && mp_oid_status(call, noErr);
}

static int carbon_mp_MPCoalescePool(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("MPCoalescePool", 0x25cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    if (!mp_library_available(&reference, &available))
        return 0;
    if (!available)
        return mp_oid_status(call, mp_oid_full);
    if (!call->words[0])
        return mp_oid_status(call, paramErr);
    uint32 lock, status;
    if (!cfp_get(call->words[0], &lock))
        return 0;
    const uint32 enter[] = {lock, INT32_MAX};
    if (!mp_oid_vector(&reference, 0x174, enter, NELEM(enter), &status))
        return 0;
    if (status)
        return mp_oid_status(call, status);
    _Alignas(8) uint32 bounds[2] = {0};
    const uint32 scan[] = {call->words[0], 0, 0, 0, US_TO_SYN68K(bounds), US_TO_SYN68K(bounds + 1)};
    const bool completed = cfp_private(&reference, 0x1a1c, scan, NELEM(scan), NULL);
    return mp_oid_vector(&reference, 0x17c, &lock, 1, NULL) && completed && mp_oid_status(call, noErr);
}

static int carbon_mp_MPGetSystemRPCQueueID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("MPGetSystemRPCQueueID", 0x2bd0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    return cfp_get(US_TO_SYN68K(reference.toc) - 0x17c, &globals) && globals && globals <= UINT32_MAX - 4 &&
           cfp_get(globals + 4, &call->words[0]);
}

static int carbon_mp_MPGetLocalReplyQueue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("MPGetLocalReplyQueue", 0x2d64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    if (!mp_library_available(&reference, &available))
        return 0;
    if (!available)
        return mp_oid_status(call, 0);
    uint32 encoded = 0;
    const uint32 output = US_TO_SYN68K(&encoded);
    if (!cfp_private(&reference, 0x558c, &output, 1, NULL))
        return 0;
    const Byte* task = mp_oid_memory(CL(encoded), 0x40, false);
    call->words[0] = task && !(mp_oid_read(task + 0x3c) & 0x80000000u) ? mp_oid_read(task + 0x38) : 0;
    return 1;
}

static int carbon_mp_MPAllocateGlobalTaskStorageIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        mp_library_companion_reference("MPAllocateGlobalTaskStorageIndex", 0x4638, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    if (!mp_library_available(&reference, &available))
        return 0;
    if (!available)
        return mp_oid_status(call, mp_oid_full);
    Byte* output = mp_oid_memory(call->words[0], 4, true);
    if (!output)
        return mp_oid_status(call, paramErr);
    uint32 record;
    if (!cfp_get(US_TO_SYN68K(reference.toc) - 0x174, &record))
        return 0;
    Byte* globals = mp_oid_memory(record, 8, true);
    if (!globals)
        return 0;
    const uint32 lock = mp_oid_read(globals);
    const uint32 enter[] = {lock, INT32_MAX};
    uint32 status;
    if (!mp_oid_vector(&reference, 0x174, enter, NELEM(enter), &status))
        return 0;
    if (status)
        return mp_oid_status(call, status);

    const uint32 assigned = mp_oid_read(globals + 4);
    if (assigned == UINT32_MAX)
        status = mp_oid_full;
    else {
        const unsigned bit = __builtin_ctz(~assigned);
        mp_oid_write(globals + 4, assigned | (UINT32_C(1) << bit));
        mp_oid_write(output, 0x80 | (bit + 1));
    }
    return mp_oid_vector(&reference, 0x17c, &lock, 1, NULL) && mp_oid_status(call, status);
}

#endif
