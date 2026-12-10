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

Phase 0 done: the repo is a clean fm1-base fork; the app is the template,
renamed and building. The design decisions and the R1–R6 milestone plan live in
[PLAN.md](PLAN.md). Next: **R1, the voice engine** — PolyBLEP oscillators, the
6-voice + Big Bottom unison allocator, and a CPU-headroom measurement gate.

## Building

From this repository's root (needs the JieLi toolchain and AC79 SDK for
device builds; host and web builds need only clang/emcc — see the
fm1-build notes):

```sh
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"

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
