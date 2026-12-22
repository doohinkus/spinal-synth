# R6 slice B — User patches (OBJ_PATCH bank, SAVE TO, 72-stop walk)

Working paper, 2026-12-14. Parent: `PLAN.md` R6. Builds on slice A
(`R6-A-SETLIST.md`): the user bank rows have **the same 24-byte shape** as the factory table, so
`patch_load` doesn't care which half the number falls in.

## Landed 2026-12-20 (annotations against the paper as written)

- **The home moved: `0xDA000`, not `0xFA000`.** The paper's pair sits in update staging
  (`0xE0000..0xFC000`): `tools/build.py store_errors` refuses it (the store keeps to the data area,
  `0xFC000..0xFEFFF` or `0xE5000..0xE6FFF`), and the updater overwrites it on every install. The
  data area above the app is preserved; OBJ_PATCH took the free pair at `0xDA000`.
- **Open questions answered:** eight slots (the walk stays bearable; the format grows later for
  free), and the plain 8–17 ms erase window for SAVE TO — no `FM1B_ERASE_SLICED` trial: an amp swap
  may honestly go quiet.
- **`patch_t` is 39 bytes, not 24:** SPN5's `lfo_amt[3]` joined it (2026-12-19). The bank object is
  360 bytes (`PBAN`, n, eight 44-byte slots).
- The record stayed SPN4/SPN5: only the patch byte's load gate widened (to 72).


## What this slice is

Eight writeable patch slots beside the 64 factory ones: the hand saves what it's wearing, the unit
boots wearing it again, and the computer can read and write the whole bank as a file — names
included. The patch store object PLAN's R6 asks for, with CRC32 per patch.

## Facts the code gave us (verified 2026-12-14)

- `plat_store_save(obj, src, len)` / `plat_store_load`: two 4 KiB sectors (A/B) per object at the
  offset `APP_STORE_MAP` gives; `PLAT_STORE_MAX` 3840 bytes per object; −8 = pool full, nothing
  written. **Main loop only** — a write stops everything for a moment (one 8–17 ms erase window,
  the sound silenced first; `FM1B_ERASE_SLICED` can slice it to ~1 ms windows with the audio on,
  already documented in `plat.h` — worth a trial this slice, since SAVE is felt by the player).
- The map today is `{0xFC000, 0xDC000, 0xDE000}` for SETTINGS/PANEL/BLE. **0xFA000–0xFBFFF is the
  free pair right below SETTINGS** — slice A reserved it; that's OBJ_PATCH's home. The wider data
  area 0x97000..0xDFFFF (minus PANEL/BLE) sits untouched above, room for banks yet unimagined.
- Companion files (`fm1.toml companion = true` is already on): `APP_FILE_OBJS` lists store objects
  a computer may keep — today only `{OBJ_SETTINGS, PLAT_FK_SETTINGS, READ|WRITE, "settings"}`.
  Kinds include `PLAT_FK_BANK` and `PLAT_FK_PRESET`; writes arrive CRC-checked by the platform, and
  `app_file_changed(obj)` is the app's cue to re-read. `app_file_busy()` currently returns 0
  ("a file may come at any time") — keep it, and see the race note below.
- The host script already drives and counts MIDI (`midi [PORT] B0 B1 B2`, `expect midi_out`), and
  R5 slice D's `app_host_reboot` + flash-buffer plumbing makes a bank round-trip testable the same
  way
  the grid got tested.

## The bank

```c
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PATCH, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xFA000u}

/* the store's 232 bytes: */
typedef struct {
    uint32_t magic;                  /* "PBAN" */
    uint32_t n;                      /* 8 today; the format allows the 3840/28 ceiling */
    struct {
        patch_t p;                   /* slice A's 24 bytes, exactly */
        uint32_t crc;                /* CRC32 over the patch's 24 bytes — PLAN's per-patch CRC */
    } slot[8];
} patch_bank_t;                      /* 8 + 8*28 = 232 */
static patch_bank_t bank;            /* RAM mirror; flash writes happen at SAVE TO and file arrival */
```

- **8 slots** for the first ship (the row walks 64 + 8 = 72 stops). The format's ceiling is 137
  slots inside one object; growing it later costs no format change, only walk patience.
- `patch_load(n)`: `n < 64` reads `SETLIST[n]`; `n ≥ 64` reads `bank.slot[n-64]` **if its CRC
  passes**, else falls back to the RIFF seed face and says `PATCH EMPTY n`. A bad slot never
  bricks a walk.
