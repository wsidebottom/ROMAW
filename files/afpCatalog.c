/*+===================================================================
  File:      afpCatalog.c

  Summary:   Decode native AFP catalog entries for File Manager callers.

  Classes:   None.

  Functions: ROMlib_afp_catalog_index, ROMlib_afp_file_error, ROMlib_afp_is_volume,
             ROMlib_afp_register_volume, ROMlib_afp_mounted_catalog, ROMlib_afp_is_fork, ROMlib_afp_open, ROMlib_afp_open_with_deny,
             ROMlib_afp_read, ROMlib_afp_write, ROMlib_afp_set_eof, ROMlib_afp_catalog_change, ROMlib_afp_set_finder_info, ROMlib_afp_close_fork, ROMlib_afp_set_position, ROMlib_afp_unmount,
             ROMlib_afp_volume_mount, ROMlib_afp_mount_info, ROMlib_afp_server_address, ROMlib_afp_drive_icon,
             ROMlib_afp_open_wd, ROMlib_afp_publish_mount,
             ROMlib_afp_sync_mount, ROMlib_afp_volume_source, ROMlib_finder_is_afp, ROMlib_finder_afp_reference, ROMlib_finder_mount_afp, ROMlib_finder_mount_afp_session.

  Origin:    ROMAW bridge between AFP catalog records and classic parameter blocks.

  Copyright and Legal notices: See COPYING.
===================================================================+*/
#include "rsys/common.h"
#include "finder/image_volumes.h"
#include "FileMgr.h"
#include "MemoryMgr.h"
#include "OSUtil.h"
#include "rsys/hfs.h"
#include "rsys/afp_catalog.h"
#include "rsys/configprefs.h"
#include "rsys/user_profile.h"
#include "ToolboxEvent.h"
#include "rsys/file.h"
#include "rsys/host_names.h"
#include "rsys/mactcp.h"

OSErr ROMlib_afp_file_error(int32 result)
{
    switch (result) {
    case 0:
        return noErr;
    case -5000:
        return permErr;
    case -5008:
        return dskFulErr;
    case -5009:
        return eofErr;
    case -5010:
        return fBsyErr;
    case -5017:
        return dupFNErr;
    case -5018:
        return fnfErr;
    case -5019:
        return paramErr;
    case -5023:
        return permErr;
    case -5026:
        return tmfoErr;
    case -5029:
        return dirNFErr;
    case -5031:
        return wPrErr;
    case -5034:
        return fnfErr;
    default:
        return ioErr;
    }
}

static OSErr copy_catalog(const romaw_afp_entry* entry, CInfoPBPtr pb)
{
    char mac_name[256];
    int length = ROMlib_host_name_to_mac(entry->name, strlen(entry->name), mac_name);
    if (length <= 0 || length > 255)
        return bdNamErr;
    StringPtr name = PPR(pb->hFileInfo.ioNamePtr);
    if (name) {
        name[0] = length;
        memcpy(name + 1, mac_name, length);
    }

    memset(&pb->hFileInfo.ioFlFndrInfo, 0, sizeof(*pb) - offsetof(HFileInfo, ioFlFndrInfo));
    pb->hFileInfo.ioFlAttrib = entry->directory ? ATTRIB_ISADIR : 0;
    pb->hFileInfo.ioACUser = 0;
    if (entry->directory) {
        memcpy(&pb->dirInfo.ioDrUsrWds, entry->finder_info, 16);
        memcpy(&pb->dirInfo.ioDrFndrInfo, entry->finder_info + 16, 16);
        pb->dirInfo.ioDrDirID = CL(entry->node_id);
        pb->dirInfo.ioDrParID = CL(entry->parent_id);
        pb->dirInfo.ioDrNmFls = CW(entry->children);
    }
    else {
        memcpy(&pb->hFileInfo.ioFlFndrInfo, entry->finder_info, 16);
        memcpy(&pb->hFileInfo.ioFlXFndrInfo, entry->finder_info + 16, 16);
        pb->hFileInfo.ioDirID = CL(entry->node_id);
        pb->hFileInfo.ioFlParID = CL(entry->parent_id);
        pb->hFileInfo.ioFlLgLen = CL(MIN(entry->data_length, INT32_MAX));
        pb->hFileInfo.ioFlRLgLen = CL(MIN(entry->resource_length, INT32_MAX));
    }
    /* AFP uses January 2000 and INT32_MIN denotes an unset date. */
    pb->hFileInfo.ioFlCrDat = entry->created == 0x80000000 ? 0 : CL(entry->created + 3029529600U);
    pb->hFileInfo.ioFlMdDat = entry->modified == 0x80000000 ? 0 : CL(entry->modified + 3029529600U);
    pb->hFileInfo.ioFlBkDat = entry->backup == 0x80000000 ? 0 : CL(entry->backup + 3029529600U);
    return noErr;
}

OSErr ROMlib_afp_catalog_index(romaw_afp_session* session, uint16 volume, uint32 directory, CInfoPBPtr pb)
{
    INTEGER index = CW(pb->hFileInfo.ioFDirIndex);
    if (index <= 0 || directory < 2)
        return paramErr;
    romaw_afp_entry entry;
    int32 result = romaw_afp_enumerate(session, volume, directory, index, &entry);
    return result ? ROMlib_afp_file_error(result) : copy_catalog(&entry, pb);
}

static int encode_path(StringPtr name, char path[1024], uint32* directory)
{
    if (!name || !name[0])
        return 0;
    const char* first = (const char*)name + 1;
    const char* end = first + name[0];
    const char* colon = memchr(first, ':', end - first);
    if (colon == first)
        ++first;
    else if (colon) {
        first = colon + 1;
        *directory = 2;
    }
    int used = 0;
    while (first < end) {
        colon = memchr(first, ':', end - first);
        const char* stop = colon ? colon : end;
        if (stop != first) {
            int size = ROMlib_mac_name_to_utf8(first, stop - first, path + used, 1024 - used);
            if (size < 0)
                return -1;
            used += size;
        }
        if (!colon || colon + 1 == end)
            break;
        if (used == 1024)
            return -1;
        path[used++] = 0;
        first = colon + 1;
    }
    return used;
}

enum { afp_mount_limit = 8, afp_supports_unix_privileges = 0x20 };

static struct {
    VCBExtra* volume;
    romaw_afp_session* session;
    uint16 remote_id, attributes;
    uint32 address;
    uint16 port;
    char name[256];
    char server[256];
    Ptr drive_icon;
} afp_mounts[afp_mount_limit];

