# Spinal Synth — UI inventory (screen by screen)

Purpose: the canonical vocabulary for assessing and updating the UI. Every name here is the
**string the code itself uses** (`spinal-synth/app.c`), quoted with its source anchor, so sections
can be referenced and changed without guessing terminology.

Verified against: `app.c` (UI section from `/* ----- UI ----- */`), `app.h`,
`fm1-base/include/plat.h` (control enums), `docs/MANUAL.md`, `tests/screens.txt`, `fm1.toml`.
Date: 2026-12-13; docs sync 2026-12-14 (host suite re-run green: 312 assertions, exit clean —
slice A's Setlist, D5's lens ink, and the keys band's retirement all folded in below).

> **Resolved 2026-12-14:** `PLAN.md`'s "Encoder map (5 pages)" table has been corrected to match
> `MAC_NAME` in `app.c` (pages 4 and 5 were stale). `MAC_NAME` remains the source of truth; the two
> documents now agree.

---

## 0. Canonical names (glossary)

| Term (use this) | Code identifier | Meaning |
| --- | --- | --- |
| **macro page** | `set.page` (1–5) | One of the five screens of four macro bars |
| **the band's page** / **SETTINGS** | `set.page == NPAGE_SET` (6), `PAGE_NAME[5]` = `"SETTINGS"` | The sixth screen: seven setting rows at a 24 px pitch (PATCH arrived with R6 slice A; the band grew with the keys retirement) |
| **setting row** | `ui.set_row`, `SET_NAME[]` = `COLOUR, BLUETOOTH, TEMPO, KIT, DRUMS, PATCH, CLEAR RIFF` | A line on the band's page |
| **THE RIFF lens** | `ui.riff_view` | The grid's own screen, opened by ALGO over any macro page; a lens, not a page (`set.page` never moves) |
| **ONE LOUDER modal** | `ui.modal_until`, caption `"ONE LOUDER"`, art `past11.h` | The past-11 stone-collapse overlay |
| **header** | `cv_begin(240, 28, …)` band, y 0–27 | Page name, wave, note, messages, CPU readout |
| **body band** | `cv_begin(240, 212, …)` band, y 28–239 | Four macro bars + candle, or the settings list, or the lens, or the modal — plus the status strip along its foot (R6: the keys band retired, its 60 rows folded in here) |
| **status strip** | one `FONT_XS` row at body-band y 198 | `OCT ±n`, scale (`E4 PENTA`) or `FREE`, `MUTE`, `PINCH`, last MIDI in (`<port> <hex>` — bytes only while the line has room), the volume number (red `11` past ten) |
| **wave** | `set.wave`, `WAVE_NAME[]` = `RIFF, BOTTOM` | The two engine presets PRESET switches between |
| **candle** | `candle.h` (`WAX_BITS`, `FLAME_BITS`) | The house volume meter, right side of the body band |
| **grid / bar** | `riff[RIFF_STEPS]` (64 steps) | The riff sequencer's 64-step pattern |
| **punch in/out** | `rec_in()` / `rec_out()`, `rec_run` | REC arming/disarming the recorder over the rolling grid |
| **scale lock** | `set.locked`, `set.mode`, `set.tonic` | The key/mode no-wrong-note system (SEL / ENV / SELECT) |
| **SMELL THE GLOVE / invert** | `set.glove`, values `NONE MORE BLACK` / `NONE MORE BRIGHT` | The 1-bit screen inversion (a COLOUR row since slice E) |
| **SPONTANEOUS COMBUSTION** | `mutate()`, message `"COMBUSTION"` | LFO button: randomize all 20 macros |

Controls, named as `BTN_NAME` / `ENC_NAME` in `app.c` (order = `plat.h` enums `B_*`, `EN_*`):

- **Buttons (14):** `FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT-, OCT+`
- **Encoders (7):** `SELECT, ALGO, PRESET, K1, K2, K3, K4`
- **Pot:** `MASTER` (`plat_master()` 0–4096, shown on the house 0–11 scale)

All 14 buttons and all 7 encoders are functional — nothing is excluded below. (The `else`
fallbacks `app_say("BUTTON", …)` at `input()` and the encoder-count fallback are unreachable:
every `B_*` and `EN_*` index has an explicit branch. Flagged in §8.)

---

## 1. Screen list and user paths

| # | Screen | Canonical state | How you get there | How you leave |
| --- | --- | --- | --- | --- |
| 1 | **Boot splash** ("the stones") | `ui.splash_until`, art `splash.h`, `SPLASH_MS 2000` | Power on (automatic) | Times out after 2 s, or any key/message hands the screen to the UI |
| 2 | **AMP STACK** (page 1, "HOME") | `set.page == 1`, `PAGE_NAME[0]` | Boot default; `HOME`; `EDIT` walk wrapping from page 5 | `EDIT` → page 2 |
| 3 | **OSCILLATORS** (page 2) | `set.page == 2` | `EDIT` from page 1 | `EDIT` → page 3; `HOME` → page 1 |
| 4 | **FILTER & DRIVE** (page 3) | `set.page == 3` | `EDIT` ×2 from home | same walk |
| 5 | **ENV & LFO** (page 4) | `set.page == 4` | `EDIT` ×3 from home | same walk |
| 6 | **RIFF & FX** (page 5) | `set.page == 5` | `EDIT` ×4 from home | `EDIT` wraps to page 1 |
| 7 | **SETTINGS** (the band's page, page 6) | `set.page == NPAGE_SET` | `GLO` (light shows it's open) | `GLO` again (returns to page 1) |
| 8 | **THE RIFF lens** | `ui.riff_view` | turn `ALGO` on any macro page | turn `ALGO` again; or `EDIT` / `HOME` / `GLO` (they close it rather than lie about the page under) |
| 9 | **ONE LOUDER modal** | `ui.modal_until` | automatic: `MASTER` crosses 10.0 (once; rearms below 9.5) | ~980 ms animation, then the page it covered returns |

Overlay **states** of the header (not separate screens):

- **Message overlay** — `app_say(a, b)`, shows over the header for 1300 ms (`ui.msg_until`).
- **CPU readout** — hold `EDIT`: header shows `CPU <pct>` (+`X<n>` dropped blocks, +`@<MHz>` clock).
- **Bluetooth scan list** — on the SETTINGS `BLUETOOTH` row: `ui.looking`; the row's value field
  becomes device names (`btdev_found`), header messages `BLE SCANNING` / `DEVICE <name>`.

The **status strip** is drawn along the body band's foot on every screen (except under the modal,
which owns the band; the panel keys stay live). The web emulator (`build/emu/`, R7) renders this
same firmware UI — it is not a separate screen set.

