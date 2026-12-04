/*+===================================================================
  File:      driver_services_queues.h

  Summary:   Implements classic Driver Services queues, command completion and resident memory.

  Classes:   None.

  Functions: Private PowerPC frame adapters for queue and command operations.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and Universal
             Interfaces 3.4.2 DriverServices.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_QUEUES_H
#define ROMAW_CARBON_DRIVER_SERVICES_QUEUES_H

#include "rsys/blockinterrupts.h"

enum {
    driver_queue_header_size = 10,
    driver_queue_head_offset = 2,
    driver_queue_allocation_failed = -41,
};

typedef enum {
    driver_queue_remove_item,
    driver_queue_remove_first,
    driver_queue_remove_last,
} driver_queue_removal;

static Byte* driver_queue_memory(uint32 address, unsigned size)
{
    if (!address || size - 1 > UINT32_MAX - address)
        return NULL;
    return ROMlib_carbon_try_guest_memory(address, size, 1);
}

static uint32 driver_queue_read_link(const Byte* link)
{
    uint32 value;
    memcpy(&value, link, sizeof value);
    return CL(value);
}

static void driver_queue_write_link(Byte* link, uint32 value)
{
    value = CL(value);
    memcpy(link, &value, sizeof value);
}

/* The Driver Services queue walks qLink and does not consume or maintain
   QHdr.qTail. Toolbox Enqueue/Dequeue use a different queue contract. */
static bool driver_queue_locate(Byte** predecessor, uint32 target, uint32 reject, uint32* found)
{
    uint32 item = driver_queue_read_link(*predecessor);
    uint32 cycle_mark = item;
    uint32 span = 1, steps = 0;
    while (item) {
        if (item == reject)
            return false;
        Byte* link = driver_queue_memory(item, 4);
        if (!link)
            return false;
        const uint32 next = driver_queue_read_link(link);
        if (target ? item == target : !next)
            break;
        ++steps;
        if (next && next == cycle_mark)
            return false;
        if (steps == span) {
            cycle_mark = next;
            if (span <= UINT32_MAX / 2)
                span *= 2;
            steps = 0;
        }
        *predecessor = link;
        item = next;
    }
    *found = item;
    return true;
}

static int carbon_driver_PBQueueInit(ROMlib_carbon_ppc_frame* call)
{
    Byte* queue = driver_queue_memory(call->words[0], driver_queue_header_size);
    if (!queue)
        return 0;
    memset(queue, 0, driver_queue_header_size);
    call->words[0] = noErr;
    return 1;
}

static int driver_queue_enqueue(ROMlib_carbon_ppc_frame* call, bool append)
{
    const uint32 item = call->words[0];
    Byte* link = driver_queue_memory(item, 4);
    Byte* queue = driver_queue_memory(call->words[1], driver_queue_header_size);
    if (!link || !queue)
        return 0;
    Byte* predecessor = queue + driver_queue_head_offset;
    const virtual_int_state_t interrupts = block_virtual_ints();
    uint32 previous = driver_queue_read_link(predecessor);
    bool valid = previous != item;
    if (valid && append && previous) {
        valid = driver_queue_locate(&predecessor, 0, item, &previous);
        if (valid)
            predecessor = driver_queue_memory(previous, 4);
    }
    if (valid && predecessor) {
        driver_queue_write_link(link, append ? 0 : previous);
        driver_queue_write_link(predecessor, item);
    }
    restore_virtual_ints(interrupts);
    if (!valid || !predecessor)
        return 0;
    if (append)
        call->words[0] = noErr;
    return 1;
}

static int carbon_driver_PBEnqueue(ROMlib_carbon_ppc_frame* call)
{
    return driver_queue_enqueue(call, false);
}

static int carbon_driver_PBEnqueueLast(ROMlib_carbon_ppc_frame* call)
{
    return driver_queue_enqueue(call, true);
}

