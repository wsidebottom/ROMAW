#ifndef ROMAW_CARBON_QUICKTIME_STREAM_BASE64_H
#define ROMAW_CARBON_QUICKTIME_STREAM_BASE64_H

static const uint8_t quicktime_stream_base64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static uint32_t quicktime_stream_base64_encode_capacity(uint32_t bytes)
{
    return ((bytes + 2u) / 3u + 3u) * 4u;
}

static OSErr quicktime_stream_base64_encode(const uint8_t* source, uint32_t bytes,
                                            uint8_t* output, uint32_t* capacity)
{
    uint32_t written = 0;
    while (bytes) {
        if (*capacity - written < 4)
            return paramErr;

        const unsigned group = bytes < 3 ? bytes : 3;
        const uint8_t a = source[0], b = group > 1 ? source[1] : 0, c = group > 2 ? source[2] : 0;
        output[written++] = quicktime_stream_base64_alphabet[a >> 2];
        output[written++] = quicktime_stream_base64_alphabet[((a & 3) << 4) | (b >> 4)];
        output[written++] = group > 1 ? quicktime_stream_base64_alphabet[((b & 15) << 2) | (c >> 6)] : '=';
        output[written++] = group > 2 ? quicktime_stream_base64_alphabet[c & 63] : '=';
        source += group;
        bytes -= group;
    }
    *capacity = written;
    return noErr;
}

static unsigned quicktime_stream_base64_digit(unsigned value)
{
    if (value >= 'A' && value <= 'Z')
        return value - 'A';
    if (value >= 'a' && value <= 'z')
        return value - 'a' + 26;
    if (value >= '0' && value <= '9')
        return value - '0' + 52;
    switch (value) {
    case '+': return 62;
    case '/': return 63;
    case '=': return 65;
    default: return 64;
    }
}

/* Report input through the last complete quartet and any following ignored
   bytes. A quartet that cannot fit is left for the next streaming call. */
static void quicktime_stream_base64_decode(const uint8_t* source, uint32_t* bytes,
                                           uint8_t* output, uint32_t* capacity)
{
    unsigned digits[4], count = 0, padding = 0;
    uint32_t consumed = 0, written = 0;
    for (uint32_t remaining = *bytes; remaining; --remaining, ++source) {
        const unsigned digit = quicktime_stream_base64_digit(*source);
        const uint32_t next = *bytes - remaining + 1;
        if (digit == 64) {
            if (!count)
                consumed = next;
            continue;
        }

        digits[count++] = digit;
        if (digit == 65 && !padding)
            padding = count;
        if (count != 4)
            continue;

        const unsigned decoded = padding ? padding - 1 : 3;
        if (*capacity - written < decoded)
            break;
        if (decoded > 0)
            output[written++] = (uint8_t)((digits[0] << 2) | ((digits[1] & 48) >> 4));
        if (decoded > 1)
            output[written++] = (uint8_t)((digits[1] << 4) | ((digits[2] & 60) >> 2));
        if (decoded > 2)
            output[written++] = (uint8_t)((digits[2] << 6) | (digits[3] & 63));
        consumed = next;
        count = 0;
        padding = 0;
    }
    *bytes = consumed;
    *capacity = written;
}

static int carbon_QTSGetBase64MaxEncodeLength(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = quicktime_stream_base64_encode_capacity(call->words[0]);
    return 1;
}

static int carbon_QTSGetBase64MaxDecodeLength(ROMlib_carbon_ppc_frame* call)
{
    /* The original returns the input length unchanged in r3. */
    return 1;
}

static int quicktime_stream_base64_buffer(ROMlib_carbon_ppc_frame* call, bool decode)
{
    void* capacity_word = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], 4, 1) : NULL;
    void* input_word = decode && call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    if (!capacity_word || (decode && !input_word)) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint32_t bytes = decode ? quicktime_stream_read_word(input_word) : call->words[1];
    uint32_t capacity = quicktime_stream_read_word(capacity_word);
    const uint8_t* input = bytes ? ROMlib_carbon_try_guest_memory(call->words[0], bytes, 0) : NULL;
    uint8_t* output = capacity && bytes ? ROMlib_carbon_try_guest_memory(call->words[2], capacity, 1) : NULL;
    if ((bytes && !input) || (capacity && bytes && !output))
        return 0;

    OSErr status = noErr;
    if (decode) {
        quicktime_stream_base64_decode(input, &bytes, output, &capacity);
        quicktime_stream_write_word(input_word, bytes);
    } else {
        status = quicktime_stream_base64_encode(input, bytes, output, &capacity);
    }
    if (!status)
        quicktime_stream_write_word(capacity_word, capacity);
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSBase64EncodeToBuffer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_base64_buffer(call, false);
}

static int carbon_QTSBase64DecodeToBuffer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_base64_buffer(call, true);
}

static int quicktime_stream_base64_handle(ROMlib_carbon_ppc_frame* call, bool decode)
{
    void* result = ROMlib_carbon_try_guest_memory(call->words[2], 4, 1);
    if (!result)
        return 0;

    uint32_t bytes = call->words[1];
    uint32_t capacity = decode ? bytes : quicktime_stream_base64_encode_capacity(bytes);
    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = capacity;
    allocation.words[1] = 0;
    allocation.words[2] = 0;
    if (!carbon_QTSNewHandle(&allocation))
        return 0;
    OSErr status = MemError();
    Handle handle = allocation.words[0] ? ROMlib_carbon_try_guest_memory(allocation.words[0], 4, 0) : NULL;
    if (!handle && !status)
        status = memFullErr;
    if (!status) {
        HLock(handle);
        const uint8_t* input = bytes ? ROMlib_carbon_try_guest_memory(call->words[0], bytes, 0) : NULL;
        uint8_t* output = (uint8_t*)STARH(handle);
        if (bytes && !input)
            status = paramErr;
        else if (decode)
            quicktime_stream_base64_decode(input, &bytes, output, &capacity);
        else
            status = quicktime_stream_base64_encode(input, bytes, output, &capacity);
        if (!status) {
            HUnlock(handle);
            SetHandleSize(handle, capacity);
        }
    }
    if (status && handle)
        DisposHandle(handle);
    quicktime_stream_write_word(result, status ? 0 : allocation.words[0]);
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSBase64Encode(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_base64_handle(call, false);
}

static int carbon_QTSBase64Decode(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_base64_handle(call, true);
}

#endif
