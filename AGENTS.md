# Spinal Synth — project instructions

Read **PLAN.md** (repo root) at the start of any session working on this project. It holds the settled design decisions, the milestone plan (R1–R6), the platform constraints and the current gate (CPU headroom measurement in R1).

## Ground rules

- The app lives in `spinal-synth/`. Everything else is fm1-base (the `upstream` remote) and its `bsp` submodule — do not rewrite platform code from the app; use `plat.h`.
- All hardware facts come from `bsp/docs/` (`BOARD_IO.md`, `CPU.md`) — never assume pins, rates, or controls.
- Audio callback rules: zero `malloc`, Q15/Q31 fixed point, every 64-bit multiply helper marked `noinline` (the pi32v2 bug, `bsp/docs/CPU.md`).
- Builds and tests (from the repo root):

  ```sh
  tools/build.py spinal-synth --host
  spinal-synth/build/host/spinal-synth_host spinal-synth/tests/basic.txt spinal-synth/build/host
  tools/build.py spinal-synth --web
  tools/build.py spinal-synth            # -> spinal-synth/build/SPINAL.fwsc
  ```

- Every milestone ends verified in the host simulator before hardware; keep `tests/basic.txt`, `tests/screens.txt` and `words.tsv` current with each feature.

## Where plans live (house rule, 2026-12-10)

- `PLAN.md` (repo root) is the single plan of record: decisions, milestone status, next steps. Update it as work lands; keep it lean — long-form specs go in `spinal-synth/docs/` (e.g. `docs/RECORDS.md`) with a pointer line here.
- OpenCode's plan mode keeps its own convention (plan files under the machine's `~/.opencode/plan/`); we don't override or fight it. What this project adds is only the cleanup habit: when a plan-mode session produces a plan file for Spinal Synth here, fold its decisions into `PLAN.md` and remove the scratch copy afterwards, so the repo stays the one place a finished plan lives.
- Working drafts written outside plan mode can live in `spinal-synth/docs/plan-drafts/` if it's useful; same graduation rule.
