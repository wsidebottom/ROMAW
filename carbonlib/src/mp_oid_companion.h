/*+===================================================================
  File:      mp_oid_companion.h

  Summary:   Implements classic MPLibrary generation-tagged object ID tables.

  Classes:   None.

  Functions: Private PowerPC frame adapters for MPLibrary OID operations.

  Origin:    Mac OS 9 MPLibrary 'ncod' 3 object ID table and transition vectors.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MP_OID_COMPANION_H
#define ROMAW_CARBON_MP_OID_COMPANION_H

enum {
    mp_oid_mask = 4,
    mp_oid_lock = 8,
    mp_oid_slots = 0x10,
    mp_oid_data = 0x14,
    mp_oid_cursor = 0x18,
    mp_oid_capacity = 0x1c,
    mp_oid_growth = 0x20,
    mp_oid_maximum = 0x24,
    mp_oid_stride = 0x28,
    mp_oid_active = 0x2c,
    mp_oid_assignments = 0x30,
    mp_oid_lookups = 0x34,
    mp_oid_wraps = 0x38,
    mp_oid_table_size = 0x3c,
    mp_oid_invalid = -0x7273,
    mp_oid_full = -0x7272,
};

static int mp_library_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                          ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MPLibrary", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x7044 && reference->toc &&
        reference->toc_offset == 0x194 && reference->toc_size == 0xc14)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int mp_oid_status(ROMlib_carbon_ppc_frame* call, int32 result)
{
    call->words[0] = result;
    return 1;
}

static Byte* mp_oid_memory(uint32 address, uint32 size, bool write)
{
    return address && size && size - 1 <= UINT32_MAX - address ? ROMlib_carbon_try_guest_memory(address, size, write)
                                                               : NULL;
}

static uint32 mp_oid_read(const Byte* field)
{
    uint32 encoded;
    memcpy(&encoded, field, sizeof encoded);
    return CL(encoded);
}

static void mp_oid_write(Byte* field, uint32 value)
{
    const uint32 encoded = CL(value);
    memcpy(field, &encoded, sizeof encoded);
}

static Byte* mp_oid_slot(const Byte* table, uint32 index, bool write)
{
    const uint32 base = mp_oid_read(table + mp_oid_slots);
    return index < mp_oid_read(table + mp_oid_capacity) && index <= (UINT32_MAX - base) / 8
               ? mp_oid_memory(base + 8 * index, 8, write)
               : NULL;
}

static Byte* mp_oid_slot_for_id(const Byte* table, uint32 id, bool write)
{
    const uint32 mask = mp_oid_read(table + mp_oid_mask);
    Byte* slot = mp_oid_slot(table, id & mask, write);
    return slot && mp_oid_read(slot) == (id & ~mask) && mp_oid_read(slot + 4) ? slot : NULL;
}

static Byte* mp_oid_seminal(const ROMlib_carbon_reference* reference)
{
    uint32 slot, address;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 0x180, &slot) || !slot || !cfp_get(slot, &address))
        return NULL;
    return mp_oid_memory(address, mp_oid_table_size, true);
}

static Byte* mp_oid_resolve_table(Byte* seminal, uint32 id)
{
    if (!seminal)
        return NULL;
    const Byte* slot = mp_oid_slot_for_id(seminal, id, false);
    Byte* table = slot ? mp_oid_memory(mp_oid_read(slot + 4), mp_oid_table_size, true) : NULL;
    if (table)
        mp_oid_write(seminal + mp_oid_lookups, mp_oid_read(seminal + mp_oid_lookups) + 1);
    return table;
}

static bool mp_oid_vector(const ROMlib_carbon_reference* reference, unsigned delta, const uint32* args, unsigned count,
                          uint32* result)
{
    return cfp_callback(US_TO_SYN68K(reference->toc) + delta, args, count, result);
}

static int mp_oid_lock_table(const ROMlib_carbon_reference* reference, const Byte* table, bool lock, uint32* result)
{
    const uint32 arguments[] = {mp_oid_read(table + mp_oid_lock), INT32_MAX};
    return mp_oid_vector(reference, lock ? 0x174 : 0x17c, arguments, lock ? 2 : 1, result);
}

static int mp_oid_lock_operation(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool lock)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    return mp_oid_lock_table(&reference, table, lock, &call->words[0]);
}

static int carbon_mp_OIDLockTable(ROMlib_carbon_ppc_frame* call)
{
    return mp_oid_lock_operation(call, "OIDLockTable", 0x6578, true);
}

static int carbon_mp_OIDUnlockTable(ROMlib_carbon_ppc_frame* call)
{
    return mp_oid_lock_operation(call, "OIDUnlockTable", 0x65dc, false);
}

static int carbon_mp_OIDGetArrayInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDGetArrayInfo", 0x6638, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    const unsigned fields[] = {mp_oid_capacity, mp_oid_slots, mp_oid_data};
    Byte* outputs[NELEM(fields)];
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        outputs[i] = mp_oid_memory(call->words[i + 1], 4, true);
        if (call->words[i + 1] && !outputs[i])
            return 0;
    }
    for (unsigned i = 0; i < NELEM(fields); ++i)
        if (outputs[i])
            mp_oid_write(outputs[i], mp_oid_read(table + fields[i]));
    return mp_oid_status(call, noErr);
}

static int carbon_mp_OIDExtractID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDExtractID", 0x66d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    const uint32 index = call->words[1];
    const Byte* slot = table ? mp_oid_slot(table, index, false) : NULL;
    call->words[0] = slot ? index | mp_oid_read(slot) : 0;
    return 1;
}

static int carbon_mp_OIDDecomposeID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDDecomposeID", 0x674c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    Byte *generation = mp_oid_memory(call->words[2], 4, true), *index = mp_oid_memory(call->words[3], 4, true);
    if (!generation || !index)
        return 0;
    const uint32 mask = mp_oid_read(table + mp_oid_mask), id = call->words[1];
    mp_oid_write(generation, id & ~mask);
    mp_oid_write(index, id & mask);
    return mp_oid_status(call, noErr);
}

static bool mp_oid_record_data(const Byte* table, uint32 id, uint32* address, uint32* size)
{
    const uint32 base = mp_oid_read(table + mp_oid_data);
    const uint32 index = id & mp_oid_read(table + mp_oid_mask);
    *size = mp_oid_read(table + mp_oid_stride);
    if (!base || (*size && index > (UINT32_MAX - base) / *size))
        return false;
    *address = base + index * *size;
    return true;
}

static int carbon_mp_OIDTranslateID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDTranslateID", 0x68bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    const uint32 id = call->words[1];
    uint32 data_address = 0, stride;
    if (call->words[3] && !mp_oid_record_data(table, id, &data_address, &stride))
        return mp_oid_status(call, paramErr);
    const Byte* slot = mp_oid_slot_for_id(table, id, false);
    if (!slot)
        return mp_oid_status(call, mp_oid_invalid);
    if ((call->words[2] && !cfp_write(call->words[2], mp_oid_read(slot + 4))) ||
        (call->words[3] && !cfp_write(call->words[3], data_address)))
        return 0;
    mp_oid_write(table + mp_oid_lookups, mp_oid_read(table + mp_oid_lookups) + 1);
    return mp_oid_status(call, noErr);
}

static int carbon_mp_OIDSetIDValues(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDSetIDValues", 0x6930, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    const uint32 id = call->words[1], data = call->words[3];
    uint32 address = 0, stride = 0;
    if (data && !mp_oid_record_data(table, id, &address, &stride))
        return mp_oid_status(call, paramErr);
    Byte* slot = mp_oid_slot_for_id(table, id, true);
    if (!slot)
        return mp_oid_status(call, mp_oid_invalid);
    if (call->words[2])
        mp_oid_write(slot + 4, call->words[2]);
    if (data && stride && !cfp_move(address, data, stride))
        return 0;
    return mp_oid_status(call, noErr);
}

static bool mp_oid_assign(const ROMlib_carbon_reference* reference, uint32 table_address, Byte* table, uint32 value,
                          uint32 data, uint32* result, uint32* status)
{
    *result = 0;
    if (!value || (data && !mp_oid_read(table + mp_oid_data))) {
        *status = paramErr;
        return true;
    }
    if (!mp_oid_lock_table(reference, table, true, status))
        return false;
    if (*status)
        return true;

    uint32 size = mp_oid_read(table + mp_oid_capacity);
    const uint32 cursor = mp_oid_read(table + mp_oid_cursor);
    uint32 selected = cursor && cursor < size ? cursor - 1 : size ? size - 1 : 0;
    Byte* slot = NULL;
    bool completed = true;
    for (uint32 attempt = 0; attempt < size; ++attempt) {
        slot = mp_oid_slot(table, selected, true);
        if (!slot) {
            completed = false;
            break;
        }
        if (!mp_oid_read(slot + 4))
            break;
        slot = NULL;
        selected = selected ? selected - 1 : size - 1;
    }
    if (completed && !slot) {
        const uint32 maximum = mp_oid_read(table + mp_oid_maximum), growth = mp_oid_read(table + mp_oid_growth);
        const uint32 available = maximum > size ? maximum - size : 0;
        const uint32 increment = growth < available ? growth : available;
        if (!increment)
            *status = mp_oid_full;
        else if ((uint64)(size + increment) * 8 > INT32_MAX ||
                 (uint64)(size + increment) * mp_oid_read(table + mp_oid_stride) > INT32_MAX)
            *status = mp_oid_full;
        else {
            completed = cfp_private(reference, 0x5de4, &table_address, 1, status);
            if (completed && !*status) {
                selected = size;
                size += increment;
                mp_oid_write(table + mp_oid_capacity, size);
                slot = mp_oid_slot(table, selected, true);
                completed = slot != NULL;
            }
        }
    }
    if (completed && slot) {
        const uint32 generation = mp_oid_read(slot) + mp_oid_read(table + mp_oid_mask) + 1;
        uint32 position, stride;
        if (data) {
            completed = mp_oid_record_data(table, selected, &position, &stride) &&
                        (!stride || cfp_move(position, data, stride));
        }
        if (completed) {
            mp_oid_write(slot, generation);
            mp_oid_write(slot + 4, value);
            if (!generation)
                mp_oid_write(table + mp_oid_wraps, mp_oid_read(table + mp_oid_wraps) + 1);
            mp_oid_write(table + mp_oid_cursor, selected);
            mp_oid_write(table + mp_oid_active, mp_oid_read(table + mp_oid_active) + 1);
            mp_oid_write(table + mp_oid_assignments, mp_oid_read(table + mp_oid_assignments) + 1);
            *result = generation | selected;
        }
    }
    return mp_oid_lock_table(reference, table, false, NULL) && completed;
}

static bool mp_oid_release(const ROMlib_carbon_reference* reference, Byte* table, uint32 id)
{
    if (!id)
        return true;
    uint32 status;
    if (!mp_oid_lock_table(reference, table, true, &status))
        return false;
    if (status)
        return true;
    Byte* slot = mp_oid_slot_for_id(table, id, true);
    if (slot) {
        mp_oid_write(slot + 4, 0);
        mp_oid_write(table + mp_oid_active, mp_oid_read(table + mp_oid_active) - 1);
    }
    return mp_oid_lock_table(reference, table, false, NULL);
}

static int carbon_mp_OIDAssignID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDAssignID", 0x67c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* output = mp_oid_memory(call->words[3], 4, true);
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!output || !seminal)
        return 0;
    uint32 id = 0, status = mp_oid_invalid;
    if (table && !mp_oid_assign(&reference, US_TO_SYN68K(table), table, call->words[1], call->words[2], &id, &status))
        return 0;
    mp_oid_write(output, id);
    return mp_oid_status(call, status);
}

static int carbon_mp_OIDReleaseID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDReleaseID", 0x6854, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[1])
        return mp_oid_status(call, noErr);
    Byte* seminal = mp_oid_seminal(&reference);
    Byte* table = mp_oid_resolve_table(seminal, call->words[0]);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    return mp_oid_release(&reference, table, call->words[1]) && mp_oid_status(call, noErr);
}

static bool mp_oid_destroy(const ROMlib_carbon_reference* reference, uint32 address, const Byte* table)
{
    const uint32 lock = mp_oid_read(table + mp_oid_lock);
    const uint32 slots = mp_oid_read(table + mp_oid_slots), data = mp_oid_read(table + mp_oid_data);
    return mp_oid_vector(reference, 0x16c, &lock, 1, NULL) && mp_oid_vector(reference, 0x94, &slots, 1, NULL) &&
           mp_oid_vector(reference, 0x94, &data, 1, NULL) && mp_oid_vector(reference, 0x94, &address, 1, NULL);
}

static int carbon_mp_OIDCreateTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDCreateTable", 0x63ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* output = mp_oid_memory(call->words[6], 4, true);
    if (!output)
        return mp_oid_status(call, paramErr);
    Byte* seminal = mp_oid_seminal(&reference);
    if (!seminal)
        return 0;

    uint32 encoded = 0, status;
    const uint32 arguments[] = {call->words[0], call->words[1], call->words[2],        call->words[3],
                                call->words[4], call->words[5], US_TO_SYN68K(&encoded)};
    if (!cfp_private(&reference, 0x5efc, arguments, NELEM(arguments), &status))
        return 0;
    const uint32 address = CL(encoded);
    const Byte* table = mp_oid_memory(address, mp_oid_table_size, false);
    uint32 id = 0;
    if (!status && (!address || !table))
        return 0;
    if (!status && !mp_oid_assign(&reference, US_TO_SYN68K(seminal), seminal, address, 0, &id, &status))
        return 0;
    if (status && table && !mp_oid_destroy(&reference, address, table))
        return 0;
    mp_oid_write(output, id);
    return mp_oid_status(call, status);
}

static int carbon_mp_OIDDeleteTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = mp_library_companion_reference("OIDDeleteTable", 0x64d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 id = call->words[0];
    if (!id)
        return mp_oid_status(call, noErr);
    Byte* seminal = mp_oid_seminal(&reference);
    const Byte* table = mp_oid_resolve_table(seminal, id);
    if (!seminal)
        return 0;
    if (!table)
        return mp_oid_status(call, mp_oid_invalid);
    return mp_oid_destroy(&reference, US_TO_SYN68K(table), table) && mp_oid_release(&reference, seminal, id) &&
           mp_oid_status(call, noErr);
}

#endif
