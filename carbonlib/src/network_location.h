/*+===================================================================
  File:      network_location.h

  Summary:   Implements Network Services Location records and result-buffer iteration.

  Classes:   None.

  Functions: Private frame adapters for the Carbon export registry.

  Origin:    Universal Interfaces 3.4.2 NSLCore.h and System 9 NSLPPCLib.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_NETWORK_LOCATION_H
#define ROMAW_CARBON_NETWORK_LOCATION_H

#include "MemoryMgr.h"
#include "ResourceMgr.h"
#include "ToolboxEvent.h"
#include "rsys/resource.h"
#include "rsys/system_resources.h"

enum {
    nsl_bad_parameter = -4176,
    nsl_bad_list = -4184,
    nsl_bad_data = -4193,
    nsl_bad_service = -4194,
    nsl_list_header = 8,
    nsl_record_tag = 0x4e534c5f,
    nsl_neighborhood_event = 7,
};

static int carbon_NSLStandardGetURL(ROMlib_carbon_ppc_frame* call)
{
    _Alignas(8) Byte library_name[] = {14, 'N', 'S', 'L', ' ', 'U', 'I', ' ', 'L', 'i', 'b', 'r', 'a', 'r', 'y'};
    _Alignas(8) Byte entry_name[] = {18, '_', 'N', 'S', 'L', 'S', 't', 'a', 'n', 'd', 'a', 'r', 'd', 'G', 'e', 't', 'U', 'R', 'L'};
    _Alignas(8) uint32 connection = 0, entry = 0, main_address = 0;
    _Alignas(8) Byte error_name[256] = {0}, symbol_class = 0;
    const int16 previous_file = CurResFile();
    ROMlib_carbon_ppc_frame load = {.words = {US_TO_SYN68K(library_name), TICK("pwpc"), 1, US_TO_SYN68K(&connection),
                                              US_TO_SYN68K(&main_address), US_TO_SYN68K(error_name)}};
    if (!ROMlib_carbon_call_cfm("GetSharedLibrary", &load)) {
        ROMlib_carbon_reference ref;
        return ROMlib_carbon_load_reference("NSLPPCLib", "NSLStandardGetURL", &ref) &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    }

    uint32 result = (uint32)(int32)-4174;
    int handled = 1;
    if (!(int16)load.words[0]) {
        ROMlib_carbon_ppc_frame find = {.words = {CL(connection), US_TO_SYN68K(entry_name), US_TO_SYN68K(&entry),
                                                  US_TO_SYN68K(&symbol_class)}};
        handled = ROMlib_carbon_call_cfm("FindSymbol", &find);
        if (handled && !(int16)find.words[0] && entry && (symbol_class == 0 || symbol_class == 2)) {
            const int16 opened_file = CurResFile();
            handled = cfp_callback(CL(entry), call->words, 6, &result);
            if (opened_file != 2 && opened_file != previous_file)
                CloseResFile(opened_file);
        }
    }
    if (connection) {
        ROMlib_carbon_ppc_frame close = {.words = {US_TO_SYN68K(&connection)}};
        handled = ROMlib_carbon_call_cfm("CloseConnection", &close) && handled;
    }
    call->words[0] = result;
    return handled;
}

static void nsl_store_word(void* target, uint16 value)
{
    value = CW(value);
    memcpy(target, &value, sizeof value);
}

static void nsl_store_long(void* target, uint32 value)
{
    value = CL(value);
    memcpy(target, &value, sizeof value);
}

static uint32 nsl_read_long(const void* source)
{
    uint32 value;
    memcpy(&value, source, sizeof value);
    return CL(value);
}

static const char* nsl_string(uint32 address, size_t* length)
{
    *length = 0;
    for (size_t i = 0; address && i <= UINT16_MAX && i <= UINT32_MAX - address; ++i) {
        const char* character = ROMlib_carbon_try_guest_memory(address + i, 1, 0);
        if (!character)
            return NULL;
        if (!*character) {
            *length = i;
            return ROMlib_carbon_try_guest_memory(address, i + 1, 0);
        }
    }
    return NULL;
}

static int nsl_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

typedef struct nsl_lookup {
    struct nsl_lookup* next;
    Byte* info;
    uint32_t token;
    uint32_t notifier;
    uint32_t client_token;
    uint32_t buffer, capacity, event;
    Byte* pending;
    size_t pending_length, cursor;
} nsl_lookup;

typedef struct nsl_client {
    struct nsl_client* next;
    nsl_lookup* requests;
    uint32_t token;
} nsl_client;

typedef struct nsl_service {
    struct nsl_service* next;
    size_t url_length, scheme_length, neighborhood_length;
    Byte data[];
} nsl_service;

static nsl_service* nsl_services;
static nsl_client* nsl_clients;
static uint32_t nsl_serial = 0x80000000;

static int nsl_reference(const char* name, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    return ROMlib_carbon_load_reference("NSLPPCLib", name, &original) &&
           ROMlib_carbon_invoke_frame(original.function, call);
}

static nsl_client** nsl_client_link(uint32_t token)
{
    nsl_client** link = &nsl_clients;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static nsl_lookup** nsl_request_link(uint32_t token)
{
    for (nsl_client* client = nsl_clients; client; client = client->next) {
        for (nsl_lookup** link = &client->requests; *link; link = &(*link)->next) {
            if ((*link)->token == token)
                return link;
        }
    }
    return NULL;
}

static void nsl_dispose_request(nsl_lookup** link)
{
    nsl_lookup* request = *link;
    *link = request->next;
    free(request->pending);
    DisposPtr((Ptr)request->info);
    free(request);
}

static void nsl_dispose_client(nsl_client** link)
{
    nsl_client* client = *link;
    while (client->requests)
        nsl_dispose_request(&client->requests);
    *link = client->next;
    free(client);
}

void ROMlib_carbon_nsl_reset(void)
{
    while (nsl_clients)
        nsl_dispose_client(&nsl_clients);
    while (nsl_services) {
        nsl_service* entry = nsl_services;
        nsl_services = entry->next;
        free(entry);
    }
}

static Byte* nsl_error_result(uint32_t address)
{
    return address ? ROMlib_carbon_try_guest_memory(address, 8, true) : NULL;
}

static int nsl_return_error(Byte* result, int32_t status)
{
    nsl_store_long(result, status);
    nsl_store_long(result + 4, 0);
    return 1;
}

static int carbon_NSLOpenNavigationAPI(ROMlib_carbon_ppc_frame* call)
{
    /* Keep reference-library clients with their original backend throughout their lifetime. */
    if (nsl_reference("NSLOpenNavigationAPI", call))
        return 1;
    const uint32_t output = call->words[0];
    if (!output || !ROMlib_carbon_try_guest_memory(output, sizeof(uint32_t), true))
        return nsl_result(call, nsl_bad_parameter);
    nsl_client* client = nsl_serial != UINT32_MAX ? calloc(1, sizeof *client) : NULL;
    if (!client)
        return nsl_result(call, memFullErr);

    client->token = ++nsl_serial;
    if (!cfp_write(output, client->token)) {
        free(client);
        return nsl_result(call, nsl_bad_parameter);
    }
    client->next = nsl_clients;
    nsl_clients = client;
    return nsl_result(call, noErr);
}

static int carbon_NSLCloseNavigationAPI(ROMlib_carbon_ppc_frame* call)
{
    nsl_client** link = nsl_client_link(call->words[0]);
    if (!*link)
        return nsl_reference("NSLCloseNavigationAPI", call);
    nsl_dispose_client(link);
    return 1;
}

static int carbon_NSLPrepareRequest(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    nsl_client* client = *nsl_client_link(args[3]);
    if (!client)
        return nsl_reference("NSLPrepareRequest", call);

    Byte* result = nsl_error_result(args[0]);
    if (!result)
        return 0;
    Byte* token = args[4] ? ROMlib_carbon_try_guest_memory(args[4], 4, true) : NULL;
    Byte* info = args[7] ? ROMlib_carbon_try_guest_memory(args[7], 4, true) : NULL;
    if (!token || !info || !args[5] || !args[6] || args[6] > INT32_MAX ||
        !ROMlib_carbon_try_guest_memory(args[5], args[6], true))
        return nsl_return_error(result, nsl_bad_parameter);

    nsl_lookup* request = nsl_serial != UINT32_MAX ? calloc(1, sizeof *request) : NULL;
    if (!request)
        return nsl_return_error(result, memFullErr);
    /* The packed 58-byte async information block precedes the manager's private token. */
    request->info = (Byte*)NewPtrSysClear(64);
    if (!request->info) {
        free(request);
        return nsl_return_error(result, memFullErr);
    }

    request->token = ++nsl_serial;
    request->notifier = args[1];
    request->client_token = client->token;
    request->buffer = args[5];
    request->capacity = args[6];
    nsl_store_long(request->info, args[2]);
    nsl_store_long(request->info + 4, US_TO_SYN68K(request->info + 60));
    nsl_store_long(request->info + 8, args[5]);
    nsl_store_long(request->info + 16, args[6]);
    nsl_store_long(request->info + 60, request->token);
    nsl_store_long(token, request->token);
    nsl_store_long(info, US_TO_SYN68K(request->info));
    request->next = client->requests;
    client->requests = request;
    return nsl_return_error(result, noErr);
}

static int carbon_NSLDeleteRequest(ROMlib_carbon_ppc_frame* call)
{
    nsl_lookup** link = nsl_request_link(call->words[1]);
    if (!link)
        return nsl_reference("NSLDeleteRequest", call);
    Byte* result = nsl_error_result(call->words[0]);
    if (!result)
        return 0;
    nsl_return_error(result, noErr);
    nsl_dispose_request(link);
    return 1;
}

/* Both list formats start with a count and a payload byte length. Services
   are Pascal strings. Protocols prefix each Pascal name with a record length
   and follow the name with an empty two-byte data field. */
static size_t nsl_list_encode(const char* list, size_t length, bool protocols, unsigned char* output)
{
    size_t used = 0, count = 0;
    for (size_t start = 0; start < length;) {
        size_t end = start;
        while (end < length && list[end] != ',')
            ++end;
        const size_t name_length = end - start;
        if (name_length > 127)
            return 0;
        if (name_length) {
            const size_t record_size = 1 + name_length + (protocols ? 4 : 0);
            if (record_size > UINT16_MAX - nsl_list_header - used)
                return 0;
            if (output) {
                unsigned char* entry = output + nsl_list_header + used;
                if (protocols) {
                    nsl_store_word(entry, record_size);
                    nsl_store_word(entry + record_size - 2, 0);
                    entry += 2;
                }
                *entry = name_length;
                memcpy(entry + 1, list + start, name_length);
            }
            used += record_size;
            ++count;
        }
        start = end + 1;
    }
    if (output) {
        nsl_store_long(output, count);
        nsl_store_long(output + 4, used);
    }
    return nsl_list_header + used;
}

