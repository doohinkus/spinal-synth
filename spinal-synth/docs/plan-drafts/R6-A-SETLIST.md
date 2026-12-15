# R6 slice A — The Setlist (patch table, PATCH row, SPN4)

Working paper, 2026-12-14. Parent: `PLAN.md` R6. Lands before the user-patch store (slice B),
the MIDI maps (slice C) and the ship pass (slice E).

## What this slice is

The 64 factory patches ("The Setlist") compiled in as seed data, a way to walk and load them from
the panel, and the choice persisted so the unit boots wearing the patch you left it in. No new
store object yet — the factory bank is code flash; the user-patch bank (OBJ_PATCH, CRC32 per patch)
is slice B's job.

## Facts the code gave us (verified 2026-12-14)

- A patch's whole content already exists: the **20 macros** (`mp[NPAGES][4]`, int8 0–11), the
  **wave** (drives `P_UNI`/`P_GLIDE` in `apply_preset`), and **fmode** (`P_FMODE`, LADDER/BAND/HIGH).
  Nothing else is per-face: scale lock, tonic, kit, grid and tempo are the *band*, not the patch.
- `MP_RIFF` / `MP_BOTTOM` are exactly two patches already, and `apply_preset()` is the loader.
- The encoders have **no push** — `plat.h` gives only `plat_enc()` detents. Selection must ride
  turns and the 14 buttons.
- `settings_t` is 144 bytes with **no spare field** (4 + 12 + 128). Adding a patch number changes
  the record's size → a new magic, and per the decisions, nothing migrates: one knowingly-paid
  reset again (the R5 slice D precedent — an old record fails the size check and defaults).
- Flash geography: the store lives in 0x97000..0xDFFFF plus the map at 0xFC000 (SETTINGS), 0xDC000
  (PANEL), 0xDE000 (BLE); each object is two 4 KiB sectors. **0xFA000–0xFBFFF is free** — that is
  slice B's OBJ_PATCH home, reserved by this plan, unused by this slice.
- `PLAT_STORE_MAX` is 3840 B per object — slice B's user bank (8 slots × 24 B + names + CRC32)
  fits with room; the factory bank doesn't need the store at all.

## The patch record (code flash, `const`)

```c
typedef struct {
    char name[12];        /* spoken and shown: "GOES TO 11", padded */
    uint8_t mp[5][4];     /* the twenty macros, 0..11 */
    uint8_t wave;         /* which face the engine wears: 0 RIFF, 1 BIG BOTTOM */
    uint8_t fmode;        /* 0 ladder, 1 band, 2 high */
    uint8_t kit;          /* DECIDED 2026-12-14: the patch owns the drum face ... */
    uint8_t pat;          /* ... the kit's name and the pattern go with the sound */
} patch_t;                /* 24 bytes exactly; 64 of them = 1536 B in .rodata */
static const patch_t SETLIST[64];
```

- **Patches 0 and 1 are RIFF and BIG BOTTOM** — today's `MP_RIFF`/`MP_BOTTOM` verbatim, renamed
  `THE RIFF` and `BIG BOTTOM`. The PRESET wave toggle keeps its exact current behavior: it is
  walking between slots 0 and 1. Nothing in the current tests changes meaning.
