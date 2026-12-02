#!/usr/bin/env bash
# Build the canonical report with Typst.
#
# Usage:
#   docs/rapport/build_rapport_typst.sh [output.pdf]
#
# Requires Typst >= 0.15 in PATH (or set TYPST_BIN).
# The report uses Typst's bundled Libertinus Serif and DejaVu Sans Mono fonts.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TYPST_BIN="${TYPST_BIN:-typst}"
OUT="${1:-$ROOT/Mini-PNG-rapport.pdf}"

cd "$ROOT"
"$TYPST_BIN" compile --root "$ROOT" docs/rapport/rapport.typ "$OUT"
printf 'Wrote %s\n' "$OUT"
