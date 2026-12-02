# Rapport de projet

## Source canonique

Le rapport officiel est écrit en **Typst** :

- source : `docs/rapport/rapport.typ`
- build : `docs/rapport/build_rapport_typst.sh`
- sortie : `Mini-PNG-rapport.pdf` à la racine du dépôt

```sh
# Typst >= 0.15 dans le PATH
docs/rapport/build_rapport_typst.sh
# ou
TYPST_BIN=/chemin/vers/typst docs/rapport/build_rapport_typst.sh /tmp/rapport.pdf
```

Le document utilise les polices fournies par Typst (Libertinus Serif et
DejaVu Sans Mono) : aucune police externe n'est nécessaire.

## Ancienne version

`build_rapport.py` et `style.css` constituent la version WeasyPrint
précédente. Elle est conservée pour référence ; la source canonique est
désormais `rapport.typ`.