static int mount_index(const VCB* volume)
{
    if (volume)
        for (int i = 0; i < afp_mount_limit; ++i)
            if (afp_mounts[i].volume && &afp_mounts[i].volume->vcb == volume)
                return i;
    return -1;
}

BOOLEAN ROMlib_afp_is_volume(const VCB* volume)
{
    return mount_index(volume) >= 0;
}

uint32 ROMlib_afp_server_address(const VCB* volume)
{
    int slot = mount_index(volume);
    return slot < 0 ? 0 : afp_mounts[slot].address;
}

Ptr ROMlib_afp_drive_icon(const VCB* volume, const void* mono)
{
    int slot = mount_index(volume);
    if (slot < 0)
        return NULL;
    if (!afp_mounts[slot].drive_icon) {
        enum { icon_size = 256 };

        Ptr data = NewPtrSys(icon_size + 256);
        if (!data)
            return NULL;
        memcpy(data, mono, icon_size);
        char* where = (char*)data + icon_size;
        unsigned length = volume->vcbVN[0];
        memcpy(where + 1, volume->vcbVN + 1, length);
        where[++length] = ',';
        where[++length] = ' ';
        unsigned server_length = MIN(strlen(afp_mounts[slot].server), 255 - length);
        memcpy(where + length + 1, afp_mounts[slot].server, server_length);
        where[0] = length + server_length;
        afp_mounts[slot].drive_icon = data;
    }
    return afp_mounts[slot].drive_icon;
}

static struct {
    filecontrolblock* fcb;
    unsigned mount;
    uint16 remote_ref;
} afp_forks[NFCB];

static int mount_has_forks(unsigned slot)
{
    for (unsigned i = 0; i < NFCB; ++i)
        if (afp_forks[i].fcb && afp_forks[i].mount == slot)
            return 1;
    return 0;
}

static OSErr register_volume(uint32 address, uint16 port, const char* name, INTEGER* reference,
                             romaw_afp_session** supplied)
{
    char mac_name[256];
    size_t bytes = strlen(name);
    if (!bytes || bytes > 255)
        return bdNamErr;
    int length = ROMlib_host_name_to_mac(name, bytes, mac_name);
    if (length <= 0 || length >= sizeof(((VCB*)0)->vcbVN) || memchr(mac_name, ':', length))
        return bdNamErr;

    int slot = -1;
    for (int i = 0; i < afp_mount_limit; ++i) {
        VCBExtra* mounted = afp_mounts[i].volume;
        if (!mounted) {
            if (slot < 0)
                slot = i;
            continue;
        }
        if (address == afp_mounts[i].address && port == afp_mounts[i].port && mounted->vcb.vcbVN[0] == length &&
            !memcmp(mounted->vcb.vcbVN + 1, mac_name, length)) {
            if (supplied) {
                if (!*supplied || mount_has_forks(i))
                    return fBsyErr;
                uint16 remote_id, attributes;
                int32 result = romaw_afp_open_volume_attributes(*supplied, name, &remote_id, &attributes);
                if (result)
                    return ROMlib_afp_file_error(result);
                romaw_afp_close_volume(afp_mounts[i].session, afp_mounts[i].remote_id);
                romaw_afp_close(afp_mounts[i].session);
                afp_mounts[i].session = *supplied;
                afp_mounts[i].attributes = attributes;
                afp_mounts[i].remote_id = remote_id;
                mounted->vcb.vcbAtrb = attributes & 1 ? CWC(VHARDLOCKBIT) : 0;
                *supplied = NULL;
            }
            *reference = CW(mounted->vcb.vcbVRefNum);
            return noErr;
        }
    }
    if (slot < 0)
        return memFullErr;

    /* Classic volume references distinguish volumes with the same label.
       A local disk named Macintosh must not prevent mounting a remote one. */
    int32 error;
    romaw_afp_session* session = supplied ? *supplied : romaw_afp_connect(address, port, &error);
    if (!session)
        return ROMlib_afp_file_error(error);
    uint16 remote_id, attributes;
    error = romaw_afp_open_volume_attributes(session, name, &remote_id, &attributes);
    if (error) {
        if (!supplied)
            romaw_afp_close(session);
        return ROMlib_afp_file_error(error);
    }
    VCBExtra* mounted = (VCBExtra*)NewPtrSysClear(sizeof *mounted);
    if (!mounted) {
        romaw_afp_close_volume(session, remote_id);
        if (!supplied)
            romaw_afp_close(session);
        return memFullErr;
    }

    mounted->vcb.vcbVN[0] = length;
    memcpy(mounted->vcb.vcbVN + 1, mac_name, length);
    mounted->vcb.vcbVRefNum = CW(--ROMlib_nextvrn);
    mounted->vcb.vcbSigWord = CWC(0x4244);
    mounted->vcb.vcbDrvNum = CW(ROMlib_allocate_drive_number());
    mounted->vcb.vcbAtrb = attributes & 1 ? CWC(VHARDLOCKBIT) : 0;
    mounted->vcb.vcbAlBlkSiz = CLC(512);
    afp_mounts[slot].volume = mounted;
    afp_mounts[slot].session = session;
    afp_mounts[slot].remote_id = remote_id;
    afp_mounts[slot].attributes = attributes;
    afp_mounts[slot].address = address;
    afp_mounts[slot].port = port;
    memcpy(afp_mounts[slot].name, name, bytes + 1);
    const char* method;
    char* server = afp_mounts[slot].server;
    romaw_afp_server_login_info(address, port, server, &method);
    if (!server[0])
        snprintf(server, sizeof afp_mounts[slot].server, "%u.%u.%u.%u", address >> 24, (address >> 16) & 255,
                 (address >> 8) & 255, address & 255);
    Enqueue((QElemPtr)mounted, &VCBQHdr);
    if (supplied)
        *supplied = NULL;
    *reference = CW(mounted->vcb.vcbVRefNum);
    return noErr;
}

OSErr ROMlib_afp_register_volume(uint32 address, uint16 port, const char* name, INTEGER* reference)
{
    return register_volume(address, port, name, reference, NULL);
}

int ROMlib_finder_mount_afp_session(uint32_t address, uint16_t port, const char* name, romaw_afp_session** session)
{
    INTEGER reference;
    return register_volume(address, port, name, &reference, session);
}

