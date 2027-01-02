# Spinal Synth — build plan

Custom firmware for the M-VAVE FM-1: a heavy-metal / synth-metal riff machine that goes to 11.
Phase 0 is done (clean fm1-base fork, template renamed and building). Everything below is app-level work in `spinal-synth/`.

## Release 1.3 (2027-01-01)

- Release 1.3 ships what the unit has run since `9C82E41E` — the factory bootleg pack (R8 slice 5),
  the ALGO dial as one ring of nine again, the recorder's palm mute and live switches — together
  with the site's one look and the 2026-12-31 supply-chain updates (Node 24.24.0, the build image's
  newer digest, Pillow accepted, the two action SHAs pinned).
- Manual release card updated (`spinal-synth/docs/MANUAL.md`: `spinal-synth-1.3.fwsc`, Spinal Synth
  1.3, identity `FM-1_57010300`, package 616816 B, image 340208 B, 81540 B of 98304 B RAM) in commit
  `b237f29` "release 1.3: manual card"; tagged `v1.3` and pushed to `origin` with `main`.
- The tag-triggered **Build and attest firmware** workflow (run `53257026573`): prepare ✓, firmware /
  build ✓ (6m33s), verify ✓. Release "Spinal Synth 1.3" is public with assets
  `spinal-synth-1.3.fwsc` (616816 B, sha256 `58337cf7…`), `spinal-synth-1.3-app.bin` (340208 B),
  `spinal-synth-1.3.rfm1` (325927 B), `firmware.json` and `SHA256SUMS`; the attested build is
  `758B0785`.
- Local release build (`tools/build.py spinal-synth --release 1.3`): build `758B0785`, identity
  `FM-1_57010300`, image **340208 B**, `.ram_text` 16552 B of 32768, `.data+.bss` 81540 B of 98304,
  pool 294840 B of 344064, package **616816 B**; release web build (`--web --release 1.3`) **184669 B**
  wasm. The local package is not byte-identical to the attested one (same size and build number; the
  attested release asset is the one shipped, sha256 `58337cf7…`).
- Site republished with the attested package: `tools/publish_site.sh spinal-synth 1.3 <release
  asset>` → gh-pages commit `4ad4190` ("Site for spinal-synth 1.3 (from b237f29)"). The live site
  serves 1.3: 35 HTML/CSS/JS/firmware files all 200, and
  `firmware/spinal-synth-1.3.fwsc` is byte-identical to the release asset (sha256 `58337cf7…`).
- Verified before the tag: host `basic.txt` 796 ok lines, 0 FAIL, exit 0; `companion.txt` exit 0;
  `pack_check.py` 24 checks; `lfo_shapes_check.py` 6170 checks; `track_test.py` 240 checks;
  `riff_test` 66 checks; `crate_test` 99 checks; `crate_tool_test.py` pass; `crate_flash_check.py`
  on `crate.bin` and `crate-same.bin` pass; `store_test.mjs` 136 checks; `screens.txt` exit 0 with no
  tracked shot changed.
- Workflows on the tag push: host tests ✓ (main and tag), Build and attest firmware ✓; the supply
  chain run failed on a new build-image finding, `DEBIAN-CVE-2026-159686` (gcc-14 14.2.0-19,
  published 2026-12-25, no fixed version in any Debian release and the distroless tag's digest
  unchanged). Fixed the same day in `55cbb23`: accepted in `tools/osv-build-image.toml` with a reason
  and the same 2027-01-15 expiry (the image holds gcc-14's runtime libraries, not the compiler, and is
  linux/amd64, offline, compile-only). Local and CI `tools/osv_scan.sh python node build-image espeak`
  → `osv_scan: clean`; supply chain run `53259230584` ✓ (the 25 build-image entries and the Pillow
  entry in `tools/osv-python.toml` expire 2027-01-15 and must be re-checked before then).
- The hand's panel pass on 1.3 is pending.

## Supply chain: Node 24.24.0, the build image's newer digest, Pillow accepted (2026-12-31)

- The **supply chain** workflow failed on the push of `89d7ff8` (run 52933802705, job 163882835791):
  `osv_scan.sh python node build-image espeak` reported Pillow 13.0.0 (GHSA-rr9w-vmjp-9cg9), a newer
  Node security release (v24.24.0), and the build image's 9 findings plus a newer digest that fixed
  19 accepted ones.
- Took fm1-base's own fixes (upstream commits 654ad88, 3a13209, 2cc52f3):
  - `tools/toolchain.lock`: Node 24.22.3 → **24.24.0** (the 7 December 2026 security release) for
    `darwin-arm64` and `linux-x64`, hashes checked against nodejs.org's `SHASUMS256.txt`; the
    `build-image` digest 36978857… → **c366020d…** (the same distroless build as
    `cc-debian13:nonroot 14722696`).
  - `tools/osv-build-image.toml`: the 19 ids the newer image fixes are gone; the newer image's
    remaining findings that had no entry are accepted until 2027-01-15 (glibc 145112, 146837, 146838,
    148716; openssl 120664), and then four more openssl findings published 2026-12-29 with no fix in
    any Debian release yet (107495, 133887, 136763, 72896), each with its reason and the same expiry.
  - `tools/osv-python.toml` (new): accepts Pillow 13.0.0's GHSA-rr9w-vmjp-9cg9 (ImageMath
    `INT32_MIN / -1`) until 2027-01-15 — no fixed release exists (13.0.0 is PyPI's latest, the
    advisory's `last_affected`). `tools/osv_scan.sh` passes it to the python scan with `--config`.
- Verified locally with osv-scanner 2.7.0 (`darwin_amd64`, SHA256SUMS-checked), Docker and a
  checkout of fm1-reader at `2f49d91`: `tools/osv_scan.sh` → python 12 packages clean, node v24.24.0
  clean, build-image 14 packages clean, espeak 4 known and accepted → `osv_scan: clean`, exit 0, and a
  device build with the new image is byte-identical (`9C82E41E`, 340208 B).
- Once the vulnerabilities step passed, the workflow's second step, **zizmor**, ran for the first
  time and flagged two unpinned action references in `.github/workflows/release.yml` (pre-existing):
  `zvenson/fm1-build/.github/workflows/build.yml@v1` (line 50) and `actions/download-artifact@v4`
  (line 117). Both are pinned to their commit SHAs now — `85a003ab455b1c074b0bd6d7c282c096a464b973`
  (`# v1`) and `d3f86a106a0bac45b974a628896c90dbdf5c8093` (`# v4.3.0`) — and
  `uv run --frozen --only-group audit zizmor --format github .github/workflows` exits 0 with no
  findings.
- The separate **host tests** run on the same push failed on `tools/setup_toolchain.sh` with
  `fatal: unable to access 'https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git/': SSL connection
  timeout` — a transient Gitee failure, not code.

## Site: one look for every page, on Modern Web Guidance (2026-12-31)

- The GitHub Pages site now follows the hand's mockup on **every** page: none-more-black,
  Departure Mono (`web/fonts`, SIL OFL), white ink, one yellow accent. The shared theme is
  `spinal-synth/site/theme.css` (tokens, base, `.site-top` header, `.site-foot` footer, the manual's
  overrides) and the shared adaptive-nav script is `spinal-synth/site/site.js`; `tools/make_site.py`
  copies both to the site root. Front page, manual, store, record maker, installer, companion and
  emulator all read the theme.
- **First version was hand-rolled and rejected by the hand** ("it is not responsive, are you using
  the google skills?"). The Modern Web Guidance skill had not been run when it was built; it was run
  then (`responsive-design`, `css-layout`, `navbar`, `respect-os-text-scale`, `fluid-scaling`,
  `size-aware-styling`, `improve-text-layout-and-legibility`) and the theme was rewritten to it:
  - **Fluid rem typography**: `--fs-small/body/lead/h2/tag/h1` are `clamp(min-rem, rem-base + vw,
    max-rem)` scales whose max is at most 2.5x the min (WCAG 1.4.4 at 200% zoom), relative to the
    root font size; `<meta name="text-scale" content="scale">` opts into OS text scaling; no
    `html { font-size }` override.
  - **Intrinsic layout**: the hero and the two-column bands stack/column by their own container
    (`main { container-type: inline-size }`, `@container (min-width: 54rem)`) instead of one
    `@media (max-width: 840px)` switch; the hero portrait fills the column when stacked (no 340 px
    cap), `aspect-ratio: 240 / 196` reserves its space, `image-rendering: pixelated` only on the
    upscaled clown (the downscaled logo stays smooth).
  - **Adaptive navbar** (navbar guide): one `<nav>`/list per page; inline when the row fits, a native
    `popover="auto"` "Menu" button when it does not, decided by measuring the row (`site.js`,
    `ResizeObserver`, no hard-coded breakpoint, no `<details>`); without the script the popover still
    works; `aria-current="page"` on the active link.
  - **Text and media**: `text-wrap: balance` on `h1`/`h2`/tagline, `text-wrap: pretty` on `p`/`li`;
    logical properties throughout (`padding-inline`, `border-block-end`, `margin-block`,
    `inline-size`); `color-scheme: dark` meta; `width`/`height` + `decoding`/`fetchpriority` on the
    hero image; `prefers-reduced-motion`, focus-visible and skip links kept.
- Pages touched: `site/landing.html` (rewritten), `site/theme.css` + `site/site.js` (new; `site/landing.md`
  is gone), `tools/make_site.py` (prefers `site/landing.html`, copies theme files, passes `--css` to
  the manual), `tools/manual_html.py` (`--css` option, the manual gets the site nav header and
  `body class="manual"`), `web/store/style.css` + both store pages (dark theme, shared header),
  `web/installer.html` (fork-local theme block + shared header), `web/companion/index.html`
  (fork-local theme block + shared header), `web/emu/index.html` (shared header, yellow page accent;
  the panel's lit controls keep the instrument's red).
- Art: `art/png2site.py` writes `wordmark.png` (the splash words alone, 149×75), `stones.png` (the
  stones alone, 179×101) and `clown.png` (`stack.h` `STACK_CLOWN`, 240×196) beside `mark.png` and
  `favicon.png`; `site/img/` is copied to the site's `img/`.
- Tests: `spinal-synth/tests/store_test.mjs` now checks the built `index.html` is the filled-in
  template (version, package link, nav links, art, no leftover placeholders), that `theme.css`,
  `site.js` and the art are in the site, that the manual links `../theme.css` with the manual body
  class, and that every page links the theme — **136 checks, 0 failures** (was 130).
- Rendered with Playwright (fresh contexts, so no stale CSS) at 320, 390, 768, 1024 and 1400 px on all
  seven pages: no page has horizontal overflow (`scrollWidth == innerWidth`; the manual's tables
  scroll inside their own box and the emulator's panel scrolls inside its own box as designed), the
  adaptive nav collapses to the Menu popover below ~800 px and opens there, and there are no console
  errors beyond the base emulator's known optional `reader/words.js` and `/favicon.ico` 404s.
- Committed as `89d7ff8` and pushed to `origin/main`; published to GitHub Pages with
  `tools/publish_site.sh spinal-synth 1.2 <attested v1.2 .fwsc>` (the attested release asset, sha256
  `b5ccd461…`): gh-pages commit `fd7e971` ("Site for spinal-synth 1.2 (from 89d7ff8)"). The live
  site (https://doohinkus.github.io/spinal-synth/) serves every page with the dark theme (all 13
  pages and assets checked 200). The downloadable release firmware is still 1.2, which predates the
  factory pack, the dial fix and the recorder fix; the unit itself runs `9C82E41E`.

## Recorder: the palm mute and the live switches (2026-12-30)

- The hand reported that notes played on the keys and then recorded to the grid did not sound the
  same when the grid played them back ("they muted or something"). Three causes:
  - **The palm mute was choking playback much harder than the hand.** The live `FX` palm gate was
    a fixed 90 ms, while the grid's `m` chokes to a fifth of a step (`len / 5`): 19 ms at 155 bpm.
    A note played live with `FX` lit lasted 90 ms, its recorded `m` step 19 ms. Now both read one
    choke: `palm_frames()` / `palm_ms()` in `app.c` = a fifth of a step at the clock's tempo (19 ms
    at 155 bpm, 37 ms at 80 bpm), which is the length `m` always had.
  - **A palm-muted step could still write a tie.** When the step edge fell inside the palm choke
    while the key was still held, the tie watcher wrote `R_TIE` after an `R_MUTE` step. On playback
    the muted step hushed at `len / 5`, then the tie step re-struck at the next step as a fresh,
    un-muted note with no power-chord fifth. Fixed in `seq_edge`: a step carrying `R_MUTE` never
    writes a tie ("a chug does not tie", enforced at the edge, not only when the palm branch calls
    `rec_release()`).
  - **`FX` (palm mute) and `ARP` (pinch) survived power cycles.** They lived in the settings record
    and the unit whose symptoms were reported had `mute = 1` saved, so every later recording was
    muted (`rec_strike` writes `R_MUTE` when `set.mute` is on). `settings_load()` now clears both:
    they are live switches, the record keeps their bytes, and power-on starts with both off. (The
    manual's Saving list never named them as saved.)
- Tests (`spinal-synth/tests/basic.txt`): boot starts with `mute 0` / `pinch 0`; at 80 bpm the live
  palm choke has let go within 80 ms; a muted MIDI note struck ~20 ms before a step edge records
  `m` on step 0 (451) and leaves step 1 empty; a saved `mute 1` / `pinch 1` does not survive a
  reboot. Against the old code the three fail (`note 84`, `riff_step1 707`, `mute 1`, `pinch 1`).
  **basic.txt 796 ok lines, 0 FAIL** (was 787).
- Docs: `docs/UI.md` (FX / ARP rows, settings record), `docs/MANUAL.md` (Saving).
- Verified: host `basic.txt` 796 ok lines, exit 0; `companion.txt` exit 0; `pack_check.py` 24
  checks; `crate_tool_test.py` pass; `store_test.mjs` 136 checks after the site changes (130 then);
  `lfo_shapes_check.py` 6170 checks; `track_test.py` 240 checks; `riff_test` 66 checks;
  `crate_test` 99 checks; `crate_flash_check.py` on `crate.bin` and `crate-same.bin`. Device build
  `9C82E41E`: image **340208 B** (+160), `.ram_text` 16552 B, `.data+.bss` 81540 B, pool 294840 B,
  package 616816 B; web **184667 B** wasm. Installed on the FM-1 with the user's word (build
  `9C82E41E`, 2026-12-31).
- In the host simulator (FX on, patch 34, 155 bpm, pinch off): live palm note and recorded
  playback both last one palm choke and peak within 0.3 dB (live −16.6, playback −16.9 dBFS),
  where before the live note held 90 ms and its recorded playback was a 19 ms blip, a gap and an
  un-muted root-only re-strike at the next step.

## ALGO dial: one ring of nine again (2026-12-30)

- The hand reported that scrolling forward from HOME past GLO (SETTINGS) wrapped straight back to
  HOME, so THE RIFF, THE CRATE and GRAVEYARD never appeared on a forward scroll; THE CRATE could
  only be reached by scrolling backward from GLO. Cause: `input()`'s `EN_ALGO` branch special-cased
  `NPAGE_SET` to `e > 0 ? 0 : NPAGE_LAST - 1` (the 2026-12-28 "ALGO leaves SETTINGS" change),
  splitting the dial into two loops: forward `1→2→3→4→5→6→1` and backward
  `1→9→8→7→6→9→8→7→6`.
- Fixed: the dial is one ring in both directions again, `p = ((int)set.page - 1 + e) % NPAGE_LAST`
  (with the negative wrap): forward `1→2→…→6→7→8→9→1`, backward `1→9→8→…→6→5→…→1`. ALGO still
  never acts on SETTINGS's rows (K1–K4 do); the 2026-12-28 decision that clockwise leaves SETTINGS
  for AMP STACK and counter-clockwise for GRAVEYARD is superseded.
- Tests: `tests/basic.txt` now walks a full forward lap from page 7 through 8, 9, 1..7 and a full
  backward lap from 1 through 9, 8, 7, 6..1, and SETTINGS's neighbours from GLO and during a scan
  (now page 7). **787 ok lines, 0 FAIL** (was 777).
- Docs: `docs/UI.md`, `docs/MANUAL.md`, `docs/RECORDS.md`; `app.c`'s header and `input()` comments.
- Verified: host `basic.txt` 787 ok lines, exit 0; `companion.txt` exit 0; `pack_check.py` 24
  checks; `crate_tool_test.py` pass; `store_test.mjs` 130 checks; `lfo_shapes_check.py` 6170
  checks; `track_test.py` 240 checks; `riff_test` 66 checks; `crate_test` 99 checks;
  `crate_flash_check.py` on `crate.bin` and `crate-same.bin`; `screens.txt` 15 shots unchanged.
  Device build `82E21590`: image **340048 B** (−16), `.ram_text` 16552 B, `.data+.bss` 81540 B,
  pool 294840 B, package 616816 B; web **184572 B** wasm. Installed on the FM-1 with the user's
  word (build `82E21590`, 2026-12-31; later superseded by `9C82E41E`).

## R8 slice 5: the factory bootleg pack (2026-12-30)

- A fresh FM-1's crate is no longer empty: the firmware compiles the first bootleg pack in — five
  complete `.spn` records with 240 × 140 1-bit sleeves — and writes them into slots 0..4 on the first
  boot.
- **Folds into R6's factory Setlist** (the 64 patches stay; the records start from five of their
  faces): slot 0 `THE RIFF` (SETLIST[0], 155 bpm, E PENTA, GALLOP/ANALOG, RIFF), 1 `BIG BOTTOM`
  (SETLIST[1], octave −1, 132 bpm, BOOM/666.8, BOTTOM), 2 `GOES TO 11` (SETLIST[2], 176 bpm,
  D-BEAT/BLAST, RIFF), 3 `STONEHENGE` (SETLIST[4], E NAT MINOR, 128 bpm, BOOM/666.8, RIFF), 4
  `SHREDDER` (SETLIST[18], E HARM MIN, 168 bpm, PUNK/ANALOG, LEAD). All five are 4428-byte sleeve
  records with 4-bar tunes; the table is in `spinal-synth/docs/RECORDS.md`.
- Sources: `spinal-synth/tracks/pack/NN-name.txt` (text + `COVER` line) and
  `spinal-synth/art/records/NN-name.png`. `spinal-synth/art/make_covers.py` cuts the sleeves from the
  app's own art (`band.h` `BAND_FACE`/`BAND_SKULL`, `stack.h` `STACK_SKULL`, `past11.h`
  `PAST_BITS[2]`, `art/splash-stone.png`); `spinal-synth/tracks/pack2c.py` builds each text with
  `tools/track.py` and writes `spinal-synth/pack.h` (`PACK_N` 5, `PACK_0`..`PACK_4`, `PACK_DATA[]`,
  `PACK_LEN[]`; 22140 B of const flash data).
