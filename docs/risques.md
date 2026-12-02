# Mini-PNG — Registre des risques (analyse red team)

**Méthode :** chaque constat ci-dessous a été **reproduit réellement** contre le
programme compilé (pas de raisonnement théorique seul) : charges générées par
script, sorties mesurées, temps et mémoire chronométrés. Deux passes
indépendantes : la mienne (F1–F13), puis une analyse externe menée *en aveugle*
(sans accès à ce registre ni à `docs/decisions.md`) — ses constats vérifiés
ici un par un avant d'être retenus (F14–F16), son faux positif documenté.

**Usage prévu :** chaque constat porte un statut — *à trancher* (fixer ou
documenter dans le rapport) ou *documenté* (déjà couvert par `decisions.md`,
reproduction conservée comme matière d'oral).

---

## Tableau récapitulatif

| # | Constat | Sévérité | Zone | Statut |
|---|---|---|---|---|
| F14 | Stream : allocation sur la seule foi du H, sans plafond | Important | stream | **corrigé** |
| F15 | Bug : P8C à plusieurs blocs D rejeté en stream (fixture `stream_demo.mp`) | Bug | stream | **corrigé** |
| F16 | Erreurs d'écriture stdout ignorées → succès mensonger | Mineur | affichage | **corrigé** |
| F1 | Amplification mémoire des commentaires (×6,5) | Important | parser (fichier valide) | **à trancher** |
| F6 | `usleep` par bloc D → ~26 jours au plafond | Important | stream | **à trancher** |
| F7 | Redraw quadratique (×1000 mesuré ; rend-puis-rejette ×43 479) | Important | stream | **à trancher** |
| F2 | Amplification de sortie : 22 M lignes de commentaires | Modéré | affichage | documenté |
| F8 | Ctrl-C pendant `--mpfy` → fichier partiel orphelin | Modéré | writer | documenté |
| F3 | Flux sans fin (le serveur n'envoie jamais la fin) | Assumé | stream | documenté |
| F4 | Polyglotte : substitution d'image entre deux dialectes | Assumé | parser | documenté + fixture |
| F9 | `perror("fread")` trompeur dans une race | Mineur | load_file | documenté |
| F10 | Laxité `strtoul` dans `--set` (espaces, `+`) | Cosmétique | CLI | documenté |
| F5 | Le cap 64 Mo porte tout le modèle DoS | Observation | architecture | à défendre à l'oral |
| F11 | Énorme image valide → sortie massive (linéaire) | Observation | affichage | documenté |
| F12 | Fichier BGR : canaux permutés, indétectable | Observation | format (A.4) | documenté + démo |
| F13 | « Papier vierge » du stream = entrée 0 de la palette | Observation | stream (E.1) | documenté + démo |

**Thèse d'ensemble (pour le rapport) :** toutes les défenses visent les
fichiers *mal formés* ; ce qui passe, ce sont des fichiers *bien formés*.
Et les deux faiblesses des modes couleurs ne sont pas des bugs de code mais
des ambiguïtés du standard lui-même.

---

## Constats à trancher

### F1 — Amplification mémoire des commentaires [Important]

Un fichier **valide** de 63 Mo : un en-tête 1×1, un octet de pixel, puis ~21
millions de blocs C vides (3 octets chacun). Chaque commentaire devient une
structure de 16 octets (pointeur + longueur) allouée d'un bloc.

- **Mesuré :** 63 Mo d'entrée → RSS **410 Mo** (1 s). Amplification ×6,5.
- **Pourquoi la défense ne joue pas :** la validation-avant-allocation ne
  protège que des fichiers mal formés ; celui-ci est légal.
- **Plafond absolu :** le cap 64 Mo borne le risque à ~430 Mo — DoS atténué,
  pas de crash (vérifié sous `ulimit -v` : `Out of memory`, exit 1).
- **Mitigations envisagées :**
  (a) cap sur le nombre de commentaires (p. ex. 65536) — décision niveau 3 à
  documenter ; (b) stocker offset+longueur (6 octets au lieu de 16) →
  amplification ÷3 sans rejeter de fichier valide ; (c) ne rien coder,
  documenter le plafond.

### F6 — `usleep` par bloc D [Important]

Chaque bloc D déclenche un redraw **avec 100 ms de sommeil simulé** (la
latence de la démo Q13 devient une arme).

- **Mesuré :** 145 octets (40 blocs D vides) → **4,1 s**, dont 0,002 s de
  vrai travail.
- **Extrapolé :** ~22 M blocs D vides dans 64 Mo × 100 ms ≈ **26 jours**.
- **Mitigation :** dormir une fois par tranche de données utiles (pas par
  bloc) ; ignorer les blocs vides au redraw ; ou assumer « démo ».

### F7 — Redraw quadratique [Important]

Chaque bloc D redessine TOUTE l'image : coût = `nb_blocs × pixels`.

- **Mesuré :** image 500×500 NVG en 50 blocs (251 Ko) → **254 Mo** en sortie
  (×1000), en plus des 5 s de sommeil.
- **Extrapolé :** au plafond avec des blocs fins, la sortie monte en
  téraoctets — F6 et F7 se combinent.
- **Nuance (passe externe, vérifiée) :** `draw()` reçoit `pixels_len` (la
  taille FINALE annoncée par le H), pas `received` — le programme rend donc
  aussi les pixels *jamais reçus* (remplissage), et la vérification de
  quantité n'a lieu qu'à la fin du flux, *après* le rendu. Un fichier
  **invalide** de 23 octets (H 1 000 000×1 + D vide) produit
  **1 000 008 octets** de sortie (×43 479) avant d'être rejeté.
- **Mitigation :** ne redessiner que si des données non vides sont arrivées ;
  débounce ; dessiner uniquement les lignes réellement complètes ; déplacer
  autant de contrôles que possible avant le premier rendu.

---

## Constats de la passe externe (vérifiés avant intégration)

### F14 — Stream : allocation sur la seule foi du H, sans plafond [Important]

Après le seul bloc H, le mode stream calcule la taille finale et alloue
immédiatement — sans équivalent du cap 64 Mo du mode fichier. La seule
limite est SIZE_MAX.

- **Mesuré :** 20 octets d'entrée (H déclarant 10 000×10 000 NVG = 100 Mo)
  → **RSS ~96 Mo** avant même le premier bloc D.
- **Mécanisme :** avec l'overcommit mémoire, `malloc` réussit et le
  `memset` qui suit *matérialise* réellement la mémoire → pression mémoire
  jusqu'à l'OOM killer possible avec un fichier minuscule.
- **Contraste :** le mode fichier valide quantité et structure AVANT
  d'allouer, et son cap 64 Mo est effectif (vérifié : 67 108 865 octets →
  rejet « file too large »).
- **Mitigations :** un plafond commun `MPNG_MAX_PIXEL_BYTES` vérifié avant
  tout `malloc` ; éventuellement un plafond sur `largeur × hauteur` ; ou
  une allocation progressive par lignes reçues.

### F15 — Bug fonctionnel : P8C à plusieurs blocs D rejeté en stream [Bug, priorité]

Le format exige P « directement avant le premier D » ; or le stream applique
le contrôle `last_type != 'P'` à **chaque** bloc D — après le premier, le
dernier type vu est forcément 'D', donc **le deuxième bloc D d'une image
P8C est toujours rejeté**.

- **Preuve avec notre propre échantillon :**
  `./bin/main data/stream_demo.mp` → exit 0 (fichier) ;
  `./bin/main --stream data/stream_demo.mp` → « P block must directly
  precede the first D block », exit 1 (avant le correctif).
- **Fixture :** `stream_demo.mp` (24×16, 496 octets, 8 blocs D) remplace le
  gros échantillon Mandelbrot : la démo stream tient dans un terminal et
  montre huit redraws.
- **Portée :** toute image P8C comportant plus d'un bloc D. Le writer n'en
  crée plusieurs qu'au-delà de 65 535 octets, mais le format autorise un
  découpage arbitraire ; le parseur fichier, lui, l'accepte. Découvert par la
  passe externe ; présent depuis l'origine du mode stream.
- **Correctif (une ligne) :** appliquer le contrôle de placement uniquement
  au premier bloc D (`&& !seen_data`), puis ajouter
  `stream_demo.mp --stream` à la suite de régression.

### F16 — Erreurs d'écriture stdout ignorées → succès mensonger [Mineur]

Les fonctions d'affichage ne retournent aucun statut ; `printf`,
`putchar`, `fflush` ne sont jamais contrôlés ; `main` fixe le succès
immédiatement après l'affichage.

- **Mesuré :** `./bin/main data/A.mp >/dev/full` (écritures impossibles,
  ENOSPC) → **exit 0** dans les deux modes, sans aucun message.
- **Impact :** un script ou une chaîne de traitement qui se fie au code de
  retour croit l'image écrite alors qu'elle ne l'est pas.
- **Mitigation :** contrôler `fflush(stdout)` et `ferror(stdout)` avant de
  rendre le succès ; propager jusqu'à `main` ; test de régression avec
  `/dev/full`.

### Validation externe — nuls et faux positif

- **Nuls confirmés :** ~4 900 exécutions sous ASan/UBSan (fuzzing fichier et
  flux, détection de fuites) sans aucune erreur ; `gcc -fanalyzer` sans
  diagnostic ; injection terminal, dépassements arithmétiques et structure
  de blocs : tous rejetés proprement. Ces nuls recoupent indépendamment le
  tableau des défenses prouvées ci-dessous.
- **Faux positif documenté :** l'analyse externe a signalé un « mauvais
  chemin `bin_be.mp` » dans `tests/run_tests.sh` — vérifié faux : la ligne
  41 référence bien `data/A_be.mp`, le test est correct. Rétention de la
  trace pour mémoire : même une analyse rigoureuse peut halluciner un
  détail ; d'où la règle « vérifier chaque constat avant de l'accepter ».

---

## Constats documentés (déjà couverts, reproduction conservée)

### F2 — Amplification de sortie [Modéré]

Le même fichier que F1 imprime **22 020 100 lignes** `Commentaires = `
(~300 Mo de texte). Un affichage n'est pas un service : l'utilisateur voit le
flot et coupe (Ctrl-C). À documenter plutôt qu'à corriger.

### F8 — Ctrl-C pendant `--mpfy` [Modéré]

Le writer supprime les fichiers partiels sur ses chemins d'erreur internes,
mais pas si un signal tue le processus en plein `fwrite`. **Conséquence
atténuée :** un fichier partiel est toujours *détectablement invalide* à la
relecture (λ tronqué → rejet propre) — un faux fichier valide est impossible ;
il ne reste qu'un `.mp` corrompu qui traîne. Aucun handler de signal ; à
documenter.

### F3 — Flux sans fin [Assumé]

Un « serveur » qui n'envoie jamais la fin → boucle de dessin éternelle
(vérifié : encore vivant après 3 s, seul le timeout l'a tué). Nature du
streaming ; Ctrl-C est le recours. Décision E.1.

### F4 — Polyglotte [Assumé]

Fichier valide dans les deux endianness, images différentes selon le dialecte
(279 octets : 8×253 en LE, 8×256 en BE) → substitution d'image possible dans
un fichier à double lecture. La priorité LE tranche ; fixture
`data/polyglot_le_be.mp` + test dans la suite. Section A.1 de `decisions.md`.

### F9 — `perror("fread")` trompeur [Mineur]

Race pathologique : fichier tronqué *entre* le `fstat` et le `fread` → la
lecture échoue sans errno → message « fread: Success ». Échec propre, message
faux. À documenter.

### F10 — Laxité `strtoul` dans `--set` [Cosmétique]

`--set " 0=…"` (espace) et `--set "+0=…"` sont acceptés. Aucun impact (les
bornes 0–255 sont vérifiées après ; `-1` est rejeté par wrap-around — vérifié).
Durcissement possible : refuser tout caractère avant le chiffre.

### F11 — Énorme image valide [Observation]

20 000×20 000 NEB (50 Mo, sous le cap) → **400 Mo de sortie en 2,2 s**, une
seule passe. Linéaire, borné par le cap : même famille que F2.

### F12 — Fichier BGR : canaux permutés [Observation, format]

La même image avec R et B échangés (convention BMP) s'affiche avec les
canaux permutés, **exit 0, aucune plainte possible** : les octets sont légaux
et indétectables. C'est la limite d'ambiguïté A.4 de `decisions.md`
(« l'ordre des canaux est énoncé pour les pixels, mais un fichier BGR est
indiscernable ») — reproduction : image 3×2 RVB vs BVR, diff des sorties non
nul, aucun code d'erreur. Phrase d'oral : *la seule défense contre un dialecte
indétectable, c'est la documentation.*

### F13 — « Papier vierge » du stream P8C [Observation]

Décision E.1 : les pixels pas encore arrivés sont remplis par l'entrée 0 de
la palette. Démo avec une palette monochrome **noire** : l'image partielle
affiche des pixels noirs, pas blancs — l'« état non diffusé = page vierge »
n'est vrai que si l'entrée 0 est claire. La fin du flux rejette proprement la
quantité manquante (exit 1). Subtilité documentée, pas un bug.

---

## Défenses prouvées (à citer dans le rapport)

Chaque ligne a été attaquée réellement et a tenu :

| Attaque | Verdict mesuré |
|---|---|
| Dimensions maximales (`0xFFFFFFFF²`, 3 catégories) | Rejet AVANT toute allocation, messages précis, exit 1 |
| 63 Mo de données mal formées | RSS resté à 64 Mo : rien n'alloue avant validation complète |
| Contrainte mémoire stricte (`ulimit -v`) | `Out of memory`, exit 1 — dégradation propre |
| Bloc D avec λ = 65535 (max) | Rejet (quantité incohérente) |
| Format strings | 100 % des formats sont des littéraux |
| Injection terminal (octets ESC dans blocs C et types de bloc) | Filtrés/assainis partout — message `'?'` |
| Fichier lu pendant qu'il s'écrit | Erreur propre (`Truncated block header`), pas de corruption silencieuse |
| Indice de palette hors bornes (palette de 1, de 256) | Rejeté dans tous les cas |
| Bloc D coupant un pixel RVB en deux | Sortie IDENTIQUE au bloc entier — la concaténation §2.4 recoud |
| 26 lettres × 4 modes de génération | 104 round-trips OK + rendu bit à bit conforme à la table de la police |
| Overflow de `(w×h + 7)/8` (NEB) | Impossible : le produit maximal de deux `uint32` reste sous la limite |
| `--set -1=…` (indice négatif) | Rejeté (wrap-around → hors bornes) |
| Fichier polyglotte | Déterministe : priorité little-endian |

---

## Reproductions (pour rejouer les démos à l'oral)

Les charges vivent dans `/tmp/opencode/atk_*.mp` — régénérables en quelques
lignes de Python (le script est court : en-tête + blocs C/D vides). Démos
les plus parlantes en 30 secondes chacune :

1. **F1 :** générer 21 M blocs `C` vides + `H(1×1)` + `D(1)` → `time -v`
   → RSS 410 Mo.
2. **F6 :** `H(8×2)` + 40 blocs D vides → `--stream` → ~4 s pour 145 octets.
3. **F7 :** 500×500 NVG en 50 blocs → `--stream | wc -c` → 254 Mo.
4. **F12 :** la même image 3×2 en RVB puis en BVR → deux affichages différents,
   aucun code d'erreur.
5. **F4 :** `data/polyglot_le_be.mp` → `Hauteur = 253`, alors qu'une
   compilation big-endian-prioritaire y verrait 256.

## Décision restante (quand tu voudras trancher)

- **Corrigés** (commit 40edf79, suite 30/30) : F15 (bug P8C multi-D, test
  `stream_demo.mp --stream`), F14 (plafond de 64 Mio sur les pixels
  annoncés en stream — RSS 96 Mo → 1,25 Mo pour le PoC de 20 octets),
  F16 (échec d'écriture stdout → code d'échec, test /dev/full).
- **F1, F6, F7, F2** : corriger ou documenter dans le rapport. Regroupements
  naturels : F14+F1 se traitent ensemble si on plafonne aussi les
  commentaires ; F6+F7 ensemble (ne dormir/redessiner que pour des
  données utiles).
- Tout le reste est déjà couvert par `decisions.md` et ce registre.
