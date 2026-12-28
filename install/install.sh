#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# Run from the Ports menu. Instala o rgds-guide / installs rgds-guide.
HERE="$(cd "$(dirname "$0")" && pwd)/rgds-guide-files"
DEST=/storage/rgds-guide
exec >/storage/rgds-guide-install.log 2>&1
set -e

grep -aq "RG DS" /proc/device-tree/model || { echo "Only the Anbernic RG DS is supported."; exit 1; }

mkdir -p "$DEST" /storage/roms/guides /storage/.config/autostart
pidof rgds-guide >/dev/null && kill $(pidof rgds-guide) && sleep 1
cp "$HERE/rgds-guide" "$HERE/htm2txt.py" "$HERE/fetch.py" "$HERE/sources.txt" "$HERE/guide-hotkey" "$HERE/welcome.txt" "$DEST/"
mv "$DEST/guide-hotkey" "$DEST/guide-hotkey.sh"
cp "$HERE/autostart" /storage/.config/autostart/rgds-guide
chmod +x "$DEST/rgds-guide" "$DEST/guide-hotkey.sh" /storage/.config/autostart/rgds-guide
[ -e /storage/roms/guides/sources.txt ] || cp "$HERE/sources.txt" /storage/roms/guides/
/storage/.config/autostart/rgds-guide
echo "installed"

export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland
setsid "$DEST/rgds-guide" "$DEST/welcome.txt" >"$DEST/log.txt" 2>&1 </dev/null &
sleep 3
