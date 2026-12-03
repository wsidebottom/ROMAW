/*+===================================================================
  File:      keychain_store.h

  Summary:   Opens native Keychain files and manages their lock state.

  Classes:   None.

  Functions: Static KeychainLib file reference and lock adapters.

  Origin:    KeychainCore.h and KeychainHI.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_STORE_H
#define ROMAW_CARBON_KEYCHAIN_STORE_H

#include "AliasMgr.h"
#include "keychain_crypto.h"
#include "rsys/ecf.h"

enum {
    keychain_bad_password = -25293,
    keychain_invalid_store = -25295,
    keychain_wrong_version = -25310,
    keychain_interaction_not_allowed = -25308,
    keychain_interaction_required = -25315,
    keychain_salt_offset = 8,
    keychain_nonce_offset = keychain_salt_offset + keychain_salt_size,
    keychain_tag_offset = keychain_nonce_offset + keychain_nonce_size,
    keychain_header_size = keychain_tag_offset + keychain_tag_size,
    keychain_max_size = 32 * 1024 * 1024,
};

typedef struct keychain_store {
    struct keychain_store* next;
    FSSpec spec;
    uint32_t token;
    uint32_t owners;
    uint32_t internal_owners;
    uint64_t revision;
    Byte* payload;
    uint32_t payload_size;
    Byte header[keychain_header_size];
    Byte key[keychain_key_size];
} keychain_store;

static keychain_store* keychain_stores;
static keychain_store* keychain_default_store;
static uint32_t keychain_store_serial = 0xeaffffff;

/* The header starts with RKC1 and a BE payload length. The length, salt
   and nonce are authenticated along with the ciphertext. */
static OSErr keychain_read_file(FSSpec spec, Byte header[keychain_header_size], Byte** ciphertext)
{
    INTEGER guest_refnum;
    OSErr status = C_FSpOpenDF(&spec, fsRdPerm, &guest_refnum);
    if (status)
        return status;
    const int16_t refnum = CW(guest_refnum);
    LONGINT length = keychain_header_size;
    status = FSRead(refnum, &length, (Ptr)header);
    const uint32_t size = !status ? font_read32(header + 4) : 0;
    if (!status && (length != keychain_header_size || memcmp(header, "RKC1", 4)))
        status = keychain_wrong_version;
    if (!status && (size < 8 || size > keychain_max_size))
        status = keychain_invalid_store;
    LONGINT eof = 0;
    if (!status)
        status = GetEOF(refnum, &eof);
    if (!status && (uint32_t)eof != keychain_header_size + size)
        status = keychain_invalid_store;
    Byte* bytes = !status && ciphertext ? malloc(size) : NULL;
    if (!status && ciphertext && !bytes)
        status = memFullErr;
    if (!status && ciphertext) {
        length = size;
        status = FSRead(refnum, &length, (Ptr)bytes);
        if (!status && (uint32_t)length != size)
            status = eofErr;
        if (!status)
            *ciphertext = bytes;
        else
            free(bytes);
    }
    FSClose(refnum);
    return status;
}

static keychain_store** keychain_store_slot(uint32_t token)
{
    keychain_store** slot = &keychain_stores;
    while (*slot && (*slot)->token != token)
        slot = &(*slot)->next;
    return slot;
}

static bool keychain_has_native_default(void)
{
    return keychain_default_store != NULL;
}

static void keychain_invalidate_items(keychain_store* store)
{
    ++store->revision;
    for (keychain_item* item = keychain_items; item; item = item->next) {
        if (item->store_token == store->token) {
            keychain_clear_item(item);
            item->invalidated = true;
        }
    }
}

static void keychain_clear_payload(keychain_store* store)
{
    keychain_wipe(store->key, sizeof store->key);
    keychain_invalidate_items(store);
    keychain_wipe(store->payload, store->payload_size);
    free(store->payload);
    store->payload = NULL;
    store->payload_size = 0;
}

