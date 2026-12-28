# R8 slice 2 — the crate in firmware: flash, loader, THE CRATE and GRAVEYARD

Working paper, 2026-12-27. Parent: `PLAN.md` §R8; spec: `spinal-synth/docs/RECORDS.md`.
Builds on slice 1 (landed 2026-12-23, commit `4fc769f`: the `.spn` format, `tools/track.py`,
`tests/track_test.py` 240 checks).

**Landed 2026-12-27** (the plan's proposed defaults were taken): host suite green (738 `ok` lines
with slice 3's INFO check, exit 0), `crate_test` 99 checks, screens 13 shots. Slice 3 followed the
same day: `app_sysex` + `tools/crate.py` + `tests/crate_tool_test.py` (41 checks, 0 failures), device
build `B1857FC1` (image 317968 B, `.data+.bss` 81540 B, pool 294840 B), web wasm 174960 B.
Installed on the unit with the user's word 2026-12-27 (boot clean, four records put over USB and listed
back); the panel pass is the hand's.
Known deviations from the text as first written are folded in below: SPN7 is 156 bytes (`sizeof`
pads 154 to 4-byte alignment), load-time mirrors (DETUNE follows SHRED, page 5 TEMPO follows the
clock) apply to records as to patches, and `crate adopt` rewrites the slot rather than only its
header.

## What this slice delivers

The FM-1 can find `.spn` records in its flash, wear one whole (band + grid + clock), show its cover
and name, play it from the needle, write edits back into it, and bury it in a graveyard — all on the
device, tested in the host simulator before any hardware run.

- 32 crate slots of 8 KiB each in the flash data area (`[0x97000, 0xD7000)`), each holding a 32-byte
  crate header and the complete `.spn` file verbatim.
- A header-only firmware parser/validator, `spinal-synth/crate.h`, mirroring `tools/track.py`.
- The loader: record → live instrument, including **`BARS`** (the sequencer loops steps
  `0 .. bars*16-1`).
- Two new pages on the ALGO dial: **THE CRATE** (page 8) and **GRAVEYARD** (page 9).
- SAVE while a record is worn rebuilds and rewrites the record's `.spn` fixed part, keeping its name,
  tagline and cover; a new settings record (**SPN7**, 154 bytes) remembers the worn slot and bars across
  power-off.
- Host simulator commands and checks, test-fixture commands, screenshots, docs.

**Not in this slice (slices 3–5):** SysEx file exchange, `tools/crate.py`, `store/index.html`,
`store/make.html`, the five-record factory pack, any change to `dsp/engine.c` / `engine.h`, any change
to the 64+8 Setlist walk, any change to the `.spn` format (SPN8 v1 stays byte for byte).

## Facts the code gave us (verified 2026-12-27)

