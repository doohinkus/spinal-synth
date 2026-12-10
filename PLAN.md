# Spinal Synth — build plan

Custom firmware for the M-VAVE FM-1: a heavy-metal / synth-metal riff machine that goes to 11.
Phase 0 is done (clean fm1-base fork, template renamed and building). Everything below is app-level work in `spinal-synth/`.

## Settled decisions (2026-12-09)

1. **Look**: Marshall-stack glow palette — warm amber/gold up to 10.0, crimson + electric-cyan past 11 ("One Louder"). "SMELL THE GLOVE" is a toggleable black-on-dark-gray stealth theme. This replaces the earlier strict black-and-white-with-one-red idea.
2. **Scales**: six — minor pentatonic, natural minor, Phrygian dominant, harmonic minor, Dorian, blues. Key lock across all 27 keys.
3. **Live first**: the 27-key split (low keys = one-finger power chords, high keys = lead) + palm-mute and pinch-harmonic toggles ship before the sequencer.
4. **Engine — "Full Tap"**: the FM heritage is retired as the sound source. All patches come from the new PolyBLEP + tube-drive + ZDF-filter engine; FM survives only as one waveform inside OSC1 ("Metallic FM"). The template's FM voice and its ALGO-encoder behavior are dropped; EN_ALGO is remapped by the R4 UI.

## Core concept

- **Sound**: massive dual-oscillator analog growl, tube-amp saturation, shredded FM leads, stadium bass, arena reverb. 6-voice polyphony + a 3-voice "BIG BOTTOM" Super-Unison mono/legato path with glide.
- **UI**: every major macro reads **0.0–11.0**; 5 pages on encoders EN_K1–K4; giant chicken-head amp dial + VU needle on the home screen; past-11 triggers screen shake, color flip, extra saturation + stereo width, and all chassis LEDs.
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

_R1 done (2026-12-09, host tests green, device builds — the CPU gate still needs a hardware run).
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

### R4 — Amp Stack UI + live riff features
- Home: chicken-head dial + VU needle, 30 FPS, dirty rects; amber→crimson past-11 animation, screen shake, LEDs (`plat_leds`).
- The 5-page EN_K1–K4 mapping above; SMELL THE GLOVE (SHIFT+K4); SPONTANEOUS COMBUSTION (SHIFT+K1).
- Live play: 6-mode scale lock across 27 keys, low-key power chords, high-key lead, palm-mute + pinch-harmonic toggles.
- Verify: scripted host-sim tests for every macro mapping and scale membership (27 keys × 6 modes); `tests/screens.txt` for the pages.

### R5 — Riff sequencer
- 64 steps; 1-finger power-chord mode; per-step palm-mute gate; ratchets for gallop/d-beat; tempo / swing / gate; auto drum patterns follow tempo.
- Verify: step-grid tests, deterministic tempo changes in the host sim.

### R6 — Patches, persistence, MIDI, ship
- Patch store objects alongside OBJ_SETTINGS/OBJ_PANEL/OBJ_BLE in `APP_STORE_MAP` (check flash offsets 0xFC000/0xDC000/0xDE000 for room); CRC32 per patch; 64 factory patches compiled in as seed data ("The Setlist": Goes To 11, Big Bottom, Stonehenge 18", Sex Farm Funk, Lick My Love Pump, Exploding Drummer, Hello Cleveland!, None More Black, …).
- USB / TRS / BLE MIDI CC maps (the base already has the transports; only the maps are new).
- Rewrite `spinal-synth/docs/MANUAL.md`, `site/landing.md`, `words.tsv`; device build → `SPINAL.fwsc`, install, hardware pass on a real FM-1.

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
