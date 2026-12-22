# R6 slice E — Ship: the manual's rewrite, the site, the numbers, the word

Working paper, 2026-12-14. Parent: `PLAN.md` R6. **Renumbering note:** the A/B/C papers called
this "slice D" (the ship pass); with the debts slice named, ship is **E**. The fold (2026-12-14)
renamed the references in `R6-A-SETLIST.md`, `R6-B-PATCHES.md`, `R6-C-MIDI.md` and PLAN's
R6 bullets. Everything this paper promises was
written down as "stays R6's / the ship rewrite" by R4 and every R5 slice, repeatedly, on purpose —
this is that bill coming due.

## What this slice is

The instrument is finished by slice D. E changes no behavior: it tells the truth about the whole
thing in every document, freezes the numbers, builds the release, and passes hardware — with the
standing hard rule in front: **no flash without the user's word for that specific install, in
that turn.**

> **Update 2026-12-16 — E1 has come due early, and E's premise moved.** The words landed ahead of
> the schedule below: the UI flow pass (PLAN's R6 slice F) changed the control grammar to its
> settled shape, so `docs/MANUAL.md` was **rewritten whole** against `docs/UI.md` (commit
> `bf78ed4`) and the six linked shots re-shot into `docs/img/`; `site/landing.md` and fm1.toml's
> hub description were trued in the same sweep. E1's section list below is now history — where it
> differs from the shipped manual, the manual wins (the page came twelve rows in an eight-row
> window, not "nine rows"; PATCH is 64 stops until R6 slice B's bank lands, so the manual says
> sixty-four, not 72). **What E still owes is everything downstream of words:** the ship table
> (sizes/CPU/audio written once, from the unit — D4's numbers belong in it), the release build
> (`--release X.Y` → versioned identity; note fm1.toml's description edit already re-ids a plain
> build), the hardware pass by checklist, and publish — the last an externally-visible action on
> the user's explicit word. The premise "the instrument is finished by slice D" also moved: D3
> (dead fallbacks), D4 (CPU cut 3) and D7 (kit audition) are open debts, and the arpeggiator
> stays deferred by decision — E ships what exists, or waits for the debts, at the user's call.
>
> **Superseded 2026-12-20:** slice B landed the user bank (PATCH/PRESET are 72 stops, the page is
> thirteen rows), and D3, D4 (the unit read 34–52 %, mostly the 30s) and D7 (passed on the panel)
> are all closed. What E still owes is unchanged: the ship table from the unit, the release
> build, the hardware checklist, and publish on the user's word.

## E1 — `docs/MANUAL.md`, rewritten whole (not patched)

**Landed 2026-12-16** (`bf78ed4`) — the text below describes the pre-rewrite manual; the file
today is the rewrite it predicted.

Today's manual (171 lines) grew by accretion through R4/R5: every slice stapled its section on,
and its own intro admits "this manual is still growing." Ship rewrites it start to finish against
the real machine — `docs/UI.md` is the section map it should follow, since that file is quoted
from `app.c` itself.

Fixed sections (evidence line numbers current as of slice C's commits):

1. **Install** — as is; add the release card's numbers (image size, RAM) once E3 freezes them.
2. **The screen** — the three bands, the candle, the header's lines, the footer strip (`OCT`,
   scale, `MUTE`, `PINCH`, `MIDI IN`, `VOL`), and what red means (one word: eleven).
3. **Controls** — the corrected 5×4 encoder table (the sync'd one from the 2026-12-14 docs sync),
   all 14 buttons and all 7 encoders — every one has a real branch now, so the table is the whole
   contract. The patch rows join here: **PATCH** (72 stops: the Setlist, then USER 1–8, names
   spoken via words.tsv) and **SAVE TO** (slice B's row; the press that rewrites flash says what
   it will write first).
4. **Playing** — the scale lock's story (27 keys × 6 modes, no wrong notes), power chords, the
   palm and the pinch, the wave toggle as home (patches 0/1), COMBUSTION, GLO's world (the
   invert is the COLOUR row).
5. **The grid** — the grammar as the manual's one table (`.`/`1..7`/notes, `r2 r3 r4`, `m`, `^`,
   `>`), ALGO's lens, REC's three lives (punch, hold-clear, BT device list on its row), PLAY, the
   kit's eight lanes and four names, the patterns and their fills, **swing and gate finally with
   knobs** (slice D2's rows — delete the honest paragraph about the test rig only when this is
   true, and both must land before E1 starts).
6. **The settings page** — all rows in panel order, the BLUETOOTH row's scan (which now walks off
   when the hand leaves — slice D1; delete the warning about it, or better: never wrote one), the
   TEMPO row (the tap is gone, 2026-12-20: the knob is the clock's editor), CLEAR RIFF's HOLD REC.
7. **MIDI and audio** — CC 20..39 page-major **in** (omni, the channel decision slice C's open
   question closes before E writes), ch. 1 **out** for everything the hand or the grid plays, ch.
   10 **out** for the kit's GM numbers (all eight, table verbatim from `R6-C-MIDI.md`), no
   Program Change (the bank file is the patch protocol — say it once, plainly), TRS in-only
   stated kindly ("the jack listens, it doesn't speak"), USB audio out.
8. **The patch bank from the computer** — slice B's file story: companion list/read/write, names
   ride the file, CRC refusals mean "the bad file doesn't land", `app_file_changed` makes it the
   instrument now.
9. **Saving** — SPN4's truth: what SAVE keeps (patch number, band, grid, kit, pattern, page, the
   invert), the paid reset from SPN3 (say which firmware ranges migrate — none do: "a Spinal
   Synth older than this forgets its once, as the earlier ones' did"), and SAVE TO's bank written
   when pressed.
10. **Screen reader / troubleshooting** — as is; the reader section gains the patch names.

**Screens:** re-shoot `tests/screens.txt` end to end on the release build (the existing names,
plus `screen-page6` re-taken with nine rows). The manual links its images from `docs/img/` as it
does today; old R4-era shots get replaced, not kept as history — git keeps history.

## E2 — The site (`site/landing.md` → make_site → publish)

**Partly landed 2026-12-16:** the landing copy and fm1.toml's description were rewritten for the
finished instrument (`bf78ed4`); `make_site`, the eyeball-server, and publish have not run.

`tools/make_site.py` reads `site/landing.md` and fm1.toml's site fields (`tagline`, `install`,
`site`, `screenshot = docs/img/screen-playing.png`). E2 rewrites the landing copy for the finished
instrument — the 11 joke lands once, the features list matches the manual's headings, the install
page link is the fwsc's real name. R7's later items (the thrash logo as the page's header mark, a
pixel favicon) are *offered* here but stay R7's by PLAN; E does not expand scope to art. Publish
is an **externally visible action**: the paper's job ends at a built, locally-served site
(`python3 -m http.server` the output, eyeball it); `tools/publish_site.sh` runs only on the
user's explicit word, same ceremony as a flash.

