# plan drafts

Scratch plans for Spinal Synth, in-repo and project-scoped (never the machine-wide `~/.opencode/plan/`).
Decisions graduate into `PLAN.md` (repo root) — this folder is working paper: fold in, then delete.

## Current papers

- `R5-RECORD.md`, `R5-B-RECORDER.md` — R5's finished working papers (shrink or retire at the
  ship pass, per rule above).
- `R6-A-SETLIST.md` — **landed 2026-12-14**: The Setlist, 64-patch const table, PATCH row, SPN4.
  Its record already carries D2's swing/gate fields so R6 resets once.
- `R6-B-PATCHES.md` — user patches: OBJ_PATCH at 0xFA000, eight CRC'd slots, SAVE TO row, the bank
  as a companion file.
- `R6-C-MIDI.md` — CC in 20..39, paced CC out, the kit's ch10 out; program change/clock/learn
  declined with reasons.
- `R6-D-DEBTS.md` — scan life, swing/gate rows, dead fallbacks, CPU cut 3, and what the hand found
  on the panel: D5 (lens ink) and D6 (keys band retired) landed 2026-12-14, D7 (kit audition)
  added. **D1 and D2 landed 2026-12-16 with the UI flow pass's slice C**; D3, D4 and D7 remain.
- `R6-E-SHIP.md` — ship: manual whole-rewrite, site, frozen numbers, hardware checklist.
  **E1 (the manual) and most of E2 (site copy, hub description) landed 2026-12-16**, early and
  against the paper's old shape; the ship table, release build, hardware pass and publish remain.
- The UI flow pass (control grammar) had no paper of its own — it ran from the machine-wide plan
  (`~/.opencode/plan/spinal-ui-flow.md`, retired once folded): slices A (page model, the screen
  dial, THE RIFF page seven), B (the held-button combos, PRESET's Setlist walk) and C (the
  windowed twelve-row SETTINGS, D1, D2) all **landed and panel-verified 2026-12-16**, with the
  Setlist's never-drums re-arm between B and C. Decisions, the deferred arpeggiator, and the
  hardware truths live in PLAN.md (R6, slice F) and `docs/UI.md`.

Numbering: ship is **slice E**. Papers written before 2026-12-14's fold may call it "slice D" in
old sentences; "R5 slice D" always means the sequencer's record slice, never this milestone's.
