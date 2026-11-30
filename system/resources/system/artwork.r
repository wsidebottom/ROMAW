/*+===================================================================
  File:      artwork.r

  Summary:   Shared editable icon and cursor resource declarations.

  Classes:   None.

  Functions: No explicitly exported functions.

  Origin:    Executor resource sources, migrated from the shared resource catalog.
             Installed Executor System resources.

  Copyright and Legal notices: Applicable repository license: COPYING.
===================================================================+*/

data 'CURS' (1) {
    $$read("curs_beam.cur")
};

data 'CURS' (2) {
    $$read("curs_cross.cur")
};

data 'CURS' (3) {
    $$read("curs_plus.cur")
};

data 'CURS' (4) {
    $$read("curs_watch_1.cur")
};

/* Macintosh hierarchy/root icon, using ROMAW's shared computer artwork. */
data 'ICN#' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'ics#' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'icl4' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'icl8' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'ics4' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'ics8' (-16482, purgeable) {
    $$read("type_macs.icns")
};

data 'ICN#' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'ICN#' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'ICN#' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'ICN#' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'ICN#' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'ICN#' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'ICN#' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'ICN#' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'ICN#' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'ICN#' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'ICN#' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'ICN#' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'ICN#' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'ICN#' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'ICN#' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'ICN#' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'ICN#' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'ICN#' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'ICN#' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'ICN#' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'ICN#' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'ICN#' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'ICON' (0, purgeable) {
    $$read("stop.icns")
};

data 'ICON' (1, purgeable) {
    $$read("message.icns")
};

data 'ICON' (2, purgeable) {
    $$read("warning.icns")
};

data 'SICN' (-15744) {
    $$read("type_generic.icns")
    $$read("fold_generic.icns")
    $$read("apple.icns")
    $$read("fold_open.icns")
    $$read("type_APPL.icns")
    $$read("SICN--15744-5.icns")
};

/* Down arrow used by classic control-panel pop-up buttons. */
data 'SICN' (-3990, purgeable) {
    $"0000 0000 0000 0000 0000 0000 1FF0 0FE0"
    $"07C0 0380 0100 0000 0000 0000 0000 0000"
};

data 'icl4' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'icl4' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'icl4' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'icl4' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'icl4' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'icl4' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'icl4' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'icl4' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'icl4' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'icl4' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'icl4' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'icl4' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'icl4' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'icl4' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'icl4' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'icl4' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'icl4' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'icl4' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'icl4' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'icl4' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'icl4' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'icl4' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'icl8' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'icl8' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'icl8' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'icl8' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'icl8' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'icl8' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'icl8' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'icl8' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'icl8' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'icl8' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'icl8' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'icl8' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'icl8' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'icl8' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'icl8' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'icl8' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'icl8' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'icl8' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'icl8' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'icl8' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'icl8' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'icl8' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'ics#' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'ics#' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics#' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'ics#' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'ics#' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'ics#' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'ics#' (-3992, purgeable) {
    $$read("-3992_desktopIconResource.icns")
};

data 'ics#' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'ics#' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'ics#' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'ics#' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'ics#' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'ics#' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'ics#' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'ics#' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics#' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'ics#' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'ics#' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'ics#' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'ics#' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'ics#' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'ics#' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'ics#' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'ics4' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'ics4' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics4' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'ics4' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'ics4' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'ics4' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'ics4' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'ics4' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'ics4' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'ics4' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'ics4' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'ics4' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'ics4' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'ics4' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics4' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'ics4' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'ics4' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'ics4' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'ics4' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'ics4' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'ics4' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'ics4' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'ics8' (-4000, purgeable) {
    $$read("type_generic.icns")
};

data 'ics8' (-3999, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics8' (-3998, purgeable) {
    $$read("-3998_floppyIconResource.icns")
};

data 'ics8' (-3996, purgeable) {
    $$read("type_APPL.icns")
};

data 'ics8' (-3994, purgeable) {
    $$read("fold_private.icns")
};

data 'ics8' (-3993, purgeable) {
    $$read("-3993_trashIconResource.icns")
};

data 'ics8' (-3991, purgeable) {
    $$read("type_dfil_2.icns")
};

data 'ics8' (-3989, purgeable) {
    $$read("-3989_genericEditionFileIconResource.icns")
};

data 'ics8' (-3985, purgeable) {
    $$read("-3985_genericStationeryIconResource.icns")
};

data 'ics8' (-3984, purgeable) {
    $$read("-3984_fullTrashIconResource.icns")
};

data 'ics8' (-3983, purgeable) {
    $$read("fold_system.icns")
};

data 'ics8' (-3982, purgeable) {
    $$read("fold_apple.icns")
};

data 'ics8' (-3981, purgeable) {
    $$read("fold_startup.icns")
};

data 'ics8' (-3980, purgeable) {
    $$read("fold_generic.icns")
};

data 'ics8' (-3979, purgeable) {
    $$read("fold_drop.icns")
};

data 'ics8' (-3978, purgeable) {
    $$read("fold_shared.icns")
};

data 'ics8' (-3977, purgeable) {
    $$read("fold_mounted.icns")
};

data 'ics8' (-3976, purgeable) {
    $$read("fold_cdev.icns")
};

data 'ics8' (-3975, purgeable) {
    $$read("fold_print.icns")
};

data 'ics8' (-3974, purgeable) {
    $$read("fold_prefs.icns")
};

data 'ics8' (-3973, purgeable) {
    $$read("fold_init.icns")
};

data 'ics8' (-3971, purgeable) {
    $$read("type_pref.icns")
};

data 'ICN#' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'icl4' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'icl8' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'ics#' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'ics4' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'ics8' (-3995, purgeable) {
    $$read("mount_drive_mac.icns")
};

data 'ICN#' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'icl4' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'icl8' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'ics#' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'ics4' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'ics8' (-3972, purgeable) {
    $$read("mount_afp.icns")
};

data 'ICN#' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'icl4' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'icl8' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'ics#' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'ics4' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'ics8' (-16455, purgeable) {
    $$read("ROMAW_volume.icns")
};

data 'cicn' (0, purgeable) {
    $$read("stop.icns")
};

data 'cicn' (1, purgeable) {
    $$read("message.icns")
};

data 'cicn' (2, purgeable) {
    $$read("warning.icns")
};
