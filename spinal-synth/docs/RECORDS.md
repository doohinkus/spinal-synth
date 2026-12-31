# R8 — The Bootleg Crate (records)

Status: **done — slice 1 (the `.spn` format, `tools/track.py`, round-trip tests) landed 2026-12-23;
slices 2 and 3 (the firmware crate, the loader, THE CRATE and GRAVEYARD, and the USB-MIDI SysEx exchange +
`tools/crate.py`) landed 2026-12-27; slice 4 (the store and maker pages and their headless tests) landed
2026-12-28; slice 5 (the factory bootleg pack built into the firmware) landed 2026-12-30.**
Full spec so PLAN.md stays lean.

Inspiration: `fm1-lofm` by Stephen Cummins (a lofi record player for the FM-1, GPL-3.0-only).
**Inspiration only — see the licence rule below.**

## The rule that makes this possible

fm1-lofm is GPL-3.0-only, and this firmware links JieLi's closed Bluetooth libraries, which means it must
never carry a single GPL file (`LICENSING.md`, `DESIGN.md`). Everything in this milestone is **clean-room**:
their README and public format *concepts* are readable; their source code is not, and nothing of theirs is
copied, ported, or translated. Our file format is our own (`.spn`), our tools are ours, our pages are ours.

## What a record is

One small file: a tune the sequencer plays, the band settings that dress it, and a cover.
Two envelopes — **4 KB (crate filler)** and **8 KB (sleeve)**, decided 2026-12-23: a record may be up to
8 KB; one up to 4 KB fits the filler envelope, one up to 8 KB the sleeve. Both covers are accepted —
**96×96** (1152 B of bits → 1380 B record, filler) and **240×140** (4200 B of bits → 4428 B record,
sleeve).

- **tune** — 64 steps × {scale degree (1–7) or absolute note, ratchet 1..4, palm-mute flag, tie, accent,
  power-chord fifth flag}, bars 1..4
- **band** — the engine's macro positions (pages 1–5: `mp[5][4]`, each 0..11), wave, filter mode,
  kit, drum pattern, scale lock (on/off, key, mode), octave, tempo, swing, gate, bars, the three LFO
  amounts and the LFO selector. No lofi band list — the band is the stack; the bass player is the Big
  Bottom. Carried **inline** in the record (decided 2026-12-23), so a record is self-contained.
- **cover** — 1-bit art, any size up to 240×240, row-major, MSB first, 1 = ink (the same packing as
  `art/png2splash.py`), in this repo's art language (candle, stones, tombstone, amp, wedges).
- **name** + one tagline line (the artist field — the artist is the FM-1).

## The text source

`spinal-synth/tracks/NN-name.txt` is the source of truth (text, reviewable, diffable). `tools/track.py`
packs it; `tools/track.py unpack` prints the canonical text back. `spinal-synth/tracks/01-the-riff.txt`
is the sample; the factory bootleg pack's five texts live in `spinal-synth/tracks/pack/` (slice 5, below).