/* Keep the same File Manager volume reference when an idle DSI session expires.
   Open forks have session-specific IDs and must be closed before reconnecting. */
static OSErr reconnect_catalog(unsigned slot)
{
    if (!romaw_afp_guest_session(afp_mounts[slot].session))
        return ioErr;
    if (mount_has_forks(slot))
        return ioErr;
    int32 error;
    romaw_afp_session* session = romaw_afp_connect(afp_mounts[slot].address, afp_mounts[slot].port, &error);
    if (!session)
        return ROMlib_afp_file_error(error);
    uint16 remote_id, attributes;
    error = romaw_afp_open_volume_attributes(session, afp_mounts[slot].name, &remote_id, &attributes);
    if (error) {
        romaw_afp_close(session);
        return ROMlib_afp_file_error(error);
    }
    romaw_afp_close(afp_mounts[slot].session);
    afp_mounts[slot].session = session;
    afp_mounts[slot].remote_id = remote_id;
    afp_mounts[slot].attributes = attributes;
    afp_mounts[slot].volume->vcb.vcbAtrb = attributes & 1 ? CWC(VHARDLOCKBIT) : 0;
    return noErr;
}

OSErr ROMlib_afp_mounted_catalog(VCB* volume, uint32 directory, CInfoPBPtr pb)
{
    int slot = mount_index(volume);
    if (slot < 0)
        return nsvErr;
    INTEGER index = CW(pb->hFileInfo.ioFDirIndex);
    if (index > 0) {
        OSErr error = ROMlib_afp_catalog_index(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory, pb);
        if (error != ioErr || romaw_afp_connected(afp_mounts[slot].session))
            return error;
        error = reconnect_catalog(slot);
        return error ? error
                     : ROMlib_afp_catalog_index(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory, pb);
    }
    char path[1024];
    int length = index < 0 ? 0 : encode_path(PPR(pb->hFileInfo.ioNamePtr), path, &directory);
    if (length < 0)
        return bdNamErr;
    if (directory == 1 && length == volume->vcbVN[0] && !memcmp(path, volume->vcbVN + 1, length)) {
        directory = 2;
        length = 0;
    }
    romaw_afp_entry entry;
    int32 result =
        romaw_afp_lookup(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory, path, length, &entry);
    if (result == ROMAW_AFP_TRANSPORT_ERROR && !romaw_afp_connected(afp_mounts[slot].session)) {
        OSErr error = reconnect_catalog(slot);
        if (error)
            return error;
        result =
            romaw_afp_lookup(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory, path, length, &entry);
    }
    return result ? ROMlib_afp_file_error(result) : copy_catalog(&entry, pb);
}

OSErr ROMlib_afp_dir_access(HParmBlkPtr block, BOOLEAN setting)
{
    const uint32 address = (uint32)CL((uint32)(uintptr_t)PP_RAW(block->ioParam.ioNamePtr));
    StringPtr name = PPR(block->ioParam.ioNamePtr);
    if (address && (!syn68k_memory_span(address, 1) || !syn68k_memory_span(address, name[0] + 1)))
        return paramErr;
    LONGINT default_directory = 2;
    VCB* volume = (VCB*)ROMlib_findvcb(CW(block->ioParam.ioVRefNum), name, &default_directory, TRUE);
    if (!volume)
        return nsvErr;
    const int slot = mount_index(volume);
    if (slot < 0)
        return paramErr;

    Byte* bytes = (Byte*)block;
    uint32 directory;
    memcpy(&directory, bytes + ROMlib_afp_access_directory, 4);
    directory = CL(directory);
    if (!directory)
        directory = default_directory;
    if (setting && (CW(volume->vcbAtrb) & VHARDLOCKBIT))
        return wPrErr;
    char path[1024];
    int length = encode_path(name, path, &directory);
    if (length < 0)
        return bdNamErr;
    if (directory == 1 && length == volume->vcbVN[0] && !memcmp(path, volume->vcbVN + 1, length)) {
        directory = 2;
        length = 0;
    }
    romaw_afp_directory_access access;
    if (setting) {
        memcpy(&access.owner, bytes + ROMlib_afp_access_owner, 4);
        memcpy(&access.group, bytes + ROMlib_afp_access_group, 4);
        memcpy(&access.rights, bytes + ROMlib_afp_access_rights, 4);
        access.owner = CL(access.owner);
        access.group = CL(access.group);
        access.rights = CL(access.rights);
        /* Do not replay an access change after an ambiguous transport failure. */
        const int32 status = romaw_afp_set_directory_access(afp_mounts[slot].session, afp_mounts[slot].remote_id,
                                                           directory, path, length, &access);
        return ROMlib_afp_file_error(status);
    }
    int32 result = romaw_afp_get_directory_access(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory,
                                                  path, length, &access);
    if (result == ROMAW_AFP_TRANSPORT_ERROR && !romaw_afp_connected(afp_mounts[slot].session)) {
        const OSErr status = reconnect_catalog(slot);
        if (status)
            return status;
        result = romaw_afp_get_directory_access(afp_mounts[slot].session, afp_mounts[slot].remote_id, directory,
                                               path, length, &access);
    }
    if (result)
        return ROMlib_afp_file_error(result);
    const uint32_t owner = CL(access.owner), group = CL(access.group), rights = CL(access.rights);
    bytes[ROMlib_afp_access_summary] = access.rights >> 24;
    memcpy(bytes + ROMlib_afp_access_owner, &owner, 4);
    memcpy(bytes + ROMlib_afp_access_group, &group, 4);
    memcpy(bytes + ROMlib_afp_access_rights, &rights, 4);
    return noErr;
}

INTEGER ROMlib_afp_foreign_privilege_model(const VCB* volume)
{
    const int slot = mount_index(volume);
    return slot >= 0 && (afp_mounts[slot].attributes & afp_supports_unix_privileges) ? 1 : 0;
}

