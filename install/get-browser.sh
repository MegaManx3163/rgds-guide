#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
# Optional: adds the GameFAQs button by downloading Firefox from Mozilla.
# Run "Install RGDS Guide" first. Rode o instalador principal antes.
HERE="$(cd "$(dirname "$0")" && pwd)/rgds-guide-files"
B=/storage/rgds-browser
VERSION=162.0.2
SHA256=de62283e2f965c2e25a55d51e65842b96da354445abaa22417a1eceee81d5dac
URL="https://download-installer.cdn.mozilla.net/pub/firefox/releases/${VERSION}/linux-aarch64/en-US/firefox-${VERSION}.tar.xz"
NOTE=/storage/rgds-guide/browser-status.txt
exec >/storage/rgds-browser-install.log 2>&1

export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland
# a message on the bottom screen
show() {
  echo "$*"
  [ -x /storage/rgds-guide/rgds-guide ] || return 0
  pidof rgds-guide >/dev/null && kill $(pidof rgds-guide) && sleep 1
  printf '%s\n' "$@" >"${NOTE}"
  rm -f "${NOTE}.line"
  setsid /storage/rgds-guide/rgds-guide "${NOTE}" >/storage/rgds-guide/log.txt 2>&1 </dev/null &
}
fail() { show "Browser not installed / Navegador não instalado" "" "$1"; sleep 3; exit 1; }

grep -aq "RG DS" /proc/device-tree/model || fail "Only the Anbernic RG DS is supported."
[ -x /storage/rgds-guide/rgds-guide ] || fail "Run Install RGDS Guide first."
[ "$(df -Pk /storage | awk 'NR==2 {print $4}')" -gt 900000 ] || fail "Not enough free space (900 MB)."

show "Downloading Firefox (about 80 MB)..." "Baixando o Firefox (cerca de 80 MB)..." "" "Please wait. / Aguarde."
mkdir -p "$B"
curl -sSfL -o "$B/firefox.tar.xz" "$URL" || fail "Download failed. Check Wi-Fi."
echo "${SHA256}  $B/firefox.tar.xz" | sha256sum -c - || fail "The download did not match Mozilla's checksum."
show "Unpacking... / Descompactando..."
rm -rf "$B/firefox"
tar -xf "$B/firefox.tar.xz" -C "$B" || fail "Could not unpack."
rm -f "$B/firefox.tar.xz"

mkdir -p "$B/firefox/defaults/pref" "$B/firefox/distribution"
cp "$HERE/browser/autoconfig.js" "$B/firefox/defaults/pref/"
cp "$HERE/browser/rgds.cfg" "$B/firefox/"
cp "$HERE/browser/policies.json" "$B/firefox/distribution/"
cp "$HERE/browser/user.js" "$B/"
cp "$HERE/browser/browser" "$B/browser.sh"
chmod +x "$B/browser.sh"
show "Browser installed / Navegador instalado" "" "Tap the three stripes, then GameFAQs." "Toque nos três riscos e depois em GameFAQs."
sleep 3
