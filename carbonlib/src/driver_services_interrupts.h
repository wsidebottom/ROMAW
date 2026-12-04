/*+===================================================================
  File:      driver_services_interrupts.h

  Summary:   Implements DriverServicesLib interrupt sets, source trees and software interrupts.

  Classes:   None.

  Functions: Private PowerPC frame adapters for interrupt sets.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and Universal
             Interfaces 3.4.2 DriverServices.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_INTERRUPTS_H
#define ROMAW_CARBON_DRIVER_SERVICES_INTERRUPTS_H

enum {
    driver_set_options = 0x00,
    driver_set_parent = 0x04,
    driver_set_id = 0x08,
    driver_set_members = 0x0c,
    driver_set_source_tree = 0x14,
    driver_set_vector = 0x1c,
    driver_set_header_size = 0x30,

    driver_member_lock = 0x00,
    driver_member_set = 0x04,
    driver_member_child = 0x08,
    driver_member_number = 0x0c,
    driver_member_refcon = 0x10,
    driver_member_handler = 0x14,
    driver_member_enable = 0x18,
    driver_member_disable = 0x1c,
    driver_member_size = 0x20,

    driver_interrupt_set_has_child = -2406,
    driver_interrupt_tree_already_active = -2416,
    driver_interrupt_tree_no_child = -2401,
    driver_interrupt_tree_no_slots = -2420,
    driver_interrupt_tree_inactive = -2421,
};

static int driver_interrupt_status(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static const Byte* driver_interrupt_read(uint32 address, unsigned bytes)
{
    return address && bytes - 1 <= UINT32_MAX - address ? ROMlib_carbon_try_guest_memory(address, bytes, 0) : NULL;
}

static uint32 driver_interrupt_member(uint32 address, uint32 number, const Byte* set)
{
    const uint64 offset = 0x10 + (uint64)number * driver_member_size;
    if ((int32)number < 1 || (int32)number > (int32)driver_queue_read_link(set + driver_set_members) ||
        offset + driver_member_size - 1 > UINT32_MAX - address)
        return 0;
    return address + (uint32)offset;
}

static bool driver_interrupt_root(const ROMlib_carbon_reference* reference, uint32* root)
{
    uint32 global;
    return cfp_get(US_TO_SYN68K(reference->toc) - 0xd8, &global) && global && cfp_get(global, root) && *root;
}

static const Byte* driver_interrupt_parent(const Byte* set)
{
    const uint32 parent = driver_queue_read_link(set + driver_set_parent);
    return driver_interrupt_read(parent, driver_member_size);
}

static int carbon_driver_ChangeInterruptSetOptions(ROMlib_carbon_ppc_frame* call)
{
    Byte* set = driver_queue_memory(call->words[0], 4);
    if (!set)
        return 0;
    driver_queue_write_link(set + driver_set_options, call->words[1] & 3);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_GetInterruptSetOptions(ROMlib_carbon_ppc_frame* call)
{
    const Byte* set = driver_interrupt_read(call->words[0], 4);
    Byte* output = driver_queue_memory(call->words[1], 4);
    if (!set || !output)
        return 0;
    driver_queue_write_link(output, driver_queue_read_link(set + driver_set_options));
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_LookupRootSet(ROMlib_carbon_ppc_frame* call)
{
    const Byte* set = driver_interrupt_read(call->words[0], driver_set_header_size);
    Byte* output = driver_queue_memory(call->words[1], 4);
    if (!set || !output)
        return 0;
    const Byte* tree =
        driver_interrupt_read(driver_queue_read_link(set + driver_set_source_tree), driver_set_header_size);
    if (!tree)
        return 0;
    driver_queue_write_link(output, driver_queue_read_link(tree + driver_set_id));
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_LookupParentMember(ROMlib_carbon_ppc_frame* call)
{
    const Byte* set = driver_interrupt_read(call->words[0], driver_set_header_size);
    Byte* output = driver_queue_memory(call->words[1], 8);
    const Byte* parent = set ? driver_interrupt_parent(set) : NULL;
    if (!parent || !output)
        return 0;
    const Byte* owner =
        driver_interrupt_read(driver_queue_read_link(parent + driver_member_set), driver_set_header_size);
    if (!owner)
        return 0;
    driver_queue_write_link(output, driver_queue_read_link(owner + driver_set_id));
    driver_queue_write_link(output + 4, driver_queue_read_link(parent + driver_member_number));
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_LookupInterruptMembers(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0], number = call->words[1];
    const Byte* set = driver_interrupt_read(address, driver_set_header_size);
    if (!set)
        return 0;
    const uint32 member = driver_interrupt_member(address, number, set);
    if (!member)
        return driver_interrupt_status(call, paramErr);
    const Byte* record = driver_interrupt_read(member, driver_member_size);
    if (!record)
        return 0;
    const uint32 child = driver_queue_read_link(record + driver_member_child);
    const Byte* nested = driver_interrupt_read(child, driver_set_header_size);
    if (child && !nested)
        return 0;
    const int32 size = nested ? (int32)driver_queue_read_link(nested + driver_set_members) : 0;
    const uint32 first = call->words[3];
    uint32 count = size > 0 && first < (uint32)size ? (uint32)size - first : 0;
    if (count > call->words[2])
        count = call->words[2];
    const uint64 length = count ? 20 + 8 * ((uint64)first + count) : 12;
    if (length > UINT32_MAX)
        return 0;
    Byte* output = driver_queue_memory(call->words[4], (uint32)length);
    if (!output)
        return 0;
    driver_queue_write_link(output, size);
    driver_queue_write_link(output + 4, count);
    driver_queue_write_link(output + 8, 0);
    for (uint32 i = 0; i < count; ++i) {
        Byte* entry = output + 20 + 8 * (first + i);
        driver_queue_write_link(entry, driver_queue_read_link(nested + driver_set_id));
        driver_queue_write_link(entry + 4, first + i + 1);
    }
    return driver_interrupt_status(call, noErr);
}

typedef enum {
    driver_interrupt_install,
    driver_interrupt_remove,
    driver_interrupt_get,
} driver_interrupt_operation;

static int driver_interrupt_functions(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                      driver_interrupt_operation operation)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 root;
    if (!driver_interrupt_root(&reference, &root))
        return 0;
    const uint32 address = call->words[0];
    if (address == root)
        return driver_interrupt_status(call, paramErr);
    const Byte* set = driver_interrupt_read(address, driver_set_header_size);
    const Byte* parent = set ? driver_interrupt_parent(set) : NULL;
    if (!parent)
        return 0;
    const uint32 owner = driver_queue_read_link(parent + driver_member_set);
    if (owner == root)
        return driver_interrupt_status(call, paramErr);
    const uint32 member = driver_interrupt_member(address, call->words[1], set);
    if (!member)
        return driver_interrupt_status(call, paramErr);

    Byte* record = driver_queue_memory(member, driver_member_size);
    if (!record)
        return 0;
    if (operation == driver_interrupt_get) {
        Byte* outputs[4];
        for (unsigned i = 0; i < NELEM(outputs); ++i) {
            outputs[i] = driver_queue_memory(call->words[2 + i], 4);
            if (!outputs[i])
                return 0;
        }
        for (unsigned i = 0; i < NELEM(outputs); ++i)
            driver_queue_write_link(outputs[i], driver_queue_read_link(record + driver_member_refcon + 4 * i));
        return driver_interrupt_status(call, noErr);
    }

    uint32 enable = 0, disable = 0;
    if (operation == driver_interrupt_remove) {
        const Byte* owner_record = driver_interrupt_read(owner, driver_set_header_size);
        if (!owner_record)
            return 0;
        enable = driver_queue_read_link(owner_record + 0x18);
        disable = driver_queue_read_link(owner_record + 0x1c);
    }
    volatile uint32* lock = (volatile uint32*)(record + driver_member_lock);
    if (!ROMlib_carbon_compare_and_swap(0, 1, lock))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (operation == driver_interrupt_remove) {
        driver_queue_write_link(record + driver_member_handler, US_TO_SYN68K(reference.toc) + 0x134);
        driver_queue_write_link(record + driver_member_enable, enable);
        driver_queue_write_link(record + driver_member_disable, disable);
    }
    else {
        for (unsigned i = 0; i < 4; ++i)
            if (call->words[2 + i])
                driver_queue_write_link(record + driver_member_refcon + 4 * i, call->words[2 + i]);
    }
    ROMlib_carbon_compare_and_swap(1, 0, lock);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_InstallInterruptFunctions(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_functions(call, "InstallInterruptFunctions", 0x1bb0, driver_interrupt_install);
}

static int carbon_driver_RemoveInterruptFunctions(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_functions(call, "RemoveInterruptFunctions", 0x1ccc, driver_interrupt_remove);
}

static int carbon_driver_GetInterruptFunctions(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_functions(call, "GetInterruptFunctions", 0x1db4, driver_interrupt_get);
}

static int driver_interrupt_allocate(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                     uint32 root, uint32 parent_address, uint32 members, uint32 options,
                                     uint32 result_address)
{
    const uint64 allocation = driver_set_header_size + (uint64)members * driver_member_size;
    Byte* output = driver_queue_memory(result_address, 4);
    Byte* parent = driver_queue_memory(parent_address, driver_member_size);
    if (!output || !parent)
        return 0;
    if (allocation > INT32_MAX)
        return driver_interrupt_status(call, memFullErr);

    const uint32 owner = driver_queue_read_link(parent + driver_member_set);
    const Byte* owner_set = driver_interrupt_read(owner, driver_set_header_size);
    const Byte* root_set = driver_interrupt_read(root, 0x48);
    if (!owner_set || !root_set)
        return 0;
    uint32 address;
    if (!driver_pool_allocate(reference, (uint32)allocation, true, &address))
        return 0;
    if (!address)
        return driver_interrupt_status(call, memFullErr);

    Byte* set = driver_queue_memory(address, (uint32)allocation);
    const bool occupied = driver_queue_read_link(parent + driver_member_child) != 0;
    if (!set || occupied) {
        uint32 ignored;
        if (!driver_pool_dispose(reference, address, &ignored) || !set)
            return 0;
        return driver_interrupt_status(call, driver_interrupt_set_has_child);
    }
    driver_queue_write_link(set + driver_set_options, options);
    driver_queue_write_link(set + driver_set_parent, parent_address);
    driver_queue_write_link(set + driver_set_id, address);
    driver_queue_write_link(set + driver_set_members, members);
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 handler = toc + 0x134;
    if (owner == root) {
        driver_queue_write_link(set + driver_set_source_tree, address);
        driver_queue_write_link(set + driver_set_vector, UINT32_MAX);
        driver_queue_write_link(set + 0x24, handler);
        driver_queue_write_link(set + 0x28, cfp_read(toc - 0x34));
        driver_queue_write_link(set + 0x2c, toc + 0x144);
    }
    else {
        memcpy(set + 0x10, owner_set + 0x10, driver_member_size);
        handler = driver_queue_read_link(root_set + 0x44);
    }
    const uint32 enable = driver_queue_read_link(set + 0x18), disable = driver_queue_read_link(set + 0x1c);
    for (uint32 number = 1; number <= members; ++number) {
        Byte* record = set + 0x10 + number * driver_member_size;
        driver_queue_write_link(record + driver_member_set, address);
        driver_queue_write_link(record + driver_member_number, number);
        driver_queue_write_link(record + driver_member_handler, handler);
        driver_queue_write_link(record + driver_member_enable, enable);
        driver_queue_write_link(record + driver_member_disable, disable);
    }
    driver_queue_write_link(parent + driver_member_child, address);
    driver_queue_write_link(output, address);
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_CreateInterruptSet(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CreateInterruptSet", 0x18f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 root;
    const uint32 address = call->words[0];
    const Byte* set = driver_interrupt_read(address, driver_set_header_size);
    if (!driver_interrupt_root(&reference, &root) || !set)
        return 0;
    const uint32 member = driver_interrupt_member(address, call->words[1], set);
    if (!member)
        return driver_interrupt_status(call, paramErr);
    const Byte* parent = driver_interrupt_read(member, driver_member_size);
    if (!parent)
        return 0;
    if (driver_queue_read_link(parent + driver_member_child))
        return driver_interrupt_status(call, driver_interrupt_set_has_child);
    if ((int32)call->words[2] < 1)
        return driver_interrupt_status(call, paramErr);
    return driver_interrupt_allocate(&reference, call, root, member, call->words[2], call->words[4], call->words[3]);
}

static int carbon_driver_CreateInterruptSourceTree(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CreateInterruptSourceTree", 0x16e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 root;
    if (!driver_interrupt_root(&reference, &root))
        return 0;
    const Byte* set = driver_interrupt_read(root, driver_set_header_size);
    if (!set)
        return 0;
    for (uint32 number = 1; number <= 24; ++number) {
        const uint32 member = driver_interrupt_member(root, number, set);
        const Byte* parent = driver_interrupt_read(member, driver_member_size);
        if (!parent)
            return 0;
        if (!driver_queue_read_link(parent + driver_member_child))
            return driver_interrupt_allocate(&reference, call, root, member, 1, 0, call->words[0]);
    }
    return driver_interrupt_status(call, driver_interrupt_tree_no_slots);
}

static bool driver_interrupt_switch_vector(const ROMlib_carbon_reference* reference, uint32 vector, uint32 child,
                                           bool enable, uint32* result)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    const uint32 arguments[] = {vector, toc + 0x12c, 0, child + driver_set_header_size};
    return cfp_callback(toc + (enable ? 0x1cc : 0x1d4), arguments, enable ? 4 : 2, result);
}

static int driver_interrupt_source_vector(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool activate,
                                          bool query)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 root;
    const uint32 address = call->words[0];
    Byte* set = driver_queue_memory(address, 0x3c);
    if (!driver_interrupt_root(&reference, &root) || !set)
        return 0;
    const Byte* parent = driver_interrupt_parent(set);
    if (!parent)
        return 0;
    if (driver_queue_read_link(parent + driver_member_set) != root)
        return driver_interrupt_status(call, paramErr);
    const uint32 vector = driver_queue_read_link(set + driver_set_vector);
    if (query) {
        Byte* output = driver_queue_memory(call->words[1], 4);
        if (!output)
            return 0;
        driver_queue_write_link(output, vector);
        return driver_interrupt_status(call, noErr);
    }
    if (activate && vector != UINT32_MAX)
        return driver_interrupt_status(call, driver_interrupt_tree_already_active);
    if (!activate && vector == UINT32_MAX)
        return driver_interrupt_status(call, driver_interrupt_tree_inactive);

    const uint32 child = activate ? driver_queue_read_link(set + 0x38) : 0;
    if (activate && !child)
        return driver_interrupt_status(call, driver_interrupt_tree_no_child);
    if (child > UINT32_MAX - driver_set_header_size)
        return 0;
    const uint32 requested = activate ? call->words[1] : vector;
    if (activate)
        driver_queue_write_link(set + driver_set_vector, requested);
    uint32 status;
    const bool completed = driver_interrupt_switch_vector(&reference, requested, child, activate, &status);
    if ((activate && (!completed || status)) || (!activate && completed && !status))
        driver_queue_write_link(set + driver_set_vector, UINT32_MAX);
    return completed && driver_interrupt_status(call, status);
}

static int carbon_driver_ActivateInterruptSourceTree(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_source_vector(call, "ActivateInterruptSourceTree", 0x177c, true, false);
}

static int carbon_driver_DeactivateInterruptSourceTree(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_source_vector(call, "DeactivateInterruptSourceTree", 0x1838, false, false);
}

static int carbon_driver_GetInterruptSourceTreeVector(ROMlib_carbon_ppc_frame* call)
{
    return driver_interrupt_source_vector(call, "GetInterruptSourceTreeVector", 0x18c0, false, true);
}

static int carbon_driver_DeleteInterruptSet(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("DeleteInterruptSet", 0x1998, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 root;
    if (!driver_interrupt_root(&reference, &root))
        return 0;
    const uint32 address = call->words[0];
    if (address == root)
        return driver_interrupt_status(call, paramErr);
    const Byte* set = driver_interrupt_read(address, driver_set_header_size);
    if (!set)
        return 0;
    const int32 count = driver_queue_read_link(set + driver_set_members);
    for (uint32 number = 1; count > 0 && number <= (uint32)count; ++number) {
        const uint32 member = driver_interrupt_member(address, number, set);
        const Byte* record = driver_interrupt_read(member, driver_member_size);
        if (!record)
            return 0;
        if (driver_queue_read_link(record + driver_member_child))
            return driver_interrupt_status(call, driver_interrupt_set_has_child);
    }
    const uint32 parent_address = driver_queue_read_link(set + driver_set_parent);
    Byte* parent = driver_queue_memory(parent_address, driver_member_size);
    const uint32 tree_address = driver_queue_read_link(set + driver_set_source_tree);
    const Byte* tree = driver_interrupt_read(tree_address, 0x3c);
    if (!parent || !tree)
        return 0;
    const uint32 owner = driver_queue_read_link(parent + driver_member_set);
    const uint32 vector = driver_queue_read_link(tree + driver_set_vector);
    if (vector != UINT32_MAX && !driver_interrupt_switch_vector(&reference, vector, 0, false, NULL))
        return 0;
    driver_queue_write_link(parent + driver_member_child, 0);
    const uint32 child = driver_queue_read_link(tree + 0x38);
    if (owner != root && vector != UINT32_MAX && child &&
        (child > UINT32_MAX - driver_set_header_size ||
         !driver_interrupt_switch_vector(&reference, vector, child, true, NULL)))
        return 0;
    uint32 ignored;
    return driver_pool_dispose(&reference, address, &ignored) && driver_interrupt_status(call, noErr);
}

static bool driver_software_interrupt_queue(const ROMlib_carbon_reference* reference, bool available, uint32* queue)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 slot;
    return cfp_get(toc - (available ? 0xf4 : 0xc0), &slot) && slot && cfp_get(slot, queue) && *queue;
}

static bool driver_software_interrupt_enqueue(const ROMlib_carbon_reference* reference, uint32 item, bool available)
{
    uint32 queue;
    if (!driver_software_interrupt_queue(reference, available, &queue))
        return false;
    const uint32 arguments[] = {item, queue};
    return cfp_callback(US_TO_SYN68K(reference->toc) + 0x3c, arguments, NELEM(arguments), NULL);
}

static int carbon_driver_CreateSoftwareInterrupt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CreateSoftwareInterrupt", 0xed4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 result_address = call->words[4];
    Byte* output = driver_queue_memory(result_address, 4);
    if (result_address && !output)
        return 0;
    uint32 queue, status, encoded = 0;
    if (!driver_software_interrupt_queue(&reference, true, &queue))
        return 0;
    const uint32 arguments[] = {queue, US_TO_SYN68K(&encoded)};
    if (!cfp_callback(US_TO_SYN68K(reference.toc) + 0x4c, arguments, NELEM(arguments), &status))
        return 0;
    if (status)
        return driver_interrupt_status(call, paramErr);
    const uint32 item = CL(encoded);
    Byte* record = driver_queue_memory(item, 0x1c);
    if (!record)
        return 0;
    driver_queue_write_link(record + 8, call->words[0]);
    driver_queue_write_link(record + 0xc, item);
    driver_queue_write_link(record + 0x10, call->words[1]);
    record[0x15] = (Byte)call->words[3] == 0;
    record[0x16] = 0;
    driver_queue_write_link(record + 0x18, call->words[2]);
    if (!driver_software_interrupt_enqueue(&reference, item, false))
        return 0;
    if (output)
        driver_queue_write_link(output, item);
    return driver_interrupt_status(call, noErr);
}

static int driver_software_interrupt_complete(ROMlib_carbon_ppc_frame* call, bool send)
{
    ROMlib_carbon_reference reference;
    const char* name = send ? "SendSoftwareInterrupt" : "DeleteSoftwareInterrupt";
    const int disposition = driver_services_reference(name, send ? 0xfa4 : 0x1070, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 item = call->words[0];
    uint32 queue, status;
    if (!driver_software_interrupt_queue(&reference, false, &queue))
        return 0;
    const uint32 remove[] = {item, queue};
    if (!cfp_callback(US_TO_SYN68K(reference.toc) + 0x44, remove, NELEM(remove), &status))
        return 0;
    if (status)
        return driver_interrupt_status(call, status);
    if (!send)
        return driver_software_interrupt_enqueue(&reference, item, true) && driver_interrupt_status(call, noErr);

    const Byte* record = driver_interrupt_read(item, 0x1c);
    if (!record)
        return 0;
    const uint32 handler = driver_queue_read_link(record + 8);
    const uint32 arguments[] = {driver_queue_read_link(record + 0x18), call->words[1]};
    const bool single_use = record[0x15] != 0;
    if (single_use && !driver_software_interrupt_enqueue(&reference, item, true))
        return 0;
    if (!cfp_callback(handler, arguments, NELEM(arguments), NULL))
        return 0;
    if (!single_use && !driver_software_interrupt_enqueue(&reference, item, false))
        return 0;
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_SendSoftwareInterrupt(ROMlib_carbon_ppc_frame* call)
{
    return driver_software_interrupt_complete(call, true);
}

static int carbon_driver_DeleteSoftwareInterrupt(ROMlib_carbon_ppc_frame* call)
{
    return driver_software_interrupt_complete(call, false);
}

static bool driver_secondary_pending_queue(const ROMlib_carbon_reference* reference, uint32* queue)
{
    uint32 slot;
    return cfp_get(US_TO_SYN68K(reference->toc) - 0xe8, &slot) && slot && cfp_get(slot, queue) && *queue;
}

static int carbon_driver_CallSecondaryInterruptHandler2(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CallSecondaryInterruptHandler2", 0x34fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    if (level == 6)
        return driver_interrupt_status(call, -1);
    const uint32 arguments[] = {call->words[2], call->words[3]};
    uint32 status;
    if (level == 5)
        return cfp_callback(call->words[0], arguments, NELEM(arguments), &status) &&
               driver_interrupt_status(call, status);

    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 in_handler;
    if (!cfp_get(toc - 0xc8, &in_handler))
        return 0;
    volatile uint32* lock = (volatile uint32*)driver_queue_memory(in_handler, 4);
    if (!lock)
        return 0;
    if (!ROMlib_carbon_compare_and_swap(0, 1, lock))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool completed = cfp_callback(call->words[0], arguments, NELEM(arguments), &status);
    ROMlib_carbon_compare_and_swap(1, 0, lock);
    if (!completed)
        return 0;
    uint32 queue, head;
    if (!driver_secondary_pending_queue(&reference, &queue) || queue > UINT32_MAX - 2 || !cfp_get(queue + 2, &head))
        return 0;
    if (head && !cfp_callback(toc + 0x23c, NULL, 0, NULL))
        return 0;
    return driver_interrupt_status(call, status);
}

static int carbon_driver_QueueSecondaryInterruptHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("QueueSecondaryInterruptHandler", 0x35f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 level;
    if (!driver_execution_level(&reference, &level))
        return 0;
    if (!level)
        return cfp_callback(toc + 0x24c, call->words, 4, NULL) && driver_interrupt_status(call, noErr);

    uint32 available_slot, available, pending, id_list_slot, id_list;
    if (!cfp_get(toc - 0xf0, &available_slot) || !available_slot || !cfp_get(available_slot, &available) ||
        !available || !cfp_get(toc - 0xd4, &id_list_slot) || !id_list_slot || !cfp_get(id_list_slot, &id_list) ||
        !id_list || id_list > UINT32_MAX - 4 || !driver_secondary_pending_queue(&reference, &pending))
        return 0;
    uint32 status, encoded = 0;
    const uint32 remove[] = {available, US_TO_SYN68K(&encoded)};
    if (!cfp_callback(toc + 0x4c, remove, NELEM(remove), &status))
        return 0;
    if (status)
        return driver_interrupt_status(call, status);
    const uint32 item = CL(encoded);
    Byte* record = driver_queue_memory(item, 0x1c);
    if (!record)
        return 0;
    for (unsigned i = 0; i < 4; ++i)
        driver_queue_write_link(record + 8 + 4 * i, call->words[i]);
    const uint32 next_id = id_list + 4;
    uint32 id;
    if (!cfp_callback(toc + 0x2ac, &next_id, 1, &id))
        return 0;
    driver_queue_write_link(record + 0x18, id);
    const uint32 insert[] = {item, pending};
    return cfp_callback(toc + 0x3c, insert, NELEM(insert), NULL) && driver_interrupt_status(call, noErr);
}

#endif
