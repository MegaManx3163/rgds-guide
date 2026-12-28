# rgds-guide

A small, fast game guide viewer for the **Anbernic RG DS** running **ROCKNIX**.
The game stays on the top screen and the guide sits on the bottom one, scrolled
by touch.

This is an early prototype, not a finished add-on.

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
| Guide list button | Not confirmed |
| Searching StrategyWiki and downloading one guide (40 pages, 420 pictures) | Worked on the device, run over SSH |
| The Download button by touch | Not confirmed |
| Sites other than StrategyWiki | Not tested |
| Closing the viewer when the game exits | Not tested |
| Hotkey still in place after a reboot | Not tested |

## Use

Press **L1 + X** to open or close the viewer. It opens the guide named like the
running game (`My Game.sfc` and `My Game.txt` or `.htm`), otherwise a list.

- Drag to scroll, flick to coast, or drag the bar on the right edge.
- The outline button opens the section menu.
- The three-stripe button lists the guides in `/storage/roms/guides` and in the
  last game's folder.
- The X closes it. It reopens where you left off.
- It never opens the gamepad, so the game keeps the buttons. The game also sees
  L1 and X when you press them.

### Downloading guides

In the guide list, the down-arrow button searches for the last game you started.
Tap a result to download it, with pictures, into `/storage/roms/guides`. It takes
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

## Build and install

Needs [Zig](https://ziglang.org/), curl, tar and SSH access to your handheld.

```sh
H=root@<handheld-ip>
DEVICE=$H ./build.sh
ssh $H mkdir -p /storage/rgds-guide /storage/roms/guides /storage/.config/autostart
scp rgds-guide htm2txt.py fetch.py sources.txt guide-hotkey.sh $H:/storage/rgds-guide/
scp autostart.sh $H:/storage/.config/autostart/rgds-guide
ssh $H 'chmod +x /storage/rgds-guide/rgds-guide /storage/rgds-guide/guide-hotkey.sh /storage/.config/autostart/rgds-guide && /storage/.config/autostart/rgds-guide'
```

`autostart.sh` lays `guide-hotkey.sh` over ROCKNIX's `/usr/bin/game-guides-tool`
at each boot. To undo it, delete `/storage/.config/autostart/rgds-guide` and
reboot.

If you still use the default ROCKNIX root password, change it.

## How the bottom screen works

ROCKNIX moves fullscreen windows to the top screen unless they use one of a few
window class names. The viewer uses `rocknix-bottom-app`, which ROCKNIX keeps on
the bottom screen without giving it focus.

## Not done yet

- A ready-made download and install script for other owners
- An on-screen keyboard, for searching by another name
- Removing cached copies of deleted guides

## Guides and copyright

No guides are included. They belong to their authors. Keep your copies for your
own use, and follow the terms of the site they come from. GameFAQs does not
allow automated downloading, so this project does not do it.

## License

GPL-2.0-or-later, the same license ROCKNIX uses for its scripts.
