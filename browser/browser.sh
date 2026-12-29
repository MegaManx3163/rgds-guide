#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# Open GameFAQs for the current game on the bottom screen; reopen the viewer after.
B=/storage/rgds-browser
export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
export MOZ_ENABLE_WAYLAND=1 MOZ_APP_REMOTINGNAME=rocknix-bottom-app
# the last game started, as recorded at its launch
rom="$(cat /storage/.config/sdl2text/game.rom 2>/dev/null)"
[ -n "${rom}" ] && RGDS_GAME="${rom}"
url=https://gamefaqs.gamespot.com/
if [ -n "${RGDS_GAME}" ]; then
  url="$(python3 -I -c 'import sys,urllib.parse; sys.path.insert(0,"/storage/rgds-guide"); import fetch
print("https://gamefaqs.gamespot.com/search?game=" + urllib.parse.quote_plus(fetch.game_name(sys.argv[1])))' "${RGDS_GAME}")"
fi
mkdir -p $B/home $B/profile
cp $B/user.js $B/profile/user.js
HOME=$B/home $B/firefox/firefox --name rocknix-bottom-app --profile $B/profile --no-remote "${1:-$url}" >$B/log.txt 2>&1
[ -n "${RGDS_SELFTEST}" ] || /storage/rgds-guide/rgds-guide >/storage/rgds-guide/log.txt 2>&1
