# Spurious Dictionary Reader

An offline dictionary reader for the M5Stack Tab5 (ESP32-P4) and the
CardputerZero. It reads Kiwix's ZIM files (Wiktionary, Wikipedia) and
StarDict dictionaries from the microSD card or a USB drive, with a
sounds-like search for words you can't spell in a StarDict one. The
dictionary it was built for is Wiktionary.

![Searching by prefix, a definition, and a sounds-like search](docs/screenshot.png)

## What is here

- **`m5tab5/`** -- the Tab5 firmware. Search by prefix on an on-screen
  keyboard, synonyms from the `.syn`, definitions that scroll, a Double
  Metaphone sounds-like search ("fonetik" finds phonetic), dictionaries
  downloaded from Kiwix's library, and a settings screen to switch
  dictionaries and list the libraries it was built from.
  It reads `.dict` and dictzip'd `.dict.dz` files of any size the card's
  exFAT holds, and Kiwix's `.zim` files directly. It builds as an ELF on
  the feckless ABI, run boxed in RISC-V user mode by a launcher such as
  [Avoidant](https://github.com/Sudrien/avoidant-launcher-for-m5tab5), and
  as a standalone `.bin` with that ELF inside. See
  [m5tab5/README.md](m5tab5/README.md) for using and building it.
- **`cardputerzero/`** -- the same reader for the CardputerZero, an APPLaunch
  app on its 320x170 screen and keyboard: type, pick, read, Tab for
  sounds-like, Home for the dictionaries. It also reads Kiwix's ZIM files
  (Wiktionary, Wikipedia) directly, and downloads them from Kiwix's library
  on the device, resuming where a download stopped. Built on the CardputerZero
  application template (LVGL, CMake presets, the BSP cross toolchain, a
  Debian package, a desktop simulator); the StarDict and Double Metaphone
  code is m5tab5/'s, compiled from there. See
  [cardputerzero/README.md](cardputerzero/README.md).
- **`tools/zim2stardict.py`** -- converts a Kiwix Wiktionary ZIM to
  StarDict with pyGlossary: one language section per page (`--lang`) or the
  whole page (`--whole-page`), HTML or plain text (`--text`), ZIM redirects
  as synonyms. It runs on every CPU and resumes after an interruption.
  Dependencies are in `tools/requirements.txt`; the script's docstring has
  the apt route.
- **`tools/sdorder.py`** -- finds where a `.idx`/`.syn` pair is out of the
  order the reader expects.

Both readers have their screens in English, 简体中文, 日本語, Español, Português,
Français and Italiano: chosen in the Tab5's settings, and by `LANG` on the
CardputerZero.

Built on [feckless-libs-for-m5tab5](https://github.com/Sudrien/feckless-libs-for-m5tab5),
followed at `main` in `m5tab5/main/idf_component.yml`. CI
(`.github/workflows/m5tab5.yml`) builds the standalone `.bin`, the app
`.bin` and the `.elf` with ESP-IDF 6.1;
`.github/workflows/cardputerzero.yml` tests the CardputerZero simulator,
builds the arm64 `.deb`, and installs and starts it on Debian 13 before a
release. What either builds is attested:
`gh attestation verify <file> --repo Sudrien/spurious-dictionary-reader`.

`ARCHITECTURE.md` has the history, patch by patch; `CLAUDE.md` says how
patches are made.

## Planned

- Old xz-compressed ZIM files on the Tab5 (it reads Kiwix's zstd ones).
- Sounds like for ZIM files.
- Listings in the Avoidant flasher and the M5Stack burner.

MIT License; see [LICENSE](LICENSE).
