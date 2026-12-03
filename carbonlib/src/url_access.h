/*+===================================================================
  File:      url_access.h

  Summary:   Implement buffered URL Access transfers for local Macintosh files.

  Classes:   None.

  Functions: ROMlib_carbon_url_access_reset; private Carbon frame adapters.

  Origin:    Universal Interfaces 3.4.2 URLAccess.h, CarbonLib 1.4 URLAccessLib imports,
             and the existing CoreFoundation file URL and Macintosh File Manager services.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_URL_ACCESS_H
#define ROMAW_CARBON_URL_ACCESS_H

#include "cfx_internal.h"
#include "MemoryMgr.h"
#include "OSUtil.h"
#include <stdlib.h>

enum {
    url_initiating = 1,
    url_found = 4,
    url_downloading = 5,
    url_available = 21,
    url_transaction_complete = 6,
    url_error = 7,
    url_aborting = 8,
    url_completed = 9,
    url_invalid_ref = -30770,
    url_invalid_url = -30773,
    url_unsupported_scheme = -30774,
    url_property_pending = -30777,
    url_unknown_property = -30778,
    url_short_buffer = -30779,
    url_readonly_property = -30780,
    url_invalid_call = -30781,
    url_buffer_extent = 16384,
    url_string_limit = 8192,
};

typedef struct url_access_ref {
    struct url_access_ref* next;
    Ptr token, buffer;
    uint32_t notify, events, context, state, size, transferred, buffered;
    uint32_t type, creator;
    int32_t error;
    int16_t file;
    int opened, borrowed, disposed;
    unsigned type_overridden : 1;
    unsigned creator_overridden : 1;
    char text[];
} url_access_ref;

static url_access_ref* url_references;
static int url_pumping;

static int url_result(ROMlib_carbon_ppc_frame* call, int32_t value)
{
    call->words[0] = value;
    return 1;
}

static int url_original(const char* name, ROMlib_carbon_ppc_frame* call, int32_t unavailable)
{
    ROMlib_carbon_reference saved;
    return ROMlib_carbon_load_reference("URLAccessLib", name, &saved) ? ROMlib_carbon_invoke_frame(saved.function, call)
                                                                      : url_result(call, unavailable);
}

static url_access_ref* url_reference(uint32_t address)
{
    for (url_access_ref* ref = url_references; ref; ref = ref->next)
        if (!ref->disposed && US_TO_SYN68K(ref->token) == address)
            return ref;
    return NULL;
}

static int url_writable(uint32_t address, size_t length)
{
    return address && ROMlib_carbon_try_guest_memory(address, length, 1);
}

static int carbon_URLGetURLAccessVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_load_reference("URLAccessLib", "URLGetURLAccessVersion", &saved))
        return ROMlib_carbon_invoke_frame(saved.function, call);

    const uint32_t output = call->words[0];
    if (output > UINT32_MAX - 3 || !url_writable(output, sizeof(uint32_t)))
        return url_result(call, paramErr);
    /* The built-in local-file transport provides the original URL Access ABI. */
    return cfp_write(output, UINT32_C(0x01008000)) && url_result(call, noErr);
}

static const char* url_guest_string(uint32_t address, unsigned maximum)
{
    if (!address)
        return NULL;
    for (unsigned length = 0; length < maximum; ++length) {
        if (address > UINT32_MAX - length)
            return NULL;
        const char* byte = ROMlib_carbon_try_guest_memory(address + length, 1, 0);
        if (!byte)
            return NULL;
        if (!*byte)
            return ROMlib_carbon_try_guest_memory(address, length + 1, 0);
    }
    return NULL;
}

static void url_close(url_access_ref* ref)
{
    if (ref->opened) {
        FSClose(ref->file);
        ref->opened = 0;
    }
}

static void url_reap(void)
{
    url_access_ref** link = &url_references;
    while (*link) {
        url_access_ref* ref = *link;
        if (!ref->disposed) {
            link = &ref->next;
            continue;
        }
        *link = ref->next;
        url_close(ref);
        if (ref->buffer)
            DisposPtr(ref->buffer);
        DisposPtr(ref->token);
        free(ref);
    }
}

void ROMlib_carbon_url_access_reset(void)
{
    for (url_access_ref* ref = url_references; ref; ref = ref->next)
        ref->disposed = 1;
    url_reap();
    url_pumping = 0;
}

