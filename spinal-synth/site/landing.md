# Spinal Synth

Spinal Synth is a metal riff machine for the M-VAVE FM-1: a big analog voice with two faces — the
RIFF and the gliding BIG BOTTOM unison — under tube drive, a switchable filter that screams, and
arena FX that put the band in a stadium. Seventy-two patches ship with it — sixty-four factory
faces and eight slots of your own, each the whole face:
twenty macros, the wave, the filter, the drum kit and the pattern. Sixty-four steps of grid
sequencer with power chords, palm mute and pinch squeal in the hand, and a kit of eight synthesized
drums with eight faces and six patterns that follow the lock. A key-and-mode scale lock means no
note is wrong. The screen is strict black-and-white pixel art — a tombstone for the buried riffs —
and the volume goes to eleven, where the stones come down.

![Spinal Synth playing: the AMP STACK page, SHRED turned to 6, the palm mute on so the strip reads MUTE](manual/img/screen-playing.png "Spinal Synth on the FM-1's screen")

Every control says its own name as you use it, and a screen reader can have the whole panel spoken.
The grammar is honest: a tap jumps or toggles — nothing destructive rides a bare tap; a held button
plus a turned knob is a live effect; the combusting is a dwell you can still let go of.

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Try it in the browser](emu/). Play it right here, with sound. It runs the same code as the FM-1, so you don't
  need one.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- The [Manual](manual/) explains the screen, the controls, saving and MIDI.
- [The Bootleg Crate](store/) puts records on your FM-1 and takes them off; [make a record](store/make.html)
  from a text source, a beat and a cover right in the browser.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/charlesvestal/fm1-base) is under MPL-2.0. It's built on fm1-base and
  felucca-bsp, which come from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. Spinal Synth is not affiliated with M-VAVE.
