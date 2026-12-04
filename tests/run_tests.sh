#!/usr/bin/env bash
# Suite de régression des outils Mini-PNG. Lancement : make test
# Un échec = message FAIL + code de sortie non nul à la fin.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${MPNG_BIN:-$ROOT/bin/main}"

pass=0
fail=0
ok() { pass=$((pass + 1)); echo "ok   - $1"; }
ko() { fail=$((fail + 1)); echo "FAIL - $1"; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# 1) Chaque sample doit être lisible, sauf les fichiers volontairement
#    invalides, qui doivent être rejetés.
for f in "$ROOT"/data/*.mp; do
    name="$(basename "$f")"
    case "$name" in
    L_bad.mp|esc_block_stream.mp)
        if "$BIN" "$f" >/dev/null 2>&1; then
            ko "$name doit être rejeté"
        else
            ok "$name rejeté"
        fi
        ;;
    *)
        if "$BIN" "$f" >/dev/null 2>&1; then
            ok "$name lisible"
        else
            ko "$name illisible"
        fi
        ;;
    esac
done

# 2) Détection d'endianness : A.mp et A_be.mp produisent la même sortie.
"$BIN" "$ROOT/data/A.mp" >"$TMP/le.out" 2>&1
"$BIN" "$ROOT/data/A_be.mp" >"$TMP/be.out" 2>&1
if diff -q "$TMP/le.out" "$TMP/be.out" >/dev/null; then
    ok "A.mp et A_be.mp sorties identiques"
else
    ko "A.mp et A_be.mp divergent"
fi

# 3) Round-trip : génération puis relecture de L (NEB).
if (cd "$TMP" && "$BIN" --mpfy L && "$BIN" L.mp | grep -q "Largeur = 8"); then
    ok "round-trip --mpfy L"
else
    ko "round-trip --mpfy L"
fi

# 4) Génération NVG / C24 / P8C puis relecture sans erreur.
if (cd "$TMP" \
    && "$BIN" --mpfy A --nvg && "$BIN" A_nvg.mp >/dev/null \
    && "$BIN" --mpfy A --c24 && "$BIN" A_c24.mp >/dev/null \
    && "$BIN" --mpfy A --p8c && "$BIN" A_p8c.mp >/dev/null); then
    ok "génération NVG/C24/P8C relue"
else
    ko "génération NVG/C24/P8C"
fi

# 5) Un fichier corrompu est rejeté AVEC un message, sans crash.
err="$("$BIN" "$ROOT/data/L_bad.mp" 2>&1 >/dev/null)"
if [ -n "$err" ]; then
    ok "L_bad.mp rejeté avec message"
else
    ko "L_bad.mp rejeté sans message"
fi

# 6) Mode stream : LE et BE passent.
if "$BIN" --stream "$ROOT/data/A.mp" >/dev/null 2>&1 \
    && "$BIN" --stream "$ROOT/data/A_be.mp" >/dev/null 2>&1; then
    ok "stream LE et BE"
else
    ko "stream LE et BE"
fi

# 7) C-avant-H : rejeté en stream, accepté par l'analyseur fichier.
if "$BIN" --stream "$ROOT/data/comment_before_header.mp" >/dev/null 2>&1; then
    ko "stream devrait rejeter C-avant-H"
else
    ok "stream rejette C-avant-H"
fi
if "$BIN" "$ROOT/data/comment_before_header.mp" >/dev/null 2>&1; then
    ok "analyseur fichier accepte C-avant-H"
else
    ko "analyseur fichier devrait accepter C-avant-H"
fi

# 8) Polyglotte LE/BE : la priorité LE rend la détection déterministe.
if "$BIN" "$ROOT/data/polyglot_le_be.mp" 2>/dev/null | grep -q "Hauteur = 253"; then
    ok "polyglotte lu en LE (priorité déterministe)"
else
    ko "polyglotte devrait être lu en LE"
fi

# 9) Un type de bloc non imprimable est assaini dans les messages d'erreur.
"$BIN" --stream "$ROOT/data/esc_block_stream.mp" 2>"$TMP/err" >/dev/null
if grep -q $'\x1b' "$TMP/err"; then
    ko "octet ESC brut dans le message d'erreur"
else
    ok "message d'erreur assaini (pas d'octet ESC)"
fi

# 10) P8C à plusieurs blocs D : accepté en stream comme en fichier.
if "$BIN" --stream "$ROOT/data/stream_demo.mp" >/dev/null 2>&1; then
    ok "stream accepte P8C multi-blocs-D"
else
    ko "stream devrait accepter P8C multi-blocs-D"
fi

# 11) Dimensions délirantes en stream : rejet AVANT l'allocation.
printf 'Mini-PNGH\x09\x00\x10\x27\x00\x00\x10\x27\x00\x00\x01' >"$TMP/huge.mp"
err="$("$BIN" --stream "$TMP/huge.mp" 2>&1 >/dev/null)"
case "$err" in
    *"Image trop grande"*) ok "stream rejette les dimensions délirantes avant allocation" ;;
    *) ko "stream devrait rejeter proprement (dit : $err)" ;;
esac

# 12) Un échec d'écriture sur la sortie standard doit faire échouer
#     le programme.
if "$BIN" "$ROOT/data/A.mp" >/dev/full 2>/dev/null; then
    ko "succès mensonger malgré échec d'écriture"
else
    ok "échec de la sortie standard → code d'échec"
fi

# 13) Cas d'erreur de l'analyseur : chaque code atteignable a son message.
mkdir -p "$TMP/cases"
if ! bash "$ROOT/tests/gen_error_cases.sh" "$TMP/cases" >"$TMP/error_cases.tsv"; then
    ko "génération des cas d'erreur"
else
    while IFS=$'\t' read -r name expected; do
        if "$BIN" "$TMP/cases/$name.mp" >/dev/null 2>"$TMP/err"; then
            ko "$name devrait être rejeté"
        elif grep -Fq -- "$expected" "$TMP/err"; then
            ok "$name rejeté ($expected)"
        else
            ko "$name : message inattendu ($(tr '\n' ' ' <"$TMP/err"))"
        fi
    done <"$TMP/error_cases.tsv"
fi

# 14) Q12 : redéfinition de palette à l'exécution.
"$BIN" "$ROOT/data/french-palette.mp" >"$TMP/palette.base" 2>&1
if "$BIN" "$ROOT/data/french-palette.mp" --set 0=1,2,3 >"$TMP/palette.set" 2>&1 \
    && grep -Fq $'\x1b[48;2;1;2;3m' "$TMP/palette.set" \
    && ! cmp -s "$TMP/palette.base" "$TMP/palette.set"; then
    ok "--set remplace une couleur"
else
    ko "--set remplace une couleur"
fi

if "$BIN" "$ROOT/data/french-palette.mp" --set 3=1,2,3 >/dev/null 2>"$TMP/err"; then
    ko "--set doit refuser un indice hors palette"
elif grep -Fq -- "La couleur 3 n'est pas dans la palette" "$TMP/err"; then
    ok "--set refuse un indice hors palette"
else
    ko "--set : message inattendu pour un indice hors palette"
fi

if "$BIN" "$ROOT/data/A.mp" --set 0=1,2,3 >/dev/null 2>"$TMP/err"; then
    ko "--set doit refuser une image non P8C"
elif grep -Fq -- "n'est pas dans la palette" "$TMP/err"; then
    ok "--set refuse une image non P8C"
else
    ko "--set : message inattendu pour une image non P8C"
fi

if "$BIN" "$ROOT/data/A.mp" --set 0=1,2 >/dev/null 2>"$TMP/err"; then
    ko "--set doit refuser une syntaxe invalide"
elif grep -Fq -- "Redéfinition de palette invalide" "$TMP/err"; then
    ok "--set refuse une syntaxe invalide"
else
    ko "--set : message inattendu pour une syntaxe invalide"
fi

if "$BIN" "$ROOT/data/french-palette.mp" --set 0=1,2,3 --set 0=4,5,6 \
    >"$TMP/palette.last" 2>&1 \
    && grep -Fq $'\x1b[48;2;4;5;6m' "$TMP/palette.last" \
    && ! grep -Fq $'\x1b[48;2;1;2;3m' "$TMP/palette.last"; then
    ok "--set : la dernière redéfinition gagne"
else
    ko "--set : la dernière redéfinition ne gagne pas"
fi

# 15) Q4/Q6 : rendu exact de l'échantillon A.mp (en-tête et pixels).
"$BIN" "$ROOT/data/A.mp" >"$TMP/a.out" 2>&1
cat >"$TMP/a.header.exp" <<'EOF'
Largeur = 8
Hauteur = 10
Catégorie de pixel = 0
Commentaires = La lettre A
EOF
sed -n '1,4p' "$TMP/a.out" >"$TMP/a.header.act"
if diff -q "$TMP/a.header.exp" "$TMP/a.header.act" >/dev/null; then
    ok "A.mp en-tête et commentaire exacts"
else
    ko "A.mp en-tête ou commentaire incorrect"
fi

sed -n '5,14p' "$TMP/a.out" | cat -A >"$TMP/a.glyph.act"
cat >"$TMP/a.glyph.exp" <<'EOF'
  XXXX  $
 X    X $
X      X$
X      X$
X      X$
XXXXXXXX$
X      X$
X      X$
X      X$
X      X$
EOF
if diff -q "$TMP/a.glyph.exp" "$TMP/a.glyph.act" >/dev/null; then
    ok "A.mp pixels exacts"
else
    ko "A.mp pixels incorrects"
fi

mkdir -p "$TMP/mpfy_a"
if (cd "$TMP/mpfy_a" && "$BIN" --mpfy A) >/dev/null 2>&1 \
    && "$BIN" "$TMP/mpfy_a/A.mp" >"$TMP/mpfy_a.out" 2>&1 \
    && diff -q "$TMP/a.out" "$TMP/mpfy_a.out" >/dev/null; then
    ok "--mpfy A reproduit exactement data/A.mp"
else
    ko "--mpfy A diffère de data/A.mp"
fi

# 16) 104 allers-retours : 26 lettres × 4 catégories.
modes=("" "--nvg" "--c24" "--p8c")
suffixes=("" "_nvg" "_c24" "_p8c")
categories=(0 1 2 3)
rt_ok=0
rt_bad=""
for letter in {A..Z}; do
    for i in 0 1 2 3; do
        mode=${modes[$i]}
        suffix=${suffixes[$i]}
        category=${categories[$i]}
        rm -f "$TMP/$letter$suffix.mp"
        if [ -n "$mode" ]; then
            (cd "$TMP" && "$BIN" --mpfy "$letter" "$mode") >/dev/null 2>&1
        else
            (cd "$TMP" && "$BIN" --mpfy "$letter") >/dev/null 2>&1
        fi
        if (cd "$TMP" && "$BIN" "$letter$suffix.mp") >"$TMP/rt.out" 2>&1 \
            && grep -Fq "Largeur = 8" "$TMP/rt.out" \
            && grep -Fq "Hauteur = 10" "$TMP/rt.out" \
            && grep -Fq "Catégorie de pixel = $category" "$TMP/rt.out" \
            && grep -Fq "Commentaires = La lettre $letter" "$TMP/rt.out"; then
            rt_ok=$((rt_ok + 1))
        else
            rt_bad="$rt_bad $letter${mode:+:$mode}"
        fi
    done
done
if [ "$rt_ok" -eq 104 ]; then
    ok "104 allers-retours A-Z en NEB/NVG/C24/P8C"
else
    ko "allers-retours A-Z : $rt_ok/104 ($rt_bad)"
fi

# 17) --mpfy refuse d'écraser un fichier existant (création exclusive).
mkdir -p "$TMP/overwrite"
if (cd "$TMP/overwrite" && "$BIN" --mpfy O) >/dev/null 2>&1; then
    cp "$TMP/overwrite/O.mp" "$TMP/overwrite/O.before"
    if (cd "$TMP/overwrite" && "$BIN" --mpfy O) >/dev/null 2>&1; then
        ko "--mpfy devrait refuser d'écraser O.mp"
    elif cmp -s "$TMP/overwrite/O.mp" "$TMP/overwrite/O.before"; then
        ok "--mpfy refuse d'écraser un fichier existant"
    else
        ko "--mpfy a modifié le fichier malgré l'échec"
    fi
else
    ko "--mpfy n'a pas créé O.mp"
fi

echo "$pass tests OK, $fail échec(s)"
[ "$fail" -eq 0 ]
