#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# Removes rgds-guide. Your guides in /storage/roms/guides are kept.
exec >/storage/rgds-guide-install.log 2>&1
pidof rgds-guide >/dev/null && kill $(pidof rgds-guide)
rm -f /storage/.config/autostart/rgds-guide
while grep -q " /usr/bin/game-guides-tool " /proc/mounts; do umount /usr/bin/game-guides-tool || break; done
for f in rgds-guide htm2txt.py fetch.py sources.txt guide-hotkey.sh welcome.txt welcome.txt.line log.txt text-size; do
  rm -f "/storage/rgds-guide/$f"
done
rm -rf /storage/rgds-guide/cache /storage/rgds-guide/__pycache__
for f in browser-status.txt browser-status.txt.line text-size-fixed; do rm -f "/storage/rgds-guide/$f"; done
# the optional browser, including anything you signed in to with it
pkill -f rgds-browser/profile
rm -rf /storage/rgds-browser
rm -f /storage/rgds-browser-install.log
rmdir /storage/rgds-guide 2>/dev/null
echo "removed"
