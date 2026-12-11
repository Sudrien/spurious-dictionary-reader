# Spurious on the CardputerZero

The dictionary reader for the [CardputerZero](https://github.com/CardputerZero):
the same StarDict reader and sounds-like search as the Tab5 firmware, on the
CardputerZero's 320x170 screen and keyboard, as an APPLaunch app.

![A prefix search, a definition, and a sounds-like search](screenshot/search.png)
![](screenshot/definition.png)
![](screenshot/sounds-like.png)

It is built on the [CardputerZero application template](https://github.com/CardputerZero/template)
(LVGL 9.5, CMake presets, the BSP cross toolchain, the Debian package and the
desktop simulator), with the template's demo pages replaced by the reader. The
dictionary code is not copied: `../m5tab5/main/stardict.c`, `dmeta.c` and the
vendored inflater in `../m5tab5/components/tinfl` are compiled from where they
are, with `src/dict/sd_io_posix.c` for reading the `.dict` or `.dict.dz`.

## Dictionaries

StarDict dictionaries -- an `.ifo` with its `.idx` and `.dict` or dictzip'd
`.dict.dz`, and a `.syn` if there is one -- as `../tools/zim2stardict.py`
writes them. They are looked for, each folder and one level of folders below
it, in:

1. `$SPURIOUS_DICT_PATH`, colon separated;
2. `$XDG_DATA_HOME/spurious/dict`, else `~/.local/share/spurious/dict`;
3. `~/dict`;
4. `/media/*/dict` and `/media/*/*/dict` -- a dict folder on a card or USB
   drive, as Raspberry Pi OS mounts them;
5. `/mnt/*/dict`;
6. `/usr/share/spurious/dict`, and `/usr/share/stardict/dic`, where Debian's
   stardict dictionary packages put theirs.

The first, by name, opens; the others are behind HOME.

## Keys

| Page | Key | Does |
| --- | --- | --- |
| Search | letters, digits, space, punctuation | Type; the list follows it through the dictionary |
| | BACKSPACE (hold: clear), DEL | Delete a character, or all |
| | UP / DOWN (hold: 5 rows) | Pick a word |
| | LEFT / RIGHT | Five rows up or down |
| | ENTER | Read the definition |
| | TAB | Spelled / sounds like (Double Metaphone: "fonetik" finds phonetic) |
| | HOME | The dictionaries |
| | ESC | Clear what is typed; held 3 s with nothing typed, exit |
| Definition | F / X, UP / DOWN | Scroll a line (hold: a page) |
| | Z / C, LEFT / RIGHT, TAB, SPACE | Scroll a page |
| | ESC, ENTER, BACKSPACE | Back to the list |
| Dictionaries | F / X, UP / DOWN, ENTER | Pick one and open it |
| | R | Look for dictionaries again (a drive put in since) |
| | T | Light / dark, kept as the template keeps it |
| | ESC, HOME | Back to the list |
| Any | HELP | These keys, for the page showing |
| | PRINT SCREEN | A screenshot, to `~/Pictures/Screenshots` |

The arrows, HOME and the rest are the keyboard's Fn layer, as the simulator's
virtual keypad has them (Fn+F up, Fn+X down, Fn+Z left, Fn+C right, Fn+K
home). Where nothing is typed -- a definition, the dictionaries -- F X Z C
are the arrows without Fn, as in Errant Moving Map. On the device the keys are read from evdev with a US layout, Shift and
Caps Lock (`src/platform/linux_input.cpp`).

## Building

Everything here is the template's; see its README for macOS and Windows. On
Debian or Ubuntu, with CMake 3.31 or later:

```shell
sudo apt install build-essential cmake ninja-build libpng-dev libjpeg-dev \
  libfmt-dev libsdl2-dev libfreetype-dev zlib1g-dev
cd cardputerzero
cmake --preset linux-x86-64
cmake --build --preset linux-x86-64-dbg
SPURIOUS_DICT_PATH=../out ./build/linux-x86-64/Debug/spurious
```

For the device, with `aarch64-linux-gnu-gcc` and `g++` installed (the BSP
sysroot is downloaded into `.cache/` on the first configure):

```shell
cmake --preset cp0-cross
cmake --build --preset cp0-cross-rel
(cd build/cp0-cross && cpack -C Release)   # dist/spurious_0.1.0_arm64.deb
```

or `cmake --workflow --preset cp0-cross-package`, which `deploy.sh` runs before
copying the package to a device (`REMOTE_USER=pi REMOTE_HOST=... ./deploy.sh`).
On the device: `sudo apt install ./spurious_0.1.0_arm64.deb`.

CI (`../.github/workflows/cardputerzero.yml`) builds the simulator and the
package. On a tag the package takes the tag's version -- v0.2.0 makes
`spurious_0.2.0_arm64.deb`, v0.2.0-pre1 `spurious_0.2.0_pre1_arm64.deb`
(Debian version 0.2.0-pre1) -- is added to the tag's release beside the
Tab5 firmware, and a plain vX.Y.Z on main is written back into main's
`CMakeLists.txt` and `app-builder.json`.

In the simulator, `SPURIOUS_CONFIG=<file>` reads and writes that file in
place of `config/spurious.conf`, so a scripted run leaves the repository
alone.

## Installed

| Path | What |
| --- | --- |
| `/usr/bin/spurious` | The reader |
| `/etc/spurious.conf` | Defaults (the theme); a change is kept in `~/.config/spurious/spurious.conf`, read over it |
| `/usr/share/spurious/` | Fonts and images |
| `/usr/share/APPLaunch/applications/spurious.desktop` | The launcher's entry |
| `/usr/share/APPLaunch/share/images/spurious*.png` | Its icons |

No systemd service is installed (`APP_INSTALL_SYSTEMD_SERVICE` is off): it is
an app started from the launcher.

## Before publishing to the store

`app-builder.json` still has two of the template's `TODO`s: the store
categories and the share code, a 4-character code unique in the store. The
maintainer and the author are Errant Moving Map's. The store rejects the
`TODO`s unedited.

## Licences

MIT. The template's code and assets are M5Stack's, MIT; the icon fonts' and
keyboard fonts' licences are in `assets/fonts/LICENSE.txt`.