---

## 2. Macro pages 1–5 (AMP STACK · OSCILLATORS · FILTER & DRIVE · ENV & LFO · RIFF & FX)

Shared layout: header (page name + wave) · body band with **four macro rows** (label, 0–11 bar,
number) left and the **candle** right · bar's foot cursor (16 ticks) when the sequencer runs · status strip.

### Encoders — the four macro knobs, `K1..K4`, always mapped by slot to `MAC_NAME[page-1][slot]`

Every macro turns 0–11 (`mp[page][slot]`, `clamp(…, 0, 11)`); at 11 the bar turns **red** and the
screen shakes 160 ms ("ONE LOUDER admits it").

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 AMP STACK | `CRUNCH` | `SUSTAIN` | `SHRED` | `VOLUME` |
| 2 OSCILLATORS | `SHAPE` | `DETUNE` | `XMOD` | `BIG BOTTOM` |
| 3 FILTER & DRIVE | `CUTOFF` | `RESONANCE` | `ENV 2` | `DRIVE` |
| 4 ENV & LFO | `DRUM` | `WAH` | `GROWL` | `VIBRATO` |
| 5 RIFF & FX | `TEMPO` | `CHORUS` | `DELAY` | `REVERB` |

Sections/actions per macro (`apply_macro`, page-major slot index):

