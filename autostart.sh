#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# /usr is read-only, so lay our script over ROCKNIX's guide tool at each boot.
# mountpoint(1) does not see a mounted file, so look in /proc/mounts
grep -q " /usr/bin/game-guides-tool " /proc/mounts ||
  mount --bind /storage/rgds-guide/guide-hotkey.sh /usr/bin/game-guides-tool