static int carbon_NSLLibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    return nsl_result(call, 0x10100);
}

static int carbon_NSLMakeNewServicesList(ROMlib_carbon_ppc_frame* call)
{
    size_t length;
    const char* list = nsl_string(call->words[0], &length);
    if (call->words[0] && !list)
        return nsl_result(call, 0);
    const size_t size = nsl_list_encode(list, length, false, NULL);
    Handle handle = size ? NewHandleClear(MAX(256, size)) : NULL;
    if (handle)
        nsl_list_encode(list, length, false, (unsigned char*)STARH(handle));
    return nsl_result(call, handle ? US_TO_SYN68K(handle) : 0);
}

static int carbon_NSLDisposeServicesList(ROMlib_carbon_ppc_frame* call)
{
    Handle list = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof(uint32), 1) : NULL;
    if (list)
        DisposHandle(list);
    return 1;
}

static bool nsl_list_payload(const unsigned char* list, size_t size, uint32* length)
{
    if (!list || size < nsl_list_header)
        return false;
    *length = nsl_read_long(list + 4);
    return *length <= size - nsl_list_header;
}

static int carbon_NSLAddServiceToServicesList(ROMlib_carbon_ppc_frame* call)
{
    /* Classic PPC returns NSLError in caller-provided storage. */
    uint32_t* result = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 8, 1) : NULL;
    if (!result)
        return 0;
    const uint32 address = call->words[1];
    uint32 extent = 0, used;
    const unsigned char* list = cfp_handle_data(address, &extent, 0);
    size_t length;
    const char* name = nsl_string(call->words[2], &length);
    int status = noErr;
    if (!nsl_list_payload(list, extent, &used))
        status = nsl_bad_list;
    else if (!name || length > 127)
        status = nsl_bad_service;
    else if (length) {
        unsigned char entry[128] = {(unsigned char)length};
        memcpy(entry + 1, name, length);
        Handle handle = ROMlib_carbon_try_guest_memory(address, sizeof(uint32), 1);
        const uint32 needed = nsl_list_header + used + length + 1;
        if (needed > UINT16_MAX)
            status = memFullErr;
        else if (needed > extent) {
            SetHandleSize(handle, MAX(needed, extent + 256));
            status = MemError();
        }
        if (!status) {
            unsigned char* updated = (unsigned char*)STARH(handle);
            memcpy(updated + nsl_list_header + used, entry, length + 1);
            nsl_store_long(updated, nsl_read_long(updated) + 1);
            nsl_store_long(updated + 4, used + length + 1);
        }
    }
    nsl_store_long(result, status);
    nsl_store_long((unsigned char*)result + 4, 0);
    return 1;
}

static int carbon_NSLServiceIsInServiceList(ROMlib_carbon_ppc_frame* call)
{
    uint32 extent = 0, used;
    const unsigned char* list = cfp_handle_data(call->words[0], &extent, 0);
    size_t length;
    const char* name = nsl_string(call->words[1], &length);
    if (!name || !nsl_list_payload(list, extent, &used))
        return nsl_result(call, 0);
    uint32 count = nsl_read_long(list);
    if (!count)
        return nsl_result(call, 1);
    size_t offset = 0;
    for (const unsigned char* names = list + nsl_list_header; count && offset < used; --count) {
        const size_t entry = names[offset++];
        if (entry > used - offset)
            break;
        if (entry == length && !memcmp(names + offset, name, entry))
            return nsl_result(call, 1);
        offset += entry;
    }
    return nsl_result(call, 0);
}

static int carbon_NSLMakeNewNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    size_t name_length, protocols_length;
    const char* name = nsl_string(call->words[0], &name_length);
    const char* protocols = nsl_string(call->words[1], &protocols_length);
    if ((call->words[0] && !name) || (call->words[1] && !protocols) || name_length > 127)
        return nsl_result(call, 0);
    const size_t payload = nsl_list_encode(protocols, protocols_length, true, NULL);
    unsigned char* neighborhood = payload ? (unsigned char*)NewPtrClear(1 + name_length + payload) : NULL;
    if (!neighborhood)
        return nsl_result(call, 0);
    neighborhood[0] = name_length;
    if (name_length)
        memcpy(neighborhood + 1, name, name_length);
    nsl_list_encode(protocols, protocols_length, true, neighborhood + 1 + name_length);
    return nsl_result(call, US_TO_SYN68K(neighborhood));
}

static uint32 nsl_neighborhood_size(uint32 address, uint32 available)
{
    const unsigned char* name_length = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    if (!name_length)
        return 0;
    const uint32 prefix = 1 + *name_length + nsl_list_header;
    if (prefix > available || address > UINT32_MAX - prefix)
        return 0;
    const unsigned char* record = ROMlib_carbon_try_guest_memory(address, prefix, 0);
    if (!record)
        return 0;
    const uint32 payload = nsl_read_long(record + prefix - 4);
    return payload <= available - prefix && payload <= UINT32_MAX - address - prefix &&
                   ROMlib_carbon_try_guest_memory(address, prefix + payload, 0)
               ? prefix + payload
               : 0;
}

static size_t nsl_url_scheme_length(const char* url, size_t length)
{
    size_t scheme = 0;
    for (; scheme < length && url[scheme] != ':'; ++scheme) {
        const unsigned char c = url[scheme];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (scheme && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))))
            return 0;
    }
    if (!scheme || scheme == length || scheme + 1 == length)
        return 0;
    for (size_t index = scheme + 1; index < length; ++index) {
        const unsigned char c = url[index];
        if (c <= ' ' || c >= 127 || c == ',')
            return 0;
    }
    return scheme;
}

static int nsl_update_registration(ROMlib_carbon_ppc_frame* call, bool registering)
{
    const char* original = registering ? "NSLStandardRegisterURL" : "NSLStandardDeregisterURL";
    if (nsl_reference(original, call))
        return 1;
    const uint32_t* args = call->words;
    Byte* result = nsl_error_result(args[0]);
    if (!result)
        return 0;
    size_t url_length;
    const char* url = nsl_string(args[1], &url_length);
    const size_t scheme_length = url ? nsl_url_scheme_length(url, url_length) : 0;
    if (!scheme_length)
        return nsl_return_error(result, -4172); /* kNSLBadURLSyntax */
    const size_t neighborhood_length = nsl_neighborhood_size(args[2], UINT16_MAX);
    const Byte* neighborhood =
        neighborhood_length ? ROMlib_carbon_try_guest_memory(args[2], neighborhood_length, false) : NULL;
    if (args[2] && !neighborhood)
        return nsl_return_error(result, nsl_bad_data);

    nsl_service** link = &nsl_services;
    while (*link) {
        nsl_service* entry = *link;
        if (entry->url_length == url_length && entry->neighborhood_length == neighborhood_length &&
            !memcmp(entry->data, url, url_length) &&
            (!neighborhood_length || !memcmp(entry->data + url_length, neighborhood, neighborhood_length)))
            break;
        link = &entry->next;
    }
    if (registering && !*link) {
        nsl_service* entry = malloc(sizeof *entry + url_length + neighborhood_length);
        if (!entry)
            return nsl_return_error(result, memFullErr);
        *entry = (nsl_service){.url_length = url_length,
                               .scheme_length = scheme_length,
                               .neighborhood_length = neighborhood_length};
        memcpy(entry->data, url, url_length);
        if (neighborhood_length)
            memcpy(entry->data + url_length, neighborhood, neighborhood_length);
        *link = entry;
    }
    else if (!registering && *link) {
        nsl_service* entry = *link;
        *link = entry->next;
        free(entry);
    }
    return nsl_return_error(result, noErr);
}

static int carbon_NSLStandardRegisterURL(ROMlib_carbon_ppc_frame* call)
{
    return nsl_update_registration(call, true);
}

static int carbon_NSLStandardDeregisterURL(ROMlib_carbon_ppc_frame* call)
{
    return nsl_update_registration(call, false);
}

static int carbon_NSLCopyNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0];
    const uint32 size = nsl_neighborhood_size(address, UINT16_MAX);
    Ptr copy = size ? NewPtr(size) : NULL;
    if (copy)
        memcpy(copy, ROMlib_carbon_try_guest_memory(address, size, 0), size);
    return nsl_result(call, copy ? US_TO_SYN68K(copy) : 0);
}

static int carbon_NSLGetNeighborhoodLength(ROMlib_carbon_ppc_frame* call)
{
    return nsl_result(call, nsl_neighborhood_size(call->words[0], UINT16_MAX));
}

static int carbon_NSLGetNameFromNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0];
    const unsigned char* length = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    return cfp_write(call->words[1], length ? address + 1 : 0) && cfp_write(call->words[2], length ? *length : 0);
}

static int nsl_dispose_pointer(ROMlib_carbon_ppc_frame* call)
{
    Ptr pointer = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 1, 1) : NULL;
    if (pointer)
        DisposPtr(pointer);
    return nsl_result(call, 0);
}

static int carbon_NSLFreeTypedDataPtr(ROMlib_carbon_ppc_frame* call)
{
    return nsl_dispose_pointer(call);
}

static int carbon_NSLFreeNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    return nsl_dispose_pointer(call);
}

static int carbon_NSLFreeURL(ROMlib_carbon_ppc_frame* call)
{
    return nsl_dispose_pointer(call);
}

static int carbon_NSLMakeServicesRequestPB(ROMlib_carbon_ppc_frame* call)
{
    const uint32 output = call->words[1];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return nsl_result(call, paramErr);
    uint32 extent = 0, used = 0;
    const uint32 handle = call->words[0];
    const unsigned char* list = handle ? cfp_handle_data(handle, &extent, 0) : NULL;
    if (handle && !nsl_list_payload(list, extent, &used))
        return nsl_result(call, nsl_bad_list);
    if (used > UINT16_MAX - nsl_list_header)
        return nsl_result(call, nsl_bad_list);
    const uint32 payload = nsl_list_header + used;
    unsigned char* packet = (unsigned char*)NewPtrClear(8 + payload);
    if (packet) {
        nsl_store_long(packet, nsl_record_tag);
        nsl_store_long(packet + 4, payload + 1);
        if (handle) {
            list = cfp_handle_data(handle, &extent, 0);
            if (!list) {
                DisposPtr((Ptr)packet);
                return nsl_result(call, nsl_bad_list);
            }
            memcpy(packet + 8, list, payload);
        }
    }
    cfp_write(output, packet ? US_TO_SYN68K(packet) : 0);
    return nsl_result(call, packet ? noErr : memFullErr);
}

static int nsl_record_outputs(ROMlib_carbon_ppc_frame* call, unsigned index, uint32 pointer, uint16 length)
{
    void* size = call->words[index + 1] ? ROMlib_carbon_try_guest_memory(call->words[index + 1], 2, 1) : NULL;
    if (!size || !call->words[index] || !cfp_write(call->words[index], pointer))
        return nsl_result(call, paramErr);
    nsl_store_word(size, length);
    return nsl_result(call, noErr);
}

