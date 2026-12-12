# R5 slice B — the recorder (+ the CPU readout that unlocks slice C)

Status: **implementation plan, 2026-12-11**. Parent: `PLAN.md` R5 → `R5-RECORD.md` (the decisions;
this is how they get written in code). Nothing here re-decides anything: REC punches in over the
rolling grid, no count-in, held REC clears the bar, and the grammar's four articulations come
off the hand.

## 0. Scope

- **In:** the grid writer, its hooks in the two strike paths, the tie watcher in the clock, the
  host script words and scripted takes, and a `plat_cpu_pct()` readout so the R1 gate can be
  measured in the same hardware session.
- **Out:** the REC button swap (slice E owns it — see §6 for why B ships without it), the 8-lane
  kit (slice C, after the gate), SPN3 (slice D).

## 1. State (all in `app.c`, beside the sequencer block, lines ~485–720)

```c
static volatile uint8_t rec_run;            /* REC in: strikes write steps */
static int8_t rec_step_of[128];             /* per MIDI note: the step its strike recorded into, -1 = none */
static uint8_t rec_cleared;                 /* host/test observability of the held-clear */
```

- `rec_step_of` is indexed by note number, not key index: it then covers keys (via
  `map_note(k)`), chord roots, and `midi_in()` strikes with one array. 128 bytes of `.bss`, static,
  no audio-path cost.
- The only grid state the recorder adds is what `riff_step` can say. No per-step timing field —
  the format gets none (decided).

## 2. The writer

One function, called from the hand and from MIDI, never from the audio path except §4's tie pass:

```c
static void rec_strike(int32_t note, uint32_t vel);
```

Running while `rec_run`, at the step now audible (`seq_here()`):

| what | how |
| --- | --- |
| **which step** | `s = seq_here()`. If `!seq_run`, `rec_on()` starts the clock first (REC in = the grid rolls from the top, decided). |
| **pitch** | Lock on (and `!set.wave`): invert `seq_note_of()` — find degree `d` with `60 + 12*oct + tonic + SCALE_DEG[m][d] == note` within the mode; no exact hit (an out-of-range absolute from MIDI): snap down to the nearest scale tone, exactly as `map_note()` does (app.c:72). Lock off or BOTTOM: `pit = 0x80 | note` (absolute, what the table promises). |
| **r2/r3** | a second strike landing in the *same* step (`s == rec_last_step && edges == 0`) bumps `riff_set_ratchet(&riff[s], min(r + 1, 4))`. Track "same step" by counting `seq_bar`/`seq_pos` transitions: a `rec_edge` counter that §4 increments at each `seq_pos` advance; a strike whose captured `seq_here()` equals the previous one and whose edge-count is unchanged is inside the step. |
| **m** | `set.mute` at strike time → `R_MUTE`. Otherwise the release pass (below) sets it when the note lasted under ~90 ms — the same window as the palm gate at app.c:761. |
| **>** | `vel >= 110` → `R_ACC`. (Pressure past a threshold can come later; velocity alone is enough for B — no new grammar.) |
| **^** | not at strike time — §4 writes it at the edge, from the key still down. |

Release pass (main loop, from the release paths):

```c
static void rec_release(int32_t note, uint32_t ms_held);   /* caller times it from ui.down_t or its own stamp */
```

- `rec_step_of[note] < 0` → not ours, return.
- held < 90 ms → `riff[st].art |= R_MUTE` on the recorded step.
- clear `rec_step_of[note] = -1` (the tie watcher checks "still down" via `touch`/held-note state, §4).

