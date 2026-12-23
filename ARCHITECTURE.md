# Architecture

## Series

### 0000s -- toward v0.1.0, and on from it

v0.1.0 was tagged after 0028.

- **0001 Clean up CLAUDE.md for this project.** Removes hardware notes and
  patch history inherited from another project; keeps the patch workflow
  and ESP-IDF build rules. Documentation only, not built or run.
- **0002 Add tools/zim2stardict.py.** Converts a Kiwix Wiktionary ZIM to a
  StarDict dictionary with pyGlossary: keeps one language section per page
  (`--lang`, default English), turns ZIM redirects into `.syn` synonyms,
  skips `Category:`-style titles, stores HTML or plain text (`--text`).
  Run only on a small hand-built ZIM (2 entries, 1 synonym, dictzip
  output read back); not run on a real Kiwix dump, so the section
  layout handling is unproven against one.
- **0003 Note the apt packages for tools/zim2stardict.py.** Docstring now
  lists `python3-bs4 python3-libzim python3-pyglossary` as the Debian
  route, plus the lxml and dictzip needs. Documentation only; the apt
  package names were not checked against a Debian mirror from the session.
- **0004 Progress output for tools/zim2stardict.py.** Prints an opening
  line, then count/percent/rate/ETA lines for the redirect scan and the
  conversion every 5 s (`--progress-interval`), a notice before the silent
  pyGlossary write, and timings. `--quiet` leaves only the final summary.
  Checked on the small test ZIM only; the rate and ETA are untested at
  real-dump scale.
- **0005 Fix the apt route in tools/zim2stardict.py's docstring.** 0003
  implied a Debian package for python-idzip; there is none. The apt line
  now adds `python3-lxml dictzip`, and python-idzip is marked pip-only.
  Checked on Ubuntu 24.04: `dictzip` is in the archive, and with
  python-idzip uninstalled the script wrote a `.dict.dz` that
  `dictzip -d -c` read back.
- **0006 Whole-page mode and heading report for tools/zim2stardict.py.**
  A run on `wiktionary_en-simple_all_nopic_2026-10.zim` (54840 entries)
  kept 3 entries and skipped 54186 for "no English section": the
  per-language `<h2>` lookup does not fit that dump. Adds `--whole-page`
  (keep the page body, no language lookup) and, when pages without the
  section outnumber kept ones 10:1, a warning listing the `<h2>` ids seen
  on a sample, so the next run says what to pass. Pages whose bytes lack
  the language string are now skipped without a parse. Checked on
  hand-built ZIMs only; not yet run on the real Simple English dump, so
  what `--whole-page` keeps from its pages (title, navigation) is unseen.
- **0007 Clean page content in tools/zim2stardict.py.** `--whole-page` on
  the Simple English dump (0006 run, 54189 entries) kept the Vector skin
  chrome, navboxes and audio tables, and `--text` put every inline element
  on its own line. Now only `.mw-parser-output` is kept; audio tables,
  navboxes, images, edit links and empty bullets are dropped; text mode
  is block-aware (numbered `ol`, `-` for `ul`, one line per table row); HTML
  mode drops attributes and unwraps links and spans. Full run on
  `wiktionary_en-simple_all_nopic_2026-10.zim` with `--whole-page --text`:
  `54189 entries, 475 synonyms; skipped 4 namespaced, 0 empty` in 7m44s,
  `.dict.dz` 3.1 MB (was 4.2 MB). `cat` and `!` read as intended; not yet
  seen on a Tab5. The "without English section" count is no longer
  printed under `--whole-page`.
- **0008 Start m5tab5/: a reader on Duplicitous's base.** The build setup
  is duplicitous-for-m5tab5's at 291f83a -- exFAT vendoring, its patched
  usb_host_msc, partition table, `main/idf_component.yml` and
  `dependencies.lock` (copied unchanged, so the lock still matches),
  sdkconfig less the launcher's app rollback, and the CI workflow
  renamed. New: `main/stardict.c` (.ifo, .idx in PSRAM, .dict or
  dictzip'd .dict.dz through miniz 3.0.2's tinfl, vendored as
  `components/tinfl` since the P4's ROM has none; HTML reduced to text),
  and `main/main.c` (find dictionaries under `/dict` on card or drive,
  keyboard search over the .idx, paged definitions). Host test
  `test/stardict` on the Simple English dictionary in `out/`: every one
  of 54189 definitions read through dictzip, ASan/UBSan clean. Built on
  IDF v6.1 with `IDF_COMPONENT_MANAGER=0` and scratch components (see
  CLAUDE.md): no warnings, `spurious.bin binary size 0xe5db0 bytes ...
  (55%) free` of the 2 MB factory slot. Not built with the component
  manager, not on IDF 5.5, not run on a Tab5.
- **0009 Synonyms and a sounds-like search.** `main/stardict.c` reads the
  `.syn` or `.syn.dz` and merges it with the `.idx` into rows; a synonym
  row shows and opens its headword. `out/`'s `.idx` turned out not to be in
  StarDict's order (115 inversions, `AKA` before `Aaqib`), which breaks a
  binary search, so the rows are checked and sorted at open when they are
  not. `main/dmeta.c` is Double Metaphone written from Philips' reference;
  `sd_sounds_like()` keys every row on first use and ranks rows sharing a
  key by edit distance. The search screen's *sounds* key switches to it.
  Host: `54189 words, 475 synonyms, 54664 rows (files out of order: sorted
  at open)`, every definition read, rows in order, keys for all rows in
  55 ms; `dmeta_check.py` against Metaphone 0.6: `53806 agree, 383 differ
  in a known place, 0 otherwise`. Built on IDF v6.1 as 0008 was, no
  warnings, `0xe8900 bytes ... (55%) free`. Not run on a Tab5; 0008 has
  not been either.
- **0010 Inflate .syn.dz without miniz's on-stack decompressor.** First
  run on a Tab5, of 0009 (cbbb2c5, IDF v6.1-829): the 236 GB SDHC/SDXC
  card mounted (`tab5_storage: microSD mounted at /sd`), USB host up, then
  `Guru Meditation Error: Core 0 panic'ed (Stack protection fault)` in
  task main, backtrace `slurp at main/stardict.c:243` -- opening the
  `.syn.dz`. `tinfl_decompress_mem_to_heap()` keeps its ~11 KB
  `tinfl_decompressor` on the stack; the main task has 8 KB. `slurp()` now
  allocates the decompressor and, from the gzip trailer's ISIZE, the
  output, and inflates in one call. Deepest frames in the firmware build
  (`-fstack-usage`): sd_open 864, define 672, scan 624 bytes. Host tests
  as for 0009 pass; built on IDF v6.1; not yet rerun on the Tab5.
- **0011 Keep the vendored inflater's symbols away from the P4's ROM.**
  0010 on the Tab5: the card mounted, then `Guru Meditation Error: Core 0
  panic'ed (Store access fault)` in `tlsf_free`, from `free()` in
  `slurp()` opening the `.syn.dz`; a corrupted heap header read `'d r`, the
  first synonym's text. The P4 before rev 3 links
  `esp32p4.rom.eco0_4.ld`, which defines `tinfl_decompress` and its
  siblings at ROM addresses, and those beat `components/tinfl`'s at link
  time (`nm`: `4fc000f8 A tinfl_decompress`). So the ROM's older inflater
  ran against this miniz's `tinfl_decompressor`, a different struct, and
  wrote past it -- and 0009's crash, PC in ROM, was the same call, not only
  the stack. `miniz_export.h` now prefixes every exported name with
  `spurious_`; the app's two inflate calls `jal spurious_tinfl_decompress`
  and nothing calls the ROM addresses (objdump). Host tests pass; built on
  IDF v6.1; not yet rerun on the Tab5.
- **0012 Quiet the empty-slot probe.** 0011 on the Tab5 works: after the
  card went in, `tab5_storage: microSD mounted at /sd`, then `spurious:
  wiktionary_en-simple_all_nopic_2026-10: 54189 words, 475 synonyms (out
  of order: sorted), opened in 980 ms`. Before it, every second with no
  card logged `sdmmc_common: sdmmc_init_ocr: send_op_cond (1) returned
  0x107` and two `vfs_fat_sdmmc` errors (and idf.py monitor its HINT
  lines). Those two tags are now silent and SD_HOST warnings-only, set in
  app_main before storage starts (CONFIG_LOG_DYNAMIC_LEVEL_CONTROL is on
  by default). Built on IDF v6.1; not yet rerun on the Tab5.
- **0013 A build banner on the console.** app_main's first line is
  `spurious: === Spurious <version>, built <date> <time>, ESP-IDF <ver> ===`,
  from esp_app_get_description(): the version is CI's version.txt (the tag
  or ref), else git describe. Built on IDF v6.1; not yet run on the Tab5.
- **0014 Make zim2stardict fast and resumable.** Pages are converted by
  `--jobs` worker processes (default one per CPU), each chunk of
  `--chunk` entries committed to `<name>.work.sqlite` in the output
  directory; a run killed partway (tested with SIGKILL) picks up from the
  last committed chunk when started again with the same arguments, and
  refuses a work file made from another ZIM or other options unless given
  `--restart`. One process is twice as fast as before: the junk
  selectors were 16 soupsieve tree walks per page, now one hand-written
  pass, and the language section is no longer parsed a second time.
  Redirects are collected in the same pass. Works with python-libzim's
  renamed `get_entry_by_id`. On a 24k-entry test ZIM, 47 s became 22 s
  on one core; the .ifo/.idx/.dict/.syn are byte-identical to the old
  script's for HTML, `--text`, `--whole-page` and `--limit`. Not run on a
  real Wiktionary dump.
- **0015 Read multi-member .dict.dz; refuse what the Tab5 cannot seek to.**
  `dz_open` walks idzip's back-to-back gzip members (one holds ~1.8 GiB
  of dictzip chunks) and joins their tables; each member's end is found
  by inflating its final block, and every member but the last must be
  whole chunks. A file position past 2 GiB is refused at open, for a
  `.dict.dz` and (from the furthest offset in the `.idx`) for a plain
  `.dict`: off_t is 32 bits on ESP-IDF (`vfs_fat_lseek` logs it with
  `%ld`), so fseek stops there. zim2stardict: `--large-file` no longer
  implies `--no-dictzip` (it needs python-idzip and checks before
  converting); the work file is kept after writing unless
  `--remove-work`, so a rewrite with other output options skips the
  conversion; it warns about a file over 2 GiB and an `.idx` over 24 MiB.
  Host tests pass on single- and 8-member files (ASan/UBSan) and refuse a
  plain `.dict` reaching 3 GiB, a sparse two-member `.dict.dz` reaching
  past 2 GiB and a truncated one. Not built on IDF; not run on the Tab5.