- `app_init`: one `plat_store_load(OBJ_PATCH, …)` at boot, CRC-checked slot by slot; bad magic →
  an all-empty bank (defaults: slots carry the slice-A boot face, names `USER 1`…`USER 8`).

## The panel: one row and one press

- **PATCH row walks to 71**: 0..63 are the factory Setlist, 64..71 the user slots — the value
  column reads the slot's name, which from the factory is `USER 1` … `USER 8` (a name typed on the
  computer comes back out of the file and the panel shows and speaks *that* — the naming story is
  the file's, because the panel has no text entry).
- New **SAVE TO — USER n** row (row 9 of the band's page, after PATCH): a knob walks 1..8;
  **pressing SAVE writes the face the instrument is wearing** — the twenty macros, wave, fmode, kit,
  pattern, and the name it came in with — into that slot (CRC computed), then loads it (so the
  PATCH row lands on `USER n`), says `SAVED USER n`, lights nothing new (SAVE's dirty lamp already
  means the *band* changed; the bank wrote on the spot — it's a patch save, not a settings save).
- Why a row and not held-SAVE: held REC already owns the "destructive hold" gesture (clears the
  bar); a row states its target before the press lands, which matters when the press rewrites
  flash. The hold vocabulary stays one-deep.
- **Emptying**: no panel gesture (a mistake should not be able to wipe eight takes); the companion
  page deletes the file, and an empty OBJ_PATCH is an empty bank. One knowingly small hole: no way
  to rename a slot from the panel — names ride the file.

## The race, stated honestly

The render reads `mp` through `apply_*` paths only from the main loop today; the bank is main-loop
and file-context only — same as SETTINGS was in R5 slice D — so the one new truth is: a file write
during playback lands fine (`app_file_busy()` 0 is still true — the bank is never read in the
audio path), and `app_file_changed(OBJ_PATCH)` re-validates CRCs, re-loads the patch if the worn
one is a user slot, and marks the UI for redraw. `reboot` in the host forgets the RAM mirror
exactly like it forgot the grid (`app_host_reboot` joins the list).

## The record (no new magic)

Slice A's SPN4 `patch` byte already ranges 0..63; **B widens the load gate to < 72** — same size,
same magic, an SPN4 record from slice A stays valid. Nothing else in `settings_t` moves.

## Tests (host first)

- Bank round-trip through `reboot`: `patch 66`, `save to 3`, reboot, `expect patch == 68` — the
  worn face and the named slot both come out of the flash buffer, and the *clock* still doesn't.
- CRC honesty: scribble one byte of a slot inside the flash buffer (script: `bank_bad 2` — a small
  host-command addition mirroring R5 slice D's `riff_now` honesty), reboot: `PATCH EMPTY 3` said, the
  walk still visits 67..71, the *other* slots survive.
- SAVE TO row: walked, turned, its number spoken; a press writes the current face (a known macro
  turned first, then `patch 0` back, then load the user slot, `expect mac` says the turned value).
- Companion: the object lists with the right kind/flags (`tools/fm1_companion.py --list` against
  the emulator or host, whichever the settings-file test path already uses in R5 slice D's wake);
  a written file boots as the bank (`file_changed` path), with a bad file CRC refused whole.
- Screens: page 6 re-shot with nine rows; `words.tsv` gains `USER` spoken forms.
- Size: image +~1 KB (the bank plumbing), store untouched (a new 8 KiB flash home, not code);
  the SAVE pause measured on the unit — that's the `FM1B_ERASE_SLICED` trial's number.

## Non-goals

- Factory-bank *overwriting* — SETLIST is const, forever; a saved face lives in a user slot or not
  at all.
- More than 8 slots, banks-of-banks, per-song patch chains — R8's crate is where collections grow.
- MIDI CC names/maps — slice C, right next door, so the file naming story and the CC story don't
  fight.

## Open questions (flag before building)

1. **Sliced erase for SAVE TO** (`FM1B_ERASE_SLICED`): try it, measure the gap on the unit; default
   stays the plain 8–17 ms window (audio silence during a patch save is honest — the amp is being
   swapped, after all).
2. **Slot count 8 vs 16** — 8 keeps the walk bearable and the story small; the format costs
   nothing to grow. Proposed: 8, and let the ship pass (slice E) hear complaints.
