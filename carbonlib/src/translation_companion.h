/*+===================================================================
  File:      translation_companion.h

  Summary:   Native System 9 Translation operations.

  Classes:   None.

  Functions: Private Translation PowerPC frame handlers.

  Origin:    System 9 Translation fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TRANSLATION_COMPANION_H
#define ROMAW_CARBON_TRANSLATION_COMPANION_H

static int translation_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                           ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Translation", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x11114 && reference->toc &&
        reference->toc_offset == 0x0 && reference->toc_size == 0x80e)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

enum {
    translation_globals_slot = 0x804,
    translation_init_resource_slot = 0x808,
    translation_preference_users = 0x22,
    translation_preference_file = 0x26,
    translation_status_flags = 0x28,
    translation_status_changed = 0x2c,
};

static int translation_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

static bool translation_globals(const ROMlib_carbon_reference* ref, uint32* globals)
{
    return cfp_get(US_TO_SYN68K(ref->toc) + translation_globals_slot, globals) && *globals;
}

static bool translation_write_byte(uint32 address, Byte value)
{
    Byte* field = ROMlib_carbon_guest_memory(address, 1, 1);
    if (!field)
        return false;
    *field = value;
    return true;
}

static int carbon_translation_GetTranslatorMgrGlobalsLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetTranslatorMgrGlobalsLocation", 0x70, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return translation_result(call, US_TO_SYN68K(ref.toc) + translation_globals_slot);
}

static int carbon_translation_GetTranslatorMgrGlobalsLocationTrap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetTranslatorMgrGlobalsLocationTrap", 0xac, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 arguments[] = {0, US_TO_SYN68K(ref.toc) + translation_globals_slot};
    return cfp_private(&ref, 0x106c8, arguments, NELEM(arguments), NULL);
}

static int carbon_translation_GetInitResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetInitResFile", 0x110, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint16 resource;
    return toolbox_utils_read_half(US_TO_SYN68K(ref.toc) + translation_init_resource_slot, &resource) &&
           translation_result(call, (int16)resource);
}

static int carbon_translation_GetStandardFileGlobalsLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetStandardFileGlobalsLocation", 0x1414, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    return translation_globals(&ref, &globals) && translation_result(call, globals + 0x14);
}

static int carbon_translation_InitDialogSequence(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("InitDialogSequence", 0x3d74, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    return translation_globals(&ref, &globals) && translation_write_byte(globals + 1, call->words[0] == 1) &&
           translation_result(call, noErr);
}

static int carbon_translation_ResetDoubleClickFlag(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ResetDoubleClickFlag", 0x3de8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    return translation_globals(&ref, &globals) && translation_write_byte(globals, 1) && translation_result(call, noErr);
}

static int carbon_translation_IsOpenableTypeListValid(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("IsOpenableTypeListValid", 0x43e0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (call->words[0] == TICK("tran"))
        return translation_result(call, 0);
    uint32 globals, changed;
    return translation_globals(&ref, &globals) && cfp_get(globals + translation_status_changed, &changed) &&
           translation_result(call, call->words[1] >= changed);
}

static int carbon_translation_BeginTranslate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("BeginTranslate", 0x464c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    if (!translation_globals(&ref, &globals))
        return 0;
    return cfp_write(globals + 0x40, call->words[0]) && cfp_write(globals + 0x44, 0) &&
           translation_write_byte(globals + 0x48, (Byte)call->words[1]) && translation_write_byte(globals + 0x49, 0) &&
           translation_result(call, noErr);
}

static int carbon_translation_EndTranslate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("EndTranslate", 0x46cc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, dialog;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 0x44, &dialog))
        return 0;
    return (!dialog || (cfp_private(&ref, 0xac90, &dialog, 1, NULL) && cfp_write(globals + 0x44, 0))) &&
           translation_result(call, noErr);
}

static int carbon_translation_ZeroScrapTranslationNotification(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ZeroScrapTranslationNotification", 0xb74c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, pending;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 8, &pending))
        return 0;
    if (pending == UINT32_MAX) {
        uint32 formats;
        if (!cfp_get(globals + 0x10, &formats) || (formats && !cfp_private(&ref, 0x10260, &formats, 1, NULL)) ||
            !cfp_write(globals + 0x10, 0) || !cfp_write(globals + 8, 0))
            return 0;
    }
    return translation_result(call, noErr);
}

static bool translation_open_preferences(const ROMlib_carbon_reference* ref, uint32 globals, int16* resource)
{
    uint32 users;
    if (!cfp_get(globals + translation_preference_users, &users))
        return false;
    uint16 opened;
    if (users) {
        if (!toolbox_utils_read_half(globals + translation_preference_file, &opened) || users == UINT32_MAX)
            return false;
    }
    else {
        _Alignas(8) FSSpec file = {0};
        const uint32 spec = US_TO_SYN68K(&file);
        const uint32 preferences[] = {(int32)-32768, TICK("pref"), 1, spec, spec + 2};
        uint32 status;
        if (!cfp_private(ref, 0x10038, preferences, NELEM(preferences), &status))
            return false;
        if ((int16)status) {
            *resource = -1;
            return true;
        }

        _Alignas(8) Str255 name = {0};
        const uint32 string[] = {US_TO_SYN68K(name), (int32)-16552, 6};
        if (!cfp_private(ref, 0x10050, string, NELEM(string), NULL))
            return false;
        if (name[0] == 0 || name[0] >= sizeof file.name) {
            *resource = -1;
            return true;
        }
        memcpy(file.name, name, name[0] + 1);
        const THz previous_zone = GetZone();
        SetZone(SystemZone());
        opened = C_FSpOpenResFile(&file, fsRdWrPerm);
        if ((int16)opened == -1) {
            OSErr error = C_ResError();
            if (error == eofErr) {
                error = C_FSpDelete(&file);
                if (error == noErr)
                    error = fnfErr;
            }
            if (error == fnfErr) {
                C_FSpCreateResFile(&file, TICK("meo "), TICK("pref"), -1);
                if (C_ResError() == noErr)
                    opened = C_FSpOpenResFile(&file, fsRdWrPerm);
            }
        }
        SetZone(previous_zone);
    }
    *resource = (int16)opened;
    return *resource == -1 || (cfp_write(globals + translation_preference_users, users + 1) &&
                               toolbox_utils_write_half(globals + translation_preference_file, opened));
}

static bool translation_close_preferences(const ROMlib_carbon_reference* ref, uint32 globals, int16 resource,
                                          OSErr* status)
{
    uint32 users;
    uint16 file;
    *status = noErr;
    if (!cfp_get(globals + translation_preference_users, &users) ||
        !toolbox_utils_read_half(globals + translation_preference_file, &file))
        return false;
    if (!users || file != (uint16)resource) {
        *status = paramErr;
        return true;
    }
    if (!cfp_write(globals + translation_preference_users, users - 1))
        return false;
    if (users == 1) {
        C_CloseResFile(resource);
        *status = C_ResError();
        const uint32 flush[] = {0, (int32)-1};
        return toolbox_utils_write_half(globals + translation_preference_file, UINT16_MAX) &&
               cfp_private(ref, 0x101a0, flush, NELEM(flush), NULL);
    }
    return true;
}

static int carbon_translation_OpenPreferenceFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("OpenPreferenceFile", 0xede0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    int16 resource;
    return translation_globals(&ref, &globals) && translation_open_preferences(&ref, globals, &resource) &&
           translation_result(call, resource);
}

static int carbon_translation_ClosePreferenceFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ClosePreferenceFile", 0xef60, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    OSErr status;
    return translation_globals(&ref, &globals) &&
           translation_close_preferences(&ref, globals, (int16)call->words[0], &status) &&
           translation_result(call, status);
}

static bool translation_transfer_status(const ROMlib_carbon_reference* ref, uint32 globals, bool save, OSErr* status)
{
    const int16 previous = C_CurResFile();
    int16 resource;
    if (!translation_open_preferences(ref, globals, &resource))
        return false;
    if (resource == -1) {
        *status = -36;
        return true;
    }
    C_UseResFile(resource);
    *status = C_ResError();
    const ResType type = TICK("cxlt");
    bool completed = true;
    if (!*status) {
        Handle record = C_Get1Resource(type, 0);
        if (!record) {
            uint32 default_record = 0;
            if (!save)
                completed = cfp_private(ref, 0xf80c, NULL, 0, &default_record);
            record = default_record ? ROMlib_carbon_guest_memory(default_record, sizeof(HIDDEN_Ptr), 0) : NULL;
            if (completed && !record) {
                record = NewHandle(sizeof(uint32));
                if (record) {
                    uint32 flags = 0x47;
                    completed = (!save || cfp_get(globals + translation_status_flags, &flags)) &&
                                cfp_get(US_TO_SYN68K(record), &default_record) && default_record &&
                                cfp_write(default_record, flags);
                    if (!completed) {
                        DisposHandle(record);
                        record = NULL;
                    }
                }
                else
                    *status = MemError();
            }
            if (completed && record) {
                C_AddResource(record, type, 0, NULL);
                *status = C_ResError();
                if (*status) {
                    DisposHandle(record);
                    record = NULL;
                }
                else {
                    C_WriteResource(record);
                    *status = C_ResError();
                }
            }
        }
        else if (save) {
            uint32 flags, extent;
            Byte* target = cfp_handle_data(US_TO_SYN68K(record), &extent, 1);
            if (!target || extent < sizeof flags)
                *status = resNotFound;
            else if ((completed = cfp_get(globals + translation_status_flags, &flags))) {
                const uint32 encoded = CL(flags);
                memcpy(target, &encoded, sizeof encoded);
                C_ChangedResource(record);
                *status = C_ResError();
                if (!*status) {
                    C_WriteResource(record);
                    *status = C_ResError();
                }
            }
        }
        if (completed && !*status && record && !save) {
            uint32 extent, flags;
            const Byte* bytes = cfp_handle_data(US_TO_SYN68K(record), &extent, 0);
            if (!bytes || extent < sizeof flags)
                *status = resNotFound;
            else {
                memcpy(&flags, bytes, sizeof flags);
                completed = cfp_write(globals + translation_status_flags, CL(flags));
            }
        }
        if (record)
            C_ReleaseResource(record);
    }
    OSErr closed;
    const bool released = translation_close_preferences(ref, globals, resource, &closed);
    C_UseResFile(previous);
    if (!*status && released)
        *status = closed;
    return completed && released;
}

static int carbon_translation_LoadStatusFromPreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("LoadStatusFromPreferences", 0xf94c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    OSErr status;
    return translation_globals(&ref, &globals) && translation_transfer_status(&ref, globals, false, &status) &&
           translation_result(call, status);
}

static int carbon_translation_SaveStatusToPreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("SaveStatusToPreferences", 0xfa78, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    OSErr status;
    return translation_globals(&ref, &globals) && translation_transfer_status(&ref, globals, true, &status) &&
           translation_result(call, status);
}

static int carbon_translation_GetTranslationManagerStatus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetTranslationManagerStatus", 0xf798, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, flags;
    if (!call->words[0])
        return translation_result(call, paramErr);
    return translation_globals(&ref, &globals) && cfp_get(globals + translation_status_flags, &flags) &&
           cfp_write(call->words[0], flags) && translation_result(call, noErr);
}

static int carbon_translation_SetTranslationManagerStatus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("SetTranslationManagerStatus", 0xf704, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, old_flags;
    OSErr status;
    const uint32 new_flags = call->words[0];
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + translation_status_flags, &old_flags))
        return 0;
    if ((old_flags ^ new_flags) & 1) {
        const uint32 changed = globals + translation_status_changed;
        if (!cfp_private(&ref, 0x10ef0, &changed, 1, NULL))
            return 0;
    }
    return cfp_write(globals + translation_status_flags, new_flags) &&
           translation_transfer_status(&ref, globals, true, &status) && translation_result(call, status);
}

static int carbon_translation_GetTranslatedDocsFolder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetTranslatedDocsFolder", 0x19cc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const bool create = (Byte)call->words[0] != 0;
    const uint32 volume = call->words[1], directory = call->words[2];
    if (!ROMlib_carbon_guest_memory(volume, 2, 1) || !ROMlib_carbon_guest_memory(directory, 4, 1))
        return translation_result(call, paramErr);

    _Alignas(8) uint32 parent = 0;
    uint32 status;
    const uint32 folder[] = {(int32)-32768, TICK("pref"), create, volume, US_TO_SYN68K(&parent)};
    if (!cfp_private(&ref, 0x10038, folder, NELEM(folder), &status))
        return 0;
    if ((OSErr)status)
        return translation_result(call, (OSErr)status);

    _Alignas(8) Str255 name = {0};
    const uint32 name_address = US_TO_SYN68K(name);
    const uint32 string[] = {name_address, (int32)-16552, 7};
    if (!cfp_private(&ref, 0x10050, string, NELEM(string), NULL))
        return 0;
    if (!name[0])
        return translation_result(call, resNotFound);

    _Alignas(8) Byte catalog[sizeof(CInfoPBRec)] = {0};
    const uint32 parameter = US_TO_SYN68K(catalog);
    uint16 volume_number;
    if (!toolbox_utils_read_half(volume, &volume_number) || !cfp_write(parameter + 0x12, name_address) ||
        !toolbox_utils_write_half(parameter + 0x16, volume_number) || !cfp_write(parameter + 0x30, CL(parent)) ||
        !cfp_private(&ref, 0x10548, &parameter, 1, &status))
        return 0;
    if ((OSErr)status == fnfErr) {
        if (!create)
            return translation_result(call, -120);
        memset(catalog, 0, sizeof catalog);
        if (!cfp_write(parameter + 0x12, name_address) || !toolbox_utils_write_half(parameter + 0x16, volume_number) ||
            !cfp_write(parameter + 0x30, CL(parent)) || !cfp_private(&ref, 0x106b0, &parameter, 1, &status))
            return 0;
    }
    else if (!(OSErr)status) {
        uint16 items;
        uint32 found;
        if (!toolbox_utils_read_half(parameter + 0x34, &items) || !cfp_get(parameter + 0x30, &found))
            return 0;
        const uint32 arguments[] = {(int16)volume_number, found};
        if (items && !cfp_private(&ref, 0x182c, arguments, NELEM(arguments), NULL))
            return 0;
    }
    uint32 found;
    return ((OSErr)status || (cfp_get(parameter + 0x30, &found) && cfp_write(directory, found))) &&
           translation_result(call, (OSErr)status);
}

enum { translation_app_choice_size = 10, translation_path_size = 58, translation_no_preference = -3032 };

static void translation_preference_name(Str255 name, const ROMlib_carbon_ppc_frame* call, bool path)
{
    const uint32 key[] = {CL(call->words[1]), CL(call->words[2]), CL(call->words[3])};
    name[0] = path ? 12 : 8;
    memcpy(name + 1, key, name[0]);
}

static OSErr translation_read_preference(ResType type, StringPtr name, bool path, void* output, Byte* flag)
{
    Handle record = C_Get1NamedResource(type, name);
    if (!record)
        return translation_no_preference;
    uint32 extent;
    const Byte* bytes = cfp_handle_data(US_TO_SYN68K(record), &extent, 0);
    const size_t required = path ? 2 + translation_path_size : translation_app_choice_size;
    if (!bytes || extent < required || bytes[0] != 0 || bytes[1] != (Byte)path) {
        C_RmveResource(record);
        if (C_ResError() == noErr)
            DisposHandle(record);
        return translation_no_preference;
    }
    memcpy(output, bytes + 2, path ? translation_path_size : sizeof(uint32));
    if (flag)
        *flag = bytes[9] & 1;
    return noErr;
}

static OSErr translation_write_preference(ResType type, StringPtr name, const Byte* data, Size size, bool path)
{
    Handle record = C_Get1NamedResource(type, name);
    const bool created = !record;
    if (created) {
        record = NewHandleClear(size);
        if (!record)
            return MemError();
    }
    else {
        SetHandleSize(record, size);
        if (MemError() != noErr)
            return MemError();
    }
    uint32 extent;
    Byte* bytes = cfp_handle_data(US_TO_SYN68K(record), &extent, 1);
    if (!bytes || extent < (uint32)size) {
        if (created)
            DisposHandle(record);
        return paramErr;
    }
    if (path)
        memcpy(bytes, data, size);
    else {
        memcpy(bytes, data, 6);
        bytes[9] = (bytes[9] & 0xfe) | data[9];
    }
    if (created) {
        const int16 id = C_Unique1ID(type);
        OSErr status = C_ResError();
        if (status == noErr) {
            C_AddResource(record, type, id, name);
            status = C_ResError();
        }
        if (status != noErr) {
            DisposHandle(record);
            return status;
        }
    }
    C_ChangedResource(record);
    return C_ResError();
}

static int translation_preference(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool path,
                                  bool write)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    Byte* output = NULL;
    Byte* flag = NULL;
    Byte data[2 + translation_path_size] = {0};
    const Size size = path ? sizeof data : translation_app_choice_size;
    if (write && path) {
        const Byte* source = ROMlib_carbon_guest_memory(call->words[4], translation_path_size, 0);
        if (!source)
            return translation_result(call, paramErr);
        data[1] = 1;
        memcpy(data + 2, source, translation_path_size);
    }
    else if (write) {
        const uint32 creator = CL(call->words[3]);
        memcpy(data + 2, &creator, sizeof creator);
        data[9] = (Byte)call->words[4] != 0;
    }
    else {
        output =
            ROMlib_carbon_guest_memory(call->words[path ? 4 : 3], path ? translation_path_size : sizeof(uint32), 1);
        if (!path)
            flag = ROMlib_carbon_guest_memory(call->words[4], 1, 1);
        if (!output || (!path && !flag))
            return translation_result(call, paramErr);
    }

    Str255 name;
    translation_preference_name(name, call, path);
    const ResType type = path ? TICK("prat") : TICK("prfa");
    const int16 saved = C_CurResFile();
    C_UseResFile((int16)call->words[0]);
    OSErr status = C_ResError();
    if (status == noErr)
        status = write ? translation_write_preference(type, name, data, size, path)
                       : translation_read_preference(type, name, path, output, flag);
    C_UseResFile(saved);
    return translation_result(call, status);
}

static int carbon_translation_GetPrefAppToOpenDoc(ROMlib_carbon_ppc_frame* call)
{
    return translation_preference(call, "GetPrefAppToOpenDoc", 0xf00c, false, false);
}

static int carbon_translation_SetPrefAppToOpenDoc(ROMlib_carbon_ppc_frame* call)
{
    return translation_preference(call, "SetPrefAppToOpenDoc", 0xf148, false, true);
}

static int carbon_translation_GetPrefTranslationPathForAppToOpenDoc(ROMlib_carbon_ppc_frame* call)
{
    return translation_preference(call, "GetPrefTranslationPathForAppToOpenDoc", 0xf310, true, false);
}

static int carbon_translation_SetPrefTranslationPathForAppToOpenDoc(ROMlib_carbon_ppc_frame* call)
{
    return translation_preference(call, "SetPrefTranslationPathForAppToOpenDoc", 0xf4cc, true, true);
}

static int carbon_translation_ResetTranslationManagerPreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ResetTranslationManagerPreferences", 0xfba4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    int16 resource;
    const int16 saved = C_CurResFile();
    if (!translation_globals(&ref, &globals) || !translation_open_preferences(&ref, globals, &resource))
        return 0;
    if (resource == -1)
        return translation_result(call, -36);

    C_UseResFile(resource);
    OSErr status = C_ResError();
    const ResType types[] = {TICK("prfa"), TICK("prat")};
    for (size_t i = 0; i < NELEM(types) && status == noErr; ++i) {
        int16 count = C_Count1Resources(types[i]);
        for (; count > 0 && status == noErr; --count) {
            Handle record = C_Get1IndResource(types[i], count);
            if (record) {
                C_RmveResource(record);
                status = C_ResError();
                if (status == noErr)
                    DisposHandle(record);
            }
            else
                status = C_ResError();
        }
    }
    if (status == noErr) {
        C_UpdateResFile(resource);
        status = C_ResError();
    }
    OSErr closed;
    const bool released = translation_close_preferences(&ref, globals, resource, &closed);
    C_UseResFile(saved);
    return released && translation_result(call, status ? status : closed);
}

static bool translation_progress_item(const ROMlib_carbon_reference* ref, uint32 dialog, uint16* type, Rect* bounds)
{
    _Alignas(8) uint32 item = 0;
    const uint32 arguments[] = {dialog, 4, US_TO_SYN68K(type), US_TO_SYN68K(&item), US_TO_SYN68K(bounds)};
    return cfp_private(ref, 0x107a0, arguments, NELEM(arguments), NULL);
}

static int carbon_translation_DisposeTranslationProgressDialog(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("DisposeTranslationProgressDialog", 0xac90, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 dialog = call->words[0];
    if (!dialog)
        return translation_result(call, noErr);
    const Byte* loaded = ROMlib_carbon_guest_memory(dialog + 0xe4, 1, 0);
    uint32 picture, buffer, text, frames[4] = {0};
    if (!loaded || !cfp_get(dialog + 0xc8, &picture) || !cfp_get(dialog + 0xcc, &buffer) ||
        !cfp_get(dialog + 0xd0, &text))
        return 0;
    if (*loaded) {
        for (size_t i = 0; i < NELEM(frames); ++i)
            if (!cfp_get(dialog + 0xe8 + 4 * (uint32)i, &frames[i]))
                return 0;
    }
    _Alignas(8) uint16 type = 0;
    _Alignas(8) Rect bounds = {0};
    if (!translation_progress_item(&ref, dialog, &type, &bounds))
        return 0;

    for (size_t i = 0; i < NELEM(frames); ++i)
        if (frames[i] && !cfp_private(&ref, 0x10188, &frames[i], 1, NULL))
            return 0;
    const uint32 routine = (int16)CW(type);
    return (!picture || cfp_private(&ref, 0x10890, &picture, 1, NULL)) &&
           (!buffer || cfp_private(&ref, 0x10260, &buffer, 1, NULL)) &&
           (!text || cfp_private(&ref, 0x10260, &text, 1, NULL)) &&
           (!routine || cfp_private(&ref, 0x108a8, &routine, 1, NULL)) &&
           cfp_private(&ref, 0x108c0, &dialog, 1, NULL) && translation_result(call, noErr);
}

static int carbon_translation_UpdateTranslationProgress(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("UpdateTranslationProgress", 0xadb8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 dialog = call->words[0], cancelled = call->words[2];
    if (!dialog || !translation_write_byte(cancelled, 0))
        return translation_result(call, paramErr);

    const THz saved = GetZone();
    SetZone(SystemZone());
    const uint32 draw[] = {dialog, (int16)call->words[1]}, events[] = {dialog, cancelled};
    const bool completed =
        cfp_private(&ref, 0xa9cc, draw, NELEM(draw), NULL) && cfp_private(&ref, 0xabc8, events, NELEM(events), NULL);
    SetZone(saved);
    return completed && translation_result(call, noErr);
}

static int carbon_translation_ProgressUpdateProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ProgressUpdateProc", 0xa300, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 arguments[] = {call->words[0], (int16)call->words[1]};
    return cfp_private(&ref, arguments[1] == 4 ? 0xa1e4 : 0xa164, arguments, NELEM(arguments), NULL) &&
           translation_result(call, noErr);
}

static int carbon_translation_SetTranslationAdvertisement(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("SetTranslationAdvertisement", 0xae8c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 dialog = call->words[0], picture = call->words[1];
    uint32 mode;
    if (!dialog)
        return translation_result(call, paramErr);
    if (!cfp_get(dialog + 0xaa, &mode))
        return 0;
    if (mode != 0 && mode != 2)
        return translation_result(call, noErr);

    const THz saved_zone = GetZone();
    SetZone(SystemZone());
    bool completed = true;
    if (picture || mode == 2)
        completed = cfp_private(&ref, 0x10c98, &picture, 1, NULL) && cfp_write(dialog + 0xc8, picture);
    if (completed && mode == 0)
        completed = cfp_write(dialog + 0xaa, picture ? 2 : 1) && cfp_private(&ref, 0xa86c, &dialog, 1, NULL);
    else if (completed) {
        _Alignas(8) uint32 previous = 0;
        _Alignas(8) uint16 type = 0;
        _Alignas(8) Rect bounds = {0};
        const uint32 saved_port = US_TO_SYN68K(&previous);
        const uint32 rectangle = US_TO_SYN68K(&bounds);
        completed = cfp_private(&ref, 0x10758, &saved_port, 1, NULL);
        if (completed && cfp_private(&ref, 0x10770, &dialog, 1, NULL)) {
            completed = translation_progress_item(&ref, dialog, &type, &bounds) &&
                        cfp_private(&ref, 0x10848, &rectangle, 1, NULL);
            const uint32 port = CL(previous);
            completed = cfp_private(&ref, 0x10770, &port, 1, NULL) && completed;
        }
        else
            completed = false;
    }
    SetZone(saved_zone);
    return completed && translation_result(call, noErr);
}

static int carbon_translation_SpinC3POCursor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("SpinC3POCursor", 0xa07c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, handle;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 0x3c, &handle))
        return 0;
    if (handle) {
        uint32 extent;
        const Byte* animation = cfp_handle_data(handle, &extent, 0);
        if (!animation || extent < 4)
            return 0;
        const uint32 address = US_TO_SYN68K(animation);
        uint16 count, frame_index;
        uint32 cursor_frame, cursor;
        if (!toolbox_utils_read_half(address, &count) || !toolbox_utils_read_half(address + 2, &frame_index) ||
            frame_index >= count || (uint32)(frame_index + 2) * 4 > extent ||
            !cfp_get(address + 4 + 4 * frame_index, &cursor_frame) || !cursor_frame ||
            !cfp_get(cursor_frame, &cursor) || !cursor)
            return 0;
        if (!toolbox_utils_write_half(address + 2, frame_index + 1 == count ? 0 : frame_index + 1) ||
            !cfp_private(&ref, 0x10398, &cursor, 1, NULL))
            return 0;
    }
    return translation_result(call, noErr);
}

static int carbon_translation_FlushTranslatedEditionFormat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("FlushTranslatedEditionFormat", 0xbc3c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, edition;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 8, &edition))
        return 0;
    if (edition == call->words[0]) {
        uint32 data;
        if (!cfp_get(globals + 0x10, &data) || (data && !cfp_private(&ref, 0x10260, &data, 1, NULL)) ||
            !cfp_write(globals + 0x10, 0) || !cfp_write(globals + 0xc, 0) || !cfp_write(globals + 8, 0))
            return 0;
    }
    return translation_result(call, noErr);
}

static int translation_desktop_marker(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool write)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 desktop = (int16)call->words[0];
    uint32 supported;
    if (!cfp_private(&ref, 0x6300, &desktop, 1, &supported))
        return 0;
    if (!(Byte)supported)
        return translation_result(call, noErr);

    _Alignas(8) uint16 marker = write ? CW(2) : 0;
    _Alignas(8) Byte request[0x74] = {0};
    const uint32 address = US_TO_SYN68K(request);
    uint32 status;
    const uint32 kind = TICK("atco");
    if (!toolbox_utils_write_half(address + 0x18, (uint16)desktop) ||
        !cfp_write(address + 0x20, US_TO_SYN68K(&marker)) || !cfp_write(address + 0x24, sizeof marker) ||
        !translation_write_byte(address + 0x2d, 0xfe) || !cfp_write(address + 0x34, kind) ||
        !cfp_write(address + 0x38, kind) || !cfp_private(&ref, write ? 0x105f0 : 0x105d8, &address, 1, &status))
        return 0;
    if (!(OSErr)status) {
        if (write && !cfp_private(&ref, 0x10f50, &address, 1, NULL))
            return 0;
        if (!write && CW(marker) != 2)
            status = (uint32)-5012;
    }
    return translation_result(call, (OSErr)status);
}

static int carbon_translation_LeaveOurMarkOnTheTree(ROMlib_carbon_ppc_frame* call)
{
    return translation_desktop_marker(call, "LeaveOurMarkOnTheTree", 0x66f8, true);
}

static int carbon_translation_WeveBeenToThisTreeBefore(ROMlib_carbon_ppc_frame* call)
{
    return translation_desktop_marker(call, "WeveBeenToThisTreeBefore", 0x67d4, false);
}

static int carbon_translation_InsertCitations(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("InsertCitations", 0x4e9c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[4];
    Handle target = ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_Ptr), 0);
    uint32 extent;
    const Byte* old = cfp_handle_data(address, &extent, 0);
    if (!target || !old || !extent || old[0] >= extent)
        return translation_result(call, paramErr);
    const Size length = 1 + old[0];
    SetHandleSize(target, length);
    if (MemError() != noErr)
        return translation_result(call, MemError());
    _Alignas(8)
        const uint32 strings[] = {CL(call->words[0]), CL(call->words[1]), CL(call->words[2]), CL(call->words[3])};
    const uint32 arguments[] = {address, NELEM(strings), US_TO_SYN68K(strings)};
    uint32 status;
    return cfp_private(&ref, 0x4e24, arguments, NELEM(arguments), &status) && translation_result(call, status);
}

static bool translation_refresh_components(const ROMlib_carbon_reference* ref, uint32 globals)
{
    uint32 current, seed;
    return cfp_get(globals + 0x30, &current) && cfp_private(ref, 0x10518, NULL, 0, &seed) &&
           (current == seed || cfp_private(ref, 0xf78, NULL, 0, NULL));
}

static int carbon_translation_GetOpenableTypeList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetOpenableTypeList", 0x4488, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    enum { type_capacity = 64 };

    const uint32 list = call->words[6], timestamp = call->words[5], creator = call->words[4];
    if (!ROMlib_carbon_guest_memory(list, type_capacity * 4, 1) || !ROMlib_carbon_guest_memory(timestamp, 4, 1))
        return translation_result(call, paramErr);
    uint32 globals;
    if (!translation_globals(&ref, &globals) || !translation_refresh_components(&ref, globals))
        return 0;
    _Alignas(8) Byte file[0x4e] = {0};
    const uint32 spec = US_TO_SYN68K(file);
    const uint32 location[] = {(int16)call->words[0], call->words[1], call->words[2], spec};
    uint32 status;
    if (!cfp_private(&ref, 0x10908, location, NELEM(location), &status))
        return 0;
    if (!(OSErr)status) {
        bool complete;
        if (creator == TICK("tran")) {
            if (!cfp_write(spec + 0x46, call->words[3]) || !cfp_write(spec + 0x4a, creator))
                return 0;
            _Alignas(8) Byte component[0x3c] = {0};
            const uint32 path = US_TO_SYN68K(component);
            const uint32 find[] = {spec, path};
            uint32 lookup;
            if (!cfp_private(&ref, 0x27bc, find, NELEM(find), &lookup))
                return 0;
            const uint32 output[] = {path, list};
            complete = (OSErr)lookup ? cfp_write(list, 0) : cfp_private(&ref, 0xd9e4, output, NELEM(output), NULL);
        }
        else {
            uint16 volume;
            uint32 flags;
            if (!toolbox_utils_read_half(spec, &volume) || !cfp_get(globals + translation_status_flags, &flags))
                return 0;
            const uint32 output[] = {(int16)volume, creator, list};
            complete = cfp_private(&ref, 0x5e68, output, NELEM(output), NULL);
            if (complete && (flags & 1)) {
                uint32 present;
                if (!cfp_private(&ref, 0xdbd8, &list, 1, &present) || (int16)present < 0 ||
                    (int16)present > type_capacity)
                    return 0;
                const uint16 count = (uint16)present;
                _Alignas(8) uint16 room = CW(type_capacity - count);
                const uint32 extend[] = {list, count, list + 4 * count, US_TO_SYN68K(&room)};
                if (!cfp_private(&ref, 0xeaf8, extend, NELEM(extend), NULL))
                    return 0;
                const uint32 filled = count + CW(room);
                complete = filled >= type_capacity || cfp_write(list + filled * 4, 0);
            }
        }
        uint32 change;
        if (!complete || !cfp_get(globals + translation_status_changed, &change) || !cfp_write(timestamp, change))
            return 0;
    }
    return cfp_private(&ref, 0x10878, NULL, 0, NULL) && translation_result(call, (OSErr)status);
}

static bool translation_format_label(const ROMlib_carbon_reference* ref, const FSSpec* file, const uint32* format,
                                     Str63 label)
{
    const uint32 address = US_TO_SYN68K(label);
    const uint32 lookup[] = {(int16)CW(file->vRefNum), CL(format[0]), CL(format[4]), address};
    uint32 status;
    if (!cfp_private(ref, 0x53bc, lookup, NELEM(lookup), &status))
        return false;
    if (!(OSErr)status)
        return true;
    const uint32 fallback[] = {address, (int32)-16552, 5};
    return cfp_private(ref, 0x10050, fallback, NELEM(fallback), NULL);
}

static bool translation_convert_files(const ROMlib_carbon_reference* ref, const FSSpec* source, FSSpec* destination,
                                      const uint32* path, OSErr* result)
{
    uint32 globals, cursor_handle, cursor;
    const uint32 wait_cursor = 4;
    if (!translation_globals(ref, &globals) || !cfp_private(ref, 0x106f8, &wait_cursor, 1, &cursor_handle))
        return false;
    if (cursor_handle && (!cfp_get(cursor_handle, &cursor) || !cfp_private(ref, 0x10398, &cursor, 1, NULL)))
        return false;

    _Alignas(8) Str63 source_label = {0}, destination_label = {0};
    const uint32 source_address = US_TO_SYN68K(source), destination_address = US_TO_SYN68K(destination);
    bool completed = translation_refresh_components(ref, globals) &&
                     translation_format_label(ref, source, path + 2, source_label) &&
                     translation_format_label(ref, destination, path + 7, destination_label);
    if (completed) {
        const OSType creator = CL(path[11]), type = CL(path[10]);
        if (CL(path[9]) & 1) {
            C_FSpCreateResFile(destination, creator, type, -1);
            *result = C_ResError();
        }
        else
            *result = C_FSpCreate(destination, creator, type, -1);
        if (!*result) {
            _Alignas(8) uint32 dialog = 0;
            const uint32 initialize[] = {(int32)-16554, US_TO_SYN68K(&dialog), source_address + 6,
                                         US_TO_SYN68K(source_label), US_TO_SYN68K(destination_label)};
            uint32 status = 0, component = 0;
            completed = cfp_private(ref, 0xa504, initialize, NELEM(initialize), &status);
            *result = (OSErr)status;
            if (completed && !*result) {
                const uint32 component_record = CL(path[1]);
                completed = component_record && cfp_get(component_record + 4, &component) &&
                            cfp_private(ref, 0x10878, NULL, 0, NULL);
                const uint32 arguments[] = {component,   CL(dialog),          source_address, CL(path[2]),
                                            CL(path[3]), destination_address, CL(path[7]),    CL(path[8])};
                if (completed) {
                    completed = cfp_private(ref, 0x550, arguments, NELEM(arguments), &status);
                    *result = (OSErr)status;
                }
            }
            if (*result || !completed)
                C_FSpDelete(destination);
        }
    }
    return cfp_private(ref, 0x10878, NULL, 0, NULL) && completed;
}

static int carbon_translation_TranslateMultipleFiles(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("TranslateMultipleFiles", 0x1d04, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const FSSpec* source = ROMlib_carbon_guest_memory(call->words[0], sizeof(FSSpec), 0);
    FSSpec* destination = ROMlib_carbon_guest_memory(call->words[1], sizeof(FSSpec), 1);
    const uint32* path = ROMlib_carbon_guest_memory(call->words[2], 12 * sizeof(uint32), 0);
    if (!source || !destination || !path)
        return translation_result(call, paramErr);
    _Alignas(8) uint32 path_copy[12];
    memcpy(path_copy, path, sizeof path_copy);
    OSErr status = noErr;
    return translation_convert_files(&ref, source, destination, path_copy, &status) && translation_result(call, status);
}

static int carbon_translation_ImplicitTranslateFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ImplicitTranslateFile", 0x1b38, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const FSSpec* source = ROMlib_carbon_guest_memory(call->words[0], sizeof(FSSpec), 0);
    const uint32* path = ROMlib_carbon_guest_memory(call->words[1], 12 * sizeof(uint32), 0);
    FSSpec* destination = ROMlib_carbon_guest_memory(call->words[3], sizeof(FSSpec), 1);
    const uint32 destination_address = call->words[3];
    if (!source || !path || !destination || source->name[0] >= sizeof source->name || source == destination)
        return translation_result(call, paramErr);

    ROMlib_carbon_ppc_frame find = *call;
    find.words[0] = 1;
    find.words[1] = destination_address;
    find.words[2] = destination_address + 2;
    if (!carbon_translation_GetTranslatedDocsFolder(&find))
        return 0;
    if ((OSErr)find.words[0])
        return translation_result(call, (OSErr)find.words[0]);
    memcpy(destination->name, source->name, source->name[0] + 1);

    uint32 prepared;
    if (!cfp_private(&ref, 0x1678, &destination_address, 1, &prepared))
        return 0;
    if ((OSErr)prepared)
        return translation_result(call, (OSErr)prepared);

    _Alignas(8) uint32 path_copy[12];
    memcpy(path_copy, path, sizeof path_copy);
    OSErr status = noErr;
    if (!translation_convert_files(&ref, source, destination, path_copy, &status))
        return 0;
    if (status)
        return translation_result(call, status);

    _Alignas(8) Byte catalog[sizeof(CInfoPBRec)] = {0};
    const uint32 parameter = US_TO_SYN68K(catalog);
    const uint32 parent = CL(destination->parID);
    uint32 catalog_status;
    if (!cfp_write(parameter + 0x12, destination_address + 6) ||
        !toolbox_utils_write_half(parameter + 0x16, CW(destination->vRefNum)) || !cfp_write(parameter + 0x30, parent) ||
        !cfp_private(&ref, 0x10548, &parameter, 1, &catalog_status))
        return 0;
    if (!(OSErr)catalog_status) {
        uint16 flags;
        uint32 modified;
        if (!toolbox_utils_read_half(parameter + 0x28, &flags) || !cfp_get(parameter + 0x4c, &modified) ||
            !toolbox_utils_write_half(parameter + 0x28, flags | ((Byte)call->words[2] ? 0x800 : 0)) ||
            !cfp_write(parameter + 0x48, modified) || !cfp_write(parameter + 0x30, parent) ||
            !cfp_private(&ref, 0x10698, &parameter, 1, NULL))
            return 0;
    }
    return translation_result(call, noErr);
}

static int carbon_translation_RestrictTranslationApplications(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("RestrictTranslationApplications", 0x5fc8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, previous;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 0x4e, &previous))
        return 0;

    Handle list = NULL;
    const uint32 requested = call->words[0];
    if (requested) {
        uint32 extent;
        if (!cfp_handle_data(requested, &extent, 0) || extent > INT32_MAX - 4)
            return translation_result(call, paramErr);
        list = NewHandleSys(extent + 4);
        if (!list)
            return translation_result(call, MemError());
        uint32 verified, capacity;
        const Byte* source = cfp_handle_data(requested, &verified, 0);
        Byte* target = cfp_handle_data(US_TO_SYN68K(list), &capacity, 1);
        if (!source || verified != extent || !target || capacity < extent + 4) {
            DisposHandle(list);
            return 0;
        }
        memcpy(target, source, extent);
        memset(target + extent, 0, 4);
    }
    if (previous && !cfp_private(&ref, 0x10260, &previous, 1, NULL)) {
        if (list)
            DisposHandle(list);
        return 0;
    }
    return cfp_write(globals + 0x4e, list ? US_TO_SYN68K(list) : 0) && translation_result(call, noErr);
}

static bool translation_execute(const ROMlib_carbon_reference* ref, uint32 globals, uint32 original_source,
                                uint32 original_destination, OSErr* result)
{
    _Alignas(8) Byte source[0x46], destination[0x4e], prepared[0x48], path[0x3c] = {0};
    void* input = original_source ? ROMlib_carbon_guest_memory(original_source, sizeof source, 0) : NULL;
    const void* output = ROMlib_carbon_guest_memory(original_destination, sizeof(FSSpec), 0);
    if (!output || (original_source && !input)) {
        *result = paramErr;
        return true;
    }
    if (input)
        memcpy(source, input, sizeof source);
    memset(destination, 0, sizeof destination);
    memcpy(destination, output, sizeof(FSSpec));
    const uint32 src = US_TO_SYN68K(source), dst = US_TO_SYN68K(destination), translated_path = US_TO_SYN68K(path);
    uint32 status;
    if ((input && !cfp_private(ref, 0x1ee8, &src, 1, NULL)) || !cfp_private(ref, 0x1ee8, &dst, 1, &status))
        return false;
    *result = (OSErr)status;
    if (*result)
        return true;
    const uint32 identify[] = {original_destination, translated_path};
    if (!cfp_private(ref, 0x27bc, identify, NELEM(identify), &status))
        return false;
    const bool direct = !(OSErr)status;
    Ptr work = NewPtr(0xe800);
    if (!work) {
        *result = MemError();
        return true;
    }
    bool completed;
    const uint32 prepared_address = US_TO_SYN68K(prepared);
    const uint32 work_address = US_TO_SYN68K(work);
    if (input && direct) {
        const uint32 arguments[] = {src, translated_path, prepared_address, 1};
        completed = cfp_private(ref, 0x2a98, arguments, NELEM(arguments), &status);
        if (completed)
            *result = (OSErr)status;
    }
    else {
        const uint32 candidates[] = {0x400, work_address};
        uint32 count;
        completed = cfp_private(ref, 0xd858, candidates, NELEM(candidates), &count);
        if (completed && !(uint16)count)
            *result = 5;
        else if (completed) {
            int16 preference_file;
            completed = translation_open_preferences(ref, globals, &preference_file);
            if (completed && preference_file == -1)
                *result = -36;
            else if (completed) {
                const uint32 choose[] = {0, dst,           preference_file, direct, 0,
                                         0, (uint16)count, work_address,    0,      translated_path};
                completed = cfp_private(ref, 0x99e0, choose, NELEM(choose), &status);
                if (completed && !(OSErr)status) {
                    const uint32 launch[] = {original_destination, translated_path};
                    completed = cfp_private(ref, 0x2908, launch, NELEM(launch), &status);
                }
                if (completed)
                    *result = (OSErr)status;
                OSErr closed;
                completed = translation_close_preferences(ref, globals, preference_file, &closed) && completed;
            }
        }
    }
    DisposPtr(work);
    return completed;
}

static int carbon_translation_ExecuteTranslation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ExecuteTranslation", 0x4740, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    if (!translation_globals(&ref, &globals))
        return 0;
    const int16 resource_map = C_CurResFile();
    const THz saved_zone = GetZone();
    SetZone(SystemZone());
    OSErr status = noErr;
    const bool completed = translation_execute(&ref, globals, call->words[0], call->words[1], &status);
    SetZone(saved_zone);
    C_UseResFile(resource_map);
    return completed && translation_result(call, status);
}

static bool translation_replace_cache(const ROMlib_carbon_reference* ref, uint32 owner, uint32 format, uint32 handle)
{
    uint32 globals, old;
    if (!translation_globals(ref, &globals) || !cfp_get(globals + 0x10, &old) ||
        !cfp_private(ref, 0x104e8, &handle, 1, NULL))
        return false;
    return (old == handle || !old || cfp_private(ref, 0x10260, &old, 1, NULL)) && cfp_write(globals + 8, owner) &&
           cfp_write(globals + 0xc, format) && cfp_write(globals + 0x10, handle);
}

static int carbon_translation_ReadTranslatedEditionFormat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("ReadTranslatedEditionFormat", 0xba10, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 type = call->words[2];
    const uint32 owner = call->words[3];
    const uint32 location = call->words[4], output = call->words[5], length = call->words[6];
    uint32 requested, status;
    if (location > INT32_MAX || !cfp_get(length, &requested) || requested > INT32_MAX ||
        (output && !ROMlib_carbon_guest_memory(output, requested ? requested : 1, 1)))
        return translation_result(call, paramErr);
    const uint32 read[] = {type, owner, location, output, length};
    if (!cfp_private(&ref, 0xaffc, read, NELEM(read), &status))
        return 0;
    if (!(OSErr)status)
        return translation_result(call, noErr);
    Handle temporary = NewHandleSys(100);
    if (!temporary)
        return translation_result(call, MemError());

    const uint32 format = type == TICK("styl") ? TICK("stxt") : type;
    _Alignas(8) Byte converter[32];
    memcpy(converter, (const Byte*)ref.toc + 0x6fc, sizeof converter);
    _Alignas(8) uint32 edition[] = {CL(call->words[0]), CL(call->words[1]), CL(owner)};
    const uint32 handle = US_TO_SYN68K(temporary);
    const uint32 translate[] = {US_TO_SYN68K(converter), US_TO_SYN68K(edition), format, handle, (int32)-16555};
    bool completed = cfp_private(&ref, 0xc01c, translate, NELEM(translate), &status);
    if (completed && !(OSErr)status) {
        if (type == TICK("fmts")) {
            uint32 extent = 0;
            const Byte* bytes = cfp_handle_data(handle, &extent, 0);
            const uint32 remaining = extent > location ? extent - location : 0;
            const uint32 count = remaining < requested ? remaining : requested;
            void* target = output && count ? ROMlib_carbon_guest_memory(output, count, 1) : NULL;
            completed = bytes && (!output || !count || target) && cfp_write(length, count);
            if (completed && target)
                memcpy(target, bytes + location, count);
        }
        else {
            completed = translation_replace_cache(&ref, owner, format, handle);
            if (completed) {
                temporary = NULL;
                completed = cfp_private(&ref, 0xaffc, read, NELEM(read), &status);
            }
        }
    }
    if (temporary)
        DisposHandle(temporary);
    return completed && translation_result(call, (OSErr)status);
}

static int carbon_translation_GetTranslationPaths(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetTranslationPaths", 0xcc1c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 file = call->words[0], native_types = call->words[1];
    const uint32 paths = call->words[3];
    const unsigned capacity = (uint16)call->words[2];
    if ((capacity && !paths) || (file && !ROMlib_carbon_guest_memory(file, 0x4e, 0)))
        return translation_result(call, 0);

    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 source = 0, target = 0, worker;
    if (!cfp_get(toc + (native_types ? (file ? 0x30c : 0x318) : (file ? 0x310 : 0x31c)), &worker))
        return 0;
    const uint32 target_arguments[] = {worker, 0x3fd0, 1};
    if (file) {
        if (!cfp_get(toc + 0x314, &worker))
            return 0;
        const uint32 source_arguments[] = {worker, 0x3d0, 1};
        if (!cfp_private(&ref, 0x107b8, source_arguments, NELEM(source_arguments), &source))
            return 0;
        if (!source)
            return translation_result(call, 0);
    }

    _Alignas(8) uint32 request[6] = {CL(file), 0, CL(native_types), CL(paths), CL(paths), CL(capacity)};
    bool completed = cfp_private(&ref, 0x107b8, target_arguments, NELEM(target_arguments), &target);
    if (completed && target) {
        const uint32 arguments[] = {source, target, US_TO_SYN68K(request)};
        completed = cfp_private(&ref, 0xe018, arguments, NELEM(arguments), NULL);
        completed = cfp_private(&ref, 0x108a8, &target, 1, NULL) && completed;
    }
    if (source)
        completed = cfp_private(&ref, 0x108a8, &source, 1, NULL) && completed;
    return completed && translation_result(call, CL(request[5]) >> 16);
}

static bool translation_refresh_file_preference(const ROMlib_carbon_reference* ref, uint32 globals, uint32 spec,
                                                uint32 type, uint32 creator, int16 file, OSErr* status)
{
    Ptr buffer = NewPtr(0x7400);
    if (!buffer) {
        *status = MemError();
        return true;
    }
    const uint32 candidates = US_TO_SYN68K(buffer);
    const uint32 paths[] = {spec, 0, 0, 0x200, candidates};
    uint32 count;
    bool completed = cfp_private(ref, 0xcd78, paths, NELEM(paths), &count);
    if (completed && (uint16)count == 0)
        *status = -3030;
    else if (completed) {
        _Alignas(8) uint32 selected_creator = 0;
        _Alignas(8) Byte selected_path[translation_path_size] = {0};
        _Alignas(8) Byte flag = 0;
        uint32 result;
        const uint32 creator_address = US_TO_SYN68K(&selected_creator), flag_address = US_TO_SYN68K(&flag);
        const uint32 path_address = US_TO_SYN68K(selected_path);
        const uint32 read_application[] = {file, type, creator, creator_address, flag_address};
        completed = cfp_native_frame(carbon_translation_GetPrefAppToOpenDoc, read_application, NELEM(read_application),
                                     &result);
        if (completed && !(OSErr)result) {
            const uint32 read_path[] = {file, type, creator, CL(selected_creator), path_address};
            completed = cfp_native_frame(carbon_translation_GetPrefTranslationPathForAppToOpenDoc, read_path,
                                         NELEM(read_path), &result);
        }
        if (completed && !(OSErr)result)
            *status = -3099;
        else if (completed) {
            Byte* active = ROMlib_carbon_guest_memory(globals + 0x52, 1, 1);
            if (!active)
                completed = false;
            else {
                const Byte saved = *active;
                *active = 1;
                const uint32 choose[] = {spec, UINT32_MAX,    file,       0, flag,
                                         0,    (uint16)count, candidates, 0, path_address};
                completed = cfp_private(ref, 0x99e0, choose, NELEM(choose), &result);
                *active = saved;
                if (completed) {
                    *status = (OSErr)result;
                    if (!*status) {
                        uint32 application;
                        memcpy(&application, selected_path, sizeof application);
                        const uint32 write_application[] = {file, type, creator, CL(application), flag};
                        const uint32 write_path[] = {file, type, creator, CL(application), path_address};
                        completed = cfp_native_frame(carbon_translation_SetPrefAppToOpenDoc, write_application,
                                                     NELEM(write_application), &result);
                        if (completed && !(OSErr)result)
                            completed = cfp_native_frame(carbon_translation_SetPrefTranslationPathForAppToOpenDoc,
                                                         write_path, NELEM(write_path), &result);
                        if (completed)
                            *status = (OSErr)result;
                    }
                }
            }
        }
    }
    DisposPtr(buffer);
    return completed;
}

static int carbon_translation_SetTranslationPrefGivenFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("SetTranslationPrefGivenFile", 0x4abc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const FSSpec* spec = ROMlib_carbon_guest_memory(call->words[0], sizeof(FSSpec), 0);
    if (!spec)
        return translation_result(call, paramErr);
    _Alignas(8) FInfo finder;
    OSErr status = C_FSpGetFInfo((FSSpec*)spec, &finder);
    if (status)
        return translation_result(call, status);
    _Alignas(8) Byte file_data[0x4e];
    memcpy(file_data, spec, sizeof *spec);
    const uint32 file_spec = US_TO_SYN68K(file_data);
    const uint32 type = CL(finder.fdType), creator = CL(finder.fdCreator);
    uint32 globals;
    if (!translation_globals(&ref, &globals) || !cfp_write(file_spec + 0x46, type) ||
        !cfp_write(file_spec + 0x4a, creator))
        return 0;

    const THz saved = GetZone();
    SetZone(SystemZone());
    int16 preferences;
    bool completed = translation_open_preferences(&ref, globals, &preferences);
    if (completed && preferences == -1)
        status = -3030;
    else if (completed) {
        completed = translation_refresh_file_preference(&ref, globals, file_spec, type, creator, preferences, &status);
        OSErr closed;
        completed = translation_close_preferences(&ref, globals, preferences, &closed) && completed;
        if (completed && !status)
            status = closed;
    }
    SetZone(saved);
    return cfp_private(&ref, 0x10878, NULL, 0, NULL) && completed && translation_result(call, status);
}

static int carbon_translation_GetScrapNeedsTranslation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("GetScrapNeedsTranslation", 0xb4f0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 requested = call->words[1], provided = call->words[0], length = call->words[2];
    const uint32 work[] = {requested, UINT32_MAX, provided, length};
    uint32 status;
    if (!ROMlib_carbon_guest_memory(length, 4, 1))
        return translation_result(call, paramErr);
    if (!cfp_private(&ref, 0xb170, work, NELEM(work), &status))
        return 0;
    if (!(OSErr)status)
        return translation_result(call, noErr);

    const bool style = requested == TICK("styl");
    const uint32 format = style ? TICK("stxt") : requested;
    Handle owned = NULL;
    uint32 handle = provided;
    if (style || !provided) {
        owned = NewHandleSys(100);
        if (!owned)
            return translation_result(call, -102);
        handle = US_TO_SYN68K(owned);
    }

    _Alignas(8) Byte converter[32];
    memcpy(converter, (const Byte*)ref.toc + 0x6dc, sizeof converter);
    const uint32 translate[] = {US_TO_SYN68K(converter), call->words[3], format, handle, (int32)-16555};
    bool completed = cfp_private(&ref, 0xc01c, translate, NELEM(translate), &status);
    if (completed && !(OSErr)status) {
        uint32 bytes = 0;
        const Byte* data = cfp_handle_data(handle, &bytes, 0);
        uint32 used = bytes;
        if (style) {
            uint16 styles;
            if (!data || bytes < 2 || !toolbox_utils_read_half(US_TO_SYN68K(data), &styles) ||
                2u + 20u * styles > bytes)
                status = (uint32)-102;
            else
                used = 2u + 20u * styles;
        }
        if (!(OSErr)status) {
            uint16 scrap_count;
            completed = data && cfp_write(length, used) && toolbox_utils_read_half(0x968, &scrap_count) &&
                        cfp_private(&ref, 0x10008, &handle, 1, NULL);
            if (completed) {
                uint32 address;
                completed = cfp_get(handle, &address) && address;
                const uint32 insert[] = {used, requested, address};
                completed = completed && cfp_private(&ref, 0x110b8, insert, NELEM(insert), &status);
                const bool restored = toolbox_utils_write_half(0x968, scrap_count);
                const bool unlocked = cfp_private(&ref, 0x10020, &handle, 1, NULL);
                completed = restored && unlocked && completed;
                if (completed && ((OSErr)status || style) && owned) {
                    completed = translation_replace_cache(&ref, UINT32_MAX, format, handle);
                    if (completed) {
                        owned = NULL;
                        completed = cfp_private(&ref, 0xb170, work, NELEM(work), &status);
                    }
                }
            }
        }
    }
    if (owned)
        DisposHandle(owned);
    return completed && translation_result(call, (OSErr)status ? -102 : noErr);
}

static int carbon_translation_PreflightPaulIconInstall(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("PreflightPaulIconInstall", 0x5d54, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 desktop = call->words[0];
    uint16 refnum;
    uint32 creator;
    if (!desktop || !toolbox_utils_read_half(desktop + 0x18, &refnum) || !cfp_get(desktop + 0x34, &creator))
        return translation_result(call, 0);
    _Alignas(8) Byte request[0x74] = {0};
    _Alignas(8) uint32 types[64] = {0};
    const uint32 address = US_TO_SYN68K(request);
    const uint32 list = US_TO_SYN68K(types);
    uint32 status;
    if (!toolbox_utils_write_half(address + 0x18, refnum) || !cfp_write(address + 0x20, list) ||
        !cfp_write(address + 0x24, sizeof types) || !translation_write_byte(address + 0x2d, 0xff) ||
        !cfp_write(address + 0x34, creator) || !cfp_write(address + 0x38, TICK("paul")) ||
        !cfp_private(&ref, 0x105d8, &address, 1, &status))
        return 0;
    if (!(OSErr)status) {
        size_t count = 0;
        while (count < NELEM(types) && types[count])
            ++count;
        if (count <= NELEM(types) - 2 && CL(types[count + 1]) == TICK("open"))
            return translation_result(call, 0);
    }
    return cfp_private(&ref, 0x65b0, &desktop, 1, NULL) && translation_result(call, 1);
}

static bool translation_install_desktop_type(const ROMlib_carbon_reference* ref, uint32 desktop, uint32 creator,
                                             ResType type, int16 count, uint32 validate, uint32 publish)
{
    for (int32 i = 1; i <= count; ++i) {
        Handle record = C_Get1IndResource(type, (int16)i);
        if (!record)
            continue;
        const uint32 handle = US_TO_SYN68K(record);
        uint32 valid;
        const uint32 arguments[] = {desktop, handle, creator};
        const bool completed = cfp_private(ref, validate, &handle, 1, &valid) &&
                               (!(Byte)valid || cfp_private(ref, publish, arguments, NELEM(arguments), NULL));
        C_ReleaseResource(record);
        if (!completed)
            return false;
    }
    return true;
}

static int carbon_translation_InstallDesktopResources(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("InstallDesktopResources", 0x63e4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 desktop = (int16)call->words[0];
    const ResType open_type = TICK("open"), kind_type = TICK("kind");
    const int16 open_count = C_Count1Resources(open_type), kind_count = C_Count1Resources(kind_type);
    if (!open_count && !kind_count)
        return translation_result(call, noErr);
    uint32 supported;
    if (!cfp_private(&ref, 0x6300, &desktop, 1, &supported))
        return 0;
    if (!(Byte)supported)
        return translation_result(call, noErr);

    _Alignas(8) Byte fcb[sizeof(FCBPBRec)] = {0};
    _Alignas(8) Str255 filename = {0};
    const uint32 address = US_TO_SYN68K(fcb);
    const uint32 name = US_TO_SYN68K(filename);
    uint32 status;
    if (!cfp_write(address + 0x12, name) || !toolbox_utils_write_half(address + 0x18, C_CurResFile()) ||
        !cfp_private(&ref, 0x10590, &address, 1, &status))
        return 0;
    if ((OSErr)status)
        return translation_result(call, noErr);
    uint16 volume;
    uint32 directory;
    _Alignas(8) FInfo info = {0};
    if (!toolbox_utils_read_half(address + 0x34, &volume) || !cfp_get(address + 0x3a, &directory))
        return 0;
    const uint32 query[] = {(int16)volume, directory, name, US_TO_SYN68K(&info)};
    if (!cfp_private(&ref, 0x105c0, query, NELEM(query), &status))
        return 0;
    if ((OSErr)status)
        return translation_result(call, noErr);

    const uint32 creator = CL(info.fdCreator);
    return translation_install_desktop_type(&ref, desktop, creator, open_type, open_count, 0x5b0c, 0x5bd4) &&
           translation_install_desktop_type(&ref, desktop, creator, kind_type, kind_count, 0x54fc, 0x5590) &&
           translation_result(call, noErr);
}

static int carbon_translation_HandleOpenDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("HandleOpenDocument", 0x42a4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 document = call->words[0], type_info = call->words[1], progress = call->words[7];
    const uint32 translated = call->words[4], opened = call->words[5];
    uint32 globals, creator;
    if (!translation_globals(&ref, &globals) || !cfp_get(type_info + 0x4a, &creator))
        return 0;
    Byte* dialog_flags = ROMlib_carbon_guest_memory(globals, 2, 1);
    Byte* dialog_state = ROMlib_carbon_guest_memory(globals + 0x40, 10, 1);
    if ((!progress && (!dialog_flags || !dialog_state)) || !ROMlib_carbon_guest_memory(translated, 1, 1) ||
        !ROMlib_carbon_guest_memory(opened, 1, 1))
        return translation_result(call, paramErr);
    Byte saved_flags[2], saved_progress[10];
    if (!progress) {
        memcpy(saved_flags, dialog_flags, sizeof saved_flags);
        memcpy(saved_progress, dialog_state, sizeof saved_progress);
        const uint32 arguments[] = {1, 0};
        if (!cfp_native_frame(carbon_translation_BeginTranslate, arguments, NELEM(arguments), NULL))
            return 0;
    }
    translation_write_byte(translated, 0);
    translation_write_byte(opened, 0);

    uint32 status;
    bool completed;
    if (creator == TICK("tran")) {
        const uint32 arguments[] = {type_info, document, call->words[6], progress, opened};
        completed = cfp_private(&ref, 0x3600, arguments, NELEM(arguments), &status);
    }
    else {
        const uint32 arguments[] = {document, type_info, (Byte)call->words[2], call->words[3], call->words[6],
                                    progress, translated};
        completed = cfp_private(&ref, 0x3adc, arguments, NELEM(arguments), &status);
    }
    if (!progress) {
        completed = cfp_native_frame(carbon_translation_EndTranslate, NULL, 0, NULL) && completed;
        memcpy(dialog_flags, saved_flags, sizeof saved_flags);
        memcpy(dialog_state, saved_progress, sizeof saved_progress);
    }
    return completed && translation_result(call, (OSErr)status);
}

static bool translation_advance_range(uint32 base, uint32 extent, uint32* position)
{
    if (*position > extent || extent - *position < 8)
        return false;
    uint32 width, entries;
    if (!cfp_get(base + *position, &entries) || !cfp_get(base + *position + 4, &width))
        return false;
    const uint32 room = extent - *position - 8;
    if (width && entries > room / width)
        return false;
    *position += 8 + width * entries;
    return true;
}

static bool translation_walk_pairs(const ROMlib_carbon_reference* ref, Handle handle, uint32 component, uint32 visitor,
                                   uint32 context, THz zone)
{
    const SignedByte flags = HGetState(handle);
    HLock(handle);
    uint32 extent = 0, count;
    const Byte* bytes = cfp_handle_data(US_TO_SYN68K(handle), &extent, 0);
    bool completed = true;
    if (bytes && extent >= 8 && cfp_get(US_TO_SYN68K(bytes) + 4, &count)) {
        const uint32 base = US_TO_SYN68K(bytes);
        uint32 position = 8;
        for (uint32 i = 0; i < count; ++i) {
            const uint32 first = position;
            if (!translation_advance_range(base, extent, &position))
                break;
            const uint32 second = position;
            if (!translation_advance_range(base, extent, &position))
                break;
            const uint32 arguments[] = {visitor, 0x3fd0, component, base + first, base + second, context};
            uint32 skip;
            SetZone(zone);
            completed = cfp_private(ref, 0x10470, arguments, NELEM(arguments), &skip);
            if (!completed || skip)
                break;
        }
    }
    HSetState(handle, flags);
    return completed;
}

static int carbon_translation_TranslationGroupRangeDo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = translation_companion_reference("TranslationGroupRangeDo", 0xdd90, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 type = call->words[0], filter = call->words[1], visitor = call->words[2], context = call->words[3];
    uint32 globals, begin, end;
    if (!translation_globals(&ref, &globals) || !cfp_get(globals + 0x34, &begin) || !cfp_get(globals + 0x38, &end) ||
        (begin && end < begin) || (!begin && end))
        return 0;
    if (!visitor || end == begin)
        return translation_result(call, noErr);
    if (!ROMlib_carbon_guest_memory(begin, end - begin, 0))
        return 0;

    const THz zone = GetZone();
    const int16 saved = C_CurResFile();
    int16 preferences = -1;
    bool completed = true;
    for (uint32 entry = begin; end - entry >= 0x12; entry += 0x12) {
        const uint32 field = entry + (type == TICK("fxlt") ? 8 : 12);
        uint32 data, address;
        completed = cfp_get(field, &address);
        if (!completed)
            break;
        if (!address)
            continue;
        if (filter) {
            const uint32 arguments[] = {filter, 0x3d0, entry, context};
            uint32 skip;
            SetZone(zone);
            completed = cfp_private(&ref, 0x10470, arguments, NELEM(arguments), &skip);
            if (!completed)
                break;
            if (skip)
                continue;
        }
        completed = cfp_get(address, &data);
        if (!completed)
            break;
        Handle table = ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_Ptr), 0);
        if (!table)
            break;
        if (!data) {
            DisposHandle(table);
            if (!cfp_write(field, 0)) {
                completed = false;
                break;
            }
            if (preferences == -1) {
                SetZone(SystemZone());
                completed = translation_open_preferences(&ref, globals, &preferences);
                if (!completed)
                    break;
                if (preferences == -1)
                    continue;
            }
            C_UseResFile(preferences);
            uint16 resource;
            completed = toolbox_utils_read_half(entry + 0x10, &resource);
            if (!completed)
                break;
            table = C_Get1Resource(type, (int16)resource);
            if (!table)
                continue;
            C_DetachResource(table);
            if (C_ResError())
                continue;
            const uint32 handle = US_TO_SYN68K(table);
            if (!cfp_private(&ref, 0x104e8, &handle, 1, NULL) || !cfp_write(field, handle)) {
                DisposHandle(table);
                completed = false;
                break;
            }
        }
        completed = translation_walk_pairs(&ref, table, entry, visitor, context, zone);
        if (!completed)
            break;
    }
    if (preferences != -1) {
        OSErr ignored;
        completed = translation_close_preferences(&ref, globals, preferences, &ignored) && completed;
    }
    SetZone(zone);
    C_UseResFile(saved);
    return completed && translation_result(call, noErr);
}

#endif
