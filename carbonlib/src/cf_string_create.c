/*+===================================================================
  File:      cf_string_create.c

  Summary:   CoreFoundation 1.4 string construction, mutation and finalization with saved character decoding.

  Classes:   None.

  Functions: ROMlib_cfstring_append, ROMlib_cfstring_append_characters, ROMlib_cfstring_append_cstring,
             ROMlib_cfstring_append_pascal, ROMlib_cfstring_bytes, ROMlib_cfstring_characters,
             ROMlib_cfstring_characters_no_copy, ROMlib_cfstring_create_mutable, ROMlib_cfstring_cstring,
             ROMlib_cfstring_cstring_no_copy, ROMlib_cfstring_delete, ROMlib_cfstring_from_external,
             ROMlib_cfstring_funnel,
             ROMlib_cfstring_insert, ROMlib_cfstring_mutable_copy, ROMlib_cfstring_mutable_external,
             ROMlib_cfstring_pascal, ROMlib_cfstring_pascal_no_copy, ROMlib_cfstring_replace,
             ROMlib_cfstring_replace_all, ROMlib_cfstring_resize, ROMlib_cfstring_set_external, ROMlib_cfstring_substring,
             ROMlib_cfstring_try_create, ROMlib_cfstring_try_finalize

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* CoreFoundation 1.4 string layouts and ownership use native workers.
   Character encoding conversion shares the live guest decoder. */
#include "cf_batch.h"
#include <limits.h>

int ROMlib_cfstring_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object)
{
    if (!cfp_is_original_callback(reference, finalize, 0x1d2c, 0x35e30))
        return 0;
    uint32 flags;
    if (!cfp_get(object + 4, &flags))
        return -1;
    const uint32 kind = flags & 0x60;
    if (!(kind & 0x20))
        return 1;
    const int mutable = (flags & 1) != 0;
    uint32 contents, owner = 0;
    if (!cfp_get(object + 8, &contents))
        return -1;
    if (kind == 0x60 && (contents || mutable)) {
        const uint32 offset = mutable ? 24 : (flags & 5) == 4 ? 12 : 16;
        if (!cfp_get(object + offset, &owner))
            return -1;
    }
    if (contents) {
        uint32 allocator = owner;
        if (kind != 0x60 && !cfp_call("CFGetAllocator", &object, 1, &allocator))
            return -1;
        const uint32 args[] = {allocator, contents};
        if (!cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL))
            return -1;
    }
    return (!owner || cfp_call("CFRelease", &owner, 1, NULL)) ? 1 : -1;
}

static int string_length(uint32 string, uint32* length)
{
    if (!string || !cfp_call("CFStringGetLength", &string, 1, length))
        return 0;
    return (int32)*length >= 0 || cfp_failure("Native Carbon string length is invalid");
}

static int string_c_length(uint32 bytes, uint32* length)
{
    for (uint32 index = 0; index < INT32_MAX; ++index) {
        if (bytes > UINT32_MAX - index)
            break;
        const uint8* byte = ROMlib_carbon_guest_memory(bytes + index, 1, 0);
        if (!byte)
            return 0;
        if (!*byte) {
            *length = index;
            return 1;
        }
    }
    return cfp_failure("Native Carbon C string exceeds the guest address range");
}

struct immutable_string_input {
    uint32 bytes;
    uint32 count;
    uint32 deallocator;
    int unicode;
    int prefix;
    int terminator;
    int no_copy;
    int narrow;
};

struct decoded_string {
    uint32 bytes;
    Byte ascii;
    Byte owns_buffer;
    Byte reserved[2];
    uint32 allocator;
    uint32 count;
    Byte scratch[1008];
};

static int string_deallocate_bytes(uint32 allocator, uint32 bytes)
{
    const uint32 args[] = {allocator, bytes};
    return !bytes || cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
}

static uint32 string_make_immutable(const ROMlib_carbon_reference* reference, uint32 allocator,
                                    const struct immutable_string_input* input)
{
    const int unicode = input->unicode && !input->narrow;
    const int prefix = input->no_copy ? input->prefix : !unicode && (input->prefix || input->count <= 255);
    const int terminator = input->no_copy ? input->terminator : input->terminator || !unicode;
    const uint64 payload = (uint64)input->count * (unicode ? 2u : 1u);
    const uint64 extent = payload + prefix + terminator;
    const int external_narrowing = input->narrow && extent >= 0x3f0;
    const uint32 null_allocator = cfp_toc(reference, 0x316c);
    const uint32 kind = external_narrowing ? 0x20 : !input->no_copy ? 0
                         : input->deallocator == allocator ? 0x20
                         : input->deallocator == null_allocator ? 0x40 : 0x60;
    const unsigned owner_offset = prefix ? 12 : 16;
    const unsigned header = kind ? owner_offset - 8 + (kind == 0x60 ? 4 : 0) : prefix ? 0 : 4;
    const uint64 extra = header + (kind ? 0 : extent);
    if (extra > INT32_MAX - 12 || extent > INT32_MAX)
        return 0;

    const uint32 create[] = {allocator, cfp_toc(reference, 0x990), (uint32)extra, 0};
    uint32 string;
    if (!cfp_call("_CFRuntimeCreateInstance", create, NELEM(create), &string) || !string)
        return 0;
    uint32 flags, storage = input->bytes, retained = 0;
    if (!cfp_get(string + 4, &flags))
        goto failed;
    if (external_narrowing) {
        const uint32 allocate[] = {allocator, (uint32)extent, 0};
        storage = 0;
        if (!cfp_call("CFAllocatorAllocate", allocate, NELEM(allocate), &storage) || !storage)
            goto failed;
    }
    if (!input->no_copy) {
        Byte* destination = extent ? ROMlib_carbon_guest_memory(kind ? storage : string + (prefix ? 8 : 12),
                                                               (size_t)extent, 1)
                                   : NULL;
        if (extent && !destination)
            goto failed;
        if (prefix)
            *destination++ = (Byte)input->count;
        if (payload) {
            const uint32 source_bytes = input->count * (input->unicode ? 2u : 1u);
            const Byte* source = ROMlib_carbon_guest_memory(input->bytes + input->prefix, source_bytes, 0);
            if (!source)
                goto failed;
            if (input->narrow) {
                for (uint32 i = 0; i < input->count; ++i)
                    destination[i] = source[i * 2 + 1];
            }
            else
                memmove(destination, source, (size_t)payload);
        }
        if (terminator)
            destination[payload] = 0;
    }
    if (kind && !cfp_write(string + 8, storage))
        goto failed;
    if (!prefix && !cfp_write(string + (kind ? 12 : 8), input->count))
        goto failed;
    if (kind == 0x60 &&
        (!cfp_call("CFRetain", &input->deallocator, 1, &retained) || !retained ||
         !cfp_write(string + owner_offset, retained)))
        goto failed;
    if (!cfp_write(string + 4, (flags & ~0x7fu) | kind | (unicode ? 0x10 : 0) |
                              (terminator ? 8 : 0) | (prefix ? 4 : 0)))
        goto failed;
    return string;

failed:
    if (retained)
        cfp_call("CFRelease", &retained, 1, NULL);
    if (external_narrowing && storage != input->bytes)
        string_deallocate_bytes(allocator, storage);
    cfp_call("CFRelease", &string, 1, NULL);
    return 0;
}

