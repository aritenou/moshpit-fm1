MOSHPIT turns the M-VAVE FM-1 into a metal groovebox. It is a fork of [Felucca](https://github.com/hugelton/Felucca) v1.8.6 (GPL-3.0).

**Not yet tested on a real FM-1.** Every build passes the host tests and the community tests (Adafruit's flasher rules, m-bootloader's package reader, the fm1-emu emulator on both flash chips). Before installing, download M-VAVE's stock firmware from m-vave.com so you can always go back.

## Files

| File | What it is |
| --- | --- |
| `moshpit-X.Y.fwsc` | The firmware package: install it with Felucca's installer (`tools/fm1_install.py`) or another FM-1 flasher. Identity `FM-1_6XY`. |
| `moshpit-X.Y-app.bin` | The app image alone (for developers). |
| `SHA256SUMS` | Checksums: `sha256sum -c SHA256SUMS`. |
| `moshpit-X.Y-licenses.zip` | GPL-3.0 and every third-party licence. |

## What MOSHPIT adds

- **AMP** insert (three clip stages, tight low cut, 3-pole cab, upper-mid grind) and **KICK DUCK** (AMP tracks dip under each kick)
- **METAL KIT** drums; the BEAT library: BLAST, HAMMER BLAST, SKANK, D-BEAT, GALLOP, DOUBLE BASS, BREAKDOWN, RIFF KICK
- Riff presets with AMP: CHUG, METAL LEAD, DJENT, DOOM, TREMOLO, GROWL BASS, FM GROWL (v0.2: re-voiced heavier: sustaining power chords, a dense distorted wall, a dark top)
- BPM to 300; scales PHDOM and HUNG; the TRIT chord
- FX layer: KILL (F5), DIVE (G5), BREAKDOWN (half time + muffled band, assignable)
- MENU > AUDIO > GLUE bus compressor (off by default)
- A demo song on first power-on (also in the browser emulator); the BLOOD theme; MOSHPIT's own startup screen and identity

Source: https://github.com/aritenou/moshpit-fm1 (GPL-3.0). The plan and the known limits: `docs/PLAN.md`.

## v0.3 changes

- Felucca 1.8.6 merged: a project keeps the name of the User Bank sound on each track.
- New: **PALM MUTE** (MENU > AUDIO, off by default): on AMP tracks, notes below velocity 112 are short and dark; accented steps ring open. Live keys play at velocity 100 by default, so they are muted too while it is on.
- New: **TOM FILL** and **SNARE ROLL** in the BEAT library (the last beat of the pattern).
- METAL KIT: unaccented hits vary slightly in strength.
- Fixed: KICK DUCK no longer pumps the guitars for a kick you cannot hear (muted lane, muted track, LEVEL 0).

## v0.2 changes

- Felucca 1.8.5 merged: the TRS MIDI clock tempo gate (no zipper on ±1 ms jitter), the SONG mode pattern fix, and the UC25HQ80 rescue fix in the hardware layer.
- AMP re-voiced: the old voicing was muffled (almost nothing above 1 kHz) and quieter than the dry synth. Now: a ~440 Hz tight cut before the gain, three clip stages with a coupling filter between them, a 3-pole cab that keeps the 1-4 kHz crunch and drops the fizz above ~7 kHz, and an upper-mid grind band.
- The seven riff presets were re-voiced on it: chords sustain instead of dying away, the filters open, detune and a little noise for grit, and the level matches the other presets.
- The browser emulator powers on into the DEMO song, like a new unit.
