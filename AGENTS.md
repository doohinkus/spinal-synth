# Spinal Synth — project instructions

Read **PLAN.md** (repo root) at the start of any session working on this project. It holds the settled design decisions, the milestone plan (R1–R6), the platform constraints and the current gate (CPU headroom measurement in R1).

## NEVER flash without asking (hard rule — broken three times, never again)

- **Never** run `tools/fm1_install.py`, `fm1_remote.py` writes, `fm1_backup.py restore`, or any other command that
  writes to a connected FM-1's flash, unless the user has authorized **that specific install, in this turn**, after
  the build finished. "Flash it" from an earlier turn, "let's try it on hardware", an earlier session's yes, and the
  user having flashed something earlier in the same session, are **not** authorization for the next install.
- Why it is not a minor courtesy: an install that is interrupted — power lost, cable yanked, the unit reset mid-write
  — can leave the FM-1 stuck in update mode or **hard-brick** it. The user controls the physical device and the
  moment; the agent does not.
- The correct stopping point: build the device image, report the real numbers (image size, RAM, pool), say the package
  is ready at `spinal-synth/build/*.fwsc`, and **stop there**. Then ask: "Install on the FM-1 now?" Wait for the
  answer. If yes, remind them not to power down or unplug during the write, run the one install command, and nothing
  else.
- Reading the device (`fm1_remote.py --info`, `screen`, `log`, `crashes`, `stats`) is safe and needs no permission: it
  writes nothing. An install always does.
- Same rule for anything else externally visible or destructive on hardware: erasing the crash history or stats
  (`--clear`), restoring a backup, `fm1_resources.py` writes, `git push`, publishing.

## Ground rules

- The app lives in `spinal-synth/`. Everything else is fm1-base (the `upstream` remote) and its `bsp` submodule — do not rewrite platform code from the app; use `plat.h`.
- All hardware facts come from `bsp/docs/` (`BOARD_IO.md`, `CPU.md`) — never assume pins, rates, or controls.
- Audio callback rules: zero `malloc`, Q15/Q31 fixed point, every 64-bit multiply helper marked `noinline` (the pi32v2 bug, `bsp/docs/CPU.md`).
- Builds and tests (from the repo root). **Always export the toolchain env first** — `emcc` IS installed
  (`~/emsdk/upstream/emscripten/emcc`, Emscripten 6.0.12) but is not on the default PATH, and `--web`
  needs it; a missing PATH is not a missing toolchain:

  ```sh
  export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
  export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"
  export PATH="$HOME/emsdk:$HOME/emsdk/upstream/emscripten:$PATH"
  # R8 slice 2's .spn fixtures for basic.txt (tools/track.py resolves a relative --cover against the
  # text file's directory, so pass an absolute cover path); screens.txt since slice 5 needs none
  ROOT=$(pwd)
  python3 - <<PY
from PIL import Image
Image.open('spinal-synth/art/splash-stone.png').convert('L').resize((96, 96)).save('build/records/cover96.png')
PY
  python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff.spn
  python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-96.spn --cover "$ROOT/build/records/cover96.png"
  python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-max.spn --cover "$ROOT/spinal-synth/art/splash-stone.png"
  python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff-tall.spn --cover "$ROOT/spinal-synth/art/candle-flame-0.png"
  python3 tools/track.py build spinal-synth/tests/records/two-bars.txt -o build/records/two-bars.spn
  tools/build.py spinal-synth --host
  spinal-synth/build/host/spinal-synth_host spinal-synth/tests/basic.txt spinal-synth/build/host
  tools/build.py spinal-synth --web
  tools/build.py spinal-synth            # -> spinal-synth/build/spinal-synth.fwsc
  cc -O2 -Wall -Wextra -I spinal-synth -o /tmp/riff_test spinal-synth/tests/riff_test.c && /tmp/riff_test
  cc -O2 -Wall -Wextra -Wno-unused-function -I spinal-synth -o /tmp/crate_test spinal-synth/tests/crate_test.c && /tmp/crate_test
  python3 spinal-synth/tests/crate_flash_check.py spinal-synth/build/host/crate.bin
  python3 spinal-synth/tests/crate_tool_test.py
  python3 spinal-synth/tests/pack_check.py
  python3 spinal-synth/tests/lfo_shapes_check.py
  # R8 slice 5: the factory pack's sources -> sleeves -> pack.h (both scripts are deterministic; rerun
  # after changing tracks/pack/*.txt, art/records/, or the art headers they are cut from)
  python3 spinal-synth/art/make_covers.py
  python3 spinal-synth/tracks/pack2c.py
  ```

  (`riff_test` is R5's grid grammar on its own and `crate_test` R8 slice 2's `.spn` parser and slot
  header, no platform; the same behaviour also runs in the simulator, and `crate_flash_check.py` checks
  the crate records the simulator dumped with `tools/track.py`. `pack_check.py` checks the factory pack
  end to end: sleeves vs `art/make_covers.py`, `pack.h` vs `tracks/pack2c.py`, each packed record vs
  `tools/track.py`'s build of its text, and `tests/pack.txt` in a fresh host simulator.)

- Every milestone ends verified in the host simulator before hardware; keep `tests/basic.txt`, `tests/screens.txt` and `words.tsv` current with each feature.

## Where plans live (house rule, 2026-12-10)

- `PLAN.md` (repo root) is the single plan of record: decisions, milestone status, next steps. Update it as work lands; keep it lean — long-form specs go in `spinal-synth/docs/` (e.g. `docs/RECORDS.md` for the records format, `docs/UI.md` for the screen-by-screen UI inventory) with a pointer line here.
- OpenCode's plan mode keeps its own convention (plan files under the machine's `~/.opencode/plan/`); we don't override or fight it. What this project adds is only the cleanup habit: when a plan-mode session produces a plan file for Spinal Synth here, fold its decisions into `PLAN.md` and remove the scratch copy afterwards, so the repo stays the one place a finished plan lives.
- Working drafts written outside plan mode can live in `spinal-synth/docs/plan-drafts/` if it's useful; same graduation rule.
