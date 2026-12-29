#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# Stands in for ROCKNIX's /usr/bin/game-guides-tool.
#   with a ROM path (a game is starting): remember that game's guide
#   without arguments (L1 + X):           open the viewer, or close it
# The viewer shows the game's own guide if there is one, otherwise the list.

VIEWER=/storage/rgds-guide/rgds-guide
STATE=/storage/.config/sdl2text/game_guide.path

running() { pidof rgds-guide >/dev/null; }
close_viewer() { running && kill $(pidof rgds-guide); }

if [ -n "${1}" ]; then
  close_viewer
  mkdir -p "${STATE%/*}"
  rm -f "${STATE}"
  echo "${1%/*}" >"${STATE%/*}/game.dir"
  echo "${1##*/}" >"${STATE%/*}/game.rom"
  rom_dir="${1%/*}"
  system="${rom_dir##*/}"
  name="${1##*/}"
  mkdir -p "/storage/roms/guides/${system}"
  own="/storage/roms/guides/${system}/${name%.*}"
  for guide in "${1%.*}".txt "${1%.*}".htm "${1%.*}".html "${own}".txt "${own}".htm "${own}".html; do
    if [ -f "${guide}" ]; then
      echo "${guide}" >"${STATE}"
      break
    fi
  done
  exit 0
fi

# the same buttons close the GameFAQs browser
if pgrep -f rgds-browser/profile >/dev/null; then
  pkill -f rgds-browser/browser.sh
  pkill -f rgds-browser/profile
  exit 0
fi

if running; then
  close_viewer
  exit 0
fi

mkdir -p /storage/roms/guides
# the language chosen in EmulationStation
export RGDS_LANG="$(sed -n 's/^system.language=//p' /storage/.config/system/configs/system.cfg 2>/dev/null)"
export RGDS_GAME_DIR="$(cat "${STATE%/*}/game.dir" 2>/dev/null)"
export RGDS_GAME="$(cat "${STATE%/*}/game.rom" 2>/dev/null)"
export RGDS_SYSTEM="${RGDS_GAME_DIR##*/}"

export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland
if [ -f "${STATE}" ]; then set -- "$(cat "${STATE}")"; else set --; fi
setsid "${VIEWER}" "$@" >/storage/rgds-guide/log.txt 2>&1 </dev/null &

# if it was opened during a game, close it when the game ends
if pgrep -f runemu.sh >/dev/null; then
  setsid bash -c 'while pgrep -f runemu.sh >/dev/null && pidof rgds-guide >/dev/null; do sleep 2; done
    pgrep -f runemu.sh >/dev/null || kill $(pidof rgds-guide)' >/dev/null 2>&1 </dev/null &
fi
exit 0