Overdub rule (decided): the strike *replaces only the step it lands in*. `pit` and the flags come
from this take; the ratchet grows only from strikes inside the same step (it does not reset what a
previous pass set, so `1r4` under a new strike of the same note stays `r4` unless the take plays
fewer — set ratchet to max(existing, this take's count)? **No — decided by the grid round-trip:**
a punch-in strike sets the step from scratch (`art = 0` first, then this take's flags/count), because
"you hear what you are doing, including the step you just overwrote" (R5-RECORD §B). One rule, one line.

### Hook points

1. `key_strike()` (app.c:453) — after the note sounds:
   `if (rec_run) { rec_strike(root, vel); rec_step_of[root] = seq_here(); }`
   Hooks the top of the strike, **not** `note_on()`: the chord's fifth and the engine never
   double-record, and `midi_note_on()` (the outgoing copy) stays out of it.
2. `midi_in()` (app.c:195, the `0x90` branch) — `rec_strike((int32_t)d1, d2)` likewise; the `0x80`
   branch calls `rec_release`. This is what makes an external controller record for free (decided).
3. Key release: the `!(keys & bit)` branch (app.c:758) computes
   `plat_ms() - ui.down_t[k]` and calls `rec_release(map_note(k), that)`. The gate branch
   (app.c:761, the ~90 ms palm chug) also calls it with 90 — that *is* the mute story.

### Race shape (worth a comment in the code, not a lock)

The writer runs in the main loop; `seq_edge()` reads the grid in the audio ISR. Writes are whole
bytes (`pit`, or `art` computed off the old byte then stored) — both fields are single bytes, so
the worst an ISR can catch mid-step is the previous step's value, for one sixteenth. No
read-modify-write spans the audio path except `art`, which stays in one register and one store.
Mark `riff` writes with a plain comment: the grid is 128 bytes of bytes, that is why it is safe.

## 3. Clear (the held REC)

```c
static void rec_clear(void);   /* all 64 steps to rests, rec_step_of to -1 */
```

- Wired in slice E to the held press; in B it exists and is reachable from the host script.
- `set_dirty = 1` on any recorded strike and on clear (SAVE lights, as everywhere).

## 4. The tie watcher (in the clock, `seq_edge()`)

Where `seq_pos` advances (app.c:630–636, the else branch):

```c
if (rec_run) {
    uint32_t i;
    for (i = 0; i < 128; i++)
        if (rec_step_of[i] == (int8_t)seq_pos && note_still_down(i)) {
            riff[nx] = ...;            /* same pit, art = R_TIE — the tie step must carry the pitch too
                                          (seq_hold() at app.c:535 demands pit && R_TIE) */
            rec_step_of[i] = (int8_t)nx;   /* and it re-arms: hold across three steps, three ties */
        }
}
```

- `note_still_down(i)`: for key notes, the `ui.keys` bit whose `map_note` equals `i` — or simpler and
  uniform: a per-note held flag set by `key_strike`/`midi_in` and cleared by the release paths
  (`rec_held[i]`, one byte, same array neighborhood). Pick the flag; do not scan `ui.keys` from the ISR.
- This is why ties are decided at the *strike's* edge in spirit and at the *next* edge in code:
  the let-go is already scheduled, the grid only needs to say "don't retrigger".

## 5. The CPU readout (the gate `PLAN.md` has owed since R1)

- `plat_cpu_pct()` already exists on both plats (`host/plat_host.c:1806`, `device/plat_fm1.c:632`);
  `plat_xruns()` next to it. The app never calls them yet — that is the whole gap.
- **UI:** while **EDIT is held** (it is a momentary walk-key anyway), the header's right side shows
  `CPU nn%` under the note name, plus a `+n` xrun count when `plat_xruns()` is nonzero.
  `draw()` gets it from `plat_cpu_pct()`; force `ui.redraw` while the button is down (one line in
  `input()`'s held-button pass, or reuse the existing `btn != ui.btn` plus a 250 ms timer next to
  `lit_until` in `app_frame`).
- **Script:** `expect cpu` in `app_expect()` (returns `plat_cpu_pct()`) so the host suite can at
  least prove the readout is wired; the real numbers come from the device.
- **Hardware session (with the user's go-ahead, per AGENTS.md):** worst case on — 6 poly voices +
  the 3-voice unison + chords, RIFF & FX page all at 11, GALLOP drums, PLAY running — read the
  header, then the same with FX dials at 0 (the gate as written: *before* FX, target < 65%).
  Report both. That number decides slice C (8 lanes) rides along or waits.

## 6. The button (why B ships without it, and the one-line option)

Slice E owns the REC swap (R5-RECORD §E: Bluetooth's press/hold moves to the settings page).
Until then REC's press is the device picker and its hold is the BLE toggle — B does not steal them.
B is fully host-verifiable through §7. If a hardware pass on the recorder is wanted *before* E,
the temporary wiring is: press = `rec_run ^= 1` when `!FM1B_BLE` builds, otherwise defer.
State this as the recommended default: **wire it for real in E; B ships model + script + tests.**
The REC LED (`plat_leds` mask, app.c:882) gets `rec_run ? 1u << B_REC : 0` as soon as B lands —
harmless and it shows in `tests/screens.txt` shots.

## 7. Verification (host suite, `tests/basic.txt` new section)

Tempo forced to 155 as the existing sequencer section does: a sixteenth is exactly 96.8 ms, so
`key … down/up` + `wait` arithmetic writes deterministic takes. `key K VEL` exists
(`host/plat_host.c:3373`), which gives velocity for the `>` check.

Scripted takes, each closed by `rec clear`-style reset (`riff . . . …` ×64) + `rec on`:

1. **one note** — strike mid-step, release long: `riff_eq` the whole bar; step 0 = `1` (degree,
   lock on), rest all `.`.
2. **the gallop types itself** — two strikes inside one step (`wait 40` between): step 0 = `1r2`;
   three → `1r3`.
3. **the pick gate** — down, up after `wait 60`: step 0 = `1m`; and with FX (mute) on, a long hold
   still writes `m`.
4. **the hold ties** — down, `wait 150` (crosses one edge), up: `riff_eq … 1^ …` with step 1 = `1^`;
   hold across three edges → two tie steps.
5. **the hard hit** — `key 7 down 120`: step 0 = `1>`.
6. **MIDI records too** — `midi 90 47 78` / `midi 80 47 00` (over an edge): same round-trip through
   the external path, one assertion.
7. **punch-in spares the rest** — a known grid in, one strike over step 5 only, and the other 63
   tokens come back unchanged (`riff_eq`).
8. **overdub replaces the step it lands in** — `1r4` at a step, one strike there: becomes this
   take's `1`, not `1r5`-clamped.
9. `rec off` mid-roll: the grid still plays, no writes (strike again, `riff_eq` unchanged).

New script words in `app_host_cmd()`: `rec on|off|clear`. New expects in `app_expect()`:
`rec` (0/1), `cpu`. `words.tsv` gains the says (`REC` `ON` / `REC` `CLEARED` from `app_say` in
`rec_on()`/`rec_clear()`). `tests/screens.txt`: one shot with REC lit.

Run: `tools/build.py spinal-synth --host` + the sim line from AGENTS.md; `riff_test.c` unchanged
(no grammar change); device build for size; **then ask before any install** (gate readout included).

## 8. Order inside the slice

1. State + `rec_strike`/`rec_release` + hooks 1–3, tie watcher, `rec_clear`.
2. Script words + the nine takes above, host suite green.
3. CPU readout + `expect cpu`, host green, device build, numbers reported, *then* the ask.
4. Fold the outcome (done-when line + the gate's before/after %) into `PLAN.md` and `README` status.

## Open questions (small)

- Accent threshold: 110 of 127 is the guess; the tests pin whatever ships. Pressure→`>` stays out.
- Ratchet cap when a take hammers more than four strikes in a step: clamp at `r4` (the format's ceiling).
- Does a chord key record the root's degree only? Yes — §2's hook is the strike, the fifth is voicing
  (matches the recorded decision that a fifth is an arrangement choice, not a step).