static int carbon_NSLParseServicesRequestPB(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0];
    const unsigned char* packet = address ? ROMlib_carbon_try_guest_memory(address, 16, 0) : NULL;
    if (!packet || nsl_read_long(packet) != nsl_record_tag)
        return nsl_result(call, nsl_bad_data);
    const uint32 used = nsl_read_long(packet + 12);
    if (used > UINT16_MAX - nsl_list_header || !ROMlib_carbon_try_guest_memory(address, 16 + used, 0))
        return nsl_result(call, nsl_bad_data);
    return nsl_record_outputs(call, 1, address + 8, nsl_list_header + used);
}

static bool nsl_matches_scheme(const nsl_service* entry, const Byte* types, size_t length)
{
    for (size_t offset = 0; offset < length;) {
        const size_t size = types[offset++];
        if (size > length - offset)
            return false;
        if (size == entry->scheme_length) {
            size_t index = 0;
            for (; index < size; ++index) {
                unsigned char first = entry->data[index], second = types[offset + index];
                if (first >= 'A' && first <= 'Z')
                    first += 'a' - 'A';
                if (second >= 'A' && second <= 'Z')
                    second += 'a' - 'A';
                if (first != second)
                    break;
            }
            if (index == size)
                return true;
        }
        offset += size;
    }
    return false;
}

static bool nsl_matches_registration(const nsl_service* entry, const Byte* neighborhood, size_t neighborhood_length,
                                     const Byte* types, size_t types_length)
{
    return (!neighborhood || (entry->neighborhood_length == neighborhood_length &&
                             !memcmp(entry->data + entry->url_length, neighborhood, neighborhood_length))) &&
           nsl_matches_scheme(entry, types, types_length);
}

static OSErr nsl_snapshot_services(nsl_lookup* request, uint32_t neighborhood_address, uint32_t packet_address)
{
    const size_t neighborhood_length = nsl_neighborhood_size(neighborhood_address, UINT16_MAX);
    const Byte* neighborhood =
        neighborhood_length ? ROMlib_carbon_try_guest_memory(neighborhood_address, neighborhood_length, false) : NULL;
    const Byte* packet = packet_address ? ROMlib_carbon_try_guest_memory(packet_address, 16, false) : NULL;
    if ((neighborhood_address && !neighborhood) || !packet || nsl_read_long(packet) != nsl_record_tag)
        return nsl_bad_data;
    const uint32_t length = nsl_read_long(packet + 12);
    if (length > UINT16_MAX - nsl_list_header ||
        !(packet = ROMlib_carbon_try_guest_memory(packet_address, 16 + length, false)))
        return nsl_bad_list;

    size_t offset = 0, count = 0;
    for (const Byte* types = packet + 16; offset < length; ++count) {
        const size_t size = types[offset++];
        if (!size || size > length - offset)
            return nsl_bad_list;
        offset += size;
    }
    if (count != nsl_read_long(packet + 8))
        return nsl_bad_list;

    size_t extent = 0;
    for (const nsl_service* entry = nsl_services; entry; entry = entry->next) {
        if (!nsl_matches_registration(entry, neighborhood, neighborhood_length, packet + 16, length))
            continue;
        if (entry->url_length + 2 > INT32_MAX - extent)
            return memFullErr;
        extent += entry->url_length + 2;
    }
    Byte* copy = extent ? malloc(extent) : NULL;
    if (extent && !copy)
        return memFullErr;
    Byte* cursor = copy;
    for (const nsl_service* entry = nsl_services; entry; entry = entry->next) {
        if (nsl_matches_registration(entry, neighborhood, neighborhood_length, packet + 16, length)) {
            nsl_store_word(cursor, entry->url_length);
            memcpy(cursor + 2, entry->data, entry->url_length);
            cursor += entry->url_length + 2;
        }
    }
    request->pending = copy;
    request->pending_length = extent;
    request->cursor = 0;
    return noErr;
}

static bool nsl_same_neighborhood(const nsl_service* first, const nsl_service* second)
{
    return first->neighborhood_length == second->neighborhood_length &&
           !memcmp(first->data + first->url_length, second->data + second->url_length, first->neighborhood_length);
}

static bool nsl_first_neighborhood(const nsl_service* entry)
{
    for (const nsl_service* prior = nsl_services; prior != entry; prior = prior->next) {
        if (nsl_same_neighborhood(prior, entry))
            return false;
    }
    return true;
}

static bool nsl_matches_neighborhood_query(const nsl_service* entry, const Byte* neighborhood, size_t length)
{
    if (!entry->neighborhood_length)
        return false;
    if (!neighborhood)
        return true;

    const Byte* candidate = entry->data + entry->url_length;
    const size_t name_length = neighborhood[0], candidate_name_length = candidate[0];
    if (name_length && (name_length != candidate_name_length || memcmp(neighborhood + 1, candidate + 1, name_length)))
        return false;

    const size_t offset = 1 + name_length + nsl_list_header;
    const size_t candidate_offset = 1 + candidate_name_length + nsl_list_header;
    return offset == length ||
           (length - offset == entry->neighborhood_length - candidate_offset &&
            !memcmp(neighborhood + offset, candidate + candidate_offset, length - offset));
}

static OSErr nsl_snapshot_neighborhoods(nsl_lookup* request, uint32_t address)
{
    const size_t length = nsl_neighborhood_size(address, UINT16_MAX);
    const Byte* neighborhood = length ? ROMlib_carbon_try_guest_memory(address, length, false) : NULL;
    if (address && !neighborhood)
        return nsl_bad_data;

    size_t extent = 0;
    for (const nsl_service* entry = nsl_services; entry; entry = entry->next) {
        if (!nsl_matches_neighborhood_query(entry, neighborhood, length) || !nsl_first_neighborhood(entry))
            continue;
        if (entry->neighborhood_length + 2 > INT32_MAX - extent)
            return memFullErr;
        extent += entry->neighborhood_length + 2;
    }
    Byte* copy = extent ? malloc(extent) : NULL;
    if (extent && !copy)
        return memFullErr;
    Byte* cursor = copy;
    for (const nsl_service* entry = nsl_services; entry; entry = entry->next) {
        if (nsl_matches_neighborhood_query(entry, neighborhood, length) && nsl_first_neighborhood(entry)) {
            nsl_store_word(cursor, entry->neighborhood_length);
            memcpy(cursor + 2, entry->data + entry->url_length, entry->neighborhood_length);
            cursor += entry->neighborhood_length + 2;
        }
    }
    request->pending = copy;
    request->pending_length = extent;
    request->cursor = 0;
    return noErr;
}

static OSErr nsl_deliver_page(nsl_lookup* request)
{
    Byte* buffer = ROMlib_carbon_try_guest_memory(request->buffer, request->capacity, true);
    size_t used = 0;
    uint32_t count = 0;
    OSErr status = buffer ? noErr : nsl_bad_parameter;
    while (!status && request->cursor < request->pending_length) {
        uint16_t encoded;
        const Byte* entry = request->pending + request->cursor;
        memcpy(&encoded, entry, sizeof encoded);
        const size_t size = CW(encoded);
        const bool delimiter = count && request->event != nsl_neighborhood_event;
        if (size + delimiter > request->capacity - used) {
            if (!count)
                status = -4187; /* kNSLBufferTooSmallForData */
            break;
        }
        if (delimiter)
            buffer[used++] = ',';
        memcpy(buffer + used, entry + 2, size);
        used += size;
        ++count;
        request->cursor += size + 2;
    }

    const bool complete = status || request->cursor == request->pending_length;
    if (complete) {
        free(request->pending);
        request->pending = NULL;
        request->pending_length = request->cursor = 0;
    }
    nsl_store_long(request->info + 12, used);
    nsl_store_long(request->info + 36, count);
    nsl_store_word(request->info + 44, complete ? 3 : 1); /* complete or buffer full */
    nsl_store_long(request->info + 46, status);
    nsl_store_long(request->info + 50, 0);
    return status;
}

static void nsl_notify(const nsl_lookup* request)
{
    if (request->notifier) {
        ROMlib_carbon_ppc_frame notify = {.words = {US_TO_SYN68K(request->info)}};
        uint32_t ignored;
        ROMlib_carbon_invoke_mixed_upp(request->notifier, 0xc0, &notify, &ignored);
    }
}

static int nsl_start_lookup(ROMlib_carbon_ppc_frame* call, bool neighborhoods)
{
    const uint32_t* args = call->words;
    nsl_lookup** link = nsl_request_link(args[1]);
    if (!link)
        return nsl_reference(neighborhoods ? "NSLStartNeighborhoodLookup" : "NSLStartServicesLookup", call);
    Byte* result = nsl_error_result(args[0]);
    if (!result)
        return 0;
    nsl_lookup* request = *link;
    if (args[neighborhoods ? 3 : 4] != US_TO_SYN68K(request->info))
        return nsl_return_error(result, -4185); /* kNSLBadClientInfoPtr */
    const nsl_client* client = *nsl_client_link(request->client_token);
    for (const nsl_lookup* active = client->requests; active; active = active->next) {
        if (active->pending)
            return nsl_return_error(result, -4180); /* kNSLSearchAlreadyInProgress */
    }

    OSErr status = neighborhoods ? nsl_snapshot_neighborhoods(request, args[2])
                                 : nsl_snapshot_services(request, args[2], args[3]);
    if (status)
        return nsl_return_error(result, status);
    const uint32_t now = C_TickCount();
    nsl_store_long(request->info + 20, now);
    nsl_store_long(request->info + 24, now);
    request->event = neighborhoods ? nsl_neighborhood_event : 6; /* kNSLServicesLookupDataEvent */
    nsl_store_long(request->info + 54, request->event);
    status = nsl_deliver_page(request);
    nsl_return_error(result, status);
    nsl_notify(request);
    return 1;
}

static int carbon_NSLStartServicesLookup(ROMlib_carbon_ppc_frame* call)
{
    return nsl_start_lookup(call, false);
}

static int carbon_NSLStartNeighborhoodLookup(ROMlib_carbon_ppc_frame* call)
{
    return nsl_start_lookup(call, true);
}

static int carbon_NSLContinueLookup(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[1];
    for (nsl_client* client = nsl_clients; client; client = client->next) {
        for (nsl_lookup* request = client->requests; request; request = request->next) {
            if (US_TO_SYN68K(request->info) != address)
                continue;
            Byte* result = nsl_error_result(call->words[0]);
            if (!result)
                return 0;
            if (!request->pending)
                return nsl_return_error(result, -4186); /* kNSLCannotContinueLookup */
            nsl_return_error(result, nsl_deliver_page(request));
            nsl_notify(request);
            return 1;
        }
    }
    return nsl_reference("NSLContinueLookup", call);
}

