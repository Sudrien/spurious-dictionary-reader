# CLAUDE.md

How to work on this repository. Read it before writing a patch.

## Project

Spurious Dictionary Reader: Kiwix's ZIM files and StarDict dictionaries, on
the M5Stack Tab5 (`m5tab5/`) and the CardputerZero (`cardputerzero/`). See
`README.md` for what is here and what is planned. The Tab5's is built on the
feckless libraries, followed at `main` in `m5tab5/main/idf_component.yml`.

## Patches

Claude creates `git am`-able patches authored as
`Claude <noreply@anthropic.com>`, and presents each one as soon as it
exists -- a session can end with patches stuck behind it.

Claude must not commit to, push to, branch on, or open a pull request
against the repository. The URL a session is given is for pulling only.
Local commits made to run `git format-patch` stay local.

**Patches only, never binaries.** Claude does not hand over a `.bin`,
built or merged, for testing or otherwise. Firmware that goes on a Tab5
is built by CI from a pushed tree, so what was
tested is what is in the history -- a binary from a session's scratch
build is neither.

**Patches are cumulative.** Each applies on top of what is already here,
including patches handed over and not yet pushed. Never hand back a
rewritten copy of a file, and never reissue a corrected version of a
patch that has been handed over: send a follow-up, with the next number,
that changes what needs changing. A patch already handed over is
history.

**Handed over, not pushed, is the line.** A patch may be applied and
pushed before the session's next message, and a session cannot see
whether it was. A second file under the same number is two patches with
one name, and there is no telling which one the next patch was built on.

**A patch has one number, and it is written down once.** The number
runs on from patch to patch across sessions. It is supplied by
`--start-number`, never put in the subject:

    git format-patch --start-number 2 -1 -o out/

gives `0002-<subject>.patch`. A subject reading `0002: ...` would come
out as `0002-0002-...`; write the subject as the subject.

**Before choosing a number, look at the last one used:** the newest
entry in the series at the end of `ARCHITECTURE.md`, which every patch
adds itself to. `git log` has the subjects but not the numbers. Take
the next one; never start from a round number without checking it is
free.

**Where the numbering is now: the 0000 series, still.** v0.1.0 was tagged
after 0028, and the numbers ran on past it with no new series opened. A
series is named for the release it leads to -- the 0000s toward v0.1.0,
the 2000s toward v0.2.0, the 3000s toward v0.3.0 -- so a patch number
says which release it went into. A point release (v0.1.1) does not
start a series. **The first patch after a tag updates this paragraph**
and opens the next series' heading in `ARCHITECTURE.md`; the tag is the
reminder, and this file is what the next session reads.

**`u-spurious-NNNN` was the `umode` branch's numbering.** The branch is
merged and gone, and so is its series: a patch takes the main numbers. Its
entries are under "The `umode` branch" at the end of `ARCHITECTURE.md`, so
the newest entry of the main series is the one just above that heading.

**What a patch's `ARCHITECTURE.md` entry says:** its number and
subject, one or two lines of what it does, and -- once a board has run
it -- what the log showed, with the line that proves it. A patch that
changes `sdkconfig.defaults` names the log line that proves the new
value took. Hardware results for a patch already handed over go in the
next patch's entry, not into the old one.

## m5tab5/

ESP-IDF (>= 6.1) firmware, on the feckless components from
feckless-libs-for-m5tab5, all at `main` in `main/idf_component.yml` --
exFAT and usb_host_msc among them since 0017. Its partitions and CI are
Avoidant's (avoidant-launcher-for-m5tab5, Duplicitous as was), copied. The reader is an ELF built against the feckless ABI (`elf/`, 0018),
with the card and the drive from its storage section; `main/standalone.c`
is the .bin's app_main, which brings storage up and loads it. A call
from the reader to anything outside the ABI fails the build: link it
into the ELF (`ELF_COMPONENTS` in `elf/CMakeLists.txt`, as tinfl is),
or it is a patch against feckless-libs first. `main/stardict.c` is plain C:
`test/stardict` builds it on a host, and a change to it runs there first.
main.c's scrollbar section (0020) runs on a host too, lifted out of the
file by `test/scrollbar`'s Makefile between its marker line and the next
section's; keep those two lines, and run it after changing the section.

- **`make -C m5tab5/test` runs the host tests** (0057), and so do both
  workflows; a new one is added to its `TESTS`. They build with
  `-fno-sanitize-recover=all`: without it a UBSan report is printed and the
  program still exits 0.
- **The feckless components follow feckless-libs' `main`**
  (u-spurious-0007), its one branch; `dependencies.lock` records the commit,
  and the maintainer commits the lock.
- **The Espressif registry is not reachable from a session.** A session
  can still build by fetching the registry components' sources from
  GitHub into a scratch component directory and building with
  `IDF_COMPONENT_MANAGER=0`; a patch says whether it was built that way,
  or not at all. Neither way updates `dependencies.lock`, so a patch that
  touches an `idf_component.yml` says so. What that took for 0008 on
  IDF v6.1: `IDF_PYTHON_CHECK_CONSTRAINTS=no` for `install.sh` and
  `export.sh` (dl.espressif.com is blocked); the components from esp-bsp,
  esp-iot-solution and esp-usb (main), and the three feckless repos at
  their tags under their component names (feckless-libs'
`components/*` since 0017); and, in the scratch copies
  only, `usb` added to `usb_host_uac`'s and `usb_host_msc`'s REQUIRES and
  `esp_lcd_touch` to `esp_lcd_touch_st7123`'s -- the component manager
  adds those from the manifests, and nothing else does.
