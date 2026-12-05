/*+===================================================================
  File:      quicktime_stream_statistics.h

  Summary:   QuickTime streaming statistic atom operations.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_STATISTICS_H
#define ROMAW_CARBON_QUICKTIME_STREAM_STATISTICS_H

static int32_t quicktime_stream_insert_atom(uint32_t container, uint32_t parent, uint32_t type, uint32_t id,
                                           uint32_t* atom)
{
    const uint32_t arguments[] = {container, parent, type, id, 0, 0, 0, US_TO_SYN68K(atom)};
    uint32_t result;
    return cfp_native_frame(carbon_quicktime_trap_QTInsertChild, arguments, NELEM(arguments), &result) ?
               (int16_t)result : paramErr;
}

static bool quicktime_stream_find_atom(uint32_t container, uint32_t parent, uint32_t type, uint32_t id,
                                       bool by_id, uint32_t* atom)
{
    const uint32_t arguments[] = {container, parent, type, id, 0};
    return cfp_native_frame(by_id ? carbon_quicktime_trap_QTFindChildByID : carbon_quicktime_trap_QTFindChildByIndex,
                            arguments, NELEM(arguments), atom);
}

static int32_t quicktime_stream_find_or_add_atom(uint32_t container, uint32_t parent, uint32_t type,
                                                uint32_t* atom, bool* added)
{
    if (!quicktime_stream_find_atom(container, parent, type, 1, false, atom))
        return paramErr;
    *added = !*atom;
    if (!*added)
        return noErr;

    _Alignas(4) uint32_t output = 0;
    const int32_t result = quicktime_stream_insert_atom(container, parent, type, 0, &output);
    *atom = CL(output);
    return result;
}

static int32_t quicktime_stream_set_atom(uint32_t container, uint32_t atom, uint32_t size, uint32_t data)
{
    const uint32_t arguments[] = {container, atom, size, data};
    uint32_t result;
    return cfp_native_frame(carbon_quicktime_trap_QTSetAtomData, arguments, NELEM(arguments), &result) ?
               (int16_t)result : paramErr;
}

static int carbon_QTSGetOrMakeStatAtomForStream(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t container = call->words[0], stream = call->words[1];
    uint8_t* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!output || !container) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint32_t atom;
    if (!quicktime_stream_find_atom(container, 0, TICK("strm"), stream, true, &atom))
        return quicktime_stream_fallback("QTSGetOrMakeStatAtomForStream", call);
    quicktime_stream_write_word(output, atom);
    if (atom) {
        call->words[0] = noErr;
        return 1;
    }

    _Alignas(4) uint32_t inserted = 0;
    const int32_t status = quicktime_stream_insert_atom(container, 0, TICK("strm"), stream, &inserted);
    if (!status)
        quicktime_stream_write_word(output, CL(inserted));
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_QTSInsertStatistic(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t container = call->words[0], parent = call->words[1], type = call->words[2];
    const uint32_t flags = call->words[6];
    const bool force = (flags & 0x10000) != 0;
    uint32_t statistic = 0, atom;
    bool added;
    int32_t status;
    if (!container)
        status = paramErr;
    else if ((flags & 4) && !force)
        status = quicktime_stream_find_atom(container, parent, type, 1, false, &statistic) ? noErr : paramErr;
    else
        status = quicktime_stream_find_or_add_atom(container, parent, type, &statistic, &added);

    if (!status && statistic && (!(flags & 2) || force)) {
        status = quicktime_stream_find_or_add_atom(container, statistic, TICK("frmt"), &atom, &added);
        if (!status && added) {
            _Alignas(4) uint32_t format = CL(call->words[5]);
            status = quicktime_stream_set_atom(container, atom, 4, US_TO_SYN68K(&format));
        }
        if (!status)
            status = quicktime_stream_find_or_add_atom(container, statistic, TICK("data"), &atom, &added);
        if (!status)
            status = quicktime_stream_set_atom(container, atom, call->words[4], call->words[3]);
    }
    call->words[0] = (uint32_t)status;
    return 1;
}

static int32_t quicktime_stream_set_new_stat_field(uint32_t container, uint32_t statistic,
                                                  uint32_t type, uint32_t size, uint32_t data)
{
    uint32_t atom;
    bool added;
    const int32_t status = quicktime_stream_find_or_add_atom(container, statistic, type, &atom, &added);
    return !status && added ? quicktime_stream_set_atom(container, atom, size, data) : status;
}

static int carbon_QTSInsertStatisticName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t container = call->words[0];
    uint32_t statistic;
    bool added;
    int32_t status = container ?
                         quicktime_stream_find_or_add_atom(container, call->words[1], call->words[2], &statistic, &added) :
                         paramErr;
    if (!status)
        status = quicktime_stream_set_new_stat_field(container, statistic, TICK("name"), call->words[4], call->words[3]);
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_QTSInsertStatisticUnits(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t container = call->words[0];
    uint32_t statistic;
    bool added;
    int32_t status = container ?
                         quicktime_stream_find_or_add_atom(container, call->words[1], call->words[2], &statistic, &added) :
                         paramErr;
    if (!status && call->words[4])
        status = quicktime_stream_set_new_stat_field(container, statistic, TICK("unin"), call->words[5], call->words[4]);
    if (!status && call->words[2]) {
        _Alignas(4) uint32_t unit = CL(call->words[3]);
        status = quicktime_stream_set_new_stat_field(container, statistic, TICK("unit"), 4, US_TO_SYN68K(&unit));
    }
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_QTSDisposeStatHelper(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0]) {
        call->words[0] = noErr;
        return 1;
    }
    uint8_t* helper = ROMlib_carbon_try_guest_memory(call->words[0], 42, 1);
    if (!helper)
        return quicktime_stream_fallback("QTSDisposeStatHelper", call);
    const uint32_t container = quicktime_stream_read_word(helper + 8);
    if (container && !cfp_native_frame(carbon_quicktime_trap_QTDisposeAtomContainer, &container, 1, NULL))
        return 0;
    DisposPtr((Ptr)helper);
    call->words[0] = noErr;
    return 1;
}

static int carbon_QTSNewStatHelper(ROMlib_carbon_ppc_frame* call)
{
    uint8_t* output = call->words[4] ? ROMlib_carbon_try_guest_memory(call->words[4], 4, 1) : NULL;
    if (!output) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint32_t arguments[] = {42, qts_clear_memory, 0};
    uint32_t helper_address;
    if (!cfp_native_frame(carbon_QTSNewPtr, arguments, NELEM(arguments), &helper_address))
        return 0;
    uint8_t* helper = helper_address ? ROMlib_carbon_try_guest_memory(helper_address, 42, 1) : NULL;
    if (!helper) {
        quicktime_stream_write_word(output, 0);
        call->words[0] = (uint32_t)(int32_t)memFullErr;
        return 1;
    }

    quicktime_stream_write_word(helper, call->words[0]);
    quicktime_stream_write_word(helper + 4, call->words[1]);
    quicktime_stream_write_word(helper + 16, call->words[2]);
    quicktime_stream_write_word(helper + 20, 9);
    _Alignas(4) uint32_t container = 0;
    const uint32_t address = US_TO_SYN68K(&container);
    uint32_t raw;
    int32_t status = cfp_native_frame(carbon_quicktime_trap_QTNewAtomContainer, &address, 1, &raw) ?
                         (int16_t)raw : paramErr;
    if (!status) {
        quicktime_stream_write_word(helper + 8, CL(container));
        if (call->words[1]) {
            _Alignas(4) uint32_t parent = 0;
            status = quicktime_stream_insert_atom(CL(container), 0, TICK("strm"), call->words[1], &parent);
            if (!status)
                quicktime_stream_write_word(helper + 12, CL(parent));
        }
    }
    if (status) {
        const uint32_t created = CL(container);
        if (created)
            cfp_native_frame(carbon_quicktime_trap_QTDisposeAtomContainer, &created, 1, NULL);
        DisposPtr((Ptr)helper);
        helper_address = 0;
    }
    quicktime_stream_write_word(output, helper_address);
    call->words[0] = (uint32_t)status;
    return 1;
}


static bool quicktime_stream_count_statistics(uint32_t container, uint32_t parent, uint32_t* count)
{
    uint32_t arguments[] = {container, parent, 0};
    uint32_t type;
    do {
        if (!cfp_native_frame(carbon_quicktime_trap_QTGetNextChildType, arguments, NELEM(arguments), &type))
            return false;
        if (type && type == arguments[2])
            return false;
        arguments[2] = type;
        if (type && type != TICK("strm")) {
            uint32_t children;
            if (!cfp_native_frame(carbon_quicktime_trap_QTCountChildrenOfType, arguments, NELEM(arguments), &children))
                return false;
            *count += (uint32_t)(int32_t)(int16_t)children;
        }
    } while (type);
    return true;
}

static int carbon_QTSStatHelperGetNumStats(ROMlib_carbon_ppc_frame* call)
{
    const uint8_t* helper = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 12, 0) : NULL;
    if (!helper) {
        call->words[0] = 0;
        return 1;
    }

    const uint32_t container = quicktime_stream_read_word(helper + 8);
    uint32_t count = 0;
    if (container) {
        if (!quicktime_stream_count_statistics(container, 0, &count))
            return quicktime_stream_fallback("QTSStatHelperGetNumStats", call);
        uint32_t previous = 0;
        for (uint32_t index = 1; index; ++index) {
            uint32_t stream;
            if (!quicktime_stream_find_atom(container, 0, TICK("strm"), index, false, &stream) ||
                (stream && (stream == previous || !quicktime_stream_count_statistics(container, stream, &count))))
                return quicktime_stream_fallback("QTSStatHelperGetNumStats", call);
            if (!stream)
                break;
            previous = stream;
        }
    }
    call->words[0] = count;
    return 1;
}

static int carbon_QTSStatHelperGetStats(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    uint8_t* helper = address ? ROMlib_carbon_try_guest_memory(address, 26, 1) : NULL;
    if (!helper) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    _Alignas(16) uint32_t params[4];
    memcpy(params, helper + 16, 4);
    memcpy(params + 1, helper + 8, 8);
    memcpy(params + 3, helper + 20, 4);
    const uint32_t arguments[] = {
        quicktime_stream_read_word(helper), quicktime_stream_read_word(helper + 4), TICK("stat"), US_TO_SYN68K(params),
    };
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSStatHelperGetStats", 0x639c, &reference);
    if (mode != 1)
        return mode == 2;
    uint32_t result;
    if (!cfp_private(&reference, 0x9438, arguments, NELEM(arguments), &result))
        return 0;
    const int16_t status = (int16_t)result;
    call->words[0] = status == -0x1518 ? noErr : (uint32_t)(int32_t)status;
    if (!status) {
        helper = ROMlib_carbon_try_guest_memory(address, 26, 1);
        if (helper && quicktime_stream_read_word(helper + 8) == CL(params[1]) && !helper[24]) {
            helper[24] = 1;
            quicktime_stream_write_word(helper + 20, 0x10000);
        }
    }
    return 1;
}

static bool quicktime_stream_next_atom(uint32_t container, uint32_t parent, uint32_t previous, uint32_t* atom)
{
    _Alignas(4) uint32_t output = 0;
    const uint32_t arguments[] = {container, parent, previous, US_TO_SYN68K(&output)};
    uint32_t status;
    if (!cfp_native_frame(carbon_quicktime_trap_QTNextChildAnyType, arguments, NELEM(arguments), &status) ||
        (int16_t)status)
        return false;
    *atom = CL(output);
    return *atom ? *atom != previous : true;
}

static int carbon_QTSStatHelperNext(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    uint8_t* helper = address ? ROMlib_carbon_try_guest_memory(address, 42, 1) : NULL;
    uint8_t* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 36, 1) : NULL;
    if (!helper || !output || !quicktime_stream_read_word(helper + 8)) {
        call->words[0] = 0;
        return 1;
    }
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSStatHelperNext", 0x647c, &reference);
    if (mode != 1)
        return mode == 2;

    const uint32_t container = quicktime_stream_read_word(helper + 8);
    uint32_t atom = quicktime_stream_read_word(helper + 26);
    uint32_t index = quicktime_stream_read_word(helper + 30);
    uint32_t parent = quicktime_stream_read_word(helper + 34);
    uint32_t stream = quicktime_stream_read_word(helper + 38);

    call->words[0] = 0;
    for (;;) {
        if (index && !parent) {
            _Alignas(4) uint32_t id = 0;
            const uint32_t arguments[] = {container, 0, TICK("strm"), index, US_TO_SYN68K(&id)};
            if (!cfp_native_frame(carbon_quicktime_trap_QTFindChildByIndex, arguments, NELEM(arguments), &parent) ||
                !parent)
                return 1;
            stream = CL(id);
            quicktime_stream_write_word(helper + 34, parent);
            quicktime_stream_write_word(helper + 38, stream);
        }

        if (!quicktime_stream_next_atom(container, parent, atom, &atom))
            return 1;
        quicktime_stream_write_word(helper + 26, atom);
        if (!atom) {
            if (index == UINT32_MAX)
                return 1;
            ++index;
            parent = stream = 0;
            quicktime_stream_write_word(helper + 30, index);
            quicktime_stream_write_word(helper + 34, 0);
            quicktime_stream_write_word(helper + 38, 0);
            continue;
        }
        if (!index) {
            _Alignas(4) uint32_t type = 0;
            const uint32_t arguments[] = {container, atom, US_TO_SYN68K(&type), 0};
            uint32_t status;
            if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomTypeAndID, arguments, NELEM(arguments), &status) ||
                (int16_t)status)
                return 1;
            if (CL(type) == TICK("strm"))
                continue;
        }
        break;
    }

    const uint32_t arguments[] = {address, container, atom, call->words[1]};
    uint32_t status;
    if (!cfp_private(&reference, 0x6728, arguments, NELEM(arguments), &status))
        return 0;
    if (!(int16_t)status) {
        quicktime_stream_write_word(output + 8, stream);
        call->words[0] = 1;
    }
    return 1;
}

#endif