- **0016 Read the .dict through FatFs, past 2 GiB.** `main/sd_io.h`:
  64-bit random reads of the `.dict` or `.dict.dz`. On the Tab5,
  `main/sd_io_fatfs.c` (from aimless-moving-map's `main/ffread.c`) maps
  the VFS path to its FatFs drive with `storage_of_path()` and
  `storage_ff_drive()` and reads with `f_lseek()`/`f_read()` -- FSIZE_t
  is 64 bits with exFAT -- holding the storage I/O lease a
  STORAGE_IO_CHUNK at a time; on a host, `test/stardict/sd_io_stdio.c`
  with fseeko(). 0015's 2 GiB refusals are gone: a plain `.dict` and a
  `.dict.dz` read at any size the card's filesystem holds.
  `CONFIG_FATFS_USE_FASTSEEK=y` (`rm sdkconfig`): opening a dictionary
  should log `sd_io: 0:/dict/<name>.dict[.dz]: fast seek, N of M table
  items`, and `no fast seek` if the value did not take. Host tests pass,
  including a sparse 5 GiB `.dict` with every definition past 5 GiB and a
  real 2.4 GB two-member `.dict.dz` with every definition past 2.25 GB.
  `sd_io_fatfs.c` compiles with -Werror against IDF v6.0's ff.h (FAT32
  and exFAT settings) and feckless-storage v0.1.0's headers, ESP log and
  heap calls stubbed. Not built on IDF; not run on the Tab5.