- Seeding: `app_init` → `crate_seed_pack()` when `set.pack` is 0 and the crate holds no live and no
  buried record; each record is copied through `crate_buf` (the flash program's source must be RAM)
  and written with `crate_write_slot`, then `crate_scan()`. `set.pack` is set to 1: the pack is given
  once, so burying every record and clearing the graveyard leaves the crate empty across boots. The
  flag rides the two tail padding bytes SPN7 already had after the grid (offset 154):
  `sizeof(settings_t)` stays 156, the magic stays SPN7, saved grids keep every byte, and no reset is
  paid; an old record's zeroed padding reads 0, so an upgraded unit with an empty crate gets the pack
  on its first boot.
- Tests: new `spinal-synth/tests/pack_check.py` — sleeves vs `art/make_covers.py`; `pack.h` vs
  `tracks/pack2c.py`; each packed record vs `tools/track.py`'s build of its text; `tests/pack.txt` in
  a fresh host simulator (boot writes 5, THE CRATE wears record 0, PLAY, PRESET walks 1..4 and wraps,
  SAVE + reboot keep the sleeve, bury all + clear + reboot does not re-seed) — **24 checks, 0
  failures**. `tests/basic.txt` checks the fresh pack (`crate_live 5`) at the top, wipes it (new
  host-only `crate wipe`) for the R1–R6 sections, and wipes again after the `oldrec` reset seeded it:
  **777 ok lines, 0 FAIL**. The pack's own script also proves the upgrade path with the host-only
  `oldpack` command (a stored SPN7 record whose padding reads `pack = 0`): an empty crate gets the
  pack on its first boot, a crate with records gets none on top. `tests/crate_tool_test.py` checks
  the pack over SysEx (INFO live 5, slots 0..4 byte for byte, CLI put lands in slot 5): pass.
  `tests/store_test.mjs`: **130 checks, 0 failures**.
- Docs and shots: `docs/RECORDS.md` (the pack table and mechanism), `docs/MANUAL.md` (the factory
  records and the re-shot screens), `docs/UI.md`, `README.md`, `spinal-synth/README.md`,
  `site/landing.html` (later replaced, see the site section above), `AGENTS.md`,
  `spinal-synth/docs/plan-drafts/README.md`,
  `.github/workflows/release.yml` (runs `pack_check.py`);
  `spinal-synth/docs/img/screen-crate.png` and `screen-graveyard.png` re-shot from
  `tests/screens.txt` (15 shots; only those two changed).
- Verified: host `basic.txt` 777 ok lines, exit 0; `companion.txt` exit 0; `riff_test` 66 checks;
  `crate_test` 99 checks; `crate_flash_check.py` on `crate.bin` and `crate-same.bin`;
  `crate_tool_test.py` pass; `store_test.mjs` 130 checks; `pack_check.py` 24 checks;
  `lfo_shapes_check.py` 6170 checks; `tests/track_test.py` 240 checks. Device build `328551F9`:
  image **340064 B** (+22352), `.ram_text` 16552 B, `.data+.bss` 81540 B, pool 294840 B, package
  616816 B; web **184595 B** wasm. Flashed later as `328551F9`; superseded by `82E21590` and
  `9C82E41E`. The five records were put on the unit's crate with `tools/crate.py put` on 2026-12-31
  (slots 0..4, read back 5 live, 0 buried).

## Release 1.2 and GitHub Releases (2026-12-30)

- Release 1.2 is the first release published on GitHub. `.github/workflows/release.yml` was fixed
  first: its test step now builds the `build/records/*.spn` fixtures `basic.txt` needs (the same
  commands as `AGENTS.md`) and runs `spinal-synth/tests/lfo_shapes_check.py`. The manual's release
  card was updated to Spinal Synth 1.2, identity `FM-1_57010200`, package 616816 B, image 317712 B.
- Tag `v1.2` at commit `b09fba2` pushed; the tag-triggered **Build and attest firmware** workflow
  (run `52709785912`) built, tested, attested and published the release "Spinal Synth 1.2" with
  assets `spinal-synth-1.2.fwsc` (616816 B, sha256 `b5ccd461…`), `spinal-synth-1.2-app.bin`
  (317712 B), `spinal-synth-1.2.rfm1`, `firmware.json` and `SHA256SUMS`.
- GitHub Pages republished with `tools/publish_site.sh spinal-synth 1.2 <attested .fwsc>` (no local
  rebuild of the package): gh-pages commit `235fb3d` ("Site for spinal-synth 1.2 (from b09fba2)").
  The live site now says version 1.2, serves `store/` and `store/make.html`, and its
  `firmware/spinal-synth-1.2.fwsc` is byte-identical to the release asset.
- Device build numbers (local `tools/build.py spinal-synth --release 1.2`, build `2F171E14`): image
  **317712 B**, `.ram_text` 16552 B, `.data+.bss` 81540 B, pool 294840 B, package 616816 B. The
  hand's panel pass on 1.2 is pending.

## LFO preview: zero line and left anchor removed (2026-12-29)

- `lfo_preview()` in `spinal-synth/app.c` no longer draws the dim zero line across the middle of
  the LFO 1/2 waveform (`cv_rect(x, mid, w, 1, dim)` deleted) and no longer anchors the first
  column at the vertical centre: the first column draws only at its own sample's y (2 px tall), and
  later columns connect as before. That removes the vertical line on **TRIANGLE** and **SAW** (from
  the centre down to the bottom) and the same artifact on **SQUARE** (centre up to the top) and
  **S&H** (a ~16 px stub); SINE already started at the centre. The unused `dim` parameter was
  dropped from `lfo_preview()` and its call.
- `spinal-synth/tests/lfo_shapes_check.py` now also checks the preview in both colour modes: every
  pixel in the preview band (x 6..233, screen y 116..211) must be background or ink (never the dim
  zero-line colour), and the first ink column (x 6) must be exactly the first sample's two rows
  (screen y 164 SINE, 200 TRIANGLE/SAW, 128 SQUARE, 178 S&H). Now **6170 checks, 0 failures**.
- `docs/img/screen-lfo.png` re-shot (only that one of the 15 shots changed).
- Verified: host `basic.txt` 772 ok lines, 0 `FAIL`; `screens.txt` exit 0; `riff_test` 66 checks;
  `crate_test` 99 checks; `crate_flash_check.py`, `crate_tool_test.py`, `store_test.mjs` (129
  checks) and `lfo_shapes_check.py` pass. Device build `8ECE7849`: image **317712 B** (−16),
  `.ram_text` 16552 B, `.data+.bss` 81540 B, pool 294840 B, package 616816 B; web **165579 B**
  wasm.
- Installed on hardware with the user's word (2026-12-29): the FM-1 now runs build `8ECE7849`
  (fast install, restart confirmed). Read back after install: `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`,
  `no crash recorded`.

## LFO SHAPE waveform icons (2026-12-29)

- Twelve 16 × 16 waveform icons drawn in Aseprite as `spinal-synth/art/lfo-shapes.aseprite`
  (192 × 16 strip, layer `shapes`, palette black/white/red) and exported to
  `spinal-synth/art/lfo-shapes.png`, one tile per `mp[2][2]` state 0..11: SINE, SINE, TRIANGLE,
  TRIANGLE, TRIANGLE, SAW, SAW, SQUARE, SQUARE, SQUARE, S&H, S&H. Each tile shows the shape
  `lfo_shape_stop(p) = clamp((int)(p*4.0f/11.0f + 0.5f), 0, 4)` picks; state 11 is red
  (the value-11 highlight), the rest white ink on transparency.
- `spinal-synth/art/png2shapes.py` packs the strip into `spinal-synth/lfo_shapes.h` (`SHAPE_W`/
  `SHAPE_H` 16, `SHAPE_N` 12, `SHAPE_BITS[12][16][2]`, MSB first, 1 = ink), mirroring
  `png2meters.py` → `meters.h`. The existing `art/lfo-icons.aseprite` (the 3 DEST icons) is
  untouched.
- `app.c` includes `lfo_shapes.h`; `shape_icon()` draws `SHAPE_BITS[mp[2][2]]` on LFO 1/2 next to
  the `SHAPE K3 <NAME>` text (6 px after the name, body y 68, 16 × 16), white for 0–10 and the
  value-11 `red` for 11 (black ink under NONE MORE BRIGHT).
- New `spinal-synth/tests/lfo_shapes_check.py`: header-to-art parity plus 12 states × 2 colour
  modes × 256 pixels on the host screen = **6146 checks, 0 failures** (later grown to 6170 by the
  waveform-preview checks in the section above).
- Docs and shots: `docs/UI.md`, `docs/MANUAL.md`, `docs/img/screen-lfo.png` re-shot (only that
  shot changed among the 15), `spinal-synth/README.md`, `AGENTS.md`.
- Verified: host `basic.txt` (772 ok lines) and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66
  checks, 0 failures; `crate_test` 99 checks, 0 failures; `crate_flash_check.py`,
  `crate_tool_test.py`, `store_test.mjs` (129 checks) and `lfo_shapes_check.py` pass. Dev device
  build `23C7577B`: image **317728 B** (+480), `.ram_text` 16552 B, `.data+.bss` 81540 B, pool
  294840 B, package 616816 B; web **165771 B** wasm.
- Installed on hardware with the user's word (2026-12-29): the FM-1 now runs build `23C7577B`
  (fast install, restart confirmed). Read back after install: `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`,
  `no crash recorded`.

## LFO SHAPE wrap and inverted meters (2026-12-29)

- LFO page K3 SHAPE now wraps modulo 12 in the K1–K4 handler: S&H (11) → SINE (0) clockwise, and
  SINE (0) → S&H (11) counter-clockwise; the stored macro byte stays 0..11 and `lfo_shape_stop()`
  still maps it to the five shapes. `tests/basic.txt` asserts both wraps and the macro byte.
- Under **NONE MORE BRIGHT** (`set.glove`), the meters' empty segments now use `C_GRAY` (light grey)
  instead of the dark `C_LINE` so the black filled segments stay visible: fixed in `meter_row()`
  (pages 2/5 and LFO K1/K2), the LFO DEST mini meters, and `env_screen()`'s twelve-block meters.
- Docs updated: `docs/UI.md` and `docs/MANUAL.md`.
- Verified: host `basic.txt` and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66 checks, 0
  failures; `crate_test` 99 checks, 0 failures; `crate_flash_check.py`, `crate_tool_test.py` and
  `store_test.mjs` (129 checks) pass. Dev device build `4A9B522B`: image **317248 B**, `.ram_text`
  16552 B, `.data+.bss` 81540 B, pool 294840 B, package 616816 B; web **164271 B** wasm. Not flashed.

## Kit audition removed (2026-12-29)

- Turning the KIT row on SETTINGS no longer plays the D7 backbeat audition. The `aud_req` signal,
  its `AUD_EV` figure, `audition_start()` / `audition_run()` and the `app_render()` call are gone
  from `spinal-synth/app.c`; `settings_turn()`'s `SET_KIT` still cycles the face (`eng_kit`), marks
  dirty and speaks `KIT <name>`.
- `tests/basic.txt` now asserts a KIT turn produces no drum hits (`seqdrums 0`), no recorder state and
  no MIDI out. Docs updated: `docs/UI.md` and `docs/MANUAL.md`.
- Verified: host `basic.txt` and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66 checks, 0
  failures; `crate_test` 99 checks, 0 failures; `crate_flash_check.py`, `crate_tool_test.py` and
  `store_test.mjs` (129 checks) pass. Dev device build `9B35032E`: image **317168 B** (−576),
  `.ram_text` 16552 B, `.data+.bss` 81540 B, pool 294840 B, package 616816 B; web **164165 B** wasm.
  Not flashed.

## Icon-led macro meters (2026-12-29)

- The four macro rows on **OSCILLATORS (page 2)** and **RIFF & FX (page 5)** now draw a 24 × 24 1-bit
  motif from `spinal-synth/meters.h` at the row's left, followed by eleven chunky segments (16 px wide,
  2 px gaps, x 38–233) and the value right-aligned at x 234. The icon and all eleven segments turn
  the one red accent at value 11; empty segments are `dim`.
- Motifs, from `spinal-synth/docs/img/references/spinal-meter.jpeg`: `SHAPE` star, `DETUNE`
  lightning bolt, `XMOD` potion bottle, `BIG BOTTOM` shield, `TEMPO` hourglass, `CHORUS` cherry,
  `DELAY` gold ring, `REVERB` skull. The **LFO page's K1 RATE and K2 AMOUNT** use the same meter with
  the ninth motif, `METER_SWORD` (a sword). Source sheet `spinal-synth/art/meters.png` (9 tiles,
  216 x 24), generator `spinal-synth/art/png2meters.py`, generated header `spinal-synth/meters.h`
  (`METER_N` 9, 648 B of flash, no RAM). The row drawing is shared by `meter_row()`.
- Unchanged: page 1 portrait, ENV page, SETTINGS, THE RIFF, THE CRATE, GRAVEYARD; no spoken text,
  macro mapping, CC or record format changes.
- `spinal-synth/tests/screens.txt` now shoots pages 2 and 5 (`screen-osc.png`, `screen-riff-fx.png`, 15
  shots); `spinal-synth/docs/img/` carries both, and the LFO shots were re-shot for the sword. Docs:
  `docs/UI.md`, `docs/MANUAL.md`, `spinal-synth/README.md`.
- Verified: host `basic.txt` and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66 checks, 0
  failures; `crate_test` 99 checks, 0 failures; `crate_flash_check.py`, `crate_tool_test.py` and
  `store_test.mjs` (129 checks) pass. Dev device build `71F37189`: image **317744 B**, `.ram_text`
  16552 B, `.data+.bss` 81540 B, pool 294840 B, package 616816 B; web **164547 B** wasm. The earlier
  `0D845C10` build was flashed; `71F37189` is not flashed.

## Release 1.1 (2026-12-28)