static OSErr keychain_open_store(FSSpec spec, Byte* result)
{
    Byte header[keychain_header_size];
    OSErr status = keychain_read_file(spec, header, NULL);
    if (status)
        return status;
    for (keychain_store* store = keychain_stores; store; store = store->next)
        if (store->spec.vRefNum == spec.vRefNum && store->spec.parID == spec.parID &&
            EqualString(store->spec.name, spec.name, FALSE, TRUE)) {
            if (store->owners == UINT32_MAX)
                return memFullErr;
            ++store->owners;
            font_store32(result, store->token);
            return noErr;
        }
    keychain_store* store = keychain_store_serial < 0xebffffff ? calloc(1, sizeof *store) : NULL;
    if (!store)
        return memFullErr;
    store->spec = spec;
    store->token = ++keychain_store_serial;
    store->owners = 1;
    keychain_store** end = &keychain_stores;
    while (*end)
        end = &(*end)->next;
    *end = store;
    font_store32(result, store->token);
    return noErr;
}

static int carbon_KCMakeKCRefFromFSSpec(ROMlib_carbon_ppc_frame* call)
{
    const FSSpec* input = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *input, 0) : NULL;
    Byte* result = font_output(call->words[1], 4);
    if (!input || !result || input->name[0] >= sizeof input->name)
        return font_result(call, paramErr);
    const OSErr status = keychain_open_store(*input, result);
    return status ? keychain_saved(call, "KCMakeKCRefFromFSSpec", status) : font_result(call, noErr);
}

static void keychain_release_store(keychain_store** slot, bool internal)
{
    keychain_store* store = *slot;
    if (internal)
        --store->internal_owners;
    else
        --store->owners;
    if (!store->owners && !store->internal_owners) {
        *slot = store->next;
        keychain_clear_payload(store);
        free(store);
    }
}

static int carbon_KCReleaseKeychain(ROMlib_carbon_ppc_frame* call)
{
    Byte* reference = font_output(call->words[0], 4);
    if (!reference)
        return font_result(call, paramErr);
    keychain_store** slot = keychain_store_slot(font_read32(reference));
    if (!*slot)
        return keychain_saved(call, "KCReleaseKeychain", keychain_invalid_store);
    if (!(*slot)->owners)
        return font_result(call, keychain_invalid_store);
    keychain_release_store(slot, false);
    font_store32(reference, 0);
    return font_result(call, noErr);
}

static keychain_store* keychain_find_store(uint32_t token)
{
    return token ? *keychain_store_slot(token) : keychain_default_store;
}

static int carbon_KCMakeAliasFromKCRef(ROMlib_carbon_ppc_frame* call)
{
    const keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, "KCMakeAliasFromKCRef", keychain_invalid_store);
    Byte* result = font_output(call->words[1], 4);
    if (!result)
        return font_result(call, paramErr);
    FSSpec spec = store->spec;
    HIDDEN_AliasHandle alias;
    const OSErr status = C_NewAlias(NULL, &spec, &alias);
    if (!status)
        font_store32(result, US_TO_SYN68K(HIDDEN_NATIVE(alias)));
    return font_result(call, status);
}

static int carbon_KCMakeKCRefFromAlias(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    AliasHandle alias = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
    Byte* result = font_output(call->words[1], 4);
    if (!alias || !result)
        return font_result(call, paramErr);
    FSSpec spec;
    Boolean changed;
    OSErr status = C_ResolveAlias(NULL, alias, &spec, &changed);
    if (!status)
        status = keychain_open_store(spec, result);
    return status ? keychain_saved(call, "KCMakeKCRefFromAlias", status) : font_result(call, noErr);
}

static int keychain_send_store_ref(ROMlib_carbon_ppc_frame* call, keychain_store* store, uint32_t address)
{
    Byte* result = font_output(address, 4);
    if (!result)
        return font_result(call, paramErr);
    if (store->owners == UINT32_MAX)
        return font_result(call, memFullErr);
    ++store->owners;
    font_store32(result, store->token);
    return font_result(call, noErr);
}

