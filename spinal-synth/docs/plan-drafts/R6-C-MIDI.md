# R6 slice C — MIDI maps + the grid's MIDI out

Working paper, 2026-12-14. Parent: `PLAN.md` R6 ("USB / TRS / BLE MIDI CC maps — the base already
has the transports; only the maps are new"), plus the item carried out of R5 ("MIDI out of what the
grid plays — ch. 1 lead, ch. 10 drums; the lane numbers are now the ones to send").

## Landed 2026-12-20 (annotations against the paper as written)

- Both open questions answered as proposed: **CC in is omni** (channel 10 excluded), and drums send
  **no note-offs**.
- The sweep ring is **24 words**, not 20: a sweep is exactly 20 and a head/tail ring needs one slot
  kept empty (the first test caught the 20th CC dropped).
- `eng_drum_note(lane)` is the input map's inverse, in `dsp/engine.c` beside `eng_drum_gm`.

## What this slice is

Three maps, none of which need a new transport: **CC in** turns knobs from a controller, **CC out**
tells the controller where the knobs are, and **the kit goes out** on channel 10 so a rolling grid
drives a DAW or a module. The lead's out already exists — verified below.

## Facts the code gave us (verified 2026-12-14)

- **TRS has no MIDI out.** `plat.h`: `plat_midi_in_from` returns 0 for "the TRS jack, which has no
  out". So TRS is an *input* in these maps only; out is `TO_USB | TO_BLE` (and `TO_BLE_HOST` /
  `TO_BLE_DEV` split exists for when it matters). PLAN's "USB / TRS / BLE CC maps" line reads:
  maps *reachable from* all three, out over two.
- **Grid lead notes already go out**: `seq_edge` calls `midi_note_on` and `seq_hush`/`seq_off`
  their `midi_note_off`, beside the voices' own — "MIDI out plays the chord in full, so the band
  follows" was built in R5. What the grid does **not** send: the kit (`seq_kit` calls `eng_drum`
  only). R5's remaining line is nearly closed already.
- **CC in arrives and dies**: `midi_in` (audio interrupt) branches on 0x90/0x80 only; a 0xB0 is
  counted for the footer readout and ignored. Notes are **omni** (any channel plays; channel 10,
  index 9, strikes the kit through `eng_drum_gm`, never a voice, never a grid step).
- **Out queue reality**: `plat_midi_send` works from the render; goes out at the next 2 kHz tick;
  **8 waiting slots, drops past that** (`plat_midi_out_room` asks). A 20-CC burst in one instant
  would drop — a sweep must be paced, one or two per frame from the UI side.
- **Lane → GM numbers exist** as `eng_drum_gm`'s inverse domain: kick 36, snare 38, clap 39, tom 45,
  closed hat 42, open 46, ride 51, crash 49 (slice C of R5, tests included). The velocities
  `seq_kit` already computes (94 light / DRUM_V full, hat 64 tap / 90 strike) are ready to send.
- **The host already proves it all**: script word `midi [PORT] B0 B1 B2` injects (USB/BLE/BLE-DEV/
  TRS), `expect midi_out N` counts what goes out, and `usbh` mode plays a connected device. No
  harness work needed.
- The **companion parameter service** (`APP_PARAMS`: describe/get/set/notify) exists in the platform
  and is the *computer-page* channel for the same twenty values; this slice's CC map is the
  *instrument* channel. They should agree — see Non-goals.

## CC in — the twenty macros, at CC 20..39

Page-major, matching the screen: page 1's `CRUNCH SUSTAIN SHRED VOLUME` are CC 20 21 22 23, page 2
`SHAPE DETUNE XMOD BIG BOTTOM` 24..27, and so on to page 5's `TEMPO CHORUS DELAY REVERB` 36..39.

- Values: 0..127 scaled to 0..11 (`(v * 11 + 63) / 127`), clamped — the same numbers the knob
  owns. `midi_in` sets `mp[page][slot]`, calls `apply_macro`, and marks a UI redraw (the bar moves
  where the page is showing it). The footer's `MIDI IN` readout already proves arrival.
- **Channel: omni, like notes** (proposed; see Open questions). A CC from any channel turns the
  macro — the FM-1's keys play omni today, and the metal player's board has one cable and one
  keyboard. A fixed channel is a settings row the debts slice (D) could add cheaply if omni
  misbehaves on stage.
- **No fight with the hand**: a CC lands exactly as a detent would (both end in `apply_macro`);
  last-write-wins, no takeover logic — the knobs are absolute values, 0..11 apart, on both sides.
- TEMPO as CC 36 rides the same `bpm = 80 + 15·p` line as the knob (40..240 clamp lives above it).
- **What CC in does NOT do**: no Program Change (patch select stays the row's; the Setlist is
  Spinal's own 72, not GM's 128), no pitch bend (the engine glides on its own), no clock sync
  (Non-goals), no learn (below).

