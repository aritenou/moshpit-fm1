# MOSHPIT — a metal groovebox firmware for the M-VAVE FM-1

Moshpit turns the M-VAVE FM-1 into a pocket metal groovebox: a high-gain amp on every track, a metal drum kit,
power and tritone chords on one finger, and (coming) blast beats, gallops and breakdown tools in the sequencer.

It is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments (GPL-3.0-only),
a mature multi-engine, 4-track firmware for the FM-1. Everything Felucca does, Moshpit does; Moshpit adds the metal.
Felucca's own README is in [docs/FELUCCA_README.md](docs/FELUCCA_README.md).

**Status: early development, not yet tested on hardware.** See [docs/PLAN.md](docs/PLAN.md) for the roadmap.

## What Moshpit adds (so far)

| Feature | Where | What |
| --- | --- | --- |
| **AMP insert** | FX → INSERT → TYPE `AMP` | High-gain amp + cab: tight ~110 Hz low cut, two cascaded clip stages (the second biased for tube-like even harmonics), cab low-pass, fixed mid scoop. Knobs: GAIN, TONE, LEVEL, MIX |
| **METAL drum kit** | DRUM engine → KIT `METAL`, preset `METAL KIT` | Triggered kick with a loud beater click and a short body (double bass stays separate at speed), cracking snare, tight hats, floor tom, trashy crash on the BELL lane |
| **TRIT chord** | SCL → CHORD → CHRD `TRIT` | Root + b5 + octave, the tritone power chord (shown as `C(b5)`). `POW` (root + 5th + octave) was already there; with VOIC `+OCT` it adds the low octave |

## Quick recipe: a riff track

1. Track 1: ANALOG engine, saw, filter fairly open, short release.
2. SCL: SCALE `PHRY` (Phrygian) or `HARM` (harmonic minor), CHRD `POW`, VOIC `+OCT`.
3. FX → INSERT: TYPE `AMP`, GAIN ~110, TONE ~88, MIX 100 %.
4. Track 2: DRUM, preset `METAL KIT`. Program the kick on every 16th for double bass.

## Install (once a release exists)

Builds come from GitHub Actions (`.github/workflows/build.yml`): each run uploads `felucca.fwsc` as an artifact.
Install it with Felucca's command-line installer (`python3 tools/fm1_install.py build/felucca.fwsc`, needs
`pip3 install mido python-rtmidi`) or a local copy of the web installer (see [BUILDING.md](BUILDING.md)).

Before installing anything: download M-VAVE's stock firmware from m-vave.com/download and keep it, so you can always
go back. Installing custom firmware is at your own risk. If an install is interrupted and the FM-1 stays dark, see
"If the FM-1 does not start" in [docs/FELUCCA_README.md](docs/FELUCCA_README.md).

## Build

Exactly as Felucca: see [BUILDING.md](BUILDING.md). Linux x86-64 builds natively; macOS needs Docker.

## Licence and credits

GPL-3.0-only, as Felucca. All of Felucca's credits and third-party licences apply ([CREDITS.md](CREDITS.md),
[LICENSING.md](LICENSING.md), [LICENSES/](LICENSES/)). Moshpit's changes are marked `MOSHPIT` in the source.

M-VAVE and FM-1 are trademarks of their respective owners. Moshpit is not affiliated with or endorsed by M-VAVE or
Hügelton Instruments.
