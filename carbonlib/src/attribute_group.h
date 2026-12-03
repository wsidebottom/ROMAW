/*+===================================================================
  File:      attribute_group.h

  Summary:   PowerPC AttributeGroup adapters for classic tagged records.

  Classes:   None.

  Functions: AttributeGroup capacity, record, comparison and iterator adapters.

  Origin:    Mac OS 9.2.2 AttributeGroup PEF and ROMAW guest-memory accessors.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATTRIBUTE_GROUP_H
#define ROMAW_CARBON_ATTRIBUTE_GROUP_H

enum { ag_header_size = 16, ag_attribute_header_size = 8 };

typedef struct {
    uint32_t length, count;
    Byte* bytes;
} ag_group;

static void* ag_memory(uint32_t address, size_t length, bool write)
{
    return address && length <= (uint64_t)UINT32_MAX + 1 - address
               ? ROMlib_carbon_try_guest_memory(address, length, write)
               : NULL;
}

static bool ag_record(const Byte* bytes, uint32_t length, uint32_t offset, uint32_t* span, uint32_t* payload)
{
    if (offset > length || length - offset < ag_attribute_header_size)
        return false;
    const uint32_t packed = font_read32(bytes + offset + 4), padding = packed >> 30;
    *span = packed << 2;
    if (*span < ag_attribute_header_size + padding || *span > length - offset)
        return false;
    *payload = *span - ag_attribute_header_size - padding;
    return true;
}

static bool ag_open(uint32_t address, bool write, ag_group* group)
{
    const Byte* header = ag_memory(address, ag_header_size, false);
    if (!header)
        return false;
    const uint32_t length = font_read32(header + 4), count = font_read32(header + 12);
    if (length < ag_header_size || (length & 3) || count > (length - ag_header_size) / ag_attribute_header_size)
        return false;
    Byte* bytes = ag_memory(address, length, write);
    if (!bytes)
        return false;
    uint32_t cursor = ag_header_size;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t span, payload;
        if (!ag_record(bytes, length, cursor, &span, &payload))
            return false;
        cursor += span;
    }
    if (cursor != length)
        return false;
    *group = (ag_group){length, count, bytes};
    return true;
}

static uint32_t ag_store_checksum(Byte* group, uint32_t length)
{
    /* The classic sum excludes the checksum and first attribute tag. */
    uint32_t checksum = font_read32(group) + length + font_read32(group + 12);
    for (uint32_t offset = 20; offset < length; offset += 4)
        checksum += font_read32(group + offset);
    checksum &= UINT32_C(0x3fffffff);
    font_store32(group + 8, checksum);
    return checksum;
}

static int ag_return(ROMlib_carbon_ppc_frame* call, uint32_t result)
{
    call->words[0] = result;
    return 1;
}

static int ag_capacity(ROMlib_carbon_ppc_frame* call, uint32_t header)
{
    const uint32_t count = call->words[0];
    if (count > (UINT32_MAX - header) / ag_attribute_header_size)
        return ag_return(call, 0);
    const uint32_t spilled = count > 7 ? count - 7 : 0;
    const Byte* words = NULL;
    if (spilled) {
        if (!call->stack || call->stack > UINT32_MAX - 0x38)
            return 0;
        words = ag_memory(call->stack + 0x38, (size_t)spilled * 4, false);
        if (!words)
            return 0;
    }
    uint64_t total = header + count * ag_attribute_header_size;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t size = i < 7 ? call->words[i + 1] : font_read32(words + (i - 7) * 4);
        total += ((uint64_t)size + 3) & ~UINT64_C(3);
        if (total > UINT32_MAX)
            return ag_return(call, 0);
    }
    return ag_return(call, (uint32_t)total);
}

static int carbon_AGComputeByteCapacity(ROMlib_carbon_ppc_frame* call)
{
    return ag_capacity(call, ag_header_size);
}

static int carbon_AGComputeIncrementalCapacity(ROMlib_carbon_ppc_frame* call)
{
    return ag_capacity(call, 0);
}

static int carbon_AGPrepare(ROMlib_carbon_ppc_frame* call)
{
    Byte* bytes = ag_memory(call->words[0], ag_header_size, true);
    if (!bytes)
        return 0;
    font_store32(bytes, call->words[1]);
    font_store32(bytes + 4, ag_header_size);
    font_store32(bytes + 8, 0);
    font_store32(bytes + 12, 0);
    return 1;
}

static int carbon_AGAddAttribute(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0], tag = call->words[1], size = call->words[2], input = call->words[3];
    ag_group group;
    if (!ag_open(address, false, &group))
        return 0;
    const uint64_t aligned = ((uint64_t)size + 3) & ~UINT64_C(3);
    const uint64_t length = group.length + ag_attribute_header_size + aligned;
    if (length > UINT32_MAX || length > UINT32_MAX - address)
        return ag_return(call, 0);
    Byte* bytes = ag_memory(address, (size_t)length, true);
    const Byte* source = input && size ? ag_memory(input, size, false) : NULL;
    if (!bytes || (input && size && !source))
        return 0;
    Byte* attribute = bytes + group.length;
    Byte* value = attribute + ag_attribute_header_size;
    const uint32_t padding = (uint32_t)aligned - size;
    if (source)
        memmove(value, source, size);
    memset(value + size, 0, padding);
    font_store32(attribute, tag);
    font_store32(attribute + 4, (padding << 30) | ((ag_attribute_header_size + (uint32_t)aligned) >> 2));
    font_store32(bytes + 4, (uint32_t)length);
    font_store32(bytes + 12, group.count + 1);
    return ag_return(call, address + group.length + ag_attribute_header_size);
}

