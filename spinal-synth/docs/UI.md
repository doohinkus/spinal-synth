# Spinal Synth — UI inventory (screen by screen)

Purpose: the canonical vocabulary for assessing and updating the UI. Every name here is the
**string the code itself uses** (`spinal-synth/app.c`), quoted with its source anchor, so sections
can be referenced and changed without guessing terminology.

Verified against: `app.c` (UI section from `/* ----- UI ----- */`), `app.h`,
`fm1-base/include/plat.h` (control enums), `docs/MANUAL.md`, `tests/screens.txt`, `fm1.toml`.
Date: 2026-12-13; docs sync 2026-12-14 (host suite re-run green: 312 assertions, exit clean —
slice A's Setlist, D5's lens ink, and the keys band's retirement all folded in below).
Docs sync 2026-12-16 (**UI slice A: the control grammar pass begins** — the lens became page 7,
ALGO became the screen dial, SEQ/ENV jump where their labels point; **slice B: the combo grammar**
— held SEL fires combustion behind a `COMBUSTION?` ask, held HOME/SEQ turn SELECT for mode/filter,
held FX turns PRESET for the wave, and PRESET itself walks the 64-patch Setlist; host 368 green.
**Post-B, from the hand: the Setlist never drums** — 29 silent faces re-armed, `patchbad` counts
`DRUMS_NONE` now; host 370 green. **Slice C: the band's page grew to twelve rows and learned to
window** (eight visible, cursor-centred, tick column for position) — WAVE/MODE/FILTER got their
row-homes beside slice B's combos, SWING/GATE landed D2 (rows + the SPN4 wiring through `SAVE` and
`reboot`), and D1 closed the Bluetooth leak: the scan dies with its row, the dial answers again;
host 414 green. **Docs sweep after C: `docs/MANUAL.md` rewritten whole against this file** — the
grammar's three rules up front, all seven screens, every combo, the twelve-row page, the never-silent
setlist; the linked PNG set re-shot from `tests/screens.txt` into `docs/img/` (all captions checked
against the pixels).
**LFO & ENV redesign, 2026-12-18:** page 3 becomes LFO (`RATE / DEPTH / SHAPE / DEST`), page 4
becomes ENV (`ATTACK / DECAY / SUSTAIN / RELEASE`), page 1's SUSTAIN becomes REZO, and DUCK was
removed (a brief `rsv`-byte home came and went the same day: on the panel it masked the amp
envelope, and the hand asked for it gone). The record was 148 bytes / SPN4 then; the 64 Setlist
rows had their page-3/4 numbers re-set by hand. The amp ADSR is live: a held note hears a knob turn.
**DEST split, 2026-12-19:** page 3 is `RATE / AMOUNT / SHAPE / DEST` over two halves, the three
destinations run at once with one amount each, AMP is per voice, and the record is **152 bytes /
SPN5** (`lfo_amt[3]` + `lfo_sel`) with one paid reset.
**The clock's own byte, 2026-12-20:** the record is **SPN6** (still 152 bytes: `bpm` filled the
pad), tap tempo is gone, and `tempo_set` is the row's, the knob's and CC 36's one door.
**R6 slice B, 2026-12-20:** the user patch bank landed — eight CRC'd slots in `OBJ_PATCH`, the
`SAVE TO` row, the 72-stop PATCH/PRESET walk and the `patches` companion file. The store object
sits in the data area at `0xDA000`: the paper's `0xFA000` is update staging (refused by the store's
own check, and overwritten by every install).
**R6 slice C, 2026-12-20:** the MIDI maps landed — the twenty macros as CC 20..39 in and out (a
paced ring for sweeps), the kit out on channel 10, and Program Change/clock/learn/TRS out declined
with reasons (§2's MIDI maps note).
**R6 slice D, 2026-12-20:** D4 (the arena's shut stages touch no ring), D3 (the two dead `input()`
fallbacks and their name tables dropped) and D7 (a KIT turn plays a short backbeat audition) landed;
D7's figure was judged on the unit and passed.
**R8 slice 2, 2026-12-27:** two new pages on the ALGO dial — **THE CRATE** (page 8, the record player:
sleeve window, name, tagline, counter, envelope/slot, bar cursor) and **GRAVEYARD** (page 9, one
tombstone per buried record). `SELECT`/`PRESET` browse the crate on its page and wear the record whole;
`PLAY` is the needle; `K1`–`K4` are page 5's four; `SAVE` writes the worn record (and the settings
record); held `REC` buries a record on THE CRATE and clears the tombstones on GRAVEYARD. The settings
record is **SPN7, 156 bytes** (`bars` + `crate`; `expect setsize 156`). `BARS` now loops the sequencer
over `bars*16` steps.
**2026-12-29:** the KIT-row drum audition (D7) was removed; turning KIT changes the face and speaks its
name, with no drum hits.

> **Resolved 2026-12-14:** `PLAN.md`'s "Encoder map (5 pages)" table has been corrected to match
> `MAC_NAME` in `app.c` (pages 4 and 5 were stale). `MAC_NAME` remains the source of truth; the two
> documents now agree.

---

## 0. Canonical names (glossary)

