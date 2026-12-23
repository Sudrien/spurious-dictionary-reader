# Spurious -- the Tab5 firmware

Spurious Dictionary Reader for the M5Stack Tab5 (ESP32-P4): it reads
Kiwix's ZIM files and StarDict dictionaries.

## Using it

Put a Kiwix `.zim` file -- `wiktionary_en-simple_all_nopic_2026-10.zim`,
say, from [library.kiwix.org](https://library.kiwix.org) -- or a StarDict
dictionary -- its `.ifo`, `.idx`, and `.dict` or `.dict.dz` -- in a folder
called `dict` on the microSD card or a USB drive, or in a folder inside
that one. A ZIM is read as it is: its articles in title order, a redirect
shown with where it leads, a page as text. ZIM titles are case-sensitive;
when what is typed starts none, its first letter in the other case is
tried, so "greenh" finds Wikipedia's "Greenhouse ...". A ZIM has no
sounds-like search, and an old xz-compressed one is refused with the
reason (Kiwix's current files are zstd). For sounds-like, convert the
ZIM to StarDict; `tools/zim2stardict.py` writes them in that shape:

    tools/zim2stardict.py --whole-page --text wiktionary_en-simple_all_nopic_2026-10.zim out/
    cp -r out/wiktionary_en-simple_all_nopic_2026-10 /media/card/dict/

Or download one on the Tab5: *Download a dictionary* when there is
none, or *Download dictionaries* in the settings. A Wi-Fi network is
typed on the screen (one saved by another feckless app is known
already); then Kiwix's Wiktionary and Wikipedia files are listed,
filtered by what you type -- the screen's language at first, "eng" for
English. A file goes to `dict/` on the card (or the drive), three
connections at once, paused and resumed at will, after a restart too;
one past 4 GB needs an exFAT card. *Open it* opens it when it is done.

At power-on it opens the only dictionary it finds, or lists them. Type
on the keyboard and the list shows the headwords from there on, those
that start with what you typed highlighted; a synonym from the `.syn`
shows the headword it leads to after it. *Up* and *Down* page the list,
or drag the scrollbar at its right edge. The keyboard has shift (twice
for caps lock) and `#+` for symbols; case does not change what is found.
Its layout is the screen language's: an accent page for Spanish, French,
Italian and Portuguese, kana from romaji for Japanese, pinyin for Chinese.
For those last two, a strip over the keyboard offers the kanji or hanzi,
once its table has been downloaded to the card: tap the strip.
Tap a word for its definition; drag it to scroll, *Up* and *Down* to
page it, *Back* to return. Pulling the card closes the dictionary and
goes back to looking.

The gear at the top right opens the settings: the *Sounds like* switch,
the language (English, 简体中文, 日本語, Español, Português, Français or
Italiano, kept across a power-off), every dictionary on the card and the drive (tap one to open it), and the
libraries the firmware was built from with their versions and licences.
The battery's charge is in the header, before the gear.
Under a launcher, *Exit to launcher* is at the foot beside *Back*.

*Sounds like* switches the list to the words that sound like what was typed
-- "fonetik" finds phonetic, "definately" definitely -- nearest spelling
first. It uses Double Metaphone keys, worked out for every word the
first time it is used (a progress bar; 55 ms for Simple English on a
PC, more on the Tab5), and kept while the dictionary is open.

The `.idx`, and the `.syn` or `.syn.dz`, are read into PSRAM whole:
about 1 MB for Simple English Wiktionary, plus 8 bytes a word once
*Sounds like* has been used. A `.idx.gz` is not read. If the files are not in
StarDict's order -- pyGlossary has written some that are not quite -- the
list is sorted when the dictionary opens.

## Building

ESP-IDF 6.1 or later:

    idf.py set-target esp32p4
    idf.py build
    idf.py merge-bin -o spurious_standalone.bin

The standalone image flashes at 0x0 and boots the reader as the factory
app. `build/spurious.bin` is the app alone, for
[Avoidant](https://github.com/Sudrien/avoidant-launcher-for-m5tab5) to
install into app2 -- the partition table is Avoidant's.
`build/spurious_reader.app.elf` is the reader itself, built by `elf/`
for the feckless ABI: a launcher loads it into a RISC-V user-mode box.
Both `.bin`s carry the same ELF and run it boxed, the panel on core 0
and the reader on core 1.

The board bring-up is Avoidant's: the panel, backlight, text, IO
expanders, touch and USB host, and the card and the drive, from
[feckless-libs-for-m5tab5](https://github.com/Sudrien/feckless-libs-for-m5tab5)'s
components, all followed at `main` in `main/idf_component.yml`. exFAT is
built in: feckless-libs' `fatfs` patches this IDF's FatFs at configure
time; `CONFIG_FECKLESS_FATFS_EXFAT=n` builds FAT32 only.

`main/stardict.c` and `main/dmeta.c` are plain C. `test/stardict` builds
them on a host:

    make -C test/stardict run     # over dictionaries it makes
    test/stardict/lookup ../out/<name>/<name>.ifo cat '~fonetik'

With only the `.ifo` it reads every definition once and checks the rows'
order. `test/stardict/dmeta_check.py <.idx>` compares `dmeta.c` with the
Python Metaphone package over every headword (`pip install metaphone`).

`make -C test` runs these and the firmware's other host tests, as CI does:
the scrollbar, the battery's words, the translations and Kiwix's feed. They
want a C compiler and Python, not ESP-IDF.

## Licences other than MIT

- feckless-libs' `usb_host_msc` and `usb_host_uac`: Espressif's esp-usb
  class drivers, Apache-2.0, with the Tab5's fixes (their own licence
  files and change notes inside).
- `components/tinfl`: the inflater from miniz 3.0.2, MIT (its own
  `LICENSE`). The ESP32-P4's ROM has none.
- `components/zstd`: zstd 1.5.7's decoder, BSD-3-Clause (its own
  `LICENSE`), for ZIM files: upstream's single-file `zstddeclib.c`, made
  and prefixed by `update.sh`.
- The exFAT fatfs is IDF's component (Apache-2.0) around ChaN's FatFs.
- Ark12 in the graphics handler is SIL OFL-1.1.

MIT License; see [LICENSE](../LICENSE).
