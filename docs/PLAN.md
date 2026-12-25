# Moshpit development plan

Goal: the "ultimate metal groovebox" on a stock M-VAVE FM-1 — riffs, drums and a mix that sound heavy on headphones
and still read on the built-in speaker, playable live in the pocket.

## Why fork Felucca instead of starting from scratch

The FM-1 runs on a JieLi AC79 (WL82, pi32v2 core) with a closed SDK. Writing a firmware from zero means a hardware
layer (display, keys, knobs, LEDs, codec, USB audio/MIDI, flash), an update loader and a package format — months of
reverse engineering, already done by the community. Felucca (GPL-3.0, 400+ stars, active, open hardware layer
`felucca-bsp`) gives us:

- a proven 4-track, 8-voice engine with 13 synth engines, a DRUM engine, 64-step sequencer with p-locks, songs
- per-track INSERT + DIST + SLICER, send reverb/delay/chorus, master limiter
- the update loader and web/CLI installer, with "return to official firmware"
- **support for the newer flash chip** (UC25HQ80, units with the M-VAVE logo under the screen) since 1.8.2 — many other
  community firmwares save nothing on those units
- a host test suite (golden renders, CPU budget, UI layout lint) and a browser emulator

So Moshpit is a focused fork: every change is append-only (new enum values at the end, stored values unchanged),
marked `MOSHPIT` in the source, and covered by the existing tests.

## Hardware constraints to design around

- CPU: the audio ISR is budgeted per instruction (`tests/target_budget.txt`). The 8 voices are shared by 4 tracks.
  Every new DSP block must be measured against the budget; prefer per-sample integer math, no divides, tables.
- RAM: per-track effect state lives in the `.pool` section; engines share a per-part memory union.
- 27 keys, 4 knobs + PRESETS/ALGORITHM encoders, 1.54" screen: every feature needs a page or a layer, not a menu maze.
- BPM is 40..240 today (`params.c G_BPM`); metal wants up to ~300 (blast beats are usually played at 200+ with 16ths).

## Phases

### Phase 0 — foundation (this commit)
- [x] Fork Felucca at upstream `a099e11` (v1.8.4, new-flash-chip support) into this repo; merged upstream v1.8.5
  (`f5b8b5d`: rescue UC25HQ80, the TRS clock tempo gate, SONG patterns) for v0.2.
- [x] CI: GitHub Actions builds the `.fwsc` with JieLi's Linux toolchain and runs the host tests; artifacts uploaded.
- [x] **AMP insert** (fx.c `IT_AMP`): tight ~440 Hz low cut, 3 clip stages (last biased) with a coupling high-pass, 3-pole cab low-pass (~7 kHz top), upper-mid grind band. Voiced in v0.2 against rendered spectra (tools/moshpit_tone.py).
- [x] **METAL drum kit** (drum_voice.c / eng_drum.c `DK_METAL`) + `METAL KIT` preset.
- [x] **TRIT chord** (chord.c `CH_TRIT`): root, b5, octave.
- [ ] First CI run green. Expected follow-ups from the test suite:
  - `tests/drum_test.c` METAL row of `KTGT` holds *estimated* t-30 / centroid targets: replace with the values the
    test prints for METAL.
  - `tests/golden.txt` gains renders for the new preset/type: after listening to the demos (CI artifact
    `test-renders`: `build/drum_demo/`, `build/insert_demo/`), accept them with `GOLDEN_UPDATE=1`.
  - `tests/target_budget.txt` / `cpu_baseline.txt`: check AMP's added cost (two one-poles + a second softclip per
    sample) is within budget; `BUDGET_UPDATE=1` once accepted.

### Phase 1 — make it Moshpit
- [x] Splash ("MOSHPIT", `v0.1 / ` Felucca's version, the blood drip) and the ABOUT page (name, versions, source).
- [x] BLOOD palette (`tools/gen_ui_palettes.py`; the splash drip in its red).
- [x] Own package identity `FM-1_666` (release builds `FM-1_6XY`); the update loader keeps `ota-FM-1_900`, which
  every installer's community-loader rule expects. Checked by the community tests.
- First test on the real FM-1 (see "Testing on hardware" below).

### Phase 2 — the riff machine
- [x] **Riff preset bank**: ANALOG CHUG, METAL LEAD, DJENT, DOOM, TREMOLO and TRIO GROWL BASS, each with AMP on its
  INSERT (`preset_t.ins`, appended). Felucca-Engines is vendored in `firmware/engines` (MIT) to carry them.
- [x] FM6 **FM GROWL**: FM BASS's patch driven hard into AMP (MIDI program 8; FM6's bank moves to 9..).
- [x] (v0.3, MENU > AUDIO > PALM MUTE) **Palm mute on velocity/accent**: accented steps open; unaccented steps get a shorter decay and a lower cutoff
  (a per-track switch, implemented through the modulation matrix's velocity source if possible, else a new MOD
  destination).
- **Drop tunings**: global TUNE already exists; add a quick "DROP" transpose in the SCL layer (−2, −5, −7 semitones)
  so C4 on the keys plays the open low string.