The **STEPS grammar is decided** (2026-12-10, R5's first slice): positional, one token per step, always
sixty-four, canonical flag order, implemented once in `spinal-synth/riff.h` (`riff_parse` /
`riff_format`), tested in `spinal-synth/tests/riff_test.c` and in the simulator (`tests/basic.txt`, `riff` /
`riff_eq` / `expect riff_*`). `tools/track.py` and `web/store/spn.js` (used by `store/make.html`) mirror
that file; they do not invent a second rule. The Python mirror is `tools/track.py`'s `parse_step_token` /
`step_token` / `parse_steps` / `format_steps`.

```
NAME    SMOKED E STORM
TAGLINE the artist is the FM-1
COVER   art/records/smoked.png     build-time only: the .spn stores the cover bits, not this path
TEMPO   168
SWING   5
GATE    6
LOCK    ON E HARM MIN
OCTAVE  -1
BARS    2
DRUMS   D-BEAT
KIT     DISCO
WAVE    LEAD
FILTER  BAND
PAGE1   CRUNCH 9 REZO 2 SHRED 3 VOLUME 11
PAGE2   SHAPE 2 DETUNE 4 XMOD 3 BIG BOTTOM 3
PAGE3   RATE 1 AMOUNT 4 SHAPE 0 DEST 0
PAGE4   ATTACK 0 DECAY 3 SUSTAIN 9 RELEASE 1
PAGE5   TEMPO 5 CHORUS 3 DELAY 2 REVERB 2
LFO     4,0,0
LFO SEL FILTER
STEPS   1 1m 1m 1m 1 1 1 3^ 5r2 5r2 5r3 5r3m 5r4 5 C4+ F#3r2 ...
```

- **Comments and blank lines**: `#` at the start of a line and empty lines are ignored. Keywords are
  case-insensitive; values are written back canonical (upper case).
- **PAGE1 … PAGE5** are the five macro pages: four `MACRO VALUE` pairs per line, in any order, values
  0..11, macro names exactly the firmware's `MAC_NAME` table (page 1: CRUNCH REZO SHRED VOLUME; page 2:
  SHAPE DETUNE XMOD BIG BOTTOM; page 3: RATE AMOUNT SHAPE DEST; page 4: ATTACK DECAY SUSTAIN RELEASE;
  page 5: TEMPO CHORUS DELAY REVERB). Page numbers disambiguate the duplicate names (`SHAPE` on pages 2
  and 3, `TEMPO` on page 5 vs the clock).
- **TEMPO** here is the clock (40..245 bpm); page 5's `TEMPO` macro (0..11) is a separate field, the
  patch's mirror. **SWING** and **GATE** are 0..11; **BARS** 1..4; **OCTAVE** −2..+2.
- **LOCK** is `LOCK ON <KEY> <MODE>` or `LOCK OFF` (shorthand for `LOCK OFF E PENTA`); `LOCK <KEY>
  <MODE>` is read as ON. Keys are C, C#, D, D#, E, F, F#, G, G#, A, A#, B; modes are PENTA, NAT MINOR,
  PHRYG DOM, HARM MIN, DORIAN, BLUES.
- **DRUMS** NONE / PUNK / GALLOP / D-BEAT / BOOM / HALF; **KIT** ANALOG / PUNK / BLAST / DISCO / 666.8 /
  666.9 / 666.6 / 666.7; **WAVE** RIFF / BOTTOM / LEAD; **FILTER** LADDER / BAND / HIGH.
- **LFO** carries the three amounts `FILTER,PITCH,AMP` (0..11 each); `LFO SEL` is FILTER, PITCH or AMP.
- **STEPS** is sixty-four tokens of riff.h's grammar: pitch `.` rest / `1`..`7` degree / `C4`, `F#3`,
  `Bb2` absolute note (C0..G9), then articulation in canonical order: `r2` `r3` `r4` ratchet, `m` palm
  mute, `^` tie, `>` accent, `+` power chord (adds the fifth). A rest carries none (`.m` is refused, with
  the line and token index). Typed in any order, the canonical order is what comes back.
- **Defaults**: NAME and STEPS are required; every other field defaults to the firmware's own defaults
  (`app.c` `settings_defaults` and `mp`): TAGLINE empty, TEMPO 155, SWING 0, GATE 6, LOCK ON E PENTA,
  OCTAVE 0, BARS 4, DRUMS GALLOP, KIT ANALOG, WAVE RIFF, FILTER LADDER, PAGE1 9/2/3/9, PAGE2 2/4/3/3,
  PAGE3 1/4/0/0, PAGE4 0/3/9/1, PAGE5 5/3/2/2, LFO 4,0,0, LFO SEL FILTER.
- **COVER** names a PNG (or any PIL image) read by `build` / `build_record`; pixels brighter than
  mid-grey are ink; transparent pixels are black. The path is **not** stored in the `.spn` — `unpack`
  prints no COVER line unless one is passed back.