static int driver_queue_dequeue(ROMlib_carbon_ppc_frame* call, driver_queue_removal which)
{
    const bool remove_item = which == driver_queue_remove_item;
    const uint32 target = remove_item ? call->words[0] : 0;
    const uint32 address = remove_item ? call->words[1] : call->words[0];
    const uint32 result_address = remove_item ? 0 : call->words[1];
    if (remove_item && (!target || !address)) {
        call->words[0] = paramErr;
        return 1;
    }
    Byte* queue = driver_queue_memory(address, driver_queue_header_size);
    Byte* output = driver_queue_memory(result_address, 4);
    if (!queue || (result_address && !output))
        return 0;
    Byte* predecessor = queue + driver_queue_head_offset;
    const virtual_int_state_t interrupts = block_virtual_ints();
    uint32 found = driver_queue_read_link(predecessor);
    const bool located = which == driver_queue_remove_first || driver_queue_locate(&predecessor, target, 0, &found);
    Byte* link = located && found ? driver_queue_memory(found, 4) : NULL;
    if (link)
        driver_queue_write_link(predecessor, driver_queue_read_link(link));
    if (located && (!found || link) && output)
        driver_queue_write_link(output, found);
    if (link)
        driver_queue_write_link(link, 0);
    restore_virtual_ints(interrupts);
    if (!located || (found && !link))
        return 0;
    call->words[0] = found ? noErr : (uint32)-1;
    return 1;
}

static int carbon_driver_PBDequeue(ROMlib_carbon_ppc_frame* call)
{
    return driver_queue_dequeue(call, driver_queue_remove_item);
}

static int carbon_driver_PBDequeueFirst(ROMlib_carbon_ppc_frame* call)
{
    return driver_queue_dequeue(call, driver_queue_remove_first);
}

static int carbon_driver_PBDequeueLast(ROMlib_carbon_ppc_frame* call)
{
    return driver_queue_dequeue(call, driver_queue_remove_last);
}

static bool driver_services_profile_matches(const ROMlib_carbon_reference* reference, uint32 offset)
{
    return reference->code_offset == offset && reference->code_size == 0x4c4c && reference->toc &&
           reference->toc_offset == 0x16c && reference->toc_size == 0x4bc;
}

static int driver_services_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                     ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("DriverServicesLib", name, reference))
        return 0;
    if (driver_services_profile_matches(reference, offset))
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static bool driver_execution_level(const ROMlib_carbon_reference* reference, uint32* level)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 global, state;
    if (!cfp_get(toc - 0xe4, &global) || !global || !cfp_get(global, &state))
        return false;
    if ((int32)state > 0) {
        *level = 6;
        return true;
    }
    if (!cfp_get(toc - 0xc8, &global) || !global || !cfp_get(global, &state))
        return false;
    *level = state ? 5 : 0;
    return true;
}

static int carbon_driver_CurrentExecutionLevel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CurrentExecutionLevel", 0x3354, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return driver_execution_level(&reference, &call->words[0]);
}

static int carbon_driver_CurrentTaskID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CurrentTaskID", 0xd98, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    call->words[0] = level ? UINT32_MAX : 0;
    return 1;
}

/* Interrupt-level disposal queues resident blocks for the next task-level
   allocator or deallocator. The queue lives in DSLGlobalsLib. */
static bool driver_pool_drain(const ROMlib_carbon_reference* reference, uint32 queue)
{
    if (!queue)
        return false;
    Byte* head = driver_queue_memory(queue, 4);
    if (!head)
        return false;
    uint32 item = driver_queue_read_link(head);
    if (item) {
        Byte* predecessor = head;
        uint32 last;
        if (!driver_queue_locate(&predecessor, 0, 0, &last))
            return false;
        driver_queue_write_link(head, 0);
    }
    while (item) {
        uint32 next;
        if (!cfp_get(item, &next) || !cfp_import(reference, 0x49f8, "InterfaceLib", "DisposePtr", &item, 1, NULL))
            return false;
        item = next;
    }
    return true;
}

static bool driver_pool_allocate(const ROMlib_carbon_reference* reference, uint32 size, bool clear, uint32* result)
{
    uint32 queue;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 0xa8, &queue) || !driver_pool_drain(reference, queue))
        return false;
    if (size < 4)
        size = 4;
    if (size > UINT32_MAX - 3) {
        *result = 0;
        return true;
    }
    size = (size + 3) & ~3u;
    return clear ? cfp_import(reference, 0x4a10, "InterfaceLib", "NewPtrSysClear", &size, 1, result)
                 : cfp_import(reference, 0x4a28, "InterfaceLib", "NewPtrSys", &size, 1, result);
}