- Release build `6A91B2B1` (`tools/build.py spinal-synth --release 1.1`), identity `FM-1_57010100`,
  package `spinal-synth/build/spinal-synth-1.1.fwsc` **616816 B**: app image **317136 B**,
  `.ram_text` 16552 B of 32768, `.data+.bss` **81540 B** of 98304, pool 294840 B of 344064.
  Release web build: **172566 B** wasm. The manual's release card carries these numbers, and
  `docs/img/screen-lfo.png`, `screen-lfo2.png` and `screen-env.png` were re-shot from
  `tests/screens.txt`.
- Verified on this tree: host `basic.txt` and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66
  checks, 0 failures; `crate_test` 99 checks, 0 failures; `crate_flash_check.py` and
  `crate_tool_test.py` pass; web and device release builds green.
- Installed on hardware with the user's word (2026-12-28): the FM-1 now runs release 1.1, identity
  `FM-1_57010100`, build `6A91B2B1` (fast install, restart confirmed). The site was published to
  `gh-pages` with `tools/publish_site.sh spinal-synth 1.1` (site build includes the refreshed
  manual and the 1.1 package). The hand's panel pass on 1.1 is still pending.

## Volume candle removed (2026-12-28)

- The volume candle is gone from every page: the draw block and the `candle.h` include are out of
  `spinal-synth/app.c`. Pages 2 and 5 keep the four macro rows, now with full-width 228 px bars and
  right-aligned values. LFO (page 3) uses the same full width: RATE/AMOUNT bars 228 px, waveform
  228 px, three DEST cells 72 px each with 6 px gaps. ENV (page 4) draws four framed cells 111 px
  wide with a 6 px gap. Volume still reads as the red `11` in the header past ten, the `VOL` number
  in the status strip, and the ONE LOUDER modal.
- `candle.h` and the candle art stay in the repo (the site favicon still reads `candle-flame-0.png`).
- Docs updated: `docs/UI.md`, `docs/MANUAL.md`, `README.md`, `site/landing.md`.

## ALGO leaves SETTINGS (2026-12-28)

- **Superseded 2026-12-30** (see "ALGO dial: one ring of nine again" at the top of this file): the
  clockwise→AMP STACK / counter-clockwise→GRAVEYARD exit split the dial in two loops; the dial is
  one ring of nine again. What stands: ALGO never acts on SETTINGS's rows.
- SETTINGS (page 6, opened by GLO) is a normal ALGO dial stop, but ALGO no longer acts on its rows:
  clockwise leaves for AMP STACK (page 1), counter-clockwise for GRAVEYARD (page 9). It still lands
  on SETTINGS from page 5 (+1) or page 7 (−1).
- K1–K4 remain the row-value knobs and SELECT walks the rows. While a Bluetooth scan is running on
  the BLUETOOTH row, SELECT picks the device (previously ALGO). HOME and the direct jumps are
  unchanged.
- Touches `spinal-synth/app.c` (`input()` encoder loop), `spinal-synth/tests/basic.txt`,
  `spinal-synth/docs/UI.md`, `spinal-synth/docs/MANUAL.md`, `spinal-synth/docs/RECORDS.md`.
  Verified: host `basic.txt` and `screens.txt` exit 0 with no `FAIL`; `riff_test` 66 checks;
  `crate_test` 99 checks; `crate_flash_check.py` and `crate_tool_test.py` pass; web and device builds
  green (device build `502DB70D`, image 317936 B, package 616816 B). Installed on hardware with the
  user's word: build `502DB70D` (2026-12-28), later superseded by `922D74F1`.

## Settled decisions (2026-12-09)

1. **Look — DECIDED 2026-12-09 (supersedes the earlier amber/crimson/cyan choice)**: strict **1-bit black-and-white pixel art**, to the references now in `spinal-synth/docs/img/references/`: `candle-meter-11.jpeg` (a vertical scale 0–9 with stacked numerals, the bar filling a burning candle — the home screen's level/macro meter, the flame marking the 10/11 territory above the numerals), `drums-tombstone.jpeg` (the drum kit with a tombstone beside it — the drums/sequencer screen, a tombstone per buried patch) and `logo-spinal-synth.jpeg` (the thrash logo: spiked letters, sparkle accents, dithered perspective extrusion — the boot splash and the site's front mark). One red accent is allowed, only in the past-11 moment ("ONE LOUDER" flash) — a nod to the base README's original line. SMELL THE GLOVE becomes the inverted mode (white-on-black flips to black-on-white: *none more bright*). Replaces: chicken-head dial, VU needle, amber glow palette.
   - Logo practicalities: the reference is 896×1200 and far too dense for a 240×240 panel — it gets redrawn, not downscaled, as a compact 1-bit mark (two stacked words, spikes, three sparkles, flat extrusion hint) that keeps the silhouette; `APP_SPLASH_RGB` in app.h is white (the Stonehenge splash shipped), with the red reserved for the past-11 flash.
2. **Scales**: six — minor pentatonic, natural minor, Phrygian dominant, harmonic minor, Dorian, blues. Key lock across all 27 keys.
3. **Live first**: the 27-key split (low keys = one-finger power chords, high keys = lead) + palm-mute and pinch-harmonic toggles ship before the sequencer.
4. **Engine — "Full Tap"**: the FM heritage is retired as the sound source. All patches come from the new PolyBLEP + tube-drive + ZDF-filter engine; FM survives only as one waveform inside OSC1 ("Metallic FM"). The template's FM voice and its ALGO-encoder behavior are dropped; EN_ALGO is remapped by the R4 UI.

## LFO & ENV redesign — settled and implemented 2026-12-18 (panel pass pending)

Redesign the old "ENV & LFO" page so LFO is a real LFO with selectable destination and ENV is a real amp ADSR. **Byte-identical constraint:** five macro pages, seven dial stops, seven ALGO stops, `SPN4`, 148 bytes, 20 patch slots — no new page slots, no record growth, no `SPN5`, no first-boot reset. Old records load untouched: their page-3 bytes read as LFO values, their page-4 bytes as ADSR. The 64 const `SETLIST` rows get their page-3/page-4 values re-set by ear on the panel.

### Pages
- **Page 3 — LFO**: `RATE · DEPTH · SHAPE · DEST` (retires FILTER & DRIVE).
- **Page 4 — ENV**: `ATTACK · DECAY · SUSTAIN · RELEASE`.
- **Page 1**: `SUSTAIN` → **`REZO`** — still resonance + env-2 depth. CRUNCH/REZO become the sole homes for cutoff/drive/resonance/env-2; drop the now-wrong `mp[2][…]` sync lines from CRUNCH/REZO.
- Pages 5–7 unchanged. Buttons: `LFO` jumps to page 3, `ENV` to page 4.

### LFO (page 3)
- **One shared oscillator** replaces LFO1 + LFO2.
- **RATE**: stops 0–3 tempo-synced — whole bar / half note / beat / eighth; stop 1 is exactly today's `bpm/120` wah sweep (keeps the "wah on beat" feel). Stops 4–11 free Hz, exponential ~2 → 400 Hz (the old GROWL top end).
- **DEPTH**: 0–11; cents for pitch, cutoff depth for filter, tremolo depth for amp. *(Superseded 2026-12-19: one amount per destination, see the DEST split below.)*
- **SHAPE**: sine / triangle / saw / square / S&H — five stops, name spoken on turn; S&H re-aims at the tempo edge when synced.
- **DEST**: FILTER / PITCH / AMP. **AMP is one multiply on the post-mix bus — global, not per voice.** GROWL/VIBRATO become pitch presets of this one LFO; WAH becomes its filter destination. *(Superseded 2026-12-19: all three run at once, AMP is per voice, DEST only selects what AMOUNT edits.)*

### ENV (page 4)
- Real amp **ADSR** replaces the hardcoded 2 ms / ~250 ms / 0.9 / ~28 ms envelope.
- **Live**: a held note hears the turn. ATTACK re-aims a rising ramp (`eng_env_refresh`), SUSTAIN walks a held voice toward the dial every sample, DECAY/RELEASE are re-read per block.
- Env2 stays the fixed pluck bending cutoff; its depth remains on REZO.

### DUCK — removed (2026-12-19)
- The old one-shot wah was retuned low and nasal, moved into `settings_t.rsv` with a SETTINGS row and a held `ENV + K1` combo — and the hand found it made DECAY/SUSTAIN read as a buzz and masked the amp envelope. Verdict on the panel: **remove it**. The engine's quack, the row, the combo, and every read of `rsv` are gone; the byte is a written-zero pad again (148 bytes, SPN4, no reset).

### DEST split and per-destination amounts (settled 2026-12-19)

- The one LFO keeps its shared phase, but its three destinations now run **at once**, each with its own amount (0–11). `DEST` (K4) is a three-way selector (`FILTER / PITCH / AMP`, icon + label) that only picks which amount `AMOUNT` (K2) edits; it no longer switches the others off.
- Page 3 macros: `K1 RATE · K2 AMOUNT · K3 SHAPE · K4 DEST`, over two halves: **1/2** = RATE + the `SHAPE K3` label above the waveform; **2/2** = the three icons with their meters + AMOUNT. `LFO` walks 1/2 → 2/2 → back where you came from; `ENV` toggles its page.
- **AMP moves into the voice** (per-voice tremolo, like filter and pitch). The kit is summed after the voices, so it is no longer tremoloed.
- **Record: SPN5**, 151 bytes: `settings_t` grows three bytes (`lfo_amt[3]`); `patch_t` grows the same three so all 64 Setlist rows carry all three amounts. One knowingly-paid reset of saved settings and the saved grid; the const patches survive.
- Icons: 1-bit gas mask (`FILTER`), ear with a sound spike (`PITCH`), speaker cab (`AMP`), drawn in Aseprite and converted like `candle.h`/`kit.h`.
- **Landed 2026-12-19:** `app.c` (three amounts + selector, the two-half walk, the icon and ENV screens), `engine.h`/`engine.c` (`P_LFAMT`/`P_LPAMT`/`P_LAAMT`, the tremolo moved inside the voice), `settings_t`/`patch_t` and SPN5, tests and docs. Host **529 assertions green**; screens 11; device build `9BA7D255`: image **284960 B**, `.ram_text` 16540 of 32768, `.data+.bss` 80788 of 98304, pool 286680 of 344064, package 616816 B; web 128139 B wasm. The three icons were drawn in Aseprite (`spinal-synth/art/lfo-icons.aseprite`, its PNG beside it), validated 100, and transcribed into `LFO_ICON`.

### Code touchpoints
- `app.c`: `PAGE_NAME`/`MAC_NAME`, `apply_macro` cases 0/1 (sync removal) and 8–15 (new params), DUCK row + combo, `rsv` load/save, default 0, host getters for the new macros.
- `dsp/engine.h` / `engine.c`: new A/D/S/R + L/R/D/S + amp-route params; one LFO phase; three destinations; global tremolo multiply; low-quack DUCK retune.
- `tests/basic.txt`, `tests/screens.txt`, `words.tsv`, `docs/UI.md`, `docs/MANUAL.md`: page names, turns, shots and spoken forms. `riff_test` untouched.
- `PLAN.md`: this section is the fold-in.

### Next: a 2-operator FM face (planned 2026-12-19)
- The WAVE byte has room for a fourth face, so DX-flavoured FM can ship with no record change. The design, the CPU question and the open questions are in `spinal-synth/docs/plan-drafts/R-FM2OP.md`; a 6-operator DX7 clone stays declined on the CPU gate and on settled decision #4.

### Verification
- **Code and docs landed 2026-12-18, DUCK removed 2026-12-19.** `dsp/engine.h`/`engine.c`: one LFO phase (synced stops 0–3, free 2–400 Hz; five shapes; filter/pitch/amp destinations with one global post-mix tremolo multiply), a real live amp ADSR replacing the hardcoded one, and no DUCK at all. `app.c`: page names/macros, `apply_macro` 0/1 sync removal and 8–15 rewired, shape/dest names spoken, `att/dec/sus/rel` host getters, all 64 Setlist page-3/4 rows re-set by hand. `tests/basic.txt` exercises the envelope by measured windows (fast vs slow attack −19.3 vs −43.2 dB, long release still ringing at 400–600 ms, short release silent, SUSTAIN walking −22.1 → −120 dB under a held note).
- **Green (after the removal):** host suite 466 assertions, 0 fail; screens (10 shots); `riff_test` 60 checks; device build `0604A777`: image 279580 B, .ram_text 16172 of 32768, .data+.bss 80788 of 98304, pool 286680 of 344064, `build/spinal-synth.fwsc` 616816 B; web 111785 B wasm. Removing DUCK gave back 468 B of image and 144 B of RAM.
- **Still owed, per D5:** the CPU headroom readout on the unit (one LFO + one post-mix multiply should be neutral or cheaper, but the gate is tight and nothing is claimed until measured) — **D4's panel read at the ship worst case came in at 34–52 %, mostly in the 30s, so the headroom question is answered with room**; still owed are the 64 Setlist modulation faces judged **by ear on the panel**, and a screen-reader pass on the new spoken forms. The package is ready at `spinal-synth/build/*.fwsc` — stop and ask before any install.

## Tempo: one truth, and the tap removed (2026-12-20, SPN6)