static int carbon_URLGetFileInfo(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t name = call->words[0], type = call->words[1], creator = call->words[2];
    const uint8_t* length = name ? ROMlib_carbon_try_guest_memory(name, 1, 0) : NULL;
    StringPtr filename = length ? ROMlib_carbon_try_guest_memory(name, (size_t)*length + 1, 0) : NULL;
    if (!filename || (type && !ROMlib_carbon_try_guest_memory(type, 4, 1)) ||
        (creator && !ROMlib_carbon_try_guest_memory(creator, 4, 1)))
        return url_result(call, paramErr);

    FInfo info;
    const OSErr error = GetFInfo(filename, 0, &info);
    if (error)
        return url_result(call, error);
    return (!type || cfp_write(type, CL(info.fdType))) &&
           (!creator || cfp_write(creator, CL(info.fdCreator))) && url_result(call, noErr);
}

static int carbon_URLNewReference(ROMlib_carbon_ppc_frame* call)
{
    const char* url = url_guest_string(call->words[0], url_string_limit);
    const uint32_t output = call->words[1];
    if (!url || !url_writable(output, 4))
        return url_result(call, paramErr);
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_load_reference("URLAccessLib", "URLNewReference", &saved))
        return ROMlib_carbon_invoke_frame(saved.function, call);
    if (_strnicmp(url, "file:", 5))
        return url_result(call, strchr(url, ':') ? url_unsupported_scheme : url_invalid_url);
    const size_t length = strlen(url) + 1;
    url_access_ref* ref = calloc(1, sizeof *ref + length);
    if (!ref)
        return url_result(call, memFullErr);
    ref->token = NewPtr(4);
    if (!ref->token) {
        free(ref);
        return url_result(call, memFullErr);
    }
    memcpy(ref->text, url, length);
    ref->next = url_references;
    url_references = ref;
    return cfp_write(output, US_TO_SYN68K(ref->token)) && url_result(call, noErr);
}

static int carbon_URLDisposeReference(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLDisposeReference", call, url_invalid_ref);
    ref->disposed = 1;
    if (!url_pumping)
        url_reap();
    return url_result(call, noErr);
}

static OSErr url_file_spec(ROMlib_carbon_ppc_frame* call, const char* text, FSSpec* spec)
{
    /* CFURL consumes guest bytes, published below the active stack's alias boundary. */
    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_load_reference("CoreFoundationLib", "CFURLCreateWithBytes", &saved))
        return fnfErr;
    const size_t length = strlen(text);
    Ptr input = NewPtr(length);
    if (!input)
        return memFullErr;
    memcpy(input, text, length);
    void* url = ROMlib_carbon_cf_url_create_bytes(0, (const Byte*)input, length, 0x08000100, NULL);
    DisposPtr(input);
    if (!url)
        return fnfErr;

    ROMlib_carbon_ppc_frame convert = *call;
    convert.words[0] = 0;
    convert.words[1] = US_TO_SYN68K(url);
    convert.words[2] = US_TO_SYN68K(spec);
    const int found = ROMlib_cfx_CFGetFSSpecFromURL(&convert) && (uint8_t)convert.words[0];
    ROMlib_carbon_cf_release(url);
    return found ? noErr : fnfErr;
}

static void url_read_finder_metadata(url_access_ref* ref, FSSpec* spec)
{
    FInfo info;
    if (!C_FSpGetFInfo(spec, &info)) {
        if (!ref->type_overridden)
            ref->type = CL(info.fdType);
        if (!ref->creator_overridden)
            ref->creator = CL(info.fdCreator);
    }
}

static OSErr url_open_file(ROMlib_carbon_ppc_frame* call, url_access_ref* ref)
{
    _Alignas(128) FSSpec spec = {0};
    OSErr lookup = url_file_spec(call, ref->text, &spec);
    if (lookup)
        return lookup;
    int16 encoded_file;
    OSErr error = C_FSpOpenDF(&spec, 1, &encoded_file);
    if (error)
        return error;
    ref->file = CW(encoded_file);
    ref->opened = 1;
    LONGINT eof;
    if ((error = GetEOF(ref->file, &eof)) || eof < 0) {
        url_close(ref);
        return error ? error : paramErr;
    }
    ref->size = eof;
    url_read_finder_metadata(ref, &spec);
    return noErr;
}

enum { url_replace_existing = 1, url_keep_partial_file = 1 << 12 };