static Byte* string_decode_buffer(struct decoded_string* decoded, uint32 size)
{
    uint32 storage = US_TO_SYN68K(decoded->scratch);
    Byte* output = decoded->scratch;
    if (size > sizeof(decoded->scratch)) {
        uint32 allocator;
        if (!cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
            return NULL;
        const uint32 args[] = {allocator, size, 0};
        if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &storage) || !storage)
            return NULL;
        output = ROMlib_carbon_guest_memory(storage, size, 1);
        if (!output) {
            string_deallocate_bytes(allocator, storage);
            return NULL;
        }
        decoded->allocator = CL(allocator);
        decoded->owns_buffer = 1;
    }
    decoded->bytes = CL(storage);
    return output;
}

static int string_decode_utf16(uint32 bytes, uint32 length, int always_unicode,
                               struct decoded_string* decoded, Byte* borrows_input)
{
    const Byte* input = length ? ROMlib_carbon_guest_memory(bytes, length, 0) : NULL;
    if (length && !input)
        return 0;
    const int big_endian_bom = length >= 2 && input[0] == 0xfe && input[1] == 0xff;
    const int little_endian_bom = length >= 2 && input[0] == 0xff && input[1] == 0xfe;
    const unsigned bom = big_endian_bom || little_endian_bom ? 2 : 0;
    const uint32 count = (length - bom) / 2;
    const unsigned high = little_endian_bom ? 1 : 0, low = 1 - high;
    int ascii = !always_unicode;
    if (ascii) {
        for (uint32 i = 0; i < count; ++i) {
            const Byte* unit = input + bom + i * 2;
            if (unit[high] || unit[low] > 127) {
                ascii = 0;
                break;
            }
        }
    }
    decoded->ascii = ascii;
    decoded->count = CL(count);
    *borrows_input = !ascii && !bom;
    if (*borrows_input) {
        decoded->bytes = CL(bytes);
        return 1;
    }

    const uint32 size = count * (ascii ? 1u : 2u);
    Byte* output = string_decode_buffer(decoded, size);
    if (!output)
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        const Byte* unit = input + bom + i * 2;
        if (ascii)
            output[i] = unit[low];
        else {
            output[i * 2] = unit[high];
            output[i * 2 + 1] = unit[low];
        }
    }
    return 1;
}

static int string_decode_utf8(const ROMlib_carbon_reference* reference, uint32 bytes, uint32 length,
                              int always_unicode, struct decoded_string* decoded)
{
    const Byte* input = length ? ROMlib_carbon_guest_memory(bytes, length, 0) : NULL;
    if (length && !input)
        return -1;
    int ascii = !always_unicode;
    if (ascii) {
        uint32 i = 0;
        while (i < length && input[i] < 128)
            ++i;
        ascii = i == length;
    }
    decoded->ascii = ascii;
    if (ascii) {
        Byte* output = string_decode_buffer(decoded, length);
        if (!output)
            return -1;
        if (length)
            memmove(output, input, length);
        decoded->count = CL(length);
        return 1;
    }

    uint32 callback = cfp_toc(reference, 0x9b0);
    if (!callback) {
        const uint32 encoding = 0x08000100;
        uint32 converter;
        if (!ROMlib_carbon_cf_encoding_converter(reference, encoding, &converter) || !converter ||
            !cfp_get(converter + 4, &callback))
            return -1;
        if (!cfp_write(US_TO_SYN68K(reference->toc) + 0x9b0, callback))
            return -1;
    }
    if (!cfp_is_original_callback(reference, callback, 0x1f64, 0x4d50c))
        return 0;
    if (length > INT32_MAX / 2)
        return -1;
    Byte* output = string_decode_buffer(decoded, length * 2);
    if (!output)
        return -1;

    /* The unflagged CoreFoundation 1.4 callback consumes the number of
       trailing bytes selected by its live table and replaces values above
       U+10FFFF. It emits individual UTF-16 surrogate code units unchanged. */
    const Byte* toc = reference->toc;
    uint32 consumed = 0, count = 0;
    while (consumed < length) {
        uint32 value = input[consumed++];
        const unsigned extra = toc[0x5834 + value];
        if (extra > 5 || extra > length - consumed)
            goto incomplete;
        for (unsigned i = 0; i < extra; ++i)
            value = (value << 6) + input[consumed++];
        uint32 bias;
        memcpy(&bias, toc + 0x581c + extra * 4, 4);
        value -= CL(bias);
        if (value > 0x10ffff)
            value = 0xfffd;
        if (value > 0xffff) {
            value -= 0x10000;
            const uint16 high = CW(0xd800 + (value >> 10));
            memcpy(output + count++ * 2, &high, sizeof(high));
            value = 0xdc00 + (value & 0x3ff);
        }
        const uint16 unit = CW(value);
        memcpy(output + count++ * 2, &unit, sizeof(unit));
    }
    decoded->count = CL(count);
    return 1;

incomplete:
    if (decoded->owns_buffer)
        string_deallocate_bytes(CL(decoded->allocator), CL(decoded->bytes));
    decoded->bytes = decoded->count = 0;
    decoded->owns_buffer = 0;
    return -1;
}

