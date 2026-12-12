# Spinal Synth — build plan

Custom firmware for the M-VAVE FM-1: a heavy-metal / synth-metal riff machine that goes to 11.
Phase 0 is done (clean fm1-base fork, template renamed and building). Everything below is app-level work in `spinal-synth/`.

## Settled decisions (2026-12-09)

1. **Look — DECIDED 2026-12-09 (supersedes the earlier amber/crimson/cyan choice)**: strict **1-bit black-and-white pixel art**, to the references now in `spinal-synth/docs/img/references/`: `candle-meter-11.jpeg` (a vertical scale 0–9 with stacked numerals, the bar filling a burning candle — the home screen's level/macro meter, the flame marking the 10/11 territory above the numerals), `drums-tombstone.jpeg` (the drum kit with a tombstone beside it — the drums/sequencer screen, a tombstone per buried patch) and `logo-spinal-synth.jpeg` (the thrash logo: spiked letters, sparkle accents, dithered perspective extrusion — the boot splash and the site's front mark). One red accent is allowed, only in the past-11 moment ("ONE LOUDER" flash) — a nod to the base README's original line. SMELL THE GLOVE becomes the inverted mode (white-on-black flips to black-on-white: *none more bright*). Replaces: chicken-head dial, VU needle, amber glow palette.
   - Logo practicalities: the reference is 896×1200 and far too dense for a 240×240 panel — it gets redrawn, not downscaled, as a compact 1-bit mark (two stacked words, spikes, three sparkles, flat extrusion hint) that keeps the silhouette; `APP_SPLASH_RGB` in app.h is white (the Stonehenge splash shipped), with the red reserved for the past-11 flash.
2. **Scales**: six — minor pentatonic, natural minor, Phrygian dominant, harmonic minor, Dorian, blues. Key lock across all 27 keys.
3. **Live first**: the 27-key split (low keys = one-finger power chords, high keys = lead) + palm-mute and pinch-harmonic toggles ship before the sequencer.
4. **Engine — "Full Tap"**: the FM heritage is retired as the sound source. All patches come from the new PolyBLEP + tube-drive + ZDF-filter engine; FM survives only as one waveform inside OSC1 ("Metallic FM"). The template's FM voice and its ALGO-encoder behavior are dropped; EN_ALGO is remapped by the R4 UI.

## Core concept

- **Sound**: massive dual-oscillator analog growl, tube-amp saturation, shredded FM leads, stadium bass, arena reverb. 6-voice polyphony + a 3-voice "BIG BOTTOM" Super-Unison mono/legato path with glide.
- **UI**: every major macro reads **0.0–11.0**, shown as the **candle meter** (the reference art: stacked numerals, the bar is the candle, flame above at 10/11); 5 pages on encoders EN_K1–K4, all in 1-bit black-and-white pixel art; past-11 triggers screen shake, the one red accent, extra saturation + stereo width, and all chassis LEDs.
- **Signature features**: SMELL THE GLOVE blackout (SHIFT+K4), SPONTANEOUS COMBUSTION mutate (SHIFT+K1), built-in 64-step riff sequencer with power-chord mode, palm-mute gate and ratchets, scale lock, 64 factory patches ("The Setlist").

## The signal path (per voice)

1. **OSC1 "NIGEL"** — PolyBLEP: saw, square/PWM, sync-sweep lead, metallic FM; continuous wave-shape morph.
2. **OSC2 "DAVID"** — ±24 semitones + fine cents detune; cross-mod / ring-mod toggle.
3. **SUB "DEREK" (BIG BOTTOM)** — −1 / −2 octave square/triangle with independent drive.
4. **Tube drive** — asymmetric tanh / soft-clip pre-amp, before the filter.
5. **Filter** — switchable 4-pole ZDF transistor ladder LP + 2-pole BP/HP, self-oscillating resonance.
6. **Envelopes** — Env1 (amp), Env2 (filter/pitch), snappy exponential ADSR; "Exploding Drummer" velocity→noise-burst transient.
7. **LFOs** — LFO1 tempo-synced (vibrato / wah / S&H); LFO2 audio-rate growl FM to 400 Hz.
8. **Master FX "STONEHENGE"** — 80s stereo chorus, ping-pong tape delay (feedback high-cut), hall/shimmer reverb, brickwall limiter.
9. **The 11 stage** — past 10.0: extra harmonic saturation + stereo widening; master volume to 11 rides `APP_GAIN` / `plat_master` (0–4096).

