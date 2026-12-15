# Spinal Synth

Spinal Synth is a metal riff machine for the M-VAVE FM-1, being built on Charles Vestal's fm1-base. This manual
is still growing: it covers the controls that ship — keys and voice, octave, wave, volume, saving, the settings
page and MIDI — while the riff grid, the sequencer and the kit are landing in pages of their own. As you use
a control, its name shows on the screen.

![Spinal Synth at rest: the AMP STACK page with its four macros, the candle at five, then the strip: OCT +0, E4 PENTA, 50%](img/screen-ready.png "Spinal Synth at rest")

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

To try it first, open the emulator. It runs the same code in your browser, with sound, and you can play it with a
mouse, a touch screen or your computer keyboard.

To install it from the browser, use Chrome or Edge. Connect the FM-1 by USB, open the installer and press Install.
The browser asks once to allow MIDI, so allow it. Don't unplug the cable while it writes.

To install it from a terminal, run `python3 tools/fm1_install.py template-VERSION.fwsc`.

To go back to the stock firmware, use the installer's last section, which writes M-VAVE's own firmware back. You
can recover an FM-1 that doesn't start, too. For details, see felucca-bsp's `tools/fm1_rescue.sh`.

---

## 2. The screen

![Spinal Synth while a key is held with FX in: SHRED turned to 6, MUTE lit in the strip, the held note named in the header](img/screen-playing.png "A key held, FX (palm mute) pressed, SHRED turned")

| Part | What it shows |
| --- | --- |
| Header | The page you're on, and the wave (RIFF or BOTTOM) under it. BLE lights while a computer or tablet is connected over Bluetooth. While a key is held, the note shows on the right; a short message shows here for a moment after a change. Past ten on MASTER, the 11 comes up in red. |
| The four bars | The page's four macros, left, each with its value 0–11. EDIT walks the five pages; K1–K4 turn them. ONE LOUDER past eleven, and the whole screen shakes. |
| The candle | The house meter on the right: ten stones of wax, and a flame above the nine when the volume runs hot. |
| The strip | One thin line along the foot: the octave (OCT), the scale when it's locked (the tonic and the mode) or FREE, MUTE and PINCH when they're on, the last cable's message (the port, and its bytes while there's room), and the volume as a number. The keys themselves aren't drawn: the panel has the real ones, and the header names the note you're holding. |

---

## 3. Controls

| Control | What it does |
| --- | --- |
| Keys | Play the voice, louder the harder they land. Each key also sends its note with its velocity over USB and Bluetooth, on channel 1. Press a held key harder to send aftertouch. The last key you pressed is the one that sounds. |
| OCT− · OCT+ | Set the octave, from −2 to +2. |
| PRESET | Walks the two faces the instrument came with: THE RIFF, and the BIG BOTTOM unison with its glide. |
| MASTER | Sets the volume. |
| SAVE | Saves everything the band remembers: the riff grid, the scale lock and its mode and tonic, the octave, the wave, the patch worn, the macro page, the drum kit and pattern, and whether Bluetooth is on. SAVE lights while there's something to save. |
| REC | Punches the hand into the riff grid: press it once to record, and every key you play over the rolling bar writes its step; press again to stop, and the bar plays on. Hold it a second and it clears the bar first. While the settings page is open on its BLUETOOTH row, a press instead looks for Bluetooth MIDI devices (see below). |
| GLO | Opens and shuts the settings page: the screen colour, Bluetooth, tempo with a tap, the drum kit and pattern, and the patch. The button light shows when the page is open. |
| ALGO | Opens the riff grid's own screen: the sixty-four steps drawn at their notes' heights, the kit and its tombstone under them, and a cursor that keeps the beat while the grid runs. Turn it again to go back; walking the pages (EDIT) or going HOME closes it too. On the settings page it is a knob like the rest. |
| SEL · ENV · SELECT | The scale lock: SEL switches the lock on and off, ENV walks the six modes, and SELECT picks the tonic key. With the lock on, no key can play a wrong note. |
| FX · ARP | The playing hand's switches: FX is the palm mute, ARP the pinch harmonic. Each lights while it's on. |
| EDIT · HOME · SEQ · LFO · PLAY | EDIT walks the five pages of macros on K1–K4, HOME returns to the first, SEQ cycles the filter mode, LFO throws SPONTANEOUS COMBUSTION (every dial moves somewhere, and the screen admits it), and PLAY starts and stops the riff grid. On the settings page's TEMPO row, PLAY taps time instead. |

---

## 4. Saving

Press SAVE to keep what the band remembers: the riff grid, the scale lock with its mode and tonic,
the octave, the wave, the patch worn, the macro page, the drum kit and pattern, and whether Bluetooth
is on. They come back the next time the FM-1 starts. SAVE stays lit while there are changes to save.

![After OCT+ and turning PRESET: OCT +1 and WAVE BOTTOM, the strip showing FREE (lock off)](img/screen-settings.png "OCT+ and PRESET changed")

### The settings page

![The settings page as GLO opens it: seven rows, the cursor on the colour](img/screen-page6.png "The band's own page")

Press GLO and the sixth screen comes up: a short list, the band's own switches. Turn SELECT to walk
the rows; any of ALGO and K1–K4 turns whichever row the cursor is on; press GLO again to leave.