static int carbon_NSLCancelRequest(ROMlib_carbon_ppc_frame* call)
{
    nsl_lookup** link = nsl_request_link(call->words[1]);
    if (!link)
        return nsl_reference("NSLCancelRequest", call);
    Byte* result = nsl_error_result(call->words[0]);
    if (!result)
        return 0;
    nsl_lookup* request = *link;
    if (request->pending) {
        free(request->pending);
        request->pending = NULL;
        request->pending_length = request->cursor = 0;
        nsl_store_long(request->info + 12, 0);
        nsl_store_long(request->info + 36, 0);
        nsl_store_word(request->info + 44, 3);
        nsl_store_long(request->info + 46, -128); /* userCanceledErr */
        nsl_store_long(request->info + 50, 0);
        nsl_return_error(result, noErr);
        nsl_notify(request);
        return 1;
    }
    return nsl_return_error(result, noErr);
}

static int carbon_NSLParseServiceRegistrationPB(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0];
    const unsigned char* packet = address ? ROMlib_carbon_try_guest_memory(address, 8, 0) : NULL;
    if (!packet || nsl_read_long(packet) != nsl_record_tag)
        return nsl_result(call, nsl_bad_data);
    const uint32 extent = nsl_read_long(packet + 4);
    if (extent <= 8 || extent > UINT16_MAX || !ROMlib_carbon_try_guest_memory(address, extent, 0))
        return nsl_result(call, nsl_bad_data);
    const uint32 neighborhood = nsl_neighborhood_size(address + 8, extent - 8);
    if (!neighborhood)
        return nsl_result(call, nsl_bad_data);
    if (!nsl_record_outputs(call, 1, address + 8, neighborhood) || call->words[0])
        return 1;
    return nsl_record_outputs(call, 3, address + 8 + neighborhood, extent - 8 - neighborhood);
}

static int carbon_NSLGetServiceFromURL(ROMlib_carbon_ppc_frame* call)
{
    size_t length;
    const char* text = nsl_string(call->words[0], &length);
    if (!text)
        return nsl_result(call, nsl_bad_data);
    const char* slash = memchr(text, '/', length);
    const char* separator = NULL;
    if (slash) {
        for (separator = slash; separator > text && *separator != ':'; --separator)
            ;
        if (*separator != ':')
            separator = NULL;
    }
    else
        separator = memchr(text, ':', length);
    return separator ? nsl_record_outputs(call, 1, call->words[0], separator - text) : nsl_result(call, nsl_bad_data);
}

static int nsl_hex_digit(unsigned char character)
{
    if (character >= '0' && character <= '9')
        return character - '0';
    character |= 0x20;
    return character >= 'a' && character <= 'f' ? character - 'a' + 10 : -1;
}

static bool nsl_hex_escape(unsigned char character)
{
    if (character >= '0' && character <= '9')
        return false;
    const unsigned char lower = character | 0x20;
    if (lower >= 'a' && lower <= 'z')
        return false;
    return !character || !strchr("!$'()*+-._", character);
}

static int nsl_hex_text(ROMlib_carbon_ppc_frame* call, bool encode)
{
    enum { bad_escape = -4172, short_buffer = -4187 };

    static const char digits[] = "0123456789abcdef";
    const size_t length = (uint16)call->words[1];
    const uint32_t input_address = call->words[0], output_address = call->words[2];
    const uint32_t size_address = call->words[3], changed_address = call->words[4];
    const unsigned char* input =
        input_address ? ROMlib_carbon_try_guest_memory(input_address, length ? length : 1, 0) : NULL;
    void* size_output = size_address ? ROMlib_carbon_try_guest_memory(size_address, sizeof(uint16), 1) : NULL;
    unsigned char* changed_output = changed_address ? ROMlib_carbon_try_guest_memory(changed_address, 1, 1) : NULL;
    if (!size_output || !changed_output)
        return nsl_result(call, nsl_bad_parameter);

    uint16 capacity_be;
    memcpy(&capacity_be, size_output, sizeof capacity_be);
    const size_t capacity = CW(capacity_be);
    unsigned char* output =
        output_address ? ROMlib_carbon_try_guest_memory(output_address, capacity ? capacity : 1, 1) : NULL;
    int status = noErr;
    size_t written = 0;
    bool changed = false;
    /* Finish reading guest input before publishing bytes so overlapping buffers work. */
    unsigned char* buffer = NULL;
    if (!input || !output)
        status = nsl_bad_parameter;
    else if (length && capacity && !(buffer = malloc(MIN(capacity, length * (encode ? 3 : 1)))))
        status = memFullErr;

    for (size_t i = 0; !status && i < length; ++i) {
        const unsigned char character = input[i];
        if (encode && nsl_hex_escape(character)) {
            if (capacity - written < 3) {
                status = short_buffer;
                break;
            }
            buffer[written++] = '%';
            buffer[written++] = digits[character >> 4];
            buffer[written++] = digits[character & 15];
            changed = true;
            continue;
        }
        if (written == capacity) {
            status = short_buffer;
            break;
        }
        if (!encode && character == '%') {
            const int high = length - i >= 3 ? nsl_hex_digit(input[i + 1]) : -1;
            const int low = length - i >= 3 ? nsl_hex_digit(input[i + 2]) : -1;
            if (high < 0 || low < 0) {
                status = bad_escape;
                break;
            }
            buffer[written++] = (high << 4) | low;
            i += 2;
            changed = true;
        }
        else
            buffer[written++] = character;
    }
    if (!status && written)
        memcpy(output, buffer, written);
    free(buffer);
    nsl_store_word(size_output, status ? 0 : written);
    *changed_output = !status && changed;
    return nsl_result(call, status);
}

static int carbon_NSLHexEncodeText(ROMlib_carbon_ppc_frame* call)
{
    return nsl_hex_text(call, true);
}

static int carbon_NSLHexDecodeText(ROMlib_carbon_ppc_frame* call)
{
    return nsl_hex_text(call, false);
}

static int carbon_NSLGetDefaultDialogOptions(ROMlib_carbon_ppc_frame* call)
{
    enum { header = 6, fields = 4, field_size = 256 };

    unsigned char* options =
        call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], header + fields * field_size, 1) : NULL;
    if (!options)
        return nsl_result(call, nsl_bad_parameter);
    nsl_store_word(options, 0x0101);
    nsl_store_long(options + 2, 0);
    for (unsigned field = 0; field < fields; ++field)
        options[header + field * field_size] = 0;
    return nsl_result(call, noErr);
}

static OSErr nsl_error_strings(Handle resource, uint32 error, char* description, char* solution, bool* found)
{
    /* NSLE has a word count followed by an OSStatus and two Pascal strings per entry. */
    const Size size = resource ? GetHandleSize(resource) : 0;
    if (size < 2)
        return resource ? nsl_bad_data : nsl_bad_parameter;
    const unsigned char* bytes = (const unsigned char*)STARH(resource);
    if (!bytes)
        return nsl_bad_data;
    const unsigned count = ((unsigned)bytes[0] << 8) | bytes[1];
    size_t offset = 2;
    for (unsigned entry = 0; entry < count; ++entry) {
        if ((size_t)size - offset < 6)
            return nsl_bad_data;
        const uint32 code = nsl_read_long(bytes + offset);
        offset += 4;
        const unsigned first = bytes[offset++];
        if ((size_t)size - offset <= first)
            return nsl_bad_data;
        const unsigned char* first_string = bytes + offset;
        offset += first;
        const unsigned second = bytes[offset++];
        if ((size_t)size - offset < second)
            return nsl_bad_data;
        if (code == error) {
            if (found)
                *found = true;
            memcpy(description, first_string, first);
            description[first] = 0;
            memcpy(solution, bytes + offset, second);
            solution[second] = 0;
            return noErr;
        }
        offset += second;
    }
    return noErr;
}

static int nsl_write_error_strings(ROMlib_carbon_ppc_frame* call, uint32_t description_address,
                                   uint32_t solution_address, const char* description, const char* solution,
                                   OSErr status)
{
    const size_t description_size = strlen(description) + 1, solution_size = strlen(solution) + 1;
    void* description_output = description_address ?
        ROMlib_carbon_try_guest_memory(description_address, description_size, true) : NULL;
    void* solution_output = solution_address ?
        ROMlib_carbon_try_guest_memory(solution_address, solution_size, true) : NULL;
    if (!description_output || !solution_output)
        return nsl_result(call, nsl_bad_parameter);
    memcpy(description_output, description, description_size);
    memcpy(solution_output, solution, solution_size);
    return nsl_result(call, status);
}

static int carbon_NSLErrorToString(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    /* The by-value NSLError occupies its two consecutive PowerPC argument words. */
    if (!args[1] && args[2] && args[3]) {
        const BOOLEAN load = ResLoad;
        const INTEGER previous_error = ResErr;
        char description[256] = {0}, solution[256] = {0};
        bool found = false;
        C_SetResLoad(TRUE);
        const int count = C_CountResources(TICK("NSLE"));
        for (int index = 1; index <= count && !found; ++index) {
            Handle resource = C_GetIndResource(TICK("NSLE"), index);
            if (resource)
                nsl_error_strings(resource, args[0], description, solution, &found);
        }
        C_SetResLoad(load);
        ResErr = previous_error;
        if (found)
            return nsl_write_error_strings(call, args[2], args[3], description, solution, noErr);
    }

    return nsl_reference("NSLErrorToString", call);
}

static int carbon_GetNSLErrorStringsFromHandle(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[2] || !call->words[3])
        return nsl_result(call, nsl_bad_parameter);
    const uint32_t address = call->words[1];
    Handle resource = address ? ROMlib_carbon_try_guest_memory(address, sizeof(*resource), false) : NULL;
    char description[256] = {0}, solution[256] = {0};
    const OSErr status = nsl_error_strings(resource, call->words[0], description, solution, NULL);
    return nsl_write_error_strings(call, call->words[2], call->words[3], description, solution, status);
}

typedef struct {
    INTEGER original, opened;
    BOOLEAN res_load;
    bool borrowed;
} nsl_error_resource_map;

static OSErr nsl_open_error_resource_map(FSSpec spec, nsl_error_resource_map* map)
{
    map->original = C_CurResFile();
    map->res_load = ResLoad;
    BOOLEAN in_chain;
    map->borrowed = ROMlib_resource_file_already_open(&spec, &in_chain, &map->opened) && in_chain;
    map->opened = map->borrowed ? CW(map->opened) : C_FSpOpenResFile(&spec, fsRdPerm);
    if (map->opened == -1)
        return C_ResError();
    C_UseResFile(map->opened);
    const OSErr status = C_ResError();
    C_SetResLoad(TRUE);
    return status;
}

static void nsl_close_error_resource_map(const nsl_error_resource_map* map)
{
    if (map->opened != -1 && !map->borrowed)
        C_CloseResFile(map->opened);
    C_UseResFile(map->original);
    C_SetResLoad(map->res_load);
}