static OSErr url_write_local_file(FSSpec* destination, Ptr contents, LONGINT length, uint32_t flags, uint32_t creator,
                                uint32_t type)
{
    OSErr status = C_FSpCreate(destination, creator, type, -1);
    const int created = !status;
    if (status && (status != dupFNErr || !(flags & url_replace_existing)))
        return status;

    int16_t file;
    status = C_FSpOpenDF(destination, 2, &file);
    if (!status) {
        const int16_t reference = CW(file);
        LONGINT written = length;
        if (length) {
            status = FSWrite(reference, &written, contents);
            if (!status && written != length)
                status = ioErr;
        }
        if (!status)
            status = SetEOF(reference, length);
        const OSErr closed = FSClose(reference);
        if (!status)
            status = closed;
    }
    if (status && created && !(flags & url_keep_partial_file))
        C_FSpDelete(destination);
    return status;
}

static int carbon_URLDownload(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLDownload", call, url_invalid_ref);
    const uint32_t file_address = call->words[1], handle_address = call->words[2], flags = call->words[3];
    if (((file_address == 0) == (handle_address == 0)) || (flags & ~(uint32_t)(url_replace_existing | url_keep_partial_file)) ||
        (!file_address && flags) || call->words[4] || ref->opened || ref->borrowed ||
        (ref->state && ref->state != url_completed))
        return url_result(call, url_invalid_call);

    FSSpec file;
    Handle destination = NULL;
    if (file_address) {
        const void* spec = ROMlib_carbon_try_guest_memory(file_address, sizeof file, 0);
        if (!spec)
            return url_result(call, paramErr);
        memcpy(&file, spec, sizeof file);
        if (file.name[0] > sizeof file.name - 1)
            return url_result(call, paramErr);
    }
    else {
        destination = ROMlib_carbon_try_guest_memory(handle_address, 4, 1);
        if (!destination)
            return url_result(call, paramErr);
    }

    OSErr status = url_open_file(call, ref);
    if (status)
        return url_result(call, status);
    LONGINT length = ref->size;
    Ptr contents = NewPtr(length ? length : 1);
    if (!contents) {
        url_close(ref);
        return url_result(call, memFullErr);
    }
    if (length) {
        status = FSRead(ref->file, &length, contents);
        if (!status && (uint32_t)length != ref->size)
            status = eofErr;
    }
    url_close(ref);
    if (!status) {
        status = destination ? PtrToXHand(contents, destination, length)
                             : url_write_local_file(&file, contents, length, flags, ref->creator, ref->type);
    }
    DisposPtr(contents);
    return url_result(call, status);
}

static int carbon_URLUpload(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLUpload", call, url_invalid_ref);
    const uint32_t flags = call->words[2];
    if ((flags & ~(uint32_t)(url_replace_existing | url_keep_partial_file)) || call->words[3] || ref->opened ||
        ref->borrowed || (ref->state && ref->state != url_completed))
        return url_result(call, url_invalid_call);

    const FSSpec* input = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *input, 0) : NULL;
    if (!input || input->name[0] > sizeof input->name - 1)
        return url_result(call, paramErr);
    FSSpec source;
    memcpy(&source, input, sizeof source);
    _Alignas(128) FSSpec destination = {0};
    OSErr status = url_file_spec(call, ref->text, &destination);
    if (status)
        return url_result(call, status);
    int16_t file;
    status = C_FSpOpenDF(&source, 1, &file);
    if (status)
        return url_result(call, status);

    LONGINT length = 0;
    const int16_t reference = CW(file);
    status = GetEOF(reference, &length);
    Ptr contents = NULL;
    if (!status) {
        if (length < 0) {
            status = paramErr;
        }
        else {
            contents = NewPtr(length ? length : 1);
            if (!contents)
                status = memFullErr;
        }
    }
    if (!status && length) {
        LONGINT actual = length;
        status = FSRead(reference, &actual, contents);
        if (!status && actual != length)
            status = eofErr;
    }
    const OSErr closed = FSClose(reference);
    if (!status)
        status = closed;
    if (!status)
        url_read_finder_metadata(ref, &source);
    if (!status)
        status = url_write_local_file(&destination, contents, length, flags, ref->creator, ref->type);
    if (contents)
        DisposPtr(contents);
    return url_result(call, status);
}

static int url_simple_transfer(ROMlib_carbon_ppc_frame* call, const char* name, ROMlib_carbon_frame_entry transfer)
{
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_load_reference("URLAccessLib", name, &saved))
        return ROMlib_carbon_invoke_frame(saved.function, call);
    _Alignas(16) uint32_t token = 0;
    ROMlib_carbon_ppc_frame reference = {.words = {call->words[0], US_TO_SYN68K(&token)}, .stack = call->stack};
    if (!carbon_URLNewReference(&reference))
        return 0;
    if (reference.words[0])
        return url_result(call, (int32_t)reference.words[0]);

    const uint32_t address = CL(token);
    call->words[0] = address;
    const int transferred = transfer(call);
    ROMlib_carbon_ppc_frame cleanup = {.words = {address}, .stack = call->stack};
    return carbon_URLDisposeReference(&cleanup) && transferred;
}

