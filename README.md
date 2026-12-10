# Spinal Synth

More damage than any other band on the circuit. **Spinal Synth** is a metal
riff machine for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal
(the base is kept as the `upstream` remote; `template/` in this repo is its
starting app).

The idea: **nothing can sound wrong.** Lock a key and a mode (natural minor,
harmonic minor, Phrygian) and all 27 keys snap to the scale. Low keys are
one-finger power chords, high keys are the lead. A palm-mute toggle and a
pinch-harmonic button get you from chord to riff. Gallop and d-beat drums
follow your tempo. The master volume goes up to **11**.

The look: strict black-and-white pixel art with one red accent — a heavy
metal logo, a burning candle, an amp stack, a tombstone for every buried
patch.

## Status

Phase 0: the repo is a clean fm1-base fork; the app is the template, renamed
and building. Riff engine next.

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