- **Any change to `sdkconfig.defaults` needs `rm sdkconfig`** before the
  next build. Say so in the commit message.

## cardputerzero/

The CardputerZero app (0032): the CardputerZero template
(github.com/CardputerZero/template at 8974ae3) with its demo pages replaced by
the reader. LVGL 9.5 and C++17 on Linux; `USE_DESKTOP` builds an SDL
simulator, `cp0-cross` the device binary against the BSP sysroot, which the
toolchain file downloads into `cardputerzero/.cache/`.

- **The dictionary code is m5tab5/'s, not a copy.** CMake compiles
  `m5tab5/main/stardict.c`, `dmeta.c` and `components/tinfl/miniz_tinfl.c`
  where they are, with `src/dict/sd_io_posix.c` for `sd_io.h`. A change to
  them is a change to both boards: run `make -C m5tab5/test` and build the
  simulator.
- **`m5tab5/main/zim.c` and `zim_text.c` are plain C over `sd_io.h`**,
  beside stardict.c and built from there by both boards (0037 moved them
  from cardputerzero/src/dict): no C++ and no POSIX past
  sd_io_posix.c in them. `test/zim` builds them on a host; CI runs it on
  openZIM's zim-testing-suite. A change to them runs there first, and on a
  real Kiwix file with `--all`; its digest (every title, redirect and page
  text) is compared with the build before, when nothing should change.
- **zim.c and zim_text.c import only what a boxed ELF may (0036):**
  allocation, `mem*` and `str*` -- no `snprintf` (a kilobyte of stack in
  newlib) and no `<ctype.h>` (its `_ctype_` table is not in the feckless
  ABI). `-DZIM_NO_LZMA` is the Tab5's build: an xz file is refused at
  open. `make -C cardputerzero/test/zim zimcheck_tab5` builds them as the
  Tab5 does, with `m5tab5/components/zstd`; check the imports with
  `riscv64-unknown-elf-nm -u` against feckless_abi's `exports.txt`, and
  the deepest stack with `-fcallgraph-info=su`.
- **components/zstd is upstream's, regenerated, never edited:**
  `update.sh <zstd checkout at a tag>` writes the decoder, the headers and
  `zstd_prefix.h`; a name zstd itself #defines or #undefs keeps its name
  (three in 1.5.7), so check those against the P4's ROM scripts.
- **zim.c is written for the Tab5's limits (0035):** nothing large on the
  stack (the read buffer and entries live in `zim_t`; `-fstack-usage` frames
  stay in the hundreds of bytes), rows read from the file rather than held,
  zstd decoded in one call (no 8 MB window). Measure heap with an
  LD_PRELOAD counter and stack with `-fstack-usage` when it changes.
- **Kiwix is not reachable from a session** (library.kiwix.org and
  download.kiwix.org refuse it): `tools/kiwix_stub.py` stands in, with
  `SPURIOUS_KIWIX_LIBRARY`. A patch says it was tested that way.
- **Text on its screen is marked, `_("...")`** (0054): then
  `m5tab5/tools/i18n.py` with the three paths in `cardputerzero/README.md`,
  `extract`, the YAML's new entries translated, `compile`; commit the table.
  ctest runs `check`.
- **Formatting is the template's `.clang-format`** (clang-format 22.1.8, as
  its CI pinned it) for `cardputerzero/src`; the files above under m5tab5/
  keep their own style.
- **A session can build both:** the simulator with the apt packages in
  cardputerzero/README.md and CMake 3.31 from pip, and `cp0-cross` with
  `gcc-aarch64-linux-gnu`, the BSP coming from the GitHub release it names.
  The simulator runs under Xvfb, driven with xdotool; PrintScreen saves the
  320x170 screen to `~/Pictures/Screenshots`. A patch says which it ran.
- **The simulator writes the theme into `cardputerzero/config/spurious.conf`**
  (the template's behaviour) unless run with `SPURIOUS_CONFIG=<scratch file>`;
  scripted runs set it.
- **`Depends` is written by hand** in `cmake/cm0-package.cmake`: a library
  newly linked is added there. CI's `install` job (0055) installs the package
  on Debian 13 and starts it, which passes when it has read `/etc` and stopped
  at the display it has not got; keep those two log lines, or change the job.
- **Errant Moving Map's `cardputerzero/` is the same template, further on**,
  and has met the store and the keyboard first: look at its recent history
  before changing packaging, the workflow or keys here.

### Learned on hardware

Findings a Tab5 has shown with this code, each with the patch that has it.
The CardputerZero's app has shown none here yet; what Defeatist's and Errant's
learnt on one is in the entries that brought it over (0045 on).

- **A long stretch of work with no host call holds interrupts off, and the
  panel goes blue** (u-spurious-0002): sorting 54189 rows did it. `checkin()`
  in `stardict.c` makes a host call every 2048th time; a new long loop needs
  the same. The .bin runs the panel on the other core since, but a launcher
  may run the reader on the panel's.
- **The standalone image outgrew a 2 MB slot** (0040): the bootloader finds no
  bootable app. The factory slot is 3 MB; look at the image's size when a
  library is added.
- **A download was held back by the TCP window, not the card** (0041): about
  1 Mbit/s, 99 % of it waiting on the network, at lwIP's default 5760.
