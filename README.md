# Spurious Dictionary Reader

An offline dictionary reader for the M5Stack Tab5 (ESP32-P4). It reads
StarDict dictionaries from the microSD card or a USB drive, with a
sounds-like search for words you can't spell. The dictionary it was built
for is Wiktionary, converted from a Kiwix ZIM dump.

![Searching by prefix, a definition, and a sounds-like search](docs/screenshot.png)

## What is here

- **`m5tab5/`** -- the Tab5 firmware. Search by prefix on an on-screen
  keyboard, synonyms from the `.syn`, definitions that scroll, a Double
  Metaphone sounds-like search ("fonetik" finds phonetic), and a settings
  screen to switch dictionaries and list the libraries it was built from.
  It reads `.dict` and dictzip'd `.dict.dz` files of any size the card's
  exFAT holds. It builds as an ELF on the feckless ABI, run boxed in RISC-V
  user mode by a launcher such as
  [Avoidant](https://github.com/Sudrien/avoidant-launcher-for-m5tab5), and
  as a standalone `.bin` with that ELF inside. See
  [m5tab5/README.md](m5tab5/README.md) for using and building it.
- **`tools/zim2stardict.py`** -- converts a Kiwix Wiktionary ZIM to
  StarDict with pyGlossary: one language section per page (`--lang`) or the
  whole page (`--whole-page`), HTML or plain text (`--text`), ZIM redirects
  as synonyms. It runs on every CPU and resumes after an interruption.
  Dependencies are in `tools/requirements.txt`; the script's docstring has
  the apt route.
- **`tools/sdorder.py`** -- finds where a `.idx`/`.syn` pair is out of the
  order the reader expects.

Built on [feckless-libs-for-m5tab5](https://github.com/Sudrien/feckless-libs-for-m5tab5),
followed at `main` in `m5tab5/main/idf_component.yml`. CI
(`.github/workflows/m5tab5.yml`) builds the standalone `.bin`, the app
`.bin` and the `.elf` with ESP-IDF 6.1.

`ARCHITECTURE.md` has the history, patch by patch; `CLAUDE.md` says how
patches are made.

## Planned

- Reading ZIM files directly, without converting them.
- Boards other than the Tab5: the Cardputer Zero.
- Listings in the Avoidant flasher and the M5Stack burner.

MIT License; see [LICENSE](LICENSE).