static int carbon_GetNSLErrorStringsResHandle(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t output = call->words[2];
    const FSSpec* spec = call->words[0] ?
        ROMlib_carbon_try_guest_memory(call->words[0], sizeof(FSSpec), false) : NULL;
    if (!spec || !output || !ROMlib_carbon_try_guest_memory(output, sizeof(uint32_t), true))
        return nsl_result(call, nsl_bad_parameter);

    nsl_error_resource_map map;
    OSErr status = nsl_open_error_resource_map(*spec, &map);
    Handle copy = NULL;
    if (!status) {
        copy = C_Get1Resource(TICK("NSLE"), (INTEGER)call->words[1]);
        if (copy)
            status = HandToHand(&copy);
    }
    nsl_close_error_resource_map(&map);
    if (!cfp_write(output, !status && copy ? US_TO_SYN68K(copy) : 0)) {
        if (!status && copy)
            DisposHandle(copy);
        return 0;
    }
    return nsl_result(call, status);
}

static int carbon_NSLGetErrorStringsFromResource(ROMlib_carbon_ppc_frame* call)
{
    const FSSpec* input = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof(FSSpec), 0) : NULL;
    if (!input || !call->words[3] || !call->words[4])
        return nsl_result(call, nsl_bad_parameter);

    nsl_error_resource_map map;
    OSErr status = nsl_open_error_resource_map(*input, &map);
    if (map.opened == -1)
        return nsl_result(call, status);
    char description[256] = "", solution[256] = "";
    if (!status) {
        Handle resource = C_Get1Resource(TICK("NSLE"), (INTEGER)call->words[2]);
        status = nsl_error_strings(resource, call->words[0], description, solution, NULL);
    }
    nsl_close_error_resource_map(&map);
    return nsl_write_error_strings(call, call->words[3], call->words[4], description, solution, status);
}

static int nsl_next_result(ROMlib_carbon_ppc_frame* call, bool neighborhood)
{
    const uint32 info_address = call->words[0], output = call->words[1], output_length = call->words[2];
    uint32 previous, item = 0, length = 0;
    if (!output || !output_length || !cfp_get(output, &previous))
        return nsl_result(call, 0);
    const unsigned char* info =
        info_address ? ROMlib_carbon_try_guest_memory(info_address, neighborhood ? 58 : 16, 0) : NULL;
    if (info && (!neighborhood || nsl_read_long(info + 54) == nsl_neighborhood_event)) {
        const uint32 address = nsl_read_long(info + 8), size = nsl_read_long(info + 12);
        const unsigned char* buffer = address && size <= INT32_MAX && size <= UINT32_MAX - address
                                          ? ROMlib_carbon_try_guest_memory(address, size, 0)
                                          : NULL;
        if (buffer && size && (!previous || (previous >= address && previous - address < size))) {
            uint32 offset = previous ? previous - address : 0;
            if (neighborhood) {
                if (previous) {
                    const uint32 prior_size = nsl_neighborhood_size(previous, size - offset);
                    offset = prior_size ? offset + prior_size : size;
                }
                if (offset < size)
                    length = nsl_neighborhood_size(address + offset, size - offset);
                if (length)
                    item = address + offset;
            }
            else {
                if (previous) {
                    const unsigned char* comma = memchr(buffer + offset, ',', size - offset);
                    offset = comma ? comma - buffer + 1 : size;
                }
                if (offset < size) {
                    const unsigned char* comma = memchr(buffer + offset, ',', size - offset);
                    length = comma ? comma - (buffer + offset) : size - offset;
                    item = address + offset;
                }
            }
        }
    }
    if (!cfp_write(output, item) || !cfp_write(output_length, length))
        return nsl_result(call, 0);
    return nsl_result(call, item != 0);
}

static int carbon_NSLGetNextUrl(ROMlib_carbon_ppc_frame* call)
{
    return nsl_next_result(call, false);
}

static int carbon_NSLGetNextNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    return nsl_next_result(call, true);
}

static int nsl_classic_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                 ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("NSLPPCLib", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x18bd4 && ref->toc && !ref->toc_offset &&
        ref->toc_size == 0x3a00)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int carbon_classic_nsl_SetTimeouts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("SetTimeouts", 0x5384, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 request = call->words[0];
    uint32 deadline = 0, interval = 0;
    if (request &&
        (request > UINT32_MAX - 0x24 || !cfp_get(request + 0x1c, &deadline) || !cfp_get(request + 0x20, &interval)))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    uint32 tick;
    if (!cfp_import(&ref, 0x17c6c, "InterfaceLib", "TickCount", NULL, 0, &tick))
        return 0;
    if ((deadline && !cfp_write(request + 0x1c, deadline + tick)) || (interval && !cfp_write(request + 0x18, tick)))
        return 0;
    call->words[0] = tick;
    return 1;
}

static int carbon_classic_nsl_GetNSLPluginInfoResHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("GetNSLPluginInfoResHandle", 0x557c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 spec = call->words[0], output = call->words[2];
    if (!spec || !ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 0) || !output ||
        !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32 previous, file;
    const uint32 open[] = {spec, fsRdPerm};
    if (!cfp_import(&ref, 0x17a8c, "InterfaceLib", "CurResFile", NULL, 0, &previous) ||
        !cfp_import(&ref, 0x17abc, "InterfaceLib", "FSpOpenResFile", open, NELEM(open), &file))
        return 0;
    uint32 status = 0, resource = 0;
    bool handled = cfp_import(&ref, 0x17aa4, "InterfaceLib", "UseResFile", &file, 1, NULL) &&
                   cfp_import(&ref, 0x17ad4, "InterfaceLib", "ResError", NULL, 0, &status);
    if (handled && !(int16)status) {
        const uint32 lookup[] = {TICK("NSLI"), (uint32)(int32)(int16)call->words[1]};
        handled = cfp_import(&ref, 0x17aec, "InterfaceLib", "GetResource", lookup, NELEM(lookup), &resource);
        if (handled && !resource) {
            handled = cfp_import(&ref, 0x17ad4, "InterfaceLib", "ResError", NULL, 0, &status) && cfp_write(output, 0);
        }
    }
    Handle copy = NULL;
    if (handled && resource) {
        uint32 size;
        handled = cfp_import(&ref, 0x17984, "InterfaceLib", "GetHandleSize", &resource, 1, &size);
        if (handled && (int32)size >= 0) {
            OSErr error;
            copy = C_TempNewHandle(size, &error);
            handled = cfp_write(output, US_TO_SYN68K_CHECK0(copy));
            if (handled && copy) {
                uint32 source, destination;
                handled = cfp_get(resource, &source) && cfp_get(US_TO_SYN68K(copy), &destination) &&
                          cfp_move(destination, source, size);
            }
            else if (handled) {
                Byte failure = (Byte)memFullErr;
                const uint32 report[] = {US_TO_SYN68K(ref.toc) + 0x1273, US_TO_SYN68K(&failure), 0};
                handled = cfp_private(&ref, 0x171c0, report, NELEM(report), NULL);
            }
        }
        else
            handled = false;
    }
    const bool released = !resource || cfp_import(&ref, 0x17b04, "InterfaceLib", "ReleaseResource", &resource, 1, NULL);
    const bool closed = cfp_import(&ref, 0x17b1c, "InterfaceLib", "CloseResFile", &file, 1, NULL);
    const bool restored = cfp_import(&ref, 0x17aa4, "InterfaceLib", "UseResFile", &previous, 1, NULL);
    if (!handled || !released || !closed || !restored) {
        if (copy) {
            DisposHandle(copy);
            cfp_write(output, 0);
        }
        return 0;
    }
    return nsl_result(call, (int32)(int16)status);
}

/* NSLI uses short Pascal strings and two lists with big-endian counts. */
static bool nsl_plugin_short_string(const Byte* bytes, uint32 size, uint32* position)
{
    if (*position >= size)
        return false;
    const unsigned length = bytes[*position];
    if (length > INT8_MAX || length >= size - *position)
        return false;
    *position += length + 1;
    return true;
}

static bool nsl_plugin_string_list(const Byte* bytes, uint32 size, uint32* position, uint32* start)
{
    if (size - *position < 2)
        return false;
    const unsigned count = (unsigned)bytes[*position] << 8 | bytes[*position + 1];
    *position += 2;
    *start = *position;
    for (unsigned i = 0; i < count; ++i)
        if (!nsl_plugin_short_string(bytes, size, position))
            return false;
    return true;
}

