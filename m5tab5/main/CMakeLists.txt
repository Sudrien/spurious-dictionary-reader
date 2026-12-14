# SPDX-License-Identifier: MIT
#
# 0018: one directory, two builds. ../elf/ sets SPURIOUS_ELF and builds
# the reader into an ELF for esp_elf, checked against the feckless ABI;
# the top level builds standalone.c, runs ../elf/ and embeds what it
# made. The shape is Lothesome's and Unprofitable Mahjong's.
idf_build_get_property(_spurious_elf SPURIOUS_ELF)

if(_spurious_elf)
    idf_component_register(
        SRCS "main.c" "stardict.c" "sd_io_fatfs.c" "dmeta.c"
             "i18n.c" "i18n_tab.c" "inflate.c"   # 0031: the screen's languages (tools/i18n.py)
             "dict.c" "zim.c" "zim_text.c"       # 0037: Kiwix's ZIM files, beside StarDict
             "getdict.c" "kiwix.c"               # 0038: and downloaded from Kiwix's library
             "batttext.c"                        # 0042: the battery in the header, Errant's words
             "ime.c"                             # 0044: kanji and hanzi tables for the keyboard
        INCLUDE_DIRS "."
        REQUIRES esp_app_format fatfs vfs esp_lcd esp_timer
                 tinfl                       # linked into the ELF
                 zstd                        # linked into the ELF (0036)
                 feckless_keyboard           # 0019: linked into the ELF
                 feckless_libversions        # 0024: libversions.h; a header, nothing linked
                 feckless_abi feckless_abi_storage
                 feckless_abi_nvs feckless_nvs_handler   # 0031: the language, kept
                 feckless_graphics_handler feckless_drivers feckless_storage_handler
                 feckless_box_libc           # u-spurious-0001: linked into the ELF
                 feckless_launcher           # 0028: linked into the ELF
                 feckless_abi_network feckless_network_handler   # 0038: the launcher's network
                 feckless_netform            # 0038: Wi-Fi typed on the screen; linked into the ELF
    )
    # 0037: zim.c without xz (no liblzma in the box): an old xz ZIM is
    # refused at open, with the reason. Kiwix's files are zstd.
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ZIM_NO_LZMA)
    return()
endif()

idf_component_register(
    SRCS "standalone.c"
    PRIV_REQUIRES feckless_abi feckless_abi_storage nvs_flash
                  feckless_nvs_handler   # 0031: NVS up, and named for the box
                  feckless_drivers feckless_storage_handler
                  feckless_umode feckless_box_calls   # u-spurious-0001: the box
                  feckless_graphics_handler   # u-spurious-0006: the panel first
                  feckless_launcher   # 0028: the way back, when the reader asks
                  feckless_abi_network feckless_network_handler   # 0038: the network, for the box
)

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(ExternalProject)
    idf_build_get_property(_idf_path IDF_PATH)
    idf_build_get_property(_target IDF_TARGET)
    idf_build_get_property(_build_dir BUILD_DIR)
    idf_build_get_property(_sdkconfig SDKCONFIG)
    idf_build_get_property(_project_dir PROJECT_DIR)
    idf_build_get_property(_project_ver PROJECT_VER)

    set(_elf_dir "${_build_dir}/elf")
    set(_elf "${_elf_dir}/spurious_reader.app.elf")

    externalproject_add(spurious_elf
        SOURCE_DIR "${_project_dir}/elf"
        BINARY_DIR "${_elf_dir}"
        CMAKE_ARGS -DIDF_PATH=${_idf_path}
                   -DIDF_TARGET=${_target}
                   -DSDKCONFIG=${_elf_dir}/sdkconfig
                   -DSPURIOUS_HOST_SDKCONFIG=${_sdkconfig}
                   -DSPURIOUS_PROJECT_VER=${_project_ver}
                   # u-spurious-0004: what CMake 4.5 passes by itself (policy
                   # CMP0225), given here so it does not warn and every
                   # CMake does the same. Nothing is installed.
                   -DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>
        CMAKE_GENERATOR "Unix Makefiles"
        BUILD_COMMAND make elf
        BUILD_ALWAYS 1
        BUILD_BYPRODUCTS "${_elf}"
        INSTALL_COMMAND ""
    )

    # elf/ checked it against the ABI as it linked it; embedding waits
    # for that.
    add_dependencies(${COMPONENT_LIB} spurious_elf)

    # u-spurious-0006: and a copy beside the .bin, build/spurious_reader.app.elf,
    # the file a launcher is given, as Errant's build has it.
    add_custom_command(TARGET spurious_elf POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_elf}" "${_build_dir}/spurious_reader.app.elf"
        VERBATIM)

    # elf_loader's: 4-byte aligned, as esp_elf_relocate() wants it.
    elf_embed_aligned_binary(${COMPONENT_LIB} "${_elf}" BINARY)
endif()