static int string_decode_nonlossy_ascii(uint32 bytes, uint32 length, struct decoded_string* decoded)
{
    decoded->ascii = 0;
    if (!length)
        return 1;
    if (length > INT32_MAX / 2)
        return 0;
    const Byte* input = ROMlib_carbon_guest_memory(bytes, length, 0);
    if (!input)
        return 0;
    Byte* output = string_decode_buffer(decoded, length * 2);
    if (!output)
        return 0;

    uint32 cursor = 0, count = 0;
    while (cursor < length) {
        uint32 value = input[cursor++];
        if (value == 0x5c) {
            if (cursor == length)
                goto truncated;
            value = input[cursor++];
            if (value == 'u' || value == 'U') {
                if (length - cursor < 4)
                    goto truncated;
                value = 0;
                for (unsigned i = 0; i < 4; ++i) {
                    const uint32 digit = input[cursor++];
                    const Byte part = digit >= '0' && digit <= '9' ? digit - '0' :
                                      digit - (digit >= 'a' ? 'a' : 'A') + 10;
                    value = (value << 4) | part;
                }
            }
            else if (value != 0x5c) {
                if (length - cursor < 2)
                    goto truncated;
                const uint32 high = value - '0';
                const uint32 middle = (uint32)input[cursor++] - '0';
                const uint32 low = (uint32)input[cursor++] - '0';
                value = (((high << 3) | middle) << 3) | low;
            }
        }
        const uint16 unit = CW(value);
        memcpy(output + count++ * 2, &unit, sizeof(unit));
    }
    decoded->count = CL(count);
    return 1;

truncated:
    if (decoded->owns_buffer)
        string_deallocate_bytes(CL(decoded->allocator), CL(decoded->bytes));
    return 0;
}

static int string_decode_multibyte(const ROMlib_carbon_reference* reference, uint32 bytes, uint32 length,
                                    uint32 encoding, struct decoded_string* decoded)
{
    /* Preserve the original preference initialization on a cold conversion. */
    if (cfp_toc(reference, 0x9a8) == UINT32_MAX)
        return 0;
    uint32 capacity;
    if (!ROMlib_carbon_cf_decoded_length(reference, encoding, bytes, length, &capacity) ||
        capacity > INT32_MAX / 2 || !string_decode_buffer(decoded, capacity * 2))
        return -1;
    const uint32 preference = cfp_toc(reference, 0x9a8);
    const uint32 args[] = {encoding, preference ? 0x401 : 1, bytes, length, 0, CL(decoded->bytes),
                           capacity < sizeof(decoded->scratch) / 2 ? sizeof(decoded->scratch) / 2 : capacity,
                           US_TO_SYN68K(&decoded->count)};
    uint32 status;
    if (!cfp_private(reference, 0x45440, args, NELEM(args), &status) || status ||
        CL(decoded->count) > args[6]) {
        if (decoded->owns_buffer)
            string_deallocate_bytes(CL(decoded->allocator), CL(decoded->bytes));
        return -1;
    }
    return 1;
}

static int string_decode_registered(const ROMlib_carbon_reference* reference, uint32 bytes, uint32 length,
                                    uint32 encoding, int always_unicode, struct decoded_string* decoded)
{
    if (!length)
        return 0;
    uint32 converter;
    if (!ROMlib_carbon_cf_encoding_converter(reference, encoding, &converter))
        return -1;
    if (!converter)
        return 0;
    const Byte* converter_width = ROMlib_carbon_guest_memory(converter + 12, 1, 0);
    const Byte* input = ROMlib_carbon_guest_memory(bytes, length, 0);
    if (!converter_width || !input)
        return -1;
    const int ascii_compatible = ROMlib_carbon_cf_encoding_accepts_ascii(encoding);
    const int japanese = *converter_width != 1 && encoding == 1;
    int ascii = !always_unicode && (ascii_compatible || japanese);
    if (ascii) {
        uint32 count = 0;
        while (count < length && input[count] < 128 && (!japanese || input[count] != 0x5c))
            ++count;
        ascii = count == length;
    }
    if (!ascii && *converter_width != 1)
        return string_decode_multibyte(reference, bytes, length, encoding, decoded);
    if (!ascii && length > INT32_MAX / 2)
        return -1;

    Byte* output = string_decode_buffer(decoded, length * (ascii ? 1u : 2u));
    if (!output)
        return -1;
    decoded->ascii = ascii;
    decoded->count = CL(length);
    if (ascii) {
        memmove(output, input, length);
        return 1;
    }

    for (uint32 i = 0; i < length; ++i) {
        const uint32 character = input[i];
        if ((character < 128 && ascii_compatible) || encoding == 0x600 || encoding == 0x201) {
            output[i * 2] = 0;
            output[i * 2 + 1] = (Byte)character;
            continue;
        }
        uint32 callback, converted;
        const uint32 args[] = {0, character, US_TO_SYN68K(output + i * 2)};
        if (!cfp_get(converter + 4, &callback) || !cfp_callback(callback, args, NELEM(args), &converted) ||
            !(converted & 255)) {
            if (decoded->owns_buffer)
                string_deallocate_bytes(CL(decoded->allocator), CL(decoded->bytes));
            return -1;
        }
    }
    return 1;
}

static int string_decode(const ROMlib_carbon_reference* reference, uint32 bytes, uint32 length, uint32 encoding,
                         int always_unicode, struct decoded_string* decoded, Byte* borrows_input)
{
    if (encoding == 0x100)
        return string_decode_utf16(bytes, length, always_unicode, decoded, borrows_input);
    if (encoding == 0xbff)
        return string_decode_nonlossy_ascii(bytes, length, decoded);
    if (encoding == 0x08000100) {
        const int native = string_decode_utf8(reference, bytes, length, always_unicode, decoded);
        if (native)
            return native > 0;
    }
    else {
        const int native = string_decode_registered(reference, bytes, length, encoding, always_unicode, decoded);
        if (native)
            return native > 0;
    }
    const uint32 args[] = {bytes, length, encoding, always_unicode, US_TO_SYN68K(decoded),
                           US_TO_SYN68K(borrows_input)};
    uint32 ok;
    return cfp_private(reference, 0x407c4, args, NELEM(args), &ok) && (ok & 255);
}

