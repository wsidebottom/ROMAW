/*+===================================================================
  File:      driver_services_timers.h

  Summary:   Implements Driver Services timer registration and cancellation.

  Classes:   None.

  Functions: Private PowerPC frame adapters for DriverServicesLib timers.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and Universal
             Interfaces 3.4.2 DriverServices.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_TIMERS_H
#define ROMAW_CARBON_DRIVER_SERVICES_TIMERS_H

enum {
    driver_timer_free = 4,
    driver_timer_active = 8,
    driver_timer_counter = 12,
    driver_timer_link = 0x18,
    driver_timer_id = 0x1c,
    driver_timer_handler = 0x20,
    driver_timer_refcon = 0x24,
    driver_timer_frequency = 0x28,
    driver_timer_persistent = 0x2c,
    driver_timer_record_size = 0x2d,
    driver_timer_exhausted = -203,
};

static Byte* driver_timer_lists(const ROMlib_carbon_reference* reference, uint32* guest_address)
{
    uint32 slot, address;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 0xfc, &slot) || !slot || !cfp_get(slot, &address))
        return NULL;
    Byte* lists = driver_queue_memory(address, 16);
    if (lists && guest_address)
        *guest_address = address;
    return lists;
}

static bool driver_timer_take(Byte* free_head, uint32* item)
{
    uint32 address;
    for (;;) {
        address = driver_queue_read_link(free_head);
        if (!address)
            break;
        const Byte* record = driver_interrupt_read(address, driver_timer_record_size);
        if (!record)
            return false;
        const uint32 next = driver_queue_read_link(record + driver_timer_link);
        if (ROMlib_carbon_compare_and_swap(address, next, (volatile uint32*)free_head))
            break;
    }
    *item = address;
    return true;
}

static void driver_timer_push(Byte* head, uint32 address, Byte* record)
{
    uint32 previous;
    do {
        previous = driver_queue_read_link(head);
        driver_queue_write_link(record + driver_timer_link, previous);
    } while (!ROMlib_carbon_compare_and_swap(previous, address, (volatile uint32*)head));
}

static bool driver_timer_duration(const ROMlib_carbon_reference* reference, uint64 deadline, uint32* duration)
{
    _Alignas(8) uint32 sampled[2] = {0};
    const uint32 output = US_TO_SYN68K(sampled);
    if (!cfp_import(reference, 0x49c8, "InterfaceLib", "UpTime", &output, 1, NULL))
        return false;
    const uint64 now = (uint64)CL(sampled[0]) << 32 | CL(sampled[1]);
    const uint64 remaining = (int64_t)deadline < (int64_t)now ? 0 : deadline - now;
    const uint32 split[] = {remaining >> 32, (uint32)remaining};
    return cfp_import(reference, 0x4bd8, "InterfaceLib", "AbsoluteToDuration", split, NELEM(split), duration);
}

static int driver_timer_arm(ROMlib_carbon_ppc_frame* call, bool persistent)
{
    const char* name = persistent ? "SetPersistentTimer" : "SetInterruptTimer";
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference(name, persistent ? 0x3f00 : 0x3ec4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return driver_interrupt_status(call, paramErr);
    const Byte* time = persistent ? NULL : driver_interrupt_read(call->words[0], 8);
    Byte* output = driver_queue_memory(call->words[3], 4);
    uint32 list_address;
    Byte* lists = driver_timer_lists(&reference, &list_address);
    if ((!persistent && !time) || (call->words[3] && !output) || !lists)
        return 0;

    uint32 address;
    if (!driver_timer_take(lists + driver_timer_free, &address))
        return 0;
    if (!address)
        return driver_interrupt_status(call, driver_timer_exhausted);
    Byte* record = driver_queue_memory(address, driver_timer_record_size);
    if (!record)
        return 0;
    uint32 id;
    const uint32 counter = list_address + driver_timer_counter;
    if (!cfp_callback(US_TO_SYN68K(reference.toc) + 0x2ac, &counter, 1, &id)) {
        driver_timer_push(lists + driver_timer_free, address, record);
        return 0;
    }
    driver_queue_write_link(record + driver_timer_id, id);
    driver_queue_write_link(record + driver_timer_handler, call->words[1]);
    driver_queue_write_link(record + driver_timer_refcon, call->words[2]);
    const uint32 interval = persistent ? call->words[0] : 0;
    driver_queue_write_link(record + driver_timer_frequency, interval);
    record[driver_timer_persistent] = persistent;
    memset(record + 0x0a, 0, 12);
    if (output)
        driver_queue_write_link(output, id);
    driver_timer_push(lists + driver_timer_active, address, record);
    if (!cfp_import(&reference, 0x4b60, "InterfaceLib", "InsXTime", &address, 1, NULL))
        return 0;
    uint32 duration = interval;
    if (!persistent) {
        const uint64 deadline = (uint64)driver_queue_read_link(time) << 32 | driver_queue_read_link(time + 4);
        if (!driver_timer_duration(&reference, deadline, &duration))
            return 0;
    }
    const uint32 prime[] = {address, duration};
    return cfp_import(&reference, 0x4b78, "InterfaceLib", "PrimeTime", prime, NELEM(prime), NULL) &&
           driver_interrupt_status(call, noErr);
}

static int carbon_driver_SetInterruptTimer(ROMlib_carbon_ppc_frame* call)
{
    return driver_timer_arm(call, false);
}

static int carbon_driver_SetPersistentTimer(ROMlib_carbon_ppc_frame* call)
{
    return driver_timer_arm(call, true);
}

static bool driver_timer_extract(Byte* lists, uint32 id, uint32* item)
{
    Byte* link = lists + driver_timer_active;
    uint32 address = driver_queue_read_link(link), mark = address, span = 1, steps = 0;
    while (address) {
        Byte* record = driver_queue_memory(address, driver_timer_record_size);
        if (!record)
            return false;
        const uint32 next = driver_queue_read_link(record + driver_timer_link);
        if (driver_queue_read_link(record + driver_timer_id) == id) {
            driver_queue_write_link(link, next);
            break;
        }
        if (next && next == mark)
            return false;
        if (++steps == span) {
            mark = next;
            if (span <= UINT32_MAX / 2)
                span *= 2;
            steps = 0;
        }
        link = record + driver_timer_link;
        address = next;
    }
    *item = address;
    return true;
}

static int driver_timer_cancel(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 id = call->words[0];
    /* The classic entry leaves the optional remaining-time buffer untouched. */
    if (!id)
        return driver_interrupt_status(call, paramErr);
    Byte* lists = driver_timer_lists(reference, NULL);
    if (!lists)
        return 0;
    const virtual_int_state_t interrupts = block_virtual_ints();
    uint32 address;
    const bool found = driver_timer_extract(lists, id, &address);
    restore_virtual_ints(interrupts);
    if (!found)
        return 0;
    if (!address)
        return driver_interrupt_status(call, noErr);

    Byte* record = driver_queue_memory(address, driver_timer_record_size);
    if (!record || !cfp_import(reference, 0x4b30, "InterfaceLib", "RmvTime", &address, 1, NULL))
        return 0;
    driver_queue_write_link(record + driver_timer_id, 0);
    driver_timer_push(lists + driver_timer_free, address, record);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_CancelTimer(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CancelTimer", 0x414c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    if (level == 6)
        return driver_interrupt_status(call, -1);
    if (level == 5)
        return driver_timer_cancel(&reference, call);

    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 in_handler;
    if (!cfp_get(toc - 0xc8, &in_handler))
        return 0;
    volatile uint32* lock = (volatile uint32*)driver_queue_memory(in_handler, 4);
    if (!lock)
        return 0;
    if (!ROMlib_carbon_compare_and_swap(0, 1, lock))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool completed = driver_timer_cancel(&reference, call);
    ROMlib_carbon_compare_and_swap(1, 0, lock);
    if (!completed)
        return 0;
    uint32 queue, head;
    if (!driver_secondary_pending_queue(&reference, &queue) || queue > UINT32_MAX - 2 || !cfp_get(queue + 2, &head))
        return 0;
    return !head || cfp_callback(toc + 0x23c, NULL, 0, NULL);
}

#endif
