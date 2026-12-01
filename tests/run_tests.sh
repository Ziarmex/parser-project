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

# 1) Chaque sample doit être lisible, sauf L_bad.mp qui doit être rejeté.
for f in "$ROOT"/data/*.mp; do
    name="$(basename "$f")"
    if [ "$name" = "L_bad.mp" ]; then
        if "$BIN" "$f" >/dev/null 2>&1; then
            ko "L_bad.mp doit être rejeté"
        else
            ok "L_bad.mp rejeté"
        fi
    else
        if "$BIN" "$f" >/dev/null 2>&1; then
            ok "$name lisible"
        else
            ko "$name illisible"
        fi
    fi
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

echo "$pass tests OK, $fail échec(s)"
[ "$fail" -eq 0 ]