OSErr ROMlib_afp_foreign_privileges(HParmBlkPtr block, BOOLEAN setting)
{
    Byte* bytes = (Byte*)block;
    uint32 name_address = CL((uint32)(uintptr_t)PP_RAW(block->ioParam.ioNamePtr)) & syn68k_address_mask;
    StringPtr name = name_address ? (StringPtr)SYN68K_TO_US(name_address) : NULL;
    if (name && (!syn68k_memory_span(name_address, 1) || !syn68k_memory_span(name_address, name[0] + 1)))
        return paramErr;
    LONGINT default_directory = 2;
    VCB* volume = (VCB*)ROMlib_findvcb(CW(block->ioParam.ioVRefNum), name, &default_directory, TRUE);
    if (!volume)
        return nsvErr;
    const int slot = mount_index(volume);
    if (!ROMlib_afp_foreign_privilege_model(volume))
        return paramErr;

    uint32 address, requested, directory;
    memcpy(&address, bytes + ROMlib_afp_foreign_buffer, 4);
    memcpy(&requested, bytes + ROMlib_afp_foreign_requested, 4);
    memcpy(&directory, bytes + ROMlib_afp_foreign_directory, 4);
    address = CL(address) & syn68k_address_mask;
    if ((int32)CL(requested) < ROMAW_AFP_UNIX_PRIVILEGES_SIZE || !address ||
        !syn68k_memory_span(address, ROMAW_AFP_UNIX_PRIVILEGES_SIZE))
        return paramErr;
    if (setting && (CW(volume->vcbAtrb) & VHARDLOCKBIT))
        return wPrErr;
    directory = directory ? CL(directory) : default_directory;
    char path[1024];
    int length = encode_path(name, path, &directory);
    if (length < 0)
        return bdNamErr;
    if (directory == 1 && length == volume->vcbVN[0] && !memcmp(path, volume->vcbVN + 1, length)) {
        directory = 2;
        length = 0;
    }
    Byte privileges[ROMAW_AFP_UNIX_PRIVILEGES_SIZE];
    int32_t result = romaw_afp_get_unix_privileges(afp_mounts[slot].session, afp_mounts[slot].remote_id,
                                                   directory, path, length, privileges);
    if (result == ROMAW_AFP_TRANSPORT_ERROR && !romaw_afp_connected(afp_mounts[slot].session)) {
        const OSErr status = reconnect_catalog(slot);
        if (status)
            return status;
        result = romaw_afp_get_unix_privileges(afp_mounts[slot].session, afp_mounts[slot].remote_id,
                                              directory, path, length, privileges);
    }
    if (result)
        return ROMlib_afp_file_error(result);
    if (setting) {
        /* A/UX PBSetForeignPrivs leaves the file owner and active-user summary alone. */
        memcpy(privileges + 4, (const Byte*)SYN68K_TO_US(address) + 4, 8);
        result = romaw_afp_set_unix_privileges(afp_mounts[slot].session, afp_mounts[slot].remote_id,
                                              directory, path, length, privileges);
        if (result)
            return ROMlib_afp_file_error(result);
    }
    else {
        uint32 rights;
        memcpy(&rights, privileges + 12, 4);
        rights = CL(rights);
        rights = CL((rights & 7) | ((rights >> 28) & 8));
        memcpy(privileges + 12, &rights, 4);
        memcpy(SYN68K_TO_US(address), privileges, sizeof privileges);
    }
    const uint32 actual = CLC(ROMAW_AFP_UNIX_PRIVILEGES_SIZE);
    memcpy(bytes + ROMlib_afp_foreign_actual, &actual, 4);
    return noErr;
}

OSErr ROMlib_afp_map_object(HParmBlkPtr block, BOOLEAN from_name)
{
    const uint32 volume_name = CL((uint32)(uintptr_t)PP_RAW(block->ioParam.ioNamePtr));
    StringPtr label = PPR(block->ioParam.ioNamePtr);
    if (volume_name && (!syn68k_memory_span(volume_name, 1) || !syn68k_memory_span(volume_name, label[0] + 1)))
        return paramErr;
    const VCB* volume = (VCB*)ROMlib_findvcb(CW(block->ioParam.ioVRefNum), label, NULL, TRUE);
    if (!volume)
        return nsvErr;
    const int slot = mount_index(volume);
    if (slot < 0)
        return paramErr;
    Byte* bytes = (Byte*)block;
    uint16 kind;
    uint32 address, id;
    memcpy(&kind, bytes + ROMlib_afp_object_type, 2);
    memcpy(&address, bytes + ROMlib_afp_object_name, 4);
    memcpy(&id, bytes + ROMlib_afp_object_id, 4);
    kind = CW(kind);
    address = CL(address);
    id = CL(id);
    if (!address || !syn68k_memory_span(address, from_name ? 1 : 32) ||
        (from_name ? kind != 3 && kind != 4 : kind != 1 && kind != 2))
        return paramErr;
    Byte* name = (Byte*)SYN68K_TO_US(address);
    if (from_name && (!*name || *name > 31 || !syn68k_memory_span(address, *name + 1)))
        return paramErr;
    Byte mapped[32];
    romaw_afp_session* session = afp_mounts[slot].session;
    int32 status = from_name ? romaw_afp_map_object_name(session, kind, name, &id) :
                               romaw_afp_map_object_id(session, kind, id, mapped);
    if (status == ROMAW_AFP_TRANSPORT_ERROR && !romaw_afp_connected(session)) {
        const OSErr recovered = reconnect_catalog(slot);
        if (recovered)
            return recovered;
        session = afp_mounts[slot].session;
        status = from_name ? romaw_afp_map_object_name(session, kind, name, &id) :
                             romaw_afp_map_object_id(session, kind, id, mapped);
    }
    if (status)
        return status == -5012 ? (OSErr)status : ROMlib_afp_file_error(status);
    if (from_name) {
        id = CL(id);
        memcpy(bytes + ROMlib_afp_object_id, &id, 4);
    }
    else
        memcpy(name, mapped, mapped[0] + 1);
    return noErr;
}

OSErr ROMlib_afp_login_info(HParmBlkPtr block)
{
    const VCB* volume = (VCB*)ROMlib_findvcb(CW(block->ioParam.ioVRefNum), NULL, NULL, TRUE);
    if (!volume)
        return nsvErr;
    const int slot = mount_index(volume);
    if (slot < 0)
        return paramErr;
    Byte* bytes = (Byte*)block;
    uint32 address;
    memcpy(&address, bytes + ROMlib_afp_object_name, 4);
    address = CL(address);
    if (!address || !syn68k_memory_span(address, 32))
        return paramErr;
    uint16_t method;
    const char* user;
    if (!romaw_afp_login_information(afp_mounts[slot].session, &method, &user))
        return paramErr;
    char name[256];
    const size_t length = strlen(user);
    const int encoded = length ? ROMlib_host_name_to_mac(user, length, name) : 0;
    if (encoded < 0)
        return bdNamErr;
    Byte* output = (Byte*)SYN68K_TO_US(address);
    const size_t amount = MIN(encoded, 31);
    output[0] = amount;
    if (amount)
        memcpy(output + 1, name, amount);
    method = CW(method);
    memcpy(bytes + ROMlib_afp_object_type, &method, 2);
    return noErr;
}

