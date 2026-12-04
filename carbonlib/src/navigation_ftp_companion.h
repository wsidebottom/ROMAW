/*+===================================================================
  File:      navigation_ftp_companion.h

  Summary:   Native Classic Navigation FTP directory and URL reference operations.

  Classes:   None.

  Functions: Private NavigationFTP PowerPC frame handlers.

  Origin:    System 9 NavigationFTP entry and record layouts.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_NAVIGATION_FTP_COMPANION_H
#define ROMAW_CARBON_NAVIGATION_FTP_COMPANION_H

static int navigation_ftp_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                    ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("NavigationFTP", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x60e0 && ref->toc && !ref->toc_offset &&
        ref->toc_size == 0xe98)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int carbon_ftp___FTPCreateDirectoryEntriesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPCreateDirectoryEntriesEnumerator", 0x1b04, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 output, options, context;
    if (!call->stack || call->stack > UINT32_MAX - 0x40 || !cfp_get(call->stack + 0x38, &output) ||
        !cfp_get(call->stack + 0x3c, &options) || !cfp_get(call->stack + 0x40, &context) || !output ||
        !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return 0;
    const uint32 size = 0x68;
    uint32 object, status = 0;
    if (!cfp_private(&ref, 0x2230, &size, 1, &object))
        return 0;
    if (object) {
        if (!cfp_private(&ref, 0x494, &object, 1, NULL))
            return 0;
        uint32 args[11] = {object};
        memcpy(args + 1, call->words, 8 * sizeof *args);
        args[9] = (uint32)(int16_t)options;
        args[10] = context;
        if (!cfp_private(&ref, 0x59c, args, NELEM(args), &status))
            return 0;
    }
    return cfp_write(output, object) && navigation_panel_result(call, status);
}

static int carbon_ftp___FTPGetDirectoryEntriesCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPGetDirectoryEntriesCount", 0x1bb4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    Byte* done = ROMlib_carbon_try_guest_memory(call->words[1], 1, 1);
    const uint32 quantity = call->words[2];
    if (!done || !quantity || !ROMlib_carbon_try_guest_memory(quantity, 4, 1))
        return 0;
    if (!object) {
        *done = 0;
        return cfp_write(quantity, 0) && navigation_panel_result(call, 1);
    }
    uint32 count, status;
    Byte completed;
    if (object > UINT32_MAX - 0x42 || !cfp_get(object + 0x42, &status) ||
        !toolbox_utils_read_byte(object + 0x40, &completed) || !cfp_get(object + 0x3c, &count))
        return 0;
    *done = completed;
    return cfp_write(quantity, count) && cfp_private(&ref, 0x5584, NULL, 0, NULL) &&
           navigation_panel_result(call, status);
}

static int carbon_ftp___FTPGetIndexedDirectoryEntry(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPGetIndexedDirectoryEntry", 0x1bf0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], index = call->words[1];
    if (!object)
        return navigation_panel_result(call, 1);
    if (!call->stack || call->stack > UINT32_MAX - 0x3c)
        return 0;
    uint32 final_field, resolved_path;
    if (!cfp_get(call->stack + 0x38, &final_field) || !cfp_get(call->stack + 0x3c, &resolved_path) ||
        !cfp_private(&ref, 0x5584, NULL, 0, NULL))
        return 0;
    uint32 count;
    if (object > UINT32_MAX - 0x3c || !cfp_get(object + 0x3c, &count))
        return 0;
    if (!index || index > count)
        return navigation_panel_result(call, 2);
    uint32 table, entry;
    if (!cfp_get(object + 0xc, &table) || !table || index - 1 > (UINT32_MAX - table) / 4 ||
        !cfp_get(table + (index - 1) * 4, &entry))
        return 0;
    Byte name_length;
    if (!entry || !toolbox_utils_read_byte(entry, &name_length) || name_length > 127 ||
        entry > UINT32_MAX - name_length - 0x15)
        return 0;
    const uint32 name = call->words[2];
    if (name && !cfp_move(name, entry, name_length + 1))
        return 0;
    const uint32 outputs[] = {call->words[3], call->words[4], call->words[5],
                              call->words[6], call->words[7], final_field};
    const uint32 fields[] = {5, 9, 1, 0xd, 0x11, 0x15};
    for (unsigned field = 0; field < NELEM(outputs); ++field) {
        uint32 value;
        if (outputs[field] &&
            (!cfp_get(entry + name_length + fields[field], &value) || !cfp_write(outputs[field], value)))
            return 0;
    }
    const uint32 args[] = {object, resolved_path, name};
    uint32 result;
    return cfp_private(&ref, 0x16a8, args, NELEM(args), &result) && navigation_panel_result(call, result);
}

static int carbon_ftp___FTPSortDirectoryEntries(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPSortDirectoryEntries", 0x1c30, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return navigation_panel_result(call, 1);
    uint32 entries, begin, end;
    if (object > UINT32_MAX - 0x30 || !cfp_get(object + 0xc, &entries) || !cfp_get(object + 0x30, &begin) ||
        !cfp_get(object + 0x2c, &end))
        return 0;
    const uint32 args[] = {entries, begin, end};
    return cfp_private(&ref, 0x31a4, args, NELEM(args), NULL) && navigation_panel_result(call, 0);
}

static int carbon_ftp___FTPDeleteDirectoryEntriesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPDeleteDirectoryEntriesEnumerator", 0x1c98, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    uint32 object;
    if (!output || !cfp_get(output, &object))
        return 0;
    if (!object)
        return navigation_panel_result(call, 1);
    const uint32 dispose[] = {object, 1};
    return cfp_private(&ref, 0x4ec, dispose, NELEM(dispose), NULL) && cfp_write(output, 0) &&
           navigation_panel_result(call, 0);
}

static int carbon_ftp___FTPURLAbort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPURLAbort", 0x1f34, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    uint32 url;
    return !object ||
           (object <= UINT32_MAX - 0x46 && cfp_get(object + 0x46, &url) && cfp_private(&ref, 0x5554, &url, 1, NULL));
}

static int carbon_ftp___FTPGetURLAccessState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPGetURLAccessState", 0x1f5c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    uint32 url, raw_state = 0;
    if (!object)
        return navigation_panel_result(call, 0);
    if (object > UINT32_MAX - 0x46 || !cfp_get(object + 0x46, &url))
        return 0;
    const uint32 query[] = {url, US_TO_SYN68K(&raw_state)};
    return cfp_private(&ref, 0x553c, query, NELEM(query), NULL) && navigation_panel_result(call, CL(raw_state));
}

static int carbon_ftp___FTPRetainAuthenticationKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPRetainAuthenticationKey", 0x1f90, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    uint32 database, key;
    if (!object)
        return navigation_panel_result(call, 0);
    if (object > UINT32_MAX - 0x56 || !cfp_get(object + 0x56, &database) || !cfp_get(object + 0x52, &key))
        return 0;
    const uint32 retain[] = {database, key, 1};
    return cfp_private(&ref, 0x1e4, retain, NELEM(retain), NULL) && cfp_get(object + 0x52, &key) &&
           navigation_panel_result(call, key);
}

static int carbon_ftp___FTPReleaseAuthenticationKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPReleaseAuthenticationKey", 0x1fc4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 database;
    if (object > UINT32_MAX - 0x56 || !cfp_get(object + 0x56, &database))
        return 0;
    const uint32 release[] = {database, call->words[1], UINT32_MAX};
    return cfp_private(&ref, 0x1e4, release, NELEM(release), NULL);
}

static int carbon_ftp___FTPGetHostName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_ftp_reference("__FTPGetHostName", 0x1d1c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (!output)
        return navigation_panel_result(call, paramErr);
    uint32 raw_url = 0, status;
    const uint32 open[] = {call->words[0], US_TO_SYN68K(&raw_url)};
    if (!cfp_private(&ref, 0x559c, open, NELEM(open), &status))
        return 0;
    if (status)
        return navigation_panel_result(call, status);
    Byte host[256];
    const uint32 url = CL(raw_url);
    uint32 property = 0;
    bool completed = cfp_get(US_TO_SYN68K(ref.toc) + 0x164, &property);
    const uint32 get[] = {url, property, US_TO_SYN68K(host), sizeof host};
    if (completed)
        completed = cfp_private(&ref, 0x55b4, get, NELEM(get), &status);
    if (completed && !status)
        completed = cfp_move(output, US_TO_SYN68K(host), host[0] + 1);
    return cfp_private(&ref, 0x55cc, &url, 1, NULL) && completed && navigation_panel_result(call, status);
}

#endif
