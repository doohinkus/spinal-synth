# R6 slice D — Debts: the scan, the feels, the dead code, the last CPU cut

Working paper, 2026-12-14. Parent: `PLAN.md` R6. Numbering note: earlier papers called the ship
pass "slice D"; **ship moves to slice E** (`R6-E-SHIP.md`) — code debt pays before words are
frozen. The A/B/C papers' ship-pass references were renumbered to E when these two folded into
the repo (2026-12-14); citations of R5's slice D now say "R5 slice D" to keep the two apart.

## What this slice is

The four small, named debts R5 and the UI audit left, none of which belongs to patches (A), the
bank (B) or MIDI (C): the Bluetooth scan's life, swing and gate's hands, the dead fallbacks, and
the arena's idle traffic. All code, all testable on the host, one hardware readout at the end.

## D1 — The Bluetooth scan ends when the screen does

**The fact (verified in `app.c` 2026-12-14, and corrected in PLAN's slice E bullet):**
`ui.looking` clears *only* on the second REC press (`ble_device_button`) or at
`app_host_reboot`. Walking off the BLUETOOTH row (SELECT), closing GLO, or HOME leaves the scan
running, the value column full of device names, and — worst — **ALGO is the device picker on every
screen while it runs**, so THE RIFF lens cannot open until the player finds the second REC press on
their own. The original slice E intent ("the scan walks off when you leave") never shipped.

**The fix:** clear `ui.looking` where the page goes — leaving the row (SELECT moves off it), GLO
closing the page, and HOME. In `lib/btdev` terms: ask what stopping looks like — the scan itself
is the platform's (`plat_ble_*` / btdev_busy); check whether there is a stop call or whether
"walk off" means the app simply stops draining the list (decide at build time; either is fine as
long as a *new* REC on the row starts fresh, which is today's behavior anyway).

**The one exception to keep:** connecting. A REC that already said `DEV …` (connecting) must not be
beheaded by walking SELECT a notch — the connect completes regardless of the row; the leak being
fixed is *scanning*, not *connecting*. (`btdev_save()`'s states tell the two apart.)

**Tests:** extend the Bluetooth section of `tests/basic.txt` — scan up, walk off the row, `expect`
not-looking (a new expect word), ALGO opens the lens again over page 1; scan up, close GLO, same;
connecting + walking stays connecting (said `DEV`), and the second REC still lets go. Screens: the
page-6 shots untouched (the row's value field returns to ON/OFF as it already was).

## D2 — Swing and gate get their rows

PLAN's "Still in R5" line: both live in the clock (`seq_swung`, `seq_gated`), both are script
words, neither has a hand. The manual currently tells the truth ("test rig only") — D makes it
tell a better one.

**Decided approach (fold the fields into slice A's record — one reset, not two):**
`settings_t` grows `uint8_t swing, gate;` as part of **SPN4 itself** (amend `R6-A-SETLIST.md`:
144 → 148 with the patch byte exactly as planned, `swing` default 0, `gate` default 6). If A has
already shipped by the time D builds, adding the fields pays an SPN5 reset — allowed but avoided.

**The UI problem is arithmetic:** page 6 has six rows today; A adds PATCH (7), B adds SAVE TO (8),
D adds SWING (9) and GATE (10) — and the body band fits six. Options, in the order proposed:

1. **Windowed walk** (proposed): the list shows six rows, the cursor scrolls the window (one row
   of tick marks or the cursor's own edge says the list runs on). Cheap pixels, one draw change,
   SELECT keeps walking mod NSET exactly as it does now — it just stops being the same as "fits".
2. Two settings pages (EDIT's walk enters SETTINGS's own pages) — rejected: GLO's page was sold as
   *the* band's page, and the record doesn't want a page field either.
3. Leave them computer-only forever — the manual says so and this paper's D2 evaporates. Keep as
   the fallback if the windowed walk gets ugly in the host sim.

**Semantics:** SWING ±1 detents over 0..11 ("straight" .. "near-triplet"), pushing `seq_len` live —
arithmetic at the next edge, tempo untouched (the count-everything-the-same property the R5 tests
already guard). GATE ±1 over 1..11 (today's formula is `len * (2 + g) / 26`: gate 1 ≈ 3/26 of a
step, 11 ≈ half a step — label the row's ends so the spoken value is the number, like TEMPO's).
Both mark `set_dirty`; SAVE carries them; `app_host_reboot` forgets the cursor, not the values
(the record owns them).

**Tests:** walk to SWING past the old last row (proves the window scrolls), turn, `expect swung`;
one gallop bar at a known bpm counts identical hits at swing 0 vs swing 11 (the R5 property,
re-proven through the row, not the script word); gate 1 vs 11 changes `expect seq_stepN`'s release
edge, not the strike edge; SPN4 round-trip through reboot carries both. Screens: page 6 re-shot
with the scroll; words.tsv `STRAIGHT`, `SHUFFLE`, gate readings.

## D3 — The two dead fallbacks

`input()`'s unreachable `app_say("BUTTON", …)` and the encoder-count fallback: all 14 buttons and
all 7 encoders have explicit branches (UI.md §8, verified 2026-12-13). Drop them (or make them
`plat_log` lines — decided at build: dropped, since every reachable path says something already).
Nothing tests them because nothing can reach them; the host suite staying green *is* the proof.

## D4 — CPU cut 3: the arena's per-stage param-zero skips

PLAN's Top risk names this cut and its shape: chorus/delay/reverb do idle work while their mix is
zero — **~9–10 points** of the ship worst case. The silence gate (`arena_tail`) and control-rate
coefficients already landed; this one finishes the gate's own honesty: with the FX-zero stages
skipped, the <65% before-FX target measures **~57** instead of ~67.

**Contract:** a stage with its mix at 0 (and no tail owed — `arena_tail` already knows who does)
takes exactly the zero the full math produced — the FX-zero passthrough null test stays bit-exact
today *inside* the gate; it must stay bit-exact *with the skip*, which is the same claim wearing a
new code path. When any dial opens, the stage wakes with its rings correct (they're provably zeroed
today; the skip must not touch that proof).

**Tests/measurements:** `tests/engbench.c` gains the dial-zero rows; the host null + passthrough
assertions untouched (they guard this change directly); on the unit, the EDIT-held header gives
the before/after at the ship worst case (six voices + gallop + arena at 11), which writes PLAN's
Top-risk bullet and closes the gate's story. No behavior tests needed — the skip is invisible or it
breaks the null, and the null is scripted.

## D5 — LENS INK CONTRAST — landed early, 2026-12-14, straight off the unit

What the hand reported after slice A's install: the lens shows "just a vertical line scrolling — no
grid values." True: the run-state bar was painted `C_DIM` (74/255) two pixels at a time — invisible
on the panel, invisible in every host PNG we'd ever judged it from, because a PNG on a Mac
magnifies. The cursor stripe flickering bright where invisible dots live was the bar's silhouette.
Fix (same day, `app.c:riff_screen`): while the clock runs, the bar's columns ride `C_GRAY` and the
beat's column keeps the `fg` extreme — now/then/never, symmetric through the glove. Foot ticks and
text labels unchanged. Screens re-shot (`screen-riff-run.png` new in `docs/img/`); suite unchanged
at 312 (no assertion sees pixels — which is the whole lesson, and the reason E's hardware list
should include an eyeball at the lens, rolling).

The discipline this writes down, for every slice after: **a screen judgement is made on the panel,
not on the shot.** `fm1_remote` reads what the *reader* says; nothing remote sees the canvas.
Between host PNG and unit, slice A shipped a legibility bug no test could name.

## D6 — The keys band retires (landed 2026-12-14, from play)

Same session, one notch bigger: "the keyboard at the bottom of every screen isn't needed, it just
takes space — remove it, that gives more room to riffs." Gone (no mirror at all — header names the
held note, the reader speaks velocity; `key_cell` deleted), the six status texts fold to one adaptive
**strip** at the foot, body band 152→212, and the lens spends the height on a 30-semitone window
with bigger marks. Pool +28.8 KB for the canvas (still 83%), blits 162→112, suite 312 green. See
PLAN.md's R6 bullet for the full numbers; the strip's wording lives in `docs/UI.md` §7.

## Verification (whole slice)

Host suite green (count will read 273 + D1's ~6 + D2's ~12 + D4's nulls unchanged), screens green
with the re-shoots, `riff_test` 60 untouched, engbench reports the cut; device build reports size
and RAM; one hardware session (user's word for the install, as always): scan leak dead, rows
walkable on the real knob, and the D4 numbers read off the header — those numbers are the point.

## Non-goals

- APP_PARAMS (the companion sliders) — E's candidate, and it should ride the *shipped* map, not a
  moving one.
- Anything the crate wants (R8), anything the emulator page wants (R7).
