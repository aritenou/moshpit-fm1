# MOSHPIT — a metal groovebox firmware for the M-VAVE FM-1

Moshpit turns the M-VAVE FM-1 into a pocket metal groovebox: a high-gain amp on every track, a metal drum kit, riff
presets, blast beats, gallops and breakdowns at up to 300 BPM, and performance keys for stops and whammy dives.

It is a fork of [Felucca](https://github.com/hugelton/Felucca) v1.8.6 by Leo Kuroshita / Hügelton Instruments (GPL-3.0-only),
a mature multi-engine, 4-track firmware for the FM-1. Everything Felucca does, Moshpit does; Moshpit adds the metal.
Felucca's own README is in [docs/FELUCCA_README.md](docs/FELUCCA_README.md).

**Status: v0.3 in review (v0.2 is the latest release); neither has been tested on hardware.** Every build passes Felucca's host tests and the community tests
(Adafruit's flasher rules, m-bootloader's package reader, the fm1-emu emulator on both flash chips, a metal stress test
at 240 and 300 BPM) and the browser emulator. The plan and the known limits: [docs/PLAN.md](docs/PLAN.md).

## What Moshpit adds

| Feature | Where | What |
| --- | --- | --- |
| **AMP insert** | INSERT page → TYPE `AMP` | High-gain amp + cab: tight ~440 Hz low cut, three clip stages, 3-pole cab (no fizz), upper-mid grind. GAIN, TONE, LEVEL |
| **KICK DUCK** | automatic on AMP tracks | Every kick of a DRUM track dips the AMP tracks ~3–4 dB for ~60 ms, so the kick cuts through |
| **Riff presets** | PRESETS | ANALOG `CHUG`, `METAL LEAD`, `DJENT`, `DOOM`, `TREMOLO`; TRIO `GROWL BASS`; FM6 `FM GROWL` — each loads with AMP |
| **METAL drum kit** | DRUM preset `METAL KIT` | Clicky kick, cracking snare, tight hats, floor tom, crash on the BELL lane |
| **Beat library** | drum track: hold SEQ, press E4 again and again | BASIC, BLAST, HAMMER BLAST, SKANK, D-BEAT, GALLOP, DOUBLE BASS, BREAKDOWN, RIFF KICK (the kick follows the riff track), TOM FILL, SNARE ROLL (last beat of LEN) |
| **300 BPM** | SELECT | Tempo 40–300; external MIDI clock up to 300 |
| **Scales and chords** | hold SCL | Scales `PHDOM` (Phrygian dominant), `HUNG` (Hungarian minor); chord `TRIT` (root, b5, octave) |
| **FX layer** | hold FX + key | `KILL` (F5, everything cut while held), `DIVE` (G5, whammy dive), `BREAKDOWN` (assignable: half time, band muffled, drums full) |
| **PALM MUTE** | MENU → AUDIO → PALM MUTE | On AMP tracks, notes below velocity 112 are short and dark, accented ones ring open; OFF by default |
| **GLUE** | MENU → AUDIO → GLUE | Bus compressor before the limiter (2:1 above −14 dBFS, +3 dB); OFF by default |
| **DEMO song** | first power-on | A new unit starts with a song ready for PLAY: CHUG riff, GROWL BASS, METAL LEAD, METAL KIT gallop, 170 BPM |
| **Look** | MENU → COLOR | `BLOOD` theme; MOSHPIT startup screen and ABOUT page; own identity `FM-1_6xx` |

## Install

Download `moshpit-0.3.fwsc` and `SHA256SUMS` from [Releases](https://github.com/aritenou/moshpit-fm1/releases) and
check them (`sha256sum -c SHA256SUMS`). Install with the command-line installer in this repo (needs
`pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py --info                 # the FM-1 connected, its identity now
python3 tools/fm1_install.py moshpit-0.3.fwsc       # install; it restarts and should report FM-1_603
```

M-VAVE's own web updater refuses community firmware. Before installing anything, download M-VAVE's stock firmware
(`FM-1.fwsc`) from m-vave.com and keep it: `python3 tools/fm1_install.py FM-1.fwsc` puts the FM-1 back as it came.
Use a USB-C data cable, keep the FM-1 charged, close other MIDI apps. Installing custom firmware is at your own risk;
if an install is interrupted and the FM-1 stays dark, see "If the FM-1 does not start" in
[docs/FELUCCA_README.md](docs/FELUCCA_README.md).

Every push also builds the package in GitHub Actions (artifact `moshpit-fwsc`); a release (tag `vX.Y`) builds
`moshpit-X.Y.fwsc` with its checksums and licences (`.github/workflows/release.yml`).

## Build

Exactly as Felucca: see [BUILDING.md](BUILDING.md). Linux x86-64 builds natively; macOS needs Docker.

## Licence and credits

GPL-3.0-only, as Felucca. All of Felucca's credits and third-party licences apply ([CREDITS.md](CREDITS.md),
[LICENSING.md](LICENSING.md), [LICENSES/](LICENSES/)). Moshpit's changes are marked `MOSHPIT` in the source.

M-VAVE and FM-1 are trademarks of their respective owners. Moshpit is not affiliated with or endorsed by M-VAVE or
Hügelton Instruments.
