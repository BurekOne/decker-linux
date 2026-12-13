# Decker for Linux

A native Linux port of **Decker**, the cyberpunk hacking RPG by **Shawn Overcash**,
with the bug fixes and gameplay changes made by **palparepa**.

In the 22nd century you are a decker: you jack into corporate systems, dodge or
crash their ICE, steal and sabotage data for pay, and spend the money on a
better deck, better programs and a better place to live.

## Credits

**Decker** — game design, art and programming by **Shawn Overcash** (2001–2004);
sound effects by Aaron Smith. Released by its author as free software under the
GNU GPL.

- Original site: [Decker home page](https://web.archive.org/web/2004/http://www.caro.net/dsi/decker/index.htm) (archived; the site is offline)
- Source code: [sourceforge.net/projects/decker](https://sourceforge.net/projects/decker/)

**Fixes and changes** — by **palparepa**, from their 2018 web remake, Web Decker.
This port applies the same fixes and changes to the original C++ code, and uses
palparepa's HTML help page and their 3D map, explosion and stop-button images.

- palparepa on GitHub: [github.com/palparepa](https://github.com/palparepa)
- Web Decker: [palparepa.github.io/decker](https://palparepa.github.io/decker/) ([source](https://github.com/palparepa/decker))
- The full lists: [fixes](https://palparepa.github.io/decker/help.html#fixes) and [changes](https://palparepa.github.io/decker/help.html#changes)

All credit for the game belongs to Shawn Overcash, and for the fixes and changes to
palparepa. This repository only adds what it takes to run the game natively on
Linux.

## What's in this port

- The original Decker 1.12 C++ sources (`src/game`), changed only where Linux
  needed it or where a fix or change was applied (every such place is marked
  `LINUX:`, `palparepa fix` or `palparepa change`).
- A small MFC-on-SDL2 layer (`src/mfc`) that gives the game the windows, dialogs,
  controls, drawing, sound and help it expects from Windows. The dialogs are
  read from the original `Decker.rc`.
- palparepa's fixes: ICE generation (as the Hard option), deck sorting, special
  orders, the refund message, Scan on a COP, scan/evaluate progress, ICE
  initialisation, area generation hangs and quest I/O nodes, Run Program
  contracts, leaving a node through a portal, and the query fixes.
- palparepa's changes: volume, Hard difficulty and "View ICE after analysis"
  options; Wait Week; an easy first contract; Accept from the contract list;
  a draggable map with a 3D mode; security node controls only once identified;
  varied damage images and the data bomb explosion; area attacks without a
  target; Virus as the default attack; Ctrl+Up/Down in the deck; the analysis %
  in View ICE; "U" for a menu of the node's actions; a Stop program button,
  and unloading takes a turn; guardians and gateways only guard their home
  node; Ironman saves before the first move in the Matrix.
- Saves are the original `.dsg` format, kept in `~/.local/share/decker/saves`.
  Settings go to `~/.config/decker`.
- F1 opens the help (palparepa's HTML version of the original help) in your browser.

## Install

From the AUR:

```bash
yay -S decker-linux
```

It can't be installed together with the AUR's `decker` / `decker-bin` (a
different program, also called Decker), since both install `/usr/bin/decker`.

Then start **Decker** from your menu, or run `decker`.

## Build from source

Needs a C++17 compiler, SDL2, SDL2_ttf, SDL2_mixer, fontconfig and Python 3
(for the resource converter). The game looks best with the Liberation fonts.

```bash
make
```

```bash
make run
```

```bash
sudo make install PREFIX=/usr
```

`make SAN=1` builds with AddressSanitizer and UBSan into `build/san`.

## License

The original Decker sources are GPL-2.0-or-later (`LICENSE.GPL-2`). palparepa's
remake, from which the help page, a few images and the fixes come, is GPL-3.0.
The port as a whole is therefore distributed under the **GNU General Public
License version 3 or later** (`LICENSE`).