- **0017 feckless-libs v0.3.0: the libraries, exFAT and the class
  drivers from one place.** The four feckless repositories this pinned
  (graphics handler v0.2.7, storage handler v0.1.0, drivers v0.5.9) are
  archived; their code is components of feckless-libs-for-m5tab5, and
  the manifest names them there at v0.3.0 -- the drivers v0.5.10 and
  graphics v0.2.9 underneath, whose inits may run twice. With them come
  three that were copied here from Duplicitous: fatfs, IDF's FatFs with
  exFAT patched at configure time (in place of cmake/exfat.cmake,
  cmake/idfcopy.cmake and tools/enable_exfat.sh, deleted, with the
  .gitignore line for components/fatfs); usb_host_msc, the same patched
  1.3.0 that was components/usb_host_msc, deleted; and usb_host_uac, in
  place of the registry's 1.5.0. TAB5_NO_EXFAT is
  CONFIG_FECKLESS_FATFS_EXFAT=n now. Duplicitous is Avoidant
  (avoidant-launcher-for-m5tab5) and aimless-moving-map
  errant-moving-map: the READMEs, CLAUDE.md and the comments that named
  them follow (sdkconfig.defaults' changes are comments; no `rm
  sdkconfig` for them). Built in m5tab5/ with ESP-IDF release/v6.1 and
  the component manager off, against feckless-libs v0.3.0: `fatfs
  (feckless): exFAT`, no warnings, spurious.bin 0xebb20 bytes;
  `make -C m5tab5/test/stardict` builds. `dependencies.lock` not
  updated. After applying: delete m5tab5/components/fatfs and build/,
  and `rm sdkconfig`. Not on a Tab5.
- **0018 The reader as an ELF on the feckless ABI, and a standalone
  .bin.** Lothesome's and Unprofitable Mahjong's shape. `elf/` builds
  main.c, stardict.c, sd_io_fatfs.c and dmeta.c into
  spurious_reader.app.elf, tinfl linked in, everything else taken from
  a launcher: the feckless ABI and its storage section, version 2 --
  fast seek, so sd_io_fatfs.c keeps its cluster map (feckless-libs'
  5003, v0.5.0). app_main() is the ELF's, starts with
  `feckless_abi_require()` and `feckless_abi_require_storage()`, and
  finds storage up: NVS, the USB host and storage moved to
  `main/standalone.c`, the .bin's app_main, which brings them up in
  Avoidant's order and runs the embedded ELF. Every feckless component
  at v0.5.0, with feckless_abi and feckless_abi_storage;
  sdkconfig.defaults has what feckless_abi requires and recommends. CI
  publishes the .elf with the two .bins. Built in m5tab5/ with ESP-IDF
  v6.1 and the component manager off: `feckless_abi: 72 symbols, all
  in feckless_abi_v1 + feckless_abi_storage_v2`, an ELF of 34564 bytes,
  spurious.bin 0x135100, no warnings. `dependencies.lock` not updated;
  `rm sdkconfig`. Not on a Tab5.
- **0019 The keyboard is feckless_keyboard.** This reader's three rows of
  keys -- the `kb[]` table, its loop in `draw_keyboard()` and the keyboard
  branch of `search()` -- moved to feckless-libs as `feckless_keyboard`
  (its 8010) so the other Tab5 apps can have them, unchanged: its host
  test runs that component against a copy of this file's code at daa69a6
  and gets the same 60 gfx calls, and the same query after a tap on every
  pixel of the band (570,240 taps). Here, a `kbd_t` with this layout (the
  band at x 0, `KB_Y`, `W` wide, `KEY_H` rows, `SCALE`, `C_KEY` and
  `C_TEXT`); `kbd_draw()` where the loop was; `kbd_edit(q, sizeof q,
  kbd_hit(...))` where the lookup and the edit were. `key()` and the row
  under the keys (Up, Down, space, sounds, clear) stay here. It links into
  the ELF beside tinfl (`ELF_COMPONENTS`, and main's REQUIRES in the ELF
  build).
  **Every feckless pin `v0.5.0` -> `v0.8.5`**, the tag with the component.
  Between them nothing this reader calls changed: every function it takes
  from tab5io, usbhost, touch, lcd, gfx, storage, storage_io and
  feckless_abi has the same signature, `storage_usb_t` the same fields,
  `abicheck.cmake` and `feckless_abi_elf()` are unchanged, and no exported
  name was removed. The core list gained IDF's GPIO, UART, I2C, partition
  and OTA names and `abort`, and feckless_abi brings the components for
  them itself (its PRIV_REQUIRES), so the standalone .bin's launcher side
  grows by that much code.
  **`idf_component.yml` changed, so `dependencies.lock` re-resolves** on
  the next build: the git pins move, `feckless_keyboard` joins, and
  `espressif/elf_loader` may move within feckless_abi's `2.*`; read the
  diff. No `sdkconfig.defaults` change.
  *Checked:* main.c compiles with Espressif's esp-14.2.0 at `-O2 -Wall
  -Werror=all -Wextra -Werror=extra -fPIC` against feckless-libs v0.8.5's
  headers (IDF's types and macros stubbed), before and after, with no
  warning either way; linked with the component, its undefined names are
  the old object's exactly -- the keyboard's resolve inside, and its gfx
  calls were this file's already. Not built with ESP-IDF, not on a Tab5.
  What to look for: the ABI check's `feckless_abi: N symbols, all in
  feckless_abi_v1 + feckless_abi_storage_v2` with N as before (72 at
  0018), and the keyboard looking and typing as it did.
- **0020 A scrollbar on the word list and the definition.** *0019 on a
  Tab5,* standalone, IDF v6.1-829-g9a97f6c54ec: `=== Spurious
  v0.1.0-pre1-2-g387b5c9-dirty ===`, the ELF from feckless-libs v0.8.5
  loaded and ran (the first board run of 0018's ELF build too), the card's
  `dict/wiktionary_en-simple_all_nopic_2026-10` opened with `fast seek, 4 of
  256 table items` and `54189 words, 475 synonyms (out of order: sorted),
  opened in 1054 ms`; the keyboard, now feckless_keyboard, looked and typed
  as before. (Spurious logs no taps, so that last is from the screen.)
  *This patch:* Defeatist's scrollbar (its browser.c), for the two lists
  that page today: the word list -- 54,189 rows, ten at a time, by Up and
  Down -- alphabetical or sounds-like, and a definition's lines. A 16 px
  bar down the right edge in the rows' margin, its thumb the share showing
  (24 px at least), dim at rest and white while held; a finger going down
  in the outer 72 px over the list grabs it, and only when the list does
  not fit, so a short list's taps are unchanged. The thumb centres on the
  finger, as Defeatist's does: a press on the track goes there and a drag
  scrubs. Letting go logs `scrolled to row N of M` (`line` in a
  definition). The keyboard, the row under it and the dictionary chooser
  are untouched.
  `wait_tap()` saw only a finished tap, so `wait_touch()` beside it reports
  a tap the same way (where it went down, once it lifts) and, for a finger
  that went down on the bar, each position it moves to and its lift. The
  alphabetical list keeps its place as an offset from where the typed
  text starts (`scroll`), so a drag to a row is that row less the start.
  Geometry is in one function (`sbar_geom()`), as Defeatist learned to.
  *Checked:* `test/scrollbar` (new) runs the section as it is in main.c --
  its Makefile copies it out between the marker and the next section --
  against fake touch, clock and gfx: the geometry for this list (thumb 24
  px over 760, last top 54179) and for three million rows, nothing drawn
  or grabbed for a list that fits, the thumb drawn centred on the finger
  down the whole track, and `wait_touch()` through a tap, a tap in the zone
  of a short list and below the track, a drag with moves, a still finger
  that reports nothing, a drop and the tap after it, and a timeout. ASan
  and UBSan; two deliberate breaks (no centring; a still finger reported)
  each fail it. main.c compiles with Espressif's esp-14.2.0 at `-O2 -Wall
  -Werror=all -Wextra -Werror=extra -fPIC` against feckless-libs v0.8.5's
  headers (IDF stubbed): about 1 KB more code, and no new name from
  outside it, so the ABI check should read as before. Not built with
  ESP-IDF, not on a Tab5. What to look for: the bar on the word list,
  dragging it to the end and back, and `scrolled to row ...` in the log.
- **0021 A gear for the settings, and the dictionaries under them.** The
  row under the keyboard had a key called "sounds" -- the sounds-like
  search -- which read there as a key-click setting. It moves to a panel
  behind a gear at the right of the search screen's header (Defeatist's
  gear, its ui.c `draw_gear()`: a disc, a hole, eight teeth from
  rectangles), and the row is Up, Down, a space twice as wide, and clear.
  The panel lies over the top of the word list: "Sounds like" with an
  on/off switch and a line on what it is for, then the dictionaries on the
  card and the drive, the open one highlighted. A tap on the switch flips
  it (`sounds like: on` in the log); on another dictionary closes this one
  and opens that (`changing to <name>`, then the usual open line) -- until
  now the only choice was the chooser at boot; anywhere else, the gear
  included, puts the panel away. Opening it scans the volumes again, so a
  dictionary put on the card since boot is there. `search()` returns with
  the choice in `s_chosen`, and `app_main()` opens it in place of
  `pick()`'s (`pick_or_chosen()`); one that will not open falls back to the
  chooser, as before. The header's text stops short of the gear
  (`header_w()`). The scrollbar does not grab while the panel is up. With
  more dictionaries than fit (11 at this size), the rest are not shown.
  *Checked:* main.c compiles with Espressif's esp-14.2.0 at `-O2 -Wall
  -Werror=all -Wextra -Werror=extra -fPIC` against feckless-libs v0.8.5's
  headers (IDF stubbed); new imports `gfx_fill_circle` and `strcmp`, both in
  the core list. The search screen and the panel were drawn on a host by
  this file's own functions with feckless-libs' real gfx.c and Ark12, over a
  fake dictionary, and looked at; the panel's tap map checked at each part's
  edges. `test/scrollbar` passes. Not built with ESP-IDF, not on a Tab5.
- **0023 The keyboard is a keyboard.** feckless-libs v0.8.6, whose
  `feckless_keyboard` (its 8011) has four rows staggered as a real
  keyboard's -- a number row, then q-p half a key in, a-l a quarter
  further, z-m half further again -- with shift (once, twice for caps
  lock, again off) and `#+` for a page of the symbols shift does not give:
  every printable ASCII character but space has a key now, where 0019's
  had lower case, `'`, `-` and `.`. *Number:* 0022 was this patch, handed
  over with the pins moving `v0.8.5` -> `v0.8.6` in it, and not applied --
  the "lock" commit after 0021 moved them -- so its manifest hunk had nothing
  to apply to; this is 0023 without it, and 0022 is left as a gap, not
  reused (as Avoidant's 0047 was). The API changed at v0.8.6, and the first
  build of this tree against it failed as it should: `passing argument 1 of 'kbd_hit' discards 'const'
  qualifier`. So `KBD` is no longer const (the keyboard keeps its shift and
  page in it), lights a modifier in `C_HIT_KEY`, and a tap that is shift
  or `#+` (`KBD_STATE`) or a gap in the stagger (`KBD_NONE`) only redraws:
  it does not clear the scroll or the sounds-like results as a typed
  character does. Capitals change nothing found: `sd_lower_bound()` and
  `sd_has_prefix()` fold case, and Double Metaphone works in capitals.
  The keyboard is four rows of `KEY_H`, so `KB_Y` is `(KBD_ROWS + 1)` rows
  up from the bottom and the word list is nine rows where it was ten. Our
  row under it -- Up, Down, space, clear -- is on the keyboard's pitch,
  eleven keys across (`kb_x()`): 2, 2, 5 and 2 of them, so its edges line
  up with the number row's.
  No `idf_component.yml` change: the lock commit has the pins at v0.8.6 and
  `feckless_keyboard` at its commit. No `sdkconfig.defaults` change.
  *Checked:* main.c compiles with Espressif's esp-14.2.0 at `-O2 -Wall
  -Wextra -Werror -fPIC` against v0.8.6's headers (IDF stubbed) -- every
  warning an error, as IDF's build has it -- with `kbd_h` its one new
  import, from the component linked into the ELF. The tree as pushed gives
  the error above at the same line and column, and this does not. The
  checks of 0019-0022 used `-Werror=all`, which leaves out warnings that
  are on by default and not in `-Wall` -- `discarded-qualifiers` is one --
  so would not have caught this; the whole of main.c passing `-Werror` now
  covers what they changed. The search screen was drawn on a host
  by this file's functions with the real gfx.c, Ark12 and v0.8.6's
  keyboard, at rest and with shift once, and looked at. `test/scrollbar`
  passes. The keyboard's own checks are feckless-libs'. Not built with
  ESP-IDF, not on a Tab5.
- **0024 The libraries, at the bottom of the settings.** Under the
  dictionaries in the gear's panel: every library this reader was built
  from, with its checkout and licence, from `libversions.h` --
  feckless-libs' `feckless_libversions` (its 8012-8014, at v0.8.7), which
  `elf/CMakeLists.txt` calls after `feckless_abi_elf()`. It reads the lock,
  the fonts the graphics handler compiles in and this repository's commit;
  tinfl, which has no manifest, is named as an EXTRA row (miniz 3.0.2,
  MIT). Three columns, checkout and licence against the right edge; a
  library whose name does not fit before them takes a second line for
  them. As many as fit; when they do not all fit, "1-17 of 21, tap for
  more" by the title, a tap on the list shows the next page
  (`libraries from 18 of 21` in the log), and each time the gear opens the
  panel it starts at the first. Six lines are kept for the libraries, so
  the dictionaries shown go from 11 at most to 7; the rest are not shown,
  as before. Every pin moves to v0.8.7, with `feckless_libversions` added
  -- a header, nothing linked into the ELF -- and main requires it in the
  ELF build. v0.8.7 also has feckless-libs' 8015, Ark12 with IPA, for the
  pronunciations.
  This changes `main/idf_component.yml`: `dependencies.lock` re-resolves
  on the next build; read its diff before committing it. v0.8.7 must be
  tagged first. No `sdkconfig.defaults` change.
  *Checked:* main.c compiles on a host (gcc, `-Wall -Wextra`, IDF
  stubbed) against feckless-libs' headers with 8012-8015, with no
  warning from the new code. The panel was drawn on a host by this
  file's own functions with feckless-libs' real gfx.c and Ark12, with a
  `libversions.h` the generator wrote from this tree's lock and one as a
  board build would have it (21 rows, licences and fonts), at 2 and 11
  dictionaries, both pages, and looked at; the libraries' tap gives the
  next page. Not built with ESP-IDF, not on a Tab5.
- **0025 The banner is a warning.** `=== Spurious <version>, built ...,
  ESP-IDF ... ===` is logged with `ESP_LOGW`, not `ESP_LOGI`, so it is
  yellow in the monitor and easy to find among the boot lines; it also
  shows at the Warn level, where it did not. Nothing else changes. Not
  built; the line's arguments are as they were.
- **0026 Settings fill the screen, and they and a definition scroll.**
  A finger dragging content now scrolls it: `wait_touch()` gains `T_PAN`
  -- a finger that goes down in the band a screen names (`s_pan_top`,
  `s_pan_bot`; none by default, so the search screen is as it was) and
  moves 16 px (`PAN_SLOP`) or more up or down -- reported at each move
  with `s_pan_dy`, the pixels since the last, and `T_DROP` when it lifts.
  Less than the slop is a tap where it went down, as before; the
  scrollbar's zone is still the scrollbar.
  *The definition* scrolls by the pixel (`top` in pixels, the scrollbar's
  count and rows in pixels too), the text drawn first and the header and
  keys over it; Up and Down move a screen, as they did.
  *The settings* are a screen of their own, `settings()`, in place of
  0021's panel over the word list: header "Settings" with the gear lit,
  Back across the foot. The switch, every dictionary (no longer 11 at
  most, or 7 under 0024) and every library (no longer paged) are on it,
  dragged or scrolled to; "None found on the card or the drive." when
  there are none. A tap on the switch flips it, on a dictionary opens it
  (`changing to <name>`), on Back or the gear closes it; `search()` gets
  back closed, chosen or the volume gone. The switch moves left, clear of
  the scrollbar's grab zone. 0024's paging, `LIB_MIN` and the panel's tap
  map go.
  *Checked:* `test/scrollbar`, with four new cases -- a pan past the slop
  by its pixels each way and its drop, then a tap; a wobble short of the
  slop is a tap where it went down; a long move outside the band is a
  tap; the scrollbar's zone inside the band is still the scrollbar --
  passes. main.c compiles on a host (gcc, `-Wall -Wextra`, IDF stubbed)
  with no warning from the new code. `settings()` and `define()` were run
  on a host -- this file's own functions, feckless-libs' real gfx.c and
  Ark12, a scripted touch and clock -- through a drag, a long drag to the
  end and Back, with 11 dictionaries, 21 libraries and a 30-sense
  definition; the frames were looked at. Not built with ESP-IDF, not on
  a Tab5.

- **0045 The CardputerZero's Sym key.** With Sym its keyboard sends codes
  borrowed from other keys, and no Shift: 39, a US keyboard's `;`, for
  `#`. Defeatist Music Player learnt it on a board (its c7a005d); here an
  apostrophe or a hyphen in the search did nothing. They are read by
  M5Stack's own map now (m5stack/m5stack-linux-dtoverlays,
  `tca8418_keypad_m5stack_keymap.map`), on the board's keyboard alone,
  which is the one on I2C.
  *Checked:* linux_input.cpp's device half on the host against LVGL 9.5, a
  pipe for the keyboard: all 32 marks, and a USB keyboard's `;` and `.` as
  they were. *Not checked:* a CardputerZero; the whole build.

- **0046 A -suffix tag is a prerelease.** A `v0.3.0-pre1` tag made a full
  release, which GitHub showed as the latest: neither m5tab5.yml nor
  cardputerzero.yml said otherwise. Both do now. One would not be enough:
  whichever finishes first makes the release, and if the other then failed
  it would stay as made. The CardputerZero's package was 0.3.0-pre1, which
  is after 0.3.0 to apt, so who had it was never offered 0.3.0. It is
  0.3.0~pre1 now, before it, as Defeatist Music Player's; its file keeps
  its name, as GitHub changes a ~. The template's validator takes a ~ too.
  *Checked:* the workflow's own version step for v0.9.0-pre1, the arm64
  package built with it (0.9.0~pre1), and the validator; `dpkg
  --compare-versions` puts it before 0.9.0. *Not checked:* the workflows
  on GitHub.

- **0047 The CardputerZero's brightness keys.** Fn + U and Fn + I, dimmer
  and brighter, on every page, as Errant Moving Map's (its 0118): the
  launcher pauses its own handling of them while an app runs, and the
  kernel only reports them. `src/platform/backlight.cpp` is Errant's: the
  launcher's path and steps, 10 to 100 % in tens, a toast for the level,
  going on while held. No permission of ours: Raspberry Pi OS gives the
  file to the video group. *Checked:* ctest, with `backlight_check` new;
  the key in the simulator on plain files; linux_input.cpp's device half
  on the host with a pipe for the keyboard, held and not; the arm64
  package builds. *Not checked:* a CardputerZero. CI runs ctest now.

- **0048 Right to left on the CardputerZero.** Arabic, Persian, Urdu and
  Hebrew were drawn letter by letter, apart and from the left. LVGL's bidi
  is on, and `src/view/rtl.cpp` joins the letters and puts right what LVGL
  does not: numbers, brackets, times. It is Defeatist Music Player's, with
  two differences. *The direction is given*, not taken from the line's
  first letter: a label has one, and an English entry about an Arabic word
  often begins a line with that word. It is the ZIM's `Language`'s, and
  for a StarDict dictionary, which does not say, that of most of the
  entry's letters. *Vowel signs are kept*, as in a dictionary they are the
  difference between two words. DejaVu's have no width and lie about where
  they should, so LVGL's turning a line round puts each on its letter with
  no more done; joining looks past them. A shadda and a vowel above are
  drawn in one place, so of the two the shadda is; Hebrew's chant and the
  Quran's marks, which the font has not, are left out. A word from right
  to left has its row the other way round, and the title keeps its place.
  `fonts-dejavu-core` goes from Recommends to Depends, as without it there
  are no such letters. They cannot be typed: such words are reached by
  moving through the list. *Checked:* `rtl_check`, new in ctest, also
  under ASan and UBSan with 200,000 random strings; the simulator on a
  made-up English-Arabic StarDict dictionary, a Hebrew ZIM and an English
  one with Arabic in it; the arm64 package builds. *Not checked:* a
  CardputerZero; a real Arabic or Hebrew ZIM; a reader of either; the
  Tab5, which this does not touch.

- **0049 The Store's title line on the CardputerZero.** The title bar is
  Errant Moving Map's (its cardputerzero/), which is the CardputerZero
  Store's: 20 px rather than 30, black by day and by night, the title
  gold, Wi-Fi as four bars and Ethernet's mark only when connected, the
  clock and the battery on the Store's tabs. `store_assets/` is copied
  unchanged (CardputerZero/launcher's, M5Stack, MIT). After the title, in
  red, the arrows that F X Z C are on that page: all four in a definition,
  up and down in the dictionaries, none where letters are typed. The title
  is still a dictionary's name in any script (0048), on one line. The 10
  px are a sixth row in the lists, at 18 px a row, and a fifth in the
  downloads; what moved five rows moves six. The simulator's drawing
  threads have the device's 64 KB of stack, as Errant's: Noto Sans CJK's
  glyphs overflowed 32 KB there; the device always had 64. *Checked:*
  ctest; every page in the simulator, day and night, and again with the
  device's fonts in the device's order (a change for the test only, which
  the pictures in `screenshot/` are from); the arm64 package builds. *Not
  checked:* a CardputerZero.

- **0050 ESC held 3 s exits, on every page of the CardputerZero's.** On
  every page: held 3 s it exits, from help, a page's list or while typing
  too. It was from an empty search alone, with a toast. Half a second in,
  "Hold ESC for 3s to exit." is drawn over whatever is shown: the
  CardputerZero Store's card, to Defeatist Music Player's numbers (its
  9050). `src/view/widgets/exit_card.cpp` is the card and what ESC is
  doing, the same file in Errant, Lothesome, Spurious, Updoit and Ipdoit.
  ESC's own work -- back, clear, cancel -- is done when it is let go, so
  holding it does not do that first; let go after the card is up, it does
  nothing. A tap where there is nowhere to go back to shows the card,
  until a key. *Checked:* in the simulator, by real key presses: held 1.2
  s and let go, tapped, held 2.6 s (still running) and 3.4 s (gone), on
  the search and dictionaries pages; ctest. *Not checked:* a
  CardputerZero.

- **0051 Noto Sans CJK and AlibabaPuHuiTi, depended on.** The
  CardputerZero's package did not name Noto Sans CJK, which it draws text
  in. It depends on `fonts-noto-cjk` now, and on `applaunch`, the launcher,
  as no Debian package has AlibabaPuHuiTi. The device was asked for Noto's
  Medium, which is in Debian's `fonts-noto-cjk-extra`: Bold, which
  `fonts-noto-cjk` has, is taken where there is no Medium, and
  AlibabaPuHuiTi where there is no Noto; DejaVu Sans is behind either.
  *Checked:* the arm64 package builds, with both in Depends, and passes the
  validator. *Not checked:* the loader run, which is the device's alone; a
  CardputerZero.

- **0052 Held keys go on, and keyboards come and go, on the
  CardputerZero.** The app waited for the keyboard's own repeats, and
  M5Stack's overlays do not set `keypad,autorepeat`
  (m5stack-linux-dtoverlays, `scripts/kbd-serial/README.md`), so there are
  none: the brightness keys did not go on while held. `linux_input.cpp`
  makes them on a timer, after 500 ms and then every 50, the launcher's
  numbers, and leaves out a USB keyboard's own. Up and down go on, in place
  of one jump of six rows or a page at 0.7 s; left and right are still
  that. Backspace goes on in the download filter; in the search, held, it
  clears, as before. Which keys go on is asked before a key is acted on and
  at each repeat, so Backspace out of a definition does not go on to delete
  the query. A USB keyboard plugged in while it runs is taken, and one
  pulled out let go: Defeatist Music Player's watch on `/dev/input`.
  *Checked:* `input_check`, new in ctest: the board's side of
  `linux_input.cpp` on pipes for devices, also not as root; the simulator
  and the arm64 package build. *Not checked:* a CardputerZero.

- **0053 The licence texts, in the CardputerZero's package.** It had the
  fonts' alone. LVGL is built in, and the template's code with it, both MIT,
  which asks for the notice with every copy: theirs and the app's own are in
  `/usr/share/doc/spurious/` now, as Errant Moving Map's package has them.
  *Checked:* the package's contents, from a PC build. *Not checked:* the arm64
  package.

- **0054 The CardputerZero in the Tab5's seven languages.** It was English
  alone. `LANG` chooses, as in Errant Moving Map, whose `tr.h`, and `--src` for
  `m5tab5/tools/i18n.py`, these are; `i18n.c` and `inflate.c` are the Tab5's,
  compiled where they are. 69 strings and a count, in `cardputerzero/i18n/`.
  The simulator draws in Noto Sans CJK now, as the device does, where it is
  installed: it had DejaVu Sans, with no Chinese or Japanese. English still:
  libcurl's and the dictionary readers' own errors. Chinese is drawn with the
  Japanese forms of the characters, the first face in Noto's file.
  *Checked:* ctest, with `i18n_up_to_date` new in it; every language's pages in
  the simulator under Xvfb, with `kiwix_stub.py` for Kiwix; the arm64
  package builds. *Not checked:* a CardputerZero; the translations, by a
  reader of each.

- **0055 The CardputerZero's package, installed and started before a
  release.** CI installs the `.deb` with apt on Debian 13, arm64, as Defeatist Music
  Player's does: `Depends` is written by hand, with `SHLIBDEPS` off, and a library
  it left out was found by whoever installed it. Each program's libraries and
  symbols are looked up (`ldd -r`), and the app is started: with no screen it
  reads `/etc` and stops at the display. The release waits for it, a job of its
  own now, and the version written back into main waits for the release.
  *Checked:* the job's script, on this commit's arm64 package under qemu over
  the BSP's libraries, apt's part left out: it passes, and with libcurl hidden it
  fails; actionlint. *Not checked:* the workflow, on GitHub.

- **0056 The documents, as things are.** The CardputerZero's README has the
  store listing filled in, the fonts under a heading of their own, and what CI
  does with the package; the Tab5's has the keyboard's languages (0043, 0044)
  and the battery (0042), and no longer says zstd is not called. README.md has
  the languages and how to verify a release. CLAUDE.md has both boards, the
  feckless components at `main` rather than a tag, the `umode` branch merged,
  the numbers run on past v0.1.0, and what a Tab5 has shown. Text only.

- **0057 The Tab5's host tests in CI, and failing when they should.**
  `make -C m5tab5/test` runs five: batttext, i18n, kiwix, scrollbar and
  stardict. CI ran kiwix's alone. cardputerzero.yml runs them on a pull
  request, m5tab5.yml before it builds the firmware. test/stardict had no
  dictionary of its own; `run.py` makes them, in each shape the reader takes
  (dictzip of one member and two, 64-bit offsets, a `.syn` and `.syn.dz`, out
  of order), and four it refuses. test/dict, test/stardict and the
  CardputerZero's test/zim build with `-fno-sanitize-recover=all`, as the
  others did: a UBSan report was printed and the program exited 0, and the
  line in CI that looked for one began with `!`, which `bash -e` lets by. That
  line goes; the two others with a `!` stay, as what follows each is the check.
  A pull request that changes `m5tab5/main`, its tests or its translations
  runs cardputerzero.yml: 0054 had left i18n.c and inflate.c out.
  *Checked:* the steps' scripts, out of the YAML: they pass, and fail with an
  overflow put in dict.c or stardict.c, or its rows' order broken; ctest;
  actionlint. *Not checked:* the workflows, on GitHub.

## The `umode` branch

The reader built for a box: RISC-V user mode, one block of PSRAM that the
PMP grants it and nothing else, every call outside it answered and checked by
the launcher (feckless-libs' `umode` branch, `u-feckless-0001` to `0008`;
Avoidant's, `u-avoidant-0001`). Numbered `u-spurious-NNNN` (CLAUDE.md). It
is the test of that work: the first app built for it.

### u-spurious-0001 -- the reader in a box

- `elf/CMakeLists.txt`: `feckless_abi_box_elf()` in place of
  `feckless_abi_elf()`. The ELF links the pure part of libc itself
  (`feckless_box_libc`: string and memory, `qsort` with its own comparator,
  ctype, `strtol`, `snprintf`, the log calls' formatting, and the libgcc
  helpers that can be), and the build fails if it imports any of that.
- `main.c`: `feckless_abi_require_box()` beside the ABI's and storage's.
  A launcher that would run it trusted refuses it by the name
  `feckless_abi_box_v1`; one that boxes apps looks for that name.
- `standalone.c`: the .bin runs its embedded ELF the same way, in a box --
  `feckless_umode_guard_unroute()`, `feckless_umode_load()` with
  `feckless_box_calls_v1()` (the largest PSRAM block less 1 MB, at most
  24 MB, a 64 KB stack), `feckless_umode_app_run()`, and the end logged --
  not through `feckless_abi_run()`, which would refuse it.
- `sdkconfig.defaults`: `CONFIG_BOOTLOADER_REGION_PROTECTION_ENABLE=n`, as
  Avoidant's (u-avoidant-0001 says why, from IDF 6.1's source). **`rm
  sdkconfig`.** elf/ copies this sdkconfig, so the ELF's build has it too,
  where it changes nothing.
- `main/idf_component.yml`: the ten feckless pins `v0.8.7` -> `umode`, the
  branch; `feckless_box_libc` (for the ELF), `feckless_umode` and
  `feckless_box_calls` (for the .bin) added; the IDF floor 5.4.2 -> 6.1, as
  feckless-libs v0.10 has it. This moves the reader past v0.8.7's ABI as well:
  feckless-libs' 9017 makes the ABI picolibc's, which IDF 6.1 builds with by
  default, and nothing here selects newlib. **`dependencies.lock` is not
  updated**: the next build's re-resolve writes it, with the branch's commit.

What the box answers for the reader was read from these sources, not from a
link: every name main/, tinfl and feckless_keyboard call from the ABI is in
the box's in-app list or its call table (feckless-libs' u-feckless-0008 found
`_esp_error_check_failed`, from `ESP_ERROR_CHECK()`, missing and added it).
A name that is still missing fails the ELF's build (abicheck) or its load in
the box, by name, before any of it runs.

*Not checked:* an ESP-IDF build -- the ELF's link with the box's libc, its
abicheck and boxcheck, and the .bin's; a board.

*What to look for on a Tab5*, under Avoidant's umode branch or as the
standalone .bin: `feckless_box_libc: boxed, N imports, none of them in-app
names` in the ELF's build; then `feckless_umode: app in its box ...`, the
banner `=== Spurious ... ===` through the box's log, the dictionaries found
on the card (`opendir`/`readdir` through the box), one opened with `fast
seek, N of M table items`, words looked up and drawn; under Avoidant,
leaving it brings the menu back.

### u-spurious-0002 -- the open checks in with the host

The box runs with interrupts held off until its next host call
(u-feckless-0017). The panel's DPI driver needs an interrupt every frame,
and it went blue for the length of the dictionary open. The en-simple
Wiktionary build logged `(out of order: sorted)`, so the 54189 rows went
through `qsort`: about 850k comparisons with no host call between them.

`stardict.c` gets `checkin()`. Every 2048th call it makes a `time(NULL)`
host call, which exits the window, so the pending interrupts are taken.
`checkin()` is called from the `qsort` comparator, the `.idx` and `.syn`
scans, and the merge-and-check pass. A file in the wrong order is not
something the reader can rule out, so a sorted file is not assumed.

`tools/sdorder.py <name>.ifo` applies the reader's order rules on a PC
and prints the first pair that breaks them in the `.idx` or `.syn`. It
is for finding out why a dictionary needed re-sorting.

### u-spurious-0003 -- the manifest names feckless_nvs_handler

feckless_box_calls requires `feckless_nvs_handler` by name since
u-feckless-0053 (a boxed app's NVS), and a sibling required by name is
fetched only if the app's manifest names it. The committed lock records
feckless-libs at 3984162, before that, so the reader builds today; the
next build that re-resolves the lock would stop at the configure with

    Failed to resolve component 'feckless_nvs_handler' required by component
    'feckless_box_calls': unknown name.

as Errant's did (its u-errant-0006). `main/idf_component.yml` names it,
on the `umode` branch with the rest. The reader keeps nothing in NVS.

*Checked:* ESP-IDF 6.1.1, component manager off, given only the feckless
components the manifest names, against feckless-libs' umode branch at
cfa96c9: without the entry the error above; with it the ELF passes both
checks and the .bin links. *Not checked:* a build with the component
manager, which writes the lock; a board.

### u-spurious-0004 -- the ELF's ExternalProject names its install prefix

CMake 4.5 warns at every configure (policy CMP0225, new in 4.5):

    ExternalProject_Add(spurious_elf) uses the default configure command
    without a CMAKE_INSTALL_PREFIX.

Unset, the policy keeps the old behaviour: the ELF's configure gets no
prefix, so CMake's default, `/usr/local`. Set NEW, it gets
`<INSTALL_DIR>`, the place in the build tree ExternalProject keeps for
it. `main/CMakeLists.txt` now passes `-DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>`
itself; ExternalProject warns only when the caller names no prefix, so
it is quiet, and every CMake from 3.16 up does the same thing. Nothing is
installed (`INSTALL_COMMAND ""`), so the only change is the prefix
itself, which also goes on the ELF build's `find_*()` search path: an
empty directory.

*Checked:* the condition read from CMake's current ExternalProject.cmake
(the warning is given only when no CMAKE_INSTALL_PREFIX is in the
arguments); a clean ESP-IDF 6.1.1 build with CMake 3.28, component
manager off, the ELF build's cache showing
`CMAKE_INSTALL_PREFIX=.../esp-idf/main/spurious_elf-prefix`, its output as
before. *Not checked:* CMake 4.5 itself, which the session has no copy
of (4.4.5 is the newest it can install); a board.

### u-spurious-0005 -- CMP0225 for ESP-IDF's own ExternalProject

After the ELF's ExternalProject named its prefix, CMake 4.5 still warned
once per configure, for ESP-IDF's:

    ExternalProject_Add(bootloader) uses the default configure command without
    a CMAKE_INSTALL_PREFIX.
      /opt/esp-idf/6.1/esp-idf/components/bootloader/project_include.cmake:127

That call is ESP-IDF's, and a `cmake_policy(SET CMP0225 NEW)` in the
project does not reach it: CMake runs a function with the policies in
force where it was defined, and ESP-IDF's `project()` and
`idf_build_process()` are defined in project.cmake after its own
`cmake_minimum_required(VERSION 3.22)`, which leaves CMP0225 unset. What
does reach it is `CMAKE_POLICY_DEFAULT_CMP0225`, the default that
`cmake_minimum_required()` gives a policy newer than its version. So
`m5tab5/CMakeLists.txt`, `m5tab5/elf/CMakeLists.txt` set it to NEW after their own `cmake_minimum_required()` and
before project.cmake. NEW passes `CMAKE_INSTALL_PREFIX=<INSTALL_DIR>` to
the bootloader's configure; its install step is empty, so nothing else
changes. Older CMake ignores the variable.

*Checked*, on ESP-IDF 6.1.1 with CMake 4.4 (the newest the session can
install; it has no CMP0225), by the same route with CMP0168: a
`cmake_policy(SET … NEW)` before `project()` leaves it unset at the
bootloader's ExternalProject call, and `CMAKE_POLICY_DEFAULT_CMP0168` set
before project.cmake makes it NEW there. Then the change itself: every
project configures with CMake 3.28 and 4.4 without warnings, and the
firmware builds as before. *Not checked:* CMake 4.5; a board.

### u-spurious-0006 -- the panel on core 0, the reader on core 1; the ELF beside the .bin

Brings the standalone .bin to the shape Errant's and Lothesome's have.

- **`standalone.c`** brings the panel, gfx and touch up itself, on core 0,
  after storage and before the box, and runs the reader with
  `feckless_umode_app_run_on(app, 1)` in place of `feckless_umode_app_run()`
  on its own core. The panel's interrupts are then core 0's and no window
  of the reader's holds them off (Lothesome's u-lothesome-0004); 0002's
  check-ins stay, for a launcher that runs the reader on the panel's core.
  The reader's own `lcd_init()`, `gfx_init()` and `touch_init()` find them
  up and return ESP_OK. The box is now sized after the framebuffer is
  taken, so the margin left for the firmware is 2 MB (was 1 MB, measured
  before it), Avoidant's.
- **`main/CMakeLists.txt`** copies the ELF from `build/elf/` to
  `build/spurious_reader.app.elf`, beside `spurious.bin`, as Errant's does.

*Checked:* a clean ESP-IDF 6.1.1 build, component manager off, against
feckless-libs at cfa96c9: the ELF passes both checks (50 imports), the
.bin links with no warnings and holds `feckless_umode_app_run_on`,
`lcd_init` and `gfx_init`, and the copy is byte for byte the ELF. The
.bin is 0x20b0b0 bytes, still over the 2 MB factory slot, as before this
patch; it fits app2. *Not checked:* a board. What to look for:
`standalone: the reader in a box of N KB` after the panel lights, and no
blue screen during a long dictionary open.
- **0027 Spurious Dictionary Reader.** The name, no longer StarDict's:
  ZIM files read directly and boards other than the Tab5 (the Cardputer
  Zero) are planned. README.md gains a title; CLAUDE.md, m5tab5/README.md,
  main.c's header, feckless_libversions' NAME in elf/CMakeLists.txt (the
  settings screen's library list shows it) and the attestation example in
  the workflow, for a repository renamed `spurious-dictionary-reader`,
  follow. Build targets and artifact names (`spurious`,
  `spurious_reader`, `spurious_*_m5tab5.bin`) are unchanged, so flashers
  and launchers are unaffected. Not built; text only, apart from the
  NAME string.
- **0028 The way back to the launcher.** The settings' footer splits:
  Back on the left, **Exit to launcher** on the right, only where
  `feckless_launcher_present()` says a launcher is above; a tap calls
  `feckless_launcher_exit()`. In the boxed ELF both are the box's
  (feckless-libs 9023): present is the launcher's answer from its own
  partition table -- true under Avoidant, false for this firmware's .bin
  flashed alone, true for it installed in a launcher's slot -- and exit ends
  the reader asking for the launcher. Avoidant's menu comes back of itself;
  `standalone.c` reads the wish and calls its own `feckless_launcher_exit()`.
  `feckless_launcher` joins the manifest, the ELF's components and both
  builds; every feckless pin moves to v0.13.0, the first with 9023.
  *Checked:* main.c and standalone.c compiled with ESP-IDF 6.1.1's compiler
  and component flags against feckless-libs 9023's headers. *Not checked:*
  `idf.py build` (v0.13.0 is not tagged yet); a board.
- **0029 The README says what is here.** README.md was the plan from
  the first commit; it now describes the firmware and the tools as they
  stand, what the plan still has to do (ZIM read directly, the Cardputer
  Zero, the flasher and burner listings), and where the rest is.
  m5tab5/README.md catches up with 0020-0028: the scrollbar, the
  staggered keyboard, the settings behind the gear in place of the
  *sounds* key, Exit to launcher, ESP-IDF 6.1, the ELF and the box, and
  feckless-libs followed at main. A stray `<<<<<<< HEAD` left in this
  file by the rename merge goes. Text only.
- **0030 A screenshot for the README.** `docs/screenshot.png`, three
  screens side by side: a prefix search for "phon", the definition of
  *phonetic*, and the sounds-like search finding it from "fonetik". Drawn
  by main.c, gfx.c and feckless_keyboard.c compiled on a host against stubs
  for the panel, touch and storage, with scripted taps, from a small
  dictionary written for it; not photographed from a board.
- **0031 The screen in seven languages.** A Language section in the
  settings, between the switch and the dictionaries: English, 简体中文,
  日本語, Español, Português, Français and Italiano, two columns of four
  rows, each in its own name, the one in use lit. A tap switches at once;
  the choice is kept in NVS (`spurious`, `lang`), the only thing the
  reader keeps, and read before anything is drawn. Defeatist's machinery,
  as Errant Moving Map, Jinxed Writer and Lothesome have it:
  `main/i18n.h` (`_()`, `N_()`, `same()`), `main/i18n.c`, `tools/i18n.py`
  turning `i18n/*.yml` into `main/i18n_tab.c`, inflated at start by
  `main/inflate.c` (Errant's; a box cannot reach the ROM's tinfl). All 26
  strings translated; the name "Spurious", a dictionary's name and
  everything in it, and stardict.c's reasons a dictionary would not open
  (the log's too) stay as they are. The keys under the keyboard are 130
  px, so some words are short ones (Subir, borra, vider). The ELF
  requires the ABI's nvs section; standalone.c brings NVS up through
  feckless_nvs_handler (which erases and retries as it did) and names
  `spurious` for the box, as Avoidant names it from the file's name.
  `test/i18n` runs `tools/i18n.py check` and Lothesome's i18ntest over this
  table.
  *The fonts are left as they are:* this .bin keeps the full Ark12, which
  has every character of the translations (checked against its runs) and
  draws CJK, Cyrillic and Greek in a definition with no card; this reader
  has no network to fetch the card's fonts with, so taking the full Ark12
  out (CONFIG_FECKLESS_GFX_FONT_FILES) would only lose those. Under a
  launcher built that way (Avoidant), the launcher's built-in glyphs and
  fonts draw the reader: its words go into Avoidant's i18n/apps.txt there.
  **A manifest change** (`feckless_abi_nvs` added): the next build
  re-resolves `dependencies.lock`.
  *Checked:* `test/i18n`, `test/scrollbar`; every label measured with
  gfx_text_w() against its key; main.c, i18n.c, i18n_tab.c and inflate.c
  compiled for the ELF with ESP-IDF 6.1.1. *Not checked:* standalone.c's
  build, a board, the language kept across a power-off.

- **0032 A CardputerZero version.** `cardputerzero/` is the CardputerZero
  application template (CardputerZero/template at 8974ae3, MIT, M5Stack's)
  made into the reader: `spurious` 0.1.0, display name Spurious, config
  `/etc/spurious.conf` and `~/.config/spurious/`, a new icon, no systemd
  service. The demo's two pages, nav bar and icon buttons are gone; in their
  place three screens on the template's MVVM -- Search (what is typed, five
  rows of the list from `sd_lower_bound()` on, or sounds-like), Definition
  (scrolling) and Dictionaries -- with a line of key hints where the nav bar
  was, and the help popup's rows per page. `src/model/reader_model.*` finds
  dictionaries in `$SPURIOUS_DICT_PATH`, `~/.local/share/spurious/dict`,
  `~/dict`, `/media/*/dict`, `/media/*/*/dict`, `/mnt/*/dict`,
  `/usr/share/spurious/dict` and `/usr/share/stardict/dic`, one level of
  folders deep, named by the `.ifo`'s bookname; it drives m5tab5/'s
  `stardict.c`, `dmeta.c` and tinfl, compiled from m5tab5/ unchanged, with
  `src/dict/sd_io_posix.c` (pread, 64-bit off_t). The view model takes the
  keys: type, BACKSPACE, UP/DOWN (held, five), LEFT/RIGHT, ENTER, TAB for
  sounds-like, HOME for the dictionaries; ESC goes back or clears, and held
  on an empty search exits, as the template's home page did. The device's
  evdev mapping knew only the template's nav keys; it now has a US layout
  with Shift and Caps Lock, editing keys, Tab, Home and Page Up/Down, and a
  key lets go as what it pressed as. `.github/workflows/cardputerzero.yml`
  builds the simulator and the arm64 `.deb` (attached to a tag's release).
  The template's `TODO`s that only the author can fill in stay: the store
  categories, the author's display name, the share code, `APP_MAINTAINER`.
  The patch carries the template's fonts, images and screenshots as binary
  diffs (`git format-patch --binary`).
  *Checked:* the simulator built (Ubuntu 24.04, GCC 13, CMake 3.31) and run
  under Xvfb with xdotool on a 22-word dictionary written for it, with a
  `.syn`: a prefix search for "phon", the selection moving, ENTER to
  *phonetic*, ESC back, "fonetik" with TAB finding *phonetic*, a synonym
  shown with its headword, a long definition scrolled by line and page, the
  dictionaries page switching between two, T for dark, nothing found
  (the message shown), ESC held with something typed clearing it and held
  on nothing exiting. `cp0-cross` built with aarch64-linux-gnu-gcc 13 against
  BSP v0.0.4, and `cmake --workflow --preset cp0-cross-package` made
  `Spurious_0.1.0_rev1_arm64.deb`; `validate_app_builder.cmake` passes.
  The screenshots in `cardputerzero/screenshot/` are the simulator's own.
  *Not checked:* a CardputerZero -- its keyboard's evdev codes (the Fn
  layer is assumed to send KEY_UP, KEY_HOME and the rest, as the simulator
  does), the framebuffer, a dictionary on a USB drive; a `.dict.dz` or a big
  dictionary through this build (m5tab5/test/stardict covers stardict.c);
  the workflow on GitHub.

- **0033 What Errant Moving Map's CardputerZero app had learned.** Its
  history to a32efed (v0.3.3), applied to 0032:
  the package is `spurious_<version>_arm64.deb`, as the store takes it
  (Errant's 0083; `Spurious_0.1.0_rev1_arm64.deb` was the refused shape),
  with no revision unless a tag has a suffix, and Errant's
  validate_app_builder.cmake and release contract, which allow that name;
  the maintainer and the store author are Errant's. The workflow versions
  the package by the tag (Errant's 0070): v0.2.0 stamps 0.2.0 into its
  checkout's `project()` and `app-builder.json`, v0.2.0-pre1 makes Debian
  revision pre1, any other tag fails; checks the `.deb` itself with the
  validator, attests it, releases on a manual run only to a tag, and writes
  a plain vX.Y.Z on main back into main's files (a github-actions commit).
  ESC is held 3 s to exit, the other holds still 0.7 s (Errant's 0074). F X
  Z C are the arrows without Fn on the definition and dictionaries pages,
  where nothing is typed (Errant's 4cc5fa9); hints and help say so. The
  config is `/etc/spurious.conf` with the user's file read over it, not in
  its place (Errant's 0073), and `SPURIOUS_CONFIG` stands in for both in the
  simulator. A screenshot has the top layer -- help, toasts -- over the
  screen (Errant's 7756836). Not taken: Errant's seven languages on the
  CardputerZero (this reader's Tab5 table could feed it), its carets in the
  title bar, and its scripted-screenshot tooling.
  *Checked:* simulator and cp0-cross built; under Xvfb, ESC held 1.2 s
  stays and 3.5 s exits, x x c scrolls a definition, x picks a dictionary,
  the theme written only to SPURIOUS_CONFIG (`config/` unchanged), a toast
  in the capture; `cp0-cross-package` makes `spurious_0.1.0_arm64.deb`
  (Version 0.1.0) and, configured with `-DAPP_DEBIAN_REVISION=pre1`,
  `spurious_0.1.0_pre1_arm64.deb` (0.1.0-pre1), both passing the
  validator, which refuses a file whose version is not the manifest's;
  the tag step's script, taken out of the YAML, for v0.2.0, v0.2.0-pre1,
  v0.2 (fails) and a branch; actionlint. *Not checked:* a CardputerZero;
  the workflow on GitHub.

- **0034 ZIM files read directly, and downloaded from Kiwix, on the
  CardputerZero.** `cardputerzero/src/dict/zim.c` reads openZIM 5 and 6
  in plain C over `sd_io.h`: the header, the URL pointer list, directory
  entries, clusters inflated whole with libzstd or liblzma (one kept), the
  front articles from `X/listing/titleOrdered/v1` or, in an older file, the
  title pointer list's namespace 'A'; redirects followed; metadata by name.
  `zim_text.c` reduces a Kiwix page to text: from `mw-parser-output` to
  the category links, without scripts, styles, audio tables, references,
  navboxes and the like, lists numbered, cells side by side, entities
  decoded, the licence line kept. `src/model/dictionary_source.*` puts
  StarDict and ZIM behind one interface, so ReaderModel and the screens
  take either; `.zim` files are found where `.ifo` files are. A ZIM's
  search tries the query's first letter in the other case when the query
  as typed starts nothing; it has no sounds-like search, and the hint
  says so. `src/net/` is Kiwix's OPDS catalog (Wiktionary and Wikipedia,
  `/catalog/v2/entries?category=...&count=-1`, the `.zim.meta4` link less
  `.meta4`) and a resumable download over libcurl on a thread: `.part`,
  Range, five retries, a free-space check, the file renamed when whole and
  opened if none is. A Download page (HOME, D) filters the list as typed,
  TAB between the two, ENTER, DEL to stop. DejaVu Sans joins the fonts, for
  IPA; long titles end in "..." rather than wrapping. The package depends
  on libzstd1, liblzma5 and libcurl, recommends fonts-dejavu-core;
  `app-builder.json` declares the network. `tools/kiwix_stub.py` stands in
  for Kiwix; `test/zim` is a host check, run by CI on openZIM's test files.
  *Checked:* `zimcheck --all` under ASan and UBSan on
  `wiktionary_en-simple_all_nopic_2026-10.zim` (54,668 rows, 476
  redirects, opened in 50 ms; every page read and reduced, 493 MB of HTML
  to 23 MB of text, rows in order) and on zim-testing-suite's six good
  files (namespaced with xz, and libzim 7's with zstd), and all 65 of its
  invalid ones refused or read with no sanitizer report. The simulator,
  under Xvfb: the Simple English Wiktionary and the climate-change
  Wikipedia open, search, redirects, definitions with IPA; through the
  stub, the catalog, a filter, a download cut off at 9 MB and resumed
  (HTTP 206), byte-identical to the original, opened by itself; DEL
  stopping one at 12 MB and ENTER carrying on; a 404; a 115 GB file refused
  for space; the real library.kiwix.org unreachable from the session,
  shown as such. cp0-cross built (the binary needs libzstd.so.1,
  liblzma.so.5, libcurl.so.4 from the BSP) and `cp0-cross-package` makes
  `spurious_0.1.0_arm64.deb`, passing the validator.
  *Not checked:* a CardputerZero; Kiwix's real catalog and mirrors (the
  feed's shape is libkiwix's template); a full English Wiktionary (about
  8 GB: its listing is held in memory, 4 bytes a row); the workflow's new
  step on GitHub.

- **0035 zim.c within the Tab5's limits.** The first step toward ZIM on
  the P4, made on the CardputerZero's copy. The stack: the directory-entry
  read buffer (1,200 bytes) and the entries a call needs (1 KB each) move
  from the stack into `zim_t` -- a probe for binary searches, the entry
  asked for, its redirect's target -- so no call nests them; by GCC's
  `-fstack-usage` on x86-64, `zim_open` 2,288 bytes to 256, `zim_row`
  2,160 to 80, `dirent_at` 1,280 to 80, and the deepest chain (open, title
  metadata, a binary search, an entry) from about 4.7 KB, more than half
  the Tab5's 8 KB main task that 0010 overflowed, to under 1 KB beside
  zstd's own. The rows: the title listing is read from the file 4 bytes a
  row when its cluster is stored uncompressed, as Kiwix stores it (2 MB
  for Simple English Wiktionary, some 70 MB for English Wikipedia), and an
  old file's title pointer list likewise; only a compressed listing is
  held. zstd: libzim records neither a frame's size nor a small window (8
  MB in that file), and the streaming decoder allocated the window besides
  the cluster; now ZSTD_decompressDCtx decodes in one call into a buffer
  that is its own window -- the largest cluster's so far, 4 MB at first,
  doubled on "too small", trimmed after -- with zstd's stable API only.
  Opening no longer reads every row to count redirects (thousands of card
  reads on the P4); M/Counter was weighed and is off by one (54,193 HTML
  entries for 54,192 articles), so a ZIM's count is "entries", articles and
  redirects together. `zim_redirect_rows()` is gone; `zimcheck --all`
  counts them itself and prints a digest of every row's title, redirect
  target and page text.
  *Checked:* the digest and redirect count the same before and after on
  all eight files (zim-testing-suite's seven good ones, old and new, and
  `wiktionary_en-simple_all_nopic_2026-10.zim`); peak heap for a lookup in
  that file 11.0 MB before, 4.2 MB after (an LD_PRELOAD counter of live
  bytes); one-call decoding confirmed in gdb; under ASan and UBSan every page of
  all eight read with the same digests and no report, and the 65 invalid
  files with none -- opening that file now takes 3 ms (50 before), and
  reading all of it 146 s rather than some 8 minutes; the simulator
  (both ZIMs open, search, a definition, "20387 entries") and cp0-cross
  built. *Not checked:* frames on RISC-V (no P4 compiler in the session);
  zstd's own stack; the Tab5, which does not have zim.c yet.

- **0036 zstd's decoder for the Tab5, and zim.c ready to join it.** The
  second step toward ZIM on the P4. `m5tab5/components/zstd` is zstd
  1.5.7's single-file decoder (`zstddeclib.c`, from upstream's
  `create_single_file_decoder.sh`) and public headers, unmodified, BSD-3;
  `update.sh` regenerates them and `zstd_prefix.h`, which the component
  forces (`-include`) into itself and every component that uses it, so
  105 of the decoder's 108 globals are `spurious_`-prefixed -- 0011's
  lesson, though the P4's ROM scripts (esp-idf at 2ef4b3a) have no zstd,
  HUF, FSE or xxHash names today. The other three, `ZSTD_isError`,
  `FSE_isError` and `HUF_isError`, zstd #undefs before defining, which
  removes any macro: they keep their names, and are not in the ROM
  scripts either. 68 KB of code on rv32imafc at -O2 (GCC 13); forcing
  the smaller Huffman and sequence decoders would save 19 KB, at a cost in
  speed the flash does not need. `main` requires it and `elf/` links it
  into the ELF beside tinfl, named in the settings' library list; nothing
  calls it yet. In `zim.c` and `zim_text.c`, for the box: `-DZIM_NO_LZMA`
  leaves xz out and refuses an xz file at open (its first article's
  cluster), not page by page; `snprintf` gives way to a bounded copy that
  does not cut a character in two, and `<ctype.h>` to ASCII helpers, as
  `_ctype_` is not in the feckless ABI. What they and the decoder import
  -- allocation, `mem*`, `str*`, `__clzsi2`, `__ctzsi2`, `__udivdi3`,
  `__umoddi3` -- is all in feckless_abi's `exports.txt`. `test/zim` gains
  `zimcheck_tab5`, built as the Tab5 builds (the vendored decoder, the
  prefix, no xz), and CI runs it.
  *Checked:* `zimcheck_tab5 --all`'s digest the same as the system
  build's on the six zstd files, the two xz ones refused with the reason;
  under ASan and UBSan the same, and all 65 invalid files without a
  report; no libzstd or liblzma linked, and only the three expected
  unprefixed names. On rv32imafc (GCC 13, `-fcallgraph-info=su`), the
  deepest stack from zim.h's entry points, through zstd's Huffman table
  set-up, about 1.3 KB at -Og (the firmware's) and 1.5 KB at -O2,
  counting FSE_readNCount calling itself once with a padded copy, before
  malloc and the card's reads; the row and search calls 160 bytes. The
  CardputerZero's builds. *Not checked:* an ESP-IDF build of the
  component (none in the session) -- the next run of the firmware's CI is
  its first; GCC 13 is not IDF's compiler.

- **0037 ZIM files on the Tab5.** The third step, and the one that shows:
  `main.c` finds `.zim` files beside `.ifo` ones under `dict/` and opens
  them. `main/dict.c` puts StarDict (`stardict.c`) and ZIM (`zim.c`)
  behind one interface in rows, shaped like what `main.c` called --
  open, name, rows, a row's word, whether it is a synonym and where it
  leads, a prefix search, sounds-like, a row's definition as text -- the
  CardputerZero's `dictionary_source` in C. A ZIM's search tries the
  query's first letter in the other case when the query as typed starts
  no title; its strings are copied out of zim.c into the dict, the last
  row kept so a list row is read once. `main.c`'s `sd_*` calls become
  `dict_*`; `define()` takes a row rather than an entry; the settings'
  sounds-like switch stays off for a ZIM. `zim.c`, `zim.h` and
  `zim_text.c` move from `cardputerzero/src/dict` to `m5tab5/main`,
  beside `stardict.c`, and the CardputerZero builds them from there, as
  it does stardict.c. The component builds them with `ZIM_NO_LZMA`. The
  "No dictionary" text names `.zim` files and says sounds-like needs
  StarDict, in all seven languages (`i18n.py extract --prune`, the six
  translations written from each file's own wording, `compile`, `check`).
  `test/dict`'s `dictcheck` builds `dict.c` over everything beneath it as
  the Tab5 does (vendored zstd, no xz, stdio for `sd_io`), under ASan;
  the CardputerZero's CI runs it.
  *Checked:* `dictcheck` on `wiktionary_en-simple_all_nopic_2026-10.zim`
  ("phonetic": its rows, its page as text, IPA and all), the
  climate-change Wikipedia ("greenh" finds "Greenhouse ...", redirects
  with their targets), an xz file (refused, with the reason) and a
  StarDict test dictionary (a synonym, "fonetik" sounding like
  phonetic), with no sanitizer report; on rv32imafc, all that `dict.c`,
  `zim.c` and `zim_text.c` import is in feckless_abi's `exports.txt`;
  `i18n.py check`; the CardputerZero's builds and `zimcheck_tab5` from
  the new place. *Not checked:* `main.c` compiled -- no ESP-IDF in the
  session, so the firmware's build is the first; a ZIM on a Tab5: speed
  of a search and a page from the card, and whether Ark12 has IPA.

- **0038 Dictionaries downloaded on the Tab5.** From Kiwix's library,
  on the device, no phone: the user's "on screen like errant, no phone".
  The 0037 notes are answered: a search and a page are fast enough on the
  card, and Ark12 has IPA (feckless-libs 8015).
  `main/getdict.c` is four screens in the reader's own manner, each a
  loop over `wait_tap()`. *Network*: no network yet -- the radio coming
  up, a saved one joining, or *Add a network*, which is feckless-libs'
  `feckless_netform` (9035, Defeatist's form lifted) over the whole
  screen in the reader's colours and language. *List*: Wiktionary or
  Wikipedia from the library's OPDS feed, two lines an entry (title and
  size or "on the card"; name, flavour, date), the keyboard filtering by
  every typed word in the title, name, flavour or language, starting
  with the screen language's ISO 639-3 code ("eng"); *Refresh* fetches
  the feed again. *Detail*: the file, its size, language and date, the
  folder and its free space, and *Download* or *Resume* -- refused, with
  the reason, when it is on the card already, when it will not fit (a
  megabyte spare), or when it is past 4 GB and the volume is not exFAT,
  from feckless-libs' new `storage_space()` (9036). *Progress*: bytes,
  a bar, the rate and the minutes left, *Pause*, *Cancel* (twice: it
  deletes), and on a pause or a failure *Back* and *Resume*; done,
  *Open it*. The download is `feckless_fetch` with three connections
  (`CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM`, as Defeatist), into
  `dict/.kiwix/<file>.part`, renamed to `dict/<file>` once whole and its
  first four bytes are a ZIM's; the reader's scan skips dot names, so
  half a file is never listed. The feed is fetched the same way to
  `dict/.kiwix/<category>.xml` and read in 32 KB windows by
  `main/kiwix.c` -- the CardputerZero's `kiwix_catalog.cpp` in C, with no
  ctype or snprintf. The card if there is one, else the drive.
  The radio is on only while these screens are open: the reader's
  `wifi_enabled` hook answers that, NTP is not asked for, and leaving
  asks for the radio off. The settings have *Download dictionaries*
  under the dictionaries, and "No dictionary" has *Download a
  dictionary*; one opened from either is opened at once.
  `main/ui.h` holds the layout and colours `main.c` had, and declares the
  six drawing and touch helpers both files use.
  `standalone.c` starts the network as Errant's does
  (`feckless_net_start()`, the board's shared saved networks, the old
  "defeatist" list moved once); the ELF requires the network section
  and links `feckless_netform`; the manifest adds `feckless_abi_network`,
  `feckless_network_handler`, `feckless_netform` and esp_hosted below
  3.1.0; `sdkconfig.defaults` takes Errant's network settings. 40 new
  strings in seven languages (`i18n.py extract`, translated, `compile`,
  `check`). `test/kiwix` reads a feed made from libkiwix's own entry
  template, whole and in every window size; the CardputerZero's CI runs
  it.
  Needs feckless-libs 9035 and 9036 pushed, and the lock updated: an ELF
  built with this imports `storage_space`, which an older launcher does
  not answer.
  *Checked:* `kiwixcheck` (142 checks) and the i18n and scrollbar tests,
  under ASan and UBSan; `getdict.c` and `kiwix.c` compiled with -Wall
  -Wextra against the feckless headers and host stand-ins, clean, and
  `main.c` with no new warning; every name `getdict.c` imports is in the
  box's answers or in-app (`feckless_net_started()` is neither, so it is
  not called). *Not checked:* an ESP-IDF build (none in the session); any
  of it on a Tab5 -- the radio, the form, the feed's real size (the
  Wikipedia list may be thousands of entries; the list grows in PSRAM
  by doubling), a mirror's redirects, three connections in a box.

- **0039 getdict.c's user agent fits.** 0038's `s_ua[64]` failed the
  firmware's build: `-Werror=format-truncation` counts the app's version
  at its full 32 bytes, which with "SpuriousDictionaryReader/" and
  " (M5Stack Tab5)" is 72. 96 now.
  *Checked:* a host compile of 0038's `getdict.c` reproduces the error,
  and this one is clean at -Og, -O2 and -Os, as are `kiwix.c` and
  `main.c` (against host stand-ins). *Not checked:* the firmware's build.

- **0040 A 3 MB factory slot.** With 0038's network the standalone
  image is 2,316,912 bytes and the bootloader refused it: "Image length
  2316912 doesn't fit in partition length 2097152", then no bootable app.
  `partitions.csv`'s factory slot is 3 MB, the megabyte taken from app2
  (now 0x310000, 3 MB, as Errant's slots). nvs, otadata, ffat and coredump
  are where every Tab5 program keeps them, so saved networks and the FAT
  partition survive the change. This table is on the board only while
  Spurious is flashed standalone; Avoidant flashes its own and installs
  Spurious into its 4 MB app2. `feckless_launcher` finds the factory slot
  by subtype and app2 by name, so "Exit to launcher" reads it as before.
  *Checked:* the offsets: each slot 64 KB-aligned, none overlapping, ffat
  still at 0x610000. *Not checked:* a flash and boot -- `idf.py flash`
  writes the new table with it (a `merge-bin` image does too).

- **0041 A 16 KB TCP window.** 0038 works on the board: the network form
  joined a WPA2/WPA3 network by passphrase and saved it; the Wiktionary
  feed (178 KB, 148 files, after a 301 to opds.library.kiwix.org) read;
  an 87 MB file went through Kiwix's redirect to a mirror on three
  connections. But at 1.0-1.1 Mbit/s, "net 99%, write 3%, TCP_WND 5760":
  the network, and lwIP's default window of four segments, not the card.
  `sdkconfig.defaults` takes Defeatist's 5098, a 16 KB window and a
  receive mailbox of 16, which it has run since with ESP-Hosted's
  buffers in PSRAM (as this log shows Spurious has them). Not 64 KB:
  Defeatist's 0044 tried that and starved the SDIO reads of internal RAM.
  *Checked:* the two names and values against Defeatist's
  sdkconfig.defaults. *Not checked:* the speed after; the timing lines'
  `TCP_WND 16384` says it took, and their kbit/s whether it helped.

- **0042 The battery in the header.** As Errant Moving Map's status
  line has it (its 0060 and 0062, Defeatist's words and colours): at the
  right of the header's small line, before the gear where there is one,
  "BATT 57%", red at 20% and under, green "CHRG 57%" or "CHARGED" while
  power comes in or the pack is full, grey "NO BATT" on USB-C with no
  pack, "BATT" before the gauge has a reading. `main/batttext.c` and its
  test are Errant's, with the translator's type spelled out (Spurious's
  `i18n.h` has none); the five strings take Errant's translations. The
  gauge is `battery_init()` and `battery_start()` in `app_main()`, which
  a box answers; without it the header has no battery. A screen waiting
  for a touch -- a definition, the settings, the word list -- asks every
  5 s whether the words have changed and draws again if so; the download
  screens draw every second or on a tap anyway.
  *Checked:* `batttexttest` (16 checks), the i18n and scrollbar tests;
  `main.c` compiled against host stand-ins with no new warning;
  `battery_init`, `battery_start`, `battery_pct`, `battery_charging` and
  `battery_external` are in the box's answers. *Not checked:* the
  firmware's build; the header on a Tab5.

- **0043 The keyboard in the screen's language.** feckless-libs 9038's
  layouts, chosen by the screen language as the user asked: the search
  keyboard and the download list's filter take `kbd_layout_for()` of
  `ui_lang_code()` (new in `main.c`, the codes 0038 kept for netform) and
  type through `kbd_type()`. Spanish, French, Italian and Portuguese have
  the accent page ("àé"); Japanese types romaji as kana on the search
  screen, and starts the download filter on its ABC page, since the
  library's names and its "jpn" are Latin. A change of language starts the
  keyboard on its letters. Chinese types pinyin as before.
  Needs feckless-libs 9038.
  *Checked:* `main.c` and `getdict.c` against host stand-ins, no new
  warning. *Not checked:* the firmware's build; a Tab5.

- **0044 Kanji and hanzi on the search keyboard.** feckless-libs 9039's
  candidate strip, with its tables downloaded the way the fonts are. On
  a Japanese or Chinese screen the list gives up its last row to a strip
  over the keyboard: what the typed kana or pinyin can be written as,
  best first; a tap puts it in the search ("nihongo" -> 日本語). While the
  table is not on the card the strip is a key, *Download kanji for the
  keyboard (5.2 MB)* or *hanzi (1.9 MB)*: a page that says what it is
  and where it goes, then the download screens' network and progress,
  `feckless_fetch` from the feckless release
  (`KBD_IME_URL_BASE KBD_IME_TAG`, `kbd_imefiles.h`), checked by size
  and sha256 before it is renamed into place, its licence file fetched
  beside it. The tables live in `/.feckless/ime` on the card (the drive
  if there is no card), beside `/.feckless/fonts`, so every feckless app
  can share one download. `main/ime.c` answers the keyboard's lookup with
  `kbd_ime_lookup()`, keeping the file open until the card changes, under
  a `STORAGE_IO_PREFETCH` lease; its SHA-256 is Errant's fonts.c's, for
  the reason given there (the box's PSA hashes 64 KB at most). `fetch()`
  in `getdict.c` takes the check as a callback now. Five new strings in
  seven languages.
  Needs feckless-libs 9039, and a feckless release made after it: the
  tables are that release's assets, and v0.13.7's has the fonts alone, so
  until then the download answers 404.
  *Checked:* `ime.c`, `getdict.c` and `main.c` against host stand-ins,
  no new warning (one sign comparison the strip's row count brought,
  fixed); the i18n, scrollbar, kiwix and batttext tests. The strip itself
  is feckless's candtest's. *Not checked:* the firmware's build; a
  download; a Tab5.

### u-spurious-0007 -- feckless-libs followed at main

feckless-libs has one branch now, main (its 9029); `v0.13.x` is deleted, so
a build pinned to it no longer resolves. The 15 feckless pins in
`m5tab5/main/idf_component.yml` go from `version: "v0.13.x"` to
`version: "main"`.

**A manifest change: the next build re-resolves `dependencies.lock`.** It
should move every feckless component from 7e35ac0 to main's head (v0.13.2,
aac2260 at the time of writing); read the rest of its diff before
committing it. *Not checked:* the re-resolve, a build.
