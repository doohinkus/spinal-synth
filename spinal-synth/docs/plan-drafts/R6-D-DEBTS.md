# R6 slice D — Debts: the scan, the feels, the dead code, the last CPU cut

Working paper, 2026-12-14. Parent: `PLAN.md` R6. Numbering note: earlier papers called the ship
pass "slice D"; **ship moves to slice E** (`R6-E-SHIP.md`) — code debt pays before words are
frozen. The A/B/C papers' ship-pass references were renumbered to E when these two folded into
the repo (2026-12-14); citations of R5's slice D now say "R5 slice D" to keep the two apart.

## What this slice is

The named debts R5 and the UI audit left — the Bluetooth scan's life, swing and gate's hands, the
dead fallbacks, the arena's idle traffic — plus what the hand found on the panel the day slice A
shipped: the rolling grid was invisible (D5, fixed), the keys band was dead weight (D6, removed),
and the kit rows don't answer by ear (D7). All code; D5/D6 landed 2026-12-14, D1–D4 and D7 remain.
One hardware readout closes the slice (D4's numbers, and D7's audition on real sticks).

> **Update 2026-12-16:** **D1 and D2 landed with UI slice C** (commits `c7bb0d5`/`338e02e`, panel-
> verified on `1E8C0D83`) — the sections below keep their 2026-12-14 findings as written, each with
> its landing note. Remaining in this paper: **D7**
> (kit audition — partly answered by the Setlist re-arm and the pattern-on-SELECT call; the KIT-row
> one-shot is still unbuilt). The scan-fact paragraphs also speak of "THE RIFF lens", retired the
> same day by slice A of the same grammar pass.)

## D1 — The Bluetooth scan ends when the screen does

**LANDED 2026-12-16 (UI slice C).** The fix took the invariant shape rather than the per-exit
shape: `input()` ends `ui.looking` every frame it finds the cursor off the BLUETOOTH row or the
page off SETTINGS (one condition, every exit covered — SELECT, GLO, HOME, EDIT, the dial, SEQ),
the ALGO picker branch is separately scoped to the row as belt to the braces, and a connect in
flight rides on — `btdev_page(0)` stops the looking only, the link is the platform's. Tested by a
new `look` host expect (look, leave, gone; return, clean) and on the unit: `HOME` + `ALGO` with a
scan just abandoned said `PAGE OSCILLATORS` — the dial, unfettered for the first time. The
finding below stays as written on 2026-12-14; it describes the code that shipped until then.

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

**LANDED 2026-12-16 (UI slice C).** The rows joined as `SWING` (0–11) and `GATE` (1–11, the
clock's floor) between FILTER and CLEAR RIFF — the page went twelve deep, which is what forced
the window (eight visible, cursor-centred, tick column for position; ink for the panel to judge).
The record wiring went in as decided below: `settings_apply` loads the two SPN4 bytes, `SAVE`
copies them back, the `swing`/`gate` script words now dirty the record like `kit`/`drums` do, and
a set→save→reboot→read round-trip proves it (plus the defaults boot `0/6` through the paid reset).
Host 370→414 with these lines. What remains of this paper: D7.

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

**Landed 2026-12-20:** both `else` branches and the now-unused `BTN_NAME` / `ENC_NAME` tables are
gone. Host suite 576 green, screens green, device `D6F844ED`: image 286556 B (−256), RAM and pool
unchanged.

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
the before/after at the ship worst case (six voice + gallop + arena at 11), which writes PLAN's
Top-risk bullet and closes the gate's story. No behavior tests needed — the skip is invisible or it
breaks the null, and the null is scripted.

**Landed 2026-12-20.** The skip is the write's, not just the read's: while a stage is shut it touches
no ring and does not advance its pointer (chorus and delay; the stones already idled), and the wet
sum adds each stage only when it is open. The "rings correct" clause is met by leaving them alone:
the gate's flush zeroed them and nothing writes while shut, so opening a dial reads new audio and
the wet swells in over one ring. Host null/passthrough green (576 assertions); `engbench` has the
six-voice per-stage rows (its deltas are noise on a Mac). Device `66EAE39B`: image 286812 B,
`.ram_text` 16552, `.data+.bss` 81204 unchanged, pool unchanged. **The unit's readout (installed
`66EAE39B`, the hand on the panel): 34–52 %, mostly in the 30s** at the ship worst case — the gate's
<65 % target met with room, and the gate's story closed.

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

## D7 — The kit rows should answer by ear (found from play, 2026-12-14)

The question that found it: "DRUMS: NONE, KIT: turn it — should I hear a difference?" No — and the
code says why: a kit is the numbers a strike wears, and with DRUMS NONE (and the clock off, and no
ch10 on a cable) **nothing ever strikes**. The KIT row — and DRUMS, which can't be heard either while
PLAY stays untucked — are settings with no audition: the panel moves the word, the reader speaks it,
and the ear learns nothing. Under a GOES-TO-11 guitar wall the between-kit deltas are subtle enough
that a player who never hears them alone will conclude the row is broken.

**The fix (proposed for D's build):** turning the **KIT** row strikes a one-shot audition — kick,
snare, hat, through the engine's existing slot path (the host's `drum NAME [vel]` mechanism, given a
device-side trigger: the UI asks, the next render block fires, the render never waits). Turning
**DRUMS** could strike its pattern's first bar the same way — decide at build; the kit strike is the
one that answers the question as asked. One second of sticks, on any screen, grid dead or alive.

**Tests:** host `expect` on the strike count after a KIT turn with the clock stopped (`seqbeats`
+3-ish, exact number decided with the one-shot's shape); the audition must NOT write a grid step or
arm the recorder; glove, settings page, and the lens all survive it (it's a sound, not a paint).

**Landed 2026-12-20 (second attempt).** The first try (2026-12-19, from play) fired three lanes at once, then all eight from the render, and was pulled the same day: on the unit it sounded like mush. The figure is now **about a second of backbeat, one hit at a time, 140 ms apart** (kick, hat, snare, hat ×2) through `eng_drum`; the UI leaves one word (`aud_req`), the render owns the position, and a turn while it plays queues one replay at the end so the face you settle on is heard whole. No grid step, no recorder, no MIDI out. **DRUMS gets no audition** (decided at build): the kit strike is the one that answers the question, and a pattern turn already plays nothing until PLAY.
Host **580 assertions green** (the envelopes open on the turn, close after, no recorder, no ch10 out); screens green; device `A870575D`: image 286844 B, `.ram_text` 16552, `.data+.bss` 81220, pool unchanged. **Installed with the user's word and passed by the hand** ("pass") on the 140 ms figure.

## Verification (whole slice)

Host suite green (312 as of slice A's landing; D1 was budgeted ~6, D2 ~12 — the pair landed
inside UI slice C and took the suite to 414, spending the rest on the window's rows and proofs;
D7's few `seqbeats` counts and D4's nulls still ride ahead), screens green
with the re-shoots, `riff_test` 60 untouched, engbench reports the cut; device build reports size
and RAM; one hardware session (user's word for the install, as always): scan leak dead — answered
2026-12-16 on the unit (row value `BLUETOOTH ON` after leaving a live scan; `PAGE OSCILLATORS`
under ALGO with the scan abandoned), rows
walkable on the real knob — same session, and the D4 numbers read off the header — those numbers
are what still closes this paper.

## Non-goals

- APP_PARAMS (the companion sliders) — E's candidate, and it should ride the *shipped* map, not a
  moving one.
- Anything the crate wants (R8), anything the emulator page wants (R7).