static int carbon_KCGetDefaultKeychain(ROMlib_carbon_ppc_frame* call)
{
    return keychain_default_store ? keychain_send_store_ref(call, keychain_default_store, call->words[0]) :
                                    keychain_saved(call, "KCGetDefaultKeychain", -25307);
}

static int carbon_KCSetDefaultKeychain(ROMlib_carbon_ppc_frame* call)
{
    keychain_store* store = *keychain_store_slot(call->words[0]);
    if (store && store == keychain_default_store)
        return font_result(call, noErr);
    if (store && store->internal_owners == UINT32_MAX)
        return font_result(call, memFullErr);
    if (!store) {
        const int ok = keychain_saved(call, "KCSetDefaultKeychain", keychain_invalid_store);
        if (!ok || call->words[0])
            return ok;
    }
    if (store)
        ++store->internal_owners;
    keychain_store* previous = keychain_default_store;
    keychain_default_store = store;
    if (previous)
        keychain_release_store(keychain_store_slot(previous->token), true);
    keychain_notify(call, 9, 0, store ? store->token : 0);
    return font_result(call, noErr);
}

static int carbon_KCCountKeychains(ROMlib_carbon_ppc_frame* call)
{
    uint32_t count = 0;
    for (const keychain_store* store = keychain_stores; store && count < UINT16_MAX; store = store->next)
        ++count;
    const int ok = keychain_saved(call, "KCCountKeychains", 0);
    if (!ok)
        return 0;
    count += (uint16_t)call->words[0];
    return font_result(call, count <= UINT16_MAX ? count : UINT16_MAX);
}

static int carbon_KCGetIndKeychain(ROMlib_carbon_ppc_frame* call)
{
    uint16_t index = call->words[0];
    if (!index)
        return font_result(call, paramErr);
    for (keychain_store* store = keychain_stores; store; store = store->next)
        if (--index == 0)
            return keychain_send_store_ref(call, store, call->words[1]);
    call->words[0] = index;
    return keychain_saved(call, "KCGetIndKeychain", keychain_invalid_store);
}

static int keychain_send_name(ROMlib_carbon_ppc_frame* call, bool pascal_string)
{
    const keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, pascal_string ? "KCGetKeychainName" : "kcgetkeychainname", keychain_invalid_store);
    const size_t length = store->spec.name[0];
    Byte* name = font_output(call->words[1], length + 1);
    if (!name)
        return font_result(call, paramErr);
    if (pascal_string)
        memcpy(name, store->spec.name, length + 1);
    else {
        memcpy(name, store->spec.name + 1, length);
        name[length] = 0;
    }
    return font_result(call, noErr);
}

static int carbon_KCGetKeychainName(ROMlib_carbon_ppc_frame* call)
{
    return keychain_send_name(call, true);
}

static int carbon_kcgetkeychainname(ROMlib_carbon_ppc_frame* call)
{
    return keychain_send_name(call, false);
}

static OSErr keychain_check_write_access(FSSpec spec)
{
    INTEGER number;
    const OSErr status = C_FSpOpenDF(&spec, fsRdWrPerm, &number);
    return status ? status : FSClose(CW(number));
}

static int carbon_KCGetStatus(ROMlib_carbon_ppc_frame* call)
{
    const keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, "KCGetStatus", keychain_invalid_store);
    Byte* status = font_output(call->words[1], 4);
    if (!status)
        return font_result(call, paramErr);
    uint32_t access = store->payload ? 3 : 0;
    if (access && !keychain_check_write_access(store->spec))
        access |= 4;
    font_store32(status, access);
    return font_result(call, noErr);
}

static int carbon_KCLock(ROMlib_carbon_ppc_frame* call)
{
    keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, "KCLock", keychain_invalid_store);
    const bool was_unlocked = store->payload != NULL;
    keychain_clear_payload(store);
    if (was_unlocked)
        keychain_notify(call, 1, 0, store->token);
    return font_result(call, noErr);
}

