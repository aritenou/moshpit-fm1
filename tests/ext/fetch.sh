#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Moshpit: fetch the community FM-1 test tools at pinned versions into DEST (default build/ext-tools).
#   tests/ext/fetch.sh [DEST]
# Bump a pin on purpose, after reading what changed upstream.
set -e
DEST="${1:-build/ext-tools}"
ADAFRUIT=427362778b1fe5565557c033e1073338c6e06456      # adafruit/Adafruit_Learning_System_Guides (GPL-3.0 file)
MBOOT=f71b87f2ff37ac857344f54b6c887e8ac5827985         # jvitkauskas/m-bootloader (MIT)
EMU=badaa012777a7d395c7af4a254abedffe622556c           # joakimeriksson/fm1-emu (MIT), built from source:
                                                       # its release 0.5.1 writes no starvedHalves in --bench JSON
mkdir -p "$DEST"
curl -fsSL -o "$DEST/fm1proto.py" \
  "https://raw.githubusercontent.com/adafruit/Adafruit_Learning_System_Guides/$ADAFRUIT/FM-1_Flasher/FM-1_Flasher_Code/lib/fm1proto.py"
for f in fwsc.py bankcb.py; do
  curl -fsSL -o "$DEST/$f" "https://raw.githubusercontent.com/jvitkauskas/m-bootloader/$MBOOT/tools/$f"
done
if [ ! -x "$DEST/fm1-live" ] || [ "$(cat "$DEST/fm1-live.commit" 2>/dev/null)" != "$EMU" ]; then
  rm -rf "$DEST/fm1-emu-src"
  git init -q "$DEST/fm1-emu-src"
  git -C "$DEST/fm1-emu-src" fetch -q --depth 1 https://github.com/joakimeriksson/fm1-emu.git "$EMU"
  git -C "$DEST/fm1-emu-src" checkout -q FETCH_HEAD
  (cd "$DEST/fm1-emu-src" && cargo build --release -p fm1-live)
  cp "$DEST/fm1-emu-src/target/release/fm1-live" "$DEST/fm1-live"
  echo "$EMU" > "$DEST/fm1-live.commit"
  rm -rf "$DEST/fm1-emu-src"
fi
echo "ext tools in $DEST: fm1proto.py fwsc.py bankcb.py fm1-live (fm1-emu $EMU)"
