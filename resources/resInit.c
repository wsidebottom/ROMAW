/*+===================================================================
  File:      resInit.c

  Summary:   Implements res init support for classic Macintosh resources.

  Classes:   None.

  Functions: No externally linked function definitions.

  Origin:    Existing repository source in executor/src/resources; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1986 - 2000 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

/* Forward declarations in ResourceMgr.h (DO NOT DELETE THIS LINE) */

#include "rsys/common.h"

#include "ResourceMgr.h"
#include "QuickDraw.h"
#include "MemoryMgr.h"
#include "FileMgr.h"
#include "AliasMgr.h"
#include "FontMgr.h"

#include "rsys/resource.h"
#include "rsys/file.h"
#include "rsys/mman.h"
#include "rsys/flags.h"
#include "rsys/version.h"
#include "rsys/appearance.h"
#include "rsys/system_resources.h"
#include "rsys/notmac.h"
#include <sys/stat.h>
#if defined(_WIN32)
#include "rsys/winfont.h"
#endif

#if defined(_WIN32)
typedef struct {
    size_t budget;
    int strike_id;
} windows_font_install;

static int install_windows_font(const unsigned char* name, const void* face, void* context)
{
    static const INTEGER sizes[] = {12, 18, 24};
    static const unsigned count = sizeof sizes / sizeof sizes[0];
    windows_font_install* install = context;
    Handle strikes[sizeof sizes / sizeof sizes[0]] = {0};
    struct PACKED {
        FamRec header;
        INTEGER count_minus_one;
        INTEGER associations[sizeof sizes / sizeof sizes[0]][3];
    } family = {0};
    size_t used = sizeof family + sizeof(LONGINT);
    unsigned installed = 0;
    uint32 hash = 2166136261U;
    INTEGER family_id;
    Handle resource;

    if (install->budget < 8192 || FreeMemSys() < 128 * 1024)
        return 0;
    if (C_Get1NamedResource(TICK("FOND"), (StringPtr)name) ||
        C_Get1NamedResource(TICK("FONT"), (StringPtr)name) ||
        C_Get1NamedResource(TICK("NFNT"), (StringPtr)name))
        return 1;
    for (unsigned i = 1; i <= name[0]; ++i) {
        unsigned byte = name[i];
        if (byte >= 'A' && byte <= 'Z')
            byte += 'a' - 'A';
        hash = (hash ^ byte) * 16777619U;
    }
    /* Keep family IDs in a private range, with a stable ID for a given name
       unless it collides with an existing family. */
    for (unsigned i = 0; i < 10000; ++i) {
        family_id = 20000 + (hash % 10000 + i) % 10000;
        if (!C_Get1Resource(TICK("FOND"), family_id))
            break;
        if (i == 9999)
            return 0;
    }
    family.header.ffFlags = CWC(0x6000);
    family.header.ffFamID = CW(family_id);
    family.header.ffFirstChar = CWC(32);
    family.header.ffLastChar = CWC(255);
    family.header.ffVersion = CWC(1);
    family.count_minus_one = CW(count - 1);
    for (unsigned i = 0; i < count; ++i) {
        size_t length;
        unsigned char* bytes = ROMlib_win_font_strike(face, sizes[i], &length);
        if (!bytes)
            goto rollback;
        resource = length + sizeof(LONGINT) <= install->budget - used ? NewHandleSys(length) : NULL;
        if (resource)
            memcpy(STARH(resource), bytes, length);
        free(bytes);
        if (!resource)
            goto rollback;
        while (install->strike_id >= -32768 && C_Get1Resource(TICK("NFNT"), install->strike_id))
            --install->strike_id;
        if (install->strike_id < -32768) {
            DisposHandle(resource);
            goto rollback;
        }
        C_AddResource(resource, TICK("NFNT"), install->strike_id, (StringPtr)"\0");
        if (C_ResError() != noErr) {
            DisposHandle(resource);
            goto rollback;
        }
        strikes[installed++] = resource;
        family.associations[i][0] = CW(sizes[i]);
        family.associations[i][2] = CW(install->strike_id--);
        used += length + sizeof(LONGINT);
    }
    resource = NewHandleSys(sizeof family);
    if (resource) {
        memcpy(STARH(resource), &family, sizeof family);
        C_AddResource(resource, TICK("FOND"), family_id, (StringPtr)name);
        if (C_ResError() == noErr) {
            install->budget -= used;
            /* ReleaseResource writes new resources to the temporary System
               fork. The Font Manager can reload each strike when it is used. */
            C_ReleaseResource(resource);
            if (C_ResError() != noErr)
                return 0;
            for (unsigned i = 0; i < installed; ++i) {
                C_ReleaseResource(strikes[i]);
                if (C_ResError() != noErr)
                    return 0;
            }
            return 1;
        }
        DisposHandle(resource);
    }
rollback:
    while (installed) {
        Handle strike = strikes[--installed];
        C_RmveResource(strike);
        DisposHandle(strike);
    }
    return 1;
}