## Encoder map (5 pages)

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1. AMP STACK (HOME) | CRUNCH (cutoff + tube drive) | SUSTAIN (resonance + env decay) | SHRED (unison detune + FM/sync) | VOLUME (0–11) (master drive + arena FX) |
| 2. OSCILLATORS | Osc 1 shape | Osc 2 pitch / detune | Cross-mod / sync | Big Bottom (sub mix) |
| 3. FILTER & DRIVE | Cutoff (0–11) | Resonance (0–11) | Env 2 depth | Tube overdrive |
| 4. ENV & LFO | Attack | Decay / release | LFO rate | Vibrato / wah depth |
| 5. RIFF & FX | Riff tempo / swing | Gate / ratchet | Arena delay | Stonehenge reverb |

## Milestones

_R1 done (2026-12-09, host tests green, device builds — the CPU gate got its hardware run at last 2026-12-11, see Top risk: failed as written, mitigation ladder there).
R2 done (2026-12-09, host tests green incl. bounded self-oscillation; K1–K4 placeholder macros live).
R3 done (2026-12-09, host tests green: FX-zero passthrough exact, bounded wall at 11, pool 254040/344064;
EDIT-held FX page is a placeholder for R4's RIFF & FX page; FX tap tempo at 140 bpm until R5 owns it)._

### R1 — Voice engine skeleton ✅
- Static voice allocator: 6 poly + 3-voice Big Bottom unison/legato mono with exponential glide.
- OSC1/OSC2/SUB per the signal path above; PolyBLEP, morphing, ring/cross-mod.
- Q15/Q31 fixed point throughout; pre-allocated LUTs (`sin_lut`, `tanh_lut`); zero malloc in the audio callback.
- **Gate: this milestone ends in a real CPU measurement** (`plat_cpu_pct`), target < 65% at full polyphony *before* FX. Fallbacks if exceeded: unison to 2 voices, 2-pole-only mode, cheaper osc morphing.
- Verify: host sim 440 Hz sweep, waveform dump tests in `spinal-synth/tests/basic.txt`.

### R2 — Filter, drive, envelopes, LFOs ✅
- Asymmetric tanh tube pre-clip; 4-pole ZDF ladder LP + 2-pole BP/HP, self-oscillating.
- Env1/Env2 exponential ADSR + velocity noise-burst transient; LFO1 (tempo) + LFO2 (audio-rate).
- Verify: step-response and sweep tests; re-check the CPU budget.

### R3 — Arena FX + the 11 stage
- Chorus, ping-pong delay, Stonehenge reverb, brickwall limiter (Q23 output never hard-clips).
- The 10.0→11.0 saturation/widening boost; master-to-11 on the physical pot.
- Verify: null test (FX at minimum = passthrough); limiter behavior on hot input.

### R4 — Candle UI + live riff features — ✅ (host 2026-12-09; the candle sprite 2026-12-10)
- Done procedurally: macro pages 1–5 on K1–K4 (EDIT walks, HOME returns), candle meter with two-frame flame, red past ten, screen shake (past-11 + combustion), SMELL THE GLOVE invert (GLO), COMBUSTION (LFO), filter mode (SEQ), scale lock (SEL) + modes (ENV) + key (SELECT), power chords, palm-mute gate, pinch squeal, VOLUME trim under the pot. Settings SPN2; splash white.
- Sprites: the Stonehenge boot splash SHIPPED (art/splash-stone.png → art/png2splash.py → splash.h, held 2 s at boot). The candle is now a sprite too: art/candle.aseprite (wax + wick on one linked cel, two flame frames, tag "flicker") → three layer PNGs → art/png2candle.py → candle.h; the wax is one 1-bit mask tinted per row by the level, the numerals 0–9 are stacked in the mask, and the flame's two frames are drawn above nine. app.h now sets APP_CANVAS_PX to 240×152: gfx.c's 144-row default was silently clipping the body band's foot.
- **Past eleven: the stones come down** (2026-12-10, references `docs/img/references/past11-*.jpeg`). MASTER crossing 10.0 on the house scale fires a full-width modal over the body band: the roadie and his exclamation, the lintel coming loose, the collapse, the dust. The four poses are the references themselves — art/jpg2past11.py crops each to one shared camera (0,140..1024,790, the band's own aspect), area-reduces it to 240 x 152, thresholds it and drops the lonely cells JPEG leaves → past11.h (18 KB). Dwell 300/170/90/420 ms = 980 ms, the header captioned ONE LOUDER. Strict black-and-white — no red inside the modal (the meter, the "11" and VOL keep the only red). It fires once and only rearms when the pot drops back below 9.5, so riding eleven shakes the dust instead of replaying the gag; the keys band stays live and audio never stops. Host tests: `expect modal` / `expect modalf` and shots `past11-1..4.png`. (A hand-redrawn 72 x 51 take of the same four poses survives as art/past11.aseprite + its PNGs; it cost 1/10th the flash and lost the cracks, the dust and the exclamation, so the conversion won.)
- Live play: 6-mode scale lock across 27 keys, low-key power chords, high-key lead, palm-mute + pinch-harmonic toggles.
- Verify: scripted host-sim tests for every macro mapping and scale membership (27 keys × 6 modes); `tests/screens.txt` for the pages.

### R5 — Riff sequencer — in progress (grid, clock and kit 2026-12-10)
- **Done: the grid and its grammar.** `spinal-synth/riff.h` — 64 steps of {pitch, art} (128 bytes), the text the firmware, `tools/track.py` and the record pages all share: positional one token per step, `.` rest / `1`..`7` degree / `C4` `F#3` `Bb2` absolute, articulation `r2 r3 r4` ratchet, `m` palm mute, `^` tie, `>` accent, written canonical so any way of typing a riff is one text; a rest carries none. Drums are named auto patterns (`DRUMS GALLOP`), not a per-step lane. Tests: `spinal-synth/tests/riff_test.c` (60 checks, standalone: `cc -O2 -Wall -Wextra -I spinal-synth -o /tmp/riff_test spinal-synth/tests/riff_test.c`) and the simulator (`riff TEXT` / `riff_eq TEXT`, `expect riff_bad|riff_len|riff_match|riff_stepN|riff_ratN`).
- **Done: the clock and the kit.** The grid walks itself **inside `app_render`**: the block is rendered in runs that end on each step edge, so a hit lands on its sample rather than its block; swing shifts the `e`/`a` inside the pair and leaves a bar exactly sixteen sixteenths long; the gate is a length; `r2..r4` divide the step evenly; `m` chokes to a fifth of it; `^` reads forward, so the let-go is scheduled when the note is struck (asked at its own edge, the envelope would already be gone). Degrees come from the lock — tonic, mode, OCT's octave, climbing to a tenth — so the grid cannot play a wrong note either. PLAY starts and stops it, `app_panic` stops it, and the band's foot carries a sixteen-tick bar cursor. `dsp/engine.c` grew the kit: swept-sine kick (132→44 Hz), banded noise over an 188 Hz shell for the snare, crossed-noise hat — no samples, no tables, summed into the stack **before** the arena so the drums are in the room with the guitars. Struck alone at full velocity: kick −16.6, snare −19.8, hat −26.3 dBFS; a bar of gallop by itself peaks −12.3.
- **Decided 2026-12-10, live recording and the kit** — full working paper: `spinal-synth/docs/plan-drafts/R5-RECORD.md`. In short: **REC punches in over the rolling grid** (no count-in; a strike replaces only the step it lands in; held REC clears the bar), and the grammar's four articulations are captured from the hand — degree from where the note falls, `r2`/`r3` from how many strikes land inside one step, `m` from the ~90 ms pick gate, `^` from a key still down at the next step, `>` from velocity. **The kit goes to eight synthesized lanes on the GM key map** (kick, snare, clap, tom, closed/open hat, ride, crash) with a `KIT` name for character (ANALOG, PUNK, BLAST, DISCO) — Felucca's *concept* only, never their sample pack, whose two licence statements contradict each other. **GLO becomes a global settings page** (colour, Bluetooth, tempo/tap, kit, clear) and the SMELL THE GLOVE invert moves onto it as a line; **SPN3** puts the grid in the settings record and lets the saved settings reset once. Slice C waits on the still-unmeasured CPU gate.
- **Done: the recorder (slice B, 2026-12-11).** REC in, the grid rolls from the top, every strike replaces only the step it lands in; the grammar's four articulations come off the hand — degree by inverting `seq_note_of` (absolute `C4` when the lock is off), `r2`/`r3`/`r4` by counting strikes that land in one step, `m` by the ~90 ms release window (the same one the palm gate uses) or the FX toggle at the strike, `^` by a tie watcher that runs at the step edge **before** the clock reads the step (written after, it was always one step late — found by the tests), `>` at velocity ≥ 110. One writer (`rec_strike`) hooked at the top of `key_strike` and in `midi_in`, so an external controller records onto the grid for free and a power chord's fifth never double-records. Held-REC's clear is `rec_clear` (the button arrives with slice E's swap; until then the script drives it: `rec on|off|clear`, `riff_now` dumps the take as text). The REC LED lights while armed. **The CPU gate finally has its readout:** hold EDIT and the header shows `plat_cpu_pct()` (+xruns) — scripted as `expect cpu`, the real numbers need one hardware session. Tests: the recorder section punches five scripted takes at 80 bpm (187.5 ms sixteenths: `1m 1r2m 1 1^ 1^ 6>` in one pass round-trips to canonical text, punch-in spares the other 63 steps, REC-out freezes the grid, a cleared grid still records — `seq_here` lies when nothing has struck, so the recorder computes its step from the position itself). Host suite green: 169 assertions, 40522 ms simulated; `riff_test` 60 checks untouched (no grammar change); screens green (`screen-rec.png`). Device image 268800 B (+1408), RAM .data+.bss 78900 of 98304, pool 257880 of 344064 unchanged; emulator 94746 B wasm. Working paper: `docs/plan-drafts/R5-B-RECORDER.md`.
- Still in R5: the lanes and names (C, after the gate — the readout to take it is now in), SPN3 (D), the settings page with REC/GLO swapped and the manual rewritten in the same pass (E), the grid's own screen (the kit and its tombstone from `drums-tombstone.jpeg`, the cursor as the beat), and MIDI out of what the grid plays (R8 wants ch. 1 lead, ch. 10 drums).
- **Design constraint (for R8): satisfied** — the step grid round-trips to the text grammar (`riff.h`), and `docs/RECORDS.md` states the grammar as decided rather than sketched.
- Verify (what runs now): `tests/basic.txt`'s sequencer section forces 155 bpm first, so a sixteenth is exactly 96.8 ms and the counts are arithmetic — 1 hit at the press, 3 by 200 ms, 17 by 1600 ms, bar 2; one bar per kit pattern (gallop 10 sixteenths played, punk 8, d-beat 5, plus the wrap); 4 hits from one `1r4` step, 1 from a tied chain; swing leaving the count alone; and four WAV peak floors (kit over rests, then kick, snare and hat each struck on its own). Host suite green: 40522 ms simulated, 169 assertions, render ~1% of the host's real time; recorder takes see the bullet above.
- Size: device image 267392 B (+3180 for the clock and the kit), RAM .data+.bss 78228 of 98304, pool unchanged at 257880 of 344064; emulator 93259 B wasm.

### R6 — Patches, persistence, MIDI, ship
- Patch store objects alongside OBJ_SETTINGS/OBJ_PANEL/OBJ_BLE in `APP_STORE_MAP` (check flash offsets 0xFC000/0xDC000/0xDE000 for room); CRC32 per patch; 64 factory patches compiled in as seed data ("The Setlist": Goes To 11, Big Bottom, Stonehenge 18", Sex Farm Funk, Lick My Love Pump, Exploding Drummer, Hello Cleveland!, None More Black, …).
- USB / TRS / BLE MIDI CC maps (the base already has the transports; only the maps are new).
- Rewrite `spinal-synth/docs/MANUAL.md`, `site/landing.md`, `words.tsv`; device build → `SPINAL.fwsc`, install, hardware pass on a real FM-1.

### R7 — The play page (added 2026-12-09; references: the Felucca rainbow try-page, CoralFlower's play) — ✅ first pass
- The emulator page themed for the app in the fork's own `web/emu/index.html` (the theme block is marked fork-local): Departure Mono (SIL OFL 1.1 — full woff2, its licence file, FROM.txt sha256 provenance, LICENSING.md row) on the panel SVG and the page; none-more-black tokens with **red as the only accent** (Switch-on gate, lit buttons, focus rings); the LCD in a red-glow frame; a visible keyboard-hint strip for the shortcuts the page already had; a credit footer. Verified in the browser: font loads, the panel goes live (the lock flag lights SEL red), 1% of the computer's time.
- To serve: `python3 -m http.server 8123 -d spinal-synth/build`, then `http://127.0.0.1:8123/emu/` — `build/`, not `build/emu/`, or `../fonts` misses.
- Later inside R7: a pixel favicon (the flame), the thrash logo as the page's header mark (drafts kept: `art/splash-type.*`, `art/splash-base.*`), and the site landing page in the same language.

### R8 — The Bootleg Crate (records) — planned, after R6
- A record is a playable pattern: a tune (64 steps), the band (macro positions, scale lock, tempo/swing) and a 1-bit cover, in one small file. Crate in flash, **PLAY puts the needle down**, a tombstone per buried slot, store/maker web pages over Web MIDI, `tools/track.py` / `tools/crate.py`.
- **Clean-room rule:** fm1-lofm (the inspiration) is GPL-3.0-only — concepts and their README only, never their code; our format is our own (`.spn`). LICENSING.md discipline.
- Pulled forward: **R5** must make the step grid round-trip to text; **R6** measures the crate budget (4 KB/8 KB envelopes; data windows vs the `resources =` partition).
- Full spec: `spinal-synth/docs/RECORDS.md`.

## Platform constraints (verified — the app must live inside these)

- All hardware access goes through `plat.h` (fm1-base). No direct register work in the app; no new HAL.
- Audio: stereo frames of two `int32_t` Q23 samples; physical rate ≈ 44,117.6 Hz (nominal 44.1 k family; 48 kHz is not supported); `APP_BLOCK` = 256 frames (~5.8 ms).
- **DSP is single-precision float, not fixed point** (corrected 2026-12-09): the FM-1's FPU is float-only (`-mfprev1`) and `include/fastmath.h` IS the maths library — `fm_sinf`, `fm_tanhf`, `fm_exp2f`, `fm_sin_turns`, no libm. Host and device compute the same samples (host builds with `-ffp-contract=off`). No LUTs, no `int64` arithmetic in the audio path — the crash trap below is avoided by construction.
- Heavy app DSP goes in its own unit at -O2: fm1.toml `o2 = ["dsp/engine.c"]` (the unity build keeps app.c at -Os).
- Controls: 27 keys with velocity + pressure (`APP_TOUCH`), ~14 buttons, 7 encoders (`EN_SELECT, EN_ALGO, EN_PRESET, EN_K1..K4` — the first three belong to base screens), MASTER pot 0–4096.
- Display: 240×240 ST7789, RGB565, via base `gfx`/`lcd`; UI renders in low-priority context, dirty rects, never starving audio.
- **AC79 pi32v2 64-bit-multiply crash** (bsp/docs/CPU.md): inline `int64` multiplies near 16-bit loads corrupt registers; helpers must be `noinline`. Float signal paths never hit this — one more reason the engine is float.
- Second core exists (`plat_cpu2_*`, docs/SECOND-CORE.md) but is experimental — not in scope unless R1's gate fails hard.

## Top risk

CPU headroom: 12 voice-paths × (2 PolyBLEP + sub + 4-pole ZDF + tanh) + master FX on one 360 MHz pi32v2, with the `noinline` workaround tax. R1's measurement gate decides before R2–R3 commit to full depth.

- **Measured at last (2026-12-11, build FE752490, the EDIT-held header readout slice B shipped).** The unit starts under m-bootloader at 320 MHz (`clock boot sys 02`) and fm1-base's start fixes it to the stock 360 (`fix 1`, read back stock). Whole-number readings from the panel: idle (no voices, arena zeroed) **15 %**; one RIFF voice **27 %** — so ≈ **12 % a voice**, linear (six voices **86 %**); one BOTTOM key (3-voice unison + glide) **≈ 51 %**; the ship worst case (six voices + gallop grid + chorus/delay/reverb at 11) **78–90 %** with no `X` (no dropped blocks seen). The gate as written (< 65 % at full polyphony *before* FX) was **failed by ~21 points** — but the arena measures nearly free on top, the voice paths own the budget.
- **Cut 1 (same day): the arena's silence gate** (`arena_tail`, 2.5 s flush, rings provably zeroed before it closes, bit-exact while open) **and control-rate filter coefficients** (the per-voice `exp2f`+`sin_pi` cutoff now re-aims every 16 samples, like the chorus sweep and the wah, which were doing four more `sin_turns` a sample for sub-1 Hz and tempo-rate LFOs). Panel after: idle **6 %**, one voice **25 %**, six voices **67 %**. Host suite green throughout (the null and passthrough tests run inside the gate); `tests/engbench.c` is the host-side bench of the same split. The readout's digits clipped the header band at y 17; fixed to ride the wave row — confirmed clean on the panel.
- **Cut 2 probes (same day): cpu_clock = 396 and the render moved to RAM** (`PLAT_RAM_CODE` on `eng_render`, 8004 B of .app_ram, build-verified RAM-calls-only, called through `PLAT_FAR`; fastmath forced `always_inline` for the TU; the header gained a `@NNN` clock readback from the PLL registers). Six voices measured **67 at 360+XIP, 67 at 396+XIP, 66 at 396+RAM** — dead to the clock AND to code placement, which is the signature of **data-fetch stalls, not maths or instruction fetch**: the data cache is 32 KB and the arena's rings are ~139 KB, so every live sample misses while the arena runs. Verdict: **revert cpu_clock to 360** (no measured gain for the risk; JieLi's own note says not for mass production); keep the RAM render (idle 6→5 and it is off the flash bus entirely); the ship number live at 396 was **52–71** (six voices + gallop + arena 11), never an `X`. Next cut, in the gate's own shape: **per-stage param-zero skips** in the arena (chorus/delay/reverb idle traffic while a take rolls, ~9–10 points) — which makes the <65 before-FX reading honest at ~57. The second core stays parked: not a hard fail anymore.
