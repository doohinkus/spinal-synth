# Plan draft: a 2-operator FM face (R-FM2OP)

Status: **planned 2026-12-19, not started.** Working paper for the "DX7-style sounds"
question; the plan of record is PLAN.md, and this folds into it when the work lands.

## Goal

A second timbre family in the voice: classic 2-operator FM (one modulator into one
carrier), enough for DX-flavoured bells, electric pianos, woody basses and glassy pads,
inside the existing engine, macro pages and record.

Non-goals: a 6-operator DX7 clone (32 algorithms, per-op envelopes) is a different,
milestone-scale project and is **declined for now** on CPU headroom and on the settled
"Full Tap" decision (PLAN.md, settled decisions #4). This paper is the pragmatic middle.

## Why a WAVE face, not a new macro page

The record carries no macros, and `set.wave` is a `uint8_t` that today only accepts 0 and 1.
A fourth face (`FM`, value 3) is therefore **free record-wise**: no growth, no new magic, no
reset. Old records keep their 0/1 bytes and sound exactly as before; only a record saved
while wearing FM would reset on an older firmware (the usual forward-compat cost, same family
as earlier resets). A new macro page would instead grow `patch_t` (20 → 24 slots), shift
every macro index, and touch the page bound: the face is the cheaper home.

## The DSP (per voice, when the FM face is worn)

- **Carrier** = OSC1 (unchanged: the PolyBLEP saw/square morph, `p1`).
- **Modulator** = OSC2's phase, read as a **sine** (the sub's `fm_sin_turns` is already there;
  a saw modulator is not what a DX ear expects), at a **ratio** of the carrier.
- **Ratio** rides `DETUNE`: the existing exponential cents offset becomes a continuous ratio
  (`ratio = 2^(cents/1200)`), so the same knob sweeps from sub-ratio rumble to inharmonic glass.
- **Index** rides `XMOD`: the modulation depth, multiplied by a **fast pluck envelope** so the
  brightness falls like a struck key. Env 2 already is exactly that pluck (5 ms up, ~300 ms
  down) with its depth on REZO: reuse it, so no new envelope state is needed.
- The carrier's phase is bent by `index * sin(2*pi*ratio*phase2)`; the ring-mod blend stays as
  a second color (`XMOD`'s other half), so FM and ring mix as they already do.
- Everything downstream is untouched: tube drive, filter, ADSR, LFO, the kit, the arena.

CPU: one extra `fm_sin_turns` and one multiply-add per voice per sample (the sub already
computes a sine, and the modulator phase already advances). The gate is tight (~57 % before
FX at six voices), so **the first step is a host bench and then a real readout** before any
panel work commits.

## The player's face

- `WAVE` cycles four names: `RIFF`, `BOTTOM`, `LEAD`, `FM` (the row and held FX + PRESET).
- On the FM face: page 2's `XMOD` is the index, `DETUNE` the ratio, `SHAPE` still morphs the
  carrier; page 1's `CRUNCH`, the ENV page and the LFO all keep working. `REZO` scales the
  index pluck.
- The Setlist gets a handful of FM rows once the character is tuned by ear (a bell, an
  e-piano, a bass), re-set in the table only: no record change.

## Verification

- Host: ratio and index by measurement (sidebands present at index > 0, absent at 0; the
  carrier's peak unchanged at index 0 so the face is a strict superset), one `wav` of each
  FM preset, and the poly/unison/lead faces untouched.
- CPU: the host bench first, then the panel's EDIT readout on hardware.
- Panel: the FM rows judged by ear (D5), the ratio sweep and index sweep by hand.

## Open questions

1. Sine modulator vs. the existing saw: start sine, compare on the panel.
2. Is one pluck envelope enough, or does the modulator want its own ADSR (a second ENV page
   worth of state)? Start with the pluck; revisit by ear.
3. Integer-ratio quantization (DX style, with a fine detune) or continuous: start continuous
   on DETUNE, quantize only if the ear asks.
4. Should FM stay 6-voice poly or take the unison stack? Start poly.