static int fork_slot(INTEGER reference)
{
    filecontrolblock* fcb = ROMlib_refnumtofcbp(reference);
    if (fcb)
        for (int i = 0; i < NFCB; ++i)
            if (afp_forks[i].fcb == fcb)
                return i;
    return -1;
}

BOOLEAN ROMlib_afp_is_fork(INTEGER reference)
{
    return fork_slot(reference) >= 0;
}

OSErr ROMlib_afp_open_with_deny(VCB* volume, uint32 directory, HParmBlkPtr pb, BOOLEAN resource, unsigned deny)
{
    int mount = mount_index(volume);
    if (mount < 0)
        return nsvErr;
    pb->ioParam.ioRefNum = 0;
    unsigned access;
    switch (pb->ioParam.ioPermssn) {
    case fsCurPerm:
        access = CW(volume->vcbAtrb) & VHARDLOCKBIT ? 1 : 3;
        break;
    case fsRdPerm:
        access = 1;
        break;
    case fsWrPerm:
        access = 2;
        break;
    case fsRdWrPerm:
    case fsRdWrShPerm:
        access = 3;
        break;
    default:
        return paramErr;
    }
    if ((access & 2) && (CW(volume->vcbAtrb) & VHARDLOCKBIT))
        return wPrErr;
    StringPtr name = PPR(pb->ioParam.ioNamePtr);
    if (!name || !name[0])
        return bdNamErr;
    if (pb->fileParam.ioDirID)
        directory = CL(pb->fileParam.ioDirID);

    int slot = 0;
    while (slot < NFCB && afp_forks[slot].fcb)
        ++slot;
    filecontrolblock* fcb = slot < NFCB ? ROMlib_getfreefcbp() : NULL;
    if (!fcb)
        return tmfoErr;

    char path[1024];
    int path_length = encode_path(name, path, &directory);
    if (path_length <= 0)
        return bdNamErr;
    romaw_afp_session* session = afp_mounts[mount].session;
    uint16 remote_volume = afp_mounts[mount].remote_id;
    romaw_afp_entry entry;
    int32 lookup = romaw_afp_lookup(session, remote_volume, directory, path, path_length, &entry);
    if (lookup)
        return ROMlib_afp_file_error(lookup);
    directory = entry.parent_id;
    if (entry.directory)
        return fnfErr;
    uint16 fork;
    uint32 length;
    int32 result = romaw_afp_open_fork(session, remote_volume, directory, entry.name, resource, access | deny, &fork, &length);
    if (pb->ioParam.ioPermssn == fsCurPerm && access == 3 && (result == -5000 || result == -5006 || result == -5031)) {
        access = 1;
        result = romaw_afp_open_fork(session, remote_volume, directory, entry.name, resource, access | deny, &fork, &length);
    }
    if (result)
        return ROMlib_afp_file_error(result);
    if (length > INT32_MAX) {
        romaw_afp_close_fork(session, fork);
        return posErr;
    }
    memset(fcb, 0, CW(FSFCBLen));
    fcb->fcbFlNum = CL(entry.node_id);
    fcb->fcbMdRByt = (resource ? RESOURCEBIT : 0) | ((access & 2) ? WRITEBIT : 0);
    fcb->fcbEOF = fcb->fcbPLen = CL(length);
    FIELD_ASSIGN_RAW(fcb->fcbVPtr, RM(volume));
    fcb->fcbDirID = CL(directory);
    unsigned display_length = MIN(name[0], sizeof fcb->fcbCName - 1);
    fcb->fcbCName[0] = display_length;
    memcpy(fcb->fcbCName + 1, name + 1, display_length);
    afp_forks[slot].fcb = fcb;
    afp_forks[slot].mount = mount;
    afp_forks[slot].remote_ref = fork;
    pb->ioParam.ioRefNum = CW((char*)fcb - (char*)MR(FCBSPtr));
    return noErr;
}

OSErr ROMlib_afp_open(VCB* volume, uint32 directory, HParmBlkPtr pb, BOOLEAN resource)
{
    return ROMlib_afp_open_with_deny(volume, directory, pb, resource, 0);
}

static int64 fork_position(const ioParam* pb, const filecontrolblock* fcb)
{
    switch (CW(pb->ioPosMode) & 3) {
    case fsAtMark:
        return CL(fcb->fcbCrPs);
    case fsFromStart:
        return (int32)CL(pb->ioPosOffset);
    case fsFromLEOF:
        return (int64)CL(fcb->fcbEOF) + (int32)CL(pb->ioPosOffset);
    case fsFromMark:
        return (int64)CL(fcb->fcbCrPs) + (int32)CL(pb->ioPosOffset);
    }
    return -1;
}

OSErr ROMlib_afp_read(ioParam* pb)
{
    int slot = fork_slot(CW(pb->ioRefNum));
    pb->ioActCount = 0;
    if (slot < 0)
        return rfNumErr;
    filecontrolblock* fcb = afp_forks[slot].fcb;
    int64 position = fork_position(pb, fcb);
    int32 count = CL(pb->ioReqCount);
    if (count < 0 || position < 0 || position > INT32_MAX)
        return posErr;
    if (!count)
        return noErr;
    uint32 size = CL(fcb->fcbEOF);
    if (position >= size)
        return eofErr;
    uint32 read_count = MIN((uint32)count, size - position);
    unsigned char* buffer = ROMlib_mactcp_memory(CL((uint32)PP_RAW(pb->ioBuffer)), read_count, TRUE);
    if (!buffer)
        return paramErr;
    uint32 done = 0;
    int32 result = 0;
    while (done < read_count && !result) {
        unsigned chunk = MIN(read_count - done, 65536), received = 0;
        result = romaw_afp_read_fork(afp_mounts[afp_forks[slot].mount].session, afp_forks[slot].remote_ref,
                                     position + done, buffer + done, chunk, &received);
        done += received;
        if (!result && received != chunk)
            result = -5009;
    }
    pb->ioActCount = CL(done);
    pb->ioPosOffset = fcb->fcbCrPs = CL(position + done);
    return result ? ROMlib_afp_file_error(result) : done < (uint32)count ? eofErr : noErr;
}

