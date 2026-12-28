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
| Showing a text guide | Worked on the device |
| Showing pictures | Worked on the device with a generated test picture |
| Converting a saved guide page to text | Worked with one real page |
| Pictures from a really saved guide page | Not tested yet |
| Joining several saved pages | Tested on the PC with made-up pages only |

## Use

The viewer takes a UTF-8 text file. On the handheld, over SSH:

```sh
export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland
/storage/rgds-guide/rgds-guide "/storage/roms/snes/My Game.txt"
```

- Drag to scroll, flick to coast.
- Tap the X in the top-right corner to close it. It reopens where you left off.
- It never opens the gamepad, so the buttons stay with the game.

A line of the form `@img WIDTH HEIGHT path` shows a picture, with the path
relative to the guide file.

### Converting a page you saved

Save a guide section from your browser as "Webpage, Complete", then:

```sh
python -I htm2txt.py guide.txt section1.htm section2.htm
```

The converter expects the HTML layout of GameFAQs formatted guides. It does not
download anything.

## Build

Needs [Zig](https://ziglang.org/), curl, tar and SSH access to your handheld.

```sh
DEVICE=root@<handheld-ip> ./build.sh
scp rgds-guide root@<handheld-ip>:/storage/rgds-guide/
```

Create `/storage/rgds-guide` on the handheld first. If you still use the default
ROCKNIX root password, change it.

## How the bottom screen works

ROCKNIX moves fullscreen windows to the top screen unless they use one of a few
window class names. The viewer uses `rocknix-bottom-app`, which ROCKNIX keeps on
the bottom screen without giving it focus.

## Not done yet

- A hotkey to open and close the guide (ROCKNIX's L1 + X still opens its own
  built-in viewer)
- Closing the guide when the game exits
- Choosing between several guides for one game
- Sending guides to the handheld over the network

## Guides and copyright

No guides are included. They belong to their authors. Keep your copies for your
own use, and follow the terms of the site they come from. GameFAQs does not
allow automated downloading, so this project does not do it.

## License

GPL-2.0-or-later, the same license ROCKNIX uses for its scripts.
