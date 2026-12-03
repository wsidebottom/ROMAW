/*+===================================================================
  File:      keychain_create.h

  Summary:   Creates encrypted native Keychain files through Standard File.

  Classes:   None.

  Functions: Static KeychainLib creation and version adapters.

  Origin:    KeychainHI.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_CREATE_H
#define ROMAW_CARBON_KEYCHAIN_CREATE_H

#include "StdFilePkg.h"

static int keychain_create(ROMlib_carbon_ppc_frame* call, const char* name, bool pascal_string)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (!keychain_interaction_allowed)
        return font_result(call, keychain_interaction_not_allowed);
    if (!call->words[0])
        return font_result(call, keychain_interaction_required);
    Byte* output = call->words[1] ? font_output(call->words[1], 4) : NULL;
    if (call->words[1] && !output)
        return font_result(call, paramErr);
    keychain_query_attribute password;
    OSErr status = keychain_password_field(call->words[0], pascal_string, &password);
    if (status)
        return font_result(call, status);

    static const Byte empty[] = {'K', 'C', 'I', '1', 0, 0, 0, 0};
    Byte wire[keychain_header_size + sizeof empty];
    memcpy(wire, "RKC1", 4);
    font_store32(wire + 4, sizeof empty);
    Byte key[keychain_key_size];
    if (!ROMlib_keychain_random(wire + keychain_salt_offset, keychain_salt_size + keychain_nonce_size) ||
        !ROMlib_keychain_derive(password.data, password.size, wire + keychain_salt_offset, key) ||
        !ROMlib_keychain_encrypt(key, wire + keychain_nonce_offset, wire, keychain_tag_offset, empty, sizeof empty,
                                 wire + keychain_header_size, wire + keychain_tag_offset)) {
        keychain_wipe(key, sizeof key);
        return font_result(call, ioErr);
    }

    Str255 prompt = {19, 'S', 'a', 'v', 'e', ' ', 'a', ' ', 'n', 'e', 'w', ' ', 'k', 'e', 'y', 'c', 'h', 'a', 'i', 'n'};
    Str255 suggested = {8, 'K', 'e', 'y', 'c', 'h', 'a', 'i', 'n'};
    StandardFileReply reply = {0};
    C_StandardPutFile(prompt, suggested, &reply);
    if (!reply.sfGood || reply.sfReplacing) {
        keychain_wipe(key, sizeof key);
        return font_result(call, reply.sfGood ? dupFNErr : userCanceledErr);
    }
    Byte* payload = malloc(sizeof empty);
    if (!payload) {
        keychain_wipe(key, sizeof key);
        return font_result(call, memFullErr);
    }
    memcpy(payload, empty, sizeof empty);
    const FSSpec spec = reply.sfFile;
    status = keychain_create_file(spec, wire, sizeof wire);
    if (!status) {
        Byte reference[4];
        status = keychain_open_store(spec, reference);
        if (!status) {
            keychain_store** slot = keychain_store_slot(font_read32(reference));
            keychain_store* store = *slot;
            store->payload = payload;
            store->payload_size = sizeof empty;
            memcpy(store->header, wire, sizeof store->header);
            memcpy(store->key, key, sizeof store->key);
            payload = NULL;
            if (!keychain_default_store) {
                keychain_default_store = store;
                ++store->internal_owners;
            }
            if (output)
                memcpy(output, reference, sizeof reference);
            else
                keychain_release_store(slot, false);
        }
        else {
            FSSpec created = spec;
            C_FSpDelete(&created);
        }
    }
    keychain_wipe(key, sizeof key);
    free(payload);
    return font_result(call, status);
}

static int carbon_KCCreateKeychain(ROMlib_carbon_ppc_frame* call)
{
    return keychain_create(call, "KCCreateKeychain", true);
}

static int carbon_kccreatekeychain(ROMlib_carbon_ppc_frame* call)
{
    return keychain_create(call, "kccreatekeychain", false);
}

static int carbon_KCGetKeychainManagerVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", "KCGetKeychainManagerVersion", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (call->words[0]) {
        Byte* version = font_output(call->words[0], 4);
        if (!version)
            return font_result(call, paramErr);
        font_store32(version, UINT32_C(0x02008000));
    }
    return font_result(call, noErr);
}


enum {
    keychain_save_settings = 1, keychain_cancel_settings, keychain_password_label, keychain_new_password,
    keychain_confirm_label, keychain_confirm_password, keychain_warn_access, keychain_idle_lock,
    keychain_idle_minutes, keychain_sleep_lock, keychain_settings_error,
};

static Handle keychain_settings_item(DialogPtr dialog, INTEGER number)
{
    INTEGER type;
    HIDDEN_Handle item;
    Rect bounds;
    GetDItem(dialog, number, &type, &item, &bounds);
    return MR(HIDDEN_RAW(item));
}

struct keychain_dialog_item {
    int16_t left, top, right, bottom;
    Byte type;
    const char* text;
};

static DialogPtr keychain_dialog(const struct keychain_dialog_item* controls, size_t count, int16_t height,
                                 StringPtr title)
{
    Byte data[512] = {0};
    data[1] = count - 1;
    Byte* cursor = data + 2;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(controls[i].text);
        Rect bounds;
        SetRect(&bounds, controls[i].left, controls[i].top, controls[i].right, controls[i].bottom);
        memcpy(cursor + 4, &bounds, sizeof bounds);
        cursor[12] = controls[i].type;
        cursor[13] = length;
        memcpy(cursor + 14, controls[i].text, length);
        cursor += 14 + ((length + 1) & ~1u);
    }
    Handle items = NewHandle(cursor - data);
    if (!items)
        return NULL;
    memcpy(STARH(items), data, cursor - data);
    Rect bounds;
    SetRect(&bounds, 100, 100, 422, 100 + height);
    DialogPtr dialog = NewDialog(NULL, &bounds, title, TRUE, dBoxProc,
                                 (WindowPtr)-1, FALSE, 0, items);
    if (!dialog)
        DisposHandle(items);
    return dialog;
}

static DialogPtr keychain_settings_dialog(void)
{
    static const struct keychain_dialog_item controls[] = {
        {236, 155, 310, 176, ctrlItem + btnCtrl, "Save"},
        {154, 155, 226, 176, ctrlItem + btnCtrl, "Cancel"},
        {12, 12, 144, 29, statText + itemDisable, "New password"},
        {148, 12, 310, 29, editText, ""},
        {12, 36, 144, 53, statText + itemDisable, "Confirm password"},
        {148, 36, 310, 53, editText, ""},
        {12, 62, 310, 79, ctrlItem + chkCtrl, "Warn before allowing access"},
        {12, 86, 254, 103, ctrlItem + chkCtrl, "Lock after this many idle minutes"},
        {258, 86, 310, 103, editText, ""},
        {12, 110, 310, 127, ctrlItem + chkCtrl, "Lock when the system sleeps"},
        {12, 133, 310, 150, statText + itemDisable, ""},
    };
    return keychain_dialog(controls, NELEM(controls), 188, (StringPtr)"\021Keychain Settings");
}

static OSErr keychain_authorize_data(uint32_t token)
{
    const keychain_store* store = keychain_find_store(token);
    if (!store || !store->payload)
        return keychain_data_unavailable;
    if (!(store->policy.flags & keychain_policy_warn_on_access))
        return noErr;
    if (!keychain_interaction_allowed)
        return keychain_interaction_not_allowed;

    static bool prompting;
    if (prompting)
        return keychain_interaction_not_allowed;
    prompting = true;
    static const struct keychain_dialog_item controls[] = {
        {238, 68, 310, 89, ctrlItem + btnCtrl, "Allow"},
        {158, 68, 228, 89, ctrlItem + btnCtrl, "Deny"},
        {12, 12, 310, 60, statText + itemDisable,
         "The current application wants to read a password from your keychain."},
    };
    DialogPtr dialog = keychain_dialog(controls, NELEM(controls), 101, (StringPtr)"\017Keychain Access");
    if (!dialog) {
        prompting = false;
        return memFullErr;
    }
    INTEGER item = 0;
    while (!item) {
        EventRecord event;
        if (!C_WaitNextEvent(everyEvent, &event, 1, NULL))
            continue;
        if (CW(event.what) == keyDown && ((CL(event.message) & 255) == 27 || (CL(event.message) & 255) == 13))
            item = CWC(2);
        else if (C_IsDialogEvent(&event)) {
            HIDDEN_DialogPtr selected;
            if (!C_DialogSelect(&event, &selected, &item) || MR(HIDDEN_RAW(selected)) != dialog)
                item = 0;
        }
    }
    C_DisposDialog(dialog);
    prompting = false;
    return CW(item) == 1 ? noErr : userCanceledErr;
}

static bool keychain_settings_minutes(DialogPtr dialog, uint32_t* minutes)
{
    Str255 text;
    GetIText(keychain_settings_item(dialog, keychain_idle_minutes), text);
    uint32_t value = 0;
    for (unsigned i = 1; i <= text[0]; ++i) {
        if (text[i] < '0' || text[i] > '9' || value > (INT32_MAX / 3600 - (text[i] - '0')) / 10)
            return false;
        value = value * 10 + text[i] - '0';
    }
    *minutes = value;
    return value != 0;
}

static void keychain_masked_key(DialogPtr dialog, INTEGER item, unsigned character, Str255 password)
{
    if (character == 8 || character == 127) {
        if (password[0])
            password[password[0]] = 0;
        if (password[0])
            --password[0];
    }
    else if (character >= 32 && password[0] < 255) {
        password[++password[0]] = character;
    }

    Str255 masked;
    masked[0] = password[0];
    memset(masked + 1, 0xa5, masked[0]); /* MacRoman bullet */
    SetIText(keychain_settings_item(dialog, item), masked);
    SelIText(dialog, item, masked[0], masked[0]);
}

