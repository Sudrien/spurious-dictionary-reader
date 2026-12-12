# zstd 1.5.7's decoder (BSD, see LICENSE), for ZIM files' clusters:
# upstream's single-file zstddeclib.c and public headers, unmodified, made
# by update.sh, which also writes zstd_prefix.h. That header is forced
# into this component and every one that uses it, so 105 of the decoder's
# 108 global names are spurious_ZSTD_..., spurious_HUF_... -- none can be
# bound to a ROM's copy, as tinfl's were (0011). The other three
# (ZSTD_isError, FSE_isError, HUF_isError) zstd #undefs itself, so they keep
# their names; the P4's ROM scripts have none of them. Decoding only; no
# legacy formats, error strings stripped (upstream's single-file settings).
# 68 KB of code on rv32imafc at -O2 (GCC 13).
idf_component_register(
    SRCS "zstddeclib.c"
    INCLUDE_DIRS "."
)
target_compile_options(${COMPONENT_LIB} PUBLIC "-include" "${CMAKE_CURRENT_LIST_DIR}/zstd_prefix.h")
# zstddeclib.c sets its own build (no assembly, no debug, no legacy).