- Slots 2..63: the Setlist proper. Names go through `words.tsv` so the reader can speak them.
- Seed names from PLAN ("Goes To 11, Big Bottom, Stonehenge 18\", Sex Farm Funk, Lick My Love Pump,
  Exploding Drummer, Hello Cleveland!, None More Black, …"); the full 64 get drafted in the slice,
  grouped roughly: riffs, leads, basses, pads/oddities. Each name's numbers are hand-set from the
  engine, not randomized — COMBUSTION is the random one.

## The UI: a PATCH row on the band's page

The settings page already knows how to cycle names under a knob (KIT, DRUMS). The patch picker is
row seven:

- **PATCH — GOES TO 11** (name in the value column, like KIT/DRUMS).
- A turn (any of ALGO/K1–K4 on the row) walks the 64 with the usual **±1 detent — decided
  2026-12-14**: no acceleration, no banks; the row behaves exactly like KIT and DRUMS, sixty-four
  stops, wrapping (past 63 comes 0, THE RIFF). The load happens on the turn: `patch_load(n)` —
  seed `mp`, push all pages, set wave + fmode, **set the kit and the pattern** (`eng_kit`,
  `seq_pat`, so the row's KIT and DRUMS faces come along with the patch — decided 2026-12-14: the
  patch owns the drum face), `set_dirty` (the number rides the record at SAVE), say `PATCH <name>`.
- The KIT and DRUMS rows stay live after a load: they are the patch's *starting* face, not a
  lock — turn KIT after loading BLAST and you wear BLAST's kick with your own choice. SAVE records
  what was actually worn (it already copies the live values).
- The header's wave line shows the patch name while a patch outside 0/1 is loaded? No — keep the
  header as it is (`WAVE RIFF/BOTTOM`); the row, the `say`, and (lens/settings aside) the header's
  message line carry the name. Cheapest pixels.

PRESET after a patch load: stays the walk between slots 0 and 1. Loading a patch and pressing
PRESET takes you home to THE RIFF / BIG BOTTOM. That is coherent — PRESET is "the two faces you
came with" — and keeps every existing test true.

## The record: SPN3 → SPN4

- `settings_t` grows one field: `uint8_t patch;` (+ pad) — 144 → 148 bytes. **Amended 2026-12-14
  (slice D):** the same growth carries `uint8_t swing, gate;` too — 144+3 fits the padded 148 —
  unused until slice D gives them rows, so **SPN4 stays R6's one and only paid reset**.
- `SET_MAGIC` becomes `"SPN4"`. An SPN3 record fails the size/magic check and defaults: the paid
  reset is the house pattern (R5 slice D did exactly this; the boot riff and defaults return).
- `settings_load()` gains the range check (`patch < 64`); on load, `app_init` calls
  `patch_load(set.patch)` instead of `apply_preset()` (which stays as the slot-0/1 special case —
  `patch_load` *is* the generalization of it).
- **Boot order keeps SAVE's truth**: `patch_load` wears the patch's kit and pattern, then
  `settings_apply()` puts the record's own saved kit/pat face back on top — which is exactly what
  SAVE copied at save time, so a reboot restores the state the hand left, patch and overrides
  alike. A patch whose drums were turned off afterward stays off.
- Companion file path unchanged: the patch number rides the settings file for free (APP_FILE_OBJS
  already ships OBJ_SETTINGS), so **typing/loading a patch list from the computer works already**.

## Tests (host first, per the house rule)

- `tests/basic.txt`, new section: the PATCH row is walked (SELECT to row 7, detent, `expect`), the
  wrap 63→0 and 0→63, `PATCH <name>` said, loading moves a known macro (`expect mac page slot` —
  a new expect), loading a patch lands its kit and pattern (the KIT/DRUMS rows answer with the
  patch's faces), turning KIT afterward sticks — and survives SAVE + `reboot` (the boot-order
  paragraph above), PRESET still says WAVE RIFF/BOTTOM and lands on slots 0/1, SPN4 round-trips the
  patch number through `reboot`, and an SPN3-shaped old record defaults (magic refused).
- Table integrity checks, run in the suite like the grid counts: every name non-empty, every macro
  0..11, fmode < 3, wave < 2, kit < KIT_N, pat < DRUMS_N, the 64 entries distinct enough (names
  unique).
- `tests/screens.txt`: the page-6 shot re-taken with seven rows; maybe a `screen-patch.png`.
- CPU: none of this touches the render; engbench unchanged. Sizes: +1536 B .rodata, +4 B record.

## Non-goals (kept for later R6 slices)

- User patches / writeable bank (OBJ_PATCH at 0xFA000, CRC32 per patch, SAVE TO SLOT) — slice B.
- MIDI CC maps and grid MIDI out — slice C.
- Manual/site/words full rewrite and the ship build — slice E.

## Open questions — none, decided 2026-12-14

1. **Walking 64 patches** → plain **±1**, the row behaves exactly like KIT and DRUMS. No
   acceleration, no banks; if the turning proves tedious on the unit, slice B can add coarse motion
   without changing anything above.
2. **What a patch owns** → **the drum face goes with the sound**: every patch names its kit and
   pattern (`patch_t.kit`, `patch_t.pat`). Patches 0 and 1 carry today's defaults (ANALOG, GALLOP),
   so PRESET's world is untouched. The KIT/DRUMS rows remain live overrides after a load, and the
   record — not the patch — is the boot truth for what was actually worn (see the boot-order note).

## Slice B inherits

The user-patch bank now has the same 24-byte shape as the factory rows — one table in flash, one in
the store, `patch_load` doesn't care which. OBJ_PATCH keeps its reserved home at 0xFA000.
