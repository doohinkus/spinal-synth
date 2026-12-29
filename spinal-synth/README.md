# Spinal Synth — the app

The metal riff machine for the FM-1: a big analog voice with two faces (the RIFF and the gliding
BIG BOTTOM unison), one-finger power chords, palm-mute and pinch-harmonic toggles, a synthesized
eight-lane kit with eight faces and six patterns, seventy-two patches (sixty-four factory, eight of your own), a Bootleg Crate of up to thirty-two records in flash (THE CRATE and GRAVEYARD pages), a key-and-mode lock so no note is wrong, and
a master volume that goes up to 11.
Strict 1-bit black-and-white pixel art — the thrash logo splash, the drum kit and its tombstones
(see `docs/img/references/`) — with a *SMELL THE GLOVE* inverted mode and one red flash past ten.
See the repo-root [PLAN.md](../PLAN.md) for the engine and milestones.

Started from fm1-base's `template/`; R1–R5 landed the engine, the arena FX, the candle UI and the
riff grid with its recorder and its own screen (page 7), and R6 has landed the Setlist and the
eight-slot user patch bank, with the MIDI maps and the ship pass next (see PLAN.md). The control
grammar (docs/UI.md §2–§4): a tap jumps or toggles, a held
button plus a turned knob is a live effect, and nothing destructive rides a bare tap.

| File | What |
| --- | --- |
| `app.h` | The app's settings (name, block size, the store's objects) and its half of the contract with the platform |
| `app.c` | The app: input, sound, screen, saving |
| `dsp/` | The engine: PolyBLEP voices, tube drive, ZDF filters, envelopes, arena FX, the kit |
| `riff.h` | The grid's text grammar, shared by firmware, `tools/track.py` and the tests |
| `crate.h` | R8 slice 2: the `.spn` record validator and the crate slot header (32-byte `CRT1` + the file) |
| `../web/store/` | R8 slice 4: the Bootleg Crate record store and record maker pages (`spn.js` mirrors `tools/track.py`, `crate.js` mirrors `tools/crate.py`) |
| `fm1.toml` | Build and site settings: name, package identity, USB names, tagline, source, licence, and firmware.json's |
| `words.tsv` | The screen reader's words (fm1-reader) |
| `tests/basic.txt` | Host simulator checks (738 checks; needs `build/records/*.spn`, see AGENTS.md) |
| `tests/companion.txt` | Host simulator checks: the companion services |
| `tests/crate_test.c` | the `.spn` parser and slot header on their own (no platform) |
| `tests/crate_tool_test.py` | the crate SysEx exchange through `tools/crate.py` on the host simulator |
| `tests/crate_flash_check.py` | validates a `flash_dump` crate against `tools/track.py` |
| `tests/store_test.mjs` | headless store/maker logic against `tools/track.py`, `tools/crate.py` and the host simulator |
| `tests/screens.txt` | The manual's screenshots |
| `../tools/crate.py` (repo root `tools/`) | Put records on an FM-1 over USB-MIDI, list/get/bury/clear them |
| `docs/MANUAL.md` | The manual |
| `docs/UI.md` | The screen-by-screen inventory — the control map's transcript |
| `site/landing.md` | The site's front page |

## Build, test

From the repository root (this is a full fm1-base fork; the base is the `upstream` remote):

    tools/build.py spinal-synth --host          # the host simulator, then:
    spinal-synth/build/host/spinal-synth_host spinal-synth/tests/basic.txt spinal-synth/build/host
    tools/build.py spinal-synth --web           # the browser emulator: spinal-synth/build/emu/
    tools/build.py spinal-synth                 # device build -> spinal-synth/build/spinal-synth.fwsc
    python3 tools/fm1_install.py spinal-synth/build/spinal-synth.fwsc

## Licence

MPL-2.0, as the base.