| Macro | Engine effect | Range/sections worth naming |
| --- | --- | --- |
| `CRUNCH` | `P_CUT` (via `eff_cut`) **and** `P_DRIVE` (`0.08 + 0.82·v`); keeps page-3 `CUTOFF`/`DRIVE` in step | shared-position sync with page 3 |
| `SUSTAIN` | `P_RES` (0.95·v) + `P_E2` (0.85·v); syncs page-3 `RESONANCE` | |
| `SHRED` | `P_DETUNE` + `P_XMOD` (0.6·v); syncs page-2 `DETUNE` | |
| `VOLUME` | render trim in `app_render`: `f = 0.45 + 0.85·p/11`, clamped to 1.0 | **sections: p=0 → 45 % of MASTER … p ≥ 8 → full**; never louder than MASTER |
| `SHAPE` | `P_SHAPE` (osc 1 morph) | linear 0–1 |
| `DETUNE` | `P_DETUNE` | |
| `XMOD` | `P_XMOD` (0.8·v) + `P_SYNC` | **section: p ≥ 9 → sync on**, below → off |
| `BIG BOTTOM` | `P_SUB` (sub mix) | |
| `CUTOFF` | `P_CUT`; syncs page-1 `CRUNCH` | palm mute (`set.mute`) ducks it through `eff_cut` |
| `RESONANCE` | `P_RES`; syncs page-1 `SUSTAIN` | |
| `ENV 2` | `P_E2` | |
| `DRIVE` | `P_DRIVE` (0.9·v); syncs page-1 `CRUNCH` | |
| `DRUM` | `P_NOISE` (velocity noise-burst transient) | |
| `WAH` | `P_WAH` | |
| `GROWL` | `P_GRATE` (audio-rate growl FM) | |
| `VIBRATO` | `P_VIB` | |
| `TEMPO` | `bpm = 80 + 15·p`, `eng_tempo` | **sections: 0 → 80 bpm … 11 → 245 bpm** |
| `CHORUS` | `P_CHOR` | |
| `DELAY` | `P_DEL` | |
| `REVERB` | `P_REV` | |

### Other encoders (global, same on all five pages)

| Encoder | Action | Sections |
| --- | --- | --- |
| `SELECT` | turns `set.tonic` ±1 mod 12 — the scale's key; header says `KEY <C..B>` | chromatic circle, 12 stops |
| `ALGO` | toggles **THE RIFF lens** (`ui.riff_view ^= 1`), says `RIFF VIEW` / `RIFF BACK` | two-state |
| `PRESET` | toggles **wave**: `RIFF` ↔ `BOTTOM`; runs `apply_preset()` — reseeds all 20 macros from `MP_RIFF`/`MP_BOTTOM`, sets `P_UNI` (1 for BOTTOM) and `P_GLIDE` (0.6/0.3) | two-state |

### Buttons on macro pages

| Button | Action | Notes / LED |
| --- | --- | --- |
| `OCT-` / `OCT+` | `octave_step(±1)`, clamped **−2 … +2**; kills held notes first; header/strip show `OCT ±n` | |
| `FX` | toggle palm mute (`set.mute`), re-applies `eff_cut` | lit while on; strip shows `MUTE` |
| `ARP` | toggle pinch harmonic (`set.pinch`) — arms the squeal for the next strike | lit while on; strip shows `PINCH` |
| `SEL` | toggle scale lock (`set.locked`) | lit while locked |
| `ENV` | cycle scale mode: `PENTA → NAT MINOR → PHRYG DOM → HARM MIN → DORIAN → BLUES` (`NMODES 6`) | |
| `SEQ` | cycle filter mode `fmode`: `LADDER → BAND → HIGH` (`P_FMODE = fmode/2`) | |
| `EDIT` | walk page `1→2→3→4→5→1` (never into SETTINGS); closes the lens; **while held**, the header's wave line is replaced by the CPU readout (`CPU <pct>`, `+X<n>` dropped blocks, `@<MHz>`), redrawn every 250 ms | |
| `HOME` | jump to page 1, close the lens | |
| `GLO` | open SETTINGS (page 6), reset `ui.set_row = 0`, close the lens | lit while the page is up |
| `LFO` | **SPONTANEOUS COMBUSTION** (`mutate()`): all 20 macros to random 0–11, `VOLUME` floored at 7, apply every page, shake 250 ms, say `COMBUSTION` | |
| `PLAY` | start/stop the grid (`seq_toggle`): `SEQ STOP` / `SEQ <pattern name>` | |
| `REC` | tap (acts on release): punch in (`REC IN`, starts the clock if stopped) / punch out (`REC OUT`); hold ≥1000 ms: `rec_clear()` — `REC CLEARED` | lit while armed (`rec_run`); dirty bit set by recording |
| `SAVE` | copy live `riff[]`/`seq_pat`/`seq_kit_sel` into `set`, write `OBJ_SETTINGS`; `SAVED` / `SAVE FAILED` | lit while `set_dirty` |
| `MASTER` (pot) | volume; drives the candle and `VOL` (`plat_master·100/4096`, or `11` in red past ten); crossing 3724/4096 (10.0) fires the ONE LOUDER modal once | rearm below 3538 (9.5) |

