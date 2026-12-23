# Spurious on the CardputerZero

The dictionary reader for the [CardputerZero](https://github.com/CardputerZero):
Kiwix's ZIM files (Wiktionary, Wikipedia) read directly and downloaded on the
device, and the same StarDict reader and sounds-like search as the Tab5
firmware, on the CardputerZero's 320x170 screen and keyboard, as an APPLaunch
app.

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

Two kinds, side by side:

- **ZIM files**, openZIM's format, as [Kiwix](https://library.kiwix.org)
  publishes Wiktionary, Wikipedia and the rest: read directly, no
  conversion. The list is the file's articles in title order, a redirect
  shown with where it leads; an article is its page reduced to text (the
  article's body, without the skin, scripts, audio tables, references or
  category links, the licence line kept). Old files (namespaces, xz) and new
  (libzim 7's title listing, zstd) both read (`../m5tab5/main/zim.c`, plain C, the Tab5 builds it too).
  Titles are case-sensitive, as the file sorts them: when what is typed
  starts nothing, its first letter in the other case is tried, so
  "greenh" finds Wikipedia's "Greenhouse ...". No sounds-like search yet.
- **StarDict dictionaries** -- an `.ifo` with its `.idx` and `.dict` or
  dictzip'd `.dict.dz`, and a `.syn` if there is one -- as
  `../tools/zim2stardict.py` writes them, with the sounds-like search.

They are looked for, each folder and one level of folders below it, in:

1. `$SPURIOUS_DICT_PATH`, colon separated;
2. `$XDG_DATA_HOME/spurious/dict`, else `~/.local/share/spurious/dict`;
3. `~/dict`;
4. `/media/*/dict` and `/media/*/*/dict` -- a dict folder on a card or USB
   drive, as Raspberry Pi OS mounts them;
5. `/mnt/*/dict`;
6. `/usr/share/spurious/dict`, and `/usr/share/stardict/dic`, where Debian's
   stardict dictionary packages put theirs.

The first, by name, opens; the others are behind HOME.

### Arabic, Persian, Urdu and Hebrew

Letters are joined and lines go from right to left, against the right margin,
with vowel signs; where a shadda has a vowel over it, the shadda is drawn. An
entry goes the way of its ZIM file's language, so an Arabic word in English
Wiktionary is explained from left to right; a StarDict dictionary does not
say its language, and there it is the way most of the entry's letters go.
`src/view/rtl.cpp` does it, Defeatist Music Player's. They cannot be typed
yet: such words are reached by moving through the list.

## Downloading from Kiwix

HOME, then D: Kiwix's library (library.kiwix.org's OPDS catalog), Wiktionary
and Wikipedia in every language, with each file's size; the language LANG
names comes first. Type to filter (`simple`, `en_all`, `nopic`), TAB
switches between Wiktionary and Wikipedia, ENTER downloads the one picked
into `~/dict`. It needs the network Raspberry Pi OS has set up (Wi-Fi or
Ethernet); the app sets up none.

- A download goes to `<file>.zim.part`, renamed when whole, and opens by
  itself if no dictionary is open. ESC leaves it running; the dictionaries
  page shows its progress.
- DEL stops it. Stopped, cut off or the app closed, ENTER on the same file
  later carries on from the `.part`'s size (an HTTP Range); a dropped
  connection is retried five times, from where it was.
- A file larger than the card's free space (less 64 MB) is refused before
  anything is fetched: Wikipedia in English with pictures is over 100 GB.
  `wiktionary_en-simple_all_nopic` is 31 MB; English Wiktionary without
  pictures about 8 GB.

`tools/kiwix_stub.py <folder of .zim>` stands in for Kiwix's library on a
PC: `SPURIOUS_KIWIX_LIBRARY=http://127.0.0.1:8099` points the app at it.
`--rate` throttles a download, `--drop-after` cuts the first one short, to
see resuming.

## Keys

| Page | Key | Does |
| --- | --- | --- |
| Every page | ESC held 3 s | Exit, from any page, typing or help included. Half a second in, a card says so; let go before the 3 s, nothing happens |
| Search | letters, digits, space, punctuation | Type; the list follows it through the dictionary |
| | BACKSPACE (hold: clear), DEL | Delete a character, or all |
| | UP / DOWN (hold: goes on) | Pick a word |
| | LEFT / RIGHT | Six rows up or down |
| | ENTER | Read the definition |
| | TAB | Spelled / sounds like (Double Metaphone: "fonetik" finds phonetic; StarDict only) |
| | HOME | The dictionaries |
| | ESC | Clear what is typed |
| Definition | F / X, UP / DOWN | Scroll a line (hold: goes on) |
| | Z / C, LEFT / RIGHT, TAB, SPACE | Scroll a page |
| | ESC, ENTER, BACKSPACE | Back to the list |
| Dictionaries | F / X, UP / DOWN, ENTER | Pick one and open it |
| | D | Download from Kiwix |
| | R | Look for dictionaries again (a drive put in since) |
| | T | Light / dark, kept as the template keeps it |
| | ESC, HOME | Back to the list |
| Download | letters, digits, `_ -` | Filter the list |
| | Fn+UP / DOWN, LEFT / RIGHT | Pick; six at a time |
| | TAB | Wiktionary / Wikipedia |
| | ENTER | Download (or carry on with) the one picked |
| | DEL | Stop the download; it resumes later |
| | ESC | Back to the dictionaries; the download goes on |
| Any | HELP | These keys, for the page showing |
| | PRINT SCREEN | A screenshot, to `~/Pictures/Screenshots` |
| | Fn+U, Fn+I | The screen dimmer, brighter: 10 to 100 % in tens, as the launcher's; held, it goes on. The launcher's own setting is not changed |

The arrows, HOME and the rest are the keyboard's Fn layer, as the simulator's
virtual keypad has them (Fn+F up, Fn+X down, Fn+Z left, Fn+C right, Fn+K
home). Where nothing is typed -- a definition, the dictionaries -- F X Z C
are the arrows without Fn, as in Errant Moving Map. On the device the keys are read from evdev with a US layout, Shift and
Caps Lock (`src/platform/linux_input.cpp`).

## Languages

The Tab5's seven: English, 简体中文, 日本語, Español, Português, Français and
Italiano, as `LANG` names one when the app starts; anything else is English.
What libcurl and the dictionary readers say of an error is English still.
`LANG=ja_JP.UTF-8 ./spurious` shows one in the simulator, which draws in the
device's font where it is installed (`sudo apt install fonts-noto-cjk`).

The words are marked in the source (`_("...")`, `_p("...", n)`, `N_("...")`;
`src/i18n/tr.h`), kept in `i18n/<language>.yml` and compiled into
`src/i18n/i18n_tab.c` by the Tab5's tool. From the top of the repository:

```shell
T="--src cardputerzero/src --yml cardputerzero/i18n --out cardputerzero/src/i18n/i18n_tab.c"
python3 m5tab5/tools/i18n.py $T extract   # new strings into the YAML, as ~
python3 m5tab5/tools/i18n.py $T compile   # the YAML into the table
```

`ctest` fails while either is behind the source. The hints at the bottom have
308 px, the help's lines 160: look at a new one in every language.

## Building

Everything here is the template's; see its README for macOS and Windows. On
Debian or Ubuntu, with CMake 3.31 or later:

```shell
sudo apt install build-essential cmake ninja-build libpng-dev libjpeg-dev \
  libfmt-dev libsdl2-dev libfreetype-dev zlib1g-dev \
  libzstd-dev liblzma-dev libcurl4-openssl-dev
cd cardputerzero
cmake --preset linux-x86-64
cmake --build --preset linux-x86-64-dbg
SPURIOUS_DICT_PATH=../out ./build/linux-x86-64/Debug/spurious
```

`make -C test/zim` builds `zimcheck`, the ZIM reader on a PC under ASan
(`zimcheck <file.zim> [word] [--all]`); CI runs it on openZIM's test files.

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
(a prerelease; Debian version 0.2.0~pre1, which 0.2.0 replaces). Before it is
released it is installed with apt on Debian 13, arm64, and started, so a
library missing from `Depends` stops the release. Then it is added to the
tag's release beside the Tab5 firmware, and a plain vX.Y.Z on main is written
back into main's `CMakeLists.txt` and `app-builder.json`. Each package is
attested: `gh attestation verify <file> --repo Sudrien/spurious-dictionary-reader`.

`ctest --test-dir build/linux-x86-64 -C Debug` runs the tests, which CI runs
too: the keys, the brightness, right-to-left text and the translations.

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
| `/usr/share/doc/spurious/` | This file and the licence texts |

No systemd service is installed (`APP_INSTALL_SYSTEMD_SERVICE` is off): it is
an app started from the launcher.

## The store's listing

It is the `store` section of `app-builder.json`: the category is Lifestyle,
the share code `SPUR`. A share code is 4 characters, unique in the store. The
maintainer and the author are Errant Moving Map's.

## Fonts

Text is drawn in Noto Sans CJK (`fonts-noto-cjk`) or, where that is not
found, the launcher's AlibabaPuHuiTi (`applaunch`), the package depending on
both; then DejaVu Sans (`fonts-dejavu-core`, which the package depends on:
Arabic, Hebrew, IPA and the rest of a Wiktionary page), then LVGL's
Montserrat. Chinese is drawn with the Japanese forms of the characters, the
first face in Noto's file.

## Licences

MIT. The app links libzstd (BSD), liblzma (0BSD) and libcurl (curl
licence), the system's. What a ZIM holds is under its own licence --
Wikimedia's are CC BY-SA, which is why an article's licence line is kept.
The template's code and assets are M5Stack's, MIT; the icon fonts' and
keyboard fonts' licences are in `assets/fonts/LICENSE.txt`. The title line's
art -- the clock's and battery's tabs, the Ethernet mark -- is the
CardputerZero Store's, M5Stack's, MIT (`src/view/widgets/store_assets/`).
The package has these texts, and LVGL's, in `/usr/share/doc/spurious/`.
