/*+===================================================================
  File:      quicktime_stream_search.h

  Summary:   Enumerates QuickTime RTP packetizer and reassembler resources.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_SEARCH_H
#define ROMAW_CARBON_QUICKTIME_STREAM_SEARCH_H

static bool quicktime_stream_candidate_size(uint32_t address, uint32_t available, bool packetizer, uint32_t* size)
{
    const uint32_t fixed = packetizer ? 24 : 4;
    if (available <= fixed + 8 || (uint64_t)address + available > (uint64_t)UINT32_MAX + 1)
        return false;
    const uint8_t* data = ROMlib_carbon_try_guest_memory(address, available, 0);
    if (!data)
        return false;
    const uint32_t count = quicktime_stream_read_word(data + fixed - 4);
    if (count > (available - fixed - 9) / 8)
        return false;
    const uint32_t prefix = fixed + count * 8 + 8;
    const uint8_t* end = memchr(data + prefix, 0, available - prefix);
    if (!end)
        return false;
    const uint64_t aligned = ((uint64_t)(end - data) + 4) & ~UINT64_C(3);
    if (aligned > available)
        return false;
    *size = (uint32_t)aligned;
    return true;
}

static int32_t quicktime_stream_resource_candidates(const ROMlib_carbon_reference* reference, bool packetizer,
                                                    uint32_t container, uint32_t resources, uint32_t atom_type,
                                                    const uint32_t* filter)
{
    const uint32_t count_arguments[] = {resources, 0, TICK("comp")};
    uint32_t count;
    if (!cfp_native_frame(carbon_quicktime_trap_QTCountChildrenOfType, count_arguments, NELEM(count_arguments), &count))
        return paramErr;

    int32_t status = noErr;
    for (int32_t index = 1; index <= (int16_t)count; ++index) {
        _Alignas(4) uint32_t component = 0;
        const uint32_t child_arguments[] = {resources, 0, TICK("comp"), (uint32_t)index, US_TO_SYN68K(&component)};
        uint32_t child;
        if (!cfp_native_frame(carbon_quicktime_trap_QTFindChildByIndex, child_arguments, NELEM(child_arguments), &child))
            return paramErr;
        if (!child)
            continue;

        uint32_t atom;
        if (!quicktime_stream_find_atom(resources, child, atom_type, 1, true, &atom))
            return paramErr;
        if (!atom)
            continue;

        _Alignas(8) uint32_t range[2] = {0};
        const uint32_t storage = US_TO_SYN68K(range);
        const uint32_t data_arguments[] = {resources, atom, storage, storage + 4};
        uint32_t result;
        if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomDataPtr, data_arguments, NELEM(data_arguments), &result))
            return paramErr;
        if ((int16_t)result)
            continue;

        uint32_t address = CL(range[1]), remaining = CL(range[0]);
        uint8_t finished = 0;
        while (remaining && !finished) {
            uint32_t extent;
            if (!quicktime_stream_candidate_size(address, remaining, packetizer, &extent))
                return paramErr;
            if (packetizer) {
                const uint32_t arguments[] = {
                    filter[0], filter[1], filter[2], filter[3], filter[4], filter[5], filter[6],
                    container, extent, address, CL(component), US_TO_SYN68K(&finished),
                };
                if (!cfp_private(reference, 0x15810, arguments, NELEM(arguments), &result))
                    return paramErr;
                status = (int16_t)result;
                if (status && status != -0x839)
                    return status;
            }
            else {
                const uint32_t arguments[] = {
                    filter[0], filter[1], filter[2], filter[3], address, CL(component), container,
                };
                if (!cfp_private(reference, 0x164a4, arguments, NELEM(arguments), NULL))
                    return paramErr;
            }
            address += extent;
            remaining -= extent;
        }
    }
    return status;
}

static int quicktime_stream_search(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                  bool packetizer, const uint32_t* filter, uint32_t output)
{
    uint8_t* result = output ? ROMlib_carbon_try_guest_memory(output, 4, 1) : NULL;
    if (!result) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &reference);
    if (mode != 1)
        return mode == 2;

    const uint32_t resource_type = packetizer ? TICK("pcki") : TICK("rsmi");
    _Alignas(32) uint32_t description[5] = {CL(packetizer ? TICK("rtpm") : TICK("rtpr")), 0, 0, 0, 0};
    _Alignas(4) uint32_t resource_handle = 0, result_handle = 0;
    const uint32_t resource_arguments[] = {
        resource_type, 1, 0, US_TO_SYN68K(description), 0, 0, US_TO_SYN68K(&resource_handle),
    };
    uint32_t value;
    int32_t status = cfp_native_frame(carbon_GetComponentPublicResourceList, resource_arguments,
                                     NELEM(resource_arguments), &value) ? (int16_t)value : paramErr;
    if (!status) {
        const uint32_t destination = US_TO_SYN68K(&result_handle);
        status = cfp_native_frame(carbon_quicktime_trap_QTNewAtomContainer, &destination, 1, &value) ?
                     (int16_t)value : paramErr;
    }

    const uint32_t resources = CL(resource_handle);
    const uint32_t container = CL(result_handle);
    if (!status) {
        if (!resources || !container)
            status = memFullErr;
        else if (!cfp_native_frame(carbon_quicktime_trap_QTLockContainer, &resources, 1, NULL))
            status = paramErr;
        else
            status = quicktime_stream_resource_candidates(&reference, packetizer, container, resources, resource_type,
                                                           filter);
    }

    if (resources)
        cfp_native_frame(carbon_quicktime_trap_QTDisposeAtomContainer, &resources, 1, NULL);
    if (status && container)
        cfp_native_frame(carbon_quicktime_trap_QTDisposeAtomContainer, &container, 1, NULL);
    quicktime_stream_write_word(result, status ? 0 : container);
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_privFindMediaPacketizer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_search(call, "privFindMediaPacketizer", 0x155c0, true, call->words, call->words[7]);
}

static int carbon_QTSFindMediaPacketizer(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t filter[] = {call->words[0], call->words[1], 0, 0, 0, 0, call->words[2]};
    return quicktime_stream_search(call, "QTSFindMediaPacketizer", 0x15450, true, filter, call->words[3]);
}

static int carbon_QTSFindMediaPacketizerForPayloadID(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t filter[] = {0, 0, 0, 1, call->words[0], 0, call->words[1]};
    return quicktime_stream_search(call, "QTSFindMediaPacketizerForPayloadID", 0x1548c, true, filter, call->words[2]);
}

static int carbon_QTSFindMediaPacketizerForPayloadName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t filter[] = {0, 0, 0, 0, 0, call->words[0], call->words[1]};
    return quicktime_stream_search(call, "QTSFindMediaPacketizerForPayloadName", 0x154d0, true, filter, call->words[2]);
}

static int carbon_QTSFindReassemblerForPayloadID(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t filter[] = {1, call->words[0], 0, call->words[1]};
    return quicktime_stream_search(call, "QTSFindReassemblerForPayloadID", 0x1618c, false, filter, call->words[2]);
}

static int carbon_QTSFindReassemblerForPayloadName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t filter[] = {0, 0, call->words[0], call->words[1]};
    return quicktime_stream_search(call, "QTSFindReassemblerForPayloadName", 0x161c4, false, filter, call->words[2]);
}


static bool quicktime_stream_track_flags(const ROMlib_carbon_reference* reference, uint32_t track, uint32_t handler,
                                        uint32_t* flags, uint8_t* matrix_type)
{
    *flags = 0;
    *matrix_type = 0;
    const uint8_t* environment = ROMlib_carbon_try_guest_memory(0x17b, 1, 0);
    if (environment && (*environment & 4))
        return true;

    _Alignas(4) uint8_t values[4] = {0};
    const uint32_t output = US_TO_SYN68K(values);
    const uint32_t eyes[] = {handler, TICK("eyes"), output};
    const uint32_t ears[] = {handler, TICK("ears"), output + 1};
    const uint32_t edits[] = {track, output + 2, output + 3};
    uint32_t result;
    if (!cfp_private(reference, 0x25f6c, eyes, NELEM(eyes), &result))
        return false;
    if (result)
        values[0] = 0;
    if (!cfp_private(reference, 0x25f6c, ears, NELEM(ears), &result))
        return false;
    if (result)
        values[1] = 0;
    if (!cfp_private(reference, 0x15f44, edits, NELEM(edits), &result) || (int16_t)result)
        return false;
    if (values[2])
        *flags |= 1;
    if (values[3])
        *flags |= 0x20;
    else {
        uint32_t movie, movie_duration, track_duration;
        if (!cfp_native_frame(carbon_quicktime_trap_GetTrackMovie, &track, 1, &movie) ||
            !cfp_native_frame(carbon_quicktime_trap_GetMovieDuration, &movie, 1, &movie_duration) ||
            !cfp_native_frame(carbon_quicktime_trap_GetTrackDuration, &track, 1, &track_duration))
            return false;
        if ((int32_t)track_duration < (int32_t)movie_duration)
            *flags |= 0x20;
    }
    if (values[0]) {
        _Alignas(64) uint32_t matrix[9] = {0};
        const uint32_t matrix_address = US_TO_SYN68K(matrix);
        const uint32_t arguments[] = {track, matrix_address};
        if (!cfp_native_frame(carbon_quicktime_trap_GetTrackMatrix, arguments, NELEM(arguments), NULL) ||
            !cfp_native_frame(carbon_quicktime_trap_GetMatrixType, &matrix_address, 1, &result))
            return false;
        *matrix_type = (uint8_t)result;

        _Alignas(16) uint8_t graphics[12] = {0};
        const uint32_t mode = US_TO_SYN68K(graphics);
        const uint32_t mode_args[] = {handler, mode, mode + 4};
        if (!cfp_private(reference, 0x2602c, mode_args, NELEM(mode_args), &result))
            return false;
        if (!result && (quicktime_stream_read_word(graphics) & ~UINT32_C(0x40)))
            *flags |= 0x10;
        if (!cfp_private(reference, 0x16720, &track, 1, &result))
            return false;
        if ((uint8_t)result)
            *flags |= 2;
    }
    if (values[1]) {
        if (!cfp_native_frame(carbon_quicktime_trap_GetTrackVolume, &track, 1, &result))
            return false;
        if ((int16_t)result != 0x100 && (int16_t)result != 0xff)
            *flags |= 4;
        _Alignas(2) uint16_t balance = 0;
        const uint32_t arguments[] = {handler, US_TO_SYN68K(&balance)};
        if (!cfp_private(reference, 0x260bc, arguments, NELEM(arguments), &result))
            return false;
        if (!result && balance)
            *flags |= 8;
    }
    return true;
}

static int carbon_QTSFindMediaPacketizerForTrack(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSFindMediaPacketizerForTrack";
    const uint32_t track = call->words[0], index = call->words[1], output = call->words[3];
    uint8_t* result = output ? ROMlib_carbon_try_guest_memory(output, 4, 1) : NULL;
    if (!result) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    if (!track) {
        quicktime_stream_write_word(result, 0);
        call->words[0] = (uint32_t)(int32_t)-0x7d3;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, 0x15b98, &reference);
    if (mode != 1)
        return mode == 2;
    uint32_t status;
    if (!cfp_private(&reference, 0x160c8, &track, 1, &status))
        return 0;
    if ((uint8_t)status) {
        quicktime_stream_write_word(result, 0);
        call->words[0] = (uint32_t)(int32_t)-0x7d3;
        return 1;
    }

    uint32_t media, handler;
    _Alignas(16) uint8_t description[16] = {0};
    const uint32_t description_address = US_TO_SYN68K(description);
    if (!cfp_native_frame(carbon_quicktime_trap_GetTrackMedia, &track, 1, &media) ||
        !cfp_native_frame(carbon_quicktime_trap_GetMediaHandler, &media, 1, &handler))
        return 0;
    const uint32_t describe[] = {media, description_address, 0, 0};
    if (!cfp_native_frame(carbon_quicktime_trap_GetMediaHandlerDescription, describe, NELEM(describe), NULL) ||
        !cfp_native_frame(carbon_quicktime_trap_GetMoviesError, NULL, 0, &status))
        return 0;
    if ((int16_t)status) {
        call->words[0] = (uint32_t)(int32_t)(int16_t)status;
        return 1;
    }

    const uint32_t allocate[] = {4, 0, 0};
    uint32_t handle;
    if (!cfp_native_frame(carbon_QTSNewHandle, allocate, NELEM(allocate), &handle) || !handle) {
        call->words[0] = (uint32_t)(int32_t)(MemError() ? MemError() : memFullErr);
        return 1;
    }

    Handle scratch = (Handle)SYN68K_TO_US(handle);
    uint32_t count = 1, format = 0;
    bool handled = index || cfp_native_frame(carbon_quicktime_trap_GetMediaSampleDescriptionCount, &media, 1, &count);
    for (uint32_t i = 1; handled && i && (int32_t)i <= (int32_t)count; ++i) {
        const uint32_t describe_sample[] = {media, index ? index : i, handle};
        handled = cfp_native_frame(carbon_quicktime_trap_GetMediaSampleDescription, describe_sample,
                                   NELEM(describe_sample), NULL) &&
                  cfp_native_frame(carbon_quicktime_trap_GetMoviesError, NULL, 0, &status);
        if (!handled || (int16_t)status)
            break;
        if (GetHandleSize(scratch) < 8) {
            status = paramErr;
            break;
        }
        const uint32_t sample_format = quicktime_stream_read_word((uint8_t*)STARH(scratch) + 4);
        format = i == 1 || sample_format == format ? sample_format : 0;
    }
    if (handled && !(int16_t)status) {
        uint32_t flags;
        if (quicktime_stream_track_flags(&reference, track, handler, &flags, description + 12)) {
            quicktime_stream_write_word(description + 4, format);
            quicktime_stream_write_word(description + 8, flags);
            const uint32_t filter[] = {description_address, index ? handle : 0, index ? 0 : track, 0, 0, 0,
                                       call->words[2]};
            handled = quicktime_stream_search(call, name, 0x15b98, true, filter, output);
        }
        else {
            DisposHandle(scratch);
            return quicktime_stream_fallback(name, call);
        }
    }
    else if (handled)
        call->words[0] = (uint32_t)(int32_t)(int16_t)status;
    DisposHandle(scratch);
    return handled;
}

#endif
