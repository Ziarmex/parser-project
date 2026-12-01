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

# 7) C-avant-H : rejeté en stream, accepté par le parser fichier.
if "$BIN" --stream "$ROOT/data/comment_before_header.mp" >/dev/null 2>&1; then
    ko "stream devrait rejeter C-avant-H"
else
    ok "stream rejette C-avant-H"
fi
if "$BIN" "$ROOT/data/comment_before_header.mp" >/dev/null 2>&1; then
    ok "parser fichier accepte C-avant-H"
else
    ko "parser fichier devrait accepter C-avant-H"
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
if "$BIN" --stream "$ROOT/data/mandelbrot_p8c.mp" >/dev/null 2>&1; then
    ok "stream accepte P8C multi-blocs-D"
else
    ko "stream devrait accepter P8C multi-blocs-D"
fi

# 11) Dimensions délirantes en stream : rejet AVANT l'allocation.
printf 'Mini-PNGH\x09\x00\x10\x27\x00\x00\x10\x27\x00\x00\x01' >"$TMP/huge.mp"
err="$("$BIN" --stream "$TMP/huge.mp" 2>&1 >/dev/null)"
case "$err" in
    *"Image too large"*) ok "stream rejette les dimensions délirantes avant allocation" ;;
    *) ko "stream devrait rejeter proprement (dit : $err)" ;;
esac

# 12) Un échec d'écriture sur stdout doit faire échouer le programme.
if "$BIN" "$ROOT/data/A.mp" >/dev/full 2>/dev/null; then
    ko "succès mensonger malgré échec d'écriture"
else
    ok "échec stdout → code d'échec"
fi

echo "$pass tests OK, $fail échec(s)"
[ "$fail" -eq 0 ]
