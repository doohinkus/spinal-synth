# R8 — The Bootleg Crate (records)

Status: **in progress — slice 1 (the `.spn` format, `tools/track.py`, round-trip tests) landed 2026-12-23.**
Slices 2–5 remain (firmware crate, SysEx exchange, store/maker pages, factory pack). Full spec so PLAN.md
stays lean.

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
packs it; `tools/track.py unpack` prints the canonical text back.

The **STEPS grammar is decided** (2026-12-10, R5's first slice): positional, one token per step, always
sixty-four, canonical flag order, implemented once in `spinal-synth/riff.h` (`riff_parse` /
`riff_format`), tested in `spinal-synth/tests/riff_test.c` and in the simulator (`tests/basic.txt`, `riff` /
`riff_eq` / `expect riff_*`). `tools/track.py` and (in slice 4) `store/make.html` mirror that file; they do
not invent a second rule. The Python mirror is `tools/track.py`'s `parse_step_token` / `step_token` /
`parse_steps` / `format_steps`.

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
- The firmware's own saved-settings record (`SPN6`, `OBJ_SETTINGS`, 152 B) and the 8-slot user patch
  bank (`OBJ_PATCH`) are separate, smaller things; the crate is this new format.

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

## On the FM-1

- **PRESET/SELECT** browses the crate: cover + name on screen (the candle column doubles as the sleeve window)
- **PLAY** puts the needle down (R5's sequencer runs the record); again lifts it
- **K1–K4** ride the record's macros live; **SAVE** re-saves the record's band block (wears the file, not the patch)
- the crate lives in its flash partition (sized in R6); a **graveyard** screen: one tombstone per buried slot
  (`docs/img/references/drums-tombstone.jpeg` pays off here)
- MIDI out plays the tune as it sounds (channel 1 lead, chord root+fifth on 1 where locked chords apply, drums
  on 10 when the pattern's drum lane is enabled) so the band can follow
- `bars` is in the format but the firmware does not read it yet; slice 2's loader is what makes a record's
  bars and band drive the instrument.

## The pages

- `store/index.html` — the record store: a sleeve grid; reads the FM-1's crate over **Web MIDI** (Chrome/Edge),
  puts records on and takes them off. Reuses the base's sysex plumbing (`plat_sysex`, the installer's MIDI idioms).
- `store/make.html` — the record maker: type the text → build the `.spn` in the browser (WASM-free, plain JS
  packing mirroring `tools/track.py`) → onto the FM-1 or download; "start from a beat" seeds the steps from a
  gallop/d-beat drum pattern (our answer to `.sty` import — metal people don't bring Yamaha style files).
- Both pages ride the site build (`tools/make_site.py` layout, fork-local additions), fonts and all, no outside hosts.

## Milestone slices

1. **Done 2026-12-23 (host only):** text grammar + `.spn` packing spec + `tools/track.py` +
   round-trip tests (`tests/track_test.py`, 240 checks, 0 failures; sample track
   `spinal-synth/tracks/01-the-riff.txt`).
2. firmware: crate partition, loader, record select + needle-down UI, the graveyard
3. sysex file exchange in firmware + `tools/crate.py` + simulator scripted tests
4. store/make pages + headless tests (page logic against the crate.py oracle)
5. first bootleg pack: five factory records with covers (folds into / replaces R6's factory setlist)

## Decisions and open questions

- ~~R5: does the step grid want per-step articulation beyond ratchet/mute?~~ Decided with the grammar
  (2026-12-10): ratchet, tie, mute, accent, fifth. `riff.h` is the rule; adding a flag later is a format
  version bump, so the set is closed for now.
- ~~R6: crate byte budget → 4/8 KB split and whether the `resources =` window is warranted~~ Decided
  2026-12-23: both envelopes are accepted — a record up to 4 KB is a filler record, up to 8 KB a sleeve
  record; covers 96×96 and 240×140 both build (1380 B and 4428 B); the `resources =` partition question
  belongs to slice 2's crate sizing.
- ~~whether records should be able to name a patch (cross-reference into R6's Setlist) or carry their
  band inline~~ Decided 2026-12-23: **inline and self-contained** — the record carries the full band
  block, not a patch reference.
