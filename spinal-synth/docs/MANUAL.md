# Spinal Synth

Spinal Synth is a metal riff machine for the M-VAVE FM-1, built on Charles Vestal's fm1-base.
Nine screens, one big analog voice with two faces, seventy-two patches (sixty-four factory,
eight of your own), a sixty-four-step riff
grid with a synthesized drum kit under it, a record crate that plays whole tunes off the flash, a scale lock that makes every key in tune, and a
volume that goes to eleven. As you use a control, its name shows on the screen — and a screen
reader can have the whole picture, spoken (see The screen reader).

![Spinal Synth at rest: the AMP STACK page as a one-bit portrait, K4's reveal already most of the way up so the clown owns the page, CRUNCH's diagonal skull bands showing above it, the strip reading OCT +0, E4 PENTA, 50%](img/screen-ready.png "Spinal Synth at rest")

---

## Contents

1. Install
2. The screen
3. Controls
4. Saving
5. MIDI and audio
6. The screen reader
7. Troubleshooting

---

## 1. Install

To try it first, open the emulator. It runs the same code in your browser, with sound, and you can
play it with a mouse, a touch screen or your computer keyboard.

To install it from the browser, use Chrome or Edge. Connect the FM-1 by USB, open the installer and
press Install. The browser asks once to allow MIDI, so allow it. Don't unplug the cable while it writes.

To install it from a terminal, run `python3 tools/fm1_install.py spinal-synth-1.2.fwsc`.

The release card (Spinal Synth 1.2, identity `FM-1_57010200`): the package is 616816 B, the
device image inside it 317712 B, and it uses 81540 B of the FM-1's 98304 B of RAM.

To go back to the stock firmware, use the installer's last section, which writes M-VAVE's own
firmware back. You can recover an FM-1 that doesn't start, too. For details, see felucca-bsp's
`tools/fm1_rescue.sh`.

---

## 2. The screen

