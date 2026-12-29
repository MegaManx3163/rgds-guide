# rgds-guide

[Português (Brasil)](README.pt-BR.md)

A small, fast game guide viewer for the **Anbernic RG DS** running **ROCKNIX**.
The game stays on the top screen and the guide sits on the bottom one, scrolled
by touch.

This is an early prototype, not a finished add-on.

## Install

No computer tools or typing on the handheld needed.

1. Download `rgds-guide.zip` from the
   [Releases page](https://github.com/MegaManx3163/rgds-guide/releases).
2. Turn on the handheld's Wi-Fi and file sharing, then open
   `\\<handheld-ip>\games-roms\ports` on your computer.
3. Unzip everything into that folder.
4. On the handheld, update the game list, open **Ports** and run
   **Install RGDS Guide**. A welcome page appears on the bottom screen.

To remove it, run **Uninstall RGDS Guide**. Your guides are kept.

### Optional: GameFAQs browser

Run **Install GameFAQs Browser** from Ports. It downloads Mozilla Firefox (about
80 MB, 400 MB installed) from Mozilla and adds a **GameFAQs** button to the guide
list.

1. Start a game, press **L1 + X**, then tap the three stripes and **GameFAQs**.
2. Find a guide by tapping links. Typing does not work, because the window never
   takes focus from the game.
3. Tap **Save to guides** on each section you want. It keeps the page you are
   looking at, like Ctrl+S, and never opens other pages by itself.
4. Tap **X**. The saved sections are one guide in your list.

Firefox is pinned to the tested version and does not update itself, so it will not
receive security fixes. Use it for guides only.

## Made with AI

The code and this README were written by an AI, **Claude Sonnet 5.6**
(Anthropic), working through Claude Code. A human had the idea, directed the
work and tested it on the handheld. The code has not had an independent review.

## Tested on

One device: an Anbernic RG DS with ROCKNIX `20261226`, on 28 December 2026.
Nothing else has been tried.

| What | Status |
|---|---|
| Guide on the bottom screen, menu or game on the top one | Worked on the device |
| Text and pictures from guide pages saved in a browser | Worked on the device |
| 37 saved sections joined into one guide (759 pictures) | Worked on the device |
| Section menu and draggable scrollbar | Worked on the device |
| L1 + X opens the viewer | Worked on the device |
| Delete, keyboard, text size, Portuguese screens | Checked on the device with simulated taps and screenshots, not yet by hand |
| Bookmarks, search with highlighting, grouping by system | Checked on the device with simulated taps and screenshots, not yet by hand |
| Searching StrategyWiki and downloading one guide (40 pages, 420 pictures) | Worked on the device, run over SSH |
| Install and uninstall scripts | Worked on the device, run over SSH; not yet from the Ports menu |
| GameFAQs browser and Save to guides, on a formatted and a plain-text guide | Worked on the device |
| Installing the browser with the Ports script | Checked over SSH, not yet from the Ports menu |
| Closing the viewer when the game exits | Not tested |
| Hotkey still in place after a reboot | Not tested |
| Sites other than StrategyWiki | Not tested |

## Use

Press **L1 + X** to open or close the viewer. It opens the guide named like the
running game (`My Game.sfc` and `My Game.txt` or `.htm`), otherwise a list.

- Drag to scroll, flick to coast, or drag the bar on the right edge.
- The outline button opens the section menu.
- The three-stripe button lists the guides in `/storage/roms/guides` and in the
  last game's folder.
- The X closes it. It reopens where you left off.
- **Text size:** A- and A+ in the section menu.
- **Find:** in the section menu; tap a result to jump to it.
- **Bookmarks:** **+ Mark** in the section menu saves your place. They are listed
  above the sections; hold one to remove it.
- **By system:** guides are grouped under their system, the current game's first.
  Downloads go to `/storage/roms/guides/<system>/`; put your own there too,
  using the ROM folder's name (`snes`, `psx`, ...).
- **Delete a guide:** hold it in the list, release, and confirm.
- **Language:** follows EmulationStation; English and Brazilian Portuguese. The
  guides themselves are not translated.
- It never opens the gamepad, so the game keeps the buttons. The game also sees
  L1 and X when you press them.

### Downloading guides

In the guide list, the down-arrow button opens a keyboard, filled in with the
last game you started. Change the name if you like, tap search, then tap a result to download it, with pictures, into `/storage/roms/guides`. It takes
a few minutes for a big guide, and the X cancels.

The sites it searches are listed in `/storage/roms/guides/sources.txt`. StrategyWiki
is on by default. You can add other MediaWiki wikis, one `Name | api.php address`
per line. Check that a site allows it first. Downloads are one guide at a time,
with pauses between requests. StrategyWiki's `robots.txt` asks crawlers to stay
out of the path its API is on; this tool only fetches what you ask for, but use
it considerately.

Downloaded guides credit their source and license at the top. Keep that if you
share one.

### Adding your own pages

Save a page from your browser as "Webpage, Complete" and copy the `.htm` file
**and** its `_files` folder to `/storage/roms/guides`, for example over
ROCKNIX's network share. Do not rename either one. Without the folder there are
no pictures. Plain UTF-8 `.txt` files work too.

To join several sections into one guide, on the handheld:

```sh
cd /storage/roms/guides
python3 -I /storage/rgds-guide/htm2txt.py "My Game.txt" pages/*.html
```

The converter expects the HTML layout of GameFAQs formatted guides. GameFAQs
pages are only ever saved by you in your browser.

## Build

Needs [Zig](https://ziglang.org/), curl, tar, Python and SSH access to your handheld.

```sh
DEVICE=root@<handheld-ip> ./build.sh
./release.sh        # makes dist/rgds-guide.zip
```

The install script lays `guide-hotkey.sh` over ROCKNIX's
`/usr/bin/game-guides-tool` at each boot; uninstalling puts the original back.

If you still use the default ROCKNIX root password, change it.

## How the bottom screen works

ROCKNIX moves fullscreen windows to the top screen unless they use one of a few
window class names. The viewer uses `rocknix-bottom-app`, which ROCKNIX keeps on
the bottom screen without giving it focus.

## Not done yet

- Translating guides (StrategyWiki is in English)
- A search source in Portuguese

## Guides and copyright

No guides are included. They belong to their authors. Keep your copies for your
own use, and follow the terms of the site they come from. GameFAQs does not
allow automated downloading, so this project does not do it.

## License

GPL-2.0-or-later, the same license ROCKNIX uses for its scripts.
