#!/usr/bin/env bash
# Generate malformed Mini-PNG fixtures for tests/run_tests.sh.
#
# Usage: gen_error_cases.sh <output-dir>
#
# Writes one .mp file per reachable parser error and prints a TSV manifest
# "name<TAB>expected stderr substring" on stdout.
#
# MPNG_ERR_HEADER_SHORT, MPNG_ERR_UNSUPPORTED_CAT and MPNG_ERR_BLOCK_ORDER are
# currently unreachable through the public parser (the first validation pass
# returns a more specific code), and MPNG_ERR_NOMEM depends on the environment;
# those four statuses are therefore not generated here.
set -eu

OUT=${1:?usage: gen_error_cases.sh <output-dir>}
mkdir -p "$OUT"
rm -f "$OUT"/*.mp

# Print the bytes described by a string of hex digits. A loop is used so NUL
# bytes are not lost in command substitution.
emit_hex() {
    local hex=$1
    while [ -n "$hex" ]; do
        printf '%b' "\\x${hex:0:2}"
        hex=${hex:2}
    done
}

# Emit one block: type, little-endian 16-bit length, content.
emit_block() {
    local type=$1 hex=$2
    local len=$(( ${#hex} / 2 ))
    local lo hi

    printf -v lo '%02x' $((len & 255))
    printf -v hi '%02x' $((len >> 8))
    printf '%s' "$type"
    printf '%b' "\\x${lo}\\x${hi}"
    emit_hex "$hex"
}

# Little-endian 32-bit value as eight hex digits.
le32_hex() {
    printf '%02x%02x%02x%02x' \
        $(( $1 & 255 )) $(( ($1 >> 8) & 255 )) \
        $(( ($1 >> 16) & 255 )) $(( ($1 >> 24) & 255 ))
}

# H block content: width, height, category.
h_hex() {
    printf '%s%s%02x' "$(le32_hex "$1")" "$(le32_hex "$2")" "$3"
}

case_file() {
    printf 'Mini-PNG' >"$OUT/$1.mp"
}

expect() {
    printf '%s\t%s\n' "$1" "$2"
}

# 1. Bad magic.
printf 'Nope' >"$OUT/magic.mp"
expect magic "Not a Mini-PNG file"

# 2. H block announces 9 bytes but only 4 are present.
case_file truncated
printf 'H\x09\x00\x00\x00\x00\x00' >>"$OUT/truncated.mp"
expect truncated "Truncated block 'H'"

# 3. C block contains a non-printable byte (ESC).
case_file comment_chars
emit_block H "$(h_hex 1 1 0)" >>"$OUT/comment_chars.mp"
emit_block C 1b >>"$OUT/comment_chars.mp"
emit_block D 00 >>"$OUT/comment_chars.mp"
expect comment_chars "C block contains a non-printable byte"

# 4. C24 dimensions overflow the 64-bit pixel-byte computation.
case_file too_large
emit_block H "$(h_hex 4294967295 4294967295 2)" >>"$OUT/too_large.mp"
emit_block D "" >>"$OUT/too_large.mp"
expect too_large "Image too large"

# 5. 1x1 NEB image without the one required pixel byte.
case_file pixel_count
emit_block H "$(h_hex 1 1 0)" >>"$OUT/pixel_count.mp"
emit_block D "" >>"$OUT/pixel_count.mp"
expect pixel_count "Wrong amount of pixel data"

# 6. Magic with no header.
case_file no_header
expect no_header "No H block found"

# 7. Two H blocks.
case_file duplicate_header
emit_block H "$(h_hex 1 1 0)" >>"$OUT/duplicate_header.mp"
emit_block H "$(h_hex 1 1 0)" >>"$OUT/duplicate_header.mp"
expect duplicate_header "More than one H block"

# 8. H block of 8 bytes instead of 9.
case_file header_len
emit_block H 0000000000000000 >>"$OUT/header_len.mp"
expect header_len "H block must contain exactly 9 bytes"

# 9. Category outside 0..3.
case_file bad_category
emit_block H "$(h_hex 1 1 4)" >>"$OUT/bad_category.mp"
emit_block D 00 >>"$OUT/bad_category.mp"
expect bad_category "Invalid pixel category"

# 10. Unknown block type.
case_file unknown_block
emit_block H "$(h_hex 1 1 0)" >>"$OUT/unknown_block.mp"
emit_block X "" >>"$OUT/unknown_block.mp"
emit_block D 00 >>"$OUT/unknown_block.mp"
expect unknown_block "Unknown block type 'X'"

# 11. Header but no data block.
case_file no_data
emit_block H "$(h_hex 1 1 0)" >>"$OUT/no_data.mp"
expect no_data "No D block found"

# 12. One stray byte after the last complete block.
case_file trailing_bytes
emit_block H "$(h_hex 1 1 0)" >>"$OUT/trailing_bytes.mp"
emit_block D 00 >>"$OUT/trailing_bytes.mp"
printf '\x00' >>"$OUT/trailing_bytes.mp"
expect trailing_bytes "Trailing bytes after the last block"

# 13. Empty P block.
case_file palette_size
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_size.mp"
emit_block P "" >>"$OUT/palette_size.mp"
emit_block D 00 >>"$OUT/palette_size.mp"
expect palette_size "P block must contain 1..256 RGB colours"

# 14. Two P blocks.
case_file multiple_palette
emit_block H "$(h_hex 1 1 3)" >>"$OUT/multiple_palette.mp"
emit_block P 000000 >>"$OUT/multiple_palette.mp"
emit_block P 000000 >>"$OUT/multiple_palette.mp"
emit_block D 00 >>"$OUT/multiple_palette.mp"
expect multiple_palette "More than one P block"

# 15. P8C image without the required P block.
case_file palette_order
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_order.mp"
emit_block D 00 >>"$OUT/palette_order.mp"
expect palette_order "P block must directly precede"

# 16. P8C pixel index outside the one-colour palette.
case_file palette_index
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_index.mp"
emit_block P 000000 >>"$OUT/palette_index.mp"
emit_block D 01 >>"$OUT/palette_index.mp"
expect palette_index "Invalid palette index"
