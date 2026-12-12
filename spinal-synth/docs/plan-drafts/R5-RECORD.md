# R5 — Live recording, the 8-lane kit, and the settings page

Status: **decided 2026-12-10; all five slices landed 2026-12-11** (A `496ec83`, B `367e125`, C `57e6774`,
D `0abbf32`, E this commit). The kit (C) rode in behind the CPU gate; the settings page (E) came last
because it moves controls people lean on. Parent: `PLAN.md` R5. The clock and the 3-voice kit landed in `496ec83`.

## The decisions

1. **Recording is punch-in overdub, no count-in.** REC in, the grid rolls from the top and every
   strike replaces only the step it lands in; nothing else moves; REC again leaves it playing.
   A mistake is fixed by playing over it. A **held REC (one second) clears the bar first** — that is
   the whole undo story, and it costs no new control.
2. **Kits are synthesized lanes, not samples.** Eight lanes on the GM key map, each a voice in
   `dsp/engine.c`, and a `KIT` name for the character: ANALOG, PUNK, BLAST, DISCO. No flash, no
   licence exposure, and fills become expressible because a pattern is a per-lane table.
3. **SMELL THE GLOVE leaves the button.** GLO opens the settings page; the invert is one line on it
   (`COLOUR: NONE MORE BLACK / NONE MORE BRIGHT`). Blacking out becomes a thing you configure, which
   suits a band that has a roadie for that.
4. **SPN3, no migration.** The grid joins the settings record; another magic means defaults on the
   next install. Key, mode, page and the Bluetooth preference reset once. Accepted knowingly.
5. Felucca is the **concept**, never the source. Their drum engine is an 8-lane kit of their own
   synthesized voices on the GM map — that idea is the shape of ours. Their sample pack is
   GPL-3.0-adjacent with two contradictory licence statements in the wild ("CC0 1.0" and
   "© Hügelton Instruments, not CC0"), so nothing of it, and no sample audio at all. Same rule as
   `docs/RECORDS.md` states for fm1-lofm.

## B — the recorder

The grid is already the whole state (`riff[]`, 128 bytes) and the grammar already says everything a
hand does, so the recorder is a writer, not a new model.

Every field is something a performance expresses:

| what the hand does | what lands in the step |
| --- | --- |
| a note that lands in a sixteenth | its degree `1`..`7` (absolute `C4` when the lock is off), snapped to that step |
| two or three strikes inside one step | `r2` / `r3` — the gallop types itself |
| released inside ~90 ms, or the FX mute toggle held | `m` |
| the key still down when the next step begins | `^` |
| struck hard (velocity, and pressure past a threshold) | `>` |

- **Where it hooks:** the strike paths that already exist — the key edge in `input()` and the note
  messages in `midi_in()`. Same writer, so an external controller records onto the grid for free and
  R6's MIDI work has one path, not two.
- **Quantize:** hard to the sixteenth the strike falls in. The format has no per-step timing field
  and gets none — a micro-timing token would be in the format forever for feel nobody asked for.
- **While recording, the grid still plays** — you hear what you are doing, including the step you
  just overwrote. The clock is the metronome.
- **Keep it:** `set_dirty`, then SAVE as today. With D, the grid rides in the record.
- **Verification:** `riff_eq TEXT` and `expect riff_stepN` already exist, so a scripted take asserts
  itself as text — strike into a known bar, then compare the whole grid against the canonical string.

## C — eight lanes and their names

Lanes, at the GM notes MIDI out will use (R8 wants the kit on channel 10):

| lane | GM note | voice |
| --- | --- | --- |
| kick | 36 | the one that is in now (132→44 Hz swept sine, tanh beater) |
| snare | 38 | banded noise over the 188 Hz shell |
| clap | 39 | three noise bursts a few ms apart, no body |
| tom | 45 | same sweep as the kick, tuned a fifth up, longer |
| closed hat | 42 | crossed noise, ~12 ms |
| open hat | 46 | the same top, ~250 ms |
| ride | 51 | noise with a pinged partial, long |
| crash | 49 | noise, no top end held, long, into the arena |

