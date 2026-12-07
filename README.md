# Mini-PNG

Parser d'images Mini-PNG en C — projet « Langage C et Sécurité ».
Couvre les 13 questions du sujet : lecture, affichage terminal, génération,
niveaux de gris, couleurs 24 bits, palette 256 couleurs et streaming.

## Compilation

```sh
make          # → bin/main
```

## Utilisation

```sh
./bin/main fichier.mp                    # en-tête, commentaires, rendu
./bin/main fichier.mp --set 0=1,2,3      # redéfinition de palette (P8C)
./bin/main --mpfy L [--nvg|--c24|--p8c]   # génère L.mp (catégorie au choix)
./bin/main --stream fichier.mp|-         # affichage progressif (stdin ok)
```

Tout échec affiche un message sur stderr et rend un code non nul.

## Tests

```sh
make test       # 56 vérifications
```

## Arborescence

- `src/` — six modules : parser (cœur, sans E/S), display, writer, font, stream, main
- `data/` — échantillons, y compris fixtures d'erreurs volontaires (`L_bad.mp`, `polyglot_le_be.mp`…)
- `tests/` — suite de régression et générateur de cas d'erreur
- `docs/` — registre des décisions (`decisions.md`), portabilité, rapport PDF