/* Each item contains a class, creator, data length and attribute count,
   followed by raw data and a series of tag/length/value attributes. */
static const Byte* keychain_record_end(const Byte* record, const Byte* end)
{
    if (end - record < 16)
        return NULL;
    const uint32_t length = font_read32(record + 8);
    if (length > (size_t)(end - record - 16))
        return NULL;
    const uint32_t count = font_read32(record + 12);
    const Byte* attribute = record + 16 + length;
    for (uint32_t index = 0; index < count; ++index) {
        if (end - attribute < 8)
            return NULL;
        const uint32_t size = font_read32(attribute + 4);
        if (size > (size_t)(end - attribute - 8))
            return NULL;
        attribute += 8 + size;
    }
    return attribute;
}

static bool keychain_records_valid(const Byte* payload, uint32_t size)
{
    if (size < 8 || memcmp(payload, "KCI1", 4))
        return false;
    const Byte* record = payload + 8;
    const Byte* end = payload + size;
    const uint32_t count = font_read32(payload + 4);
    for (uint32_t index = 0; index < count; ++index) {
        record = keychain_record_end(record, end);
        if (!record)
            return false;
    }
    return record == end;
}

static int keychain_unlock(ROMlib_carbon_ppc_frame* call, bool pascal_string)
{
    keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, pascal_string ? "KCUnlock" : "kcunlock", keychain_invalid_store);
    const uint32_t address = call->words[1];
    if (!address)
        return font_result(call, keychain_interaction_allowed ? keychain_interaction_required :
                                                                 keychain_interaction_not_allowed);
    const Byte* password = ROMlib_carbon_try_guest_memory(address, 1, 0);
    if (!password)
        return font_result(call, paramErr);
    uint32_t length = 0;
    if (pascal_string) {
        length = password[0];
        password = ROMlib_carbon_try_guest_memory(address, length + 1, 0);
        if (!password)
            return font_result(call, paramErr);
        ++password;
    }
    else {
        for (; length <= 255; ++length) {
            const Byte* data = ROMlib_carbon_try_guest_memory(address, length + 1, 0);
            if (!data)
                return font_result(call, paramErr);
            if (!data[length])
                break;
        }
        if (length > 255)
            return font_result(call, paramErr);
    }

    Byte header[keychain_header_size];
    Byte* ciphertext = NULL;
    OSErr status = keychain_read_file(store->spec, header, &ciphertext);
    if (status)
        return font_result(call, status);
    const uint32_t size = font_read32(header + 4);
    Byte* payload = malloc(size);
    Byte key[keychain_key_size];
    if (!payload)
        status = memFullErr;
    else if (!ROMlib_keychain_derive(password, length, header + keychain_salt_offset, key))
        status = ioErr;
    else if (!ROMlib_keychain_decrypt(key, header + keychain_nonce_offset, header, keychain_tag_offset,
                                    ciphertext, size, payload, header + keychain_tag_offset))
        status = keychain_bad_password;
    else if (!keychain_records_valid(payload, size))
        status = keychain_invalid_store;
    free(ciphertext);
    if (status) {
        keychain_wipe(key, sizeof key);
        if (payload)
            keychain_wipe(payload, size);
        free(payload);
        return font_result(call, status);
    }
    const bool was_locked = !store->payload;
    keychain_clear_payload(store);
    store->payload = payload;
    store->payload_size = size;
    memcpy(store->header, header, sizeof store->header);
    memcpy(store->key, key, sizeof store->key);
    keychain_wipe(key, sizeof key);
    if (was_locked)
        keychain_notify(call, 2, 0, store->token);
    return font_result(call, noErr);
}

static int carbon_KCUnlock(ROMlib_carbon_ppc_frame* call)
{
    return keychain_unlock(call, true);
}

static int carbon_kcunlock(ROMlib_carbon_ppc_frame* call)
{
    return keychain_unlock(call, false);
}

#endif