A **KIT** is eight sets of per-lane numbers — pitch, decay, band, level — not new oscillators:
ANALOG (80s stadium, big ride), PUNK (short, dry, no hats over the snare), BLAST (everything close
and hard), DISCO (open hat on the "and", for Sex Farm Funk). Patterns stay `DRUMS <name>`; each
pattern is now a per-lane table rather than three masks, which is what lets `DRUMS GALLOP` answer a
fill on the last bar without a per-step lane.

**Blocked on the CPU gate.** Eight voices of noise and sweeps is cheap next to twelve voice paths,
but "cheap" is a claim about a core we have never measured — `PLAN.md` still carries the R1 gate as
open. Measure first (`plat_cpu_pct` needs a readout; a header line under a held button is enough),
then decide whether the kit rides along or waits.

## D — SPN3

`settings_t` goes 16 → 144 bytes (`magic`, the current fields, `riff_step[64]`, the KIT and the
pattern names). `SET_MAGIC` to `"SPN3"`. Nothing migrates: `settings_load()` sees another magic and
takes the defaults, as it already does. The companion's settings file grows and stays far inside what
the page moves today, so a riff can be typed on the computer and land on the unit with no new
protocol — which is the cheapest part of R8 falling out of R5.

**Landed 2026-12-11** as exactly that: the `rsv` byte bought the kit and pattern ids (indices, not
name strings — the record is binary, the words are UI); SAVE copies the live grid in (the grid moves
at SAVE, not at every strike); `settings_apply()` runs at boot and on a sent file; and the simulator's
`reboot` now forgets app RAM through `app_host_reboot` (the first app in the repo to use the hook), so
the persistence assertions test the flash record and not the simulator's own memory.

## E — the settings page

A sixth screen, opened by GLO, walked by K1–K4 like every other page:

- `COLOUR  NONE MORE BLACK / NONE MORE BRIGHT` (the invert, off its button)
- `BLUETOOTH  ON / OFF`, and the device list that `REC` holds and presses do now (`btdev_*`)
- `TEMPO` and a tap, so the clock is reachable without the RIFF & FX page
- `KIT` and `DRUMS`, the two names, picked by encoder
- `CLEAR  RIFF` (a held press), so the bar can be emptied without recording over it

What moves out: `B_REC`'s Bluetooth handling (`ui.rec_t`, the hold, the device pick) and `B_GLO`'s
invert. What follows them: `BTN_NAME`, the LED mask in `input()`, `docs/MANUAL.md`, `words.tsv`, and
the `tap REC` / `tap GLO` lines in `tests/basic.txt` — the manual is rewritten in the same pass, not
afterwards, because the buttons mean different things.

## Slices

| | what | lands when |
| --- | --- | --- |
| A | commit the clock and the kit | done: `496ec83` |
| B | the recorder: strike paths write steps while REC is in | done 2026-12-11: `367e125`, scripted take round-trips to canonical text |
| C | 8 lanes + KIT names | done 2026-12-11 (this session): the gate was measured first (PLAN.md's verdict), then the lanes; GM ch10 in, per-lane four-bar patterns, `kit`/`drum`/`panic` script words, +34 assertions |
| D | SPN3, the grid in the settings record | done 2026-12-11: 144-byte SPN3, DISCO + D-BEAT + a written bar round-trips through `reboot` (which now forgets RAM the way power does, via `app_host_reboot` — without it the test would pass on RAM that never left) |
| E | the settings page, REC and GLO swapped | done 2026-12-11 (this session): the six rows walked, the buttons moved, and the manual + `words.tsv` + moved tests tell it the same way — 252 assertions green |

## Open questions

- Does a recorded take keep the **pinch** and the **power-chord fifth** — both live-play behaviour
  the grid cannot say? Current answer: no. The grid holds what the text can say, and a fifth is an
  arrangement choice, not a step.
- Whether `KIT` belongs in the tune block or the band block of `.spn`. Band: it is how the stack is
  dressed, and R8's records carry their band inline.
- ~~The CPU gate's number before/after the kit~~ — answered 2026-12-11, on hardware: the gate was measured and
  re-baselined before this slice shipped (PLAN.md's Top risk), and the kit-on-top reading came the same day:
  six voices + the gallop through its fill bar, **71–82 % at stock 360, never an `X`** (build DB844DFF). The
  eight lanes measure cheap and the bench agrees: all eight struck every block cost ~175 ns/sample, about a
  sixth of one voice (`tests/engbench.c`). The kit fits; the second core stays parked.