static int carbon_URLSimpleDownload(ROMlib_carbon_ppc_frame* call)
{
    return url_simple_transfer(call, "URLSimpleDownload", carbon_URLDownload);
}

static int carbon_URLSimpleUpload(ROMlib_carbon_ppc_frame* call)
{
    return url_simple_transfer(call, "URLSimpleUpload", carbon_URLUpload);
}

static int carbon_URLOpen(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLOpen", call, url_invalid_ref);
    if (call->words[1] || call->words[2] || ref->borrowed || (ref->state && ref->state != url_completed))
        return url_result(call, url_invalid_call);
    if (!ref->buffer && !(ref->buffer = NewPtr(url_buffer_extent)))
        return url_result(call, memFullErr);
    ref->notify = call->words[3];
    ref->events = call->words[4];
    ref->context = call->words[5];
    ref->transferred = ref->buffered = ref->size = 0;
    ref->error = url_open_file(call, ref);
    ref->state = url_initiating;
    return url_result(call, noErr);
}

static int url_notify(url_access_ref* ref)
{
    if (!ref->notify || !(ref->events & (UINT32_C(1) << (ref->state - 1))))
        return 1;
    _Alignas(32) uint32_t info[5] = {0, CL(US_TO_SYN68K(ref->token)), 0, CL(ref->transferred), 0};
    const uint32_t arguments[] = {ref->context, ref->state, US_TO_SYN68K(info)};
    uint32_t result;
    if (!ROMlib_carbon_invoke_callback(SYN68K_TO_US_CHECK0(ref->notify), arguments, 3, &result))
        return 0;
    if (result && ref->state != url_completed && ref->state != url_aborting) {
        ref->error = result;
        ref->state = url_aborting;
    }
    return 1;
}

static int url_advance(url_access_ref* ref)
{
    switch (ref->state) {
    case url_initiating:
        if (!url_notify(ref) || ref->disposed)
            return ref->disposed;
        if (ref->state == url_aborting)
            return 1;
        ref->state = ref->error ? url_error : url_found;
        break;
    case url_found:
        ref->state = url_downloading;
        break;
    case url_available:
        if (ref->borrowed || ref->buffered)
            return 1;
        /* Fall through to refill the released buffer. */
    case url_downloading: {
        if (ref->transferred == ref->size) {
            url_close(ref);
            ref->state = url_transaction_complete;
            break;
        }
        LONGINT amount = MIN(ref->size - ref->transferred, url_buffer_extent);
        ref->error = FSRead(ref->file, &amount, ref->buffer);
        if (ref->error || amount <= 0) {
            if (!ref->error)
                ref->error = eofErr;
            url_close(ref);
            ref->state = url_error;
            break;
        }
        ref->transferred += amount;
        ref->buffered = amount;
        ref->state = url_available;
        break;
    }
    case url_aborting:
        url_close(ref);
        if (!ref->borrowed)
            ref->buffered = 0;
        if (!url_notify(ref) || ref->disposed)
            return ref->disposed;
        /* Fall through to completion. */
    case url_error:
    case url_transaction_complete:
        ref->state = url_completed;
        break;
    default:
        return 1;
    }
    return url_notify(ref);
}

static int carbon_URLIdle(ROMlib_carbon_ppc_frame* call)
{
    if (url_pumping)
        return url_result(call, noErr);
    url_pumping = 1;
    int ok = 1;
    for (url_access_ref* ref = url_references; ok && ref; ref = ref->next)
        if (!ref->disposed)
            ok = url_advance(ref);
    url_pumping = 0;
    url_reap();
    return ok && url_original("URLIdle", call, noErr);
}

static int carbon_URLAbort(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLAbort", call, url_invalid_ref);
    if (!ref->state || ref->state == url_completed)
        return url_result(call, url_invalid_call);
    ref->state = url_aborting;
    ref->error = -128; /* userCanceledErr */
    return url_result(call, noErr);
}

static int carbon_URLGetCurrentState(ROMlib_carbon_ppc_frame* call)
{
    const url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLGetCurrentState", call, url_invalid_ref);
    if (!url_writable(call->words[1], 4))
        return url_result(call, paramErr);
    return cfp_write(call->words[1], ref->state) && url_result(call, noErr);
}