![Page 1 while playing: the palm mute is on (MUTE in the strip), SHRED at 6 is tearing the portrait's rows sideways, and the key is held](img/screen-playing.png "A chug: FX on, SHRED at 6, key held")

| Part | What it shows |
| --- | --- |
| Header | The screen you're on, and the wave (RIFF, BOTTOM or LEAD) under it. While a key is held, its note shows on the right; after every change a short message rides here for a moment. Past ten on MASTER, the 11 comes up in red. |
| The four bars | On pages 2 and 5: four rows, each with its own pixel-art motif — a star, lightning bolt, potion, shield on OSCILLATORS; an hourglass, cherry, ring and skull on RIFF & FX — beside eleven chunky segments and its value 0–11. A dial that reaches eleven turns the motif and all eleven segments red and shakes the screen — one louder. K1–K4 are those four; EDIT walks the five screens and HOME returns. The LFO page shows two rows at a time (1/2: RATE and SHAPE; 2/2: AMOUNT and the three-way DEST, across the full width), with RATE and AMOUNT wearing the same segmented meter capped by a sword; the ENV page draws its four as full-width framed block meters. **Page 1 (AMP STACK) is the exception:** its body is a one-bit portrait instead of rows — CRUNCH tears the skull's diagonal bands, REZO tears ten-column bands vertically, SHRED tears ten-row bands sideways, and VOLUME reveals the clown from the bottom up. |
| The strip | One thin line along the foot: the octave (OCT), the key and scale when the lock is binding (like `E4 PENTA`) or FREE, MUTE and PINCH while they're on, the last cable's message (the port, and its bytes while there's room), and the volume as a number. The keys themselves aren't drawn — the panel has the real twenty-seven, and the header names the note you're holding. |

The nine screens: five of macros — **AMP STACK, OSCILLATORS, LFO, ENV, RIFF & FX** — then the
band's own page, **SETTINGS**, the sequencer's picture, **THE RIFF**, the record player, **THE CRATE**,
and its **GRAVEYARD**. The ALGO knob is the dial between them: one detent, one screen, wrapping. The
buttons go where their labels point: **SEQ** to THE RIFF, **LFO** through its two pages and back,
**ENV** in and out, **GLO** to SETTINGS, **HOME** back to AMP STACK, and **EDIT** walks only the five
macro screens.

![OSCILLATORS: star, lightning bolt, potion and shield motifs beside their segmented meters](img/screen-osc.png "OSCILLATORS: the four icon-led meters")
![RIFF & FX: hourglass, cherry, ring and skull motifs beside their segmented meters](img/screen-riff-fx.png "RIFF & FX: the four icon-led meters")

### The two modulation pages

![LFO 1/2: RATE at 1, SHAPE at sine with its waveform icon, the wave above the meter](img/screen-lfo.png "The LFO's first page")
![LFO 2/2: AMOUNT at 4, DEST at filter, the three destinations and their meters](img/screen-lfo2.png "The LFO's second page")

**LFO** (page 3) is one oscillator, not three old tricks, and it sits on two pages: the **LFO**
button walks **1/2** (RATE, SHAPE) → **2/2** (AMOUNT, DEST) → back to where you came from, and only
the knobs on the page that's up do anything. **RATE**'s first four stops are tied to the clock — a
whole bar, a half note, a beat, an eighth; stop 1 is the old wah-on-the-beat sweep. Above that it
runs free, from about 2 Hz up to 400 Hz. **SHAPE** has five stops — sine, triangle, saw, square,
sample-and-hold — and says its name when you turn it; a small waveform icon of the shape sits beside
the name, and at the top stop (eleven) it turns red like the meters do. Turning past the last shape
wraps back to sine, and turning back from sine lands on sample-and-hold. Sample-and-hold takes a new
value at each tempo edge when the rate is synced. On 2/2, **AMOUNT** is how far the selected
destination moves, and **DEST** picks which of the three you're editing: the **filter** (the old wah), the **pitch**
(vibrato low, growl high), or the **amp** (a per-voice tremolo). All three run at once, each with its
own amount, so DEST never switches one off — the icon frame and the three meters under them say
which amount the knob has. The wave on 1/2 is the shape, drawn tighter as RATE climbs.

![ENV: ATTACK 0, DECAY 3, SUSTAIN 9, RELEASE 1 — the instrument's snappy default](img/screen-env.png "The ENV page")

**ENV** (page 4) opens and closes with its button — press **ENV** again to leave — and shows its
four stages as framed block meters. It is the amp's real ADSR: **ATTACK** (1 ms to about 1.5 s),
**DECAY** (5 ms to 3 s), **SUSTAIN** (how loud the note holds) and **RELEASE** (5 ms to 600 ms).
Page 1's **REZO** still sets resonance and the pluck that bends the filter; a note plays at one
level however hard you strike it. The envelope is live: a knob you turn is heard on a held note,
not only on the next strike.

---

## 3. Controls

The grammar, whole: **a tap jumps or toggles — nothing destructive rides a bare tap. A held button
plus a turned knob is a live effect. The two deeds that cannot be taken back — clearing the bar,
throwing every dial — fire on a hold, and the one that's blindfolded asks first; let go early and
all you did was the tap.**

| Control | What it does |
| --- | --- |
| Keys | Play the voice at one level, however hard they land. Each key also sends its note over USB and Bluetooth, on channel 1: the twenty lowest with the velocity they landed at, the top seven at one velocity. Press a held key harder to send aftertouch. The last key you pressed is the one that sounds. |
| OCT− · OCT+ | Set the octave, from −2 to +2. |
| PRESET | Walks the setlist: seventy-two stops, one a detent, wrapping, each loaded whole — the sixty-four factory patches, then the eight user slots, with a slot's own name once you've saved one there. The macros, the wave, the filter, the kit and the pattern all come with it. The row PATCH on the settings page is the same number. On THE CRATE page PRESET (and SELECT) browses the crate instead. |
| MASTER | Sets the volume. Past ten the stones come down — the ONE LOUDER collapse plays once over the screen, and the one red the instrument keeps rides the meter. |
| ALGO | The screen dial: nine stops, one detent a screen, one ring either way — AMP STACK, OSCILLATORS, LFO, ENV, RIFF & FX, SETTINGS, THE RIFF, THE CRATE, GRAVEYARD and back to AMP STACK (and the reverse turning the other way), each one named as you land. SETTINGS is a stop too, but ALGO never turns its rows. |
| SAVE | Keeps everything the record holds (see Saving). Its light shows while there's something to save. While a crate record is worn, SAVE writes your edits back into that record. |
| REC | Punches the hand into the riff grid: press to start recording over the rolling bar — every key you play replaces only the step it lands in — and press again to stop with the bar playing on. A note from the bottom ten keys keeps its power-chord fifth when the grid plays it back, a quick tap rings as a normal note (only FX records a palm mute), and a note held across steps is one voice while you audition it. **Held a second, it clears the bar first** (the release does not also punch). Its light means the grid is taking punches. On SETTINGS's BLUETOOTH row a tap instead looks for devices (see MIDI and audio). On THE CRATE a hold buries the worn record; on GRAVEYARD a hold clears the tombstones (see The Bootleg Crate below). |
| GLO | Opens and shuts the band's page (SETTINGS): thirteen rows of the band's own switches, in a window you walk. Its light shows while the page is up. |
| SEL | Taps the scale lock on and off (lit while locked, and the strip names the key it's binding to). **Held, it asks and then fires SPONTANEOUS COMBUSTION**: while your thumb sits, the header says `COMBUSTION?`, and a moment later every dial in the band goes somewhere random — volume never below seven, the screen shakes, it's Spinal Tap. The fire lands while the thumb is still down, and letting go after it says nothing further; let go before it and the release is simply the lock's tap. |
| LFO | Walks the LFO page: 1/2 for RATE and SHAPE, 2/2 for AMOUNT and DEST, then back where you came from. One oscillator with three destinations running at once — the filter (the old wah), the pitch (vibrato and growl), and the amp (a per-voice tremolo) — each keeping its own amount; DEST picks which amount AMOUNT edits. The low synced RATE stops keep the wah-on-the-beat feel; the high ones run free up to 400 Hz. (LFO threw combustion once; that deed moved to held SEL.) |
| ENV | Opens and closes the ENV page: a real ATTACK / DECAY / SUSTAIN / RELEASE for the amp, instead of a fixed snap, drawn as four framed block meters. |
| SEQ | Jumps to THE RIFF, the sequencer's own screen, from anywhere. |
| EDIT · HOME | EDIT walks the five macro screens, never the other four; HOME returns to AMP STACK from any screen. |
| SEL · SELECT · the wheels | The scale: SEL is the lock, SELECT picks the key (twelve stops — `KEY C` … `KEY B`), and the six modes ride **held HOME + SELECT** — PENTA, NAT MINOR, PHRYG DOM, HARM MIN, DORIAN, BLUES — with the MODE row as the same wheel from the band's page. With the lock on, no key can play a wrong note. |
| FX | Taps the palm mute (lit while on): the note is the pick's, not the finger's. It is also the only thing that records a muted step (`m`) while REC is in. **Held with PRESET it cycles the wave**: RIFF, BIG BOTTOM, LEAD, either direction. |
| ARP | The pinch harmonic: lit while armed, the next strike squeals. |
| SEQ held + SELECT | The filter: three stops under the same knob — LADDER, BAND, HIGH — with the FILTER row as its second home. |
| PLAY | Starts and stops the riff grid. |

---

## 4. Saving

Press SAVE to keep what the band remembers: the riff grid itself, the patch worn (and with it the
wave it wears), the scale lock with its key and mode, the octave, the screen you were on (all
nine count), the drum kit and pattern, the two feels (swing and gate), the LFO's three amounts and
which destination it points at, the screen colour, and whether Bluetooth is on.
They come back the next time the FM-1 starts. SAVE stays lit while there are changes to save.
The patch bank is separate: on the band's page, the SAVE TO row writes the face you're wearing into
one of the eight user slots the moment you press SAVE there (a patch save, not a settings save) —
so the bank keeps your patches even if you never save the record afterwards, and the record only
remembers which number was worn.

While a crate record is worn (see The Bootleg Crate below), SAVE writes your edits back into
that record — the band and the tune — and keeps its name, tagline and cover, then keeps the boot
state too so power-off returns to the same record. The crate is separate from the settings record
and from the patch bank: records live in their own slots and are not touched by SAVE TO or by a
Setlist patch load (which simply takes the face back from the record). The palm mute (FX) and the
pinch harmonic (ARP) are live switches and always start off when the FM-1 powers on. The saved
settings record is SPN7 now (156 bytes); an older saved record is reset once on the first boot
after this update (the Setlist and the records in the crate are kept).

![PRESET walked from THE RIFF to BIG BOTTOM: the patch says its name, the four bars land on the unison's own numbers, OCT +1, and the strip reads FREE — the BOTTOM glides one line, so there's no scale to name](img/screen-settings.png "BIG BOTTOM, worn by the knob")

### The band's page

![SETTINGS as GLO opens it: eight of the thirteen rows fit the screen, the cursor on COLOUR, and the tick column down the right edge marks where the window sits](img/screen-page6.png "The band's page, thirteen deep")

Press GLO and the sixth screen comes up: the band's own switches in a windowed list. **SELECT**
walks the rows (the list scrolls under the cursor); **K1–K4** turn whichever row the cursor holds;
**ALGO** moves the dial on (clockwise for THE RIFF, counter-clockwise for RIFF & FX); **PRESET**
walks the patches, as everywhere; GLO again, or HOME, leaves it too.

| Row | What it does |
| --- | --- |
| COLOUR | The screen, black on white or white on black — NONE MORE BLACK or NONE MORE BRIGHT. The meters keep a light-grey track in NONE MORE BRIGHT so the filled segments stay visible. |
| BLUETOOTH | ON or OFF. With it on, the row is also where you connect a Bluetooth MIDI device — see MIDI and audio. |
| TEMPO | The clock, 40 to 245 bpm. |
| KIT | What the sticks wear: ANALOG, PUNK, BLAST, DISCO, or a machine face — 666.8, 666.9, 666.6, 666.7. |
| DRUMS | The pattern the kit plays under the bar: NONE, PUNK, GALLOP, D-BEAT, BOOM or HALF. |
| PATCH | Which patch the band is wearing, of seventy-two — the same walk PRESET gives the knob. Past the sixty-four factory faces come the eight user slots, USER 1 to USER 8 (or the name you sent them). |
| SAVE TO | Picks one of the eight user slots. Press SAVE while this row is up and the face you're wearing is written into it, name and all. |
| WAVE | The voice's face, three of them: RIFF (six independent voices), BIG BOTTOM (a three-voice unison gliding as one line) and LEAD (one voice, the longest glide). The patch wears its own; this row is yours to override, and so is the held-FX combo, until the next patch loads. |
| MODE | The six scales — the row under held HOME's wheel. |
| FILTER | The three filter faces — LADDER, BAND, HIGH. (This one lives in the moment: patches wear theirs, the knob overrides, and SAVE doesn't keep it.) |
| SWING | How far the late half of each pair leans back, 0 to 11 — a straight clock to a near-triplet shuffle. |
| GATE | How long a step holds before it lets go, 1 to 11. |
| CLEAR RIFF | A row that turns nothing. It says what the hand does: hold REC for a second and the bar is emptied. |

### The setlist

![SELECT walked the window down to PATCH: the list scrolled under the cursor, and the row's face — THE RIFF — said in the header](img/screen-patch.png "The PATCH row")

Sixty-four patches ship with the instrument — riffs, leads, basses, pads and oddities, hand-set,
names borrowed freely: GOES TO 11, STONEHENGE, SEX FARM, RABBIT, ENCORE. A patch is the whole
face: all twenty macros, the wave, the filter mode, and the drum kit and pattern it was written
with — and every one of the sixty-four has a groove; none of them leaves you in the air. Walk
PRESET (or the PATCH row) and the band changes clothes around you. Turn KIT or DRUMS afterwards
to wear a different face — that's yours to keep through SAVE, and the next patch takes it back.
The first two patches are THE RIFF and BIG BOTTOM, the faces the instrument came with — their
LFO and ENV numbers were re-set when those pages were redesigned. The saved settings record is
SPN7 (156 bytes) since the Bootleg Crate landed; a record saved by an older firmware is reset
once on first boot (see Saving), and the Setlist and the crate's records are kept.

Eight more slots are yours. Wear a face you like, walk the band's page to SAVE TO, pick USER 1–8
and press SAVE: the patch, its name and a checksum of it go into flash, and the walk wears it from
then on. An empty slot still shows on the row (USER 1, USER 2, …) but plays the RIFF face until you
save something there; a slot whose bytes are damaged loads nothing rather than something wrong.
The whole bank lives on the FM-1 as the `patches` file a computer can read, replace or delete
(names included, since the panel has no letter keys) through the companion tools.

### THE RIFF — page seven

![THE RIFF, page seven: the band as a one-bit halftone portrait filling the screen, the header's right corner carrying the play triangle](img/screen-riff.png "THE RIFF")

SEQ's tap (or the dial's seventh stop) brings up the band's portrait: the three figures in
halftone, filling the screen. Its four knobs are the sequencer's family, and the picture follows
them: **K1, K2 and K3** (tempo, chorus, delay) turn the left, middle and right figure from
face to skull as they climb, the skull filling from the forehead down like a meter, and
**K4** (reverb) hangs a field of sparkling stars over the band, each twinkling on its own
beat, more and longer-armed as the knob climbs. **SELECT walks the drum pattern**, the one
name that answers by ear whatever the kit's face. The header's right corner shows the transport: a play triangle while
the grid is stopped, two bars while it runs. The screen is the band's page like any other: the
record keeps it through SAVE. Writing the bar is the recorder's (REC, see above) or the
computer's.

### The Bootleg Crate — pages eight and nine

![THE CRATE, page eight: the factory sleeve of THE RIFF in the sleeve window, the record's name and tagline underneath, 1/5, 8 KB SLEEVE and SLOT 1 on the right](img/screen-crate.png "THE CRATE")

A record is one small file: a tune (sixty-four steps), the band it's played with, and a cover. The
FM-1 keeps up to thirty-two of them in its flash, and the ALGO dial's eighth stop, **THE CRATE**,
is the record player. The cover fills the sleeve window at the top of the screen, with the record's
name below it, then its tagline, how many records there are (`n/N`), whether it's a 4 KB filler or an
8 KB sleeve, and either `SLOT n` or `EDITED` when you've changed something since it was loaded.

A fresh FM-1 already has five factory records in the crate: **THE RIFF**, **BIG BOTTOM**, **GOES
TO 11**, **STONEHENGE** and **SHREDDER**, each with its own sleeve. They are written into the first
boot once; burying them (and clearing the graveyard) leaves the crate empty, and later boots do not
bring them back.

- **SELECT or PRESET** browses the records, wrapping, and wears each one whole: the macros, the
  wave, the filter, the kit and pattern, the key lock with its key and mode, the octave, the clock,
  swing and gate, the LFO, and the grid. The record's number of bars is respected too: a two-bar
  tune loops its first thirty-two steps. Changing records lifts the needle first.
- **PLAY** puts the needle down (the sequencer plays the record, and MIDI out follows it: the tune
  on channel 1, the power-chord fifth where a step carries it, drums on 10); again lifts it.
- **K1–K4** are page 5's four, as on THE RIFF: TEMPO, CHORUS, DELAY, REVERB. Any edit on any
  page while a record is worn (the twenty macros, wave, filter, kit, pattern, swing, gate, lock,
  key, mode, octave, LFO, clock, or the recorder's grid) lights SAVE.
- **SAVE** writes your edits back into the record: the band and the tune, with the record's name,
  tagline and cover kept exactly as they were. Power-off then returns to the same record.
- A Setlist patch (PRESET on any other page, the PATCH row, SAVE TO) takes the face back and
  leaves the crate. The SETTINGS PATCH row shows the record's name while one is worn.
- More records go on over USB with `tools/crate.py`, the [record store](../store/) or the
  [record maker](../store/make.html) in Chrome or Edge. With nothing live in the crate the page
  says `CRATE EMPTY`.

![GRAVEYARD, page nine: a tombstone and the buried record's name](img/screen-graveyard.png "GRAVEYARD")

**THE GRAVEYARD**, the dial's ninth stop, is where buried records go. To bury the record you're
wearing, hold **REC** on THE CRATE page: after about a third of a second the header asks
`BURY? <name>`, and after a full second the record is buried and the next live record is worn.
The release after the question is swallowed — it never records a note. The graveyard lists one
tombstone per buried record; **SELECT** and **PRESET** scroll the list. Holding **REC** there (it
asks `CLEAR GRAVEYARD?` the same way) erases the tombstones and frees their slots for new records.
A buried record's slot keeps its data until the graveyard is cleared.

---

## 5. MIDI and audio

MIDI comes in over USB, Bluetooth and the TRS jack. A note on any channel plays the voice, and a
note off releases it — except channel 10, which is percussion: its notes strike the drum kit on
the General MIDI map (kick 36, snare 38, clap 39, tom 45, closed hat 42, open hat 46, ride 51,
crash 49) and never play a keyboard note.
The twenty knobs can be turned from a controller too: they listen on CC 20 to 39, in screen order
(page 1's four are 20–23, and on to page 5's 36–39), on any channel but 10. In the other
direction, turning a knob sends its CC out on channel 1, loading a patch sends all twenty, and the
drum grid sends its hits on channel 10 with their GM numbers — so a DAW or a module follows the
band.
The keys send notes, and poly aftertouch, out over USB and Bluetooth. The twenty lowest send the velocity they landed at; the top seven send one velocity. Neither changes how loud the voice is.

Over Bluetooth, Spinal Synth shows up as "FM-1". On a Mac, open Audio MIDI Setup, choose Window >
Show MIDI Studio, click the Bluetooth button, then click Connect next to FM-1. On an iPad or
iPhone, connect from a music app's Bluetooth MIDI settings.

To switch Bluetooth off, open the settings page (GLO), walk SELECT to the BLUETOOTH row, and turn a
knob. The screen says BLUETOOTH OFF, and the FM-1 stops advertising and drops any connection. Turn it
again to switch it back on. To keep your choice for the next time the FM-1 starts, press SAVE.

To connect Spinal Synth to a Bluetooth MIDI device, such as a keyboard or a controller, first put
the device in its pairing or advertising mode. Then open the settings page, walk to the BLUETOOTH
row, and press REC: the screen says BLE SCANNING and the row fills with the names it finds. Turn
SELECT to pick one, and press REC again to connect; the screen says CONNECTING, then DEVICE
CONNECTED. The bottom line shows the last message the link brought. To let go, press REC once more.
The scan is the row's own: leave the page (GLO, HOME, EDIT, SEQ or ALGO) and it ends — a device
already connecting rides on, and SELECT goes back to walking the rows.

The keys sense how hard you play them, with no change to the FM-1. The 20 lowest keys
(F3 to C5) give velocity and pressure — that velocity goes out over MIDI and marks a hard
strike in a recording; it does not change how loud the voice is. The top seven play, and
send, one velocity.

Over the USB cable, the FM-1 is also a sound card. Your computer can record what it plays from an
input named "Spinal Synth FM-1". It can also play through the FM-1: choose "Spinal Synth FM-1" as
the output, and you'll hear it from the FM-1's speaker and headphones, mixed with the FM-1's own
sound, at MASTER's volume.

---

## 6. The screen reader

Spinal Synth tells a screen reader what's on its screen, through the
[FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/). When the reader starts listening, it hears the
name and the settings, and then each change as it happens — every jump, dial, row and dwell spoken
by its own name (`PAGE THE RIFF`, `DRUMS D-BEAT`, `COMBUSTION?`…). The emulator does the same, with
your own screen reader or with its built-in voice.

---

## 7. Troubleshooting

If you hear no sound, turn MASTER up. The voice plays only while you hold a key — except the grid:
press PLAY and the bar rolls on its own, and the kit strikes even with no key down.

If the installer doesn't find the FM-1, use Chrome or Edge, and allow MIDI when the browser asks.
Close any other programs that use the FM-1's MIDI port.

If the FM-1 doesn't start after an install, it starts in SAFE MODE after two failed starts.
There's no sound, but USB works, so the web installer can reach it. Install again, or put the
stock firmware back from the same page. Press PLAY to try starting the firmware again. If even
safe mode fails twice, the FM-1 drops into the chip's own update mode.

To put the FM-1 in update mode, hold REC while you switch it on. If you installed m-bootloader
with the web installer, the installer can reach the FM-1 from there, and holding PLAY instead
opens m-bootloader's recovery menu. Without m-bootloader, REC starts the chip's own update mode,
which only the rescue can reach. For details, see felucca-bsp's `tools/fm1_rescue.sh`.
