# Spinal Synth

More damage than any other band on the circuit. **Spinal Synth** is a metal
riff machine for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal
(the base is kept as the `upstream` remote; `template/` in this repo is its
starting app).

The idea: **nothing can sound wrong.** Lock a key and a mode (minor pentatonic,
natural minor, Phrygian dominant, harmonic minor, Dorian, blues) and all 27 keys
snap to the scale. Low keys are one-finger power chords, high keys are the lead.
A palm-mute toggle and a pinch-harmonic button get you from chord to riff.
Gallop and d-beat drums follow your tempo. Every macro reads 0.0–11.0 and the
master volume goes up to **11** ("one louder").

The look: strict 1-bit black-and-white pixel art — a thrash logo for the
splash, a burning candle that is the volume meter (it goes to 11 and the flame
is above the nine), a drum kit with a tombstone for every buried patch, and one
red flash only when you cross ten.

## Status

R1–R4 are done and running on a real FM-1: the voice engine (PolyBLEP, 6 poly
voices plus the Big Bottom unison), the tube drive and ZDF filter, the arena FX
and the past-11 stage, the candle UI with its five macro pages, the scale lock,
one-finger power chords, palm mute and the pinch. R5 (the 64-step grid and the
recorder), R6 (patches, persistence, MIDI, ship) and R7 (the play page) are
done. R8 (the Bootleg Crate) is complete: the `.spn` record format and
`tools/track.py` (slice 1), the firmware crate, THE CRATE and GRAVEYARD pages
(slice 2), the USB-MIDI SysEx exchange and `tools/crate.py` (slice 3), the
store and record-maker web pages (slice 4) and the factory bootleg pack built
into the firmware (slice 5, 2026-12-30) — see `spinal-synth/docs/RECORDS.md`.

The design decisions and the milestone plan live in [PLAN.md](PLAN.md).

## Building

From this repository's root (needs the JieLi toolchain and AC79 SDK for
device builds; host and web builds need only clang/emcc — see the
fm1-build notes):

```sh
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"
export PATH="$HOME/emsdk:$HOME/emsdk/upstream/emscripten:$PATH"   # emcc lives here

tools/build.py spinal-synth --host    # host simulator
tools/build.py spinal-synth --web     # browser emulator (needs emcc)
tools/build.py spinal-synth           # device build -> spinal-synth/build/SPINAL.fwsc
```

## Layout

Everything outside `spinal-synth/` is [fm1-base](https://github.com/charlesvestal/fm1-base)
and its `bsp` submodule ([felucca-bsp](https://github.com/hugelton/felucca-bsp)):
the platform, tools, host simulator and browser emulator. The app lives in
`spinal-synth/` (`app.c`, `app.h`, `fm1.toml`, `tests/`, `docs/`).

## Licence

MPL-2.0, as the base. `LICENSE`, `LICENSES`, `NOTICE` and `CREDITS.md`
carry the base's attribution and stay untouched.
