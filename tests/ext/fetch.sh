#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Moshpit: fetch the community FM-1 test tools at pinned versions into DEST (default build/ext-tools).
#   tests/ext/fetch.sh [DEST]
# Bump a pin on purpose, after reading what changed upstream.
set -e
DEST="${1:-build/ext-tools}"
ADAFRUIT=427362778b1fe5565557c033e1073338c6e06456      # adafruit/Adafruit_Learning_System_Guides (GPL-3.0 file)
MBOOT=f71b87f2ff37ac857344f54b6c887e8ac5827985         # jvitkauskas/m-bootloader (MIT)
EMU=v0.5.1                                             # joakimeriksson/fm1-emu release (MIT)
mkdir -p "$DEST"
curl -fsSL -o "$DEST/fm1proto.py" \
  "https://raw.githubusercontent.com/adafruit/Adafruit_Learning_System_Guides/$ADAFRUIT/FM-1_Flasher/FM-1_Flasher_Code/lib/fm1proto.py"
for f in fwsc.py bankcb.py; do
  curl -fsSL -o "$DEST/$f" "https://raw.githubusercontent.com/jvitkauskas/m-bootloader/$MBOOT/tools/$f"
done
curl -fsSL -o "$DEST/fm1-emu.tar.gz" \
  "https://github.com/joakimeriksson/fm1-emu/releases/download/$EMU/fm1-emu-${EMU#v}-linux-x86_64.tar.gz"
mkdir -p "$DEST/fm1-emu" && tar -xzf "$DEST/fm1-emu.tar.gz" -C "$DEST/fm1-emu"
LIVE="$(find "$DEST/fm1-emu" -name fm1-live -type f | head -n 1)"
chmod +x "$LIVE"
ln -sfn "$(cd "$(dirname "$LIVE")" && pwd)/fm1-live" "$DEST/fm1-live"
echo "ext tools in $DEST: fm1proto.py fwsc.py bankcb.py fm1-live ($EMU)"