| Row | What it does |
| --- | --- |
| COLOUR | The screen, black on white or white on black — NONE MORE BLACK or NONE MORE BRIGHT. |
| BLUETOOTH | ON or OFF. With it on, the row is also where you connect a Bluetooth MIDI device — see MIDI and audio. |
| TEMPO | The clock, in beats a minute. Here PLAY is not the needle: tap it in time and the row sets the tempo to your taps. |
| KIT | What the sticks wear: ANALOG, PUNK, BLAST or DISCO. |
| DRUMS | The pattern the kit plays under the bar: NONE, PUNK, GALLOP or D-BEAT. |
| PATCH | Which of the sixty-four patches the band is wearing. Turn it and the row walks the setlist, one stop a click, wrapping at the ends; the patch sets the sound, and the kit and pattern come along with it. Turn KIT or DRUMS afterwards to wear a different face — that's yours until SAVE. |
| CLEAR RIFF | A row that turns nothing. It says what the hand does: hold REC for a second and the bar is emptied. |

Whatever the rows change is kept by SAVE like everything else, so the kit, the pattern, the patch
and the page come back the next time the FM-1 starts.

### The setlist

![The PATCH row walked to its own line: THE RIFF, the first of sixty-four](img/screen-patch.png "PATCH")

Sixty-four patches ship with the instrument — riffs, leads, basses, pads and oddities, hand-set,
names borrowed freely: GOES TO 11, STONEHENGE, SEX FARM, RABBIT, ENCORE. A patch is the whole face:
all twenty macros, the wave, the filter mode, and the drum kit and pattern it was written with.
The first two are THE RIFF and BIG BOTTOM — the faces the PRESET knob walks — so from anywhere in
the setlist, PRESET takes you home. Turning PRESET does not touch the kit or the pattern you chose;
turning PATCH does both, and the KIT and DRUMS rows stay yours to override after it.

### The grid's own screen

![The riff grid as ALGO opens it: the boot bar over the kit and its tombstone](img/screen-riff.png "THE RIFF")

Turn ALGO and the bar comes up as its own picture: sixty-four columns, each note at its own height
in a thirty-semitone window, the articulations as shapes — a tie is a carried dash, a mute reads
short, an accent fills its cell and reaches a pixel wider, and ratchets tick in a lane of their own
under the rolls. The kit and its tombstone sit below, with the two names, the tempo and the bar
count at their right. While the grid runs, the beat is the cursor: a stripe through the column now
sounding, the bar's columns standing in grey and the beat's in white, with the bar's foot ticking
under it. K1–K4 still turn the macros of the page underneath. It is a lens, not a fifth page: EDIT,
HOME and GLO close it,
and so does turning ALGO again.

Two of the grid's feels are still waiting for a panel control: **swing** — how far the late half of
each pair leans back, up to a near-triplet shuffle — and **gate** — how long a step holds before it
lets go. Both live in the clock, but today they answer only the test rig: no knob, no saved file, no
cable sets them. On the instrument they run straight at a middle gate until R6 gives them a row.

---

## 5. MIDI and audio

MIDI comes in over USB, Bluetooth and the TRS jack. A note on any channel plays the voice, and a note off releases
it — except channel 10, which is percussion: its notes strike the drum kit on the General MIDI map (kick 36, snare
38, clap 39, tom 45, closed hat 42, open hat 46, ride 51, crash 49) and never play a keyboard note.
The keys send notes with their velocity, and poly aftertouch, out over USB and Bluetooth.

Over Bluetooth, Spinal Synth shows up as "FM-1". On a Mac, open Audio MIDI Setup, choose Window > Show MIDI Studio,
click the Bluetooth button, then click Connect next to FM-1. On an iPad or iPhone, connect from a music app's
Bluetooth MIDI settings.

To switch Bluetooth off, open the settings page (GLO), walk SELECT to the BLUETOOTH row, and turn a
knob. The screen says BLUETOOTH OFF, and the FM-1 stops advertising and drops any connection. Turn it
again to switch it back on. To keep your choice for the next time the FM-1 starts, press SAVE.

To connect Spinal Synth to a Bluetooth MIDI device, such as a keyboard or a controller, first put the
device in its pairing or advertising mode. Then open the settings page, walk to the BLUETOOTH row, and
press REC: the screen says BLE SCANNING. Turn ALGORITHM to pick the device by its name, and press REC
again to connect. DEV in the header lights while it's connected, and the bottom line shows the last
message it sent. To disconnect, press REC once more.

The keys sense how hard you play them, with no change to the FM-1. The 20 lowest keys
(F3 to C5) give velocity and pressure. The top seven give velocity only.

Over the USB cable, the FM-1 is also a sound card. Your computer can record what it plays from an input named
"Spinal Synth FM-1". It can also play through the FM-1: choose "Spinal Synth FM-1" as the output, and you'll hear it from
the FM-1's speaker and headphones, mixed with the FM-1's own sound, at MASTER's volume.

---

## 6. The screen reader

Spinal Synth tells a screen reader what's on its screen, through the
[FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/). When the reader starts listening, it hears the
name and the settings, and then each change as it happens. The emulator does the same, with your own screen
reader or with its built-in voice.

---

## 7. Troubleshooting

If you hear no sound, turn MASTER up. The voice plays only while you hold a key.

If the installer doesn't find the FM-1, use Chrome or Edge, and allow MIDI when the browser asks. Close any other
programs that use the FM-1's MIDI port.

If the FM-1 doesn't start after an install, it starts in SAFE MODE after two failed starts. There's no sound, but
USB works, so the web installer can reach it. Install again, or put the stock firmware back from the same page.
Press PLAY to try starting the firmware again. If even safe mode fails twice, the FM-1 drops into the chip's own
update mode.

To put the FM-1 in update mode, hold REC while you switch it on. If you installed m-bootloader with the web
installer, the installer can reach the FM-1 from there, and holding PLAY instead opens m-bootloader's recovery
menu. Without m-bootloader, REC starts the chip's own update mode, which only the rescue can reach. For details,
see felucca-bsp's `tools/fm1_rescue.sh`.