OSErr ROMlib_afp_write(ioParam* pb)
{
    int slot = fork_slot(CW(pb->ioRefNum));
    pb->ioActCount = 0;
    if (slot < 0)
        return rfNumErr;
    filecontrolblock* fcb = afp_forks[slot].fcb;
    if (!(fcb->fcbMdRByt & WRITEBIT))
        return wrPermErr;
    int64 position = fork_position(pb, fcb);
    int32 count = CL(pb->ioReqCount);
    if (count < 0 || position < 0 || position + count > INT32_MAX)
        return posErr;
    if (!count)
        return noErr;
    const unsigned char* buffer = ROMlib_mactcp_memory(CL((uint32)PP_RAW(pb->ioBuffer)), count, FALSE);
    if (!buffer)
        return paramErr;
    uint32 done = 0;
    int32 result = 0;
    while (done < (uint32)count && !result) {
        unsigned chunk = MIN((uint32)count - done, 65536), written;
        result = romaw_afp_write_fork(afp_mounts[afp_forks[slot].mount].session, afp_forks[slot].remote_ref,
                                      position + done, buffer + done, chunk, &written);
        done += written;
    }
    pb->ioActCount = CL(done);
    pb->ioPosOffset = fcb->fcbCrPs = CL(position + done);
    if (position + done > CL(fcb->fcbEOF))
        fcb->fcbEOF = fcb->fcbPLen = CL(position + done);
    return ROMlib_afp_file_error(result);
}

OSErr ROMlib_afp_set_eof(ioParam* pb)
{
    int slot = fork_slot(CW(pb->ioRefNum));
    if (slot < 0)
        return rfNumErr;
    filecontrolblock* fcb = afp_forks[slot].fcb;
    if (!(fcb->fcbMdRByt & WRITEBIT))
        return wrPermErr;
    int32 size = CL((uint32)(uintptr_t)pb->ioMisc);
    if (size < 0)
        return posErr;
    int32 result = romaw_afp_set_fork_size(afp_mounts[afp_forks[slot].mount].session, afp_forks[slot].remote_ref,
                                           !!(fcb->fcbMdRByt & RESOURCEBIT), size);
    if (!result) {
        fcb->fcbEOF = fcb->fcbPLen = CL(size);
        if (CL(fcb->fcbCrPs) > (uint32)size)
            fcb->fcbCrPs = CL(size);
    }
    return ROMlib_afp_file_error(result);
}

BOOLEAN ROMlib_afp_catalog_change(HParmBlkPtr pb, BOOLEAN hierarchical, unsigned command, OSErr* error)
{
    LONGINT directory = 2;
    StringPtr name = PPR(pb->ioParam.ioNamePtr);
    VCB* volume = (VCB*)ROMlib_findvcb(CW(pb->ioParam.ioVRefNum), name, &directory, TRUE);
    int slot = mount_index(volume);
    if (slot < 0)
        return FALSE;
    *error = wPrErr;
    if (CW(volume->vcbAtrb) & VHARDLOCKBIT)
        return TRUE;
    if (hierarchical && pb->fileParam.ioDirID)
        directory = CL(pb->fileParam.ioDirID);
    uint32 parent = directory, created;
    char path[1024], replacement[256];
    int length = encode_path(name, path, &parent);
    int new_length = 0;
    if (command == 28) {
        StringPtr dest = MR(pb->ioParam.ioMisc);
        if (dest && dest[0] && !memchr(dest + 1, ':', dest[0]))
            new_length = ROMlib_mac_name_to_utf8((const char*)dest + 1, dest[0], replacement, sizeof replacement);
    }
    *error = bdNamErr;
    if (length <= 0 || (command == 28 && (new_length <= 0 || new_length > 255)))
        return TRUE;
    int32 result = romaw_afp_change_catalog(afp_mounts[slot].session, afp_mounts[slot].remote_id, parent, command,
                                            path, length, command == 28 ? replacement : NULL, new_length,
                                            command == 6 ? &created : NULL);
    if (!result && command == 6)
        pb->fileParam.ioDirID = CL(created);
    *error = ROMlib_afp_file_error(result);
    return TRUE;
}

OSErr ROMlib_afp_set_finder_info(VCB* volume, uint32 directory, CInfoPBPtr pb)
{
    int slot = mount_index(volume);
    if (slot < 0)
        return nsvErr;
    if (CW(volume->vcbAtrb) & VHARDLOCKBIT)
        return wPrErr;
    char path[1024];
    int length = encode_path(PPR(pb->hFileInfo.ioNamePtr), path, &directory);
    if (length <= 0)
        return bdNamErr;
    romaw_afp_entry entry;
    romaw_afp_session* session = afp_mounts[slot].session;
    uint16 remote = afp_mounts[slot].remote_id;
    int32 result = romaw_afp_lookup(session, remote, directory, path, length, &entry);
    if (result)
        return ROMlib_afp_file_error(result);
    unsigned char info[32];
    memcpy(info, entry.directory ? (void*)&pb->dirInfo.ioDrUsrWds : (void*)&pb->hFileInfo.ioFlFndrInfo, 16);
    memcpy(info + 16, entry.directory ? (void*)&pb->dirInfo.ioDrFndrInfo : (void*)&pb->hFileInfo.ioFlXFndrInfo, 16);
    return ROMlib_afp_file_error(romaw_afp_set_finder_info(session, remote, directory, path, length, info));
}

OSErr ROMlib_afp_close_fork(INTEGER reference)
{
    int slot = fork_slot(reference);
    if (slot < 0)
        return rfNumErr;
    int32 result = romaw_afp_close_fork(afp_mounts[afp_forks[slot].mount].session, afp_forks[slot].remote_ref);
    afp_forks[slot].fcb->fcbFlNum = 0;
    memset(&afp_forks[slot], 0, sizeof afp_forks[slot]);
    return ROMlib_afp_file_error(result);
}

OSErr ROMlib_afp_set_position(ioParam* pb)
{
    int slot = fork_slot(CW(pb->ioRefNum));
    if (slot < 0)
        return rfNumErr;
    filecontrolblock* fcb = afp_forks[slot].fcb;
    int64 position = fork_position(pb, fcb);
    if (position < 0)
        return posErr;
    if (position > CL(fcb->fcbEOF))
        return eofErr;
    pb->ioPosOffset = fcb->fcbCrPs = CL(position);
    return noErr;
}