static void install_windows_fonts(void)
{
    INTEGER previous = C_CurResFile();
    BOOLEAN load = ResLoad;
    if (!ROMlib_win_fonts_enabled)
        return;
    /* Leave room for bundled resources below the fork's 24-bit data limit. */
    windows_font_install install = {8 * 1024 * 1024, -16385};
    C_UseResFile(CW(SysMap));
    C_SetResLoad(FALSE);
    ROMlib_win_font_families(install_windows_font, &install);
    C_SetResLoad(load);
    C_UseResFile(previous);
}
#endif

/* extracts an int32 from a string of the form [^(]*([0-9]*).*
 * () == 0, any invalid string == -1
 */

PRIVATE int32 extract_vers_num(Handle h)
{
    uint32 retval, old_retval;
    const char *p, *ep;
    boolean_t seen_left, seen_right, done;

    retval = old_retval = 0;
    seen_left = FALSE;
    seen_right = FALSE;
    done = FALSE;
    for (p = (char*)STARH(h), ep = p + GetHandleSize(h); !done && p < ep; ++p) {
        switch (*p) {
        case '(':
            if (seen_left)
                done = TRUE;
            else
                seen_left = TRUE;
            break;
        case ')':
            seen_right = TRUE;
            done = TRUE;
            break;
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            if (seen_left)
                retval = retval * 10 + *p - '0';
            if (retval < old_retval)
                done = TRUE;
            else
                old_retval = retval;
            break;
        default:
            if (seen_left)
                done = TRUE;
            break;
        }
    }
    if (!seen_right)
        retval = -1;
    return retval;
}

P0(PUBLIC pascal trap, INTEGER, InitResources)
{
    /* Initialize globals */
    ZONE_SAVE_EXCURSION(SysZone, {
        Handle versh;
        int32 versnum;

        ROMlib_setreserr(noErr);
        str255assign(SysResName, SYSMACNAME);
        SysMap = CW(ROMlib_open_embedded_system());

        if (SysMap == CWC(-1)) {
            fprintf(stderr, "Unable to initialize embedded System resources\n");

            exit(1);
        }

        HIDDEN_RAW_SET(SysMapHndl_H, TopMapHndl);
        ROMlib_invalar();
        SetResLoad(TRUE);
        versh = GetResource(TICK("vers"), 1);
        versnum = extract_vers_num(versh);
        if (versnum < MINIMUM_SYSTEM_FILE_NEEDED)
            system_file_version_skew_p = TRUE;

        ROMlib_set_appearance();
        {
            char path[sizeof "/ROMAW.rsrc" + strlen(ROMlib_startdir)];
            struct stat info;
            int fd;
            INTEGER fonts;

            sprintf(path, "%s/ROMAW.rsrc", ROMlib_startdir);
            fd = open(path, O_RDONLY | O_BINARY);
            if (fd < 0)
                gui_fatal("Unable to open ROMAW fonts: %s", path);
            if (fstat(fd, &info) || info.st_size < 30 || info.st_size > 16 * 1024 * 1024) {
                close(fd);
                gui_fatal("Invalid ROMAW font suitcase: %s", path);
            }
            fonts = ROMlib_open_internal_resource(fd, info.st_size);
            if (fonts == -1)
                gui_fatal("Unable to load ROMAW font suitcase: %s", path);
            ROMlib_install_font_resources(fonts);
            CloseResFile(fonts);
        }
        {
            INTEGER volume;
            LONGINT directory;
            if (FindFolder((INTEGER)0x8000, kFontFolderType, FALSE, &volume, &directory) == noErr) {
                for (INTEGER index = 1; index > 0; ++index) {
                    CInfoPBRec info;
                    Str255 name;
                    INTEGER fonts;
                    memset(&info, 0, sizeof info);
                    PP_ASSIGN(info.hFileInfo.ioNamePtr, (StringPtr)name);
                    info.hFileInfo.ioVRefNum = volume;
                    info.hFileInfo.ioDirID = directory;
                    info.hFileInfo.ioFDirIndex = CW(index);
                    if (PBGetCatInfo(&info, FALSE) != noErr)
                        break;
                    /* Older builds installed their bundled fonts under this name. */
                    if ((info.hFileInfo.ioFlAttrib & 0x10) ||
                        !memcmp(name, "\013ROMAW Fonts", sizeof "\013ROMAW Fonts" - 1))
                        continue;
                    fonts = HOpenResFile(CW(volume), CL(directory), name, fsRdPerm);
                    if (fonts != -1) {
                        ROMlib_install_font_resources(fonts);
                        CloseResFile(fonts);
                    }
                }
            }
        }
#if defined(_WIN32)
        install_windows_fonts();
#endif
        ROMlib_load_system_preferences();
    });

    return CW(SysMap);
}

P0(PUBLIC pascal trap, void, RsrcZoneInit) /* no op */
{
}