## The `.spn` file (SPN8, version 1)

Little-endian, packed, no padding. Magic `SPN8`, version `1`, then a fixed 224-byte part, the cover bits,
and a trailing zlib CRC-32.

| Offset | Size | Field | Values / notes |
| --- | --- | --- | --- |
| 0 | 4 | magic | `SPN8` |
| 4 | 2 | version | `1` (u16 LE) |
| 6 | 2 | reserved | must be 0 |
| 8 | 16 | name | ASCII, NUL-padded, at most 15 characters |
| 24 | 32 | tagline | ASCII, NUL-padded, at most 31 characters |
| 56 | 20 | `mp[5][4]` | page-major, each 0..11 |
| 76 | 1 | `wave` | 0 RIFF, 1 BOTTOM, 2 LEAD |
| 77 | 1 | `fmode` | 0 LADDER, 1 BAND, 2 HIGH |
| 78 | 1 | `kit` | 0..7 (ANALOG, PUNK, BLAST, DISCO, 666.8, 666.9, 666.6, 666.7) |
| 79 | 1 | `pat` | 0..5 (NONE, PUNK, GALLOP, D-BEAT, BOOM, HALF) |
| 80 | 1 | `locked` | 0..1 |
| 81 | 1 | `tonic` | 0..11 (C..B) |
| 82 | 1 | `mode` | 0..5 (PENTA, NAT MINOR, PHRYG DOM, HARM MIN, DORIAN, BLUES) |
| 83 | 1 | `octave` | i8, −2..+2 |
| 84 | 1 | `bpm` | 40..245 |
| 85 | 1 | `swing` | 0..11 |
| 86 | 1 | `gate` | 0..11 |
| 87 | 1 | `bars` | 1..4 |
| 88 | 3 | `lfo_amt[3]` | filter, pitch, amp; each 0..11 |
| 91 | 1 | `lfo_sel` | 0 FILTER, 1 PITCH, 2 AMP |
| 92 | 128 | `steps[64]` | 64 × `{ u8 pit, u8 art }` — exactly riff.h's `riff_step` |
| 220 | 2 | `cover_w` | u16 LE pixels, 0..240 (0 with `cover_h` 0 = no cover) |
| 222 | 2 | `cover_h` | u16 LE pixels, 0..240 |
| 224 | N | cover bits | `N = (w*h + 7) / 8`, row-major, MSB first, 1 = ink |
| 224+N | 4 | CRC-32 | zlib CRC-32 over bytes `0 .. 224+N-1`, u32 LE last |

- `steps[i].pit`: `0` rest, `1..7` a scale degree, `0x80 | midi` an absolute note.
- `steps[i].art`: bit 0 `R_MUTE`, bit 1 `R_TIE`, bit 2 `R_ACC`, bits 3–4 `(ratchet − 1)`, bit 5
  `R_FIFTH`; bits 6–7 must be 0, and a rest's art must be 0.
- Fixed part 224 B + CRC 4 B = **228 B minimum**. A 96×96 cover adds 1152 B → **1380 B**; a 240×140
  cover adds 4200 B → **4428 B**; the largest allowed cover (240×240) gives 7428 B. A record over 8192 B
  is refused with the sleeve envelope's error.
- The firmware's own saved-settings record (`SPN7`, `OBJ_SETTINGS`, 156 B since R8 slice 2) and the
  8-slot user patch bank (`OBJ_PATCH`) are separate, smaller things; the crate is this new format.

## Tools

- `tools/track.py build TEXT [-o OUT] [--cover IMAGE]` — packs `OUT` (default
  `build/records/<text stem>.spn`), prints `built <path>: <size> B, cover <WxH|none>, <envelope>`.
  `--cover` overrides the text's `COVER` line; relative paths resolve against the text file's directory.
- `tools/track.py unpack FILE.spn [-o TEXT]` — prints (or writes) the canonical text.
- `tools/track.py check FILE.spn` — validates magic, version, reserved, exact length, CRC-32, every
  field range and the cover; prints `ok <file>: '<name>', <size> B, cover <WxH|none>, <envelope>`;
  exit 0 or 1 with a `track.py: ...` message naming what is wrong.
