#ifndef ROMAW_CARBON_QUICKTIME_STREAM_LOG_H
#define ROMAW_CARBON_QUICKTIME_STREAM_LOG_H

enum {
    qts_log_flush = 0x10,
    qts_log_timestamp = 0x20,
    qts_log_terminate_line = 0x40,
    qts_log_hexadecimal = 0x80,
    qts_log_write_buffer = 0x14c04,
    qts_log_write_timestamp = 0x14440,
};

static int carbon_QTSLogSetMaxBufferSize(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[0]) {
        ROMlib_carbon_reference provider;
        const int mode = quicktime_stream_buffer_reference(call, "QTSLogSetMaxBufferSize", 0x14f74, &provider);
        if (mode != 1)
            return mode == 2;
        uint8_t* log = ROMlib_carbon_try_guest_memory(call->words[0], 0x24, 1);
        if (!log)
            return 0;
        quicktime_stream_write_word(log + 0x20, call->words[1] ? call->words[1] : 0x1000);
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSLogWriteToDiskIfBufferFull(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    if (!address) {
        call->words[0] = 0;
        return 1;
    }

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLogWriteToDiskIfBufferFull", 0x14ca8, &provider);
    if (mode != 1)
        return mode == 2;
    const uint8_t* log = ROMlib_carbon_try_guest_memory(address, 0x24, 0);
    if (!log)
        return 0;
    if (quicktime_stream_read_word(log + 0xc) > quicktime_stream_read_word(log + 0x20))
        return cfp_private(&provider, 0x14dc0, &address, 1, &call->words[0]);
    call->words[0] = 0;
    return 1;
}

static bool quicktime_stream_log_flush(const ROMlib_carbon_reference* provider, uint32_t address,
                                        uint32_t* status)
{
    const uint8_t* log = ROMlib_carbon_try_guest_memory(address, 0x74, 0);
    if (!log)
        return false;
    *status = 0;
    if (!(quicktime_stream_read_word(log + 4) & qts_log_flush) &&
        !cfp_private(provider, 0x14dc0, &address, 1, status))
        return false;

    ParamBlockRec file = {0};
    memcpy(&file.ioParam.ioRefNum, log + 0x72, 2);
    PBFlushFile(&file, FALSE);

    ParamBlockRec volume = {0};
    memcpy(&volume.ioParam.ioVRefNum, log + 0x2c, 2);
    PBFlushVol(&volume, FALSE);
    return true;
}

static int carbon_QTSLogFlush(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    if (!address) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLogFlush", 0x14d14, &provider);
    return mode == 1 ? quicktime_stream_log_flush(&provider, address, &call->words[0]) : mode == 2;
}

typedef enum {
    qts_log_chars,
    qts_log_c_string,
    qts_log_pascal_string,
    qts_log_eol,
    qts_log_time,
    qts_log_number,
    qts_log_hex_data,
} qts_log_payload;

static bool quicktime_stream_log_append(const ROMlib_carbon_reference* provider, uint32_t log,
                                         uint32_t text, uint32_t length, uint32_t* status)
{
    const uint32_t arguments[] = {log, text, length};
    return cfp_private(provider, qts_log_write_buffer, arguments, NELEM(arguments), status);
}

static bool quicktime_stream_log_hex(const ROMlib_carbon_reference* provider, uint32_t log,
                                      const uint8_t* source, uint32_t length, uint32_t* status)
{
    char hex[48], ascii[16], gap[] = "    ", ending = '\r';
    static const char digits[] = "0123456789ABCDEF";
    while (length) {
        const unsigned count = length < 16 ? length : 16;
        unsigned written = 0;
        for (unsigned i = 0; i < count; ++i) {
            if (i && !(i & 1))
                hex[written++] = ' ';
            if (i && !(i & 7))
                hex[written++] = ' ';
            hex[written++] = digits[source[i] >> 4];
            hex[written++] = digits[source[i] & 15];
            ascii[i] = source[i] >= 32 && source[i] < 127 ? (char)source[i] : '*';
        }
        if (!quicktime_stream_log_append(provider, log, US_TO_SYN68K(hex), written, status))
            return false;
        if ((int16_t)*status)
            break;
        if (!quicktime_stream_log_append(provider, log, US_TO_SYN68K(gap), 4, status))
            return false;
        if ((int16_t)*status)
            break;
        if (!quicktime_stream_log_append(provider, log, US_TO_SYN68K(ascii), count, status))
            return false;
        if ((int16_t)*status)
            break;
        if (!quicktime_stream_log_append(provider, log, US_TO_SYN68K(&ending), 1, status))
            return false;
        if ((int16_t)*status)
            break;
        source += count;
        length -= count;
    }
    return true;
}

static int quicktime_stream_log_write(ROMlib_carbon_ppc_frame* call, const char* name,
                                      uint32_t entry, qts_log_payload payload)
{
    const uint32_t address = call->words[0];
    if (!address) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &provider);
    if (mode != 1)
        return mode == 2;
    const uint8_t* log = ROMlib_carbon_try_guest_memory(address, 8, 0);
    if (!log)
        return 0;
    const uint32_t flags = call->words[(payload == qts_log_chars || payload == qts_log_hex_data) ? 3 :
                                       payload == qts_log_eol || payload == qts_log_time ? 1 : 2];
    uint32_t status = 0;
    if ((flags | quicktime_stream_read_word(log + 4)) & qts_log_timestamp) {
        if (!cfp_private(&provider, qts_log_write_timestamp, &address, 1, &status))
            return 0;
        if ((int16_t)status) {
            call->words[0] = status;
            return 1;
        }
    }

    uint32_t text = call->words[1], length = 0;
    char eol = '\r', number[16];
    switch (payload) {
    case qts_log_chars:
        length = call->words[2];
        break;
    case qts_log_c_string:
        for (;;) {
            if (text > UINT32_MAX - length)
                return 0;
            const uint8_t* byte = ROMlib_carbon_try_guest_memory(text + length, 1, 0);
            if (!byte)
                return 0;
            if (!*byte)
                break;
            ++length;
        }
        break;
    case qts_log_pascal_string: {
        const uint8_t* size = ROMlib_carbon_try_guest_memory(text, 1, 0);
        if (!size || text == UINT32_MAX)
            return 0;
        length = *size;
        ++text;
        break;
    }
    case qts_log_eol:
        text = US_TO_SYN68K(&eol);
        length = 1;
        break;
    case qts_log_number:
        if ((flags | quicktime_stream_read_word(log + 4)) & qts_log_hexadecimal) {
            char prefix[] = "0x";
            if (!quicktime_stream_log_append(&provider, address, US_TO_SYN68K(prefix), 2, &status))
                return 0;
            if ((int16_t)status)
                break;
            length = snprintf(number, sizeof number, "%08lX", (unsigned long)call->words[1]);
        } else {
            length = snprintf(number, sizeof number, "%ld", (long)(int32_t)call->words[1]);
        }
        text = US_TO_SYN68K(number);
        break;
    case qts_log_hex_data: {
        const uint32_t count = call->words[2];
        const uint8_t* input = count ? ROMlib_carbon_try_guest_memory(text, count, 0) : NULL;
        if ((count && !input) || !quicktime_stream_log_hex(&provider, address, input, count, &status))
            return 0;
        break;
    }
    case qts_log_time:
        if (!cfp_private(&provider, qts_log_write_timestamp, &address, 1, &status))
            return 0;
        break;
    }
    if (!(int16_t)status && payload != qts_log_time && payload != qts_log_hex_data) {
        if (length && payload <= qts_log_pascal_string && !ROMlib_carbon_try_guest_memory(text, length, 0))
            return 0;
        if (!quicktime_stream_log_append(&provider, address, text, length, &status))
            return 0;
    }
    if ((int16_t)status) {
        call->words[0] = status;
        return 1;
    }

    status = 0;
    if (((flags | quicktime_stream_read_word(log + 4)) & qts_log_terminate_line) &&
        !quicktime_stream_log_append(&provider, address, US_TO_SYN68K(&eol), 1, &status))
        return 0;
    if ((flags | quicktime_stream_read_word(log + 4)) & qts_log_flush) {
        if (!quicktime_stream_log_flush(&provider, address, &status))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

#define QTS_LOG_WRITER(name, entry, payload)                                              \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                               \
    {                                                                                     \
        return quicktime_stream_log_write(call, #name, entry, payload);                    \
    }

QTS_LOG_WRITER(QTSLogWriteTime, 0x143b0, qts_log_time)
QTS_LOG_WRITER(QTSLogWriteEOL, 0x14514, qts_log_eol)
QTS_LOG_WRITER(QTSLogWritePString, 0x145e8, qts_log_pascal_string)
QTS_LOG_WRITER(QTSLogWriteString, 0x14670, qts_log_c_string)
QTS_LOG_WRITER(QTSLogWriteChars, 0x14840, qts_log_chars)
QTS_LOG_WRITER(QTSLogWriteNum, 0x14720, qts_log_number)
QTS_LOG_WRITER(QTSLogWriteHexData, 0x148f0, qts_log_hex_data)

#undef QTS_LOG_WRITER

static int carbon_QTSLogPrintf(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLogPrintf", 0x153c0, &provider);
    if (mode != 1)
        return mode == 2;

    char* text;
    size_t length;
    if (!ROMlib_carbon_format_stdclib_stream(call, 2, false, &text, &length))
        return ROMlib_carbon_invoke_frame(provider.function, call);
    if (length >= INT32_MAX) {
        free(text);
        call->words[0] = (uint32_t)(int32_t)memFullErr;
        return 1;
    }
    Ptr buffer = NewPtr(length + 1);
    if (!buffer) {
        free(text);
        const OSErr status = MemError();
        call->words[0] = (uint32_t)(int32_t)(status ? status : memFullErr);
        return 1;
    }
    memcpy(buffer, text, length);
    buffer[length] = 0;
    free(text);

    ROMlib_carbon_ppc_frame write = *call;
    write.words[1] = US_TO_SYN68K(buffer);
    write.words[2] = call->words[1];
    const int handled = carbon_QTSLogWriteString(&write);
    DisposPtr(buffer);
    if (handled)
        call->words[0] = write.words[0];
    return handled;
}

enum { qts_log_registry = 0x4a88, qts_log_refcount = 0x24 };

static bool quicktime_stream_log_register(const ROMlib_carbon_reference* provider, uint32_t log)
{
    if (!log)
        return true;
    const uint32_t create = 1;
    uint32_t registry;
    if (!cfp_private(provider, qts_log_registry, &create, 1, &registry))
        return false;
    if (!registry)
        return true;
    void* head = ROMlib_carbon_try_guest_memory(registry, 4, 1);
    void* entry = ROMlib_carbon_try_guest_memory(log, 4, 1);
    if (!head || !entry)
        return false;
    quicktime_stream_write_word(entry, quicktime_stream_read_word(head));
    quicktime_stream_write_word(head, log);
    return true;
}

static bool quicktime_stream_log_create(const ROMlib_carbon_reference* provider,
                                        uint32_t worker, uint32_t name, uint32_t flags,
                                        uint32_t* log, uint32_t* status)
{
    _Alignas(4) uint32_t result = 0;
    const uint32_t arguments[] = {name, flags, US_TO_SYN68K(&result)};
    if (!cfp_private(provider, worker, arguments, NELEM(arguments), status))
        return false;
    *log = (int16_t)*status ? 0 : CL(result);
    return quicktime_stream_log_register(provider, *log);
}

static int quicktime_stream_new_log(ROMlib_carbon_ppc_frame* call, const char* name,
                                     uint32_t entry, uint32_t worker)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    uint32_t log, status;
    if (!output || !quicktime_stream_log_create(&provider, worker, call->words[0], call->words[1], &log, &status))
        return 0;
    quicktime_stream_write_word(output, log);
    call->words[0] = status;
    return 1;
}

static int carbon_QTSLogNewLog(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_new_log(call, "QTSLogNewLog", 0x13b4c, 0x13c24);
}

static int carbon_QTSLogNewLogFromSpec(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_new_log(call, "QTSLogNewLogFromSpec", 0x13bb8, 0x13ce0);
}

static int carbon_QTSLogNewLogForInstance(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLogNewLogForInstance", 0x13aac, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], 4, 1) : NULL;
    if (!output || !call->words[1])
        return 0;

    ROMlib_carbon_ppc_frame tick = *call, instances = *call;
    if (!carbon_TickCount(&tick) || !carbon_component_CountComponentInstances(&instances))
        return 0;
    char prefix[256], filename[256];
    unsigned length = 0;
    while (length < sizeof prefix && call->words[1] <= UINT32_MAX - length) {
        const char* byte = ROMlib_carbon_try_guest_memory(call->words[1] + length, 1, 0);
        if (!byte)
            return 0;
        prefix[length++] = *byte;
        if (!*byte)
            break;
    }
    if (!length || prefix[length - 1])
        return 0;
    const int written = snprintf(filename, sizeof filename, "%s%03ld-%08ld", prefix,
                                 (long)(int32_t)instances.words[0], (long)(int32_t)tick.words[0]);
    if (written < 0 || (size_t)written >= sizeof filename)
        return 0;

    uint32_t log, status;
    if (!quicktime_stream_log_create(&provider, 0x13c24, US_TO_SYN68K(filename),
                                    call->words[2], &log, &status))
        return 0;
    quicktime_stream_write_word(output, log);
    if (!(int16_t)status) {
        ROMlib_carbon_ppc_frame note = *call;
        note.words[0] = log;
        note.words[1] = call->words[0];
        note.words[2] = qts_log_timestamp | qts_log_terminate_line;
        carbon_QTSLogWriteNum(&note);
    }
    call->words[0] = status;
    return 1;
}

static int carbon_QTSLogDisposeLog(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    if (!address) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLogDisposeLog", 0x14180, &provider);
    if (mode != 1)
        return mode == 2;
    uint8_t* log = ROMlib_carbon_try_guest_memory(address, qts_log_refcount + 4, 1);
    if (!log)
        return 0;
    const uint32_t count = quicktime_stream_read_word(log + qts_log_refcount) - 1;
    quicktime_stream_write_word(log + qts_log_refcount, count);
    if (!count && (!quicktime_stream_unlink_record(&provider, qts_log_registry, address) ||
                   !cfp_private(&provider, 0x141f8, &address, 1, NULL)))
        return 0;
    call->words[0] = 0;
    return 1;
}

#endif
