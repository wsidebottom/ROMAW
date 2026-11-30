/*+===================================================================
  File:      desktop.c

  Summary:   Run the built-in Finder after classic Toolbox initialization.

  Classes:   None.

  Functions: ROMlib_desktop_set_entry, ROMlib_desktop_active,
             ROMlib_desktop_is_ui_thread, ROMlib_desktop_run, ROMlib_desktop_set_open,
             ROMlib_desktop_poll_mount.

  Origin:    Internal Finder startup separated from the existing Executor runtime
             native application bridge.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/

#include "rsys/common.h"
#include "rsys/application_instance.h"
#include "rsys/desktop.h"
#include "rsys/hfs.h"
#include "rsys/hostdialog.h"
#include "rsys/segment.h"

static int (*desktop_entry)(void);
static int (*desktop_open)(void);
static _Thread_local int desktop_ui_thread;

void ROMlib_desktop_set_entry(int (*entry)(void))
{
    desktop_entry = entry;
}

void ROMlib_desktop_set_open(int (*open)(void))
{
    desktop_open = open;
}

void ROMlib_desktop_poll_mount(void)
{
    static int processing;
    int mode;
    char* path;
    if (processing)
        return;
    processing = 1;
    while ((path = ROMlib_mount_instance_take(&mode))) {
        OSErr error = ROMlib_mount_image_mode(path, mode);
        if (!error && desktop_open && !desktop_open())
            ROMlib_mount_instance_finder();
        else if (error && error != -128) {
            char message[1200];
            snprintf(message, sizeof message, "Cannot mount this disk image (error %d). %s", error,
                     ROMlib_image_error());
            host_dialog_error(message);
        }
        free(path);
    }
    processing = 0;
}

int ROMlib_desktop_active(void)
{
    return desktop_entry != NULL;
}

int ROMlib_desktop_is_ui_thread(void)
{
    return desktop_ui_thread;
}

int ROMlib_desktop_run(void)
{
    if (!desktop_entry)
        return 0;
    desktop_ui_thread = 1;
    ROMlib_exit = TRUE;
    int status = desktop_entry();
    if (status) {
        fprintf(stderr, "Finder desktop exited with status %d\n", status);
        exit(2);
    }
    return 1;
}