| Term (use this) | Code identifier | Meaning |
| --- | --- | --- |
| **macro page** | `set.page` (1–5) | One of the five screens of four macro bars |
| **the band's page** / **SETTINGS** | `set.page == NPAGE_SET` (6), `PAGE_NAME[5]` = `"SETTINGS"` | The sixth screen: **thirteen setting rows** at a 24 px pitch in an **eight-row window** — slice C scrolled the list under its cursor and lit a tick column for position. GLO opens it; it is also a stop on the screen dial, where ALGO leaves it (clockwise → AMP STACK, counter-clockwise → GRAVEYARD) rather than turning rows |
| **setting row** | `ui.set_row`, `SET_NAME[]` = `COLOUR, BLUETOOTH, TEMPO, KIT, DRUMS, PATCH, SAVE TO, WAVE, MODE, FILTER, SWING, GATE, CLEAR RIFF` | A line on the band's page; WAVE/MODE/FILTER are the row-homes of slice B's combos, SWING/GATE landed D2, SAVE TO is slice B's bank write |
| **THE RIFF page** | `set.page == NPAGE_RIFF` (7), `PAGE_NAME[6]` = `"THE RIFF"` | The sequencer's own screen, now the band's 1-bit portrait (`band.h`): K1–K3 wipe the three figures face → skull (skull from the top down), K4 lights the twinkling sparkles; the header's far right carries play/pause. SEQ jumps here, the ALGO dial stops here, the record carries it |
| **THE CRATE page** | `set.page == NPAGE_CRATE` (8), `PAGE_NAME[7]` = `"THE CRATE"` | R8 slice 2's record player: the 240×140 sleeve window (the record's 1-bit cover, 1:1, centred, clipped past 140 rows), name, tagline, `n/N`, envelope label, `SLOT n` or `EDITED`, bar cursor. The ALGO dial's eighth stop; `SELECT`/`PRESET` browse, `PLAY` the needle, `K1`–`K4` page 5's four, `SAVE` the worn record, held `REC` buries it |
| **GRAVEYARD page** | `set.page == NPAGE_GRAVE` (9), `PAGE_NAME[8]` = `"GRAVEYARD"` | R8 slice 2: one tombstone per buried slot, windowed like SETTINGS; `SELECT`/`PRESET` scroll, held `REC` clears the tombstones (`CLEAR GRAVEYARD?` → `GRAVEYARD CLEARED`) |
| **crate record** | `crate_cur` (slot worn, −1 none), `crate_ent[APP_CRATE_SLOTS]` (RAM index), `crate_buf` (`.pool` staging) | A `.spn` file in one of 32 8 KiB slots at flash `0x97000` (app.h `APP_CRATE_BASE`): 32-byte `CRT1` header + the file; `crate.h` parses it; see §4b |
| **screen dial** | `EN_ALGO` in `input()` | The knob walks the nine screens, one detent a stop, wrapping. On SETTINGS it never turns rows: clockwise leaves for AMP STACK (page 1), counter-clockwise for GRAVEYARD (page 9) |
| **combo (held button + knob)** | `ui.hold_t[]`, `ui.hold_acted` in `input()` | SEL / HOME / FX / SEQ act on **release** (REC's rule generalized); held, HOME + SELECT walks the mode, SEQ + SELECT the filter, FX + PRESET cycles the wave; a hold that did something **swallows its tap** |
| **LFO page** (page 3) | `set.page == 3`, `PAGE_NAME[2]` = `"LFO"`, `ui.lfo_sub` | One oscillator in two halves: **1/2** `K1 RATE + K3 SHAPE` (the shape's label and its 16 × 16 waveform icon over its full-width waveform), **2/2** `K2 AMOUNT + K4 DEST` (three full-width icon cells, each with its own meter, the selected one framed). K1 RATE and K2 AMOUNT use the icon-led eleven-segment meter with the sword motif (`METER_SWORD`), like pages 2 and 5. The `LFO` button walks 1/2 → 2/2 → back where you came from; a knob whose half is not up does nothing. Synced stops 0–3 (bar/half/beat/eighth), free 2–400 Hz above; five shapes. All three destinations run at once, each keeping its own amount: filter, pitch, amp (per voice) |
| **ENV page** (page 4) | `set.page == 4`, `PAGE_NAME[3]` = `"ENV"` | A real amp ADSR: `ATTACK / DECAY / SUSTAIN / RELEASE`, replacing the old hardcoded 2 ms / 250 ms / 0.9 / 28 ms. Drawn as four full-width framed cells with twelve-block meters; the `ENV` button toggles the page on and off |
| **REZO** | `MAC_NAME[0][1]`, `apply_macro` case 1 | Page 1's former SUSTAIN: resonance + env-2 depth, now the sole home (no page-3 sync) |
| **ONE LOUDER modal** | `ui.modal_until`, caption `"ONE LOUDER"`, art `past11.h` | The past-11 stone-collapse overlay |
| **header** | `cv_begin(240, 28, …)` band, y 0–27 | Page name, wave, note, messages, CPU readout |
| **body band** | `cv_begin(240, 212, …)` band, y 28–239 | Four icon-led macro rows, or the settings list, or the sequencer (`riff_screen` on page 7), or the modal — plus the status strip along its foot (R6: the keys band retired, its 60 rows folded in here) |
| **status strip** | one `FONT_XS` row at body-band y 198 | `OCT ±n`, scale (`E4 PENTA`) or `FREE`, `MUTE`, `PINCH`, last MIDI in (`<port> <hex>` — bytes only while the line has room), the volume number (red `11` past ten) |
| **wave** | `set.wave`, `WAVE_NAME[]` = `RIFF, BOTTOM, LEAD` | The three engine faces: RIFF (six-voice poly), BOTTOM (three-voice unison, gliding) and LEAD (one voice, the longest glide) — worn by patches (0/1 are the seeds), switched live by held `FX` + `PRESET` or the WAVE row, cycling |
| **grid / bar** | `riff[RIFF_STEPS]` (64 steps) | The riff sequencer's 64-step pattern |
| **punch in/out** | `rec_in()` / `rec_out()`, `rec_run` | REC arming/disarming the recorder over the rolling grid |
| **scale lock** | `set.locked`, `set.mode`, `set.tonic` | The key/mode no-wrong-note system. SEL toggles the lock (tap, on release), SELECT turns the key, held HOME + SELECT walks the six modes, and the MODE row is the same wheel from the band's page |
| **SMELL THE GLOVE / invert** | `set.glove`, values `NONE MORE BLACK` / `NONE MORE BRIGHT` | The 1-bit screen inversion (a COLOUR row since slice E) |
| **SPONTANEOUS COMBUSTION** | `mutate()`, messages `"COMBUSTION?"` / `"COMBUSTION"` | Held `SEL`: the header asks ~300 ms in, the deed fires ~700 ms in (shake, VOLUME floor 7); the release does not also toggle the lock |

Controls, named as `BTN_NAME` / `ENC_NAME` in `app.c` (order = `plat.h` enums `B_*`, `EN_*`):

- **Buttons (14):** `FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT-, OCT+`
- **Encoders (7):** `SELECT, ALGO, PRESET, K1, K2, K3, K4`
- **Pot:** `MASTER` (`plat_master()` 0–4096, shown on the house 0–11 scale)

All 14 buttons and all 7 encoders are functional — nothing is excluded below. (The `else`
fallbacks `app_say("BUTTON", …)` at `input()` and the encoder-count fallback were unreachable and
were dropped with R6's D3.)

---

## 1. Screen list and user paths

| # | Screen | Canonical state | How you get there | How you leave |
| --- | --- | --- | --- | --- |
| 1 | **Boot splash** ("the stones") | `ui.splash_until`, art `splash.h`, `SPLASH_MS 2000` | Power on (automatic) | Times out after 2 s, or any key/message hands the screen to the UI |
| 2 | **AMP STACK** (page 1, "HOME") | `set.page == 1`, `PAGE_NAME[0]` | Boot default; `HOME`; `EDIT` walk wrapping from page 5 | `EDIT` → page 2 |
| 3 | **OSCILLATORS** (page 2) | `set.page == 2` | `EDIT` from page 1 | `EDIT` → page 3; `HOME` → page 1 |
| 4 | **LFO** (page 3) | `set.page == 3`, `ui.lfo_sub` | `EDIT` ×2 from home; `LFO` button (1/2) | `LFO` again → 2/2, again → back where you entered; `EDIT`/`HOME`/dial |
| 5 | **ENV** (page 4) | `set.page == 4` | `EDIT` ×3 from home; `ENV` button | `ENV` again toggles back; `EDIT`/`HOME`/dial |
| 6 | **RIFF & FX** (page 5) | `set.page == 5` | `EDIT` ×4 from home | `EDIT` wraps to page 1 |
| 7 | **SETTINGS** (the band's page, page 6) | `set.page == NPAGE_SET` | `GLO` (light shows it's open); ALGO dial from page 5 or 7 | `ALGO` clockwise (→ page 1), `ALGO` counter-clockwise (→ page 9); `GLO` again (returns to page 1); `HOME`; `EDIT` (→ page 1) |
| 8 | **THE RIFF** (the sequencer, page 7) | `set.page == NPAGE_RIFF` | `SEQ` from anywhere; ALGO dial's seventh stop | the dial; `EDIT`/`HOME`; `GLO` (→ SETTINGS) |
| 9 | **THE CRATE** (the record player, page 8) | `set.page == NPAGE_CRATE` | ALGO dial's eighth stop | the dial; `EDIT`/`HOME`; `GLO` (→ SETTINGS) |
| 10 | **GRAVEYARD** (page 9) | `set.page == NPAGE_GRAVE` | ALGO dial's ninth stop | the dial; `EDIT`/`HOME`; `GLO` (→ SETTINGS) |
| 11 | **ONE LOUDER modal** | `ui.modal_until` | automatic: `MASTER` crosses 10.0 (once; rearms below 9.5) | ~980 ms animation, then the page it covered returns |

Overlay **states** of the header (not separate screens):

- **Message overlay** — `app_say(a, b)`, shows over the header for 1300 ms (`ui.msg_until`).
- **CPU readout** — hold `EDIT`: header shows `CPU <pct>` (+`X<n>` dropped blocks, +`@<MHz>` clock).
- **Bluetooth scan list** — on the SETTINGS `BLUETOOTH` row: `ui.looking`; the row's value field
  becomes device names (`btdev_found`), header messages `BLE SCANNING` / `DEVICE <name>`.

The **status strip** is drawn along the body band's foot on every screen (except under the modal,
which owns the band; the panel keys stay live). The web emulator (`build/emu/`, R7) renders this
same firmware UI — it is not a separate screen set.

---

## 2. Macro pages 1–5 (AMP STACK · OSCILLATORS · LFO · ENV · RIFF & FX)

Shared layout: header (page name + wave) · body band · bar's foot cursor (16 ticks) when the
sequencer runs · status strip. On **OSCILLATORS (page 2)** and **RIFF & FX (page 5)** each of the
four rows is an **icon-led meter**: a 24 × 24 motif at x 6 (`meters.h`, `METER_BITS`), the macro
label at x 38, **eleven chunky segments** at x 38 (16 px wide, 2 px gaps, 12 px tall at y + 14)
and the value right-aligned at x 234. The icon and all eleven segments turn `red` at value 11; the
empty segments are `dim`, or `C_GRAY` under NONE MORE BRIGHT (a light-grey track so the black fill
stays readable). The LFO DEST and ENV meters use the same inverted empty track. The motifs are:

| Page | Row 1 | Row 2 | Row 3 | Row 4 |
| --- | --- | --- | --- | --- |
| **OSCILLATORS (2)** | `SHAPE` star | `DETUNE` lightning bolt | `XMOD` potion bottle | `BIG BOTTOM` shield |
| **RIFF & FX (5)** | `TEMPO` hourglass | `CHORUS` cherry | `DELAY` gold ring | `REVERB` skull |

The LFO page's **K1 RATE** (1/2) and **K2 AMOUNT** (2/2) use the same icon-led meter with the
**sword** motif (`METER_SWORD`). Next to the `SHAPE K3 <NAME>` text on 1/2 sits the state's own
16 × 16 waveform icon: `lfo_shapes.h`'s `SHAPE_BITS[mp[2][2]]` (12 tiles, indexed by the dial byte),
generated by `art/png2shapes.py` from `art/lfo-shapes.png`. States 0–11 map to shapes through
`lfo_shape_stop()` (0,0 → SINE; 2,3,4 → TRIANGLE; 5,6 → SAW; 7,8,9 → SQUARE; 10,11 → S&H), white ink
for 0–10 and the value-11 `red` for 11 (black ink on the white background under NONE MORE BRIGHT,
red still red). The LFO page splits into halves (1/2: RATE, SHAPE over a 228 px-wide waveform; 2/2:
AMOUNT, and DEST as three framed icon cells, 72 px each with 6 px gaps, with a meter each); the ENV
page draws its four macros as framed cells 111 px wide with a 6 px gap (two columns spanning x 6–233)
and twelve-block meters. The 1/2 waveform preview draws no zero line and no vertical anchor at its
left edge: every column is a solid run from the previous sample, and the first column (`x` 6) starts
at its own sample's value, so TRIANGLE and SAW start at the bottom, SQUARE at the top, S&H at its
first step and SINE at the centre, with no connector back to the middle.

**Page 1 is the exception since 2026-12-22 (face removed and CRUNCH re-cut 2026-12-23):** its body
band is the portrait (`stack.h`, 240 x 196, two cuts of one head on one grid: the skull is the
portrait, the clown K4 reveals), and the four macros act on the picture instead of drawing rows:
`CRUNCH` tears ten-pixel diagonal bands (constant `x + y`) — the odd bands slide ±`c/3` px along
the band's normal (0 px at 0–2, ±1 at 3–5, ±2 at 6–8, ±3 at 9–11 — the K2/K3 scale), so 0–2 is
the clean skull and 3–11 tears it. `REZO` tears ten-column bands vertically, `SHRED` tears ten-row
bands sideways, `VOLUME` reveals the clown from the bottom up (`STACK_H - v·STACK_H/11`: at 0
nothing, at 11 the clown alone). Every one is a hard cut or a shifted band, no dither; the clown's
reveal draws over the skull. The four macro rows retire from this page only; the other macro pages
keep the shared layout (with the bars widened to the full body width since 2026-12-28).

### Encoders — the four macro knobs, `K1..K4`, always mapped by slot to `MAC_NAME[page-1][slot]`

Every macro turns 0–11 (`mp[page][slot]`, `clamp(…, 0, 11)`); at 11 the bar turns **red** and the
screen shakes 160 ms ("ONE LOUDER admits it").

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 AMP STACK | `CRUNCH` | `REZO` | `SHRED` | `VOLUME` |
| 2 OSCILLATORS | `SHAPE` | `DETUNE` | `XMOD` | `BIG BOTTOM` |
| 3 LFO | `RATE` | `AMOUNT` | `SHAPE` | `DEST` |
| 4 ENV | `ATTACK` | `DECAY` | `SUSTAIN` | `RELEASE` |
| 5 RIFF & FX | `TEMPO` | `CHORUS` | `DELAY` | `REVERB` |

Sections/actions per macro (`apply_macro`, page-major slot index):

| Macro | Engine effect | Range/sections worth naming |
| --- | --- | --- |
| `CRUNCH` | `P_CUT` (via `eff_cut`) **and** `P_DRIVE` (`0.08 + 0.82·v`) | **sole home** of cutoff/drive since the redesign — no page-3 sync |
| `REZO` | `P_RES` (0.95·v) + `P_E2` (0.85·v) | **sole home** of resonance/env-2 depth (was SUSTAIN) |
| `SHRED` | `P_DETUNE` + `P_XMOD` (0.6·v); syncs page-2 `DETUNE` | |
| `VOLUME` | render trim in `app_render`: `f = 0.45 + 0.85·p/11`, clamped to 1.0 | **sections: p=0 → 45 % of MASTER … p ≥ 8 → full**; never louder than MASTER |
| `SHAPE` | `P_SHAPE` (osc 1 morph) | linear 0–1 |
| `DETUNE` | `P_DETUNE` | |
| `XMOD` | `P_XMOD` (0.8·v) + `P_SYNC` | **section: p ≥ 9 → sync on**, below → off |
| `BIG BOTTOM` | `P_SUB` (sub mix) | |
| `RATE` | `P_LRATE` | **0–3 synced**: whole bar / half note / beat / eighth (stop 1 = the old `bpm/120` wah sweep); **4–11 free Hz**, exponential 2 → 400 Hz |
| `AMOUNT` | `P_LFAMT` / `P_LPAMT` / `P_LAAMT`, by the selected destination | edits `lfo_amt[lfo_dest]`; all three amounts stay live in the engine (cents for PITCH, cutoff swing for FILTER, per-voice tremolo for AMP) |
| `SHAPE` | `P_LSHAPE`; drawn above the waveform, spoken by name | five stops: SINE, TRIANGLE, SAW, SQUARE, S&H (re-aim at the tempo edge when synced). The K3 dial wraps modulo 12: S&H → SINE clockwise, SINE → S&H counter-clockwise |
| `DEST` | the selector (no engine param); drawn as three icons + labels | three stops: FILTER, PITCH, AMP — it only picks which amount `AMOUNT` edits; all three run at once. AMP is **per voice** now. GROWL/VIBRATO live on as PITCH presets, WAH as a FILTER preset |
| `ATTACK` | `P_ATT` (exponential 1 ms → 1.5 s, linear ramp) | the amp envelope is no longer hardcoded |
| `DECAY` | `P_DEC` (5 ms → 3 s time constant) | exponential to SUSTAIN |
| `SUSTAIN` | `P_SUS` | level, 0–1 |
| `RELEASE` | `P_REL` (5 ms → 600 ms time constant) | under 1/8192 the voice frees |
| `TEMPO` | `tempo_set(80 + 15·p)`, `eng_tempo` | **sections: 0 → 80 bpm … 11 → 245 bpm** (the patch byte mirrors the live bpm's nearest stop) |
| `CHORUS` | `P_CHOR` | |
| `DELAY` | `P_DEL` | |
| `REVERB` | `P_REV` | |

### Other encoders

| Encoder | Action | Sections |
| --- | --- | --- |
| `SELECT` | turns `set.tonic` ±1 mod 12 — the scale's key; header says `KEY <C..B>` | chromatic circle, 12 stops. On page 6 it walks rows (while `ui.looking` on the BLUETOOTH row it picks the Bluetooth device instead, §3 note 4); on page 7 it walks the pattern (§4); on page 8 it browses the crate (`crate_step`) and on page 9 the graveyard (§4b) |
| `ALGO` | **the screen dial** (UI slice A): one detent, one screen — `1 AMP STACK → 2 OSCILLATORS → 3 LFO → 4 ENV → 5 RIFF & FX → 6 SETTINGS → 7 THE RIFF → 8 THE CRATE → 9 GRAVEYARD`, wrapping; says `PAGE <name>`. On SETTINGS it never turns rows: clockwise leaves for AMP STACK (1), counter-clockwise for GRAVEYARD (9) | no exceptions on the dial itself; the Bluetooth device picker is `SELECT` while scanning (§3, note 4) |
| `PRESET` | **the Setlist walk** (UI slice B): `set.patch` ±1 mod 72, wrapping, each stop a full `patch_load` — says `PATCH <name>`; the same number the PATCH row wears | 72 stops: the 64 factory faces then slice B's user bank (`USER 1`…`USER 8`); on THE CRATE it browses the crate instead and on GRAVEYARD it scrolls the tombstones (§4b); the wave toggle this knob held since the template rides held `FX` + this knob now |

### Buttons on macro pages

| Button | Action | Notes / LED |
| --- | --- | --- |
| `OCT-` / `OCT+` | `octave_step(±1)`, clamped **−2 … +2**; kills held notes first; header/strip show `OCT ±n` | |
| `FX` | **tap (on release):** toggle palm mute (`set.mute`), re-applies `eff_cut`; **held + PRESET:** cycle the wave | lit while on; strip shows `MUTE` |
| `ARP` | toggle pinch harmonic (`set.pinch`) — arms the squeal for the next strike | lit while on; strip shows `PINCH` |
| `SEL` | **tap (on release):** toggle scale lock (`set.locked`); **held:** SPONTANEOUS COMBUSTION (see the combo table) | lit while locked |
| `ENV` | **toggle → page 4 (ENV)** — acts on press: in from anywhere, and out again to the page you came from | |
| `SEQ` | **tap (on release): jump → page 7 (THE RIFF)**; **held + SELECT:** walk the filter `LADDER → BAND → HIGH` (`P_FMODE = fmode/2`, wrapping), says `FILTER <name>` — the live override of what patches wear | UI slice B |
| `EDIT` | walk page `1→2→3→4→5→1` (never into 6 or 7 — the dial and the buttons own those); **while held**, the header's wave line is replaced by the CPU readout (`CPU <pct>`, `+X<n>` dropped blocks, `@<MHz>`), redrawn every 250 ms | |
| `HOME` | **tap (on release): jump → page 1**; **held + SELECT:** walk the scale mode, six stops wrapping, says `MODE <name>` | UI slice B |
| `GLO` | open SETTINGS (page 6), reset `ui.set_row = 0`; again (or `HOME`, or `EDIT`) leaves it | lit while the page is up |
| `LFO` | **walks page 3 (LFO):** 1/2 (`RATE/SHAPE`) → 2/2 (`AMOUNT/DEST`) → back where you entered; leaving by any other route resets it to 1/2. Its old job, **SPONTANEOUS COMBUSTION** (`mutate()`: all 20 macros to random 0–11, `VOLUME` floored at 7, apply every page, shake 250 ms, say `COMBUSTION`), waits in held `SEL` — off a bare thumb-hit | |
| `PLAY` | start/stop the grid (`seq_toggle`): `SEQ STOP` / `SEQ <pattern name>` | |
| `REC` | tap (acts on release): punch in (`REC IN`, starts the clock if stopped) / punch out (`REC OUT`); hold ≥1000 ms: `rec_clear()` — `REC CLEARED`. On THE CRATE (a record worn) a hold ≥1000 ms buries it (`BURY? <name>` at 300 ms, `BURIED <name>` at 1 s); on GRAVEYARD (with tombstones) a hold clears them (`CLEAR GRAVEYARD?` → `GRAVEYARD CLEARED`) — once prompted, the release swallows its tap (§4b) | lit while armed (`rec_run`); dirty bit set by recording |
| `SAVE` | copy live `riff[]`/`seq_pat`/`seq_kit_sel` into `set`, write `OBJ_SETTINGS`; `SAVED` / `SAVE FAILED`. **On the SAVE TO row** the button writes the worn face into the chosen user slot instead (`OBJ_PATCH`, `SAVED USER n`), a patch save rather than a settings save. **While a crate record is worn** it rewrites that record's `.spn` fixed part from live state and then the settings record (`SAVED <name>`) | lit while `set_dirty` |
| `MASTER` (pot) | volume; drives `VOL` (`plat_master·100/4096`, or `11` in red past ten); crossing 3724/4096 (10.0) fires the ONE LOUDER modal once | rearm below 3538 (9.5) |

### Held-button combos (UI slice B) — the grammar: a held button + turned knob is a live effect

The four buttons with a hold job (`SEL, HOME, FX, SEQ`) act on **release**, REC's rule
generalized: a hold that did something (combustion fired, a combo turned a knob — `ui.hold_acted`)
**swallows the tap** it displaced. One modifier at a time: while two are held, the encoder branches
answer in the order HOME, SEQ, FX. The other buttons still act on press (`LFO, ENV, GLO, EDIT,
SAVE, PLAY, ARP, OCT±`); REC keeps its own press-time bookkeeping.

| Hold | Knob | Effect | Says |
| --- | --- | --- | --- |
| `SEL` (dwell, no knob) | — | at `COMBUST_ASK_MS 300` the header asks; at `COMBUST_MS 700` `mutate()` fires mid-hold (the dwell length is the plan's open taste-call, for the hand) | `COMBUSTION?` → `COMBUSTION` |
| `HOME` | `SELECT` | scale mode ±1 mod 6, wrapping (`set.mode`) | `MODE <name>` |
| `SEQ` | `SELECT` | filter mode ±1 mod 3, wrapping (`fmode` → `P_FMODE`; RAM's live override — the record keeps no filter) | `FILTER <name>` |
| `FX` | `PRESET` | wave **cycling**: RIFF → BOTTOM → LEAD, either direction (the face byte wraps); `patch_face()` pushes the face, the macros and the patch number stay the band's | `WAVE <name>` |

Slice C gave the mode/filter/wave combos their **second home** on the SETTINGS page (`MODE`,
`FILTER`, `WAVE` rows, §3) — the grammar's rule that every displaced switch gets a live combo and
a row. `SEL` alone keeps one gesture (its dwell is the confirm); combustion has no row by design —
a destructive act does not get a bare-turn shortcut.

### MIDI maps (R6 slice C, `docs/plan-drafts/R6-C-MIDI.md`)

- **CC in**: the twenty macros are CC 20..39, page-major (page 1's four are 20..23, page 5's
  36..39). A value 0..127 is scaled to 0..11 (`(v·11+63)/127`) and lands through `apply_macro` —
  exactly the knob's door, including ENV's live refresh. Any channel turns a macro **except
  channel 10**, which stays percussion and nothing else. The TEMPO macro rides the knob's own
  `80 + 15p` line.
- **CC out** (channel 1, `TO_USB | TO_BLE`): a macro-knob detent sends its own CC at once; a patch
  load (PATCH row, PRESET, SAVE TO's reload) or SPONTANEOUS COMBUSTION sweeps all twenty through a
  24-word ring drained **two a frame** in the UI context, so the 8-slot out queue never overflows.
- **The kit out**: every lane `seq_kit` strikes also sends `0x99 | GM note | velocity` on channel
  10 (`eng_drum_note`, the inverse of the input map); no note-offs ("drums fall on their own").
- **Declined for R6, with reasons**: Program Change (72 ≠ GM's 128; the bank file is the patch
  protocol), MIDI clock, MIDI learn, TRS out (the hardware has none).

---

## 3. SETTINGS — the band's page (page 6, opened by `GLO`)

Layout: header as usual · body band = **thirteen rows** (`SET_NAME`, 24 px pitch) in an
**eight-row window**: `top = clamp(row-3, 0, NSET-8)` centres the cursor and clamps at both ends,
and a tick column down x 236 (one per row, the visible span lit in `hi`) says where the window
sits · one cursor tick (`ui.set_row`), value column right · the 16-tick bar foot at the bottom
while the sequencer runs · status strip along the foot.

Row list with exact value strings (`settings_value`):

| Row (`SET_NAME`) | Value shown | Turned by | What a turn does (`settings_turn`) |
| --- | --- | --- | --- |
| `COLOUR` | `NONE MORE BLACK` / `NONE MORE BRIGHT` | any turn knob | flips `set.glove`; full `lcd_fill` invert lands whole |
| `BLUETOOTH` | `ON` / `OFF` (or the scan list, below) | knob → `ble_toggle()`; **tap `REC` → device list** | `plat_ble_enable(!set.ble_off)`; held REC does nothing on this row |
| `TEMPO` | bpm number | ±1 detent | `tempo_set`: clamps **40 … 245**, `eng_tempo`, and the patch's TEMPO byte mirrors the nearest knob stop (80 + 15p); the record (SPN7) keeps the exact number |
| `KIT` | `ANALOG / PUNK / BLAST / DISCO / 666.8 / 666.9 / 666.6 / 666.7` (`KIT_NAME`) | ±1 detent | cycles `seq_kit_sel`, `eng_kit(i)`, marks dirty (no drum audition since 2026-12-29) |
| `DRUMS` | `NONE / PUNK / GALLOP / D-BEAT / BOOM / HALF` (`DRUMS_NAME`) | ±1 detent | cycles `seq_pat`, marks dirty |
| `PATCH` | `patch_name(set.patch)` — one of 72: the 64 factory names (`THE RIFF`, `BIG BOTTOM`, …, `ENCORE`) then `USER 1`…`USER 8` (a filled slot shows its saved name) | ±1 detent, wraps | `patch_load(i)`: seeds all twenty macros, wears the patch's `wave`, `fmode`, `kit`, `pat`; marks dirty. Rows stay live overrides (see slice A below). A user slot with no valid CRC loads the RIFF seed face and keeps its number worn |
| `SAVE TO` | `USER 1` … `USER 8` | ±1 detent, wraps | slice B: picks the target only; **`SAVE` pressed here** writes the worn face (name included) into that bank slot with its CRC-32, reloads it (`SAVED USER n`) and marks dirty. The bank is the `patches` companion file too |
| `WAVE` | `RIFF` / `BOTTOM` / `LEAD` (`WAVE_NAME`) | ±1 detent, wraps | the row-home of the held-`FX`+`PRESET` combo. Cycles the three faces; on change `patch_face()` (the face, macros untouched), marks dirty |
| `MODE` | one of six (`MODE_NAME`) | ±1 detent, wraps | slice C: the row-home of held-`HOME`+`SELECT`. Walks `set.mode`, marks dirty |
| `FILTER` | `LADDER / BAND / HIGH` (`FMODE_NAME`) | ±1 detent, wraps | slice C: the row-home of held-`SEQ`+`SELECT`. `eng_param(P_FMODE)`. `fmode` rides no settings record → **no dirty**; while a crate record is worn (it carries `fmode`) it marks dirty (R8 slice 2) |
| `SWING` | 0 … 11 (`seq_swung`) | ±1 detent, clamps | slice C (D2 landed): walks the live `seq_swung`, marks dirty — the SPN4 `set.swing` byte, carried by `SAVE`/`settings_apply` |
| `GATE` | 1 … 11 (`seq_gated`) | ±1 detent, clamps | slice C (D2 landed): the live `seq_gated`, floor of 1, marks dirty — the `set.gate` byte |
| `CLEAR RIFF` | `HOLD REC` (constant) | — | **row turns nothing** by design; a turn just re-says `CLEAR RIFF / HOLD REC`. The deed is the held `REC` (`rec_clear()`) |

Encoders on this page (priority order in `input()`):

| Encoder | Action here |
| --- | --- |
| `SELECT` | walks the cursor `ui.set_row` ±1 mod `NSET` (13), the window following; says `ROW VALUE`. While `ui.looking` on the BLUETOOTH row it picks the Bluetooth device instead (§3, note 4) |
| `ALGO` | leaves SETTINGS: clockwise → AMP STACK (page 1), counter-clockwise → GRAVEYARD (page 9); says `PAGE <name>` and marks dirty |
| `K1..K4` | `settings_turn(detent)` — turns the row under the cursor. The per-page macro identities of K1–K4 are **inactive** on this screen |
| `PRESET` | the Setlist walk here too (slice B): every detent loads the next patch — the same state the PATCH row reads and writes |

PATCH (row 5) is R6 slice A's, grown by slice B: `settings_value` answers `patch_name(set.patch)`
(a `const patch_t SETLIST[NPATCH]` table of 39-byte rows — name, twenty macros, wave, fmode, kit,
pattern, three LFO amounts — then the eight writeable bank slots); a turn runs `patch_load(i)` —
wraps 0..71, seeds every macro, wears the patch's kit and pattern, `set_dirty` (the number rides
the record, SPN7, 156 bytes since R8 slice 2; SPN6 was 152) — and says `PATCH <name>`. A crate record
worn (R8 slice 2) shows its name on this row and detaches when the row turns. Patches 0/1 are exactly
the two faces the instrument came with, so slice B's PRESET walk passes through them in order,
knob and row and record agreeing on the number. **Slice B's user bank** (`patch_bank_t` at
`OBJ_PATCH`): eight `patch_t` slots each with a CRC-32, magic `PBAN`; a slot whose CRC fails is
`USER n` on the screen and loads nothing (the RIFF seed face), never a brick. The bank is also the
`patches` companion file (kind bank, read/write/delete), names included, since the panel has no
keys; `app_file_changed(OBJ_PATCH)` reloads it and follows the worn slot. **No patch in the
Setlist is silent**: 29 faces (the leads, most pads, three basses) came born `DRUMS_NONE` and
dropped the groove out under the walk — the hand's complaint 2026-12-16 — so every row now wears
PUNK/GALLOP/D-BEAT (sparse D-BEAT for the slow pads, driving for the riffs); `DRUMS_NONE` remains
the DRUMS row's and the clock's to give, never a patch's. `patchbad` (`patch_violations`) counts
that as a violation now, so the suite proves it. `oldrec` (host script) forges the old SPN6
record (old magic) so the magic gate's refusal is tested, not asserted.

Buttons: `GLO` closes the page. `REC` tap = device-list action **only on the `BLUETOOTH` row**,
otherwise the normal recorder. `PLAY` is the needle on every row (the TEMPO row's tap tempo was
removed 2026-12-20: the row's knob is the clock's editor). `SEQ` still jumps to the sequencer from
here, and `ALGO` leaves the page: clockwise for AMP STACK (page 1), counter-clockwise for
GRAVEYARD (page 9). All other buttons keep their global actions.

Bluetooth device sub-mode (`ui.looking`, `FM1B_BLE_CENTRAL` in `fm1.toml` = true):

1. `REC` tap on the row → `BLE SCANNING`, `ui.looking = 1`.
2. `SELECT` → `btdev_choose(pick ± detent)` — walks the found-device names in the row's value
   field. The picker lives **on this row only** (slice C): `ui.looking` cannot survive leaving the
   row or the page, so the screen dial is never held hostage by a scan. (Previously `ALGO` picked;
   ALGO now always leaves SETTINGS.)
3. `REC` again → connect (`DEV …` / `btdev_word`); `REC` once more → let it go.
4. **Code fact (D1 fixed, slice C, 2026-12-16):** `input()` ends the look every frame it finds the
   cursor off the BLUETOOTH row or the page off SETTINGS — leaving the page (`GLO`/`HOME`/`EDIT`/
   `SEQ`/`ALGO`) stops the scan; returning to the row starts clean (no zombie list). A device
   already connecting or connected rides on: the link is `btdev`'s own, and `btdev_page(0)` only
   stops the scanning. `app_host_reboot` still forgets `ui.looking` with the rest of RAM. (Until
   this slice the leak — looking surviving every exit and hijacking ALGO on every screen — was the
   audit's §8 finding; PLAN.md's slice-E note had claimed otherwise and was corrected 2026-12-14.
   Both debts are closed now.)

---

## 4. THE RIFF page (grid's own screen, page 7, drawn by `riff_screen`)

The sequencer's picture as a real page now (UI slice A: what slice F shipped as ALGO's lens
`ui.riff_view`, retired). `SEQ` jumps here from any screen; the ALGO dial's seventh stop lands
here; `set.page == NPAGE_RIFF` is the truth, so the record carries it (the page bound widened 6→7
under SPN4, and 7→9 in R8 slice 2 — an old unit resets once on such a record, the same paid family)
and it returns at power if it was saved. Leaving: the dial, `EDIT` (→ page 1), `HOME`, or `GLO` (→ SETTINGS).

Layout (body band): one 1-bit portrait fills the band (240 × 196, `band.h`): the three figures
from the band reference, each third of the width its own region, on a clean black field (the
reference's dot-gradient paper is dropped: components under 3 px are JPEG dots, not strokes).
**K1–K3 turn their figure face → skull as a meter**: the skull fills from the top down to a
hard line, face below it, and **K4 hangs a field of twinkling sparkles** over the band: 47 fixed spots on
the portrait's clean background, each a four-point star on its own twinkle phase, the count and
arm length from the reverb macro; the page repaints about eleven times a second only while
K4 > 0. The step grid, its cursor, the kit art and the info column are gone (2026-12-21). The
header carries the transport at its far right: a play triangle when stopped, two pause bars
while `seq_run`.

The wipe: each third's level is `mix * (BAND_H + 1) / 255` rows, and a pixel at row `y` is the
skull bitmap while `y < level`, the face bitmap below it (a hard edge, no dither). `mix` is the
knob's 0..11 scaled to 0..255: K1 from the bpm, clean at the knob's bottom (80) and full skull at
245; K2/K3 from the chorus/delay detents. Every pixel is `fg`, so the glove inverts the whole
picture.

Controls on this page:

| Control | Action |
| --- | --- |
| `ALGO` (turn) | the screen dial — from SETTINGS clockwise leaves for AMP STACK (page 1) and counter-clockwise for GRAVEYARD (page 9); elsewhere one stop either way, wrapping |
| `K1..K4` | wear **page 5's four** — `TEMPO, CHORUS, DELAY, REVERB`, the same `mp[4][0..3]` slots, so THE RIFF and RIFF & FX always agree (a detent here moves the clock under the grid) |
| `SELECT` | walks the drum pattern ±1 mod `DRUMS_N` (`NONE / PUNK / GALLOP / D-BEAT / BOOM / HALF`), says `DRUMS <name>` — the live name: it answers by ear whatever the kit face is (D7's silence). The kit stays on its SETTINGS row |
| `PRESET` | the Setlist walk (slice B) — as everywhere; held-`FX` still borrows it for the wave |
| `EDIT` / `HOME` | to page 1 (`EDIT` never walks through 6/7 from the macro pages; from here it means home) |
| `GLO` | to SETTINGS (page 6) |
| `PLAY`, `REC`, `SAVE`, `FX`, `ARP`, `SEL`, `ENV`, `LFO`, `OCT±` | unchanged globals |

Note: the screen is **read-only for the grid** — no knob edits steps here; writing the bar is the
recorder's (`REC`) or the computer's (`riff` script word / settings file).

---

## 4b. THE CRATE (page 8) and GRAVEYARD (page 9) — R8 slice 2

Spec: `docs/RECORDS.md`; working paper: `docs/plan-drafts/R8-2-CRATE.md`. Both pages are on the ALGO
dial (nine stops) and both keep the blackout (pages 1, 7, 8, 9: `draw()`'s glove-invert condition), like
the other halftone screens.

**THE CRATE (page 8, `crate_screen`)** — the record player:
- body: the 240 × 140 **sleeve window** at y 0..139 (the `.spn` cover drawn 1:1, MSB-first bit-packed
  `bit = y*w + x`; a smaller cover like 96×96 is centred, a taller one up to 240×240 is centred and
  clipped at 140 rows), then `name` (`FONT_B`, y 142), `n/N` right-aligned (y 144), `tagline`
  (`FONT_XS`, y 160), envelope `4 KB FILLER` / `8 KB SLEEVE` (y 176) and `SLOT n` or `EDITED` on the
  right (y 176), the 16-tick bar cursor at y 190 while `seq_run`; the status strip at y 198 as always.
- empty crate: `CRATE EMPTY` (FONT_B) and `NO RECORDS` or `<n> BURIED` (FONT_XS).
- header: the transport icon (triangle / pause bars) like THE RIFF.
- **entering the page with no record worn** (the ALGO edge) wears the first live record silently; a record
  that is already worn stays as it is. Browsing (`SELECT`/`PRESET`, either direction, wrapping) stops the
  clock, wears the record whole (`crate_wear`) and says `RECORD <name>`; an empty crate says `CRATE EMPTY`.
- `K1`–`K4`: page 5's four (`TEMPO / CHORUS / DELAY / REVERB`), as on THE RIFF. Every edit while a
  record is worn (macros on pages 1–5, `fmode`, wave, kit, pattern, lock, key, mode, octave, LFO,
  tempo, recorder) sets the SAVE lamp.
- `PLAY`: the needle (`seq_toggle`); `SAVE`: `crate_save` (§3's SAVE row); `REC` tap: the recorder.

**GRAVEYARD (page 9, `grave_screen`)**:
- one tombstone per buried slot in slot order, windowed like SETTINGS (8 rows at 22 px, cursor tick,
  `SLOT n` right-aligned, tick column at x 236, `HOLD REC TO CLEAR` at y 182); `ui.grave_row` is the
  cursor, `SELECT`/`PRESET` scroll it and say `BURIED <name>`.
- no buried records: a 2× tombstone icon and `GRAVEYARD EMPTY`.

**Burying (held REC)**:
- on THE CRATE with a record worn: 300 ms asks `BURY? <name>`, 1000 ms clears the slot's live state bit
  in place (the payload stays, so the tombstone keeps its name), rescans, wears the next live record if
  any and says `BURIED <name>`;
- on GRAVEYARD with tombstones: 300 ms asks `CLEAR GRAVEYARD?`, 1000 ms erases every buried slot's two
  sectors and says `GRAVEYARD CLEARED` (`CLEAR FAILED` on an erase error);
- from the 300 ms prompt on, the release swallows the tap (`ui.rec_asked`); a short REC press is the
  recorder's as everywhere.

**What a worn record drives (and what SAVE writes back)** — the exact mapping is in
`docs/RECORDS.md` §"On the FM-1" and `crate.h`: `mp[5][4]`, wave, fmode, kit, pattern, locked, tonic,
mode, octave, bpm, swing, gate, bars, `lfo_amt[3]`, `lfo_sel`, and the 64 steps. SAVE rebuilds the
224-byte fixed part from live state, copies name/tagline/cover byte for byte, recomputes the CRC-32,
rewrites the slot, and writes the SPN7 settings record. A Setlist patch load (`patch_load`, from
PRESET off the crate page, the PATCH row or SAVE TO) detaches the record (`crate_cur = -1`).

**The settings record is SPN7** (156 bytes, `sizeof(settings_t)`: the two new bytes `bars` and `crate`
plus alignment): one knowingly-paid reset on first boot; the const Setlist and the crate survive.
`SEQ`/`HOME`/`EDIT`/`GLO`/`ENV`/`LFO` from pages 8–9 behave as on page 7.

---

## 5. ONE LOUDER modal (past-11, `ui.modal_until`)

- Trigger: `plat_master() > 3723` (10.0 on the house scale) and not yet `modal_hot`.
- Content: full-width body-band cover (centred in the 212 rows at y 30), four poses from `past11.h`, dwell `PAST_MS` =
  300/170/90/420 ms (980 total), header caption `ONE LOUDER`. Strict black-and-white — the only
  red lives in the meter, the `11` and `VOL`.
- Behavior: fires once; rearms only when the pot drops below 3538 (9.5). The panel stays live,
  audio never stops. All buttons/encoders act normally underneath (the modal just replaces the
  body-band paint while it runs, and the strip goes with it — it returns when the stones settle).

---

## 6. Boot splash

- `app_ui_init()` → `splash_show()` (full 240×240, `splash.h`, white runs, `SPLASH_MS 2000`),
  black field. No controls of its own; the first key/message ends it early by handing the screen
  to the regular UI. Not reachable later.

---

## 7. Persistent zones (drawn under every body-band screen)

**Header (y 0–27):** left = page name (`PAGE_NAME[set.page-1]`; page 7's name is `THE RIFF`) with
`WAVE_NAME` under it; right = held note (`note_name`); red `11` past ten; message overlay
(`app_say`) replaces it for 1300 ms; `CPU …` replaces the wave line while `EDIT` is held.

**Status strip (body band y 198, since the keys band retired — R6):** measured widths, left→right:
`OCT ±n` · locked: `<tonic> <mode>` (e.g. `E4 PENTA`) else `FREE` · `MUTE` (when on) ·
`PINCH` (when on) · last MIDI in: `<port>` + `<hex6>` when the line has room (`903C64`) ·
right-pinned `<pct>%` (or red `11` past ten). The 27 keys are no longer mirrored: `key_cell` and the
`PLAT_WHITE_KEYS`/`PLAT_BLACK_KEYS` drawing retired; the held note still names itself in the header.
A strike plays at one level (`STRIKE_LVL` in `dsp/engine.c`), however hard it landed. Velocity still
rides MIDI out, the grid's `>` accent, the noise burst and the pinch — not the note. The top seven
send velocity 100; their probe is still rising when the press is first seen.

---

## 8. Functional audit (what this inventory deliberately does *not* list)

| Item | Status |
| --- | --- |
| Buttons with no action | **none** — all 14 `B_*` have explicit branches in `input()`. The unreachable `app_say("BUTTON", …)` fallback was dropped with D3 (2026-12-20). |
| Encoders with no action | **none** — all 7 `EN_*` handled in every screen state. The unreachable encoder fallback (`app_say(ENC_NAME, turns)`) was dropped with D3 too. |
| Non-functional macros under SETTINGS | K1–K4 lose their per-page macro identities there (they become row-turners) — listed, not omitted, because that mapping *is* their function on that screen. |
| `CLEAR RIFF` row | intentional inert row ("turns nothing; it says HOLD REC") — kept in §3 with its flag. |
| Swing / gate | **D2 landed with UI slice C (2026-12-16)**: `SWING` / `GATE` rows (§3) drive the live `seq_swung` / `seq_gated`, `SAVE` copies them into the SPN4 bytes they've always had, `settings_apply` loads them back — proven through a `reboot` in `basic.txt` (and the host `swing N` / `gate N` words now dirty the record like `kit`/`drums` do). |
| BT scan leak (§3 item 4) | **D1 landed with UI slice C**: `input()` ends `ui.looking` the frame the cursor leaves the BLUETOOTH row or the page leaves SETTINGS; the SELECT picker branch is scoped to that row too. A connect in flight rides on (`btdev` owns the link); the dial is never hijacked off the row. Tested by `expect look` in the band-page section. |
| MIDI-learn, patch store ("The Setlist") | The **factory** half built with R6 slice A (2026-12-14): 64 `const` rows, the PATCH row, the record (SPN7 since R8 slice 2, 2026-12-27; SPN6 before). The **user** bank (OBJ_PATCH, CRC32, SAVE TO, the `patches` file) landed with R6 slice B. MIDI learn stays **declined for R6** by `docs/plan-drafts/R6-C-MIDI.md` (fixed CC 20..39 map ships; learn is R7's to want). |
| Web emulator page (R7) | hosts this same firmware UI; its chrome (font, red-glow frame, keyboard hints) is fork-local page styling, not a firmware screen. |

## 9. Maintenance anchors

When changing the UI, update this file at the named anchor:

- Screen set / page names → `PAGE_NAME`, `NPAGES`, `NPAGE_SET`, `NPAGE_RIFF`, `NPAGE_CRATE`, `NPAGE_GRAVE`, `NPAGE_LAST` (app.c)
- User-facing prose → `docs/MANUAL.md` (rewritten whole against this file after UI slice C, 2026-12-16; keep the control tables here as the source it checks against)
- Screen dial (ALGO) / row-turn / picker → the `input()` encoder loop (`EN_ALGO`, `EN_SELECT`, `EN_PRESET`)
- THE RIFF page drawing → `riff_screen` (page 7, reached by `set.page == NPAGE_RIFF`)
- Macro names and mappings → `MAC_NAME`, `apply_macro`
- Macro meter motifs → `meters.h` (`METER_BITS`, generated by `art/png2meters.py` from `art/meters.png`; the reference art is `docs/img/references/spinal-meter.jpeg`)
- LFO SHAPE waveform icons → `lfo_shapes.h` (`SHAPE_BITS`, 12 tiles of 16 × 16 indexed by `mp[2][2]`, generated by `art/png2shapes.py` from `art/lfo-shapes.png`; drawn by `shape_icon()` in `lfo_screen()`)
- Setting rows → `SET_NAME`, `NSET`, `settings_value`, `settings_turn`
- Button behavior → `input()` button loop (`B_*`) · encoder behavior → `input()` encoder loop (`EN_*`)
- Modal → `app_frame` past-11 block, `past11.h`
- Header/status-strip texts → `draw()`
- Screenshots → `tests/screens.txt` emits 15: `screen-ready/playing/settings/rec/page6/patch/riff/riff-run.png`, the redesign's `screen-lfo/lfo2/env.png`, the icon-led macro meters `screen-osc/riff-fx.png`, and R8 slice 2's `screen-crate/graveyard.png`. `docs/img/` holds them all. `screen-osc`/`screen-riff-fx` are pages 2 and 5; `screen-riff`/`screen-riff-run` are page 7; `screen-lfo`/`lfo2` are the LFO's two halves; `screen-crate`/`screen-graveyard` are pages 8 and 9 (the latter needs `build/records/01-the-riff-96.spn`). Re-shoot with `spinal-synth_host tests/screens.txt`, then copy the manual's set to `docs/img/`
- Spoken forms → `words.tsv`: the redesign added `PAGE LFO`, `PAGE ENV`, `REZO`, `RATE`, `AMOUNT`, `K1`–`K4`, the five `SHAPE <name>` and three `DEST <name>` forms, the ADSR macro names, and the LFO's `1/2` / `2/2` page cue