- **Flash map.** `spinal-synth/app.h:26-27`: `enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PATCH,
  OBJ_NOBJ };` and `APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}`. Each store object is an
  A/B pair of 4 KiB sectors. `include/plat.h:617-618`: `PLAT_DATA_LO` is `0x97000` (default
  `FM1B_APP_END 0x93000`, `X0X0` window `0x93000..0x97000` above it) and `PLAT_DATA_HI` is `0xE0000`.
  So `[0x97000, 0xDA000)` (67 sectors) is free today; `OBJ_PATCH` owns `[0xDA000, 0xDC000)`,
  `OBJ_PANEL` `[0xDC000, 0xDE000)`, `OBJ_BLE` `[0xDE000, 0xE0000)`, `OBJ_SETTINGS`
  `[0xFC000, 0xFE000)` (one spare sector `0xFE000..0xFF000`, then the SDK's `key_mac` at `0xFF000`).
- **The store is too small for records.** `device/storage.c:31-33`: `ST_SECTOR 4096`, payload at
  offset 256, `ST_PAYLOAD_MAX` = 3840; `PLAT_STORE_MAX 3840` (`include/plat.h:828`). A record is
  228..7428 bytes (`tools/track.py` `FIXED 224`, `ENVELOPE_SLEEVE 8192`, max 240×240 cover 7200 B),
  so records cannot live in store objects.
- **Raw data area API** (`include/plat.h:639-658`, `device/plat_fm1.c:326-358`): `plat_data(off)`
  returns an in-place pointer (XIP on the device, a simulated array on the host); `plat_data_erase(off)`
  erases one aligned 4 KiB sector (main loop only; an 8–17 ms window with audio silenced);
  `plat_data_write(off, src, n)` programs bytes from a **RAM** source (bits only clear, no erase).
  `bsp/chip/fm1_flash.h:241,266,325` call `fl_inval` on every erase/program, so a read-back through
  `plat_data()` after a write is fresh.
- **Simulator.** `host/plat_host.c:1184-1237`: the data area is a byte array, erased to `0xFF` at
  start, with flash AND semantics, kept across `reboot`; `data FILE OFFSET` (line 3760) preloads any
  file into any data window; `flash_dump`/`flash_load` (line 3773) write/read a full 1 MiB FM-1 image.
  Smoke-checked: `data build/records/01-the-riff.spn 0x97020` → `ok data: 228 B at 0x97020`.
- **`.spn` layout** (`tools/track.py:24-34, 583-605`; `docs/RECORDS.md` table): magic `SPN8`,
  u16 version 1, u16 reserved 0, name[16] (offset 8), tagline[32] (24), `mp[5][4]` (56), wave (76),
  fmode (77), kit (78), pat (79), locked (80), tonic (81), mode (82), octave i8 (83), bpm (84),
  swing (85), gate (86), bars (87), `lfo_amt[3]` (88), `lfo_sel` (91), steps[64] = 128 B of
  `{u8 pit, u8 art}` (92), `cover_w` u16 (220), `cover_h` u16 (222), cover bits (224), zlib CRC-32
  last. `01-the-riff.spn` is 228 B, no cover, sha256 `cb97d92f…f25b86a`.
- **Settings record.** `spinal-synth/app.c:29-64`: `SET_MAGIC 0x53504E36u` ("SPN6"), `settings_t`
  152 bytes (`magic`, 15 band bytes, `lfo_amt[3]`, `lfo_sel`, `bpm`, `riff[64]`). `tests/basic.txt:1156`
  asserts `expect setsize 152`; `oldrec` (`app.c:2111`) forges an old-magic record.
- **Sequencer.** `spinal-synth/riff.h:34-43`: `RIFF_STEPS 64`, `riff_step {uint8_t pit, art}`.
  The loop length is hard-wired to `RIFF_STEPS` at `app.c:978` (`seq_here`), 1302 (`seq_hold`),
  1362 (`seq_kit`), 1394 and 1442 (`seq_edge`), 1564 (`rec_strike`), 2027 (`seq at`). `bars` from a
  record is not read today (`docs/RECORDS.md:169`).
- **Update loader.** `bsp/loader/loader.c:22-28`: the loader never writes Felucca's store
  `[FL_DATA_LO, 0xE0000)` (user data) except the sectors of a package's resource region; this build
  sets no `resources` in `fm1.toml`, so the crate survives every install.
- **RAM / pool.** `spinal-synth/build/sizes.json`: flash 309760, ram 80724, pool 286680, ramtext
  16552. `PLAT_POOL` (`include/plat.h:13-17`) is the established place for big zero-initialised buffers
  (the engine's rings, `device/companion.c:61-62`); pool headroom is 57384 bytes.
- **UI.** `app.c:115-122` pages 1..7, `PAGE_NAME`; `check` in `settings_load` line 668
  (`set.page > NPAGE_RIFF`); ALGO dial line 1872 (`% NPAGE_RIFF`); K1–K4 page mapping line 1907;
  header transport line 2598; blackout pages line 2543; SAVE line 1697; REC hold block lines
  1743–1765; host commands `app_host_cmd` line 1997; expects `app_expect` line 2915.
- **Test baselines.** `python3 tests/track_test.py` → `track: 240 checks, 0 failures`;
  `riff_test` → `riff: 66 checks, 0 failures`; host suite `basic.txt` 594 assertions green,
  screens 11 shots (PLAN.md, 2026-12-23).

## Decisions (and the reason for each)

### D1 — The crate lives in the main data area, not in a store object and not in a resource region

- Region: `APP_CRATE_BASE 0x97000u`, `APP_CRATE_SLOTS 32`, `APP_CRATE_SLOT_SIZE 0x2000u`
  (2 × 4 KiB sectors). Total `0x40000` = 256 KiB, `[0x97000, 0xD7000)`.
- `[0xD7000, 0xDA000)` (3 sectors) stays erased spare; the lowest store object is `OBJ_PATCH` at
  `0xDA000`. `_Static_assert`s in `app.c`:
  - `APP_CRATE_BASE >= PLAT_DATA_LO`
  - `APP_CRATE_BASE + APP_CRATE_SLOTS * APP_CRATE_SLOT_SIZE <= 0xDA000u`
  - both base and slot size are multiples of `0x1000`
- Why not the store: its 3840-byte payload cap cannot hold a sleeve record (up to 7428 B), and a
  record is a whole file, not a settings blob. Why not `fm1.toml resources`: that region is read-only
  and rewritten by installs; the crate is the user's, mutable, and must survive updates (the loader
  leaves `[0x97000, 0xE0000)` alone when the package has no `res.bin`). Do **not** add a `resources`
  region overlapping `[0x97000, 0xD7000)`.
- A slot is 8 KiB because that is the 8 KB sleeve envelope: every valid record (max 7428 B) fits one
  slot, so no record ever moves slots because it grew. The 4 KB filler envelope stays a descriptive
  label ("4 KB FILLER" / "8 KB SLEEVE" on screen); the slot does not shrink for it.
- 32 slots fills 64 sectors of the 67 free. It is a round number for the bitmask/loop, leaves room for
  a full factory pack plus user records, and costs only 640 B of RAM to index.

### D2 — Slot format: a 32-byte crate header, then the `.spn` file verbatim

All multi-byte fields little-endian, written byte by byte (no struct punning).

| Offset | Size | Field | Value |
| --- | --- | --- | --- |
| 0 | 4 | `magic` | `CRT1` — bytes `43 52 54 31`, u32 `0x31545243` |
| 4 | 1 | `state` | `0x01` live, `0x00` buried (bit cleared in place), `0xFF` erased |
| 5 | 1 | `version` | 1 |
| 6 | 2 | `reserved` | 0 |
| 8 | 4 | `seq` | write counter: old header's `seq + 1`, 1 if none |
| 12 | 4 | `len` | the `.spn`'s exact length, 228..8160 |
| 16 | 4 | `crc` | zlib CRC-32 of the `.spn` bytes (the whole payload, its trailing CRC included) |
| 20 | 4 | `reserved` | 0 |
| 24 | 4 | `hcrc` | zlib CRC-32 of header bytes `0..23` with byte 4 read as `0x01` |
| 28 | 4 | `reserved` | 0 |
| 32 | `len` | payload | the complete `.spn` file, byte for byte as `tools/track.py` packs it |
| 32+`len` | rest of slot | — | erased (`0xFF`) |

- **Why a header at all:** the `.spn` has no state or length of its own, and a buried record must keep
  its name and cover for its tombstone. The header is also the commit record: written last.
- **`state` is outside `hcrc`** (the CRC reads it as `0x01`), so burying is a single
  `plat_data_write(off + 4, {0x00}, 1)` — no erase, no payload risk, power-safe.
- **Slot classification** (used by `crate_scan` and every read):
  - header valid and `state == 0x01` and `spn_check(payload, len) == 0` and `crc == CRC32(payload)` →
    **LIVE**
  - header valid and `state == 0x00` and the same checks →
    **BURIED** (tombstone; `len`, `name`, `cover_w/h` still readable from the payload)
  - anything else (erased magic, bad `hcrc`, bad version, bad CRC, bad `.spn`) → **EMPTY**, ignored
- A slot's sectors are always erased before a new write; leftover `0xFF` tail is ignored.
- **Power loss:** a save erases the slot's two sectors and writes the payload, then the header. A cut
  during that loses only that one slot (it reads EMPTY); every other slot is untouched. There is no
  A/B copy of a record (8 KiB × 2 would halve the crate); this limit is documented, and SAVE only
  reports `SAVED` after a read-back check.
- **Related precedent:** the store's A/B commits (`device/storage.c`) are for small objects; the
  companion's plain-file writes (`device/companion.c`) already pay the same torn-write cost.

### D3 — `spinal-synth/crate.h`, header-only, mirrors `tools/track.py`

Same pattern as `riff.h`: static functions in a header included by `app.c` (unity build) and by a
standalone `tests/crate_test.c`.

Constants (exact names to use):

```c
/* .spn (SPN8 v1), docs/RECORDS.md; the oracle is tools/track.py */
#define SPN_MAGIC        0x384E5053u   /* "SPN8" little-endian */
#define SPN_VERSION      1u
#define SPN_FIXED        224u
#define SPN_MIN          228u          /* fixed 224 + CRC 4 */
#define SPN_MAX          8192u         /* the 8 KB sleeve envelope */
#define SPN_MAX_RECORD   7428u         /* 240 x 240 cover: 224 + 7200 + 4 */
#define SPN_NAME_OFF     8u
#define SPN_TAG_OFF      24u
#define SPN_MP_OFF       56u
#define SPN_WAVE_OFF     76u
#define SPN_FMODE_OFF    77u
#define SPN_KIT_OFF      78u
#define SPN_PAT_OFF      79u
#define SPN_LOCKED_OFF   80u
#define SPN_TONIC_OFF    81u
#define SPN_MODE_OFF     82u
#define SPN_OCTAVE_OFF   83u
#define SPN_BPM_OFF      84u
#define SPN_SWING_OFF    85u
#define SPN_GATE_OFF     86u
#define SPN_BARS_OFF     87u
#define SPN_LFO_OFF      88u
#define SPN_LFOSEL_OFF   91u
#define SPN_STEPS_OFF    92u
#define SPN_CW_OFF       220u
#define SPN_CH_OFF       222u
#define SPN_COVER_OFF    224u
#define SPN_COVER_MAX   240u

/* crate slot header (D2) */
#define CRATE_MAGIC        0x31545243u /* "CRT1" */
#define CRATE_VERSION      1u
#define CRATE_HEAD         32u
#define CRATE_PAYLOAD_MAX  8160u       /* 8192 - 32 */
#define CRATE_STATE_LIVE   0x01u
#define CRATE_STATE_BURIED 0x00u
```

Error codes (deterministic order, tested individually):

```c
enum {
    SPN_OK = 0,
    SPN_E_LEN = -1,     /* len < 228 or > 8192 */
    SPN_E_MAGIC = -2,
    SPN_E_VERSION = -3,
    SPN_E_RSV = -4,
    SPN_E_CRC = -5,
    SPN_E_NAME = -6,    /* name empty, non-printable, or non-zero after the NUL; same for tagline */
    SPN_E_FIELD = -7,   /* band field out of range */
    SPN_E_COVER = -8,   /* dims > 240, exactly one zero, or len != 224 + (w*h+7)/8 + 4 */
    SPN_E_STEPS = -9,   /* bad pit/art per riff.h + docs/RECORDS.md */
};
```

Functions:

```c
static uint32_t crate_crc32(const void *p, uint32_t n);
/* 0 = a valid record; else the SPN_E_* code. Checks in this order:
 * len, magic, version, reserved, CRC-32 (bytes 0..len-5 against LE32 at len-4),
 * name/tagline, band fields, cover geometry against len, steps */
static int spn_check(const uint8_t *p, uint32_t len);

typedef struct {
    char name[16];          /* NUL-terminated copy of the file's 16 bytes */
    char tagline[32];
    uint8_t mp[5][4];
    uint8_t wave, fmode, kit, pat, locked, tonic, mode;
    int8_t octave;
    uint8_t bpm, swing, gate, bars;
    uint8_t lfo_amt[3], lfo_sel;
    riff_step steps[64];
    uint16_t cover_w, cover_h;
} spn_rec_t;
static int spn_read(const uint8_t *p, uint32_t len, spn_rec_t *out); /* spn_check then copies */

static void crate_head_make(uint8_t *h, uint8_t state, uint32_t seq, uint32_t len, uint32_t crc);
static int crate_head_read(const uint8_t *h, uint8_t *state, uint32_t *seq, uint32_t *len, uint32_t *crc);
```

Validation rules, exactly `tools/track.py`'s (`_validate` + `unpack`):
- name: 1..15 chars, bytes `0x20..0x7E`, only zero bytes after the first NUL. tagline: 0..31 chars,
  same character rules.
- `mp` 0..11; wave 0..2; fmode 0..2; kit 0..7; pat 0..5; locked 0..1; tonic 0..11; mode 0..5;
  octave −2..+2; bpm 40..245; swing 0..11; gate 0..11; bars 1..4; `lfo_amt` each 0..11;
  `lfo_sel` 0..2.
- cover: `w,h <= 240`, `(w == 0) == (h == 0)`, `len == 224 + (w*h+7)/8 + 4`.
- steps: `pit == 0` (rest) ⇒ `art == 0`; `pit` in `1..7` or `0x80..0xFF` with `(pit & 0x7F) >= 12`;
  `art & ~0x3F == 0`.
- `crate_crc32` uses the 16-entry nibble table (`device/storage.c:60-74`) and **replaces** `bank_crc`'s
  bitwise body so the firmware has one CRC.

### D4 — Wearing a record: the loader

Global state in `app.c`:

```c
typedef struct { uint8_t state; uint16_t len, cover_w, cover_h; char name[16]; } crate_ent_t;  /* 22 B */
static crate_ent_t crate_ent[APP_CRATE_SLOTS];    /* 704 B .bss */
static uint8_t crate_live_n, crate_buried_n;
static int8_t crate_cur = -1;                     /* the slot worn, -1 none */
static uint8_t crate_buf[CRATE_PAYLOAD_MAX] PLAT_POOL;   /* 8160 B staging: build + write */
```

`crate_scan()` fills `crate_ent[32]` with state, `len`, `cover_w`, `cover_h`, `name` (classification
in D2), counts `crate_live_n` / `crate_buried_n`, and detaches (`crate_cur = -1; set.crate = 0xFF`)
if the worn slot is no longer LIVE. It reads headers and payloads through `plat_data()` (in-place
pointer). `crate_screen()` reads band fields straight from the payload at the fixed offsets (no CRC
work in the draw path: `crate_scan` already validated the slot).

> 30 extra B for `cover_w/h` (22 vs 20 B × 32 slots): the sleeve's geometry known without a CRC per
> redraw; `crate_ent` is 704 B instead of 640 B.

`crate_wear(int slot, int say)` — the record becomes the instrument (exact mapping):

| `.spn` field | live state |
| --- | --- |
| `mp[5][4]` | `mp[pg][slot]` (int8 copies; the file is already validated 0..11) |
| `wave` | `set.wave` |
| `fmode` | `fmode` (pushed by `patch_face()` as `P_FMODE`) |
| `kit` | `seq_kit_sel`, `eng_kit(kit)` |
| `pat` | `seq_pat` |
| `locked` | `set.locked` |
| `tonic` | `set.tonic` |
| `mode` | `set.mode` |
| `octave` | `set.octave` |
| `bpm` | `bpm` + `eng_tempo()` + `mp[4][0] = tempo_stop(bpm)` (the mirror) |
| `swing` | `seq_swung` |
| `gate` | `seq_gated = gate ? gate : 1` (the clock's floor, as `settings_apply`) |
| `bars` | `seq_bars` (new; 1..4) |
| `lfo_amt[3]` | `lfo_amt[3]` |
| `lfo_sel` | `lfo_dest` (and `mp[2][3] = lfo_dest`, the DEST macro's mirror, as `settings_apply`) |
| `steps[64]` | `riff[64]` |

Order (mirrors `app_init`'s patch→settings sequence so the record's own clock and LFO amounts win):
1. If `seq_run`, `seq_stop()` first (changing records lifts the needle).
2. Copy every field above (set `lfo_dest` before `patch_face`).
3. `patch_face()` — pushes wave/unison/glide, all 20 macros, filter mode.
4. Restore `lfo_amt[]` from the record, set `mp[2][1] = lfo_amt[lfo_dest]`, `lfo_apply()`.
5. Set `bpm` + `eng_tempo` + `mp[4][0] = tempo_stop(bpm)` (overrides the TEMPO macro's own mirror).
6. `crate_cur = slot; set.crate = (uint8_t)slot; set_dirty = 0; ui.redraw = 1;`
7. If `say`: `app_say("RECORD", name)` and `cc_sweep()` (the controller hears the new face, as on a
   patch load).

The instrument's own load-time mirrors apply, exactly as on `patch_load` / `settings_apply` (verified
in the host simulator):
- page 2 `DETUNE` follows page 1 `SHRED` (`apply_macro` case 2 copies `mp[0][2]` into `mp[1][1]`),
  so the sample record (SHRED 3, DETUNE 4) is worn with DETUNE 3;
- page 5 `TEMPO` is rewritten to `tempo_stop(bpm)` (e.g. bpm 120 → stop 3);
- `lfo_amt[]` and `lfo_dest` are restored after `patch_face()`, so they are the file's own.
A record whose file agrees with the mirrors (the `two-bars` fixture writes `DETUNE 3` and `TEMPO 3`)
round-trips through wear + SAVE byte for byte.

`crate_detach()` sets `crate_cur = -1; set.crate = 0xFF;`. It is called from `patch_load()` (so the
Setlist/user-bank walk, PRESET off the crate page, `SAVE TO`, and the boot fallback all leave the
crate) and from `crate_scan()` when the worn slot is gone.

`crate_step(int e)` — browse: find the next (e > 0) or previous (e < 0) LIVE slot from `crate_cur`,
wrapping in slot order; if none, `app_say("CRATE", "EMPTY")`; else `crate_wear(found, 1)`.

**Entering the crate page with no record worn** (`crate_cur < 0` and `crate_live_n > 0`): the first
live slot is worn silently (checked at the top of `input()` when `set.page == NPAGE_CRATE`). This also
covers booting with page 8 saved. No speech; the display shows the sleeve.

### D5 — SAVE, the settings record SPN7, and the boot order

- **SAVE while a record is worn** (`crate_cur >= 0`, and not on SETTINGS's SAVE TO row) rebuilds the
  record's `.spn` and rewrites its slot:
  - name[16], tagline[32] and cover bits are copied **byte for byte** from the worn slot's old payload
    (so lower-case taglines survive);
  - the 224-byte fixed part's band fields and steps come from live state (`mp`, `set.wave`, `fmode`,
    `seq_kit_sel`, `seq_pat`, `set.locked`, `set.tonic`, `set.mode`, `set.octave`, `bpm`, `seq_swung`,
    `seq_gated`, `seq_bars`, `lfo_amt[]`, `lfo_dest`, `riff[64]`);
  - the trailing CRC-32 is recomputed;
  - `crate_write_slot()` erases the slot's two sectors, writes the payload at `+32`, builds the header
    (`seq` = old + 1, `len`, `crc`, state LIVE) and writes it last, then reads it back and validates it;
  - then the SPN7 settings record is written with the live band and `crate = crate_cur`;
  - `set_dirty = 0; app_say("SAVED", name);` — on any failure, `app_say("SAVE", "FAILED")`.
  - Decision: SAVE writes the whole 224-byte fixed part (band **and** the tune the recorder wrote),
    not only the band bytes: recording a new riff into the record and pressing SAVE must keep it.
- **Why save the settings record too:** so power-off returns to the worn record and the edited face
  (`set.crate = crate_cur`, `set.bars = seq_bars`), the same way SAVE keeps every other live setting today.
- **The record is SPN7**: `SET_MAGIC 0x53504E37u` ("SPN7"), `settings_t` grows two bytes after `bpm`:
  `uint8_t bars; uint8_t crate;` → **156 bytes** (`sizeof(settings_t)`: 154 bytes of fields plus 2 bytes
  of 4-byte alignment; `expect setsize 156`). One
  knowingly-paid reset of the saved settings/grid on first boot (the established family: SPN3→4→5→6).
  `set.crate` is `0xFF` for "none", else `0..31`. The const Setlist and the crate records survive.
  - `settings_defaults`: `set.bars = 4; set.crate = 0xFFu;`
  - `settings_load`: reject `set.bars < 1 || set.bars > 4` and `set.crate != 0xFF && set.crate >= 32`;
    reject `set.page > NPAGE_GRAVE`
  - `settings_apply`: `seq_bars = set.bars;`
  - `settings_save` is split into `settings_capture()` (live → `set`: the existing copies plus
    `set.bars = seq_bars; set.crate = crate_cur < 0 ? 0xFFu : (uint8_t)crate_cur;`), `settings_store()`
    (`settings_capture()` then `plat_store_save(OBJ_SETTINGS, &set, sizeof set)`), and the say.
  - `app_init`, after `settings_load(); bank_load(); eng_init();`:
    ```c
    crate_scan();
    if (set.crate < APP_CRATE_SLOTS && crate_ent[set.crate].state == CRATE_LIVE)
        crate_wear(set.crate, 0);
    else {
        patch_load(set.patch);
        settings_apply();
    }
    ```
  - `app_file_changed(OBJ_SETTINGS)` (a settings file from the computer): `crate_detach();
    settings_load(); settings_apply(); set_dirty = 0;` as today plus the detach.
  - `oldrec` host command: forge magic `0x53504E36u` ("SPN6") to prove the magic gate (update comment).
- **Dirty lamp:** one flag, `set_dirty`, means "something changed since the last save" and SAVE writes
  whichever document is worn (the record when `crate_cur >= 0`, else settings).
  - K1–K4 turns do not set `set_dirty` today (patches cannot store macros) — while `crate_cur >= 0`
    they must (`mp` is in the record). Add `if (crate_cur >= 0) set_dirty = 1;` in the K1–K4 branch.
  - `fmode` turns (SETTINGS FILTER row and held SEQ + SELECT) do not set `set_dirty` today — add the
    same line while a record is worn (the record carries `fmode`).
  - All other record fields already set `set_dirty` (`wave`, `mode`, `locked`, `tonic`, `octave`,
    `kit`, `pat`, `swing`, `gate`, `bpm`, recorder writes).
- **Detach rule:** any `patch_load()` (Setlist walk, PATCH row, SAVE TO, PRESET off the crate page,
  boot fallback) leaves the crate. While a record is worn, the SETTINGS `PATCH` row's value shows the
  record's name (`settings_value(SET_PATCH)`), and turning it loads a Setlist/user patch and detaches.

### D6 — `bars` in the sequencer

```c
static uint8_t seq_bars = 4;                    /* 1..4: the tune's length (a record's BARS) */
#define seq_steps() ((uint32_t)seq_bars * 16u)
```

Replace `RIFF_STEPS` with `seq_steps()` at every loop/wrap site:

| line (now) | function | change |
| --- | --- | --- |
| 978 | `seq_here()` | `(seq_pos + seq_steps() - 1u) % seq_steps()` |
| 1302 | `seq_hold` | `(j + 1u) % seq_steps()`, plus a guard of `seq_steps()` iterations so an all-tie grid can never loop forever |
| 1362 | `seq_kit` | `uint32_t b = seq_bar % seq_steps();` (drum tables stay the 64-bit four-bar masks; a 2-bar tune loops the first 2 bars) |
| 1394 | `seq_edge` tie watcher | `(seq_pos + seq_steps() - 1u) % seq_steps()` |
| 1442 | `seq_edge` next step | `(seq_pos + 1u) % seq_steps()` |
| 1564 | `rec_strike` | `(seq_pos + seq_steps() - 1u) % seq_steps()` |
| 2027 | host `seq at` | `% seq_steps()` |

`seq_pos` stays in `0 .. seq_steps()-1`; `seq_bar` still counts sixteenths since the start.
`seq_start()`/`seq_stop()`/`app_init()` do not change. A record is never written with fewer than 16
steps (`bars` 1..4). `settings_apply` sets `seq_bars = set.bars`; `settings_defaults` 4;
`app_host_reboot` resets `seq_bars = 4`.

### D7 — Two new pages on the ALGO dial

```c
#define NPAGE_CRATE (NPAGE_RIFF + 1)   /* 8 */
#define NPAGE_GRAVE (NPAGE_CRATE + 1)  /* 9 */
#define NPAGE_LAST  NPAGE_GRAVE
static const char *const PAGE_NAME[NPAGE_LAST] = {"AMP STACK", "OSCILLATORS", "LFO", "ENV",
    "RIFF & FX", "SETTINGS", "THE RIFF", "THE CRATE", "GRAVEYARD"};
```

- ALGO dial wraps over `NPAGE_LAST` (9 stops) instead of `NPAGE_RIFF` (7).
- `settings_load` accepts `set.page <= NPAGE_LAST`.
- Both pages keep the blackout (like pages 1 and 7: an inverted halftone cover reads as mud), so the
  `draw()` blackout condition is `set.page == 1 || set.page == NPAGE_RIFF || set.page == NPAGE_CRATE ||
  set.page == NPAGE_GRAVE`.
- Header transport (play triangle / pause bars) shows on `NPAGE_CRATE` as on `NPAGE_RIFF`, and the
  note text offset uses 223 on both.
- `EDIT` from pages 8/9 still goes to page 1 (existing `set.page >= NPAGES ? 1 : ...`), `HOME` to 1,
  `GLO` to SETTINGS, `SEQ` to THE RIFF, `ENV` to 4, `LFO` to 3.

**THE CRATE screen (page 8), body band 240 × 212, status strip at y 198 unchanged:**

| y | what |
| --- | --- |
| 0..139 | the sleeve window: the record's cover, 1-bit, 1:1. `cover_w`/`cover_h` of 240×140 draws at (0,0); a smaller cover is centred at `((240-w)/2, (140-h)/2)`; a taller cover (up to 240×240) is centred in x and clipped at 140 rows. Cover bits are packed flat (`bit = y*w + x`, MSB first), so a row is assembled into a byte-aligned row buffer and drawn with `bits_row()` — this handles non-multiple-of-8 widths (e.g. 24×152) correctly. |
| 142 | name, `FONT_B`, x 6, `hi` |
| 160 | tagline, `FONT_XS`, x 6, `dim`; right-aligned at x 234: live position `n/N` (n = my index among live slots in slot order) |
| 176 | left: envelope, `FONT_XS`, `dim` — `len <= 4096 ? "4 KB FILLER" : "8 KB SLEEVE"`; right: `"EDITED"` (hi) while `set_dirty`, else `"SLOT n"` (`dim`, n = slot + 1) |
| 190..194 | the 16-tick bar cursor when `seq_run` (same drawing as the settings page, y 187→190 inside the crate's layout, `seq_here() & 15`) |
| 198 | the status strip (drawn by `draw()` as on every screen) |

When no record can be shown (`crate_live_n == 0`): `FONT_B` `"CRATE EMPTY"` centred at y 76, `FONT_XS`
at y 104 `"<n> BURIED"` if `crate_buried_n`, else `"NO RECORDS"`. No sleeve frame.

**GRAVEYARD screen (page 9):**
- `crate_buried_n == 0`: a tombstone icon (2×) centred near the top and `"GRAVEYARD EMPTY"` centred
  in `FONT_B`.
- Otherwise a windowed list of buried slots in slot order, the same windowing as SETTINGS: 8 rows at
  22 px pitch, `top = clamp(ui.grave_row - 3, 0, max(0, crate_buried_n - 8))`, cursor bar at x 0..2, a
  16×20 tombstone icon at x 8, the buried record's name in `FONT_XS` at x 30, `SLOT n` right-aligned,
  and the tick column at x 236. The cursor is `ui.grave_row`; at y 184 a dim hint `"HOLD REC TO CLEAR"`.

**Controls on pages 8 and 9:**

| control | on THE CRATE | on GRAVEYARD |
| --- | --- | --- |
| `SELECT` | browse records (prev, wrapping) — wears it, says `RECORD <name>` | move the tombstone cursor, says `BURIED <name>` |
| `PRESET` | browse records (next, wrapping) — the same | same as SELECT |
| `K1`–`K4` | page 5's four (`TEMPO / CHORUS / DELAY / REVERB`), as on THE RIFF; edits mark `set_dirty` when a record is worn | ignored |
| `PLAY` | the needle: `seq_toggle()` on the worn record | the needle, unchanged |
| `SAVE` | save the worn record (+ SPN7 settings), see D5 | settings save (no record shown) |
| `REC` tap | the recorder, unchanged (records into the worn record's grid) | the recorder, unchanged |
| `REC` hold ≥ 300 ms | prompt `BURY? <name>` | prompt `CLEAR GRAVEYARD?` |
| `REC` hold ≥ 1000 ms | bury the worn record | erase every tombstone |
| `EDIT`/`HOME` | page 1 | page 1 |
| `ALGO` | screen dial | screen dial |
| other buttons | unchanged (SEL lock, FX mute, ARP pinch, OCT ±, etc.) | unchanged |

**Messages (`app_say`, exactly these strings):**

| event | string |
| --- | --- |
| dial onto the page | `PAGE THE CRATE`, `PAGE GRAVEYARD` (existing `app_say("PAGE", PAGE_NAME[…])`) |
| browse to a record | `RECORD <name>` |
| browse on an empty/no-live crate | `CRATE EMPTY` |
| the record fails validation on wear | `RECORD BAD` |
| SAVE of a worn record ok / failed | `SAVED <name>` / `SAVE FAILED` (existing) |
| SAVE with no record worn | existing `SAVED` / `SAVE FAILED` |
| held REC on a record, 300 ms | `BURY? <name>` |
| held REC on a record, 1000 ms | `BURIED <name>` |
| held REC on the graveyard, 300 ms | `CLEAR GRAVEYARD?` |
| clear graveyard done / failed | `GRAVEYARD CLEARED` / `CLEAR FAILED` |
| graveyard scroll | `BURIED <name>` |
| burying the last live record | after `BURIED <name>`, the crate page shows `CRATE EMPTY`; `crate_cur = -1`, no wear |

`speak()` (the reader asking "where") appends `. RECORD <name>` when a record is worn; otherwise its
text is unchanged.

### D8 — Bury and graveyard

- Burying is `plat_data_write(base + i*0x2000 + 4, {0x00}, 1)` (clears the state bit) after stopping
  the clock if running. `crate_scan()` reclassifies; if the buried slot was worn, wear the next live
  slot (wrapping) if any, else `crate_cur = -1; set.crate = 0xFF;`. Then `settings_store()` so the
  saved boot state never points at a buried slot. Say `BURIED <name>`.
- **One press, one gesture:** the held-REC prompt at 300 ms sets `ui.rec_asked` and from then on a
  release **swallows** the tap (no `rec_in`/`rec_out`); only a press released before 300 ms is the
  recorder's, as today. Same rule for the graveyard's `CLEAR GRAVEYARD?`.
- Tombstones keep their payload, so the graveyard shows names. The slot's space is reclaimed only by
  `crate_clear_grave()` (held REC on GRAVEYARD): erase both sectors of every BURIED slot, rescan,
  `settings_store()`, say `GRAVEYARD CLEARED` (`CLEAR FAILED` if an erase fails). There is no
  un-bury; clearing frees the slot for new records.
- `crate_put_new()` (host now, and the commit step slice 3's SysEx will reuse) picks the first EMPTY
  slot, builds the record, and writes it; if no slot is EMPTY, `app_say("CRATE", "FULL")` (host returns
  −1).

**Tombstone art:** draw a 16 × 20 1-bit tombstone in Aseprite
(`spinal-synth/art/tombstone.aseprite` + exported `tombstone.png`) and transcribe it into a
`static const char *const TOMB_ICON[20]` table in `app.c` next to `LFO_ICON` (the LFO icons'
precedent), drawn by a small `tomb_draw(x, y, s, ink)` (`s` = 1 in the list, 2 for the empty-graveyard
centre).

## Exact changes

| File | Change |
| --- | --- |
| `spinal-synth/app.h` | Comment on `APP_STORE_MAP` naming the crate region; add `#define APP_CRATE_BASE 0x97000u`, `#define APP_CRATE_SLOTS 32u`, `#define APP_CRATE_SLOT_SIZE 0x2000u` |
| `spinal-synth/crate.h` (new) | D2/D3 constants, `crate_crc32`, `spn_check`, `spn_rec_t`, `spn_read`, `crate_head_make`, `crate_head_read` |
| `spinal-synth/app.c` | D1–D8: page constants, settings SPN7, `seq_bars`/`seq_steps()`, crate state and functions, screens, input routing, host commands/expects, `oldrec` magic, `app_host_reboot` resets, `app_file_changed` detach |
| `spinal-synth/art/tombstone.aseprite` / `.png` (new) | the 16×20 tombstone icon, transcribed as `TOMB_ICON` |
| `spinal-synth/tests/crate_test.c` (new) | standalone parser/header tests (below) |
| `spinal-synth/tests/crate_flash_check.py` (new) | reads a `flash_dump` 1 MiB image and validates every crate slot with `tools/track.py` (`check`/`unpack`) |
| `spinal-synth/tests/records/two-bars.txt` (new) | 64-step fixture with `BARS 2`, `TEMPO 120`, hits in the first 32 steps and dense ink in the last 32 (proves the loop is 32 steps) |
| `spinal-synth/tests/basic.txt` | `expect setsize 154`; `oldrec` comment; new crate section at the end (below); `riff`/`riff_eq` prerequisites in the header |
| `spinal-synth/tests/screens.txt` | `screen-crate.png` and `screen-graveyard.png` shots; fixture preload |
| `spinal-synth/docs/RECORDS.md` | new "The crate on the FM-1" section (layout + slot format + operations); "On the FM-1" updated to the implemented controls; "Milestone slices" item 2 marked |
| `spinal-synth/docs/UI.md` | §0 glossary rows for THE CRATE / GRAVEYARD; §1 screens 10/11; §2 button/encoder tables for both pages; §4 messages; §7 shots; §8 test map |
| `spinal-synth/docs/MANUAL.md` | new "The Bootleg Crate" section (with both screenshots); ALGO row "nine stops"; Saving section explains SAVE while a record is worn |
| `spinal-synth/words.tsv` | `PAGE THE CRATE`, `PAGE GRAVEYARD`, `THE CRATE`, `GRAVEYARD`, `RECORD`, `CRATE EMPTY`, `CRATE FULL`, `NO RECORDS`, `BURIED`, `BURY?`, `CLEAR GRAVEYARD?`, `GRAVEYARD CLEARED`, `CLEAR FAILED`, `SAVED`, `SAVE FAILED`, `4 KB FILLER`, `8 KB SLEEVE`, `EDITED` |
| `spinal-synth/README.md` | add `crate.h` to the file table |
| `AGENTS.md` | add the `tools/track.py build` fixture commands to the host test list (they are now a prerequisite of `basic.txt` and `screens.txt`) |
| `PLAN.md` | after landing: R8 slice-2 paragraph with the real numbers |

**Existing tests and prose the nine-stop dial changes:**
- `spinal-synth/tests/basic.txt:355-384`: the dial-wrap test says "seven stops" and asserts
  `page 7` + `spin ALGO 1` → `page 1`, `page 1` + `spin ALGO -1` → `page 7`. With pages 8 and 9 these
  become: `page 7` +1 → page 8, +1 → page 9, +1 → page 1; `page 1` −1 → page 9, −1 → page 8,
  −1 → page 7; `page 7` −1 → page 6 (SETTINGS, dial turns rows) unchanged. Update the comment and the
  assertions; `spin ALGO 2` from page 1 → page 3 (line 385) is unchanged.
- `spinal-synth/tests/basic.txt:1156`: `expect setsize 152` → `expect setsize 154`.
- `spinal-synth/tests/basic.txt:1521-1522, 1629`: comments about the old SPN5/152-byte record → SPN6.
- `spinal-synth/docs/UI.md`: lines 21 ("all seven screens"), 59 ("seven screens"), 99 (screen 8 row),
  315 ("seventh stop"), 417 (11 shots) and the "record is SPN6, 152 bytes" notes (lines 32, 250, 274,
  285-286, 316, 401).
- `spinal-synth/docs/MANUAL.md`: line 4 ("Seven screens"), 56, 103 ("seven stops"), 111 ("never the
  other two"), 184 ("the dial's seventh stop"), and the Saving section (lines ~120-135) for the
  record-worn SAVE.
- `spinal-synth/docs/RECORDS.md`: line 137 ("SPN6, 152 B"), "On the FM-1" bullets, "Milestone slices".
- `spinal-synth/README.md`: file table (add `crate.h`), the assertion count in `tests/basic.txt`.

### Exact app.c touchpoints

- `SET_MAGIC` (line 29) → `0x53504E37u`; `settings_t` (lines 35–64): add
  `uint8_t bars; uint8_t crate;` after `bpm`; update the comments.
- `NPAGE_CRATE`, `NPAGE_GRAVE`, `NPAGE_LAST`, `PAGE_NAME` (lines 115–122).
- forward declarations near line 634: `static void crate_scan(void); static int crate_wear(int slot, int say);`
- `settings_defaults` (636): `set.bars = 4; set.crate = 0xFFu;`
- `settings_load` (663): new range checks (bars, crate, page ≤ `NPAGE_LAST`).
- `app_init` (679): `crate_scan()` + the wear/patch branch (D5).
- `ui` struct (697): add `uint8_t grave_row; uint8_t rec_asked;`.
- `settings_apply` (987): `seq_bars = set.bars;`.
- `settings_save` (1009): split `settings_capture()`; add bars/crate.
- `patch_load` (1057): call `crate_detach()` at the top.
- new crate functions after `save_to_slot` (after line 1116).
- `settings_value` (1130): `SET_PATCH` returns the record's name while `crate_cur >= 0`.
- `settings_turn` (1173): `SET_FILTER` marks dirty while a record is worn.
- `seq_*` and `rec_strike`: D6's table.
- `input()`:
  - `B_SAVE` (1697): `if (crate_cur >= 0) crate_save(); else settings_save();` (after the SAVE TO row case)
  - REC hold block (1743–1765): the bury / clear-graveyard branches with the 300 ms prompt
  - `EN_ALGO` (1869): `% NPAGE_LAST`; auto-wear when landing on `NPAGE_CRATE` with `crate_cur < 0`
  - `EN_SELECT` (1860–1903) / `EN_PRESET` (1878): crate and graveyard branches before the existing ones
  - held SEQ + SELECT filter combo (1837): dirty when crate worn
  - K1–K4 (1904): `pg = (set.page == NPAGE_RIFF || set.page == NPAGE_CRATE) ? NPAGES - 1 : set.page - 1;`
    ignore the graveyard page; `if (crate_cur >= 0) set_dirty = 1;`
  - after the encoder loop: silent auto-wear on the crate page
- `draw()` (2532): blackout list; transport + note offset; body branches for `NPAGE_CRATE` / `NPAGE_GRAVE`;
  new `crate_screen()` / `grave_screen()`.
- `app_host_cmd` (1997): new `crate` subcommands; `oldrec` magic SPN6 (2111).
- `app_host_reboot` (2155): reset `crate_ent`, counts, `crate_cur = -1`, `seq_bars = 4`,
  `ui.grave_row = 0`, `ui.rec_asked = 0`.
- `app_file_changed` (2898): detach on `OBJ_SETTINGS`.
- `speak()` (781): grow `char t[96]` to 128 and append `. RECORD <name>` when `crate_cur >= 0` (its
  sentence already includes octave, wave and possibly MIDI-in).
- `app_expect` (2915): new names `crate_live`, `crate_buried`, `crate_cur`, `crate_len`, `crate_cw`,
  `crate_ch`, `bars`, `seqsteps`, `lfamt0`, `lfamt1`, `lfamt2`, `lfsel`.

### Host commands (in `app_host_cmd`, `#ifdef PLAT_HOST`)

| command | effect |
| --- | --- |
| `crate adopt N` | commit a raw `.spn` already sitting at slot N's payload area (`base + N*0x2000 + 32`, e.g. put there by the simulator's `data FILE OFFSET`): check the 224-byte fixed part is readable (`SPN8`, version 1, reserved 0), read `cover_w`/`cover_h` at offsets 220/222, compute `len = 224 + (w*h+7)/8 + 4`, check `len <= CRATE_PAYLOAD_MAX`, validate with `spn_check`, copy to `crate_buf`, then rewrite the slot through `crate_write_slot` (erase, payload, header last; `seq` = old + 1); rescan. Rewriting (not only the header) matters: `plat_data_write` only clears bits, so the header of a previously used slot cannot be reprogrammed over its old value |
| `crate put NAME` | build a record named NAME (empty tagline, no cover) from the live state and write it to the first EMPTY slot; rescan |
| `crate load N` | `crate_wear(N, 0)` |
| `crate bury N` | `crate_bury(N)` |
| `crate clear` | `crate_clear_grave()` |
| `crate scan` | `crate_scan()` |
| `crate bad N` | clear one bit in slot N's payload (`plat_data_write(base + N*0x2000 + 32 + SPN_NAME_OFF, {0x00}, 1)`), then rescan — the CRC must fail |

## Implementation order

1. **`crate.h` + `tests/crate_test.c`** against the existing `build/records/01-the-riff.spn` and a
   sleeve fixture. Gate: `crate: N checks, 0 failures`.
2. **SPN7 + `bars` + the nine-stop dial** in `app.c` (settings fields/defaults/load/apply/save,
   `seq_steps()` sites, `settings_load` page bound 8 → 9, pages 8/9 constants and placeholder screens).
   Gate: host suite builds; update `expect setsize 154` and the dial-wrap assertions at
   `basic.txt:355-384`; the rest of the existing 594 assertions stay green.
3. **Slot I/O + scan/wear/adopt/bury/clear + host commands/expects**: boot branch, `patch_load`
   detach, `settings_capture`. Gate: a new `tests/basic.txt` crate section drives `data` + `crate adopt`
   + `expect`.
4. **THE CRATE and GRAVEYARD screens and input routing** + tombstone art + `screens.txt` shots.
5. **SAVE routing, dirty rules (K1–K4, fmode), bury/clear holds**, and the cross-tool flash check.
6. **Docs, words, manual, README, AGENTS**; re-shoot `docs/img`; update `PLAN.md`.
7. **Builds**: host → web → device; report the real numbers and stop before any install (ask first).

## Tests

### 1. Fixtures (run from the repo root)

```sh
ROOT=$(pwd)
python3 - <<'EOF'
from PIL import Image
Image.open('spinal-synth/art/splash-stone.png').convert('L').resize((96, 96)).save('build/records/cover96.png')
EOF
python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff.spn
python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-96.spn --cover "$ROOT/build/records/cover96.png"
python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-max.spn --cover "$ROOT/spinal-synth/art/splash-stone.png"
python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-tall.spn --cover "$ROOT/spinal-synth/art/candle-flame-0.png"
python3 tools/track.py build spinal-synth/tests/records/two-bars.txt -o build/records/two-bars.spn
```

(`tools/track.py` resolves a relative `--cover` against the text file's own directory, so cover paths
must be absolute, hence `$ROOT`.)

Expected sizes: `01-the-riff.spn` 228 B (filler, no cover), `01-the-riff-96.spn` 1380 B (filler,
96×96), `01-the-riff-tall.spn` 684 B (24×152, non-byte-aligned cover width), `01-the-riff-max.spn`
7428 B (sleeve, 240×240, the largest legal record), `two-bars.spn` 228 B.

`spinal-synth/tests/records/two-bars.txt`:

```
NAME    TWO BARS
TAGLINE two bars only
TEMPO   120
BARS    2
# DETUNE 3 with SHRED 3: the firmware mirrors one into the other on load (patch_load does the same),
# so a record with them disagreeing changes by that one byte when worn and saved; this one matches
PAGE2   SHAPE 2 DETUNE 3 XMOD 3 BIG BOTTOM 3
# TEMPO 3 is the page-5 mirror of 120 bpm (80 + 15*3 = 125's nearest stop; tempo_stop(120) == 3)
PAGE5   TEMPO 3 CHORUS 3 DELAY 2 REVERB 2
STEPS   1 . . . 1 . . . 1 . . . 1 . . . 1 . . . 1 . . . 1 . . . 1 . . . 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1
```

(eight hits in steps 0..31, thirty-two hits in steps 32..63 — with `bars == 2` the last 32 never play;
its band agrees with the instrument's load-time mirrors so wear + SAVE is byte-identical)

### 2. `spinal-synth/tests/crate_test.c` (standalone)

Command:

```sh
cc -O2 -Wall -Wextra -Wno-unused-function -I spinal-synth -o /tmp/crate_test spinal-synth/tests/crate_test.c && /tmp/crate_test
```

(`-Wno-unused-function` because `crate.h` pulls in all of `riff.h`'s static helpers, as riff.h's own
note says; the project's host build uses the same flag.)

Default input `build/records/01-the-riff.spn` (or `argv[1..]`). Checks (expected output
`crate: <N> checks, 0 failures`):
- `spn_check` 0 and `spn_read` fields of the sample: name `THE RIFF`, tagline `the artist is the FM-1`,
  `mp[0] = {9,2,3,9}`, `mp[4] = {5,3,2,2}`, wave 0, fmode 0, kit 0, pat 2, locked 1, tonic 4,
  mode 0, octave 0, bpm 155, swing 0, gate 6, bars 4, lfo_amt `{4,0,0}`, lfo_sel 0, steps[0]
  `{1,0}`, steps[12] `{3,R_TIE}`, steps[63] `{1,0}`, cover 0×0.
- every rejection code, each on a mutated copy with a recomputed trailing CRC where needed:
  length 227 and 8193 → `SPN_E_LEN`; magic → `SPN_E_MAGIC`; version 2 → `SPN_E_VERSION`;
  reserved 1 → `SPN_E_RSV`; one CRC byte flipped → `SPN_E_CRC`;
  empty name / `0x01` in the name / a non-zero byte after the name's NUL → `SPN_E_NAME`;
  each field out of range one at a time (`mp[0][0]=12`, `wave=3`, `fmode=3`, `kit=8`, `pat=6`,
  `locked=2`, `tonic=12`, `mode=6`, `octave=-3`, `octave=3`, `bpm=39`, `bpm=246`, `swing=12`,
  `gate=12`, `bars=0`, `bars=5`, `lfo_amt[2]=12`, `lfo_sel=3`) → `SPN_E_FIELD`;
  `cover_w=241`, `cover_w=1, cover_h=0`, mismatched cover length → `SPN_E_COVER`;
  steps `pit=8`, `pit=0x85`, `art=0x40`, rest with `art=1` → `SPN_E_STEPS`.
- cover records: 96×96 record valid with `cover_w = cover_h = 96`; 240×240 record valid with 7428 B;
  24×152 record valid with `cover_w = 24, cover_h = 152`.
- header: `crate_head_make` → `crate_head_read` round trip for LIVE and BURIED; clearing byte 4 from
  `0x01` to `0x00` still passes `crate_head_read` with state BURIED; wrong magic/version/state,
  len 227, len 8161, bad `hcrc` are refused; `crate_crc32("123456789") == 0xCBF43926` (standard CRC-32
  check value).

### 3. Host simulator (`spinal-synth/tests/basic.txt`, new section at the end)

Build and run:

```sh
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"
export PATH="$HOME/emsdk:$HOME/emsdk/upstream/emscripten:$PATH"
tools/build.py spinal-synth --host
spinal-synth/build/host/spinal-synth_host spinal-synth/tests/basic.txt spinal-synth/build/host
```

Script shape (exact expected numbers filled from the first run; the section starts on the instrument
left by the earlier tests, with `[0x97000, 0xD7000)` still erased):

```
# ------------------------------------------------ R8 slice 2: the crate, THE CRATE and GRAVEYARD ---
panic
seq stop
tap HOME
wait 40
expect crate_live 0
expect crate_buried 0
expect crate_cur -1
# page 8 is the dial's eighth stop; an empty crate says so, and has no sleeve to show
spin ALGO 7
wait 60
expect page 8
said PAGE THE CRATE
shot crate-empty.png
spin SELECT 1
wait 40
said CRATE EMPTY
expect crate_cur -1
# a record put into flash and adopted: track.py's exact bytes are the payload, the header is ours
data build/records/01-the-riff.spn 0x97020
crate adopt 0
wait 60
expect crate_live 1
expect data.0x97000 0x43      # 'C' of CRT1
expect data.0x97001 0x52
expect data.0x97002 0x54
expect data.0x97003 0x31
expect data.0x97004 1         # LIVE
expect data.0x97020 0x53      # 'S' of SPN8
# with no record worn, the crate page wears the first live one, silently (the check runs in input())
wait 60
expect crate_cur 0
expect mac0 9
expect mac3 9
expect mac4 2
expect mac5 3                 # DETUNE follows SHRED on load, as patch_load does
expect mac7 3
expect mac8 1
expect mac9 4
expect mac11 0
expect mac12 0
expect mac13 3
expect mac14 9
expect mac15 1
expect mac16 5
expect mac17 3
expect mac18 2
expect mac19 2
expect wave 0
expect fmode 0
expect kit 0
expect seqpat 2
expect lock 1
expect tonic 4
expect mode 0
expect octave 0
expect tempo 155
expect swing 0
expect gate 6
expect bars 4
expect crate_len 228
expect crate_cw 0
expect crate_ch 0
riff_now
riff_eq 1 . 1m 1m 1 . 1m 1m 1 . 1m 1m 1 3^ 5r2 5r2 1 . 1m 1m 1 . 1m 1m 1+ . 1m+ 1m 6> . 6m> . 4 . 4m 4m 4 . 4m 4m 4 . 4m 4m 5r3 5r3 5r2 5 1 1 1 1 C4 . C4m C4m 1+ 1+ 7r4m^>+ . 5 5 . 1
expect riff_match 1
# one live record: turning PRESET wraps to itself and speaks
spin PRESET 1
wait 40
said RECORD THE RIFF
expect crate_cur 0
shot crate.png
# the needle: PLAY runs the record's tune through the existing sequencer (audio + MIDI out)
tap PLAY
wait 800
expect seq 1
expect seqhits > 0
expect seqbeats > 0
expect midi_out > 0
tap PLAY
wait 40
expect seq 0
# a second record, with a 96 x 96 cover (1380 B)
data build/records/01-the-riff-96.spn 0x99020
crate adopt 1
wait 40
expect crate_live 2
spin PRESET 1
wait 60
said RECORD THE RIFF
expect crate_cur 1
expect crate_len 1380
expect crate_cw 96
expect crate_ch 96
shot crate-sleeve.png
# K1 on the crate page is page 5's TEMPO macro; with a record worn, edits dirty it
spin K1 1
wait 40
expect tempo 170
expect mac16 6
expect dirty 1
spin K1 -1
wait 40
expect tempo 155
# a macro on page 1 is the record's too
tap HOME
wait 40
spin K1 1
wait 40
expect mac0 10
expect dirty 1
# SAVE rewrites the worn record (band + tune, name/tagline/cover kept) and the settings record
tap SAVE
wait 60
said SAVED THE RIFF
expect dirty 0
flash_dump out:crate.bin
# power back on: the SPN7 record says slot 1 was worn; the record's edit is in flash
reboot
wait 600
expect crate_live 2
expect crate_cur 1
expect mac0 10
expect mac16 5
expect tempo 155
expect crate_len 1380
expect crate_cw 96
expect crate_ch 96
# bury the worn record: hold REC, asked at 300 ms, done at 1000 ms, no recorder punch
spin ALGO 7          # page 1 -> page 8; slot 1 is already worn from the reboot
wait 60
expect page 8
expect crate_cur 1
press REC
wait 350
said BURY?
expect crate_buried 0
wait 750
release REC
wait 60
said BURIED THE RIFF
expect crate_buried 1
expect crate_live 1
expect crate_cur 0
expect rec 0
# the graveyard lists it, and held REC there clears the tombstones
spin ALGO 1          # page 8 → page 9
wait 60
expect page 9
said PAGE GRAVEYARD
shot graveyard.png
spin SELECT 1
wait 40
said BURIED THE RIFF
press REC
wait 350
said CLEAR GRAVEYARD?
wait 750
release REC
wait 60
said GRAVEYARD CLEARED
expect crate_buried 0
expect data.0x99000 0xFF      # the buried slot's sectors are erased
expect rec 0
reboot
wait 600
expect crate_live 1
expect crate_buried 0
expect crate_cur 0
# a corrupt payload is refused (the header CRC is fine, the file's is not)
crate bad 0
wait 40
expect crate_live 0
expect crate_cur -1
tap HOME
wait 40
spin ALGO 7
wait 60
spin SELECT 1
wait 40
said CRATE EMPTY
# a 2-bar record loops 32 steps: its last 32 steps (all hits) never play
data build/records/two-bars.spn 0x97020
crate adopt 0
wait 40
expect crate_live 1
expect bars 2
expect seqsteps 32
tap PLAY
wait 6200
expect seqhits < 18
tap PLAY
wait 40
expect seq 0
# a 240 x 240 cover (the largest legal record, 7428 B) fits the slot and clips to the sleeve window
data build/records/01-the-riff-max.spn 0x99020
crate adopt 1
wait 40
expect crate_live 2
spin PRESET 1
wait 60
expect crate_cur 1
expect crate_len 7428
expect crate_cw 240
expect crate_ch 240
shot crate-max.png
# a 24 x 152 cover (width not a multiple of 8) draws and validates too
data build/records/01-the-riff-tall.spn 0x9B020
crate adopt 2
wait 40
crate load 2
wait 40
expect crate_cw 24
expect crate_ch 152
expect crate_len 684
```

> Notes on the script above: `spin ALGO 7` from page 1 lands on page 8 (nine stops: 1..9, wrapping);
> `spin ALGO 1` from page 8 is page 9. After a reboot the page is whatever the settings record last saved
> (`crate_save`, `crate_bury` and `crate_clear_grave` each call `settings_store()`, so the page at
> save time is what returns; the script re-navigates explicitly with `tap HOME` where it matters).
> The `crate bad 0` step happens after the reboot, when slot 0 (`01-the-riff.spn`) is the worn one.
> Exact wait lengths and counts are finalised from the first run; the assertions are the contract.
> Host `tap` is press + 40 ms + release + 40 ms (`host/plat_host.c:3546-3560`), so `tap PLAY`
> starts/stops the clock with a 40 ms hold; the existing sequencer tests use the same idiom.

Additional checks to add in the same section:
- **Byte-identical save:** after `two-bars.spn` is adopted, worn and SAVEd with no edits,
  `flash_dump out:crate-same.bin`; the slot 0 payload equals `build/records/two-bars.spn` byte for
  byte (verified in this session: 228 B, identical). `01-the-riff.spn` is *not* byte-identical after a
  wear + SAVE because its DETUNE/SHRED mirrors disagree (4 vs 3): the worn value is 3.
- **Editing only what was turned:** after the macro edit on the 96×96 sleeve, the Python check
  unpacks the dumped payload and shows `CRUNCH 10`, the same `STEPS` line and the 96×96 cover kept.
- **Burying the last live record:** bury slot 0 when it is the only live one → `crate_live 0`,
  `crate_cur -1`, `crate_buried 1`, crate page shows `CRATE EMPTY` and `1 BURIED`.
- **PRESET off the crate page detaches:** `patch 1` while a record is worn → `crate_cur -1`,
  `expect wave 1`, and SAVE goes back to the settings record.

### 4. Cross-tool flash check

`spinal-synth/tests/crate_flash_check.py spinal-synth/build/host/crate.bin` reads the 1 MiB image,
walks slots 0..31, parses each `CRT1` header, runs `tools/track.py`'s `check`/`unpack` on the payload,
and prints one line per slot:

```
slot 0 live 'TWO BARS' 228 B cover none
slot 1 live 'THE RIFF' 7428 B cover 240x240
crate: 2 records, 0 buried, 0 failures
```

Exit 0 only when every live/buried slot passes `track.py`'s validation; optional `--expect
SLOT:STATE:NAME:LEN` arguments assert exact slots. This is the proof the C writer and the Python
oracle agree.

### 5. Screenshots

`screens.txt` additions (after the existing 11 shots):

```
# R8 slice 2: THE CRATE (a 96 x 96 sleeve) and GRAVEYARD
data build/records/01-the-riff-96.spn 0x97020
crate adopt 0
tap HOME
wait 40
spin ALGO 7
wait 1400
shot screen-crate.png
press REC
wait 1100
release REC
wait 60
spin ALGO 1
wait 1400
shot screen-graveyard.png
```

Then copy `screen-crate.png` and `screen-graveyard.png` into `spinal-synth/docs/img/` and link them in
`docs/MANUAL.md`. Run:

```sh
spinal-synth/build/host/spinal-synth_host spinal-synth/tests/screens.txt spinal-synth/build/host
```

### 6. Builds

```sh
tools/build.py spinal-synth --web
tools/build.py spinal-synth
```

Report the exact flash / `.ram_text` / `.data+.bss` / pool / package numbers from the build output
(`spinal-synth/build/sizes.json` and the build's summary). Do not install on the unit without the
user's explicit word for that install; when asked, install, then check `screen`/`log` and have the hand
judge the two screens on the panel (D5).

### 7. Hardware pass checklist (after an authorised install)

- `screen` says the usual sentence; `log` has no crash.
- ALGO dial reaches THE CRATE and GRAVEYARD.
- With at least one record in the crate (put over USB once slice 3 lands, or a preloaded flash image):
  the cover appears in the sleeve window, name and tagline read, SELECT/PRESET browse and wear,
  PLAY drops/lifts the needle, K1–K4 change TEMPO/CHORUS/DELAY/REVERB live, SAVE says `SAVED <name>`
  and survives power-off, held REC asks `BURY?` then buries, GRAVEYARD lists it, held REC clears.
- The panel judgement of the two new screens (ink, layout, legibility) is the hand's, per D5.

## Budgets (measured 2026-12-27 on the host, web and device builds)

| Item | Measured |
| --- | --- |
| Flash (code + strings) | +6624 B → image **316384 B** (was 309760; slot 581564 B) |
| `.ram_text` | 16552 B, unchanged (app.c is XIP code) |
| `.data+.bss` | **81508 B** of 98304 (+784: `crate_ent` 704 B, counters, ui fields, settings + alignment) |
| `.pool` | **294840 B** of 344064 (+8160: `crate_buf`; 49224 B spare) |
| Web wasm | 172327 B (was 155382) |
| Flash data area | 256 KiB of 268 KiB free data area; 12 KiB spare |
| Device build | `5F4376BD`, package 616816 B |
| SAVE time | 2 sector erases (8–17 ms each) + up to 32 page programs (~2 ms each) + settings store save — to be timed on the unit |

## Risks and limits

- **Power loss during SAVE of a record** loses that one slot (reads EMPTY); other slots are intact.
  No A/B copy is kept for records.
- **SPN7 pays one reset** of saved settings and the saved grid on the first boot after the update
  (const Setlist and crate records survive).
- **Empty crate on a fresh unit**: slice 2 has no way to add a record on the unit itself; slice 3's
  SysEx exchange and slice 5's factory pack fill it. Hardware testing of the crate needs one of them
  or a host-built flash image.
- **Cover display**: covers taller than 140 rows are clipped; covers narrower than 240 are centred
  1:1 (no scaling). The two blessed sizes (96×96, 240×140) show whole.
- **`gate == 0`** in a record is floored to 1 in live state and saved back as 1 (the clock's floor,
  as `settings_apply` already does).
- **`bars`** changes the loop length for the sequencer only; `dbgstats`/`expect seqbar` still count
  sixteenths since the start.

## Open questions to confirm before building

1. **SPN7 reset**: remember the worn slot + bars in the settings record (154 B, one knowingly-paid
   reset), or keep the crate session RAM-only (no reset)? *Proposed: SPN7.*
2. **Held REC on THE CRATE** buries the worn record (and on GRAVEYARD clears all tombstones),
   overriding the global held-REC "clear the riff" on those two pages. *Proposed: yes; alternative
   is a settings row or burying only from the future `crate.py`.*
3. **K1–K4 on THE CRATE** are page 5's four (TEMPO / CHORUS / DELAY / REVERB, the THE RIFF precedent),
   not page 1's. *Proposed: page 5's.*
4. **The graveyard is page 9** of the ALGO dial, not a sub-view of page 8. *Proposed: page 9.*
5. **SAVE while a record is worn** writes the record's whole fixed part (band + tune), keeps name,
   tagline and cover, and also updates the settings record so boot returns to it. *Proposed: yes.*
6. **32 slots × 8 KiB** (256 KiB, `[0x97000, 0xD7000)`) — not 16 slots with A/B copies. *Proposed: 32.*
