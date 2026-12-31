# plan drafts

Scratch plans for Spinal Synth, in-repo and project-scoped (never the machine-wide `~/.opencode/plan/`).
Decisions graduate into `PLAN.md` (repo root) — this folder is working paper: fold in, then delete.

## Current papers

- `R5-RECORD.md`, `R5-B-RECORDER.md` — R5's finished working papers (folded into PLAN.md; kept for the record).
- `R6-A-SETLIST.md` — **landed 2026-12-14**: The Setlist, 64-patch const table, PATCH row, SPN4.
  Its record already carries D2's swing/gate fields so R6 resets once.
- `R6-B-PATCHES.md` — **landed 2026-12-20**: user patches, OBJ_PATCH at 0xDA000 (the paper said
  0xFA000; that is update staging), eight CRC'd slots, SAVE TO row, the bank as a companion file.
- `R6-C-MIDI.md` — **landed 2026-12-20**: CC in 20..39, paced CC out, the kit's ch10 out; program
  change/clock/learn declined with reasons.
- `R6-D-DEBTS.md` — **all debts closed 2026-12-20**: scan life, swing/gate rows, dead fallbacks,
  CPU cut 3 (unit read 34–52 %), and what the hand found on the panel: D5 (lens ink), D6 (keys
  band retired), D7 (kit audition, passed on the unit; the audition was removed 2026-12-29).
- `R6-E-SHIP.md` — **shipped 2026-12-21**: manual whole-rewrite, site, frozen numbers (release
  1.0, `EE2AC717`), hardware checklist (the hand: PASS). Publish is the last step, on the word.
- `R8-2-CRATE.md` — **landed 2026-12-27**: R8 slice 2 — the crate in flash (32 × 8 KiB slots at
  `0x97000`), `crate.h`, SPN7 settings record, `bars` in the sequencer, THE CRATE (page 8) and
  GRAVEYARD (page 9), host tests; followed the same day by slice 3 (the USB-MIDI SysEx exchange in
  `app_sysex`, `tools/crate.py`, `tests/crate_tool_test.py`), installed on the unit. Its spec lives
  in `docs/RECORDS.md`; slice 4 (the store and maker pages) landed 2026-12-28; slice 5 (the factory
  bootleg pack, `pack.h`) landed 2026-12-30.
- The UI flow pass (control grammar) had no paper of its own — it ran from the machine-wide plan
  (`~/.opencode/plan/spinal-ui-flow.md`, retired once folded): slices A (page model, the screen
  dial, THE RIFF page seven), B (the held-button combos, PRESET's Setlist walk) and C (the
  windowed twelve-row SETTINGS, D1, D2) all **landed and panel-verified 2026-12-16**, with the
  Setlist's never-drums re-arm between B and C. Decisions, the deferred arpeggiator, and the
  hardware truths live in PLAN.md (R6, slice F) and `docs/UI.md`.

Numbering: ship is **slice E**. Papers written before 2026-12-14's fold may call it "slice D" in
old sentences; "R5 slice D" always means the sequencer's record slice, never this milestone's.