The clock had two homes and only one wrote both. The live `bpm` drives the sequencer; a patch stores it as the TEMPO macro byte `mp[4][0]` (eleven stops, 80 + 15p). The page-5/page-7 K1 knob and MIDI CC 36 updated both, but the SETTINGS TEMPO row and PLAY's tap-tempo updated only `bpm` and marked nothing dirty — so SAVE TO stored a stale byte, a patch reload snapped the tempo back, and power forgot the row's number. (The hand's report: "PATCHES aren't saving correctly. For example, tempo is not saved.")

- **Tap tempo removed** (the row's knob is the clock's editor, and PLAY is the needle on every screen again).
- **`tempo_set()` is the one door** for the row, the knob and CC 36: clamps **40 … 245**, sets the engine, mirrors the nearest knob stop into `mp[4][0]` and marks dirty. The patch byte quantizes the row's finer number (40–79 saves as 80).
- **The record is SPN6** (152 bytes: the new `bpm` byte filled the old pad) and its tempo wins at boot over the patch's, like kit and pattern. One knowingly-paid reset.
- Tests: row tempo survives SAVE + `reboot`; the TEMPO byte rides a user-bank face out and back; PLAY starts the grid on the TEMPO row; an SPN5 record is refused at the magic gate.
- **On hardware 2026-12-20 (build `A71889D9`, installed with the user's word):** clean boot (`no crash recorded`, `sound back: ready`), the reader said `SPINAL SYNTH. OCTAVE +0. WAVE RIFF` (the SPN6 reset once, as paid for), and the hand's panel pass on the tempo row came back **"pass"**.

## THE RIFF page re-faced (2026-12-21, after 1.0)

Page 7 stops being the grid's picture: the 64-step scroller, its cursor, the kit's tombstone and the
KIT/DRUMS/TEMPO/BAR column are gone. The body is now the band as one 1-bit halftone portrait
(`docs/img/references/band.jpeg` and `band-skull.jpeg` → `art/jpg2band.py` → `band.h`, 240 × 196,
face and skull bitmaps on one grid; the skull is the real skull reference now, not a hollowed face). K1–K3 wipe the left/middle/right figure face → skull as a meter (a hard line, skull above it,
the skull filling from the forehead down; K1 from the clock, clean at the knob's bottom 80 and
full skull at 245); K4 hangs 47 fixed sparkles over the band, four-point stars twinkling on
their own phases with count and arm length from the knob, the page repainting ~11 times a second only
while K4 > 0. The dot-gradient paper is dropped (components under 3 px filtered) and the three thirds
carry their own ink cuts, feathered at the seams (the left figure's nose and right eye wash out at the
middle's cut). The header's far right carries the transport
(play triangle stopped, pause bars running); the status strip stays. The four knobs keep their page-5
functions (TEMPO/CHORUS/DELAY/REVERB) — the picture is a second reading of them, not new controls.
Host 587 assertions green, screens 27 shots, `riff_test` 60; the skull is the user's generated skull
portrait, cut like the face, and either reference swaps by replacing the file in
`docs/img/references/` and re-running `art/jpg2band.py`. Installed on the unit as each landed (the
user's word for every write): `7A0EE498` (the real skull) and `C95EF3EE` (the meter wipe), both
booting clean (`no crash recorded`); the panel's verdict on the sparkles was "great".

## The AMP STACK page re-faced (2026-12-22)

Page 1 stops drawing the four macro rows and the candle: its body band is a 240 x 196 1-bit
portrait (`stack.h`) and the four knobs transform it, the way page 7's band turns skull.

- **Art:** `art/jpg2stack.py` reads the hand's references -- `amp-stack-skull.jpeg` (the same head
  skulled) and `amp-stack-clown.jpeg` (the same head as a clown) -- crops each to the band's grid
  and cuts each at its own cut (skull 150, clown 128: tuned side by side with the reference so the
  halftone, the jaw and the clown's nose survive). The halftone is kept whole: the paper's dots
  are the reference's own texture, and the shape-guessed cleanup before it left speckle where the
  figure's edge was guessed. Both share one grid, so the page can mix them row by row. The face
  reference (`amp-stack.jpeg`, cut 120) was removed on 2026-12-23 by the hand's word: the skull is
  the whole portrait now, and the diagonal effect takes the face's place.
- **The knobs:** `CRUNCH` tears ten-pixel diagonal bands on the skull (constant `x + y`); the odd
  bands slide ±`c/3` px along the band's normal (0 px at 0–2, ±1 at 3–5, ±2 at 6–8, ±3 at 9–11 —
  the K2/K3 scale), so 0–2 is the clean skull and 3–11 tears it. Re-cut 2026-12-23, replacing the
  bottom-up face → skull wipe;
  `REZO` tears ten-column bands vertically (the mirror of `SHRED`'s ten-row bands sideways);
  `VOLUME` reveals the clown from the bottom up (`STACK_H - v*STACK_H/11`), drawn over whatever
  CRUNCH has underneath. No dither anywhere: the picture is cuts and shifted bands.
  GLO's NONE MORE BRIGHT does not reach this page (nor THE RIFF's): an inverted halftone
  reads as mud, so the portrait pages keep the blackout by the hand's word (2026-12-22).
- **Retired from this page only:** the four macro rows and the candle; pages 2-5 keep them, and
  the reader still speaks every turn.
- **Checks:** host **587 assertions green**, screens re-shot (page 1's two manual shots and
  their alt text updated), `riff_test` 60. `docs/UI.md` §2 notes page 1 as the shared layout's
  exception. Device `05ECFA46`: image **315468 B**, `.ram_text` 16552 of 32768, `.data+.bss` 81236 of
  98304, pool 286680 of 344064, package 616816 B.
- **CRUNCH re-cut 2026-12-23 (diagonal band tear):** `app.c`'s `amp_screen()` drops `kline`;
  `dtear = c/3` and per pixel `dband = (x+y)/10`, sampled at `(x+d, y+d)` with
  `d = (dband & 2) ? -dtear : dtear`; K2's vertical tear, K3's row offset, K4's clown overlay and
  CRUNCH's audio are unchanged. First landed build `4438D1F2`: image **315548 B** (+80),
  `.ram_text` 16552 of 32768, `.data+.bss` 81236 of 98304, pool 286680 of 344064, package 616816 B;
  installed on the unit with the user's word (boot logged `no crash recorded`; the reader said
  `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`).
- **Face removed 2026-12-23:** by the hand's word the mustache portrait is gone —
  `docs/img/references/amp-stack.jpeg` deleted, `FACE` dropped from `art/jpg2stack.py`, and
  `stack.h` holds `STACK_SKULL` and `STACK_CLOWN` only (both bitmaps byte-identical to before).
  `amp_screen()` now reads `STACK_SKULL` as the whole portrait, with K4's clown overlay unchanged,
  so CRUNCH 0–2 is the clean skull and 3–11 slides the odd diagonal bands ±1..±3 px. Host **587
  assertions green, 0 FAIL**; screens re-shot and inspected at CRUNCH 0/1/2/3/6/9/11 (0–2 identical
  clean skull, 3/6/9/11 shifting, K2/K3/K4 still compose); `docs/img/screen-ready.png` and
  `screen-playing.png` refreshed; `riff_test` 60 checks, 0 failures. Device build `6B693AE5`:
  image **309596 B** (−5952), `.ram_text` 16552 of 32768, `.data+.bss` 81236 of 98304, pool 286680
  of 344064, package 616816 B. Web build (2026-12-23, with `~/emsdk/upstream/emscripten` on PATH):
  `1443 warnings generated`, `emu parts: resample midi port`, `spinal-synth/build/emu (155382 B wasm)`,
  exit 0. Installed on
  the unit with the user's word: the boot logged `no crash recorded` and the reader said
  `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`.

## The recorder sounds like the hand (2026-12-23)

From play: while REC was active, tapped-in notes sounded louder than the grid's playback, so the
recorded sequence did not sound like the audition. Four causes, all fixed:

- **Power-chord fifth on playback (the `+` flag).** Live `key_strike()` plays the bottom ten keys
  as a power chord (root + `root + 7`), but `rec_strike()` wrote the root only and `seq_edge()`
  played one note. `riff_step.art` gains `R_FIFTH = 32` and the text grammar a `+` token
  (canonical order pitch, ratchet, mute, tie, accent, `+`; `riff_set_ratchet()` now preserves the
  bits outside the ratchet pair). `key_strike()` passes `is_chord_key(k)` to `rec_strike()`;
  `midi_in()` records without it. Playback's `seq_strike()` plays root + fifth and `seq_hush()`
  releases both (`seq_held5`). No record change (SPN6, 152 bytes; old grids have the bit clear).
- **Quick taps are no longer palm mutes.** `rec_release()` no longer writes `R_MUTE` on a release
  under 90 ms (and `rec_t_of[]` is gone); `m` comes only from the FX toggle being on at the
  strike. The live palm gate is unchanged.
- **REC's audition no longer double-strikes a held note.** The tie watcher writes `R_TIE` at the
  step edge after `seq_off` had already been scheduled from the gate; at the edge the tie branch
  struck again and stacked voices. `seq_edge()` now records `hand_tie` and skips the re-strike for a
  tie it just wrote from the held hand note; if the sequencer is already sounding that pitch it
  extends `seq_off` instead; `seq_walk()` skips `seq_hush()` while the hand still holds the pitch
  being recorded.
- **Pitch as struck.** `rec_pitch()` writes a degree only when the note lies inside the tonic
  octave's scale window; notes below or above it (plus the unlocked board and BOTTOM) are stored as
  absolute notes (`0x80 | note`), so playback plays the pitch that was struck instead of clamping
  into the window's edge.
- **Measured (host sim, patch 0, LFO/FX zeroed, DRUMS NONE):** live low key k3 peak −13.7 dBFS;
  REC audition −14.1 dBFS with one note-on (was −11.0 with three stacked note-ons); playback of
  the recorded grid −13.4 dBFS / RMS −27.2 dBFS (was −19.5 / −33.2). Before the fix live low key
  vs recorded playback was −14.8 vs −20.4 dBFS. A 40 ms tap records `1` (art 0), not `1m`
  (art 257); FX on at the strike records `1m`.
- **Tests:** host **594 assertions green, 0 FAIL** (was 587); `riff_test` **66 checks, 0 failures**
  (was 60); screens re-shot with no tracked shot changed. New: `riff_test`'s `1+`, `F#3r3m^>+`,
  refused `1++`/`.+`/`+1`/`1+2`, canonical `5r2m^>+`, fullest-grid tokens; `basic.txt`'s take is
  `1 1r2 1 1^ 1^ 6>`, FX-only `1m`, chord key step `0xB7 | R_FIFTH` with USB out `90 43 64` +
  `90 4A 64`, and a held note across two edges keeping `seqhits 0`.
- **Device build `A08D39E5`:** image **309760 B** (+164), `.ram_text` 16552 of 32768,
  `.data+.bss` 80724 of 98304 (−512: `rec_t_of[]` gone), pool 286680 of 344064, package 616816 B.
  Web build runs (`emcc` at `~/emsdk/upstream/emscripten`, on PATH: `spinal-synth/build/emu`,
  155382 B wasm, exit 0). Docs: `spinal-synth/docs/RECORDS.md` grammar
  (`+`), `riff.h` header, `app.c` comments. Installed on the unit with the user's word: the boot
  logged `no crash recorded` and the reader said `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`; the hand's
  panel check of the recorder came back "Records is good."

## Core concept

- **Sound**: massive dual-oscillator analog growl, tube-amp saturation, shredded FM leads, stadium bass, arena reverb. 6-voice polyphony + a 3-voice "BIG BOTTOM" Super-Unison mono/legato path with glide.
- **UI**: every major macro reads **0.0–11.0**, shown as the **candle meter** (the reference art: stacked numerals, the bar is the candle, flame above at 10/11); 5 pages on encoders EN_K1–K4, all in 1-bit black-and-white pixel art; past-11 triggers screen shake, the one red accent, extra saturation + stereo width, and all chassis LEDs.
- **Signature features**: SMELL THE GLOVE blackout (SHIFT+K4), SPONTANEOUS COMBUSTION mutate (SHIFT+K1), built-in 64-step riff sequencer with power-chord mode, palm-mute gate and ratchets, scale lock, 64 factory patches ("The Setlist").

## The signal path (per voice)

1. **OSC1 "NIGEL"** — PolyBLEP: saw, square/PWM, sync-sweep lead, metallic FM; continuous wave-shape morph.
2. **OSC2 "DAVID"** — ±24 semitones + fine cents detune; cross-mod / ring-mod toggle.
3. **SUB "DEREK" (BIG BOTTOM)** — −1 / −2 octave square/triangle with independent drive.
4. **Tube drive** — asymmetric tanh / soft-clip pre-amp, before the filter.
5. **Filter** — switchable 4-pole ZDF transistor ladder LP + 2-pole BP/HP, self-oscillating resonance.
6. **Envelopes** — Env1 (amp), Env2 (filter/pitch), snappy exponential ADSR; "Exploding Drummer" velocity→noise-burst transient.
7. **LFOs** — LFO1 tempo-synced (vibrato / wah / S&H); LFO2 audio-rate growl FM to 400 Hz.
8. **Master FX "STONEHENGE"** — 80s stereo chorus, ping-pong tape delay (feedback high-cut), hall/shimmer reverb, brickwall limiter.
9. **The 11 stage** — past 10.0: extra harmonic saturation + stereo widening; master volume to 11 rides `APP_GAIN` / `plat_master` (0–4096).

## Encoder map (5 pages)

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1. AMP STACK (HOME) | CRUNCH (cutoff + tube drive) | SUSTAIN (resonance + env decay) | SHRED (unison detune + FM/sync) | VOLUME (0–11) (master drive + arena FX) |
| 2. OSCILLATORS | Osc 1 shape | Osc 2 pitch / detune | Cross-mod / sync | Big Bottom (sub mix) |
| 3. FILTER & DRIVE | Cutoff (0–11) | Resonance (0–11) | Env 2 depth | Tube overdrive |
| 4. ENV & LFO | DRUM (velocity noise-burst transient) | WAH | GROWL (audio-rate FM) | VIBRATO |
| 5. RIFF & FX | TEMPO (bpm, 80–245) | CHORUS | DELAY | REVERB |

The table mirrors `MAC_NAME` in `app.c` — that is the source of truth; the full screen-by-screen audit,
including what each turn does in the engine, lives in `spinal-synth/docs/UI.md` (synced 2026-12-16).
UI slice A (2026-12-16) grew the screens to seven around this table: **ALGO is the screen dial**
(SETTINGS exempt — there it turns rows), **SEQ jumps to page 7 THE RIFF** (K1–K4 there wear page 5's
four slots), **ENV jumps to page 4**; the held-button combos (SEL combustion, HOME mode, SEQ filter,
FX wave) and the PRESET patch walk land with slice B — `docs/UI.md` §0–§4 is the transcript.
The page-3/page-4 rows above are superseded by the **LFO & ENV redesign (settled 2026-12-18)** section near the top: page 3 becomes LFO, page 4 becomes ENV, page 1's SUSTAIN becomes REZO, and DUCK moves to a SETTINGS row + held `ENV + K1`.

## Milestones

_R1 done (2026-12-09, host tests green, device builds — the CPU gate got its hardware run at last 2026-12-11, see Top risk: failed as written, mitigation ladder there).
R2 done (2026-12-09, host tests green incl. bounded self-oscillation; K1–K4 placeholder macros live).
R3 done (2026-12-09, host tests green: FX-zero passthrough exact, bounded wall at 11, pool 254040/344064;
EDIT-held FX page is a placeholder for R4's RIFF & FX page; FX tap tempo at 140 bpm until R5 owns it)._

### R1 — Voice engine skeleton ✅
- Static voice allocator: 6 poly + 3-voice Big Bottom unison/legato mono with exponential glide.
- OSC1/OSC2/SUB per the signal path above; PolyBLEP, morphing, ring/cross-mod.
- Q15/Q31 fixed point throughout; pre-allocated LUTs (`sin_lut`, `tanh_lut`); zero malloc in the audio callback.
- **Gate: this milestone ends in a real CPU measurement** (`plat_cpu_pct`), target < 65% at full polyphony *before* FX. Fallbacks if exceeded: unison to 2 voices, 2-pole-only mode, cheaper osc morphing.
- Verify: host sim 440 Hz sweep, waveform dump tests in `spinal-synth/tests/basic.txt`.

### R2 — Filter, drive, envelopes, LFOs ✅
- Asymmetric tanh tube pre-clip; 4-pole ZDF ladder LP + 2-pole BP/HP, self-oscillating.
- Env1/Env2 exponential ADSR + velocity noise-burst transient; LFO1 (tempo) + LFO2 (audio-rate).
- Verify: step-response and sweep tests; re-check the CPU budget.

### R3 — Arena FX + the 11 stage
- Chorus, ping-pong delay, Stonehenge reverb, brickwall limiter (Q23 output never hard-clips).
- The 10.0→11.0 saturation/widening boost; master-to-11 on the physical pot.
- Verify: null test (FX at minimum = passthrough); limiter behavior on hot input.

### R4 — Candle UI + live riff features — ✅ (host 2026-12-09; the candle sprite 2026-12-10)
- Done procedurally: macro pages 1–5 on K1–K4 (EDIT walks, HOME returns), candle meter with two-frame flame, red past ten, screen shake (past-11 + combustion), SMELL THE GLOVE invert (GLO), COMBUSTION (LFO), filter mode (SEQ), scale lock (SEL) + modes (ENV) + key (SELECT), power chords, palm-mute gate, pinch squeal, VOLUME trim under the pot. Settings SPN2 (the record is SPN3 since R5's slice D, below); splash white.
- Sprites: the Stonehenge boot splash SHIPPED (art/splash-stone.png → art/png2splash.py → splash.h, held 2 s at boot). The candle is now a sprite too: art/candle.aseprite (wax + wick on one linked cel, two flame frames, tag "flicker") → three layer PNGs → art/png2candle.py → candle.h; the wax is one 1-bit mask tinted per row by the level, the numerals 0–9 are stacked in the mask, and the flame's two frames are drawn above nine. app.h now sets APP_CANVAS_PX to 240×152: gfx.c's 144-row default was silently clipping the body band's foot.
- **Past eleven: the stones come down** (2026-12-10, references `docs/img/references/past11-*.jpeg`). MASTER crossing 10.0 on the house scale fires a full-width modal over the body band: the roadie and his exclamation, the lintel coming loose, the collapse, the dust. The four poses are the references themselves — art/jpg2past11.py crops each to one shared camera (0,140..1024,790, the band's own aspect), area-reduces it to 240 x 152, thresholds it and drops the lonely cells JPEG leaves → past11.h (18 KB). Dwell 300/170/90/420 ms = 980 ms, the header captioned ONE LOUDER. Strict black-and-white — no red inside the modal (the meter, the "11" and VOL keep the only red). It fires once and only rearms when the pot drops back below 9.5, so riding eleven shakes the dust instead of replaying the gag; the keys band stays live and audio never stops. Host tests: `expect modal` / `expect modalf` and shots `past11-1..4.png`. (A hand-redrawn 72 x 51 take of the same four poses survives as art/past11.aseprite + its PNGs; it cost 1/10th the flash and lost the cracks, the dust and the exclamation, so the conversion won.)
- Live play: 6-mode scale lock across 27 keys, low-key power chords, high-key lead, palm-mute + pinch-harmonic toggles.
- Verify: scripted host-sim tests for every macro mapping and scale membership (27 keys × 6 modes); `tests/screens.txt` for the pages.

### R5 — Riff sequencer — done (grid, clock, recorder, 8-lane kit, SPN3, settings page, the grid's screen: slices A–F, 2026-12-12)
- **Done: the grid and its grammar.** `spinal-synth/riff.h` — 64 steps of {pitch, art} (128 bytes), the text the firmware, `tools/track.py` and the record pages all share: positional one token per step, `.` rest / `1`..`7` degree / `C4` `F#3` `Bb2` absolute, articulation `r2 r3 r4` ratchet, `m` palm mute, `^` tie, `>` accent, written canonical so any way of typing a riff is one text; a rest carries none. Drums are named auto patterns (`DRUMS GALLOP`), not a per-step lane. Tests: `spinal-synth/tests/riff_test.c` (60 checks, standalone: `cc -O2 -Wall -Wextra -I spinal-synth -o /tmp/riff_test spinal-synth/tests/riff_test.c`) and the simulator (`riff TEXT` / `riff_eq TEXT`, `expect riff_bad|riff_len|riff_match|riff_stepN|riff_ratN`).
- **Done: the clock and the kit.** The grid walks itself **inside `app_render`**: the block is rendered in runs that end on each step edge, so a hit lands on its sample rather than its block; swing shifts the `e`/`a` inside the pair and leaves a bar exactly sixteen sixteenths long; the gate is a length; `r2..r4` divide the step evenly; `m` chokes to a fifth of it; `^` reads forward, so the let-go is scheduled when the note is struck (asked at its own edge, the envelope would already be gone). Degrees come from the lock — tonic, mode, OCT's octave, climbing to a tenth — so the grid cannot play a wrong note either. PLAY starts and stops it, `app_panic` stops it, and the band's foot carries a sixteen-tick bar cursor. `dsp/engine.c` grew the kit: swept-sine kick (132→44 Hz), banded noise over an 188 Hz shell for the snare, crossed-noise hat — no samples, no tables, summed into the stack **before** the arena so the drums are in the room with the guitars. Struck alone at full velocity: kick −16.6, snare −19.8, hat −26.3 dBFS; a bar of gallop by itself peaks −12.3.
- **Decided 2026-12-10, live recording and the kit** — full working paper: `spinal-synth/docs/plan-drafts/R5-RECORD.md`. In short: **REC punches in over the rolling grid** (no count-in; a strike replaces only the step it lands in; held REC clears the bar), and the grammar's four articulations are captured from the hand — degree from where the note falls, `r2`/`r3` from how many strikes land inside one step, `m` from the ~90 ms pick gate, `^` from a key still down at the next step, `>` from velocity. **The kit goes to eight synthesized lanes on the GM key map** (kick, snare, clap, tom, closed/open hat, ride, crash) with a `KIT` name for character (ANALOG, PUNK, BLAST, DISCO) — Felucca's *concept* only, never their sample pack, whose two licence statements contradict each other. **GLO becomes a global settings page** (colour, Bluetooth, tempo/tap, kit, clear) and the SMELL THE GLOVE invert moves onto it as a line; **SPN3** puts the grid in the settings record and lets the saved settings reset once. Slice C waits on the still-unmeasured CPU gate.
- **Done: the recorder (slice B, 2026-12-11).** REC in, the grid rolls from the top, every strike replaces only the step it lands in; the grammar's four articulations come off the hand — degree by inverting `seq_note_of` (absolute `C4` when the lock is off), `r2`/`r3`/`r4` by counting strikes that land in one step, `m` by the ~90 ms release window (the same one the palm gate uses) or the FX toggle at the strike, `^` by a tie watcher that runs at the step edge **before** the clock reads the step (written after, it was always one step late — found by the tests), `>` at velocity ≥ 110. One writer (`rec_strike`) hooked at the top of `key_strike` and in `midi_in`, so an external controller records onto the grid for free and a power chord's fifth never double-records. Held-REC's clear is `rec_clear` (the button arrives with slice E's swap; until then the script drives it: `rec on|off|clear`, `riff_now` dumps the take as text). The REC LED lights while armed. **The CPU gate finally has its readout:** hold EDIT and the header shows `plat_cpu_pct()` (+xruns) — scripted as `expect cpu`, the real numbers need one hardware session. Tests: the recorder section punches five scripted takes at 80 bpm (187.5 ms sixteenths: `1m 1r2m 1 1^ 1^ 6>` in one pass round-trips to canonical text, punch-in spares the other 63 steps, REC-out freezes the grid, a cleared grid still records — `seq_here` lies when nothing has struck, so the recorder computes its step from the position itself). Host suite green: 169 assertions, 40522 ms simulated; `riff_test` 60 checks untouched (no grammar change); screens green (`screen-rec.png`). Device image 268800 B (+1408), RAM .data+.bss 78900 of 98304, pool 257880 of 344064 unchanged; emulator 94746 B wasm. Working paper: `docs/plan-drafts/R5-B-RECORDER.md`.
- **Done: the eight lanes and their names (slice C, 2026-12-11).** `dsp/engine.c`'s kit grew from three voices to eight, on the GM percussion map (kick 36, snare 38, clap 39, tom 45, closed hat 42, open 46, ride 51, crash 49): a lane is one slot — a falling envelope, a body that may sweep (kick/tom), and noise dressed by one of four shapes (the stick's click, the shells' band, the metal's crossed top, the crash's dull wash) — and the clap is three bursts re-hitting their own envelope 8 ms apart, no samples anywhere. A **KIT** is eight sets of numbers on those voices, not new oscillators: ANALOG (the stadium: the three old voices untouched — kick struck alone still lands at its −16.6 dBFS — plus five new lanes), PUNK (short, dry, the ride out of the room), BLAST (everything close and hard), DISCO (loud hands, an open hat with its breath kept). A strike copies its kit's row into the slot, so the render reads only RAM and the tables stay in flash. The patterns went from three one-bar masks to a **per-lane table over the grid's whole four bars** (`DRUM_L[pattern][lane]`, uint64), which is what puts a fill in bar four without the format growing a drum lane: the gallop's tom run, the punk's four-roll, the d-beat's closing two, and a crash on the loop's top. Channel 10 of any cable now strikes the kit through the same map (never a keyboard voice, never a grid step, no releases — drums fall on their own), which is exactly what R8's MIDI out will address. Script: `kit NAME`, `drum <lane> [vel]` (eight names, `hat` still means closed), `panic` runs `app_panic` through the script so a measure can start from silence, and `expect kit|gmN|seqdrums` watches it. Tests: +34 assertions (203 green): the kit names round-trip, the GM map answers for all eight notes and 37 for none, ch10 opens exactly its lane and no voice, all eight lanes are audible struck alone (and together they still peak −9.0, the wall unbothered), and the 64-slot patterns count through a whole loop — 42 gallop sixteenths with the fill, 36 punk, 23 d-beat, all arithmetic at 155 bpm. Three traps found on the way: grouped braces in a flat struct's initializer shift every field silently (the kit table was all zeros until written flat), `0xFFF0` is twelve bits not four (the punk fill was a run from the 'and' of 2), and a pattern's bar four is the **most** significant group, not the least. Host render cost, `tests/engbench.c` extended: the eight lanes struck every block are ~175 ns/sample — about one sixth of one voice; the kit is cheap exactly as the working paper guessed. Device image 271444 B (+2156), .ram_text 15576 of 32768 (drum_sample grew 44 B in .app_ram, still RAM-calls-only), RAM .data+.bss 80692 of 98304, pool unchanged; emulator 97241 B wasm.
- **Done: SPN3, the grid in the record (slice D, 2026-12-11).** `settings_t` went 16 bytes to **144**: magic, the fields as they were (`rsv` spent on the two new names), then the **grid itself** — `riff_step riff[64]`, the same 128 bytes the text grammar writes, so a saved take is the bar, not an encoding of it. `SET_MAGIC` is `"SPN3"`; nothing migrates (the decisions' one knowingly-paid reset): an SPN2 record fails the size check and defaults, key/mode/page reset once with it. The grid moves **at SAVE, not at every strike** — `B_SAVE` copies the live `riff[]`, the pattern and the kit face into the record before it writes; the script's `riff`/`kit`/`drums` words mark it dirty, since typed ink is ink. `settings_apply()` (boot, and `app_file_changed`) makes the record the instrument: **type a riff on the computer, send the settings file, the board holds it** — R8's cheapest part, no new protocol. The simulator needed a new honesty: host statics walk across `reboot`, so a persistence test could pass on RAM that never left — the app now implements the harness's `app_host_reboot` hook (first app in the repo to), forgetting clock, recorder, grid, kit and pattern the way power does. Grid bytes need no load gate: `seq_note_of` clamps everything (riff.h never trusted its input either). +12 assertions (215 green): a DISCO / D-BEAT / written-bar record round-trips through `reboot` — kit, pattern and grid text all come back out of the flash buffer, the clock does not. **On hardware the same day (build 13DF6FA4, installed with the user's word):** the old SPN2 record defaulted on first boot exactly as the decisions paid for, OCT +2 + BOTTOM + a page walk came back through SAVE, a real power-off and a restart — screen reader read `OCTAVE +2. WAVE BOTTOM` — and the boot logged no crash. `docs/MANUAL.md`'s two SAVE lines now tell the truth about what SAVE keeps (slice E rewrites the manual whole regardless).
- **Done: the band's page and the button swap (slice E, 2026-12-11).** The sixth screen, opened by **GLO** (EDIT's walk stays inside the five macro pages; GLO's light shows the page is up). **SELECT walks the six rows; ALGO and K1–K4 turn the row under the cursor; PRESET stays the wave.** Rows: **COLOUR** (the old GLO invert — NONE MORE BLACK / NONE MORE BRIGHT, `lcd_fill` lands whole), **BLUETOOTH** (off its second-purpose hold, now a row: a knob flips `ble_off`, and on that row a **REC press** runs the device list — look, ALGO picks, press connects, press lets go; `ui.looking` walks off when you leave the row or page *(corrected 2026-12-14 against `app.c`: it does not — only the second REC press or power clears it, and while `looking` the ALGO is the device picker on every screen; making the leave stop the scan is an R6 to-do)*), **TEMPO** (knob ±1 in 40..240; **PLAY is not the needle here — it taps time**, two taps set the beat between them, and a held-then-walked number comes back arithmetic: clamp 40, clamp 240, −195→45), **KIT** and **DRUMS** (the two names, cycling, both riding the slice-D record), **CLEAR RIFF** (turns nothing; it says "HOLD REC"). **REC is the recorder's now:** a tap punches in/out (REC lights), a one-second hold clears the bar first — the decisions' whole undo story, cost no new control. Held-REC-release does not also toggle; ~~leaving the BT row mid-scan stops the scan~~ — see the correction above: it does not (the claim was tested against the code 2026-12-14; only the second REC or `app_host_reboot` clears `ui.looking`). `app_host_reboot` forgets the cursor, the half-tap, and `ui.looking` too, so the reboot tests stay honest. +37 assertions (252 green, 0 fail): the page walked to its end, `glove.png` re-shot as the invert, a new `page6.png`. **On hardware the same day (build 06DEBC8F, installed with the user's word):** GLO opened and shut the page (light and all), SELECT walked to KIT and a knob turned the face (ANALOG → PUNK, both spoken), REC tapped REC IN/OUT with the clock following, PLAY stopped it, and held REC fired `REC CLEARED` at the second — the record survived the install untouched (booted OCT +2 / BOTTOM, no crash). `docs/MANUAL.md` (REC/GLO rows, a settings-page subsection + screenshot, section 5's Bluetooth prose), `words.tsv` (+5 spoken forms), and `tests/basic.txt`'s moved `tap REC`/`tap GLO` lines all tell the same story in this commit; the R6 ship pass still owes the manual's full rewrite. `app.c` grew the page, not the engine — engbench unchanged, `.ram_text` still 15576.
- **Done: the grid's own screen (slice F, 2026-12-12).** ALGO's lens: the knob the FM era left behind now opens the bar as a picture over any macro page — sixty-four columns three pixels wide, each note at its own height in the bar's window (24 semitones, fitted to what the grid reaches), the grammar's four marks as shapes (a tie a carried dash, a mute thin, an accent reaching a pixel into the gap, ratchets a tick-lane of their own), and the cursor **is** the beat: a gray stripe through the column now sounding and the foot ticking, driven by `seq_bar` so it walks even over a bar of rests, hand or no hand. Below it the kit and its tombstone — `art/jpg2kit.py` cuts `drums-tombstone.jpeg` to its own bounding box and area-reduces to its native ~5.5-pixel grid (128 x 79, drawn 1:1, 1264 B), lonely JPEG cells dropped like past11's; the ink rides `fg` so the glove invert takes it whole. An info column at the art's right says KIT, DRUMS, TEMPO, and BAR n/4 (REC IN while the recorder is armed). A lens, not a page: `set.page` never moves, the record keeps not knowing, EDIT's walk / HOME / GLO close it rather than lie about the page underneath, and `app_host_reboot` forgets it with the rest of RAM. Tests: +21 assertions (273 green, 73793 ms) — open and shut with the `said`s, the knobs turning the page's macros through the lens (CUTOFF clamps to 0 and back on page 3), GLO's page keeping its ALGO to itself, the lens dying at power; `shot riff.png`/`riff-run.png` in the suite, `screen-riff.png`/`screen-riff-run.png` in screens (fixed an old screens trap: page 6 was left open by slice E's section, so the lens section now closes GLO first). The manual gains the ALGO row and a grid-screen subsection with the shot; words.tsv the spoken forms. Device image 274712 B (+2208, all of it the mask and the drawing), .data+.bss 80836 and pool 257880 unchanged, `A99BB0A4`; web 104953 B wasm; `riff_test` untouched (60). **On hardware the same day (build `A99BB0A4`, installed with the user's word):** the old record came through untouched (booted OCT +2 / WAVE RIFF) — but the first take caught a real one: **the drums did not stop because the panel could not hear the hand**. The step-edge redraw painted the three bands ~10–16 Hz on top of a render already at 70–80 % of the chip; the low-priority UI context (buttons, the reader, the sysex services) drowned in 73 KB of SPI a tick — taps came back seconds late or not at all while a running clock would not stop. Fixed the same day (commit `7e7c024`): the cursor ticks at most 4× a second, which reads as a moving beat and leaves the panel answering; the audio was never the patient (the grid is sample-accurate in the render — the pixels only picture the beat). **Reinstalled (`20D49485`, the user's word again) and re-passed:** with the grid rolling, SEL / ARP / K3 answered inside their windows in order (`SCALE PHRYG DOM`, `PINCH ON`, `SHRED 4`), PLAY stopped it (`SEQ STOP`), the probes' switches were put back (`PINCH OFF`, `SCALE OFF`, `SHRED 3`), ALGO's lens says RIFF VIEW / RIFF BACK on the unit, and the boot logged no crash. One harness truth learned: `fm1_remote.py screen` answers with the last announced sentence, not the live canvas — witness screens by `listen` (the bare `crashes` verb answered "no answer" while `log` read the history clean; noted, not chased). Device image 274872 B (+160 over A99BB0A4), .data+.bss 80852, pool unchanged.
- **Done 2026-12-19: the machine faces.** KIT went from four faces to eight: `666.8`, `666.9`, `666.6`, `666.7` (the 808, 909, 606 and 707 in spirit), appended after DISCO so every saved record and Setlist kit index keeps its meaning (SPN4 unchanged, no reset). Depth B needed no new oscillator: `tone 3` is the swept body with the beater's saturation skipped, which is what the 808's clean boom wanted. One table row per face, flash only. A KIT-row audition was tried (three lanes, then all eight fired from the render) and removed the same day: it sounded terrible on the unit. D7 stays open. Two slow patterns joined DRUMS the same day: **BOOM** (808/909: 1 and 3, hands stacked on 2 and 4, offbeat open hat, a bar-4 roll) and **HALF** (half-time: the backbeat only on 3, 'e'/'a' hat taps, a bar-4 roll). Tests: the kit names by script and by knob (the walk now wraps `666.7` → ANALOG), kick/snare/hat levels per face, the audition's three lanes, and a hit count per new pattern. The machines' hats, ride and crash then moved from a noise wash to **`SHP_METAL`** (two inharmonic partials off one falling phase, 1 and 2.1, mixed with raw noise), which engbench cannot tell apart from the old shapes (138.8 ns/sample for all eight lanes struck, was 139.9). The unit and the WAV were then aligned by ear: a 300 Hz high-pass model of the FM-1's speaker showed the old crash lived almost entirely below 600 Hz (only ~60% survived) while the hats were one strong 1 kHz partial (the "bell"). The metal now has a downward pitch sweep (`ft`/`drop`, the tone branch's fields, free while `tone` is 0) and the rows were retuned for the small speaker while keeping the clean WAV decent: hat partials down ~12 dB in the mix, crash/ride fundamentals up into the reproduced band (93–97% survives the model, was 55–86%). Host 528 assertions green; screens green; device image 282056 B (`.ram_text` 16440, `.data+.bss` 80788, pool 286680), build `A0051692`; web 114447 B wasm. The faces and the audition were installed 2026-12-19 with the user's word (`B45DB5C8`); the patterns' build is not yet on hardware.
- ~~Still in R5: MIDI out of what the grid plays~~ **Closed 2026-12-20 by R6 slice C**: the lead's notes already went out since R5's `seq_edge`, and now the kit does too (channel 10, GM numbers). The grid's own screen, above, closed the other half. Swing and gate (`seq_swung` / `seq_gated`) had no panel control and the decision was "a knob or a row in R6, or computer-only by name" — **the row won, 2026-12-16 (UI slice C)**: SWING/GATE rows on the band's page, the SPN4 bytes wired through `SAVE`/`settings_apply`, proven by a round-trip through a `reboot`.
- **Design constraint (for R8): satisfied** — the step grid round-trips to the text grammar (`riff.h`), and `docs/RECORDS.md` states the grammar as decided rather than sketched.
- Verify (what runs now): `tests/basic.txt`'s sequencer section forces 155 bpm first, so a sixteenth is exactly 96.8 ms and the counts are arithmetic — 1 hit at the press, 3 by 200 ms, 17 by 1600 ms, bar 2; one bar per kit pattern (gallop 10 sixteenths played, punk 8, d-beat 5, plus the wrap), and one full four-bar loop per pattern with its fill counted to the bit (42, 36, 23); 4 hits from one `1r4` step, 1 from a tied chain; swing leaving the count alone; the eight lanes measured alone and stacked. Host suite green: 273 assertions, 73793 ms simulated, render ~1% of the host's real time (re-run clean 2026-12-14); recorder takes see the bullet above.
- Size: device image 274872 B, RAM .data+.bss 80852 of 98304 (the record's 128 and the page's own 16), pool unchanged at 257880 of 344064; emulator 104953 B wasm (build 20D49485, sizes re-read 2026-12-14).

### R6 — Patches, persistence, MIDI, ship — done 2026-12-21 (A–D landed 2026-12-20; E shipped 2026-12-21)
- **Slice A landed 2026-12-14 (host and hardware, same day): The Setlist.** `const patch_t SETLIST[64]` in app.c (24 bytes a row — name, twenty macros, wave, fmode, kit, pattern): slots 0/1 are the old `MP_RIFF`/`MP_BOTTOM` verbatim, 2..17 riffs, 18..33 leads, 34..45 basses, 46..63 pads and oddities, all hand-set; a **PATCH row** (row 5, CLEAR RIFF keeps the last word) walks it ±1 wrapping, each turn a full `patch_load` — macros, wave, fmode, **kit and pattern come with the sound** (decided), rows stay live overrides; PRESET still walks 0/1 and agrees with the record. The record is **SPN4**: 144 → 148 bytes, `patch` + `swing`/`gate` riding the same growth (D gets their rows; the milestone pays one reset), and the boot order puts patch_load before settings_apply so **SAVE's truth wins** — proven, not asserted, through a `reboot`. Host: 312 assertions green (was 273; +PATCH walk both wraps, patch→kit/pattern, the live override surviving SAVE+reboot, PRESET agreement, `patchbad 0` table integrity, and `oldrec` forging the 144-byte SPN3 record so the size gate's refusal is tested); screens re-shot at the new 20 px pitch with `screen-patch.png` new in the manual's setlist section (the PRESET row there also finally stopped saying "sine or triangle" — template-era prose); `riff_test` untouched (60). Device build `EC575D8E`: image 277384 B (+2512 — the table, the row, the loader), .data+.bss 80852 and pool 257880 unchanged (the table is `const`, and nothing new lives in RAM), wasm 107728 B. **On hardware the same day (build `EC575D8E`, installed with the user's word):** the boot said the paid reset's truth — `OCTAVE +0. WAVE RIFF`, the old OCT +2 record refused at the size gate, and `no crash recorded` through the whole walk. The PATCH row turned under the knob with real names (`PATCH SEX FARM`, `PATCH SLAP DANCE`), wrapping as planned; the wave followed the patch (`WAVE BOTTOM` on BIG BOTTOM); ALGO stayed the page's own knob while the page was up and opened `RIFF VIEW` again after GLO shut it; PRESET walked the two home faces; and a macro still turned under a worn patch (`CRUNCH 5`, one detent off SEX FARM's six). No SAVE was pressed: the walk was RAM's, a power-off returns the defaults, exactly as the slice intends. Working paper: `docs/plan-drafts/R6-A-SETLIST.md`. (Numbering note for the older lines below: ship moved to slice E, the debts to slice D.)
- **Slice A planned 2026-12-14: The Setlist** — working paper `docs/plan-drafts/R6-A-SETLIST.md` (decided: plain ±1 walking on the PATCH row; the patch owns the drum face — kit and pattern come with the sound, the rows stay live overrides). 64 patches as a 24-byte `const` table in code flash (patches 0/1 are today's RIFF/BOTTOM seeds, so PRESET's behavior is kept); a **PATCH row** on the band's page walks and loads them; the number rides the record — **SPN3 → SPN4**, one knowingly-paid reset again, same as R5's slice D.
- **Slice B landed 2026-12-20 (host; panel pending): user patches** — working paper `docs/plan-drafts/R6-B-PATCHES.md`, built with its two open questions answered: **eight slots** (the walk stays bearable; the format grows free later) and the **plain 8–17 ms erase window** for SAVE TO (no sliced-erase trial: an amp swap may honestly go quiet). `OBJ_PATCH` is the store's fourth object, but at **0xDA000 in the data area**, not the paper's 0xFA000: that address is update staging (0xE0000..0xFC000), refused by the store's own check and overwritten by every install, while the data area is preserved. The bank is a `patch_bank_t` (magic `PBAN`, eight `patch_t` slots each with its own CRC-32), loaded at boot and reloaded when the computer replaces the `patches` companion file (kind bank, read/write/delete, names included); a slot whose CRC fails shows `USER n` and loads the RIFF seed face, never a brick. The **SAVE TO** row (row 6, after PATCH) only picks the target; **SAVE pressed there** writes the worn face into it and wears it (`SAVED USER n`), a patch save rather than a settings save. PATCH and PRESET walk **72 stops**; no new magic (SPN4's patch byte just widens its gate). Host suite **557 assertions green** (was 529); screens 11 shots green; `riff_test` 60 untouched. Device `B7360EDE`: image 286240 B, .ram_text 16540 of 32768, .data+.bss 81156 of 98304, pool 286680 of 344064, package 616816 B. Web build not run in that session (`emcc` lives at `~/emsdk/upstream/emscripten` and needs to be on PATH; it is installed). **Installed with the user's word (build `B7360EDE`) and checked by the hand on the panel: "it works"** — the SAVE TO press, the user-slot walk and the face coming back out of flash, the verdict no host test can give (D5).
- **Slice C landed 2026-12-20 (host; panel pending): MIDI maps + grid out** — working paper `docs/plan-drafts/R6-C-MIDI.md`, its open questions answered as proposed: CC in is **omni** (channel 10 stays percussion and nothing else) and drums send **no note-offs** ("drums fall on their own"; a DAW that misbehaves gets the paced 100 ms off later, on the unit's evidence). **CC in**: the twenty macros at CC 20..39, page-major, scaled `(v·11+63)/127` and landing through `apply_macro` (ENV's live refresh included), so a controller and the knob are the same hand. **CC out** on channel 1: a knob detent sends its own CC at once; a patch load (PATCH row, PRESET, SAVE TO's reload) or COMBUSTION sweeps all twenty through a 24-word ring drained two a frame in the UI context (the 8-slot out queue never overflows). **The kit out**: `seq_kit` sends each struck lane on channel 10 at its GM number (`eng_drum_note`, the input map's inverse) with the velocity it played. **Declined with reasons** (the paper's Non-goals): MIDI clock, TRS out, MIDI learn, Program Change (the bank file is the patch protocol). This closes R5's last line too ("MIDI out of what the grid plays"). Host suite **576 assertions green** (was 557; CC in on USB/TRS, ch10 ignored, TEMPO's line, the exact out packets, the paced 20-sweep, and the kit's kick+hat on the wire); screens green; `riff_test` 60 untouched. Device `B750458B`: image 286800 B, .ram_text 16540 of 32768, .data+.bss 81204 of 98304 (the ring's 48 B), pool 286680 of 344064, package 616816 B. Web build not run in that session (`emcc` lives at `~/emsdk/upstream/emscripten` and needs to be on PATH; it is installed). **Installed with the user's word (`B750458B`) and checked on the panel: "Works."**
- **Slice D planned 2026-12-14: the debts** — working paper `docs/plan-drafts/R6-D-DEBTS.md`. The UI audit's leftovers, all code, no ship words: **D1** the Bluetooth scan ends when the row or page does (the leak `docs/UI.md` §8 found; connecting survives, scanning doesn't — ALGO un-hijacked) — **landed with UI slice C, 2026-12-16**; **D2** swing and gate get settings rows, their record fields riding slice A's SPN4 growth so R6 pays exactly one reset, and the page's list goes windowed when rows outgrow the band — **landed with UI slice C the same day**; **D3** the two dead `input()` fallbacks dropped — **landed 2026-12-20** (with `BTN_NAME`/`ENC_NAME`, now unused; device `D6F844ED`, image 286556 B, −256); **D4** CPU cut 3 — per-stage param-zero skips in the arena (~9–10 points, the FX-zero null bit-exact with the skip), closing the gate's story at ~57 before-FX with the numbers read off the unit. **D4 landed 2026-12-20:** a shut stage now touches no ring at all (the chorus and the delay stop writing and stop their pointers; the stones already idled), and the wet mix adds only the open stages. The rings were zeroed by the gate's flush and stay so while shut, so a dial opened later swells in over one ring of new audio, never an echo from before the shut. Host: null/passthrough assertions green (576); `engbench` gained the six-voice per-stage rows (host deltas are noise-level — the 9–10 points are the device's cache, not the Mac's). Device `66EAE39B`: image 286812 B, .ram_text 16552 of 32768, .data+.bss 81204 unchanged, pool 286680. **The unit's readout (installed `66EAE39B`, the hand): 34–52 %, mostly in the 30s** at the ship worst case — the gate's <65 % target met with room, and the gate's story closed. **D5 landed early the same day:** the lens's
  run-state ink — the bar at `C_DIM`, two gray pixels a step — was invisible on the panel though it
  photographed fine into every host PNG (the hand found it minutes after A's install: "just a
  vertical line scrolling"); the bar's columns now ride label-gray while the beat's keeps the
  extreme, symmetric through the glove, `screen-riff-run.png` re-shot. The lesson for every slice
  after: a screen judgement is made on the panel, not on the shot. **Installed with the user's word
  (build `96CC030C`):** the boot was clean and the hand's verdict on the rolling bar was "It is
  better" — the only witness that counts, and the first fix this repo shipped that no test could
  have caught.
- **Keys band retired (2026-12-14, straight off play):** "The keyboard displays at the bottom of
  every screen. It's not needed. It just takes up space." Decided with the hand: **no on-screen key
  mirror at all** (the panel has the real 27, the header still names the held note, the reader still
  speaks velocity) and the six status texts (OCT / scale / MUTE / PINCH / MIDI-in / volume) fold into
  **one thin strip** along the foot of what is now a 240×212 body band (`APP_CANVAS_PX` grew 152→212;
  the pool pays +28.8 KB for it — 286680 of 344064, headroom intact; RAM unchanged; flash and blits
  *down*, `key_cell` gone, 162→112 blits a screens run). The freed 60 rows went where the hand asked:
  the lens grew to a **30-semitone window at 3 px/row** with taller marks (mute short, accent fills
  its cell and reaches into the gap, plain 2×3), the macro bars and the settings list loosened their
  pitch, the ONE LOUDER stones centre in the taller band, and the candle stands on the new foot.
  Suite unchanged at 312 green (the strip's adaptive width and the reader path both hold; no
  assertion saw pixels, which is exactly the D5 lesson again — so this went on the panel to judge).
  Device `B789F358`, wasm 108239 B. `docs/UI.md` §0/§2/§3/§4/§7 and the manual's screen table now
  speak of the **status strip**, not a keys band. **Installed with the user's word:** clean boot
  (`no crash recorded`, `sound back: ready`), and the reader's own sentence — `SPINAL SYNTH. OCTAVE
  +0. WAVE RIFF` — names the strip's OCT text, proof the folded line is where the reader expects
  it. The pixels are the hand's verdict to make, per D5.
- **D7 — kit audition (found by play 2026-12-14; landed 2026-12-20 and passed on the unit):** turning the KIT row with
  DRUMS: NONE and no clock was silent by construction — a kit is the numbers a *strike* wears, and
  nothing strikes (the grid's pattern is NONE; keys are guitars; only a ch10 cable can hit the kit
  with the grid asleep). The rows moved words, not evidence. Now a KIT turn plays an **about-a-second
  backbeat, one hit at a time** (kick/hat/snare/hat ×2, 140 ms apart through `eng_drum`,
  requested by one word the render owns; a turn mid-figure queues one replay at its end), so the
  row answers by ear on any screen, grid dead or alive. The first
  attempt (2026-12-19: three lanes at once, then all eight) was pulled the same day as mush on the
  unit; **DRUMS gets no audition** (decided at build). Host 580 green, device `A870575D`, **installed with the user's word and passed by the hand** ("pass"). The current package is `08ACBD71` (same image size, 286844 B) after fm1.toml's hub description was trued to the seventy-two patches. See
  `docs/plan-drafts/R6-D-DEBTS.md` D7.
- **Slice E planned 2026-12-14: ship** — working paper `docs/plan-drafts/R6-E-SHIP.md` (what the A/B/C papers once called slice D — renumbered with these lines). MANUAL rewritten whole against `docs/UI.md`, not patched again — **done 2026-12-16** (`docs/MANUAL.md` now speaks the seven screens, the three grammar rules, every combo, the twelve-row windowed page, the never-silent setlist, D1's scan-with-its-row; the six linked PNGs re-shot from `screens.txt` into `docs/img/`, captions checked against the pixels); `site/landing.md` for the finished instrument; the ship table (sizes, CPU, audio) written once, from the unit; host→web→device builds → `SPINAL.fwsc`; the hardware pass by checklist — install only on the user's word for that specific write, publish likewise.
  - **The ship table, frozen 2026-12-21 (release build `EE2AC717`, `--release 1.0`, identity `FM-1_57010000`).** Host: **587 assertions green**, screens green (27 shots), `riff_test` 60 checks. Web: wasm **131172 B** (plain `--web`; the release site build `--web --release 1.0` is 131220 B, which is what gh-pages serves). Device: image **286956 B**, `.ram_text` 16552 of 32768, `.data+.bss` 81220 of 98304, pool 286680 of 344064, package `spinal-synth-1.0.fwsc` **616816 B**. CPU from the unit (D4's readout at the ship worst case): **34–52 %, mostly the 30s** against the <65 % gate; earlier rows 5–6 % idle, 25 % one voice, 67 % six voices (before the arena skips). Audio walls already measured: the kit's eight lanes stacked peak −9.0 dBFS, a gallop bar alone −12.3, kick alone −16.6 (the limiter's behavior in `basic.txt`). Manual's Install section carries the release card's numbers. **Republished 2026-12-22 from HEAD, on the user's word** (the riff page's portrait included; release build `E12D63FC`, same identity `FM-1_57010000`): image **297452 B**, `.ram_text` 16552 of 32768, `.data+.bss` **81236 B** of 98304, pool 286680, package **616816 B**, release wasm **140870 B**; the site went to gh-pages and main was pushed (already level with origin). Hardware read-only pass 2026-12-21 on the connected unit: `screen` answered `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`, `log` said `no crash recorded` (the `crashes`/`stats` commands got no answer from the installed firmware). **Installed with the user's word 2026-12-21** (build `EE2AC717`, identity `FM-1_57010000`, fast install); boot read back clean: the reader said `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`, `log` said `no crash recorded`, the patch walk spoke `PATCH ANIMOTO` / `WAVE LEAD` and back to `USER 2` / `WAVE RIFF`, and SEQ/HOME jumped `PAGE THE RIFF` → `PAGE AMP STACK` (`crashes`/`stats` got no answer before or after the install; `log` carries the crash history). **The hand's panel pass on the whole checklist: PASS (2026-12-21).** **Published 2026-12-22** (site to gh-pages, main pushed), on the user's word.
- **Slice F — UI flow pass (control grammar), planned 2026-12-16 against the hardware screenshot
  tour (`screenshots/`, 23 real-panel PNGs).** The complaints, from the panel up: buttons kept their
  template-era FM labels but did unrelated things (ENV cycled the scale mode, SEQ cycled the filter,
  LFO fired COMBUSTION on a bare thumb-hit, PRESET toggled a two-state wave, ALGO opened an overlay),
  and paging was walk-only. The grammar now: **a tap jumps or toggles — nothing destructive rides a
  bare tap; a held button + turned knob is a live effect; every displaced switch gets two homes (one
  combo, one SETTINGS row)**. Decided: ALGO becomes the seven-stop screen dial (SETTINGS exempt —
  there it turns rows); **THE RIFF stops being ALGO's lens and becomes page 7** (`NPAGE_RIFF`, record
  stays SPN4, the page bound widens 6→7 — an old unit resets once on such a record, same paid
  family); SEQ jumps to it, ENV jumps to page 4; combustion moves to **held SEL** (~700 ms dwell,
  `COMBUSTION?` prompt, off LFO); the mode wheel to **held HOME + SELECT**, the filter mode to
  **held SEQ + SELECT**, the wave to **held FX + PRESET** (by direction); **PRESET itself becomes the
  64-stop patch walk** (shares `set.patch` with the row); ARP stays pinch — the arpeggiator is
  deferred, its own design pass, so the label's promise is kept on paper until it ships.
  - **Slice A landed 2026-12-16 (host, panel pending): the page model and the dial.** `NPAGE_RIFF`,
    `PAGE_NAME[6] = "THE RIFF"`, `ui.riff_view` deleted (struct, reboot, host var, header branch) —
    `riff_screen` is a body-band page now; ALGO dials 1–7 wrapping (the SETTINGS row-turn and the
    `ui.looking` picker keep their priority); SEQ jumps to 7, ENV jumps to 4; on page 7 K1–K4 wear
    page 5's four slots (TEMPO/CHORUS/DELAY/REVERB — the two screens always agree) and SELECT walks
    the **pattern**, not the kit: D7's silence decided it — with DRUMS: NONE a kit turn answers
    nothing, the groove is the knob that always speaks (open item closed by ear-reasoning, to be
    confirmed on the panel per D5). ENV's mode tap is bridged by the `mode N` script word until B
    lands the combo (same bridge `swing`/`gate` use); `FMODE_NAME` went with SEQ's old cycle and
    returns with the combo. LFO keeps combustion this commit so no commit loses it — B moves it to
    held SEL and makes LFO a page-4 jump. Host: 326 assertions green (was 312; dial wrap, SETTINGS
    exception, page-7 knobs, the record carrying page 7 through SAVE+reboot and forgetting an
    unsaved walk), screens green (riff shots re-cut as page 7), `riff_test` 60 untouched. Device
    `AF9B6272`: image 277176 B, .data+.bss 80852 of 98304, pool 286680 of 344064, fwsc 616816 B,
    wasm 108200 B — RAM and pool unchanged (the lens flag left, the dial took its bytes), and the
    APP_REDRAW mirror hook rode in with this slice. Docs synced in the same commit:
    `docs/UI.md` §0–§4/§7–§9, `words.tsv` (RIFF VIEW/BACK out, PAGE THE RIFF in).
  - **Slice B landed 2026-12-16 (host; panel pending): the combo grammar.** The plan's rule —
    *nothing destructive rides a bare tap* — now holds: **SEL/HOME/FX/SEQ act on release** (REC's
    rule generalized: `ui.hold_t[]`, `ui.hold_acted`, one modifier at a time in the order HOME,
    SEQ, FX), and a hold that did something swallows its tap. **Combustion lives in held SEL**:
    the header asks `COMBUSTION?` at 300 ms, `mutate()` fires at 700 ms mid-hold (the dwell joins
    the plan's on-hand taste list against REC's second), and the release does not also flip the
    lock. Combos: **held HOME + SELECT** = the six modes; **held SEQ + SELECT** = the filter
    (`FMODE_NAME` back, three stops wrapping, RAM's live override — `fmode` rides no record);
    **held FX + PRESET** = the wave **by direction** (up BOTTOM, down RIFF, not a per-detent
    flip; `patch_face()` for the unison's face, macros and patch number untouched — which retires
    `apply_preset()`). **PRESET itself became the 64-stop Setlist walk** (every detent
    `patch_load`, says the name, the PATCH row's own number; 72 when R6-B's user bank lands), and
    **LFO emptied of combustion jumps to page 4** like its label. Host **368 green** (was 326;
    +swallow proofs by `unsaid`, the dwell timeline, direction-not-flip, walk wraps, fmode back
    to ladder before the level tests), screens green (playing shot now ducks with a tap, which is
    when the mute lands), `riff_test` 60 untouched. Device `E321F3F5`: image 277576 B (+400),
    .data+.bss **80916** (+64 — the hold bookkeeping, as designed), pool 286680 unchanged, wasm
    109181 B. UI.md's glossary, §2 (button rows + the combo table), §3/§4's PRESET lines;
    words.tsv the two new sayings.
  - **Slice B's hardware truth, from the unit itself (`E321F3F5`, installed with the user's word):**
    the boot was clean (`no crash recorded`, `sound back: ready`) and the reader said `OCTAVE +0.
    WAVE RIFF`. Held SEL dwelled the whole story in order — `COMBUSTION?`, then `COMBUSTION`, and
    the release said no `SCALE`: the lock stayed put under the fire. The three knob-combos spoke
    from the panel (`FILTER BAND → LADDER`, `MODE PHRYG DOM`, `WAVE BOTTOM → RIFF` by direction),
    and not one release leaked its swallowed tap — no stray `PAGE THE RIFF`, no `MUTE ON`, no jump
    under held HOME. Quick taps kept their meaning: `PRESET 1/−1` said `BIG BOTTOM`/`THE RIFF` (the
    wave following the patch), `LFO` jumped to `ENV & LFO` with no combustion at all, `SEL` toggled
    clean with the mode it guards. The unit is back on page 1 with **nothing saved** — every turn
    this pass was RAM's, power returns the record's truth. The 700 ms dwell and the release-action
    latency both read invisible at script pace; a player's own tempo is the last judge of the dwell.
  - **Slice B, a beat later — the Setlist never drums (found by the hand, 2026-12-16).** The moment
    PRESET became the 64-stop walk, its own faces went on trial by ear and 29 of them failed: the
    leads, most pads and three basses were born `DRUMS_NONE`, so walking onto one dropped the groove
    out mid-air and read as dead next to its neighbours — "some patches don't have drums, so they
    are silent. Not good." The fix is in the table, not the grammar: **every patch now wears a
    pattern** — sparse `D-BEAT` under the slow pads (`MEGALITH`, `BRIDGE`, `ALBATROSS`, …), driving
    `GALLOP`/`PUNK` under the leads, a beat under every riff; `DRUMS_NONE` stays the **row's** to
    give and the **clock's** to lose, never a patch's (D7's audition question is untouched). Host
    **370 green** (was 368; the two new lines load a re-armed lead and pad and read the pattern back,
    and `patchbad` — now counting `DRUMS_NONE` as a violation — proves all 64 at once, so the rule
    holds for the user bank too). Device `5DFC3302`: image 277576 B — **byte-for-byte the size of
    the previous build** (one enum name for another in a `const` row; the counter is host-only),
    RAM 80916 and pool 286680 unchanged, wasm 109181 B. **Installed with the user's word**: the boot
    landed on a re-armed face by accident of the record (ANIMOTO, wave 1 — the very kind that used
    to be dead air) and `PLAY` said **`SEQ D-BEAT`** where the old table would have said `SEQ NONE`;
    `no crash recorded`, the record untouched (nothing saved), RAM walked back to the record's patch.
- **Slice C landed 2026-12-16 (host; panel pending): the windowed band's page, and the debts D1/D2.**
    SETTINGS grew from seven rows to **twelve** — `WAVE, MODE, FILTER` between PATCH and CLEAR RIFF
    (the grammar's two-homes rule: every displaced switch now has its live combo *and* its row; the
    FILTER row marks no dirty, `fmode` riding no record), and `SWING, GATE` after them — **D2 landed
    with them**: the SPN4 bytes that have ridden the record since slice A are finally wired,
    `settings_apply` loading them and `SAVE` copying them, proven through a `reboot`
    (`swing 4 / gate 9` come back, defaults `0 / 6` boot as the clock always ran). Twelve lines
    don't fit the band, so the list **windows**: eight rows at the old 24 px pitch,
    `top = clamp(row-3, 0, NSET-8)` centring the cursor and clamping at the ends, and a tick column
    down x 236 (the window's span lit in `hi`, the rest in `dim`) — twelve rows told without a
    number stealing a cell; **the tick ink is the hand's to judge, per D5**. **D1 closed the
    Bluetooth leak** the audit found: `input()` ends `ui.looking` the frame the cursor leaves the
    BLUETOOTH row or the page leaves SETTINGS, the ALGO picker branch is scoped to the row too, and
    a connect in flight rides on (`btdev` owns the link, not the look) — the dial is never hijacked
    again. New host vocabulary: `look`, `swing`, `gate` expects; the `swing`/`gate` script words now
    dirty like `kit`/`drums` do. Host **414 green** (was 370: the row walks with state restored
    after each trial, the scan test — look, leave, gone; return, clean; leave by GLO, gone — the
    feels' record round-trip, and the defaults proof on the paid reset); screens green
    (`screen-page6` now the 12-row window, verified by ink-dump: cursor slot lit, ticks 2–9 lit at
    mid-scroll); `riff_test` 60 untouched. Device `1E8C0D83`: image 278220 B (+644 — five row names,
    the turn branches, the window's draw), .data+.bss **80916 unchanged** (the window is derived,
    no new state), pool 286680 unchanged, wasm 111199 B, words 23 (`MODE PHRYG DOM`). UI.md §0/§3/§8
    speak the window and both debts closed.
  - **Slice C's hardware truth, from the unit itself (`1E8C0D83`, installed with the user's word):**
    the boot was clean (`no crash recorded`, `sound back: ready`) — and it landed on a player's
    unit, not a bench: the record wore **DREGS on PUNK at 140 bpm**, proof the 64-stop walk had
    already got its own lap by hand. The panel read the whole slice: the twelve rows walked in
    order past `WAVE RIFF`, `MODE PENTA`, `FILTER LADDER`, `SWING 0`, `GATE 6`, `CLEAR RIFF HOLD
    REC`, wrapping mod 12 to the head; the new rows turned and restored (`WAVE BOTTOM → RIFF`,
    `SWING 2 → 0`); and the D1 story told itself — `REC` on the BLUETOOTH row said `BLE SCANNING`,
    walking off and back said **`BLUETOOTH ON`, not `SCANNING`**, and `HOME` + `ALGO` from there
    said `PAGE OSCILLATORS`: a scan running, the dial unfettered for the first time. The one
    verdict no remote can deliver is the tick column's legibility at arm's length — that stays the
    hand's (a dimmer `dim` or a half-row peek is one line of `draw()` apart). TEMPO restored to
    the record's 140, page 1, **nothing saved**: every turn of the pass was RAM's.
- **Tap level (2026-12-16, installed).** A note now plays at one level however it was struck. Velocity had been scaling the voice (`mix * vel`, and the sustain), so a lighter landing — and the top row's probe, read once while it was still rising — came out quiet or loud from tap to tap. The voice strikes at `STRIKE_LVL` (0.85, a firm tap's old level) with one sustain; velocity still shapes the Exploding Drummer's burst, the pinch, the screen, MIDI out and the grid's `>` accent. The seven high keys send one velocity (100). In Big Bottom, letting the top note go follows the note that remains at the velocity it was struck, not a hardcoded 100. Host: `basic.txt` green, the new section brackets velocities 40/80/127 at −21.0/−20.8/−20.8 dBFS; screens green; `riff_test` 60. Device `82D41347`: image 278624 B, .ram_text 15900 of 32768, .data+.bss 81012 of 98304, pool 286680 of 344064, fwsc 616816 B. Installed 2026-12-17, fast write, came back `FM-1_5700`. The ENV & LFO knob that was `DRUM`, then a click named `PICK` the speaker hid, is **DUCK**: a one-shot wah. Each strike opens a resonant peak and lets it fall (~2.7 kHz to ~280 Hz), and two falling formants quack on the mix so an open ladder cannot hide it. Zero is the note alone. Not the kit.
- ~~To do: the Setlist's DUCK values (2026-12-17, from play on `82D41347`).~~ **Obsolete 2026-12-19: DUCK was removed** (the LFO & ENV redesign section, near the top) — there is no per-strike quack to set, and every row's page-4 bytes now carry ADSR instead. The entry is kept for the record:Page 4's first slot was `DRUM` (a velocity noise burst) when the 64 rows were hand-set, so every patch still carries its old number there — **none at 0 or 1**, 30 of the 64 at 2–4, ten at 7–11 (`EXPLODER` 11, `COMBUSTION` 10, `GOES TO 11`/`WELLINGTON`/`FLESH WOUND` 9) — and against DUCK, a one-shot wah quack on every strike, the whole setlist quacks. The hand's call: **DUCK 0–1 for most patches**, the loud ones kept loud by name, every row decided by ear at play. Const table only (`SETLIST` in `app.c`, plus the standing `mp` row's 3): no record change, no reset; `patchbad` still proves the table intact, and one assertion that a walked patch lands page 4's DUCK where the row says. The docs already describe the knob (`UI.md`, the manual, `words.tsv`) — only the values move.
- Patch store objects alongside OBJ_SETTINGS/OBJ_PANEL/OBJ_BLE in `APP_STORE_MAP` (check flash offsets 0xFC000/0xDC000/0xDE000 for room); CRC32 per patch; 64 factory patches compiled in as seed data ("The Setlist": Goes To 11, Big Bottom, Stonehenge 18", Sex Farm Funk, Lick My Love Pump, Exploding Drummer, Hello Cleveland!, None More Black, …).
- USB / TRS / BLE MIDI CC maps (the base already has the transports; only the maps are new).
- Rewrite `spinal-synth/docs/MANUAL.md`, `site/landing.md`, `words.tsv`; device build → `SPINAL.fwsc`, install, hardware pass on a real FM-1.

### R7 — The play page (added 2026-12-09; references: the Felucca rainbow try-page, CoralFlower's play) — ✅ first pass
- The emulator page themed for the app in the fork's own `web/emu/index.html` (the theme block is marked fork-local): Departure Mono (SIL OFL 1.1 — full woff2, its licence file, FROM.txt sha256 provenance, LICENSING.md row) on the panel SVG and the page; none-more-black tokens with **red as the only accent** (Switch-on gate, lit buttons, focus rings); the LCD in a red-glow frame; a visible keyboard-hint strip for the shortcuts the page already had; a credit footer. Verified in the browser: font loads, the panel goes live (the lock flag lights SEL red), 1% of the computer's time.
- To serve: `python3 -m http.server 8123 -d spinal-synth/build`, then `http://127.0.0.1:8123/emu/` — `build/`, not `build/emu/`, or `../fonts` misses.
- Later inside R7: a pixel favicon (the flame), the thrash logo as the page's header mark (drafts kept: `art/splash-type.*`, `art/splash-base.*`), and the site landing page in the same language.
- **Landed 2026-12-22: the mark and the favicon.** The boot splash is the site's mark: `art/png2site.py` composites `art/splash-stone.png` onto the instrument's black as `site/img/mark.png` (240 x 240), the words **SPINAL / SYNTH** over the stones in **Heorot Expanded** (Iconian Fonts; the set layer is kept as `art/splash-text.png` and the font is not shipped — it is not ours to redistribute, so `--font` sets it again from a local copy), and centres the candle's flame on a 32 x 32 blackout as `site/img/favicon.png`. (A 1-bit reduction of the thrash reference was tried first and set aside by the hand: it is not the splash. It stays in git's history.) `tools/manual_html.py` gained `--mark` (a hero over the home page's title, intrinsic 240 x 240 so nothing shifts) and `--icon`; `tools/make_site.py` passes them from `site/img/` when the files exist, so the manual page gets the favicon at `../img/` too, and the home link at the root is `./` rather than `../`. Checked in the browser at 900 and 390 px wide (Playwright): the stones read, the tab icon serves, the mobile width scales to 55vw.

### R8 — The Bootleg Crate (records) — done (slices 1–5 landed: 2026-12-23, 2026-12-27, 2026-12-28, 2026-12-30)
- A record is a playable pattern: a tune (64 steps), the band (macro positions, wave/filter/kit/drums, scale lock, tempo/swing/gate/bars, LFO amounts) and a 1-bit cover, in one small file. Crate in flash, **PLAY puts the needle down**, a tombstone per buried slot, store/maker web pages over Web MIDI, `tools/track.py` / `tools/crate.py`.
- **Clean-room rule:** fm1-lofm (the inspiration) is GPL-3.0-only — concepts and their README only, never their code; our format is our own (`.spn`). LICENSING.md discipline.
- **Slice 1 landed 2026-12-23 (host-side Python only, no firmware): the `.spn` format, `tools/track.py` and the round-trip tests.** `SPN8`, version 1, little-endian packed: 4-byte magic, u16 version, u16 reserved 0, 16-byte NUL-padded name (≤15), 32-byte tagline (≤31), `mp[5][4]` (20 B, 0..11), wave/fmode/kit/pat, locked/tonic/mode, i8 octave, bpm/swing/gate/bars, `lfo_amt[3]` + `lfo_sel`, the 64 `riff_step` grid (128 B, riff.h's exact bytes including `+`), `cover_w`/`cover_h` u16, MSB-first 1-bit cover (1 = ink), trailing zlib CRC-32 (u32 LE). Fixed part 224 B + CRC = 228 B; 96×96 cover → 1380 B (`4 KB filler`), 240×140 → 4428 B (`8 KB sleeve`); max 240×240 → 7428 B, ceiling 8192 B. Text source is canonical (page-numbered `PAGE1`..`PAGE5` lines, `LOCK ON|OFF KEY MODE`, `LFO f,p,a`, `LFO SEL`, `STEPS` in riff.h grammar, `COVER` build-only) with firmware defaults for everything but `NAME`/`STEPS`. `tools/track.py` exposes `parse_text`, `format_text`, `build_record`, `pack`, `unpack`, `check`, `crc32`, `load_cover`, `parse_step_token`, `step_token`, `parse_steps`, `format_steps`, `TrackError`; CLI `build TEXT [-o OUT] [--cover IMG]` (default `build/records/<stem>.spn`), `unpack FILE [-o TEXT]`, `check FILE`. Four defaults blessed by the hand 2026-12-23: magic `SPN8`/v1/CRC last; band inline and self-contained; page-numbered macro lines; covers allow both 96×96 and 240×140. Verification: `python3 tests/track_test.py` → **`track: 240 checks, 0 failures`** (riff.h grammar parity tables, text → .spn → text identity with and without a cover, golden bytes with CRC `C3D26A88`, every bad file/field/text rejection, MSB-first cover packing, CLI build/unpack/check + corruption); `riff_test`: **66 checks, 0 failures**; `python3 tools/track.py build spinal-synth/tracks/01-the-riff.txt -o build/records/01-the-riff.spn` → `built build/records/01-the-riff.spn: 228 B, cover none, 4 KB filler` (sha256 `cb97d92f…f25b86a`), `check` → `ok build/records/01-the-riff.spn: 'THE RIFF', 228 B, cover none, 4 KB filler`. Sample record: `spinal-synth/tracks/01-the-riff.txt`. Next: slice 2 (firmware crate partition, loader, record select + needle-down UI, graveyard).
- **Slice 2 landed 2026-12-27 (host, web and device builds; installed on the unit; panel pass pending): the crate in firmware, the loader, THE CRATE and GRAVEYARD.** Working paper `spinal-synth/docs/plan-drafts/R8-2-CRATE.md`. The crate is 32 slots of 8 KiB (2 × 4 KiB sectors) at `0x97000`..`0xD7000` in the flash data area (plain data, not a store object and not a `resources` region; the 3 sectors below `OBJ_PATCH` stay spare; the update loader never writes the data area without a `res.bin`, and this build has none). Each slot is a 32-byte `CRT1` header (magic, state 0x01 live / 0x00 buried / 0xFF erased, version 1, seq, len, zlib CRC-32 of the payload, hcrc over the header with the state read as live) followed by the complete `.spn` file byte for byte. New `spinal-synth/crate.h` mirrors `tools/track.py` (`spn_check`, `spn_read`, `crate_head_make/read`, shared `crate_crc32`). The loader wears a record whole (band, lock, clock, LFO, grid) and **`BARS` now loops the sequencer over `bars*16` steps**. THE CRATE is page 8 of the nine-stop ALGO dial: 240×140 sleeve window (cover 1:1, centred, clipped past 140 rows), name, `n/N`, tagline, envelope (`4 KB FILLER`/`8 KB SLEEVE`), `SLOT n`/`EDITED`, bar cursor, transport; `SELECT`/`PRESET` browse and wear (wrapping, `RECORD <name>`), `PLAY` is the needle, `K1`–`K4` are page 5's four, `SAVE` rebuilds the `.spn` fixed part from live state (band and tune) keeping name/tagline/cover byte for byte and writes the settings record too. GRAVEYARD is page 9: one tombstone per buried slot, windowed list, `SLOT n`; held `REC` on THE CRATE asks `BURY?` at 300 ms and buries at 1 s (clearing the slot's state bit in place), held `REC` on GRAVEYARD asks `CLEAR GRAVEYARD?` and erases the buried slots' sectors; the release after a prompt is swallowed. A Setlist/patch load detaches the crate. The settings record is **SPN7, 156 bytes** (`bars` + `crate`; one knowingly-paid reset; `oldrec` now forges SPN6); `expect setsize 156`. Load-time mirrors the instrument already has (DETUNE follows SHRED, page 5 TEMPO follows the clock) apply to records exactly as to patches. Tests: new `tests/crate_test.c` **99 checks, 0 failures**; `tests/basic.txt` crate section (738 `ok` lines in all with slice 3's INFO check, exit 0, no `FAIL`); `tests/screens.txt` 13 shots (new `screen-crate.png`, `screen-graveyard.png`); new `tests/crate_flash_check.py` validates the simulator's `flash_dump` with `tools/track.py` (byte-identical wear+SAVE of `two-bars.spn` verified; edited 96×96 sleeve re-unpacks with `CRUNCH 10` and its cover intact); `track_test.py` 240 and `riff_test` 66 unchanged. Device build **5F4376BD** (installed with the user's word, then superseded the same day by slice 3's `B1857FC1`): image **316384 B** (+6624), `.ram_text` 16552 B, `.data+.bss` **81508 B** (+784), pool **294840 B** (+8160: the 8160 B `crate_buf` staging), package 616816 B; web **172327 B** wasm. The panel pass is the hand's (D5).
- **Slice 3 landed 2026-12-27 (host, web and device builds; installed on the unit): the crate exchange over USB-MIDI SysEx and `tools/crate.py`.** `#define APP_SYSEX` in app.h; `app_sysex` in app.c handles `F0 + pack7(7D 53 43 <op> <args>) + F7` (answers `7D 53 43 <op> <status> <payload>`), ops INFO (1), LIST (2), READ (3), BEGIN (4), DATA (5), COMMIT (6), ABORT (7), BURY (8), CLEAR (9), with status codes 0..8; `crate_pack7/unpack7` in crate.h mirror `tools/fm1_install.py`. `tools/crate.py` does `info`, `list`, `put FILE...` (a `.spn` or a track text), `get SLOT [OUT]`, `bury SLOT`, `clear`, with `--port` and `--serve-cmd` for a host simulator. The protocol and op table are documented in `spinal-synth/docs/RECORDS.md` ("The crate exchange"). Tests: new `spinal-synth/tests/crate_tool_test.py` (**41 checks, 0 failures**, 0.8 s; drives `spinal-synth_host --serve` as an FM-1: INFO, put/get of filler, 96×96 sleeve and 240×240 records, error statuses, crate full, bury/clear, the CLI), plus an INFO frame check at the end of `basic.txt` (`sysex` / `expect_sysex`, now 738 `ok` lines, exit 0). `track_test.py` 240, `riff_test` 66, `crate_test` 99 unchanged. Device build **B1857FC1**: image **317968 B** (+1584), `.ram_text` 16552 B, `.data+.bss` **81540 B** (+32), pool **294840 B**, package 616816 B; web **174960 B** wasm. **Installed on the unit with the user's word** (2026-12-27; the slice-2 build `5F4376BD` had been installed earlier the same day): boot clean (`no crash recorded`, `sound back: ready`), reader `SPINAL SYNTH. OCTAVE +0. WAVE RIFF`; four records put over USB with `tools/crate.py put` (`THE RIFF` 1380 B, `TWO BARS` 4428 B, `STONEHENGE` 4428 B, `GOES TO 11` 1380 B) and listed back (`crate: 4 live, 0 buried, 32 slots`); `tools/crate.py get 0` came back byte-identical to the file sent.
- **Slice 4 landed 2026-12-28 (host, web and site builds): the record store and record maker pages.**
  New `web/store/` (copied into the site as `store/` by `tools/make_site.py`): `index.html` + `store.js`
  list the FM-1's crate over Web MIDI, draw each live record's sleeve, put records on from `.spn` or
  track text, take them off (bury) and clear the graveyard; `make.html` + `make.js` edit the text source,
  seed STEPS from a beat (`DRUM_L`'s kick lane: GALLOP, D-BEAT, PUNK, BOOM, HALF), load a cover image,
  build the `.spn` in the browser, download it or send it to the FM-1. `spn.js` mirrors `tools/track.py`,
  `crate.js` mirrors `tools/crate.py`, `port.js` reuses `web/fm1ports.js`. Headless tests:
  `node spinal-synth/tests/store_test.mjs` — **129 checks, 0 failures** (spn.js byte-for-byte against
  track.py for text, cover, unpack and errors; crate.js encode/decode against crate.py; the JS Client
  against `spinal-synth_host --serve`; beat seeding; the make_site copy). Docs: `docs/RECORDS.md`,
  `docs/MANUAL.md`, `site/landing.md`, `README.md`. Slice 5 (the factory bootleg pack) landed
  2026-12-30 — see the section at the top of this file.
- Full spec: `spinal-synth/docs/RECORDS.md`.

## Platform constraints (verified — the app must live inside these)

- All hardware access goes through `plat.h` (fm1-base). No direct register work in the app; no new HAL.
- Audio: stereo frames of two `int32_t` Q23 samples; physical rate ≈ 44,117.6 Hz (nominal 44.1 k family; 48 kHz is not supported); `APP_BLOCK` = 256 frames (~5.8 ms).
- **DSP is single-precision float, not fixed point** (corrected 2026-12-09): the FM-1's FPU is float-only (`-mfprev1`) and `include/fastmath.h` IS the maths library — `fm_sinf`, `fm_tanhf`, `fm_exp2f`, `fm_sin_turns`, no libm. Host and device compute the same samples (host builds with `-ffp-contract=off`). No LUTs, no `int64` arithmetic in the audio path — the crash trap below is avoided by construction.
- Heavy app DSP goes in its own unit at -O2: fm1.toml `o2 = ["dsp/engine.c"]` (the unity build keeps app.c at -Os).
- Controls: 27 keys with velocity + pressure (`APP_TOUCH`), ~14 buttons, 7 encoders (`EN_SELECT, EN_ALGO, EN_PRESET, EN_K1..K4` — the first three belong to base screens), MASTER pot 0–4096.
- Display: 240×240 ST7789, RGB565, via base `gfx`/`lcd`; UI renders in low-priority context, dirty rects, never starving audio.
- **AC79 pi32v2 64-bit-multiply crash** (bsp/docs/CPU.md): inline `int64` multiplies near 16-bit loads corrupt registers; helpers must be `noinline`. Float signal paths never hit this — one more reason the engine is float.
- Second core exists (`plat_cpu2_*`, docs/SECOND-CORE.md) but is experimental — not in scope unless R1's gate fails hard.

## Top risk

CPU headroom: 12 voice-paths × (2 PolyBLEP + sub + 4-pole ZDF + tanh) + master FX on one 360 MHz pi32v2, with the `noinline` workaround tax. R1's measurement gate decides before R2–R3 commit to full depth.

- **Measured at last (2026-12-11, build FE752490, the EDIT-held header readout slice B shipped).** The unit starts under m-bootloader at 320 MHz (`clock boot sys 02`) and fm1-base's start fixes it to the stock 360 (`fix 1`, read back stock). Whole-number readings from the panel: idle (no voices, arena zeroed) **15 %**; one RIFF voice **27 %** — so ≈ **12 % a voice**, linear (six voices **86 %**); one BOTTOM key (3-voice unison + glide) **≈ 51 %**; the ship worst case (six voices + gallop grid + chorus/delay/reverb at 11) **78–90 %** with no `X` (no dropped blocks seen). The gate as written (< 65 % at full polyphony *before* FX) was **failed by ~21 points** — but the arena measures nearly free on top, the voice paths own the budget.
- **Cut 1 (same day): the arena's silence gate** (`arena_tail`, 2.5 s flush, rings provably zeroed before it closes, bit-exact while open) **and control-rate filter coefficients** (the per-voice `exp2f`+`sin_pi` cutoff now re-aims every 16 samples, like the chorus sweep and the wah, which were doing four more `sin_turns` a sample for sub-1 Hz and tempo-rate LFOs). Panel after: idle **6 %**, one voice **25 %**, six voices **67 %**. Host suite green throughout (the null and passthrough tests run inside the gate); `tests/engbench.c` is the host-side bench of the same split. The readout's digits clipped the header band at y 17; fixed to ride the wave row — confirmed clean on the panel.
- **Cut 2 probes (same day): cpu_clock = 396 and the render moved to RAM** (`PLAT_RAM_CODE` on `eng_render`, 8004 B of .app_ram, build-verified RAM-calls-only, called through `PLAT_FAR`; fastmath forced `always_inline` for the TU; the header gained a `@NNN` clock readback from the PLL registers). Six voices measured **67 at 360+XIP, 67 at 396+XIP, 66 at 396+RAM** — dead to the clock AND to code placement, which is the signature of **data-fetch stalls, not maths or instruction fetch**: the data cache is 32 KB and the arena's rings are ~139 KB, so every live sample misses while the arena runs. Verdict: **revert cpu_clock to 360** (no measured gain for the risk; JieLi's own note says not for mass production); keep the RAM render (idle 6→5 and it is off the flash bus entirely); the ship number live at 396 was **52–71** (six voices + gallop + arena 11), never an `X`. Next cut, in the gate's own shape: **per-stage param-zero skips** in the arena (chorus/delay/reverb idle traffic while a take rolls, ~9–10 points) — which makes the <65 before-FX reading honest at ~57. The second core stays parked: not a hard fail anymore.
- **Kit on top (slice C, same day, build DB844DFF on a real FM-1):** the eight-lane kit's own worst shape — six voices held + the gallop through its four-bar loop, so the loop-top crash and the bar-four tom run strike underneath (arena dials zeroed, stock 360) — reads **71–82 %, never an `X`**. That is the last number R5-RECORD.md's open questions asked for: the lanes cost what the bench said (a sixth of a voice each, ~175 ns/sample for all eight always-struck), they ride the gate's band without moving its shape, and the second core remains unnecessary with the kit in. The instrument fits.
- **Cut 3 (D4, 2026-12-20): the arena's write skips.** A shut stage now touches no ring (the chorus and delay stopped writing and stopped advancing their pointers; the stones already idled), and only open stages join the wet mix. The FX-zero null and passthrough stay bit-exact on the host (576 assertions); the host bench's per-stage rows are noise-level, as expected on a Mac. **The unit's EDIT-held readout at the ship worst case (build `66EAE39B`, the hand on the panel): 34–52 %, mostly in the 30s.** That is under the <65 % gate by a wide margin and far below the 71–82 % the kit shape read before this cut; the ~57 before-FX estimate was conservative. (The hand's read was one range, not a separate zero-dials vs 11 split; the gate holds either way.)