static int carbon_classic_nsl_GetNSLPluginInfoFromHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("GetNSLPluginInfoFromHandle", 0x4d08, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], output = call->words[1];
    if (!handle)
        return nsl_result(call, noErr);
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32 size, address;
    if (!cfp_import(&ref, 0x17984, "InterfaceLib", "GetHandleSize", &handle, 1, &size))
        return 0;
    if (size < 4 || size > UINT16_MAX - 24 || !cfp_get(handle, &address) || !address)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const Byte* bytes = ROMlib_carbon_try_guest_memory(address, size, 0);
    uint32 position = 4, first, second;
    if (!bytes || !nsl_plugin_short_string(bytes, size, &position))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const unsigned saved = position - 4;
    if (!nsl_plugin_short_string(bytes, size, &position))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const unsigned name = position;
    if (!nsl_plugin_short_string(bytes, size, &position))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const unsigned name_size = position - name;
    if (!nsl_plugin_string_list(bytes, size, &position, &first))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const unsigned first_size = position - first;
    if (!nsl_plugin_string_list(bytes, size, &position, &second))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const unsigned second_size = position - second;

    if (!cfp_import(&ref, 0x178f4, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;
    const uint32 allocate[] = {size + 24, 1};
    uint32 record = 0;
    bool handled = cfp_private(&ref, 0x58d0, allocate, NELEM(allocate), &record);
    if (handled && record) {
        Byte* destination = ROMlib_carbon_try_guest_memory(record, size + 24, 1);
        handled = destination != NULL;
        if (destination) {
            const unsigned first_offset = 24 + name_size;
            const unsigned second_offset = first_offset + (first_size ? first_size : 1);
            const unsigned saved_offset = second_offset + (second_size ? second_size : 1);
            destination[12] = bytes[0];
            destination[13] = bytes[2];
            nsl_store_word(destination + 14, size + 24);
            nsl_store_word(destination + 16, 24);
            nsl_store_word(destination + 18, first_offset);
            nsl_store_word(destination + 20, second_offset);
            nsl_store_word(destination + 22, saved_offset);
            memcpy(destination + 24, bytes + name + 1, name_size - 1);
            destination[24 + name_size - 1] = 0;
            if (first_size)
                memcpy(destination + first_offset, bytes + first, first_size);
            else
                destination[first_offset] = 0;
            if (second_size)
                memcpy(destination + second_offset, bytes + second, second_size);
            else
                destination[second_offset] = 0;
            memcpy(destination + saved_offset, bytes + 4, saved);
        }
    }
    const bool unlocked = cfp_import(&ref, 0x1790c, "InterfaceLib", "HUnlock", &handle, 1, NULL);
    if (handled && unlocked && cfp_write(output, record))
        return nsl_result(call, record ? noErr : memFullErr);
    if (record) {
        const uint32 discard[] = {record, 1};
        cfp_private(&ref, 0x5980, discard, NELEM(discard), NULL);
    }
    return 0;
}

static int nsl_classic_object_method(uint32 list, uint32 method, const uint32* args, unsigned argc, uint32* result)
{
    uint32 table, callback;
    return list && cfp_get(list, &table) && table && cfp_get(table + method, &callback) &&
           cfp_callback(callback, args, argc, result);
}

static int nsl_scheduler_find_thread(uint32 list, uint32 thread, bool reverse, uint32* index)
{
    uint32 count;
    if (!nsl_classic_object_method(list, 0x24, &list, 1, &count))
        return 0;
    *index = 0;
    if ((int32)count <= 0)
        return 1;
    for (uint32 i = 1; i <= count; ++i) {
        const uint32 position = reverse ? count - i + 1 : i;
        const uint32 args[] = {list, position};
        uint32 item;
        if (!nsl_classic_object_method(list, 0x14, args, NELEM(args), &item))
            return 0;
        if (item == thread) {
            *index = position;
            break;
        }
    }
    return 1;
}

static int carbon_classic_nsl_NSLInstallScheduler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLInstallScheduler", 0x2a30, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc);
    Byte installed;
    uint32 list, status, scheduler;
    if (!toolbox_utils_read_byte(toc + 0x39c, &installed))
        return 0;
    if (installed)
        return nsl_result(call, -0x104b);
    if (!cfp_get(toc + 0x3ac, &list))
        return 0;
    if (!list) {
        if (!cfp_private(&ref, 0x4cc, NULL, 0, &status))
            return 0;
        if ((int16)status)
            return nsl_result(call, -0x1050);
        if (!cfp_get(toc + 0x3ac, &list))
            return 0;
    }
    uint32 thread = 0;
    const uint32 output = US_TO_SYN68K(&thread);
    if (!cfp_import(&ref, 0x17bac, "ThreadsLib", "GetCurrentThread", &output, 1, &status))
        return 0;
    if (!(int16)status) {
        uint32 index;
        const uint32 current = CL(thread);
        if (!nsl_scheduler_find_thread(list, current, false, &index) || !cfp_write(toc + 0x3a0, index ? 0 : current))
            return 0;
        if (!index) {
            const uint32 append[] = {list, output};
            if (!nsl_classic_object_method(list, 0xc, append, NELEM(append), NULL))
                return 0;
        }
        if (!cfp_write(toc + 0x3a8, current))
            return 0;
    }

    const uint32 saved = toc + 0x3a4;
    if (!cfp_import(&ref, 0x17e7c, "ThreadsLib", "GetThreadScheduler", &saved, 1, &status))
        return 0;
    if (!(int16)status) {
        Byte* flag = ROMlib_carbon_try_guest_memory(toc + 0x39c, 1, 1);
        if (!flag || !cfp_get(toc + 0x11c, &scheduler))
            return 0;
        *flag = 1;
        if (!cfp_import(&ref, 0x17e64, "ThreadsLib", "SetThreadScheduler", &scheduler, 1, &status))
            return 0;
    }
    return nsl_result(call, (int32)(int16)status);
}

static int carbon_classic_nsl_NSLRemoveScheduler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLRemoveScheduler", 0x2ba0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc);
    Byte* installed = ROMlib_carbon_try_guest_memory(toc + 0x39c, 1, 1);
    if (!installed)
        return 0;
    if (!*installed)
        return nsl_result(call, -0x104b);
    uint32 scheduler, status;
    if (!cfp_get(toc + 0x3a4, &scheduler) ||
        !cfp_import(&ref, 0x17e64, "ThreadsLib", "SetThreadScheduler", &scheduler, 1, &status))
        return 0;
    *installed = 0;

    uint16 users;
    uint32 process, list;
    if (!toolbox_utils_read_half(toc + 0x396, &users) || !cfp_get(toc + 0x398, &process) ||
        !cfp_get(toc + 0x3ac, &list))
        return 0;
    if ((int16)users <= 0 || !process) {
        if (!list)
            return nsl_result(call, -0x104b);
        const uint32 dispose[] = {list, 1};
        if (!nsl_classic_object_method(list, 8, dispose, NELEM(dispose), NULL) || !cfp_write(toc + 0x3ac, 0))
            return 0;
    }
    else {
        uint32 thread, index;
        if (!cfp_get(toc + 0x3a0, &thread))
            return 0;
        if (list && thread) {
            if (!nsl_scheduler_find_thread(list, thread, true, &index))
                return 0;
            const uint32 remove[] = {list, index};
            if (index && !nsl_classic_object_method(list, 0x18, remove, NELEM(remove), NULL))
                return 0;
        }
    }
    return nsl_result(call, (int32)(int16)status);
}

static int carbon_classic_nsl_SetZoneForPlugins(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("_NSLSetZoneForPlugins", 0xedf4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 manager, list;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x3ec, &manager))
        return 0;
    if (!manager)
        return 1;
    if (!cfp_get(manager + 4, &list))
        return 0;
    if (!list)
        return 1;

    uint32 iterator[4] = {0}, plugin = 0;
    const uint32 cursor = US_TO_SYN68K(iterator);
    const uint32 init[] = {cursor, list, 0};
    const uint32 next[] = {cursor, US_TO_SYN68K(&plugin)};
    const uint32 finish[] = {cursor, UINT32_MAX};
    if (!cfp_private(&ref, 0x7fac, init, NELEM(init), NULL))
        return 0;
    uint32 found;
    bool ok;
    while ((ok = cfp_private(&ref, 0x8230, next, NELEM(next), &found)) && (Byte)found) {
        const uint32 object = CL(plugin);
        if (object > UINT32_MAX - 0xdc || !cfp_write(object + 0xdc, call->words[0])) {
            ok = false;
            break;
        }
    }
    const bool finished = cfp_private(&ref, 0x8048, finish, NELEM(finish), NULL);
    return ok && finished;
}

static int carbon_classic_nsl_GetNSLErrorStringsFromResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("GetNSLErrorStringsFromResource", 0x52a8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 resource = 0;
    ROMlib_carbon_ppc_frame open = {.words = {call->words[1], call->words[2], US_TO_SYN68K(&resource)}};
    if (!carbon_GetNSLErrorStringsResHandle(&open))
        return 0;
    OSErr status = (int16)open.words[0];
    if (status)
        return nsl_result(call, status);
    const uint32 address = CL(resource);
    Handle handle = address ? ROMlib_carbon_try_guest_memory(address, sizeof *handle, 0) : NULL;
    char description[256] = {0}, solution[256] = {0};
    status = nsl_error_strings(handle, call->words[0], description, solution, NULL);
    if (handle)
        DisposHandle(handle);
    return nsl_write_error_strings(call, call->words[3], call->words[4], description, solution, status);
}

static int carbon_classic_nsl_ProcessManagerInitialization(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("_NSLProcessManagerInitialization", 0xeaa4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 gestalt[] = {TICK("nsl "), 1};
    uint32 state;
    const uint32 allocate[] = {0x28, 1};
    if (!cfp_import(&ref, 0x17ec4, "InterfaceLib", "NewGestaltValue", gestalt, NELEM(gestalt), NULL) ||
        !cfp_private(&ref, 0x58d0, allocate, NELEM(allocate), &state))
        return 0;
    if (state && !cfp_private(&ref, 0x5c1c, &state, 1, NULL))
        return 0;
    return cfp_write(US_TO_SYN68K(ref.toc) + 0x3e0, state);
}

static int nsl_classic_destroy_object(uint32 object)
{
    const uint32 args[] = {object, 1};
    return !object || nsl_classic_object_method(object, 8, args, NELEM(args), NULL);
}

static int nsl_classic_destroy_slot(uint32 slot, bool clear_first)
{
    uint32 object;
    if (!cfp_get(slot, &object))
        return 0;
    if (!object)
        return 1;
    if (clear_first && !cfp_write(slot, 0))
        return 0;
    const bool destroyed = nsl_classic_destroy_object(object);
    const bool cleared = clear_first || cfp_write(slot, 0);
    return destroyed && cleared;
}

static int carbon_classic_nsl_ProcessManagerQuitTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("_NSLProcessManagerQuitTime", 0xeb34, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc), gestalt = TICK("nsl ");
    Byte* flags = ROMlib_carbon_try_guest_memory(toc + 0x3dc, 2, 1);
    if (!flags || !cfp_import(&ref, 0x17e4c, "InterfaceLib", "DeleteGestaltValue", &gestalt, 1, NULL))
        return 0;
    bool ok = true;
    if (flags[1]) {
        flags[1] = 0;
        flags[0] = 1;
        const bool collection = nsl_classic_destroy_slot(toc + 0x2704, true);
        const bool plugins = nsl_classic_destroy_slot(toc + 0x3ec, false);
        ok = collection && plugins;
    }

    uint32 state;
    if (!cfp_get(toc + 0x3e0, &state))
        return 0;
    if (state) {
        uint32 items;
        if (!cfp_get(state + 8, &items))
            return 0;
        const uint32 dispose_items[] = {state, items, 1};
        const bool removed = nsl_classic_object_method(state, 0x24, dispose_items, NELEM(dispose_items), NULL);
        const bool destroyed = nsl_classic_destroy_slot(toc + 0x3e0, false);
        ok = ok && removed && destroyed;
    }
    const bool requests = nsl_classic_destroy_slot(toc + 0x3d8, false);
    static const uint32 singleton_getters[] = {0x8c6c, 0x8ef8};
    for (unsigned i = 0; i < NELEM(singleton_getters); ++i) {
        uint32 object;
        if (!cfp_private(&ref, singleton_getters[i], NULL, 0, &object))
            return 0;
        if (object &&
            (!cfp_private(&ref, singleton_getters[i], NULL, 0, &object) || !nsl_classic_destroy_object(object)))
            ok = false;
    }
    return ok && requests;
}