- `tools/crate.py` (slice 3) will be the same crate exchange from the command line (list/put/del over
  USB-MIDI sysex) and serve as the simulator tests' reference — mirroring how the base treats its own
  tools as test oracle.
- **Decided in R5:** the step-grid data round-trips to/from this text grammar (no bespoke internal
  encoding that can't serialize) — the grid is 64 × {pitch, art}, 128 bytes, and every bit of it is sayable.
- Library API in `tools/track.py`: `parse_text`, `format_text`, `build_record`, `pack`, `unpack`, `check`,
  `crc32`, `load_cover`, `parse_step_token`, `step_token`, `parse_steps`, `format_steps`, `TrackError`.
- Tests: `tests/track_test.py` (240 checks, run `python3 tests/track_test.py`) covers grammar parity with
  `riff_test.c`, text → .spn → text identity, the golden bytes and CRC `C3D26A88`, every rejection, cover
  packing, and the CLI. The repo's sample record is `spinal-synth/tracks/01-the-riff.txt`.
- The factory pack's tools (slice 5): `spinal-synth/art/make_covers.py` (art → the five
  `spinal-synth/art/records/*.png` sleeves), `spinal-synth/tracks/pack2c.py` (texts + covers →
  `spinal-synth/pack.h`), and `spinal-synth/tests/pack_check.py` (all three layers, plus
  `spinal-synth/tests/pack.txt` in the host simulator).

## On the FM-1 (landed 2026-12-27, slice 2)

The two pages are the ALGO dial's eighth and ninth stops (nine stops, wrapping both ways; on `SETTINGS`
ALGO never turns rows: clockwise → THE RIFF, counter-clockwise → RIFF & FX):

