#!/usr/bin/env bash
# Génère des fichiers de test Mini-PNG malformés pour tests/run_tests.sh.
#
# Utilisation : gen_error_cases.sh <dossier-de-sortie>
#
# Écrit un fichier .mp par erreur d'analyseur atteignable et affiche un
# manifeste TSV "nom<TAB>sous-chaîne attendue sur la sortie d'erreur" sur la
# sortie standard.
#
# MPNG_ERR_HEADER_SHORT, MPNG_ERR_UNSUPPORTED_CAT et MPNG_ERR_BLOCK_ORDER sont
# actuellement inaccessibles via l'analyseur public (la première passe de
# validation renvoie un code plus spécifique), et MPNG_ERR_NOMEM dépend de
# l'environnement ; ces quatre statuts ne sont donc pas générés ici.
set -eu

OUT=${1:?utilisation : gen_error_cases.sh <dossier-de-sortie>}
mkdir -p "$OUT"
rm -f "$OUT"/*.mp

# Affiche les octets décrits par une chaîne de chiffres hexadécimaux. Une boucle
# est utilisée pour que les octets NUL ne soient pas perdus dans la
# substitution de commande.
emit_hex() {
    local hex=$1
    while [ -n "$hex" ]; do
        printf '%b' "\\x${hex:0:2}"
        hex=${hex:2}
    done
}

# Émet un bloc : type, longueur 16 bits en little-endian, contenu.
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

# Valeur 32 bits en little-endian sous forme de huit chiffres hexadécimaux.
le32_hex() {
    printf '%02x%02x%02x%02x' \
        $(( $1 & 255 )) $(( ($1 >> 8) & 255 )) \
        $(( ($1 >> 16) & 255 )) $(( ($1 >> 24) & 255 ))
}

# Contenu du bloc H : largeur, hauteur, catégorie.
h_hex() {
    printf '%s%s%02x' "$(le32_hex "$1")" "$(le32_hex "$2")" "$3"
}

case_file() {
    printf 'Mini-PNG' >"$OUT/$1.mp"
}

expect() {
    printf '%s\t%s\n' "$1" "$2"
}

# 1. Nombre magique invalide.
printf 'Nope' >"$OUT/magic.mp"
expect magic "Ce n'est pas un fichier Mini-PNG"

# 2. Le bloc H annonce 9 octets mais seulement 4 sont présents.
case_file truncated
printf 'H\x09\x00\x00\x00\x00\x00' >>"$OUT/truncated.mp"
expect truncated "Bloc 'H' tronqué"

# 3. Le bloc C contient un octet non imprimable (ESC).
case_file comment_chars
emit_block H "$(h_hex 1 1 0)" >>"$OUT/comment_chars.mp"
emit_block C 1b >>"$OUT/comment_chars.mp"
emit_block D 00 >>"$OUT/comment_chars.mp"
expect comment_chars "Le bloc C contient un octet non imprimable"

# 4. Les dimensions C24 provoquent un dépassement du calcul 64 bits des octets
# de pixels.
case_file too_large
emit_block H "$(h_hex 4294967295 4294967295 2)" >>"$OUT/too_large.mp"
emit_block D "" >>"$OUT/too_large.mp"
expect too_large "Image trop grande"

# 5. Image NEB 1x1 sans l'unique octet de pixel requis.
case_file pixel_count
emit_block H "$(h_hex 1 1 0)" >>"$OUT/pixel_count.mp"
emit_block D "" >>"$OUT/pixel_count.mp"
expect pixel_count "Quantité de données de pixels incorrecte"

# 6. Nombre magique sans en-tête.
case_file no_header
expect no_header "Aucun bloc H trouvé"

# 7. Deux blocs H.
case_file duplicate_header
emit_block H "$(h_hex 1 1 0)" >>"$OUT/duplicate_header.mp"
emit_block H "$(h_hex 1 1 0)" >>"$OUT/duplicate_header.mp"
expect duplicate_header "Plusieurs blocs H"

# 8. Bloc H de 8 octets au lieu de 9.
case_file header_len
emit_block H 0000000000000000 >>"$OUT/header_len.mp"
expect header_len "Le bloc H doit contenir exactement 9 octets"

# 9. Catégorie en dehors de 0..3.
case_file bad_category
emit_block H "$(h_hex 1 1 4)" >>"$OUT/bad_category.mp"
emit_block D 00 >>"$OUT/bad_category.mp"
expect bad_category "Catégorie de pixel invalide"

# 10. Type de bloc inconnu.
case_file unknown_block
emit_block H "$(h_hex 1 1 0)" >>"$OUT/unknown_block.mp"
emit_block X "" >>"$OUT/unknown_block.mp"
emit_block D 00 >>"$OUT/unknown_block.mp"
expect unknown_block "Type de bloc inconnu 'X'"

# 11. En-tête mais aucun bloc de données.
case_file no_data
emit_block H "$(h_hex 1 1 0)" >>"$OUT/no_data.mp"
expect no_data "Aucun bloc D trouvé"

# 12. Un octet parasite après le dernier bloc complet.
case_file trailing_bytes
emit_block H "$(h_hex 1 1 0)" >>"$OUT/trailing_bytes.mp"
emit_block D 00 >>"$OUT/trailing_bytes.mp"
printf '\x00' >>"$OUT/trailing_bytes.mp"
expect trailing_bytes "Octets en trop après le dernier bloc"

# 13. Bloc P vide.
case_file palette_size
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_size.mp"
emit_block P "" >>"$OUT/palette_size.mp"
emit_block D 00 >>"$OUT/palette_size.mp"
expect palette_size "Le bloc P doit contenir entre 1 et 256 couleurs RGB"

# 14. Deux blocs P.
case_file multiple_palette
emit_block H "$(h_hex 1 1 3)" >>"$OUT/multiple_palette.mp"
emit_block P 000000 >>"$OUT/multiple_palette.mp"
emit_block P 000000 >>"$OUT/multiple_palette.mp"
emit_block D 00 >>"$OUT/multiple_palette.mp"
expect multiple_palette "Plusieurs blocs P"

# 15. Image P8C sans le bloc P requis.
case_file palette_order
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_order.mp"
emit_block D 00 >>"$OUT/palette_order.mp"
expect palette_order "Le bloc P doit précéder directement"

# 16. Indice de pixel P8C en dehors de la palette à une couleur.
case_file palette_index
emit_block H "$(h_hex 1 1 3)" >>"$OUT/palette_index.mp"
emit_block P 000000 >>"$OUT/palette_index.mp"
emit_block D 01 >>"$OUT/palette_index.mp"
expect palette_index "Indice de palette invalide"