static int nsl_classic_service_idle_queue(const ROMlib_carbon_reference* ref, uint32 slot, bool dispose)
{
    uint32 list, size;
    if (!cfp_get(slot, &list))
        return 0;
    if (!list)
        return 1;
    if (!cfp_get(list + 8, &size))
        return 0;
    if (!size)
        return 1;

    uint32 iterator[4] = {0}, item = 0, found;
    const uint32 cursor = US_TO_SYN68K(iterator);
    const uint32 init[] = {cursor, list, 0};
    const uint32 next[] = {cursor, US_TO_SYN68K(&item)};
    const uint32 finish[] = {cursor, UINT32_MAX};
    if (!cfp_private(ref, 0x7fac, init, NELEM(init), NULL))
        return 0;

    bool ok;
    while ((ok = cfp_private(ref, 0x8230, next, NELEM(next), &found)) && (Byte)found) {
        const uint32 object = CL(item);
        if (object) {
            uint32 self;
            ok = cfp_get(object + 0x14, &self);
            if (ok && self == object)
                ok = dispose ? nsl_classic_destroy_object(object) : cfp_private(ref, 0xb980, &object, 1, NULL);
            if (!ok)
                break;
        }
        if (!(ok = cfp_get(slot, &list)))
            break;
        const uint32 remove[] = {list, 1, 1};
        if (!(ok = nsl_classic_object_method(list, 0x24, remove, NELEM(remove), NULL)))
            break;
    }
    const bool finished = cfp_private(ref, 0x8048, finish, NELEM(finish), NULL);
    return ok && finished;
}

static int carbon_classic_nsl_SafeIdleTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("_NSLSafeIdleTime", 0xed7c, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 state;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x2704, &state))
        return 0;
    return !state || (nsl_classic_service_idle_queue(&ref, state + 0xc, false) &&
                      nsl_classic_service_idle_queue(&ref, state + 0x10, true));
}

/* Record readers also accept the public NSL records created without a provider. */
static int nsl_classic_record_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_probe_reference("NSLPPCLib", name, ref))
        return 1;
    if (ref->code_offset == offset && ref->code_size == 0x18bd4 && ref->toc && !ref->toc_offset &&
        ref->toc_size == 0x3a00)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static uint16_t nsl_read_encoded_word(const Byte* source)
{
    return (uint16_t)source[0] << 8 | source[1];
}

static bool nsl_classic_neighborhood(uint32 address, const Byte** record, uint32* size)
{
    *size = nsl_neighborhood_size(address, UINT16_MAX);
    *record = *size ? ROMlib_carbon_try_guest_memory(address, *size, 0) : NULL;
    return *record != NULL;
}

static const Byte* nsl_classic_protocol(const Byte* record, uint32 extent, uint16_t index, uint16_t* length)
{
    *length = 0;
    const uint32 prefix = 1 + record[0];
    if (!index || index > (uint16_t)nsl_read_long(record + prefix))
        return NULL;
    uint32 position = prefix + nsl_list_header;
    for (unsigned current = 1; current <= index && position < extent; ++current) {
        if (extent - position < 5)
            return NULL;
        const Byte* entry = record + position;
        const uint16_t bytes = nsl_read_encoded_word(entry);
        if (bytes < 5 || bytes > extent - position || entry[2] > bytes - 5)
            return NULL;
        if (current == index) {
            *length = bytes;
            return entry + 2;
        }
        position += bytes;
    }
    return NULL;
}

static int carbon_classic_nsl_GetNumProtocolsFromNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_record_reference("GetNumProtocolsFromNeighborhood", 0x4058, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* record;
    uint32 extent;
    return nsl_result(
        call, nsl_classic_neighborhood(call->words[0], &record, &extent) ? nsl_read_long(record + 1 + record[0]) : 0);
}

static int carbon_classic_nsl_GetPointerToNthProtocolInNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_record_reference("GetPointerToNthProtocolInNeighborhood", 0x40b4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* record;
    uint32 extent;
    uint16_t length;
    const Byte* protocol = nsl_classic_neighborhood(call->words[1], &record, &extent)
                               ? nsl_classic_protocol(record, extent, (uint16_t)call->words[0], &length)
                               : NULL;
    return nsl_result(call, US_TO_SYN68K_CHECK0(protocol));
}

static int carbon_classic_nsl_GetPointerToProtocolContextFromNeighborhood(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_record_reference("GetPointerToProtocolContextFromNeighborhood", 0x4180, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[2];
    if (!output || !toolbox_utils_write_half(output, 0))
        return nsl_result(call, 0);
    const Byte* record;
    uint32 extent;
    Byte name_length;
    if (!nsl_classic_neighborhood(call->words[0], &record, &extent) || !call->words[1] ||
        !toolbox_utils_read_byte(call->words[1], &name_length))
        return nsl_result(call, 0);
    const Byte* name = ROMlib_carbon_try_guest_memory(call->words[1], name_length + 1, 0);
    if (!name)
        return nsl_result(call, 0);
    const uint16_t count = nsl_read_long(record + 1 + record[0]);
    for (unsigned index = 1; index <= count; ++index) {
        uint16_t bytes;
        const Byte* protocol = nsl_classic_protocol(record, extent, index, &bytes);
        if (!protocol)
            return nsl_result(call, 0);
        if (protocol[0] == name_length && !memcmp(protocol + 1, name + 1, name_length)) {
            const Byte* length = protocol + 1 + name_length;
            const uint16_t context = nsl_read_encoded_word(length);
            if (context > bytes - name_length - 5)
                return nsl_result(call, 0);
            return toolbox_utils_write_half(output, context) && nsl_result(call, US_TO_SYN68K(length + 2));
        }
    }
    return nsl_result(call, 0);
}

static const char nsl_neighborhood_scheme[] = "x-nsl_neighborhood";

static int carbon_classic_nsl_IsNSLNeighborhoodURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_record_reference("IsNSLNeighborhoodURL", 0x4774, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    size_t length;
    const char* url = nsl_string(call->words[0], &length);
    return nsl_result(call, url && strstr(url, nsl_neighborhood_scheme) != NULL);
}

static int carbon_classic_nsl_NSLFreeNSLNeighborhoodURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLFreeNSLNeighborhoodURL", 0x4708, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 release[] = {call->words[0], 1};
    return (!release[0] || cfp_private(&ref, 0x5980, release, NELEM(release), NULL)) && nsl_result(call, 0);
}

static int nsl_allocate_encoded_record(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call,
                                       const void* bytes, uint32 length)
{
    uint32 result;
    const uint32 allocate[] = {length, 1};
    if (!cfp_private(ref, 0x58d0, allocate, NELEM(allocate), &result))
        return 0;
    if (!result)
        return nsl_result(call, 0);
    void* destination = ROMlib_carbon_guest_memory(result, length, 1);
    if (!destination) {
        const uint32 release[] = {result, 1};
        cfp_private(ref, 0x5980, release, NELEM(release), NULL);
        return nsl_result(call, 0);
    }
    memcpy(destination, bytes, length);
    return nsl_result(call, result);
}

static bool nsl_convert_neighborhood_field(const ROMlib_carbon_reference* ref, uint32 worker, const void* input,
                                           uint16_t bytes, void* output, uint16_t* capacity)
{
    uint16_t raw_capacity = CW(*capacity), consumed = 0;
    const uint32 args[] = {US_TO_SYN68K(input), bytes, US_TO_SYN68K(output), US_TO_SYN68K(&raw_capacity),
                           US_TO_SYN68K(&consumed)};
    uint32 status;
    if (!cfp_private(ref, worker, args, NELEM(args), &status) || status || CW(raw_capacity) > *capacity)
        return false;
    *capacity = CW(raw_capacity);
    return true;
}

static int carbon_classic_nsl_NSLMakeNewNeighborhoodURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLMakeNewNeighborhoodURL", 0x44f8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* record;
    uint32 extent;
    if (!nsl_classic_neighborhood(call->words[0], &record, &extent))
        return nsl_result(call, 0);
    const char prefix[] = "x-nsl_neighborhood://";
    Byte* url = (Byte*)NewPtr(sizeof prefix + 255 + 3 * extent);
    if (!url)
        return nsl_result(call, 0);
    memcpy(url, prefix, sizeof prefix - 1);
    uint32 used = sizeof prefix - 1;
    uint16_t converted = 255;
    bool encoded = nsl_convert_neighborhood_field(&ref, 0x10808, record + 1, record[0], url + used, &converted);
    used += converted;
    const uint16_t count = nsl_read_long(record + 1 + record[0]);
    for (unsigned index = 1; encoded && index <= count; ++index) {
        uint16_t size;
        const Byte* protocol = nsl_classic_protocol(record, extent, index, &size);
        if (!protocol) {
            encoded = false;
            break;
        }
        const Byte name_length = protocol[0];
        const Byte* length = protocol + 1 + name_length;
        const uint16_t context = nsl_read_encoded_word(length);
        if (context > size - name_length - 5 || context > UINT16_MAX / 3) {
            encoded = false;
            break;
        }
        url[used++] = ';';
        memcpy(url + used, protocol + 1, name_length);
        used += name_length;
        if (context) {
            url[used++] = ',';
            converted = context * 3;
            encoded = nsl_convert_neighborhood_field(&ref, 0x10808, length + 2, context, url + used, &converted);
            used += converted;
        }
    }
    int completed;
    if (encoded) {
        url[used++] = 0;
        completed = nsl_allocate_encoded_record(&ref, call, url, used);
    }
    else
        completed = nsl_result(call, 0);
    DisposPtr((Ptr)url);
    return completed;
}

static int carbon_classic_nsl_NSLMakeNewNeighborhoodFromURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLMakeNewNeighborhoodFromURL", 0x47f0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    size_t length;
    const char* url = nsl_string(call->words[0], &length);
    const char* scheme = url ? strstr(url, "x-nsl_neighborhood://") : NULL;
    if (!scheme || length > UINT16_MAX / 3)
        return nsl_result(call, 0);
    const char* name = scheme + sizeof("x-nsl_neighborhood://") - 1;
    const char* entries = strchr(name, ';');
    if (!entries || entries - name > (int)UINT16_MAX)
        return nsl_result(call, 0);
    Byte* record = (Byte*)NewPtr(12 + 3 * length);
    if (!record)
        return nsl_result(call, 0);

    uint16_t name_length = 255;
    bool decoded = nsl_convert_neighborhood_field(&ref, 0x10964, name, entries - name, record + 1, &name_length);
    record[0] = name_length;
    const uint32 prefix = 1 + name_length;
    uint32 used = prefix + nsl_list_header, count = 0;
    for (const char* entry = entries + 1; decoded && *entry;) {
        const char* end = strchr(entry, ';');
        if (!end)
            end = url + length;
        const char* comma = memchr(entry, ',', end - entry);
        const char* name_end = comma ? comma : end;
        const size_t token = name_end - entry;
        if (!token || token > 255 || used > UINT16_MAX - token - 5) {
            decoded = false;
            break;
        }
        Byte* protocol = record + used;
        protocol[2] = token;
        memcpy(protocol + 3, entry, token);
        uint16_t context = 0;
        if (comma && comma + 1 < end) {
            context = end - comma - 1;
            decoded = nsl_convert_neighborhood_field(&ref, 0x10964, comma + 1, context, protocol + token + 5, &context);
        }
        if (context > UINT16_MAX - used - token - 5) {
            decoded = false;
            break;
        }
        const uint16_t bytes = token + 5 + context;
        nsl_store_word(protocol, bytes);
        nsl_store_word(protocol + token + 3, context);
        used += bytes;
        ++count;
        entry = *end ? end + 1 : end;
    }
    int completed;
    if (decoded) {
        nsl_store_long(record + prefix, count);
        nsl_store_long(record + prefix + 4, used - prefix - nsl_list_header);
        completed = nsl_allocate_encoded_record(&ref, call, record, used);
    }
    else
        completed = nsl_result(call, 0);
    DisposPtr((Ptr)record);
    return completed;
}