- **THE CRATE (page 8)** is the record player. Its body is the sleeve: a 240 × 140 cover window at the top
  (the cover drawn 1:1 — a 240×140 sleeve fills it, a smaller one like 96×96 is centred, a taller one up to
  240×240 is centred and clipped at 140 rows), then the record's name, its tagline, the live position
  (`n/N`), the envelope label (`4 KB FILLER` / `8 KB SLEEVE`), and either `SLOT n` or `EDITED` (the SAVE
  lamp's state) with the 16-tick bar cursor while the clock runs. An empty crate shows `CRATE EMPTY` and
  `NO RECORDS` (or `<n> BURIED`).
- **SELECT / PRESET** browse the live records, wrapping, and wear each one at once (the band, the lock,
  the clock, the LFO, the grid) — the same walk on either knob. **PLAY** puts the needle down (the R5
  sequencer runs the record and MIDI out mirrors it: lead on channel 1, chord root+fifth where `+` is
  written, drums on 10) and again lifts it; changing records lifts it first.
- **K1–K4 on THE CRATE** are page 5's four, exactly as on THE RIFF: `TEMPO / CHORUS / DELAY / REVERB`.
  Every edit made while a record is worn (the twenty macros on pages 1–5, wave, filter, kit, pattern,
  swing, gate, lock, key, mode, octave, LFO, the clock, the recorder's grid) lights SAVE.
- **SAVE** while a record is worn rebuilds the `.spn`'s 224-byte fixed part from the live instrument
  (band **and** tune), keeps the record's name, tagline and cover **byte for byte**, recomputes the
  CRC-32 and rewrites the slot; it also writes the SPN7 settings record so power-off returns to the same
  record and face. With no record worn SAVE is the settings save as before.
  - Two load-time mirrors the instrument already has: `DETUNE` (page 2) follows `SHRED` (page 1), and
    page 5's `TEMPO` stop follows the clock (`tempo_stop(bpm)`). A record whose file disagrees with
    those is worn with the mirror applied (exactly as `patch_load` does for a Setlist patch), and SAVE
    writes the worn values.
- **Bury and the graveyard.** On THE CRATE, holding **REC** ~300 ms asks `BURY? <name>` and at 1 s clears
  the record's live bit in place (its payload stays for the tombstone) and wears the next live record if
  any; the release from the prompt on is swallowed, never a recorder punch. **GRAVEYARD (page 9)** lists
  one tombstone per buried slot (`SELECT`/`PRESET` scroll the list, `SLOT n` on each row); holding **REC**
  there asks `CLEAR GRAVEYARD?` and at 1 s erases every buried slot's sectors so the slots are free
  again. Burying or clearing also refreshes the settings record so boot never points at a buried slot.
- **A Setlist patch takes the face back**: turning PRESET on any other page, the PATCH row, or SAVE TO
  loads a patch and detaches the record. While a record is worn the SETTINGS `PATCH` row shows the
  record's name. The settings file from a computer also detaches.
- **`BARS` is now read**: the sequencer loops steps `0 .. bars*16-1` (the kit masks loop the same
  span), so a 2-bar record plays its first 32 steps only and wraps there.
- **A fresh unit's crate comes with the factory bootleg pack**: five records in slots 0..4, each with a
  240 × 140 sleeve (slice 5, below). More records arrive over USB with `tools/crate.py` (the SysEx
  exchange, slice 3), the [record store](store/) or the [record maker](store/make.html) (slice 4).

### The crate in flash (the layout `tools/crate.py` and the pages will mirror)

The crate is the first 256 KiB of the flash data area, at `0x97000` (32 slots of 8 KiB = two 4 KiB
sectors each), and is plain data, not a store object and not a resource region. The update loader never
writes the data area unless a package carries `res.bin`, and Spinal Synth does not set `resources =`,
so records survive every install.

```
0x97000 .. 0xD7000   crate: 32 slots x 0x2000 (slot i at 0x97000 + i*0x2000)
0xD7000 .. 0xDA000   spare (3 sectors, left erased)
0xDA000 .. 0xDC000   OBJ_PATCH  (user patch bank, store A/B)
0xDC000 .. 0xDE000   OBJ_PANEL  (store A/B)
0xDE000 .. 0xE0000   OBJ_BLE    (store A/B)
0xFC000 .. 0xFE000   OBJ_SETTINGS (SPN7, 156 B, store A/B)
```

Each slot is a 32-byte header followed by one complete `.spn` file, all little-endian:

| Offset | Size | Field | Value |
| --- | --- | --- | --- |
| 0 | 4 | `magic` | `CRT1` (u32 `0x31545243`) |
| 4 | 1 | `state` | `0x01` live, `0x00` buried (bit cleared in place), `0xFF` erased |
| 5 | 1 | `version` | 1 |
| 6 | 2 | `reserved` | 0 |
| 8 | 4 | `seq` | write counter (old + 1, 1 if none) |
| 12 | 4 | `len` | the `.spn`'s exact length, 228..8160 |
| 16 | 4 | `crc` | zlib CRC-32 of the `.spn` bytes (the whole payload, its trailing CRC included) |
| 20 | 4 | `reserved` | 0 |
| 24 | 4 | `hcrc` | zlib CRC-32 of header bytes 0..23 with byte 4 read as `0x01` |
| 28 | 4 | `reserved` | 0 |
| 32 | `len` | payload | the complete `.spn` file, byte for byte |

The `state` byte is outside `hcrc` so burying is one `plat_data_write` that clears it. A slot is **live**
when the header checks, `state == 0x01`, `crc` matches the payload and `spn_check` accepts the file; it is
**buried** when the same holds with `state == 0x00`; anything else is **empty**. Writing a slot erases its
two sectors, writes the payload, then writes the header last as the commit record. A power cut during a
save loses only that slot. The C parser is `spinal-synth/crate.h`; the tests are
`spinal-synth/tests/crate_test.c`, `spinal-synth/tests/basic.txt`'s crate section and
`spinal-synth/tests/crate_flash_check.py` (validates a host flash dump with `tools/track.py`).

### The crate exchange (USB-MIDI SysEx, slice 3, landed 2026-12-27)

Records go on and come off over USB-MIDI SysEx. The firmware's handler is `app_sysex` in
`spinal-synth/app.c` (`#define APP_SYSEX` in app.h); the computer's tool is `tools/crate.py`; the
host test is `spinal-synth/tests/crate_tool_test.py`.

Wire format: `F0` + `pack7(body)` + `F7`, where `pack7` is `tools/fm1_install.py`'s 7-bit packing
(the same as `crate_pack7` in `crate.h`). Request body: `7D 53 43 <op> <args...>`. Answer body:
`7D 53 43 <op> <status> <payload...>`. Multi-byte fields are little-endian.

| Op | Name | Request args | Answer payload |
| --- | --- | --- | --- |
| 1 | INFO | — | version (1)=1, slots (1)=32, live (1), buried (1), max record (u16)=7428, chunk (u16)=512 |
| 2 | LIST | slot (1) | state (1: 0 empty, 1 live, 2 buried), len (u16), cover_w (1), cover_h (1), name[16] |
| 3 | READ | slot (1), off (u16), n (u16) | off (u16), n (u16), n bytes of that slot's `.spn` |
| 4 | BEGIN | len (u16) | slot (1): picks the first EMPTY slot, erases its two sectors, opens a receive |
| 5 | DATA | off (u16), n (u16), n bytes | got (u16): bytes received so far (must come in order) |
| 6 | COMMIT | — | slot (1), len (u16): validates the `.spn`, writes the header last, rescans, says `SAVED <name>` |
| 7 | ABORT | — | abandons the receive and erases the slot |
| 8 | BURY | slot (1) | marks the slot buried (its tombstone) |
| 9 | CLEAR | — | erases every buried slot's sectors |

Status codes: 0 ok, 1 bad frame, 2 bad slot, 3 bad length, 4 bad record, 5 crate full, 6 flash
error, 7 out of order, 8 no transfer. The largest frame the platform hands to `app_sysex` is 640
bytes between `F0`/`F7`; a 512-byte `DATA` chunk is 520 bytes before packing and 597 on the wire.

`tools/crate.py`:

```
python3 tools/crate.py [--port NAME] info
python3 tools/crate.py [--port NAME] list
python3 tools/crate.py [--port NAME] put FILE [FILE ...]      (.spn, or a track text: built here)
python3 tools/crate.py [--port NAME] get SLOT [OUT]          (default OUT build/records/slot-NN.spn)
python3 tools/crate.py [--port NAME] bury SLOT
python3 tools/crate.py [--port NAME] clear                   (erase the graveyard)
```

`--serve-cmd "CMD"` runs a host simulator (`spinal-synth_host --serve OUTDIR`) instead of an FM-1.
A record is put into the first EMPTY slot; to replace one, bury it, clear the graveyard, and put
it again. The firmware validates the whole record with `spn_check` before committing it, and
`crate.py` validates with `tools/track.py` both before sending and after reading back.

## The pages

Status: **landed 2026-12-28 (slice 4)**. Sources live in `web/store/`; `tools/make_site.py` copies that folder
into the site as `store/`. Both pages share `style.css`, `spn.js` (the `.spn` codec mirroring `tools/track.py`),
`crate.js` (the crate SysEx client mirroring `tools/crate.py`) and `port.js` (Web MIDI port discovery using
`web/fm1ports.js`).

- `store/index.html` — the record store: a sleeve grid; reads the FM-1's crate over **Web MIDI** (Chrome/Edge),
  puts records on (`.spn` or track text) and takes them off (bury, plus clear graveyard). Each live record's
  cover is drawn from its packed bits. Reuses the base's sysex plumbing (`plat_sysex`, the installer's MIDI idioms).
- `store/make.html` — the record maker: type the text → build the `.spn` in the browser (WASM-free, plain JS
  packing mirroring `tools/track.py`) → onto the FM-1 or download; "start from a beat" seeds the steps from the
  kick lane of `DRUM_L` (GALLOP, D-BEAT, PUNK, BOOM, HALF — our answer to `.sty` import: metal people don't bring
  Yamaha style files); a cover image can be loaded and is thresholded into 1-bit bits.
- Both pages ride the site build (`tools/make_site.py` layout, fork-local additions), fonts and all, no outside hosts.
- Headless tests: `node spinal-synth/tests/store_test.mjs` — `spn.js` byte-for-byte against `tools/track.py` (text,
  cover, unpack, errors), `crate.js` encode/decode against `tools/crate.py`, the JS `Client` against
  `spinal-synth_host --serve`, beat seeding, and the site copy.

## The factory bootleg pack (slice 5, landed 2026-12-30)

A fresh unit's crate is not empty: the firmware ships with the first bootleg pack, five complete
`.spn` records, and writes them into slots 0..4 on its first boot. It **folds into** R6's factory
Setlist rather than replacing it: the 64 factory patches stay as they are, and the five records
start from five of their faces.

| Slot | Record | From the Setlist | Band | Cover (240 × 140) |
| --- | --- | --- | --- | --- |
| 0 | `THE RIFF` | `SETLIST[0]` THE RIFF | E PENTA, octave 0, 155 bpm, GALLOP, ANALOG, RIFF, 4 bars | the band's three faces (`band.h` `BAND_FACE`) |
| 1 | `BIG BOTTOM` | `SETLIST[1]` BIG BOTTOM | E PENTA, octave −1, 132 bpm, BOOM, 666.8, BOTTOM, 4 bars | the AMP STACK skull (`stack.h` `STACK_SKULL`) |
| 2 | `GOES TO 11` | `SETLIST[2]` GOES TO 11 | E PENTA, octave 0, 176 bpm, D-BEAT, BLAST, RIFF, 4 bars | the collapse, past eleven (`past11.h` `PAST_BITS[2]`) |
| 3 | `STONEHENGE` | `SETLIST[4]` STONEHENGE | E NAT MINOR, octave 0, 128 bpm, BOOM, 666.8, RIFF, 4 bars | the stones standing (`art/splash-stone.png`) |
| 4 | `SHREDDER` | `SETLIST[18]` SHREDDER | E HARM MIN, octave 0, 168 bpm, PUNK, ANALOG, LEAD, 4 bars | the band as skulls (`band.h` `BAND_SKULL`) |

- **Sources:** `spinal-synth/tracks/pack/NN-name.txt` (the text, with `COVER` lines) and
  `spinal-synth/art/records/NN-name.png` (the sleeves).
- **Sleeves:** `python3 spinal-synth/art/make_covers.py` cuts the five 240 × 140 1-bit PNGs from
  the app's own art (`band.h`, `stack.h`, `past11.h`, `art/splash-stone.png`); 255 = ink, 0 = paper.
  Each record is a 4428-byte sleeve record (8 KB envelope) and fills THE CRATE's sleeve window 1:1.
- **Header:** `python3 spinal-synth/tracks/pack2c.py` builds every `tracks/pack/*.txt` with
  `tools/track.py` and writes `spinal-synth/pack.h`: `PACK_N` (5), `PACK_0`..`PACK_4` (each
  record's exact `.spn` bytes), `PACK_DATA[]` and `PACK_LEN[]`. Checked in; do not edit by hand.
- **Seeding (`app.c`, `app_init` → `crate_seed_pack`):** at boot, if `set.pack` is 0 and the crate
  holds no live and no buried record, each record is copied through `crate_buf` (the flash
  program reads its source from RAM) and written with `crate_write_slot` into slots 0..4; the
  boot then rescans. It happens once: `set.pack` is set to 1, so burying every record and clearing
  the graveyard leaves the crate empty, and later boots do not put the pack back. The flag is saved
  with the next settings write (SAVE, bury and clear all write the settings record). It rides the
  two bytes of tail padding SPN7 already had (offset 154, after the grid), so `sizeof(settings_t)`
  stays 156, the magic stays `SPN7`, every saved record keeps its grid byte for byte, and no reset
  is paid. A fresh unit's defaults have `pack = 0`; an old SPN7 record's zeroed padding reads 0
  too, so a unit upgraded with an empty crate gets the pack on its first boot as well.
- **Wearing is the crate's ordinary path:** entering THE CRATE wears the first live record, PRESET
  and SELECT browse and wrap, PLAY runs the tune, SAVE writes the band and tune back keeping the
  name, tagline and cover byte for byte.
- **Tests:** `python3 spinal-synth/tests/pack_check.py` checks the sleeves against
  `art/make_covers.py`, `pack.h` against `tracks/pack2c.py`, each packed record against
  `tools/track.py`'s build of its text (`PACK_N` 5 records, each unpacking as a 240 × 140 sleeve),
  and runs `spinal-synth/tests/pack.txt` in a fresh host simulator (the pack written at boot, THE
  CRATE wearing and walking all five, PLAY, SAVE + reboot, and no re-seed after the crate is
  emptied). `tests/basic.txt` starts by checking the fresh pack (`crate_live 5`) and then wipes it
  for the R1–R6 sections; `tests/crate_tool_test.py` checks the pack over the SysEx exchange
  (`INFO` live 5, slots 0..4 byte for byte, a put landing in slot 5); `tests/store_test.mjs` checks
  the JS client sees it too.

## Milestone slices

1. **Done 2026-12-23 (host only):** text grammar + `.spn` packing spec + `tools/track.py` +
   round-trip tests (`tests/track_test.py`, 240 checks, 0 failures; sample track
   `spinal-synth/tracks/01-the-riff.txt`).
2. **Done 2026-12-27:** firmware crate (32 × 8 KiB slots at `0x97000`), `crate.h` loader and
   validator, THE CRATE and GRAVEYARD pages, SPN7 settings record, `bars` in the sequencer, host
   tests (`crate_test.c` 99 checks; `basic.txt` crate section; `crate_flash_check.py`).
3. **Done 2026-12-27:** SysEx file exchange in firmware (`app_sysex`, ops INFO/LIST/READ/BEGIN/DATA/
   COMMIT/ABORT/BURY/CLEAR) + `tools/crate.py` + `spinal-synth/tests/crate_tool_test.py` (host
   simulator over `--serve`, 41 checks) + an INFO frame check at the end of `basic.txt`.
4. **Done 2026-12-28:** store/make pages (`web/store/index.html`, `make.html`, `spn.js`, `crate.js`,
   `port.js`) + headless tests (`spinal-synth/tests/store_test.mjs`, 129 checks, 0 failures)
5. **Done 2026-12-30:** the factory bootleg pack — five factory records with 240 × 140 covers in
   `pack.h`, written into a fresh unit's crate at boot (folds into R6's factory setlist; see "The
   factory bootleg pack" above).

## Decisions and open questions

- ~~R5: does the step grid want per-step articulation beyond ratchet/mute?~~ Decided with the grammar
  (2026-12-10): ratchet, tie, mute, accent, fifth. `riff.h` is the rule; adding a flag later is a format
  version bump, so the set is closed for now.
- ~~R6: crate byte budget → 4/8 KB split and whether the `resources =` window is warranted~~ Decided
  2026-12-23: both envelopes are accepted — a record up to 4 KB is a filler record, up to 8 KB a sleeve
  record; covers 96×96 and 240×140 both build (1380 B and 4428 B). Slice 2 answered the `resources =`
  question: the crate is plain data in the main data area (`0x97000..0xD7000`), no resource region; a
  future resource region must not overlap the crate.
- ~~whether records should be able to name a patch (cross-reference into R6's Setlist) or carry their
  band inline~~ Decided 2026-12-23: **inline and self-contained** — the record carries the full band
  block, not a patch reference.