OSErr ROMlib_afp_open_wd(VCB* volume, uint32 directory, WDPBPtr pb)
{
    int mount = mount_index(volume);
    if (mount < 0)
        return nsvErr;
    if (pb->ioWDDirID)
        directory = CL(pb->ioWDDirID);
    char path[1024];
    int length = encode_path(PPR(pb->ioNamePtr), path, &directory);
    if (length < 0)
        return bdNamErr;
    romaw_afp_entry entry;
    int32 result =
        romaw_afp_lookup(afp_mounts[mount].session, afp_mounts[mount].remote_id, directory, path, length, &entry);
    if (result)
        return ROMlib_afp_file_error(result);
    if (!entry.directory)
        return dirNFErr;
    return ROMlib_mkwd(pb, (HVCB*)volume, entry.node_id, CL(pb->ioWDProcID));
}

static int profile_mount_file(char path[4096]);
static void mount_key(unsigned slot, char key[280]);

static OSErr unmount(VCB* volume, BOOLEAN publish)
{
    int mount = mount_index(volume);
    if (mount < 0)
        return nsvErr;
    for (unsigned i = 0; i < NFCB; ++i)
        if (afp_forks[i].fcb && afp_forks[i].mount == mount)
            return fBsyErr;

    if (publish) {
        char path[4096], expected[280], remembered[280];
        mount_key(mount, expected);
        if (profile_mount_file(path) && config_prefs_get(path, "AFP", "Mount", remembered, sizeof remembered) &&
            !strcmp(expected, remembered) && !config_prefs_set(path, "AFP", "Mount", NULL))
            return ioErr;
    }

    /* Remove local visibility even when the remote side has disconnected. */
    int32 result = romaw_afp_close_volume(afp_mounts[mount].session, afp_mounts[mount].remote_id);
    romaw_afp_close(afp_mounts[mount].session);
    for (wdentry *wd = (wdentry*)(MR(WDCBsPtr) + sizeof(INTEGER)),
                 *end = (wdentry*)(MR(WDCBsPtr) + CW(*(INTEGER*)MR(WDCBsPtr)));
         wd != end; ++wd)
        if ((VCB*)PPR(wd->vcbp) == volume)
            FIELD_ASSIGN_RAW(wd->vcbp, 0);
    Dequeue((QElemPtr)volume, &VCBQHdr);
    if (MR(DefVCBPtr) == volume) {
        VCB* first = (VCB*)PPR(VCBQHdr.qHead);
        HIDDEN_RAW_SET(DefVCBPtr_H, RM(first));
        DefVRefNum = first ? first->vcbVRefNum : 0;
        DefDirID = CLC(2);
    }
    if (afp_mounts[mount].drive_icon)
        DisposPtr(afp_mounts[mount].drive_icon);
    memset(&afp_mounts[mount], 0, sizeof afp_mounts[mount]);
    DisposPtr((Ptr)volume);
    return ROMlib_afp_file_error(result);
}

OSErr ROMlib_afp_unmount(VCB* volume)
{
    return unmount(volume, TRUE);
}

static uint16 mount_word(const unsigned char* data)
{
    return (uint16)data[0] << 8 | data[1];
}

static const unsigned char* mount_string(const unsigned char* record, unsigned size, unsigned field)
{
    unsigned offset = mount_word(record + field);
    if (!offset || offset >= size || record[offset] > size - offset - 1)
        return NULL;
    return record + offset;
}

static void mount_set_word(unsigned char* data, uint16 value)
{
    data[0] = value >> 8;
    data[1] = value;
}

OSErr ROMlib_afp_mount_info(ParmBlkPtr pb, BOOLEAN size_only)
{
    ROMlib_afp_sync_mount();
    const VCB* volume = (const VCB*)ROMlib_findvcb(CW(pb->ioParam.ioVRefNum), PPR(pb->ioParam.ioNamePtr), NULL, FALSE);
    int slot = mount_index(volume);
    OSErr error = paramErr;
    if (slot >= 0) {
        unsigned char record[512] = {0};
        unsigned length = 30;
        memcpy(record + 2, "afpm", 4);
        mount_set_word(record + 6, 0x80);
        int guest = romaw_afp_guest_session(afp_mounts[slot].session);
        mount_set_word(record + 10, guest ? 1 : 3);
        mount_set_word(record + 12, length);
        record[length++] = 0; /* AFP over TCP has no AppleTalk zone. */
        mount_set_word(record + 14, length);
        unsigned server_length = strlen(afp_mounts[slot].server);
        record[length++] = server_length;
        memcpy(record + length, afp_mounts[slot].server, server_length);
        length += server_length;
        mount_set_word(record + 16, length);
        memcpy(record + length, volume->vcbVN, volume->vcbVN[0] + 1);
        length += volume->vcbVN[0] + 1;
        for (unsigned field = 18; field <= 22; field += 2)
            mount_set_word(record + field, length);
        record[length++] = 0; /* No account name or passwords are published. */
        if (guest) {
            static const char guest_method[] = "No User Authent";
            mount_set_word(record + 26, length);
            record[length++] = sizeof guest_method - 1;
            memcpy(record + length, guest_method, sizeof guest_method - 1);
            length += sizeof guest_method - 1;
        }
        mount_set_word(record + 24, 1);
        mount_set_word(record + 28, length);
        record[length++] = 0;
        record[length++] = 1;
        record[length++] = 8;
        record[length++] = 2;
        uint32 address = afp_mounts[slot].address;
        mount_set_word(record + length, address >> 16);
        mount_set_word(record + length + 2, address);
        mount_set_word(record + length + 4, afp_mounts[slot].port);
        length += 6;
        uint32 pointer = CL((uint32)PP_RAW(pb->ioParam.ioBuffer));
        unsigned char* target = ROMlib_mactcp_memory(pointer, size_only ? 2 : length, TRUE);
        if (target) {
            if (size_only)
                mount_set_word(target, length);
            else {
                mount_set_word(record, length);
                memcpy(target, record, length);
            }
            error = noErr;
        }
    }
    pb->ioParam.ioResult = CW(error);
    return error;
}