uint32 ROMlib_cfstring_funnel(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 bytes, uint32 length,
                            uint32 encoding, uint32 external, uint32 reduce_unicode, uint32 has_pascal,
                            uint32 terminated, uint32 no_copy, uint32 deallocator)
{
    if (length > INT32_MAX || length < (has_pascal != 0) || (length && (!bytes || bytes > UINT32_MAX - length)))
        return 0;
    if (!allocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
        return 0;
    if (deallocator == UINT32_MAX)
        deallocator = allocator;
    else if (!deallocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &deallocator))
        return 0;
    const uint32 null_allocator = cfp_toc(reference, 0x316c);
    const uint32 empty = cfp_toc(reference, 0x998);
    if (!length && empty && allocator == cfp_toc(reference, 0x3164)) {
        uint32 retained;
        return (!no_copy || deallocator == null_allocator || string_deallocate_bytes(deallocator, bytes)) &&
                       cfp_call("CFRetain", &empty, 1, &retained)
                   ? retained
                   : 0;
    }

    const Byte* original = length ? ROMlib_carbon_guest_memory(bytes, length, 0) : NULL;
    if (length && !original)
        return 0;
    struct immutable_string_input input = {bytes, length - (has_pascal != 0), deallocator, encoding == 0x100,
                                           has_pascal != 0, terminated != 0, no_copy != 0, 0};
    int direct = input.unicode && !external;
    if (!input.unicode) {
        uint32 internal = cfp_toc(reference, 0x3a70);
        if (internal == UINT32_MAX && !cfp_private(reference, 0x357c4, NULL, 0, NULL))
            return 0;
        internal = cfp_toc(reference, 0x3a70);
        direct = encoding == internal;
        if (!direct && ROMlib_carbon_cf_encoding_accepts_ascii(encoding)) {
            uint32 i = 0;
            while (i < length && original[i] < 128)
                ++i;
            direct = i == length;
        }
    }
    if (direct) {
        if (input.unicode && input.prefix)
            return 0;
        if (input.unicode) {
            input.count = length / 2;
            if (reduce_unicode) {
                uint32 i = 0;
                while (i < input.count && !original[2 * i] && original[2 * i + 1] < 128)
                    ++i;
                if (i == input.count) {
                    input.narrow = 1;
                    input.no_copy = 0;
                }
            }
        }
        const uint32 result = string_make_immutable(reference, allocator, &input);
        if (result && input.narrow && no_copy && deallocator != null_allocator &&
            !string_deallocate_bytes(deallocator, bytes)) {
            cfp_call("CFRelease", &result, 1, NULL);
            return 0;
        }
        return result;
    }

    _Alignas(1024) struct decoded_string decoded = {0};
    Byte borrows_input = 0;
    if (!string_decode(reference, bytes + input.prefix, input.count, encoding, 0, &decoded, &borrows_input))
        return 0;
    input.unicode = !decoded.ascii;
    if (borrows_input) {
        if (input.unicode)
            input.count /= 2;
        return string_make_immutable(reference, allocator, &input);
    }

    input.bytes = CL(decoded.bytes);
    input.count = CL(decoded.count);
    input.prefix = input.terminator = 0;
    const uint32 decoder_allocator = CL(decoded.allocator);
    if (input.count > INT32_MAX / (input.unicode ? 2u : 1u) || (input.count && !input.bytes)) {
        if (decoded.owns_buffer)
            string_deallocate_bytes(decoder_allocator, input.bytes);
        return 0;
    }
    if (input.no_copy && deallocator != null_allocator && !string_deallocate_bytes(deallocator, bytes)) {
        if (decoded.owns_buffer)
            string_deallocate_bytes(decoder_allocator, input.bytes);
        return 0;
    }
    input.deallocator = allocator;
    input.no_copy = decoded.owns_buffer && decoder_allocator == allocator && input.unicode;
    const uint32 result = string_make_immutable(reference, allocator, &input);
    if (decoded.owns_buffer && (!input.no_copy || !result) &&
        !string_deallocate_bytes(decoder_allocator, input.bytes)) {
        if (result)
            cfp_call("CFRelease", &result, 1, NULL);
        return 0;
    }
    return result;
}

uint32 ROMlib_cfstring_bytes(uint32 allocator, uint32 bytes, uint32 length, uint32 encoding, uint32 external)
{
    uint32 arguments[] = {allocator, bytes, length, encoding, external}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithBytes", 0x37928, arguments, 5, &reference, &result))
        result = ROMlib_cfstring_funnel(&reference, allocator, bytes, length, encoding, external, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_cstring(uint32 allocator, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {allocator, bytes, encoding}, result = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCString", 0x37748, arguments, 3, &reference, &result) &&
        string_c_length(bytes, &length))
        result = ROMlib_cfstring_funnel(&reference, allocator, bytes, length, encoding, 0, 0, 0, 1, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_cstring_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator)
{
    uint32 arguments[] = {allocator, bytes, encoding, deallocator}, result = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCStringNoCopy", 0x37814, arguments, 4, &reference, &result) &&
        string_c_length(bytes, &length))
        result = ROMlib_cfstring_funnel(&reference, allocator, bytes, length, encoding, 0, 0, 0, 1, 1, deallocator);
    return result;
}

uint32 ROMlib_cfstring_pascal(uint32 allocator, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {allocator, bytes, encoding}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithPascalString", 0x376fc, arguments, 3, &reference, &result)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length) {
            result = ROMlib_cfstring_funnel(&reference, allocator, bytes, *length + 1, encoding, 0, 0, 1, 0, 0, UINT32_MAX);
            /* Carbon's control title API passes an explicit TextEncoding
               variant. The installed Unicode TOC may lack its CF mapping. */
            if (!result && (encoding == 0x10000 || encoding == 0x20000)) {
                static const struct {
                    uint16_t value, base, accent;
                } roman[] = {

#include "disk-images/src/macroman.inc"
                };
                const uint8* text = ROMlib_carbon_guest_memory(bytes, *length + 1, 0);
                if (!text)
                    return 0;
                _Alignas(512) uint16_t characters[255];
                for (unsigned i = 0; i < text[0]; ++i) {
                    const unsigned byte = text[i + 1];
                    uint16_t character = byte < 128 ? byte : roman[byte - 128].value;
                    if (byte == 0xdb && encoding == 0x10000)
                        character = 0xa4;
                    characters[i] = CW(character);
                }
                result = ROMlib_cfstring_characters(allocator, US_TO_SYN68K(characters), text[0]);
            }
        }
    }
    return result;
}