---

## 3. SETTINGS — the band's page (page 6, opened by `GLO`)

Layout: header as usual · body band = **seven rows** (`SET_NAME`, 24 px pitch since the keys retired),
one cursor tick (`ui.set_row`), value column right · the 16-tick bar foot at the bottom while the
sequencer runs · status strip along the foot.

Row list with exact value strings (`settings_value`):

| Row (`SET_NAME`) | Value shown | Turned by | What a turn does (`settings_turn`) |
| --- | --- | --- | --- |
| `COLOUR` | `NONE MORE BLACK` / `NONE MORE BRIGHT` | any turn knob | flips `set.glove`; full `lcd_fill` invert lands whole |
| `BLUETOOTH` | `ON` / `OFF` (or the scan list, below) | knob → `ble_toggle()`; **tap `REC` → device list** | `plat_ble_enable(!set.ble_off)`; held REC does nothing on this row |
| `TEMPO` | bpm number | ±1 detent | `bpm` clamp **40 … 240**, `eng_tempo`; **`PLAY` here taps time instead of the needle** (`tempo_tap`: two taps set the gap, ≥250 ms floor, >2.5 s gap restarts) |
| `KIT` | `ANALOG / PUNK / BLAST / DISCO` (`KIT_NAME`) | ±1 detent | cycles `seq_kit_sel`, `eng_kit(i)`, marks dirty |
| `DRUMS` | `NONE / PUNK / GALLOP / D-BEAT` (`DRUMS_NAME`) | ±1 detent | cycles `seq_pat`, marks dirty |
| `PATCH` | `SETLIST[set.patch].name` — one of 64 (`THE RIFF`, `BIG BOTTOM`, …, `ENCORE`) | ±1 detent, wraps | `patch_load(i)`: seeds all twenty macros, wears the patch's `wave`, `fmode`, `kit`, `pat`; marks dirty. Rows stay live overrides (see slice A below) |
| `CLEAR RIFF` | `HOLD REC` (constant) | — | **row turns nothing** by design; a turn just re-says `CLEAR RIFF / HOLD REC`. The deed is the held `REC` (`rec_clear()`) |

Encoders on this page (priority order in `input()`):

| Encoder | Action here |
| --- | --- |
| `SELECT` | walks the cursor `ui.set_row` ±1 mod `NSET` (7); says `ROW VALUE` |
| `ALGO`, `K1..K4` | all four are equivalent: `settings_turn(detent)` — turns the row under the cursor. The per-page macro identities of K1–K4 are **inactive** on this screen |
| `PRESET` | unchanged global: still toggles the wave |