OSErr ROMlib_afp_volume_mount(ParmBlkPtr pb, BOOLEAN async)
{
    /* AFPXVolMountInfo uses even 68K alignment, including its OSType. */
    uint32 pointer = CL((uint32)PP_RAW(pb->ioParam.ioBuffer));
    const unsigned char* record = ROMlib_mactcp_memory(pointer, 30, FALSE);
    OSErr error = paramErr;
    if (!record || memcmp(record + 2, "afpm", 4) || !(mount_word(record + 6) & 0x80))
        goto done;
    unsigned size = mount_word(record);
    if (size < 30 || !(record = ROMlib_mactcp_memory(pointer, size, FALSE)))
        goto done;
    const unsigned char* name = mount_string(record, size, 16);
    const unsigned char* user = mount_string(record, size, 18);
    const unsigned char* password = mount_string(record, size, 20);
    const unsigned char* volume_password = mount_string(record, size, 22);
    const unsigned char* method = mount_string(record, size, 26);
    if (!name || !name[0])
        goto done;
    if ((user && user[0]) || (password && password[0]) || (volume_password && volume_password[0]) ||
        (method && !((method[0] == 15 && !memcmp(method + 1, "No User Authent", 15)) ||
                     (method[0] == 14 && !memcmp(method + 1, "No User Authent", 14))))) {
        error = permErr;
        goto done;
    }
    if (!(mount_word(record + 24) & 1))
        goto done;
    unsigned offset = mount_word(record + 28);
    if (offset < 30 || offset > size - 2 || record[offset])
        goto done;
    unsigned count = record[offset + 1];
    offset += 2;
    char volume[1024];
    int bytes = ROMlib_mac_name_to_utf8((const char*)name + 1, name[0], volume, sizeof volume - 1);
    if (bytes <= 0)
        goto done;
    volume[bytes] = 0;
    for (unsigned index = 0; index < count; ++index) {
        if (size - offset < 2)
            break;
        const unsigned char* tag = record + offset;
        unsigned length = tag[0];
        if (length < 2 || length > size - offset)
            break;
        offset += length;
        if (!((tag[1] == 1 && length == 6) || (tag[1] == 2 && length == 8)))
            continue;
        uint32 address = (uint32)mount_word(tag + 2) << 16 | mount_word(tag + 4);
        uint16 port = length == 8 ? mount_word(tag + 6) : 548;
        if (!address || !port)
            continue;
        INTEGER reference;
        error = ROMlib_afp_register_volume(address, port, volume, &reference);
        if (!error) {
            pb->ioParam.ioVRefNum = CW(reference);
            break;
        }
    }
done:
    FAKEASYNC(pb, async, error);
}

static int profile_mount_file(char path[4096])
{
    return romaw_profile_path("AFP Mount.ini", path, 4096, NULL, 0);
}

static void mount_key(unsigned slot, char key[280])
{
    snprintf(key, 280, "%08lx:%u:%s", (unsigned long)afp_mounts[slot].address, afp_mounts[slot].port,
             afp_mounts[slot].name);
}

OSErr ROMlib_afp_publish_mount(INTEGER reference)
{
    int slot = mount_index((VCB*)ROMlib_vcbbyvrn(reference));
    if (slot < 0)
        return nsvErr;
    if (!romaw_afp_guest_session(afp_mounts[slot].session))
        return permErr;
    char path[4096], key[280];
    mount_key(slot, key);
    if (!profile_mount_file(path) || !config_prefs_set(path, "AFP", "Mount", key))
        return ioErr;
    return noErr;
}

void ROMlib_afp_sync_mount(void)
{
    static uint32 poll_at;
    static int polled;
    static INTEGER shared_reference;
    static char shared_key[280];
    uint32 now = TickCount();
    if (polled && (int32)(now - poll_at) < 0)
        return;
    polled = 1;
    poll_at = now + 120;
    char path[4096], key[280] = {0};
    if (!profile_mount_file(path))
        return;
    config_prefs_get(path, "AFP", "Mount", key, sizeof key);
    if (shared_reference) {
        VCB* current = (VCB*)ROMlib_vcbbyvrn(shared_reference);
        int slot = mount_index(current);
        if (slot >= 0) {
            if (!strcmp(key, shared_key))
                return;
            if (romaw_afp_guest_session(afp_mounts[slot].session) && unmount(current, FALSE) == fBsyErr)
                return;
        }
        shared_reference = 0;
    }
    if (!key[0])
        return;
    unsigned long address;
    unsigned port;
    int offset = 0;
    if (sscanf(key, "%8lx:%5u:%n", &address, &port, &offset) != 2 || offset < 11 || !address || !port || port > 65535 ||
        !key[offset] || strlen(key + offset) > 255)
        return;
    INTEGER reference;
    if (ROMlib_afp_register_volume(address, port, key + offset, &reference)) {
        poll_at = now + 600;
        return;
    }
    shared_reference = reference;
    strcpy(shared_key, key);
}

BOOLEAN ROMlib_afp_volume_source(const VCB* volume, char* source, size_t capacity)
{
    int slot = mount_index(volume);
    if (slot < 0)
        return FALSE;
    uint32 ip = afp_mounts[slot].address;
    snprintf(source, capacity, "afp://%u.%u.%u.%u:%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255,
             afp_mounts[slot].port);
    return TRUE;
}

int ROMlib_finder_is_afp(int16_t reference)
{
    return ROMlib_afp_is_volume((VCB*)ROMlib_vcbbyvrn(reference));
}

int16_t ROMlib_finder_afp_reference(uint32_t address, uint16_t port, const char* name)
{
    for (unsigned i = 0; i < afp_mount_limit; ++i)
        if (afp_mounts[i].volume && afp_mounts[i].address == address && afp_mounts[i].port == port &&
            !strcmp(afp_mounts[i].name, name))
            return CW(afp_mounts[i].volume->vcb.vcbVRefNum);
    return 0;
}

int ROMlib_finder_mount_afp(uint32_t address, uint16_t port, const char* name, int* publish_error)
{
    INTEGER volume;
    OSErr error = ROMlib_afp_register_volume(address, port, name, &volume);
    *publish_error = error ? noErr : ROMlib_afp_publish_mount(volume);
    if (!error) {
        char path[4096], endpoint[64];
        snprintf(endpoint, sizeof endpoint, "%u.%u.%u.%u:%u", address >> 24, (address >> 16) & 255,
                 (address >> 8) & 255, address & 255, port);
        if (profile_mount_file(path))
            config_prefs_set(path, "AFP", "Last Server", endpoint);
    }
    return error;
}