- [x] Scales PHDOM (Phrygian dominant) and HUNG (Hungarian minor), appended; the SCL layer's grid scrolls.

### Phase 3 — the drummer
- [x] **BPM to 300**: every tempo-derived length divides by it (no overflow); external MIDI clock to 300; LFO SYNC
  and SLICER tests sweep 300. (The metal stress test runs at 240, and at 300 for ANALOG + AMP x4.)
- [x] **Metal beat library** on SEQ TOOLS > BEAT (each press the next): BASIC, BLAST, HAMMER BLAST, SKANK, D-BEAT,
  GALLOP, DOUBLE BASS, BREAKDOWN, RIFF KICK (the kick on the first riff track's notes and accents).
- [x] (v0.3) Fills: TOM FILL and SNARE ROLL in the BEAT library.

### Phase 4 — mix and performance
- [x] **KICK DUCK**: every kick of a DRUM track takes 4 dB off the AMP tracks, back over ~60 ms.
- [x] FX layer **KILL** (F5 by default): every track muted while held.
- [x] FX layer **DIVE** (G5 by default): the synth tracks bend down 2 octaves over a beat, back in 0.15 s.
- [x] FX layer **BREAKDOWN** (assignable): every track but DRUM low-passed to ~400 Hz over half a beat.
- [x] BREAKDOWN is half time too: the sequencer at half speed while it runs (internal clock).
- [x] **GLUE** (MENU > AUDIO > GLUE, OFF by default): a bus compressor before the limiter, 2:1 above -14 dBFS,
  +3 dB makeup. OFF leaves every sound as before.

### Phase 5 — release
- [x] Six demo clips (riff bank + METAL KIT + the beat library), rendered by `tests/insert_test.c` into the
  `test-renders` artifact, their levels in the log.
- [x] The MOSHPIT Quick Guide (a Claude doc; exports to PDF / Word).
- [x] **DEMO song**: a new unit (no autosave yet, RESTORE LAST ON) powers on with it, ready for PLAY: CHUG,
  GROWL BASS, METAL LEAD on PHDOM, METAL KIT GALLOP, 170 BPM. Rendered with the demos.
- GitHub release with the `.fwsc`, checksums, licences (as Felucca's `--release` build produces).
- Optional: submit to thefirmwarehub.com.

## Testing on hardware

1. Keep the way back: M-VAVE's stock firmware (V16 from m-vave.com/download; V15 from Felucca's installer
   "Return to official V15").
2. Use a known-good USB-C **data** cable, close every other MIDI app, keep the FM-1 charged and connected for the
   whole update.
3. First try the build in the browser emulator (`web/emu`, `build/emu/`) — same code, no risk.
4. Install with `python3 tools/fm1_install.py --info` (identity check), then `tools/fm1_install.py build/felucca.fwsc`.
5. If it stays dark: the chip's boot mode (USB device `WL80UBOOT`) — rescue tools are listed in
   docs/FELUCCA_README.md ("If the FM-1 does not start").

## Community tests (CI job `community-tests`, tests/ext/)

Run on every built package, with the tools pinned in `tests/ext/fetch.sh`:

- **Adafruit's FM-1 Firmware Flasher** (`fm1proto.py`, a port of M-VAVE's WebUpdate.js): header, entry table and
  every entry's CRC, the community identity, flash image size and alignment, the loader's own name.
- **m-bootloader's package reader** (`fwsc.py`): an independent reading of the identity weave and the CRCs, so a
  unit running the open bootloader accepts the package.
- **fm1-emu** (`fm1-live --bench`), the package run unchanged: boots and plays on the original and the newer
  UC25HQ80 flash chip, CPU headroom (lowest clock that still plays), a flaky second core, real timing
  (`FM1_STRICT`), the autosave reaching the flash on both chips and booting from it, and a power cut in 5 places
  of a flash write followed by a reboot.
- **Metal stress** (same job): the heaviest setup built over USB with the editor protocol and kept by the autosave:
  three synth tracks of power chords on all 16 steps (9 notes a step for 8 voices), a METAL KIT blast, AMP on all
  four tracks, 240 BPM; on ANALOG and on FM6, each also with the INSERT off. It must play without dropouts at
  240 MHz and with real cycle timing; the lowest clock that still plays, and AMP's cost, are reported. The audio of
  each scenario is in the `community-tests` artifact as a .wav.
- **Known limit:** FM6 on all three synth tracks at that load *plus* AMP x4 is just past the chip under real timing
  (33 starved halves in 12 s after the one-table AMP, 78 before; clean with the INSERT off, and ANALOG + AMP x4 is
  clean). Far beyond real use, so accepted and reported, not gated (the count moves with code layout in the flash —
  seen 33 .. 70; the INSERT OFF run 0 .. 8 — more than with AMP's own work).
  A RAM-resident AMP loop was tried and measured worse (44). If it matters later: a voice cap with FM6 + AMP.

## Upstream

Pull Felucca releases regularly (`git remote add upstream https://github.com/hugelton/Felucca.git`); Moshpit's
changes are small and append-only so merges stay easy. Generic improvements (e.g. AMP) could be offered upstream.
