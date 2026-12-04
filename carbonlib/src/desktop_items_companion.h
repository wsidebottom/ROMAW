/*+===================================================================
  File:      desktop_items_companion.h

  Summary:   Classic desktop packages and Internet Location files.

  Classes:   None.

  Functions: Private DesktopItemsLib PowerPC export handlers.

  Origin:    System 9 DesktopItemsLib catalog and resource-fork operations.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DESKTOP_ITEMS_COMPANION_H
#define ROMAW_CARBON_DESKTOP_ITEMS_COMPANION_H

#include "FileMgr.h"
#include "MemoryMgr.h"
#include "ResourceMgr.h"
#include "toolbox_vectors.h"

enum {
    desktop_item_bundle = 0x2000,
    desktop_item_alias = 0x8000,
    desktop_item_directory = 0x10,
    desktop_package_no_application = -6800,
    desktop_package_bad_application = -6801,
    desktop_location_buffer_too_small = -6802,
    desktop_location_resource = 256,
};

static bool desktop_items_use_reference(const char* name, uint32 offset, ROMlib_carbon_reference* ref)
{
    return ROMlib_carbon_probe_reference("DesktopItemsLib", name, ref) &&
           (ref->code_offset != offset || ref->code_size != 0xe20 || !ref->toc || ref->toc_size != 0x10c);
}

static int desktop_items_status(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static const FSSpec* desktop_items_spec(uint32 address)
{
    const FSSpec* spec = address ? ROMlib_carbon_try_guest_memory(address, sizeof *spec, 0) : NULL;
    return spec && spec->name[0] <= 63 ? spec : NULL;
}

static OSErr desktop_items_catalog(const FSSpec* spec, int16 index, uint32 parent, Str63 name, CInfoPBRec* result)
{
    memset(result, 0, sizeof *result);
    PP_ASSIGN(result->hFileInfo.ioNamePtr, (Ptr)name);
    result->hFileInfo.ioVRefNum = spec->vRefNum;
    result->hFileInfo.ioDirID = CL(parent);
    result->hFileInfo.ioFDirIndex = CW(index);
    return PBGetCatInfo(result, FALSE);
}

static OSErr desktop_items_lookup(const FSSpec* spec, CInfoPBRec* result)
{
    Str63 name;
    memcpy(name, spec->name, 1 + spec->name[0]);
    return desktop_items_catalog(spec, 0, CL(spec->parID), name, result);
}

static OSErr desktop_items_application(const FSSpec* package, uint32 parent, Str63 name, uint32* type, uint32* creator)
{
    FSSpec application;
    OSErr status = FSMakeFSSpec(CW(package->vRefNum), parent, name, &application);
    if (status)
        return desktop_package_bad_application;
    Byte is_folder, was_alias;
    ROMlib_carbon_ppc_frame resolution = {
        .words = {US_TO_SYN68K(&application), 1, US_TO_SYN68K(&is_folder), US_TO_SYN68K(&was_alias), 1}};
    if (!carbon_vector_ResolveAliasFileWithMountFlags(&resolution) || (int16)resolution.words[0])
        return desktop_package_bad_application;

    CInfoPBRec info;
    status = desktop_items_lookup(&application, &info);
    if (status || (info.hFileInfo.ioFlAttrib & desktop_item_directory))
        return desktop_package_bad_application;
    *type = CL(info.hFileInfo.ioFlFndrInfo.fdType);
    *creator = CL(info.hFileInfo.ioFlFndrInfo.fdCreator);
    return noErr;
}

static int carbon_di_DI_GetPackageInformation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (desktop_items_use_reference("DI_GetPackageInformation", 0, &ref))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const FSSpec* package = desktop_items_spec(call->words[0]);
    if (!package || !package->name[0])
        return desktop_items_status(call, paramErr);
    for (unsigned output = 1; output < 4; ++output)
        if (call->words[output] && !ROMlib_carbon_try_guest_memory(call->words[output], 4, 1))
            return 0;

    CInfoPBRec info;
    OSErr status = desktop_items_lookup(package, &info);
    if (status)
        return desktop_items_status(call, status);
    uint32 values[3] = {0};
    if ((info.dirInfo.ioFlAttrib & desktop_item_directory) &&
        (CW(info.dirInfo.ioDrUsrWds.frFlags) & desktop_item_bundle)) {
        const uint32 folder = CL(info.dirInfo.ioDrDirID);
        status = desktop_package_no_application;
        for (int index = 1; index <= INT16_MAX; ++index) {
            Str63 name = {0};
            if (desktop_items_catalog(package, index, folder, name, &info))
                break;
            if ((info.hFileInfo.ioFlAttrib & desktop_item_directory) ||
                !(CW(info.hFileInfo.ioFlFndrInfo.fdFlags) & desktop_item_alias))
                continue;
            status = desktop_items_application(package, CL(info.hFileInfo.ioFlParID), name, &values[1], &values[2]);
            values[0] = status == noErr;
            break;
        }
    }
    for (unsigned output = 1; output < 4; ++output)
        if (call->words[output])
            cfp_write(call->words[output], values[output - 1]);
    return desktop_items_status(call, status);
}

static int carbon_di_DI_IsContainedInPackage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (desktop_items_use_reference("DI_IsContainedInPackage", 0x1f4, &ref))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const FSSpec* spec = desktop_items_spec(call->words[0]);
    Byte* contained = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 1, 1) : NULL;
    if (!spec || !spec->name[0] || !contained)
        return desktop_items_status(call, paramErr);
    *contained = 0;
    CInfoPBRec info;
    OSErr status = desktop_items_lookup(spec, &info);
    for (unsigned depth = 0; !status && depth < 1024; ++depth) {
        uint32 parent = CL(info.dirInfo.ioDrParID);
        if (parent == 1 || parent == 2)
            return desktop_items_status(call, noErr);
        status = desktop_items_catalog(spec, -1, parent, NULL, &info);
        if (!status && (CW(info.dirInfo.ioDrUsrWds.frFlags) & desktop_item_bundle)) {
            *contained = 1;
            return desktop_items_status(call, noErr);
        }
        if (!status && parent == CL(info.dirInfo.ioDrParID))
            return desktop_items_status(call, dirNFErr);
    }
    return desktop_items_status(call, status ? status : dirNFErr);
}

static int carbon_di_DI_GetInternetLocationData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (desktop_items_use_reference("DI_GetInternetLocationData", 0x738, &ref))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const FSSpec* spec = desktop_items_spec(call->words[0]);
    const uint32 output = call->words[1], size_output = call->words[3];
    if (!spec || !output || !size_output || !cfp_write(size_output, 0))
        return desktop_items_status(call, paramErr);

    CInfoPBRec info;
    OSErr status = desktop_items_lookup(spec, &info);
    if (status)
        return desktop_items_status(call, status);
    const int16 previous = CurResFile();
    Handle previous_top = MR(TopMapHndl);
    const int16 file = FSpOpenResFile((FSSpec*)spec, fsRdPerm);
    if (file == -1)
        return desktop_items_status(call, ResError());

    UseResFile(file);
    SetResLoad(TRUE);
    Handle data = Get1Resource(TICK("url "), desktop_location_resource);
    if (!data)
        data = Get1Resource(TICK("TEXT"), desktop_location_resource);
    if (!data) {
        status = ResError();
        if (!status)
            status = resNotFound;
    }
    else {
        const Size size = GetHandleSize(data);
        cfp_write(size_output, size);
        if (!size)
            status = ResError();
        else if (size > (int32)call->words[2])
            status = desktop_location_buffer_too_small;
        else {
            void* destination = ROMlib_carbon_try_guest_memory(output, size, 1);
            if (destination && STARH(data))
                memmove(destination, STARH(data), size);
            else
                status = paramErr;
        }
    }
    if (MR(TopMapHndl) != previous_top)
        CloseResFile(file);
    UseResFile(previous);
    return desktop_items_status(call, status);
}

static uint32 desktop_location_type(uint32 type, const Byte* bytes, uint32 size)
{
    static const struct {
        const char* prefix;
        uint32 type;
    } scheme[] = {
        {"x-nsl_neighborhood://", TICK("ilns")},
        {"nsl_neighborhood://", TICK("ilns")},
        {"https://", TICK("ilht")},
        {"mailto:", TICK("ilma")},
        {"file://", TICK("ilfi")},
        {"http://", TICK("ilht")},
        {"ftp://", TICK("ilft")},
        {"afp:/", TICK("ilaf")},
        {"at://", TICK("ilat")},
        {"news:", TICK("ilnw")},
    };

    if (type != TICK("????"))
        return type;
    for (unsigned i = 0; i < NELEM(scheme); ++i) {
        const size_t length = strlen(scheme[i].prefix);
        if (size <= length)
            continue;
        size_t j = 0;
        for (; j < length; ++j) {
            unsigned byte = bytes[j];
            if (byte >= 'A' && byte <= 'Z')
                byte += 'a' - 'A';
            if (byte != (unsigned char)scheme[i].prefix[j])
                break;
        }
        if (j == length)
            return scheme[i].type;
    }
    return TICK("ilge");
}

static OSErr desktop_location_add_resource(uint32 type, int16 id, const void* bytes, Size size)
{
    static const Byte unnamed[] = {0};
    Handle data = NewHandle(size);
    if (!data)
        return memFullErr;
    HLock(data);
    memcpy(STARH(data), bytes, size);
    AddResource(data, type, id, (StringPtr)unnamed);
    const OSErr status = ResError();
    HUnlock(data);
    if (status)
        DisposHandle(data);
    return status;
}

static int carbon_di_DI_CreateInternetLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (desktop_items_use_reference("DI_CreateInternetLocation", 0x2ec, &ref))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const FSSpec* spec = desktop_items_spec(call->words[0]);
    const int32 size = (int32)call->words[3];
    const Byte* bytes = call->words[2] && size > 0 ? ROMlib_carbon_try_guest_memory(call->words[2], size, 0) : NULL;
    if (!spec || !bytes)
        return desktop_items_status(call, paramErr);
    CInfoPBRec existing;
    OSErr status = desktop_items_lookup(spec, &existing);
    if (status != fnfErr)
        return desktop_items_status(call, status ? status : dupFNErr);

    /* Preserve both caller records if creating the resource fork moves guest memory. */
    FSSpec target = *spec;
    Byte* contents = malloc(size);
    if (!contents)
        return desktop_items_status(call, memFullErr);
    memcpy(contents, bytes, size);
    const int16 previous = CurResFile();
    FSpCreateResFile(&target, TICK("drag"), desktop_location_type(call->words[1], contents, size), 0);
    status = ResError();
    const bool created = status == noErr;
    if (created) {
        const int16 file = FSpOpenResFile(&target, fsRdWrPerm);
        if (file == -1)
            status = ResError();
        else {
            status = desktop_location_add_resource(TICK("TEXT"), desktop_location_resource, contents, size);
            if (!status)
                status = desktop_location_add_resource(TICK("url "), desktop_location_resource, contents, size);
            /* Version 1 drag map followed by the two advertised resource flavors. */
            const uint32 drag[] = {CL(1),   CL(4), 0, CL(2), CL(TICK("TEXT")), CL(256), 0, 0, CL(TICK("url ")),
                                   CL(256), 0,     0};
            if (!status)
                status = desktop_location_add_resource(TICK("drag"), 128, drag, sizeof drag);
            CloseResFile(file);
            if (!status)
                status = ResError();
            UseResFile(previous);
        }
        if (status)
            FSpDelete(&target);
    }
    free(contents);
    return desktop_items_status(call, status);
}

#endif
