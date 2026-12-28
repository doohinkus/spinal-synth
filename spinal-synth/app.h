/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* Spinal Synth: a metal riff machine for the FM-1, started from the fm1-base template.
 * This header is the app's half of the contract with the platform (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SPINAL SYNTH"
#define APP_SPLASH_RGB RGB(235, 235, 235)   /* the logo splash's white field: red is eleven's alone */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 212u)       /* the body band is 212 tall (the keys band retired into it,
                                          * R6); gfx.c's default 144 is the fork-era default, not ours */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_SYSEX                        /* app_sysex: the crate exchange over USB-MIDI (R8 slice 3, app.c) */
#define APP_CPU_KHZ                      /* plat_cpu_khz(): the clock's own readback, for the gate's header line */
#define APP_BTDEV                        /* Bluetooth MIDI devices (lib/btdev.h) */
#define APP_REDRAW                       /* the mirror asks: paint the whole panel again (device/mirror.c, plat.h) */
void app_redraw(void);
#define APP_BLE_AT_BOOT (!template_ble_off())   /* Bluetooth at power-on: as the player left it (REC held) */
int template_ble_off(void);

/* the store: the app's objects, the panel calibration (the platform's) and Bluetooth's address and pairing among
 * them, and their flash offsets. OBJ_PATCH (R6 slice B) is the user bank at 0xDA000: the data area above the app
 * is the only place a saved object survives an update (the staging region 0xE0000.. up is overwritten by every
 * install), and 0xFA000, the paper's first pick, is in that staging region and refused by the store's check */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PATCH, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}

/* R8 slice 2: the Bootleg Crate, the records in the flash data area (docs/RECORDS.md, crate.h). 32 slots of
 * 8 KiB (two 4 KiB sectors each) from the data area's start: [0x97000, 0xD7000). It is plain data, not a store
 * object (records run to 7428 bytes; PLAT_STORE_MAX is 3840) and not a resource region (the update loader
 * rewrites those): the main data area survives every install. The 3 sectors [0xD7000, 0xDA000) stay spare; the
 * lowest store object is OBJ_PATCH at 0xDA000. app.c asserts all of this at compile time */
#define APP_CRATE_BASE      0x97000u
#define APP_CRATE_SLOTS     32u
#define APP_CRATE_SLOT_SIZE 0x2000u

/* the objects a computer may keep as files (fm1.toml companion = true: web/companion, tools/fm1_companion.py): object,
 * kind, what it may do, the file's name. Never OBJ_PANEL (the unit's own) or OBJ_BLE (this FM-1's pairings) */
#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}, \
                       {OBJ_PATCH, PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "patches"}}
int app_file_busy(void);                 /* 1: no file written now (playing) */
void app_file_changed(uint32_t obj);     /* the computer wrote obj: load it again */

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved settings (or defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */

/* the host simulator's checks (host/plat_host.c "expect"): octave, wave, note (-1 none), dirty, turnsN */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);

/* the host simulator's own script words (host/plat_host.c "the app's own commands"): R5's grid, so
 * the grammar is tested through the same header the firmware runs. The whole line is plat_host_line. */
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);

/* what the app forgets when RAM does (host "reboot"/"crash"/"power", app.c): R5 slice D needs it,
 * or the persistence test would pass on a grid that never left the simulator's RAM at all */
#define APP_HOST_REBOOT
void app_host_reboot(void);