static int carbon_URLGetError(ROMlib_carbon_ppc_frame* call)
{
    const url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLGetError", call, url_invalid_ref);
    if (!url_writable(call->words[1], 4))
        return url_result(call, paramErr);
    return cfp_write(call->words[1], ref->error) && url_result(call, noErr);
}

static int carbon_URLGetDataAvailable(ROMlib_carbon_ppc_frame* call)
{
    const url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLGetDataAvailable", call, url_invalid_ref);
    if (!url_writable(call->words[1], 4))
        return url_result(call, paramErr);
    return cfp_write(call->words[1], ref->state == url_available && !ref->borrowed ? ref->buffered : 0) &&
           url_result(call, noErr);
}

static int carbon_URLGetBuffer(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLGetBuffer", call, url_invalid_ref);
    if (!url_writable(call->words[1], 4) || !url_writable(call->words[2], 4))
        return url_result(call, paramErr);
    uint32_t address = 0, size = 0;
    if (ref->state == url_available && !ref->borrowed && ref->buffered) {
        address = US_TO_SYN68K(ref->buffer);
        size = ref->buffered;
        ref->borrowed = 1;
    }
    return cfp_write(call->words[1], address) && cfp_write(call->words[2], size) && url_result(call, noErr);
}

static int carbon_URLReleaseBuffer(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLReleaseBuffer", call, url_invalid_ref);
    if (!ref->borrowed || call->words[1] != US_TO_SYN68K(ref->buffer))
        return url_result(call, url_invalid_call);
    ref->borrowed = 0;
    ref->buffered = 0;
    return url_result(call, noErr);
}

static int url_property(ROMlib_carbon_ppc_frame* call, int size_only)
{
    const url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original(size_only ? "URLGetPropertySize" : "URLGetProperty", call, url_invalid_ref);
    const char* property = url_guest_string(call->words[1], 64);
    if (!property)
        return url_result(call, paramErr);
    const void* bytes;
    uint32_t word, length;
    if (!strcmp(property, "URLString")) {
        bytes = ref->text;
        length = strlen(ref->text) + 1;
    }
    else {
        if (!strcmp(property, "URLResourceSize")) {
            if (ref->state < url_found || ref->error)
                return url_result(call, url_property_pending);
            word = CL(ref->size);
        }
        else if (!strcmp(property, "URLFileType"))
            word = CL(ref->type);
        else if (!strcmp(property, "URLFileCreator"))
            word = CL(ref->creator);
        else
            return url_result(call, url_unknown_property);
        bytes = &word;
        length = 4;
    }
    if (size_only) {
        if (!url_writable(call->words[2], 4))
            return url_result(call, paramErr);
        return cfp_write(call->words[2], length) && url_result(call, noErr);
    }
    if ((int32_t)call->words[3] < 0)
        return url_result(call, paramErr);
    if (call->words[3] < length)
        return url_result(call, url_short_buffer);
    void* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], length, 1) : NULL;
    if (!output)
        return url_result(call, paramErr);
    memcpy(output, bytes, length);
    return url_result(call, noErr);
}

static int carbon_URLGetProperty(ROMlib_carbon_ppc_frame* call)
{
    return url_property(call, 0);
}

static int carbon_URLGetPropertySize(ROMlib_carbon_ppc_frame* call)
{
    return url_property(call, 1);
}

static int carbon_URLSetProperty(ROMlib_carbon_ppc_frame* call)
{
    url_access_ref* ref = url_reference(call->words[0]);
    if (!ref)
        return url_original("URLSetProperty", call, url_invalid_ref);
    const char* property = url_guest_string(call->words[1], 64);
    if (!property)
        return url_result(call, paramErr);
    uint32_t* word;
    if (!strcmp(property, "URLFileType")) {
        word = &ref->type;
    }
    else if (!strcmp(property, "URLFileCreator")) {
        word = &ref->creator;
    }
    else if (!strcmp(property, "URLString") || !strcmp(property, "URLResourceSize"))
        return url_result(call, url_readonly_property);
    else
        return url_result(call, url_unknown_property);
    if (call->words[3] != 4 || !call->words[2] || !ROMlib_carbon_try_guest_memory(call->words[2], 4, 0))
        return url_result(call, paramErr);
    if (!cfp_get(call->words[2], word))
        return 0;
    if (word == &ref->type)
        ref->type_overridden = 1;
    else
        ref->creator_overridden = 1;
    return url_result(call, noErr);
}

#endif
