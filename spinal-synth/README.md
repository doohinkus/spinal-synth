# Spinal Synth — the app

The metal riff machine for the FM-1: mono lead, one-finger power chords, palm-mute and pinch-harmonic toggles,
gallop drums that follow you, a key-and-mode lock so no note is wrong, and a master volume that goes up to 11.
Strict 1-bit black-and-white pixel art — the thrash logo splash, the candle meter that goes to 11, the drum kit and its tombstones
(see `docs/img/references/`) — with a *SMELL THE GLOVE* inverted mode and one red flash past ten.
See the repo-root [PLAN.md](../PLAN.md) for the engine and milestones.

Started from fm1-base's `template/`; R1–R5 have landed since — the engine, the arena FX, the candle UI, the riff grid with its recorder and its own screen (see PLAN.md).

| File | What |
| --- | --- |
| `app.h` | The app's settings (name, block size, the store's objects) and its half of the contract with the platform |
| `app.c` | The app: input, sound, screen, saving (currently the template's) |
| `fm1.toml` | Build and site settings: name, package identity, USB names, tagline, source, licence, and firmware.json's |
| `words.tsv` | The screen reader's words (fm1-reader) |
| `tests/basic.txt` | Host simulator checks (currently the template's) |
| `tests/companion.txt` | Host simulator checks: the companion services |
| `tests/screens.txt` | The manual's screenshots |
| `docs/MANUAL.md` | The manual (an example to rewrite) |
| `site/landing.md` | The site's front page |

## Build, test

From the repository root (this is a full fm1-base fork; the base is the `upstream` remote):

    tools/build.py spinal-synth --host          # the host simulator, then:
    spinal-synth/build/host/spinal-synth_host spinal-synth/tests/basic.txt spinal-synth/build/host
    tools/build.py spinal-synth --web           # the browser emulator: spinal-synth/build/emu/
    tools/build.py spinal-synth                 # device build -> spinal-synth/build/SPINAL.fwsc
    python3 tools/fm1_install.py spinal-synth/build/SPINAL.fwsc

## Licence

MPL-2.0, as the base.