## CC out — the controller keeps up

- **A hand turn sends its own CC**: the four macro knobs' detents, the PATCH row's load (sends the
  full 20, paced), COMBUSTION (sends 20, paced), PRESET and slice B's user loads (same sweep).
  Sent on channel **1** (`0xB0`), `TO_USB | TO_BLE` — the house convention the notes already use
  (lead is ch. 1; drums are ch. 10 = index 9).
- **Sweep pacing**: a small ring in the UI context (main loop / `app_frame`), at most two CCs per
  frame — 20 messages clear in ~330 ms and never touch the render. A single-turn send goes at once
  (there is room).
- **No tap-tempo piggyback on any CC.** A clever CC-double-tap was considered and refused: it is
  invisible on the panel and unprintable in the manual. Tap tempo stays the panel's own (PLAY on
  the TEMPO row). Recorded here so nobody re-adds it.

## The kit out — channel 10, from `seq_kit`

- Each lane the pattern strikes: `plat_midi_send(0x09 | 0x99<<8 | gm<<16 | vel<<24, TO_USB |
  TO_BLE)` — the exact packet shape `midi_in` reads back (round-trip is a test, below), GM number
  from a new `eng_drum_gm_out(lane)` — the inverse of the existing map, one 8-byte table.
- **Note-offs for drums: not sent** — the same truth the input runs on ("drums fall on their own"),
  and it keeps the queue for the grid's real traffic. If a specific DAW misbehaves on the unit
  pass, a fixed 100 ms off via the ring is the known fix, not a design change. (Open question.)
- Live-hand strikes go too: `key_strike`'s palm-mute and the squeal already send lead; the kit only
  moves from the grid and from incoming ch10 today — an on-demand kit (pad-mode) stays out of
  scope.

## Patch numbers on the wire (one line, then stop)

`patch` is 72 deep, GM's program map is 128 wide, and the sets are not the same sets. **No Program
Change in or out.** The bank file (slice B) is the patch transfer protocol; a page that wants to
pick patches talks companion, not CC. Stated so R8's crate pages don't "discover" this later.

## MIDI learn — declined for R6

UI.md's §8 line ("MIDI-learn … R6 — not built") gets closed as a **decision, not a debt**: a fixed
map of 20 on 20..39 is stage-ready, debuggable from any device without a procedure, and print-ready
for the manual. A learn mode needs a settings row, a timeout state, and a place in the record —
real R7. The line in UI.md updates with the paper.

## Tests (host first)

- CC in: `midi USB B0 14 7F` (CC 20 = CRUNCH) → `expect mac 0 0 == 11` and the page-1 bar moved
  (`said` none — silent, like a detent? proposed: silent, the footer already counts it); CC 36
  range-checks tempo like the knob; CC on BLE and TRS ports arrive identically; ch10 CC 24 does
  **not** turn XMOD (channel-10 is percussion, nothing else — the rule extended from notes to CCs).
- CC out: `turn K1 1` → `expect midi_out +1` with the byte-checked packet (a new `expect out_b0`
  style check, or read what the existing out-expect exposes); patch load sweeps exactly 20 in
  ≤ 500 ms simulated, none dropped (`plat_midi_out_room` honored).
- Kit out: one gallop bar at 155 bpm counts the known 10 sixteenths **plus 10 ch10 packets** with
  the right GM numbers (the existing pattern counts make the exact expected multiset: kick-heavy,
  hats double, snare on 2 and 4); crash at the loop top sends 49 once per 4 bars; nothing goes out
  for a lane the kit muted.
- Round-trip honesty: two emulators are not needed — feed the unit's own out back as in
  (`midi USB B9 24 64`… ch10 stays percussion) and the grid keeps its promise.
- Screens/words: none expected (no new screen text beyond the footer's already-there `MIDI IN`).

## Non-goals (stated in the paper, so R7/R8 inherit them)

- **MIDI clock in or out**: the grid is the instrument's own heartbeat; following an external clock
  changes `seq_walk`'s timing contract and belongs, if anywhere, with R8's crate pages. Declined
  for R6.
- **TRS out**: the hardware has none.
- **APP_PARAMS table** (the companion page's sliders): desirable, cheap, and it makes CC 20..39
  and the web page say the same numbers — but it is the ship pass's polish, slice E's candidate,
  not this map's job.
- **MIDI learn** (above).

## Open questions (flag before building)

1. **CC in channel: omni or fixed ch1?** Proposed omni (notes are omni today; one-cable stage
   reality). The alternative costs a settings row and a record byte.
2. **Drum note-offs: never (proposed) or a paced 100 ms off?** Decided on the unit with a DAW in
   ten minutes if the first answer misbehaves.
3. **Does a CC that lands while a knob is held (CPU readout, page walk) mean anything special?**
   Proposed: no — `apply_macro` is the single door for both hands.
