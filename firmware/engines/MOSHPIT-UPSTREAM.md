# Felucca-Engines in MOSHPIT

`firmware/engines` is a plain copy (not a submodule) of
[Felucca-Engines](https://github.com/hugelton/Felucca-Engines) (MIT, `LICENSE` kept here) at upstream commit
`9a304aac5b2c29b14f38b8c7777f2dea5531bb92`, with MOSHPIT's additions on top:

- the riff bank's presets in `src/eng_analog.c` (CHUG, METAL LEAD, DJENT, DOOM, TREMOLO) and `src/eng_trio.c`
  (GROWL BASS), each with AMP on its INSERT;
- the `ins` (INSERT type) field of `preset_t` in `src/felucca_engine.h`.

Every change is marked `MOSHPIT`. To take a newer upstream: copy its tree over, keep these additions (they are
appended, so a merge is normally only the new upstream code), and update the commit above.