## E3 — Freeze the numbers, then build

The ship table, written once into PLAN.md and the manual, never re-spun:

- **Sizes:** device image (bytes), `.data+.bss` of 98304, `.ram_text`, pool of 344064, flash
  geography after slice B (OBJ_PATCH at 0xFA000), wasm bytes, `riff_test` 60.
- **CPU, from the unit (slice D's readout is the source):** idle / one voice / six voices /
  six + gallop / six + gallop + arena at 11, with and without the D4 skips — the gate's full
  story, retold in one paragraph in PLAN's Top risk, second core formally stayed parked.
- **Audio:** the measured wall (peak dBFS for the kit's worst shape, limiter behavior) — numbers
  already in PLAN get moved into the manual's audio section, cited by test.
- **Builds, in order:** `tools/build.py spinal-synth --host` → suite (`tests/basic.txt`, screens,
  standalone `riff_test`); `--web`; then the device build. `firmware.json` comes from fm1.toml's
  fields (author, description, tags — check the description mentions the sequencer and the kit;
  it was written when only the live half existed).

## E4 — Hardware pass (the list, before any install)

Read-only checks first (`--info`, `screen`, `listen`, `crashes`, `stats` — all safe), then the
install **on the user's word for that specific write**, with the mid-flash warning said out loud:

1. Boot: splash, the SPN4 record's truth (an old SPN3 unit resets once — on purpose — and says so
   by behaving like a default box; log no crash).
2. Patches: PATCH walk 0→63→0, names spoken, kit+pattern land with them, SAVE TO a user slot,
   reboot, it comes back; the bank file from the companion page round-trips with a name typed on
   the computer.
3. The scan leak dead: BLE SCANNING, walk off the row, lens opens again.
4. Swing and gate under the hand; a gallop bar feels different and the tempo didn't move.
5. MIDI: a controller on CC 20..39 turns bars live; USB out carries ch. 1 lead and ch. 10 drums
   into a DAW with the GM numbers landing right; TRS still only in.
6. CPU: the EDIT header at the worst shape, D4's numbers read off the panel — they go into E3.
7. The past-11 modal, the invert, COMBUSTION — the signature gestures on real pixels.
8. `crashes` clean after the whole walk-through (the log's own verdict, per R5 slice D's lesson).

Any failure that changes behavior sends E back to the named slice — ship papers don't fix engines.

## E5 — Close the books

PLAN.md: R6 marked done with its date and numbers; the drafts graduate per the house rule
(the A/B/C/D/E papers fold their decisions up; finished ones go or shrink;
`docs/plan-drafts/README.md`'s index updates). `docs/UI.md`'s "not built" rows (MIDI-learn declined with a line, patch store
built) get their final statuses. `words.tsv` gains whatever the patch names needed (B tracks it)
— E only audits it against the real says. LICENSING.md gets a ship-day read (the clean-room rule
against fm1-lofm re-checked by hand, not assumed).

## Non-goals

- New sound, new screens, new features — R6 closes the feature set at slice D.
- R7's logo/favicon/landing art, R8's crate (its prerequisites are met: the grid round-trips, the
  crate budget's flash map is documented by B's 0xFA000 + PLAN's 4 KB/8 KB envelopes).
- `git push`, publishing, or any install without the word.

## Open questions (flag before building)

1. **Which screenshots ship** — re-shoot everything at 240×152-correct canvas or keep the ones
   slice E of R5 already re-took? Proposed: re-shoot all, one visual moment.
2. **The SPN3 reset ceremony** — silent default (R5 slice D's precedent) or a "RECORD OLD —
   RESET" header line on first boot? Proposed: a line, once; the paid reset should at least say
   thanks. Costs a `ui.first_run` bit and one test.