static bool driver_pool_dispose(const ROMlib_carbon_reference* reference, uint32 item, uint32* result)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 level, queue;
    if (!driver_execution_level(reference, &level) || !cfp_get(toc - 0xa8, &queue) || !queue)
        return false;
    if (!level)
        return driver_pool_drain(reference, queue) &&
               cfp_import(reference, 0x49f8, "InterfaceLib", "DisposePtr", &item, 1, NULL) &&
               cfp_import(reference, 0x4a40, "InterfaceLib", "MemError", NULL, 0, result);

    *result = noErr;
    if (!item)
        return true;
    uint32 tail_slot;
    if (!cfp_get(toc - 0xb0, &tail_slot) || !tail_slot)
        return false;
    Byte* link = driver_queue_memory(item, 4);
    Byte* head = driver_queue_memory(queue, 4);
    Byte* tail = driver_queue_memory(tail_slot, 4);
    if (!link || !head || !tail)
        return false;
    Byte* predecessor = driver_queue_read_link(head) ? driver_queue_memory(driver_queue_read_link(tail), 4) : head;
    if (!predecessor)
        return false;
    driver_queue_write_link(link, 0);
    driver_queue_write_link(predecessor, item);
    driver_queue_write_link(tail, item);
    return true;
}

static int carbon_driver_PoolAllocateResident(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("PoolAllocateResident", 0x20d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return driver_pool_allocate(&reference, call->words[0], (Byte)call->words[1] != 0, &call->words[0]);
}

static int carbon_driver_PoolDeallocate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("PoolDeallocate", 0x2188, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return driver_pool_dispose(&reference, call->words[0], &call->words[0]);
}

static int carbon_driver_PBQueueCreate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("PBQueueCreate", 0x168, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    if (level) {
        call->words[0] = -1;
        return 1;
    }

    Byte* output = driver_queue_memory(call->words[0], 4);
    if (!output)
        return 0;
    driver_queue_write_link(output, 0);
    uint32 base;
    if (!driver_pool_allocate(&reference, 16, true, &base))
        return 0;
    if (!base) {
        call->words[0] = driver_queue_allocation_failed;
        return 1;
    }
    Byte* record = driver_queue_memory(base, 16);
    if (!record) {
        uint32 ignored;
        if (!driver_pool_dispose(&reference, base, &ignored))
            return 0;
        return cfp_failure("Invalid Driver Services queue allocation");
    }
    driver_queue_write_link(record, base);
    uint32 queue = base + 4;
    if (!(queue & 3)) {
        record[4] = 'M';
        record[5] = 'N';
        queue += 2;
    }
    driver_queue_write_link(output, queue);
    call->words[0] = noErr;
    return 1;
}

static int carbon_driver_PBQueueDelete(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("PBQueueDelete", 0x234, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    uint32 base = call->words[0];
    call->words[0] = -1;
    if (level || base < 6)
        return 1;
    const Byte* marker = ROMlib_carbon_try_guest_memory(base - 2, 2, 0);
    if (!marker)
        return 0;
    if (marker[0] == 'M' && marker[1] == 'N')
        base -= 2;
    base -= 4;
    const Byte* owner = ROMlib_carbon_try_guest_memory(base, 4, 0);
    if (!owner || driver_queue_read_link(owner) != base)
        return 1;
    uint32 ignored;
    if (!driver_pool_dispose(&reference, base, &ignored))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_driver_GetIOCommandInfo(ROMlib_carbon_ppc_frame* call)
{
    const uint32 command = call->words[0];
    if (!command) {
        call->words[0] = paramErr;
        return 1;
    }
    const Byte* record = ROMlib_carbon_try_guest_memory(command, 8, 0);
    Byte* contents = driver_queue_memory(call->words[1], 4);
    Byte* code = driver_queue_memory(call->words[2], 4);
    Byte* kind = driver_queue_memory(call->words[3], 4);
    if (!record || !contents || !code || !kind)
        return 0;
    driver_queue_write_link(contents, command);
    driver_queue_write_link(code, record[7]);
    driver_queue_write_link(kind, record[6]);
    call->words[0] = noErr;
    return 1;
}

static int carbon_driver_IOCommandIsComplete(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("IOCommandIsComplete", 0xc4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 command = call->words[0];
    if (!command) {
        call->words[0] = paramErr;
        return 1;
    }
    Byte* record = driver_queue_memory(command, 10);
    uint32 completion;
    if (!record || !cfp_get(0x8fc, &completion))
        return 0;
    const uint16 status = CW(call->words[1]);
    memcpy(record + 8, &status, sizeof status);
    const uint32 arguments[] = {completion, 0x3b802, command, 1};
    if (!cfp_import(&reference, 0x49e0, "InterfaceLib", "CallUniversalProc", arguments, NELEM(arguments), NULL))
        return 0;
    call->words[0] = noErr;
    return 1;
}

#endif