static uint32_t ag_find(const ag_group* group, uint32_t tag, uint32_t* payload)
{
    uint32_t offset = ag_header_size;
    for (uint32_t i = 0; i < group->count; ++i) {
        uint32_t span;
        if (!ag_record(group->bytes, group->length, offset, &span, payload))
            break;
        if (font_read32(group->bytes + offset) == tag)
            return offset;
        offset += span;
    }
    return 0;
}

static int carbon_AGFindAttribute(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0], output = call->words[2];
    ag_group group;
    if (!ag_open(address, false, &group))
        return 0;
    uint32_t payload;
    const uint32_t offset = ag_find(&group, call->words[1], &payload);
    if (!offset)
        return ag_return(call, 0);
    Byte* size = ag_memory(output, 4, true);
    if (output && !size)
        return 0;
    font_store32(size, payload);
    return ag_return(call, address + offset + ag_attribute_header_size);
}

static int carbon_AGComputeChecksum(ROMlib_carbon_ppc_frame* call)
{
    ag_group group;
    return ag_open(call->words[0], true, &group) ? ag_return(call, ag_store_checksum(group.bytes, group.length)) : 0;
}

static int ag_get_word(ROMlib_carbon_ppc_frame* call, uint32_t offset)
{
    const Byte* header = ag_memory(call->words[0], ag_header_size, false);
    return header ? ag_return(call, font_read32(header + offset)) : 0;
}

static int carbon_AGGetType(ROMlib_carbon_ppc_frame* call)
{
    return ag_get_word(call, 0);
}

static int carbon_AGGetLength(ROMlib_carbon_ppc_frame* call)
{
    return ag_get_word(call, 4);
}

static int carbon_AGGetChecksum(ROMlib_carbon_ppc_frame* call)
{
    return ag_get_word(call, 8);
}

static int carbon_AGSetType(ROMlib_carbon_ppc_frame* call)
{
    ag_group group;
    if (!ag_open(call->words[0], true, &group))
        return 0;
    font_store32(group.bytes, call->words[1]);
    return ag_return(call, ag_store_checksum(group.bytes, group.length));
}

static int carbon_AGSetTag(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    ag_group group;
    if (!ag_open(address, true, &group))
        return 0;
    uint32_t payload;
    const uint32_t offset = ag_find(&group, call->words[1], &payload);
    if (!offset)
        return ag_return(call, 0);
    font_store32(group.bytes + offset, call->words[2]);
    ag_store_checksum(group.bytes, group.length);
    return ag_return(call, address + offset + ag_attribute_header_size);
}

static int carbon_AGIdentical(ROMlib_carbon_ppc_frame* call)
{
    ag_group a, b;
    if (!ag_open(call->words[0], false, &a) || !ag_open(call->words[1], false, &b))
        return 0;
    return ag_return(call, a.length == b.length && !memcmp(a.bytes, b.bytes, a.length));
}

static bool ag_contains_record(const ag_group* group, const Byte* record, uint32_t length)
{
    uint32_t offset = ag_header_size;
    for (uint32_t i = 0; i < group->count; ++i) {
        uint32_t span, payload;
        if (!ag_record(group->bytes, group->length, offset, &span, &payload))
            return false;
        if (span == length && !memcmp(record, group->bytes + offset, span))
            return true;
        offset += span;
    }
    return false;
}

static int carbon_AGCongruent(ROMlib_carbon_ppc_frame* call)
{
    ag_group a, b;
    if (!ag_open(call->words[0], false, &a) || !ag_open(call->words[1], false, &b))
        return 0;
    if (a.length != b.length || a.count != b.count || font_read32(a.bytes + 8) != font_read32(b.bytes + 8))
        return ag_return(call, 0);
    uint32_t offset = ag_header_size;
    for (uint32_t i = 0; i < a.count; ++i) {
        uint32_t span, payload;
        if (!ag_record(a.bytes, a.length, offset, &span, &payload) || !ag_contains_record(&b, a.bytes + offset, span))
            return ag_return(call, 0);
        offset += span;
    }
    return ag_return(call, 1);
}

static int carbon_AGBeginIteration(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    ag_group group;
    Byte* iterator = ag_memory(call->words[1], 8, true);
    if (!iterator || !ag_open(address, false, &group))
        return 0;
    font_store32(iterator, address);
    font_store32(iterator + 4, group.count ? address + ag_header_size : 0);
    return ag_return(call, group.count);
}

static int carbon_AGNextAttribute(ROMlib_carbon_ppc_frame* call)
{
    Byte* iterator = ag_memory(call->words[0], 8, true);
    if (!iterator)
        return 0;
    const uint32_t address = font_read32(iterator), cursor = font_read32(iterator + 4);
    if (!cursor)
        return ag_return(call, 0);
    ag_group group;
    uint32_t span, payload;
    if (!ag_open(address, false, &group) || cursor < address + ag_header_size ||
        !ag_record(group.bytes, group.length, cursor - address, &span, &payload))
        return 0;
    Byte* tag = ag_memory(call->words[1], 4, true);
    Byte* size = ag_memory(call->words[2], 4, true);
    if ((call->words[1] && !tag) || (call->words[2] && !size))
        return 0;
    font_store32(tag, font_read32(group.bytes + cursor - address));
    font_store32(size, payload);
    font_store32(iterator + 4, cursor - address + span < group.length ? cursor + span : 0);
    return ag_return(call, cursor + ag_attribute_header_size);
}

#endif