PATCH (row 5) is R6 slice A's: `settings_value` answers `SETLIST[set.patch].name` (a `const patch_t
SETLIST[NPATCH]` table of 24-byte rows — name, twenty macros, wave, fmode, kit, pattern); a turn
runs `patch_load(i)` — wraps 0..63, seeds every macro, wears the patch's kit and pattern, `set_dirty`
(the number rides the SPN4 record, 148 bytes now) — and says `PATCH <name>`. Patches 0/1 are exactly
the two faces PRESET walks, so the knob and the row agree about home. `oldrec` (host script) forges
the old 144-byte SPN3 record so the size gate's refusal is tested, not asserted; `patchbad` counts
the table's own violations (0 is the only pass).

Buttons: `GLO` closes the page. `REC` tap = device-list action **only on the `BLUETOOTH` row**,
otherwise the normal recorder. `PLAY` = tap tempo **only on the `TEMPO` row**, otherwise the
needle. All other buttons keep their global macro-page actions.

Bluetooth device sub-mode (`ui.looking`, `FM1B_BLE_CENTRAL` in `fm1.toml` = true):

1. `REC` tap on the row → `BLE SCANNING`, `ui.looking = 1`.
2. `ALGO` → `btdev_choose(pick ± detent)` — walks the found-device names in the row's value field.
   While `ui.looking` is set, ALGO is the device picker **on any screen** — it cannot open the lens.
3. `REC` again → connect (`DEV …` / `btdev_word`); `REC` once more → let it go.
4. **Code fact (verified in `app.c`):** `ui.looking` is cleared *only* by that second `REC` press
   (and at `app_host_reboot`). Walking off the row (`SELECT`), closing the page (`GLO`), or going
   `HOME` does **not** stop the scan — despite PLAN.md's slice-E note claiming "leaving the BT row
   mid-scan stops the scan". PLAN corrected 2026-12-14; the leave-stops-scan behavior is an R6
   to-do. Also: while looking, `ALGO` is hijacked into the device picker on **every** screen, so the
   riff lens can't be opened until the scan ends.

---

## 4. THE RIFF lens (grid's own screen, `ui.riff_view`, drawn by `riff_screen`)

Opened over any macro page 1–5 by turning `ALGO`; never shown over SETTINGS (`GLO` clears it).
`set.page` does not move — the record never learns about it; it dies at power (`app_host_reboot`).

Layout (body band): 64 step-columns 3 px wide in a 30-semitone window at 3 px/row (grown from
slice A's 24×2 when the keys band retired) fitted to the bar's reach · the kit tombstone art
(`kit.h`) at left starting y 104, info column at right · ratchet tick lane just under the notes (y 99)
· bar foot cursor (16 ticks, y 187).

Grammar shapes shown (`riff.h` articulations): tie = 3×2 carried dash · mute = 2×2 short block ·
accent = 3×3 block reaching into the gap · plain = 2×3 · ratchet `r2..r4` = 1-px tick lane under the rolls.
Cursor = gray stripe through the sounding column when `seq_run`; while running, the bar's columns
are label-gray (`C_GRAY`) and only the beat's column is `fg` — D5, found on the panel 2026-12-14:
the old `C_DIM` ink vanished at 2 px on the real screen though it photographed fine; stopped = all
ink at `fg`.

Info column texts: `KIT <name>` · `DRUMS <name>` · `TEMPO <bpm>` · `REC IN` (when armed, hi color)
or `BAR n/4` (when running).

Controls while the lens is up:

| Control | Action |
| --- | --- |
| `ALGO` (turn) | closes the lens (`RIFF BACK`) |
| `K1..K4` | still turn the macros of the page underneath (e.g. `CUTOFF` clamps 0–11 through the lens) |
| `SELECT` / `PRESET` | unchanged (tonic / wave) |
| `EDIT` / `HOME` / `GLO` | move the page and close the lens |
| `PLAY`, `REC`, `SAVE`, `FX`, `ARP`, `SEL`, `ENV`, `SEQ`, `LFO`, `OCT±` | unchanged globals |

Note: the lens is **read-only** — no knob edits grid steps here; writing the bar is the recorder's
(`REC`) or the computer's (`riff` script word / settings file).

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

**Header (y 0–27):** left = page name (`PAGE_NAME[set.page-1]`, or `THE RIFF` under the lens) with
`WAVE_NAME` under it; right = held note (`note_name`); red `11` past ten; message overlay
(`app_say`) replaces it for 1300 ms; `CPU …` replaces the wave line while `EDIT` is held.

**Status strip (body band y 198, since the keys band retired — R6):** measured widths, left→right:
`OCT ±n` · locked: `<tonic> <mode>` (e.g. `E4 PENTA`) else `FREE` · `MUTE` (when on) ·
`PINCH` (when on) · last MIDI in: `<port>` + `<hex6>` when the line has room (`903C64`) ·
right-pinned `<pct>%` (or red `11` past ten). The 27 keys are no longer mirrored: `key_cell` and the
`PLAT_WHITE_KEYS`/`PLAT_BLACK_KEYS` drawing retired; the held note still names itself in the header.

---

## 8. Functional audit (what this inventory deliberately does *not* list)

| Item | Status |
| --- | --- |
| Buttons with no action | **none** — all 14 `B_*` have explicit branches in `input()`. The `app_say("BUTTON", …)` fallback there is unreachable dead code (R6 to-do: drop it, same for the encoder fallback). |
| Encoders with no action | **none** — all 7 `EN_*` handled in every screen state. The encoder fallback (`app_say(ENC_NAME, turns)`) is likewise unreachable. |
| Non-functional macros under SETTINGS | K1–K4 lose their per-page macro identities there (they become row-turners) — listed, not omitted, because that mapping *is* their function on that screen. |
| `CLEAR RIFF` row | intentional inert row ("turns nothing; it says HOLD REC") — kept in §3 with its flag. |
| Swing / gate | `seq_swung` / `seq_gated` exist and are scripted (`swing N`, `gate N` host commands, verified in `app.c`) but have **no panel control yet** — planned UI, currently inaccessible from the hardware. Registered in PLAN.md ("Still in R5" and the R6 debts list): a knob or row in R6, or named computer-only in the manual. |
| BT scan leak (§3 item 4) | Confirmed 2026-12-14: `ui.looking` survives leaving the BLUETOOTH row / closing GLO; only a second `REC` (or power-off) ends it. PLAN.md's slice-E note has been corrected; the fix (stop the scan on leave) is an R6 to-do. While looking, `ALGO` is the device picker on every screen, so the riff lens can't open until the scan ends — also R6's to weigh. |
| MIDI-learn, patch store ("The Setlist") | The **factory** half built with R6 slice A (2026-12-14): 64 `const` rows, the PATCH row, SPN4. The **user** bank (OBJ_PATCH, CRC32, SAVE TO) is still R6 slice B. MIDI learn stays **declined for R6** by `docs/plan-drafts/R6-C-MIDI.md` (fixed CC 20..39 map ships; learn is R7's to want). |
| Web emulator page (R7) | hosts this same firmware UI; its chrome (font, red-glow frame, keyboard hints) is fork-local page styling, not a firmware screen. |

## 9. Maintenance anchors

When changing the UI, update this file at the named anchor:

- Screen set / page names → `PAGE_NAME`, `NPAGES`, `NPAGE_SET` (app.c)
- Macro names and mappings → `MAC_NAME`, `apply_macro`
- Setting rows → `SET_NAME`, `NSET`, `settings_value`, `settings_turn`
- Button behavior → `input()` button loop (`B_*`) · encoder behavior → `input()` encoder loop (`EN_*`)
- Lens drawing/texts → `riff_screen` · modal → `app_frame` past-11 block, `past11.h`
- Header/status-strip texts → `draw()`
- Screenshots → `tests/screens.txt` emits 8: `screen-ready/playing/settings/rec/page6/patch/riff/riff-run.png`. The manual links 6 of them (all but `rec` and `riff-run`, kept as suite evidence); `docs/img/` holds the linked set plus `riff-run` from slice F. Re-shoot with `spinal-synth_host tests/screens.txt`, then copy the manual's set to `docs/img/`
- Spoken forms → `words.tsv`; user-facing prose → `docs/MANUAL.md`
