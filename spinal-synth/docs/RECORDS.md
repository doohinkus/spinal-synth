# R8 — The Bootleg Crate (records)

Status: **planned — runs after R6.** Full spec so PLAN.md stays lean.

Inspiration: `fm1-lofm` by Stephen Cummins (a lofi record player for the FM-1, GPL-3.0-only).
**Inspiration only — see the licence rule below.**

## The rule that makes this possible

fm1-lofm is GPL-3.0-only, and this firmware links JieLi's closed Bluetooth libraries, which means it must
never carry a single GPL file (`LICENSING.md`, `DESIGN.md`). Everything in this milestone is **clean-room**:
their README and public format *concepts* are readable; their source code is not, and nothing of theirs is
copied, ported, or translated. Our file format is our own (`.spn`), our tools are ours, our pages are ours.

## What a record is

One small file: a tune the sequencer plays, the band settings that dress it, and a cover.
Two envelopes — **4 KB (crate filler)** and **8 KB (sleeve)** — final budget decided by R6's measured
free bytes (data windows vs the `fm1.toml resources =` partition).

- **tune** — 64 steps × {scale degree (1–7) or chromatic note, tie, ratchet 1..4, palm-mute flag}, bars 1..4
- **band** — the engine's macro positions (pages 1–5), filter mode (LADDER/BAND/HIGH), scale lock (on/off,
  key, mode), tempo, swing. No lofi band list — the band is the stack; the bass player is the Big Bottom.
- **cover** — 1-bit art sized for a cover window (~96×96 at 4 KB, ~240×140 at 8 KB), in this repo's art
  language (candle, stones, tombstone, amp, wedges). Same packing as `art/png2splash.py`.
- **name** + one tagline line (the artist field — the artist is the FM-1).

## The format, text and binary

`tracks/NN-name.txt` is the source of truth (text, reviewable, diffable), grammar sketched:

```
NAME    SMOKED E STORM
TEMPO   168
SWING   0.55
LOCK    E HARM MIN
BAND    CRUNCH 9 SUSTAIN 2 SHRED 3 VOLUME 11 MODE LADDER PAGE3 3,4,6,11 ...
BARS    2
# 64 steps over BARS bars: . rest | 1..7 degree | ^ tie | r3 ratchet | m palm mute
STEPS   1 1m 1 3^ r2:5 . 7 6m ...
```

- `tools/track.py` builds `build/records/NN-name.spn`: header + packed tune + band + cover + CRC32.
- `tools/crate.py` is the same crate exchange from the command line (list/put/del over USB-MIDI sysex) and
  serves as the simulator tests' reference — mirroring how the base treats its own tools as test oracle.
- **Decision pulled into R5:** the step-grid data must round-trip to/from this text grammar (no bespoke
  internal encoding that can't serialize).

## On the FM-1

- **PRESET/SELECT** browses the crate: cover + name on screen (the candle column doubles as the sleeve window)
- **PLAY** puts the needle down (R5's sequencer runs the record); again lifts it
- **K1–K4** ride the record's macros live; **SAVE** re-saves the record's band block (wears the file, not the patch)
- the crate lives in its flash partition (sized in R6); a **graveyard** screen: one tombstone per buried slot
  (`docs/img/references/drums-tombstone.jpeg` pays off here)
- MIDI out plays the tune as it sounds (channel 1 lead, chord root+fifth on 1 where locked chords apply, drums
  on 10 when the pattern's drum lane is enabled) so the band can follow

## The pages

- `store/index.html` — the record store: a sleeve grid; reads the FM-1's crate over **Web MIDI** (Chrome/Edge),
  puts records on and takes them off. Reuses the base's sysex plumbing (`plat_sysex`, the installer's MIDI idioms).
- `store/make.html` — the record maker: type the text → build the `.spn` in the browser (WASM-free, plain JS
  packing mirroring `tools/track.py`) → onto the FM-1 or download; "start from a beat" seeds the steps from a
  gallop/d-beat drum pattern (our answer to `.sty` import — metal people don't bring Yamaha style files).
- Both pages ride the site build (`tools/make_site.py` layout, fork-local additions), fonts and all, no outside hosts.

## Milestone slices

1. text grammar + `.spn` packing spec + `tools/track.py` + round-trip tests (host-side python, no firmware)
2. firmware: crate partition, loader, record select + needle-down UI, the graveyard
3. sysex file exchange in firmware + `tools/crate.py` + simulator scripted tests
4. store/make pages + headless tests (page logic against the crate.py oracle)
5. first bootleg pack: five factory records with covers (folds into / replaces R6's factory setlist)

## Open questions

- R5: does the step grid want per-step articulation beyond ratchet/mute? (decide once, it's in the format forever)
- R6: crate byte budget → 4/8 KB split and whether the `resources =` window is warranted
- whether records should be able to name a patch (cross-reference into R6's Setlist) or carry their band inline (current plan: inline, self-contained)
