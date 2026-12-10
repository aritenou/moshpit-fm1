MOSHPIT turns the M-VAVE FM-1 into a metal groovebox. It is a fork of [Felucca](https://github.com/hugelton/Felucca) v1.8.4 (GPL-3.0).

**Not yet tested on a real FM-1.** Every build passes the host tests and the community tests (Adafruit's flasher rules, m-bootloader's package reader, the fm1-emu emulator on both flash chips). Before installing, download M-VAVE's stock firmware from m-vave.com so you can always go back.

## Files

| File | What it is |
| --- | --- |
| `moshpit-X.Y.fwsc` | The firmware package: install it with Felucca's installer (`tools/fm1_install.py`) or another FM-1 flasher. Identity `FM-1_6XY`. |
| `moshpit-X.Y-app.bin` | The app image alone (for developers). |
| `SHA256SUMS` | Checksums: `sha256sum -c SHA256SUMS`. |
| `moshpit-X.Y-licenses.zip` | GPL-3.0 and every third-party licence. |

## What MOSHPIT adds

- **AMP** insert (high gain, tight low cut, scooped mids) and **KICK DUCK** (AMP tracks dip under each kick)
- **METAL KIT** drums; the BEAT library: BLAST, HAMMER BLAST, SKANK, D-BEAT, GALLOP, DOUBLE BASS, BREAKDOWN, RIFF KICK
- Riff presets with AMP: CHUG, METAL LEAD, DJENT, DOOM, TREMOLO, GROWL BASS, FM GROWL
- BPM to 300; scales PHDOM and HUNG; the TRIT chord
- FX layer: KILL (F5), DIVE (G5), BREAKDOWN (half time + muffled band, assignable)
- MENU > AUDIO > GLUE bus compressor (off by default)
- A demo song on first power-on; the BLOOD theme; MOSHPIT's own startup screen and identity

Source: https://github.com/aritenou/moshpit-fm1 (GPL-3.0). The plan and the known limits: `docs/PLAN.md`.