uint32 ROMlib_cfstring_pascal_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator)
{
    uint32 arguments[] = {allocator, bytes, encoding, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithPascalStringNoCopy", 0x377c8, arguments, 4, &reference, &result)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length)
            result = ROMlib_cfstring_funnel(&reference, allocator, bytes, *length + 1, encoding, 0, 0, 1, 0, 1, deallocator);
    }
    return result;
}

uint32 ROMlib_cfstring_characters(uint32 allocator, uint32 characters, uint32 length)
{
    uint32 arguments[] = {allocator, characters, length}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCharacters", 0x3789c, arguments, 3, &reference, &result) &&
        length <= INT32_MAX / 2)
        result = ROMlib_cfstring_funnel(&reference, allocator, characters, length * 2, 0x100, 0, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_characters_no_copy(uint32 allocator, uint32 characters, uint32 length, uint32 deallocator)
{
    uint32 arguments[] = {allocator, characters, length, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCharactersNoCopy", 0x378e4, arguments, 4, &reference, &result) &&
        length <= INT32_MAX / 2)
        result = ROMlib_cfstring_funnel(&reference, allocator, characters, length * 2, 0x100, 0, 0, 0, 0, 1, deallocator);
    return result;
}

int ROMlib_cfstring_try_create(const ROMlib_carbon_reference* reference, const uint32* args, unsigned count,
                                uint32* result)
{
    const uint32 entry = reference->code_offset;
    if (!result || !cfp_is_reference_14(reference, entry))
        return 0;
    switch (entry) {
    case 0x36eb8: /* __CFStringCreateImmutableFunnel2 */
        if (count != 10)
            return 0;
        *result = ROMlib_cfstring_funnel(reference, args[0], args[1], args[2], args[3], args[4],
                                        args[5], args[6], args[7], args[8], args[9]);
        break;
    case 0x376fc: /* CFStringCreateWithPascalString */
        if (count != 3)
            return 0;
        *result = ROMlib_cfstring_pascal(args[0], args[1], args[2]);
        break;
    case 0x37748: /* CFStringCreateWithCString */
        if (count != 3)
            return 0;
        *result = ROMlib_cfstring_cstring(args[0], args[1], args[2]);
        break;
    case 0x3789c: /* CFStringCreateWithCharacters */
        if (count != 3)
            return 0;
        *result = ROMlib_cfstring_characters(args[0], args[1], args[2]);
        break;
    case 0x37928: /* CFStringCreateWithBytes */
        if (count != 5)
            return 0;
        *result = ROMlib_cfstring_bytes(args[0], args[1], args[2], args[3], args[4]);
        break;
    case 0x37964: /* _CFStringCreateWithBytesNoCopy */
        if (count != 6)
            return 0;
        *result = ROMlib_cfstring_funnel(reference, args[0], args[1], args[2], args[3], args[4], 1, 0, 0, 1, args[5]);
        break;
    case 0x37d08: { /* CFStringCreateCopy */
        if (count != 2 || !args[1])
            return 0;
        const void* source = ROMlib_carbon_try_guest_memory(args[1], 12, 0);
        if (!source)
            return 0;
        *result = US_TO_SYN68K_CHECK0(ROMlib_carbon_cf_string_copy(args[0], source));
        break;
    }
    case 0x38720: /* CFStringCreateMutable */
        if (count != 2)
            return 0;
        *result = ROMlib_cfstring_create_mutable(args[0], args[1]);
        break;
    case 0x387ec: /* CFStringCreateMutableCopy */
        if (count != 3)
            return 0;
        *result = ROMlib_cfstring_mutable_copy(args[0], args[1], args[2]);
        break;
    default:
        return 0;
    }
    return 1;
}

static uint32 string_mutable(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 capacity)
{
    /* The original mutable-info word reserves its upper seven bits for flags. */
    if ((int32)capacity < 0 || capacity > 0x01ffffff)
        return 0;
    if (!allocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
        return 0;
    uint32 create[] = {allocator, cfp_toc(reference, 0x990), 20, 0}, object = 0;
    if (!cfp_call("_CFRuntimeCreateInstance", create, 4, &object) || !object)
        return 0;
    if (!cfp_write(object + 4, (cfp_read(object + 4) & ~0x7fU) | 0x21) || !cfp_write(object + 8, 0) ||
        !cfp_write(object + 12, 0) || !cfp_write(object + 16, 0) ||
        !cfp_write(object + 20, capacity ? 0x80000000U | capacity : 32))
        return 0;
    return object;
}

uint32 ROMlib_cfstring_create_mutable(uint32 allocator, uint32 capacity)
{
    uint32 arguments[] = {allocator, capacity}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateMutable", 0x38720, arguments, 2, &reference, &result))
        result = string_mutable(&reference, allocator, capacity);
    return result;
}

static int string_replace_with_string(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                       uint32 removed, uint32 source);

uint32 ROMlib_cfstring_mutable_copy(uint32 allocator, uint32 capacity, uint32 source)
{
    uint32 arguments[] = {allocator, capacity, source}, result = 0;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateMutableCopy", 0x387ec, arguments, 3, &reference, &result))
        return result;
    result = string_mutable(&reference, allocator, capacity);
    if (result && !string_replace_with_string(&reference, result, 0, 0, source)) {
        cfp_call("CFRelease", &result, 1, NULL);
        return 0;
    }
    return result;
}

static int string_set_external(uint32 object, uint32 characters, uint32 length, uint32 capacity)
{
    if ((int32)length < 0 || length > capacity || capacity > INT32_MAX / 2)
        return cfp_failure("Native Carbon external string length or capacity is invalid");
    if (!cfp_write(object + 8, characters))
        return 0;
    uint32 flags;
    if (!cfp_get(object + 4, &flags) || !cfp_write(object + ((flags & 0x60) ? 12 : 8), length) ||
        !cfp_write(object + 16, capacity * 2))
        return 0;
    return cfp_write(object + 20, cfp_read(object + 20) | 0x20000000U);
}

void ROMlib_cfstring_set_external(uint32 object, uint32 characters, uint32 length, uint32 capacity)
{
    uint32 arguments[] = {object, characters, length, capacity}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringSetExternalCharactersNoCopy", 0x3d110, arguments, 4, &reference, &ignored))
        string_set_external(object, characters, length, capacity);
}

uint32 ROMlib_cfstring_mutable_external(uint32 allocator, uint32 characters, uint32 length, uint32 capacity,
                                        uint32 deallocator)
{
    uint32 arguments[] = {allocator, characters, length, capacity, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateMutableWithExternalCharactersNoCopy", 0x385d0, arguments, 5, &reference, &result))
        return result;
    if ((int32)length < 0 || length > capacity || capacity > INT32_MAX / 2)
        return 0;
    uint32 mode = !deallocator ? 0x20 : deallocator == cfp_toc(&reference, 0x316c) ? 0x40 : 0x60;
    if (!allocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
        return 0;
    uint32 create[] = {allocator, cfp_toc(&reference, 0x990), 20, 0};
    if (!cfp_call("_CFRuntimeCreateInstance", create, 4, &result) || !result ||
        !cfp_write(result + 4, (cfp_read(result + 4) & ~0x7fU) | mode | 0x13) || !cfp_write(result + 8, 0) ||
        !cfp_write(result + 12, 0) || !cfp_write(result + 16, 0) || !cfp_write(result + 20, 32))
        return 0;
    if (mode == 0x60) {
        uint32 retained;
        if (!cfp_write(result + 24, 0) || !cfp_call("CFRetain", &deallocator, 1, &retained) || !retained) {
            cfp_call("CFRelease", &result, 1, NULL);
            return 0;
        }
        if (!cfp_write(result + 24, retained)) {
            cfp_call("CFRelease", &retained, 1, NULL);
            cfp_call("CFRelease", &result, 1, NULL);
            return 0;
        }
    }
    return string_set_external(result, characters, length, capacity) ? result : 0;
}

uint32 ROMlib_cfstring_from_external(uint32 allocator, uint32 data, uint32 encoding)
{
    uint32 arguments[] = {allocator, data, encoding}, result = 0, bytes, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateFromExternalRepresentation", 0x3c61c, arguments, 3, &reference, &result) &&
        cfp_call("CFDataGetLength", &data, 1, &length) && cfp_call("CFDataGetBytePtr", &data, 1, &bytes))
        result = ROMlib_cfstring_funnel(&reference, allocator, bytes, length, encoding, 1, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_substring(uint32 allocator, uint32 source, uint32 location, uint32 length)
{
    uint32 arguments[] = {allocator, source, location, length}, result = 0, source_length;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateWithSubstring", 0x37ad0, arguments, 4, &reference, &result))
        return result;
    if (!string_length(source, &source_length) || (uint64)location + length > source_length || length > INT32_MAX / 2)
        return 0;
    if (!location && length == source_length) {
        uint32 copy[] = {allocator, source};
        cfp_call("CFStringCreateCopy", copy, 2, &result);
        return result;
    }
    _Alignas(512) uint16 local[256];
    uint32 buffer = US_TO_SYN68K(local), owner = allocator, ignored;
    if (length > NELEM(local)) {
        if (!owner && !cfp_call("CFAllocatorGetDefault", NULL, 0, &owner))
            return 0;
        uint32 allocate[] = {owner, length * 2, 0};
        if (!cfp_call("CFAllocatorAllocate", allocate, 3, &buffer) || !buffer)
            return 0;
    }
    uint32 extract[] = {source, location, length, buffer};
    if (!cfp_call("CFStringGetCharacters", extract, 4, &ignored))
        return 0;
    result = ROMlib_cfstring_funnel(&reference, allocator, buffer, length * 2, 0x100, 0, 1, 0, 0, 0, UINT32_MAX);
    if (length > NELEM(local)) {
        uint32 release[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", release, 2, &ignored);
    }
    return result;
}

static int string_buffer_owner(uint32 object, uint32 flags, uint32* owner)
{
    return (flags & 0x60) == 0x60 ? cfp_get(object + 24, owner) : cfp_call("CFGetAllocator", &object, 1, owner);
}

int ROMlib_cfstring_resize(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                           uint32 removed, uint32 inserted, int force_unicode)
{
    uint32 flags, state, old_buffer, old_length = 0, capacity;
    if (!cfp_get(object + 4, &flags) || !cfp_get(object + 16, &capacity) || !cfp_get(object + 20, &state))
        return 0;
    const uint32 kind = flags & 0x60;
    if (!(flags & 1) || !kind)
        return cfp_failure("Native Carbon string resizing requires an external mutable layout");
    if (!cfp_get(object + 8, &old_buffer) || (old_buffer && !string_length(object, &old_length)))
        return 0;
    if (location > old_length || removed > old_length - location || capacity > INT32_MAX)
        return cfp_failure("Native Carbon string replacement range is invalid");

    const unsigned old_width = (flags & 0x10) ? 2 : 1;
    const unsigned width = force_unicode || old_width == 2 ? 2 : 1;
    const unsigned old_prefix = (flags & 4) != 0;
    const uint64 length = (uint64)old_length - removed + inserted;
    const unsigned prefix = width == 1 && length;
    const uint64 bytes = length * width + prefix * 2;
    if (bytes > INT32_MAX || (uint64)old_length * old_width + old_prefix > INT32_MAX)
        return cfp_failure("Native Carbon string resize extent is invalid");

    uint32 owner;
    if (!string_buffer_owner(object, flags, &owner))
        return 0;
    uint32 target_capacity = capacity;
    if ((bytes || capacity) && (bytes > capacity || (!(state & 0x20000000) && bytes < capacity / 2))) {
        const uint64 preferred = MAX((bytes * 3 + 1) / 2, state & 0x01ffffff);
        if (preferred > INT32_MAX - 7)
            return cfp_failure("Native Carbon string capacity exceeds the allocator limit");
        target_capacity = ((uint32)preferred + 7) & ~7u;
        if (kind == 0x60) {
            const uint32 args[] = {owner, target_capacity, 0};
            if (!cfp_call("CFAllocatorGetPreferredSizeForSize", args, NELEM(args), &target_capacity))
                return 0;
        }
        if (target_capacity < bytes || target_capacity > INT32_MAX)
            return cfp_failure("Native Carbon string allocator returned an invalid capacity");
    }

    const int move_buffer = target_capacity != capacity || old_width != width;
    const void* old_contents = NULL;
    if (old_length) {
        old_contents = ROMlib_carbon_guest_memory(old_buffer, old_length * old_width + old_prefix, 0);
        if (!old_contents)
            return 0;
    }
    uint32 buffer = old_buffer;
    if (move_buffer) {
        buffer = 0;
        if (target_capacity) {
            const uint32 args[] = {owner, target_capacity, 0};
            if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &buffer) || !buffer)
                return cfp_failure("Native Carbon string buffer allocation failed");
        }
    }

    Byte* output = bytes ? ROMlib_carbon_guest_memory(buffer, (size_t)bytes, 1) : NULL;
    if (bytes && !output)
        goto failed;

    if (old_length && (location || old_length != location + removed)) {
        const Byte* input = (const Byte*)old_contents + old_prefix;
        Byte* destination = output + prefix;
        const uint32 tail = old_length - location - removed;
        if (old_width == width) {
            if (move_buffer && location)
                memmove(destination, input, location * width);
            if (tail)
                memmove(destination + (location + inserted) * width,
                        input + (location + removed) * width, tail * width);
            if (!move_buffer && prefix != old_prefix && location)
                memmove(destination, input, location * width);
        }
        else if (!ROMlib_carbon_cf_decode_bytes(reference, input, destination, location) ||
                 !ROMlib_carbon_cf_decode_bytes(reference, input + location + removed,
                                               destination + (location + inserted) * 2, tail))
            goto failed;
    }
    if (prefix) {
        output[0] = length <= 255 ? (Byte)length : 0;
        output[length + 1] = 0;
    }

    /* A new allocation is owned by the string even when the input buffer
       was borrowed. Keep the borrowed buffer with its caller. */
    const uint32 storage = move_buffer && kind == 0x40 ? 0x20 : kind;
    if (!cfp_write(object + 4, (flags & ~0x7cu) | storage | (width == 2 ? 0x10 : prefix ? 0x0c : 0)) ||
        !cfp_write(object + 12, (uint32)length))
        goto failed;
    if (move_buffer) {
        if (!cfp_write(object + 8, buffer) || !cfp_write(object + 16, target_capacity) ||
            !cfp_write(object + 20, state & ~0x20000000u))
            return 0;
        if (old_buffer && kind != 0x40) {
            const uint32 args[] = {owner, old_buffer};
            return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
        }
    }
    return 1;

failed:
    if (move_buffer && buffer) {
        const uint32 args[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
    }
    return 0;
}

static uint32 string_staging_buffer(uint32 owner, uint32 count, Byte* local, uint32 local_size)
{
    if (count <= local_size)
        return US_TO_SYN68K(local);
    uint32 buffer;
    const uint32 args[] = {owner, count, 0};
    if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &buffer) || !buffer) {
        cfp_failure("Native Carbon string staging allocation failed");
        return 0;
    }
    return buffer;
}

static int string_write_replacement(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                     uint32 removed, uint32 inserted, uint32 buffer, unsigned width)
{
    if (!ROMlib_cfstring_resize(reference, object, location, removed, inserted, width == 2))
        return 0;
    if (!inserted)
        return 1;
    const uint32 flags = cfp_read(object + 4), contents = cfp_read(object + 8);
    const unsigned prefix = (flags & 4) != 0;
    return cfp_move(contents + prefix + location * width, buffer, inserted * width);
}

static int string_replace_with_string(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                       uint32 removed, uint32 source)
{
    uint32 inserted, source_flags, flags;
    if (!string_length(source, &inserted) || !cfp_get(source + 4, &source_flags) || !cfp_get(object + 4, &flags))
        return 0;
    const unsigned width = ((flags | source_flags) & 0x10) ? 2 : 1;
    if (inserted > INT32_MAX / width)
        return cfp_failure("Native Carbon string replacement length overflow");
    if (!inserted)
        return ROMlib_cfstring_resize(reference, object, location, removed, 0, 0);

    /* Take a snapshot before reallocating or moving the destination. The
       replacement string can be the destination or share its external buffer. */
    _Alignas(512) Byte local[512];
    const uint32 size = inserted * width;
    const uint32 owner = cfp_toc(reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return 0;
    int copied;
    if (width == 2) {
        const uint32 args[] = {source, 0, inserted, buffer};
        copied = cfp_call("CFStringGetCharacters", args, NELEM(args), NULL);
    }
    else {
        const uint32 contents = (source_flags & 0x60) ? cfp_read(source + 8)
                                                      : source + ((source_flags & 5) == 4 ? 8 : 12);
        copied = contents && cfp_move(buffer, contents + ((source_flags & 4) != 0), inserted);
    }
    const int changed = copied && string_write_replacement(reference, object, location, removed, inserted, buffer, width);
    if (size > sizeof(local)) {
        const uint32 args[] = {owner, buffer};
        return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL) && changed;
    }
    return changed;
}

void ROMlib_cfstring_insert(uint32 object, uint32 index, uint32 source)
{
    uint32 arguments[] = {object, index, source}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringInsert", 0x3d148, arguments, 3, &reference, &ignored))
        string_replace_with_string(&reference, object, index, 0, source);
}

void ROMlib_cfstring_delete(uint32 object, uint32 location, uint32 length)
{
    uint32 arguments[] = {object, location, length}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringDelete", 0x3d190, arguments, 3, &reference, &ignored))
        ROMlib_cfstring_resize(&reference, object, location, length, 0, 0);
}

void ROMlib_cfstring_replace(uint32 object, uint32 location, uint32 length, uint32 source)
{
    uint32 arguments[] = {object, location, length, source}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringReplace", 0x3d1c8, arguments, 4, &reference, &ignored))
        string_replace_with_string(&reference, object, location, length, source);
}

void ROMlib_cfstring_replace_all(uint32 object, uint32 source)
{
    uint32 arguments[] = {object, source}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringReplaceAll", 0x3d1f8, arguments, 2, &reference, &ignored) &&
        string_length(object, &length))
        string_replace_with_string(&reference, object, 0, length, source);
}

void ROMlib_cfstring_append(uint32 object, uint32 source)
{
    uint32 arguments[] = {object, source}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppend", 0x3d2f8, arguments, 2, &reference, &ignored) &&
        string_length(object, &length))
        string_replace_with_string(&reference, object, length, 0, source);
}

void ROMlib_cfstring_append_characters(uint32 object, uint32 characters, uint32 count)
{
    uint32 arguments[] = {object, characters, count}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringAppendCharacters", 0x3d3f8, arguments, 3, &reference, &ignored) ||
        !string_length(object, &length))
        return;
    if (count > INT32_MAX / 2 || (uint64)length + count > INT32_MAX / 2) {
        cfp_failure("Native Carbon string append length overflow");
        return;
    }
    _Alignas(512) Byte local[512];
    const uint32 size = count * 2;
    const uint32 owner = cfp_toc(&reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return;
    if (cfp_move(buffer, characters, size))
        string_write_replacement(&reference, object, length, 0, count, buffer, 2);
    if (size > sizeof(local)) {
        const uint32 release[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", release, NELEM(release), NULL);
    }
}

static int string_append_encoded(const ROMlib_carbon_reference* reference, uint32 object, uint32 bytes,
                                 uint32 length, uint32 encoding)
{
    uint32 location, flags;
    if (!string_length(object, &location) || !cfp_get(object + 4, &flags))
        return 0;
    if (!length)
        return 1;
    const int unicode = (flags & 0x10) != 0;
    uint32 internal = cfp_toc(reference, 0x3a70);
    if (encoding != 0x600 && internal == UINT32_MAX) {
        if (!cfp_private(reference, 0x357c4, NULL, 0, NULL))
            return 0;
        internal = cfp_toc(reference, 0x3a70);
    }
    const int input_unicode = encoding == 0x100 && encoding != internal;
    if (!input_unicode && encoding != 0x600 && encoding != internal) {
        _Alignas(1024) struct decoded_string decoded = {0};
        Byte borrowed = 0;
        if (!string_decode(reference, bytes, length, encoding, unicode, &decoded, &borrowed))
            return 0;
        const unsigned source_width = decoded.ascii ? 1 : 2;
        const unsigned width = unicode ? 2 : source_width;
        const uint32 count = borrowed ? length / source_width : CL(decoded.count);
        const uint32 source = borrowed ? bytes : CL(decoded.bytes);
        int appended = 0;
        if (count <= INT32_MAX / width) {
            if (count && (borrowed || width != source_width)) {
                _Alignas(512) Byte local[512];
                const uint32 size = count * width, owner = cfp_toc(reference, 0x3164);
                const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
                if (buffer) {
                    int copied;
                    if (width != source_width) {
                        const Byte* input = ROMlib_carbon_guest_memory(source, count, 0);
                        Byte* output = ROMlib_carbon_guest_memory(buffer, size, 1);
                        copied = input && output && ROMlib_carbon_cf_decode_bytes(reference, input, output, count);
                    }
                    else
                        copied = cfp_move(buffer, source, size);
                    appended = copied && string_write_replacement(reference, object, location, 0, count, buffer, width);
                    if (size > sizeof(local))
                        appended = string_deallocate_bytes(owner, buffer) && appended;
                }
            }
            else
                appended = !count || string_write_replacement(reference, object, location, 0, count, source, width);
        }
        if (decoded.owns_buffer)
            appended = string_deallocate_bytes(CL(decoded.allocator), CL(decoded.bytes)) && appended;
        return appended;
    }

    const unsigned width = (input_unicode || unicode) ? 2 : 1;
    const uint32 count = input_unicode ? length / 2 : length;
    if (count > INT32_MAX / width)
        return cfp_failure("Native Carbon encoded append exceeds the string extent");
    _Alignas(512) Byte local[512];
    const uint32 size = count * width, owner = cfp_toc(reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return 0;
    int copied;
    if (!input_unicode && unicode) {
        const Byte* input = ROMlib_carbon_guest_memory(bytes, count, 0);
        Byte* output = ROMlib_carbon_guest_memory(buffer, size, 1);
        copied = input && output && ROMlib_carbon_cf_decode_bytes(reference, input, output, count);
    }
    else
        copied = cfp_move(buffer, bytes, size);
    const int appended = copied && string_write_replacement(reference, object, location, 0, count, buffer, width);
    if (size > sizeof(local)) {
        const uint32 args[] = {owner, buffer};
        return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL) && appended;
    }
    return appended;
}

void ROMlib_cfstring_append_pascal(uint32 object, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {object, bytes, encoding}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppendPascalString", 0x3d824, arguments, 3, &reference, &ignored)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length)
            string_append_encoded(&reference, object, bytes + 1, *length, encoding);
    }
}

void ROMlib_cfstring_append_cstring(uint32 object, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {object, bytes, encoding}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppendCString", 0x3d854, arguments, 3, &reference, &ignored) &&
        string_c_length(bytes, &length))
        string_append_encoded(&reference, object, bytes, length, encoding);
}