static int carbon_classic_nsl_NSLMakeRequestPB(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLMakeRequestPB", 0x3004, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], output = call->words[2];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return 0;
    uint32 extent = 0, used = 0;
    const Byte* list = handle ? cfp_handle_data(handle, &extent, 0) : NULL;
    if (handle && !nsl_list_payload(list, extent, &used))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const uint32 size = 8 + nsl_list_header + used, allocate[] = {size, 1};
    uint32 address;
    if (!cfp_private(&ref, 0x58d0, allocate, NELEM(allocate), &address) || !cfp_write(output, address))
        return 0;
    if (!address)
        return nsl_result(call, memFullErr);
    Byte* packet = ROMlib_carbon_try_guest_memory(address, size, 1);
    if (!packet)
        return 0;
    nsl_store_long(packet, nsl_record_tag);
    nsl_store_long(packet + 4, nsl_list_header + used + 1);
    if (handle) {
        list = cfp_handle_data(handle, &extent, 0);
        if (!list || extent < nsl_list_header + used)
            return 0;
        memcpy(packet + 8, list, nsl_list_header + used);
    }
    else
        memset(packet + 8, 0, nsl_list_header);
    return nsl_result(call, noErr);
}

static int nsl_make_classic_registration(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                         uint32 url_address, uint32 neighborhood_address, uint32 output)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    size_t url_size;
    const char* url = nsl_string(url_address, &url_size);
    if (!url || !url_size)
        return nsl_result(call, nsl_bad_parameter);
    if (url_size > UINT16_MAX || !output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return 0;
    uint32 separator = 0;
    const uint32 check[] = {url_address, url_size, US_TO_SYN68K(&separator)};
    uint32 valid;
    if (!cfp_private(&ref, 0x10aa4, check, NELEM(check), &valid))
        return 0;
    if (!(uint8)valid)
        return nsl_result(call, -4172);
    static const Byte empty_neighborhood[1 + nsl_list_header];
    const Byte* neighborhood = empty_neighborhood;
    uint32 neighborhood_size = sizeof empty_neighborhood;
    if (neighborhood_address && !nsl_classic_neighborhood(neighborhood_address, &neighborhood, &neighborhood_size))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const uint32 size = 8 + neighborhood_size + url_size;
    const uint32 allocate[] = {size, 1};
    uint32 address;
    if (!cfp_private(&ref, 0x58d0, allocate, NELEM(allocate), &address) || !cfp_write(output, address))
        return 0;
    if (!address)
        return nsl_result(call, memFullErr);
    Byte* packet = ROMlib_carbon_try_guest_memory(address, size, 1);
    if (!packet)
        return 0;
    nsl_store_long(packet, nsl_record_tag);
    nsl_store_long(packet + 4, size);
    memcpy(packet + 8, neighborhood, neighborhood_size);
    memcpy(packet + 8 + neighborhood_size, url, url_size);
    return nsl_result(call, noErr);
}

static int carbon_classic_nsl_NSLMakeRegistrationPB(ROMlib_carbon_ppc_frame* call)
{
    return nsl_make_classic_registration(call, "NSLMakeRegistrationPB", 0x3194, call->words[1], 0, call->words[2]);
}

static int carbon_classic_nsl_NSLMakeServiceRegistrationPB(ROMlib_carbon_ppc_frame* call)
{
    return nsl_make_classic_registration(call, "NSLMakeServiceRegistrationPB", 0x31fc, call->words[0], call->words[1],
                                         call->words[2]);
}

static int carbon_classic_nsl_NSLParseRegistrationPB(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLParseRegistrationPB", 0x5764, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    Byte* data = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    Byte* length = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 2, 1) : NULL;
    if (!data || !length)
        return 0;
    nsl_store_long(data, 0);
    nsl_store_word(length, 0);
    const uint32 address = call->words[0];
    const Byte* packet = address ? ROMlib_carbon_try_guest_memory(address, 8, 0) : NULL;
    if (!packet || nsl_read_long(packet) != nsl_record_tag)
        return nsl_result(call, nsl_bad_data);
    const uint32 size = nsl_read_long(packet + 4);
    if (size <= 8 || size > UINT16_MAX || size > UINT32_MAX - address ||
        !ROMlib_carbon_try_guest_memory(address, size, 0))
        return nsl_result(call, nsl_bad_data);
    const uint32 neighborhood = nsl_neighborhood_size(address + 8, size - 8);
    if (!neighborhood)
        return nsl_result(call, nsl_bad_data);
    return nsl_record_outputs(call, 3, address + 8 + neighborhood, size - 8 - neighborhood);
}

static OSErr nsl_append_classic_protocol(uint32 handle, const char* name, size_t length)
{
    if (length > 127)
        return nsl_bad_parameter;
    uint32 extent, used;
    Byte* record = (Byte*)cfp_handle_data(handle, &extent, 1);
    if (!nsl_list_payload(record, extent, &used))
        return nsl_bad_list;
    const uint32 bytes = length + 5;
    const uint32 required = nsl_list_header + used + bytes;
    if (required > extent) {
        if (extent > INT32_MAX - 2 * bytes)
            return memFullErr;
        SetHandleSize((Handle)SYN68K_TO_US(handle), MAX(required, extent + 2 * bytes));
        OSErr status = MemError();
        if (status)
            return status;
        record = (Byte*)cfp_handle_data(handle, &extent, 1);
        if (!record || extent < required)
            return nsl_bad_list;
    }
    Byte* entry = record + nsl_list_header + used;
    nsl_store_word(entry, bytes);
    entry[2] = length;
    memcpy(entry + 3, name, length);
    nsl_store_word(entry + 3 + length, 0);
    nsl_store_long(record + 4, used + bytes);
    nsl_store_long(record, nsl_read_long(record) + 1);
    return noErr;
}

static int carbon_classic_nsl_NSLAddProtocolToProtocolList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLAddProtocolToProtocolList", 0x3804, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    Byte* result = nsl_error_result(call->words[0]);
    if (!result)
        return 0;
    uint32 error_field;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x124c, &error_field))
        return 0;
    nsl_store_long(result + 4, error_field);
    if (!call->words[1]) {
        nsl_store_long(result, nsl_bad_list);
        return 1;
    }
    size_t length;
    const char* name = nsl_string(call->words[2], &length);
    if (!name) {
        nsl_store_long(result, -4183);
        return 1;
    }
    /* Resizing the list may move the guest handle containing the incoming name. */
    if (length > 127)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    char stable[127];
    memcpy(stable, name, length);
    nsl_store_long(result, nsl_append_classic_protocol(call->words[1], stable, length));
    return 1;
}

static int carbon_classic_nsl__NSLMakeNewProtocolList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("_NSLMakeNewProtocolList", 0x3640, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    size_t length = 0;
    const char* names = call->words[0] ? nsl_string(call->words[0], &length) : NULL;
    if (call->words[0] && !names)
        return 0;
    char* stable = length ? malloc(length) : NULL;
    if (length && !stable)
        return nsl_result(call, 0);
    if (length)
        memcpy(stable, names, length);
    const uint32 capacity = MAX(256, 3 * length);
    uint32 handle;
    if (!cfp_private(&ref, 0x1c, &capacity, 1, &handle)) {
        free(stable);
        return 0;
    }
    uint32 extent;
    Byte* record = handle ? (Byte*)cfp_handle_data(handle, &extent, 1) : NULL;
    if (record && extent >= nsl_list_header) {
        memset(record, 0, nsl_list_header);
        for (size_t from = 0; from < length;) {
            const char* comma = memchr(stable + from, ',', length - from);
            const size_t to = comma ? (size_t)(comma - stable) : length;
            if (nsl_append_classic_protocol(handle, stable + from, to - from))
                break;
            from = to + 1;
        }
    }
    free(stable);
    return nsl_result(call, handle);
}

static int carbon_classic_nsl_NSLMergeNeighborhoods(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nsl_classic_reference("NSLMergeNeighborhoods", 0x4270, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte *left, *right;
    uint32 left_size, right_size;
    Byte* produced = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 1, 1) : NULL;
    if (!produced)
        return 0;
    if (!nsl_classic_neighborhood(call->words[0], &left, &left_size) ||
        !nsl_classic_neighborhood(call->words[1], &right, &right_size))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    *produced = 0;
    const uint32 left_prefix = 1 + left[0], right_prefix = 1 + right[0];
    const uint32 left_count = nsl_read_long(left + left_prefix), right_count = nsl_read_long(right + right_prefix);
    if (!left_count || !right_count) {
        *produced = 1;
        return nsl_allocate_encoded_record(&ref, call, left_count ? right : left, left_count ? right_size : left_size);
    }
    if (left_size == right_size && !memcmp(left, right, left_size))
        return nsl_result(call, 0);
    if (left_count > UINT16_MAX || right_count > UINT16_MAX)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    Byte* merged = malloc(left_size + right_size);
    if (!merged)
        return nsl_result(call, 0);
    memcpy(merged, left, left_size);
    uint32 count = left_count, size = left_size;
    bool valid = true;
    for (uint32 index = 1; valid && index <= right_count; ++index) {
        uint16_t bytes;
        const Byte* protocol = nsl_classic_protocol(right, right_size, index, &bytes);
        if (!protocol) {
            valid = false;
            break;
        }
        bool duplicate = false;
        for (uint32 existing = 1; existing <= left_count && !duplicate; ++existing) {
            uint16_t extent;
            const Byte* candidate = nsl_classic_protocol(left, left_size, existing, &extent);
            if (!candidate) {
                valid = false;
                break;
            }
            duplicate = protocol[0] == candidate[0] && !memcmp(protocol + 1, candidate + 1, protocol[0]);
        }
        if (valid && !duplicate) {
            memcpy(merged + size, protocol - 2, bytes);
            size += bytes;
            ++count;
        }
    }
    if (!valid || size > UINT16_MAX) {
        free(merged);
        return ROMlib_carbon_invoke_frame(ref.function, call);
    }
    nsl_store_long(merged + left_prefix, count);
    nsl_store_long(merged + left_prefix + 4, size - left_prefix - nsl_list_header);
    *produced = 1;
    const int result = nsl_allocate_encoded_record(&ref, call, merged, size);
    free(merged);
    return result;
}

#endif
