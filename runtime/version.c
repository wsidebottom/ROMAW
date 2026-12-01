/*+===================================================================
  File:      version.c

  Summary:   Implements version support for Macintosh startup, traps and runtime services.

  Classes:   None.

  Functions: ROMlib_set_system_version, ROMlib_update_system_vers

  Origin:    Existing repository source in executor/src/runtime; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1996 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#include "rsys/common.h"
#include "rsys/version.h"
#include "rsys/gestalt.h"
#include "rsys/prefs.h"
#include "rsys/resource.h"

#include "ResourceMgr.h"
#include "MemoryMgr.h"

/* The application version identifies the exact source commit. */
const char ROMlib_romaw_version[] = ROMAW_VERSION;

char* ROMlib_romaw_full_name = ROMAW_VERSION;

static boolean_t system_vers_active;

static void update_version_resource(OSType type, INTEGER id, const char* bytes, int length)
{
    INTEGER saved_map = CurMap;
    CurMap = SysMap;
    Handle h = C_Get1Resource(type, id);
    CurMap = saved_map;
    /* Editable System overrides may remove a version resource or leave its
       handle unloaded. Version reporting must not dereference either case. */
    if (!h)
        return;
    LoadResource(h);
    if (!STARH(h))
        return;
    HUnlock(h); /* safe to do -- app not running */
    SetHandleSize(h, length);
    if (MemErr != noErr || !STARH(h))
        return;
    memcpy(STARH(h), bytes, length);
    if (type == TICK("STR "))
        *(char*)STARH(h) = length - 1;
}

#define UPDATE_RES(typ, id, fmt, args...)               \
    do {                                                \
        char str[1024];                                 \
        int len = snprintf(str, sizeof str, fmt, args); \
        if (len > 0 && len < sizeof str)                \
            update_version_resource(typ, id, str, len); \
    } while (0)

void ROMlib_update_system_vers(Handle h, INTEGER id)
{
    /* InitResources reads the original build stamp before setting the emulated version. */
    if (!system_vers_active)
        return;

    const unsigned major = system_version >> 8;
    const unsigned minor = (system_version >> 4) & 15;
    const unsigned revision = system_version & 15;
    unsigned char version[128] = {
        (major / 10 << 4) | (major % 10), (minor << 4) | revision, 0x80, 0, 0, 0,
    };
    const int short_length = snprintf((char*)version + 7, sizeof(version) - 7, "%u.%u.%u", major, minor, revision);
    version[6] = short_length;
    const size_t long_offset = 7 + short_length;
    const int long_length = id == 1 ? snprintf((char*)version + long_offset + 1, sizeof(version) - long_offset - 1,
                                               "%u.%u.%u ROMAW v" ROMAW_RELEASE_VERSION " " ROMAW_GIT_COMMIT, major, minor,
                                               revision)
                                    : snprintf((char*)version + long_offset + 1, sizeof(version) - long_offset - 1,
                                               "System %u.%u Version %u.%u.%u", major, minor, major, minor, revision);
    version[long_offset] = long_length;

    const SignedByte state = HGetState(h);
    HUnlock(h);
    SetHandleSize(h, long_offset + 1 + long_length);
    if (MemErr == noErr)
        memcpy(STARH(h), version, long_offset + 1 + long_length);
    HSetState(h, state);
}

static void refresh_system_vers(INTEGER id)
{
    const INTEGER saved_map = CurMap;
    CurMap = SysMap;
    Handle h = C_Get1Resource(TICK("vers"), id);
    CurMap = saved_map;
    if (h) {
        LoadResource(h);
        if (STARH(h))
            ROMlib_update_system_vers(h, id);
    }
}

PUBLIC void ROMlib_set_system_version(uint32 version)
{
    static uint32 old_version = -1;

    if (version != old_version) {
        int major, minor;

        enum { MINOR_MASK = 0xF };

        system_version = version;
        SysVersion = CW(version);
        system_vers_active = TRUE;

        major = version >> 8;
        minor = (version >> 4) & MINOR_MASK;
        gestalt_set_system_version(version);

        UPDATE_RES(TICK("STR "), 0,
                   "XROMAW System Software, "
                   "version %d.%d\r\r\r\xa9 ARDI 1986-2000\r"
                   "All rights reserved.",
                   major, minor);

        refresh_system_vers(1);
        refresh_system_vers(2);

        old_version = version;
    }
}