static int carbon_KCChangeSettings(ROMlib_carbon_ppc_frame* call)
{
    keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, "KCChangeSettings", keychain_invalid_store);
    if (!keychain_interaction_allowed)
        return font_result(call, keychain_interaction_not_allowed);
    if (!store->payload)
        return font_result(call, keychain_data_unavailable);

    DialogPtr dialog = keychain_settings_dialog();
    if (!dialog)
        return font_result(call, memFullErr);
    const uint32_t token = store->token;
    const uint64_t revision = store->revision;
    keychain_policy policy = store->policy;
    ControlHandle warning = (ControlHandle)keychain_settings_item(dialog, keychain_warn_access);
    ControlHandle idle = (ControlHandle)keychain_settings_item(dialog, keychain_idle_lock);
    ControlHandle sleep = (ControlHandle)keychain_settings_item(dialog, keychain_sleep_lock);
    SetCtlValue(warning, (policy.flags & keychain_policy_warn_on_access) != 0);
    SetCtlValue(idle, (policy.flags & keychain_policy_lock_when_idle) != 0);
    SetCtlValue(sleep, (policy.flags & keychain_policy_lock_on_sleep) != 0);
    Str255 minutes;
    minutes[0] = snprintf((char*)minutes + 1, sizeof minutes - 1, "%u", policy.idle_minutes ? policy.idle_minutes : 10);
    SetIText(keychain_settings_item(dialog, keychain_idle_minutes), minutes);

    Str255 password = {0}, confirmation = {0};
    OSErr status = userCanceledErr;
    bool finished = false;
    while (!finished) {
        EventRecord event;
        if (!WaitNextEvent(everyEvent, &event, 1, NULL))
            continue;
        INTEGER item = 0;
        if (CW(event.what) == keyDown || CW(event.what) == autoKey) {
            const unsigned character = CL(event.message) & 255;
            const INTEGER field = DIALOG_EDIT_FIELD(dialog) + 1;
            if (character == 27)
                item = keychain_cancel_settings;
            else if (character == 13 || character == 3)
                item = keychain_save_settings;
            else if (character != 9 && (field == keychain_new_password || field == keychain_confirm_password)) {
                if (!(CW(event.modifiers) & cmdKey))
                    keychain_masked_key(dialog, field, character,
                                        field == keychain_new_password ? password : confirmation);
                continue;
            }
        }
        if (!item && IsDialogEvent(&event)) {
            HIDDEN_DialogPtr selected;
            INTEGER selected_item = 0;
            if (DialogSelect(&event, &selected, &selected_item))
                item = CW(selected_item);
        }
        if (item == keychain_warn_access)
            SetCtlValue(warning, !GetCtlValue(warning));
        else if (item == keychain_idle_lock)
            SetCtlValue(idle, !GetCtlValue(idle));
        else if (item == keychain_sleep_lock)
            SetCtlValue(sleep, !GetCtlValue(sleep));
        else if (item == keychain_cancel_settings)
            finished = true;
        else if (item == keychain_save_settings) {
            const bool timeout = GetCtlValue(idle);
            if (memcmp(password, confirmation, password[0] + 1)) {
                SetIText(keychain_settings_item(dialog, keychain_settings_error),
                         (StringPtr)"\026Passwords do not match");
                continue;
            }
            if (timeout && !keychain_settings_minutes(dialog, &policy.idle_minutes)) {
                SetIText(keychain_settings_item(dialog, keychain_settings_error),
                         (StringPtr)"\031Enter a positive timeout.");
                continue;
            }
            policy.present = true;
            policy.flags = (GetCtlValue(warning) ? keychain_policy_warn_on_access : 0) |
                           (timeout ? keychain_policy_lock_when_idle : 0) |
                           (GetCtlValue(sleep) ? keychain_policy_lock_on_sleep : 0);
            store = keychain_find_store(token);
            status = store && store->payload && store->revision == revision
                         ? keychain_publish(store, store->payload, store->payload_size, policy,
                                            password[0] ? password + 1 : NULL, password[0])
                         : keychain_item_conflict;
            finished = true;
        }
    }
    keychain_wipe(password, sizeof password);
    keychain_wipe(confirmation, sizeof confirmation);
    DisposDialog(dialog);
    return font_result(call, status);
}

#endif
