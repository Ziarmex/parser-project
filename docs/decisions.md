# Mini-PNG — Décisions de conception face aux ambiguïtés du sujet

Ce document inventorie chaque point sous-spécifié (ou ambigu) du sujet
(`assignment.txt`) et la décision d'implémentation correspondante dans `src/`,
avec sa justification. Il sert de base au rapport PDF
(`Mini-PNG-ambiguites-et-decisions.pdf`) et à la préparation de l'oral.

Méthode : le sujet est parcouru ligne par ligne ; chaque point non défini,
imprécision ou
contradiction du texte est rapproché du code ; les justifications sont classées
selon la hiérarchie ci-dessous.

---

## 0. Hiérarchie des justifications

Toutes les décisions ne reposent pas sur le même type d'autorité. Trois
niveaux :

| Niveau | Autorité | Exemples |
|---|---|---|
| **1 — Imposé par le texte** | Le sujet énonce explicitement la règle. | polarité NEB (1 = noir), catégories 0–3, structure type/λ/contenu, magic « Mini-PNG », P directement avant le premier D, n ∈ [1, 256], ordre des canaux des pixels C24 (« RVB »). |
| **2 — Détecté** | Le framework ne définit rien, mais le fichier porte l'information nécessaire : le programme identifie seul le cas et la sortie reste figée. | **endianness** (λ, largeur, hauteur) : LE essayé d'abord, BE ensuite ; priorité LE → détection déterministe (voir A.1). |
| **3 — Décision héritée ou argumentée** | Ni le texte ni le fichier ne peuvent trancher ; toute décision est défendable si elle est **auto-cohérente** (writer et parser symétriques) et **documentée** ici. | ordre des bits (héritage PNG), bourrage des lignes (argument §2.4), conventions d'affichage, CLI, politique de sécurité. |

### Principe directeur

> **Détecter quand le fichier peut nous le dire ; décider et justifier quand
> il ne peut pas.**

La détection est réservée à l'endianness : c'est le seul axe où un autre
encodeur *valide* (p. ex. inspiré du PNG, big-endian) produit des octets
différents et où le fichier porte l'information nécessaire (les nombres sont
validés structurellement). Toute autre tolérance (bourrage, canaux) relève de
la spéculation : elle a été envisagée puis écartée pour ne pas sur-compliquer
le projet — la décision documentée est la réponse attendue.

### Statut de l'échantillon A.mp

Consigne du professeur : A.mp n'est qu'un exemple parmi d'autres ; le corpus
de samples n'est plus une autorité sur le standard, seulement un cas
particulier. Conséquences :

- l'endianness ne peut plus être « fixée par l'échantillon » → elle est
  **détectée** (A.1) ;
- l'ordre des bits, indétectable, est résolu par **héritage du standard
  parent** : le sujet définit lui-même Mini-PNG comme « une version simplifiée
  du format d'images standard PNG » (§1.1) et renvoie à la RFC 2083 ;
- A.mp garde un rôle : **test de conformité** (§2.5, Q1, Q4 et Q6 fixent sa
  sortie attendue), et dialecte par défaut essayé en premier.

---

## A. Encodage binaire des champs

### A.1 Endianness des champs multi-octets — **non défini → détecté** *(niveau 2)*

Le sujet dit que λ fait « 2 octets » et que largeur/hauteur font « 4 octets »,
mais jamais dans quel ordre.

- **Décision :** le parser accepte **les deux dialectes**. `mpng_parse()`
  valide d'abord en little-endian (dialecte des samples, natif x86/ARM) ; si
  la structure échoue, il réessaie en big-endian ; si les deux échouent, le
  fichier est corrompu et l'erreur du dialecte LE est rapportée. Le mode
  stream décide au premier bloc (le H, obligatoirement en premier — voir
  B.1). Le writer reste en LE : le round-trip est garanti par la détection.
- **Propriété réelle (corrigée après relecture indépendante) :** le λ du
  bloc H doit valoir exactement 9, ce qui rend **chaque bloc H
  individuellement** dialecte-unique (`09 00` en LE, `00 09` en BE ; une
  écriture « palindromique » `09 09` se lit 2313 dans les deux). Ce
  raisonnement **ne s'étend pas au fichier entier** : deux dialectes lisent
  des λ différents et avancent donc à des vitesses différentes — un fichier
  construit à la main peut satisfaire *les deux parcours complets* avec des
  images différentes (fixture `data/polyglot_le_be.mp`, 279 octets :
  « Hauteur = 253 » en LE, « Hauteur = 256 » en BE — prouvé par compilation
  inversée jetable). La règle de **priorité LE d'abord** rend la détection
  déterministe en toute circonstance : aucun départage arbitraire, et un tel
  « polyglotte » relève de la construction délibérée, pas d'un encodeur
  réel.
- **Preuve :** `data/A_be.mp` (A.mp ré-encodé en BE) produit exactement la
  même sortie que `data/A.mp` — vérifié par diff dans la suite de régression
  (`make test`).
- **Ce que l'endianness ne touche pas :** commentaires, pixels et palettes
  sont des suites d'octets sans ordre ; seule la lecture des nombres change.
- **Portabilité :** les lecteurs (`read_u16`/`read_u32`) assemblent les
  valeurs octet par octet — le même exécutable donne des résultats identiques
  sur toute architecture hôte (x86_64, ARM, hôtes big-endian).
- **Avertissement de formulation pour l'oral :** dire « le programme lit les
  fichiers LE *et* BE et tourne sur toute endianness hôte » — et non « le
  format est en little-endian », qui n'est plus vrai depuis la détection.

### A.2 Ordre des bits dans un octet NEB — **non défini, indétectable → hérité** *(niveau 3)*

« chaque pixel doit être codé sur un bit » — mais MSB ou LSB en premier ?

- **Décision :** MSB en premier (`bit = 7 - bit_index % 8`).
- **Pourquoi l'héritage plutôt qu'un choix arbitraire :** deux fichiers aux
  octets identiques rendent deux images différentes selon la convention, et
  *rien dans le format* ne dit laquelle — indécidable par construction. Le
  sujet définit Mini-PNG comme une version simplifiée du **PNG** et cite la
  **RFC 2083** (§1.1) : PNG est MSB-first, donc Mini-PNG hérite. Ce choix
  reste compatible avec le test de conformité A.mp.

### A.3 Bourrage des lignes NEB — **non défini, indécidable sur le corpus → décision argumentée** *(niveau 3)*

Chaque ligne est-elle alignée sur un octet, ou toute l'image est-elle un flux
de bits continu ? Aucun sample ne peut trancher : toutes les images NEB du
corpus (A, L, Z : largeur 8 ; damier : 64) ont une largeur multiple de 8.

- **Décision :** flux de bits continu — `expected = (w*h + 7) / 8`, index de
  bit `y*largeur + x`.
- **Pourquoi :** argument textuel — §2.4 : les contenus des blocs D « doivent
  être **concaténés** pour obtenir un bitmap de l'image ». Un padding par
  ligne rendrait les frontières dépendantes de la largeur et casserait la
  concaténation pure entre blocs D découpés n'importe où. (PNG aligne ses
  lignes pour des raisons de filtrage que Mini-PNG n'a pas.)
- **Détection envisagée et écartée :** la quantité de données (Q3) pourrait
  discriminer les deux conventions ; c'était l'option « multi-dialectes
  complète », rejetée pour ne pas sur-compliquer le projet — un encodeur
  alignant ses lignes est un BMP-isme qu'aucun encodeur du cours n'écrira.

### A.4 Ordre des canaux — **texte (pixels C24), cohérence interne (palette)**

- **Pixels C24 :** « 3 octets représentant les trois composantes **RVB**
  (Rouge, Vert, Bleu) » — l'énumération du texte fixe l'ordre de stockage
  *(niveau 1)*. Le dialecte BGR (celui de BMP) est rejeté : contredit par le
  texte et par le PNG parent.
- **Entrées de palette P8C :** la table 3.1 dit seulement « Couleurs 24-bits »
  sans énumérer les canaux — un mutisme un cran au-dessus. **Décision :
  cohérence interne** — les entrées suivent la même convention RVB que les
  pixels C24 du même standard, confirmé par PNG (RGB) *(niveau 3)*. Deux
  niveaux d'absence de définition différents dans un même format : un point
  d'analyse pour
  le rapport.
- **Alignement des lignes C24 (padding à 4 octets à la BMP) :** envisagé,
  écarté — même argument de concaténation (§2.4) ; aucune détection.

---

## B. Règles au niveau bloc

### B.1 Ordre des blocs — **ambigu → permissif côté fichier, resserré côté stream**

La section 2.1 *liste* « un bloc H, zéro, un ou plusieurs C, un ou plusieurs
D » ; est-ce un ordre ou des cardinalités ?

- **Décision (parser fichier) :** permissif — tout ordre est accepté, à
  condition d'avoir exactement un H, au moins un D, et (pour P8C) un P
  directement avant le premier D. La liste de §2.1 est lue comme des
  **cardinalités** (un H, ≥ 1 D, autant de C), pas des positions. Un H « au
  milieu », des C entre les D : légaux (`data/comment_before_header.mp` en
  est la fixture de test).
- **Décision (mode stream) :** **resserrage assumé** — le premier bloc doit
  être le H. Raison d'être : un flux ne peut rien afficher sans dimensions,
  et l'endianness (depuis A.1) ne peut être décidée qu'au H : un bloc C
  antérieur aurait son λ illisible. Le message d'erreur est explicite
  (« H block must be the first block »). L'asymétrie fichier/stream est
  documentée : un parser mémoire peut se permettre de re-parcourir, un flux
  non.

### B.2 Plusieurs blocs H — **non défini → rejet** *(niveau 3)*

- **Décision :** rejet (`MPNG_ERR_DUPLICATE_HEADER`). Deux en-têtes = deux
  jeux de dimensions contradictoires ; en accepter un silencieusement
  reviendrait à deviner.

### B.3 Le H doit-il faire exactement 9 octets ? — **non défini → rejet strict** *(niveau 3)*

- **Décision :** λ = 9 exactement (`MPNG_ERR_HEADER_LEN`), code distinct de
  « H trop court ». Des octets non définis dans l'en-tête sont un trou de
  spécification ; rejeter est la lecture sûre.

### B.4 Blocs vides (λ = 0) — **non défini → autorisés** *(niveau 3)*

- **Décision :** autorisés. Un D vide contribue 0 octet et est sauté ; le
  writer émet même un D vide quand il n'y a aucune donnée pixel, pour
  garantir le « au moins un D ». Rien dans le format n'interdit λ = 0.

### B.5 Octets orphelins après le dernier bloc — **non défini → rejet** *(niveau 3)*

- **Décision :** rejet (`MPNG_ERR_TRAILING_BYTES`). L'invariant « chaque
  octet du fichier est expliqué » prévaut sur l'ignorance silencieuse.

### B.6 Le sujet se contredit sur P8C — **erreur réelle dans le sujet** *(à mettre en avant dans le rapport)*

La section 2.2 définit `2 : C24 ; 3 : P8C`, mais la section 3.5.1 parle du
bloc P « lorsque le mode de l'image vaut **2** ("P8C") ».

- **Décision :** suivre le tableau des catégories (`3 = P8C`). La table du
  bloc H est la définition structurante ; Q11/Q12 rattachent sans ambiguïté
  la palette à la catégorie 256 couleurs. Signaler cette contradiction dans
  le rapport, c'est précisément « analyser et évaluer le standard, ses
  faiblesses ».

### B.7 Bloc P sur une image non-P8C / plusieurs blocs P — **non défini → rejet** *(niveau 3)*

- **Décision :** rejet dans les deux cas. Une palette qu'aucun indice ne
  référence est une donnée sans sens ; la fusion de plusieurs palettes aurait
  une sémantique inventée. Une image, une palette.

### B.8 Indice de palette ≥ n dans les données — **non défini → rejet du fichier** *(niveau 3)*

- **Décision :** rejet complet (`MPNG_ERR_PALETTE_INDEX`), après validation de
  chaque indice, dans les deux parsers. Décision de *sûreté mémoire* : un
  indice hors bornes lirait au-delà du tampon. Q11 prévient d'ailleurs
  « attention à bien vérifier les blocs… ».

### B.9 Largeur/hauteur nulles — **non défini → acceptées, dégénérées** *(niveau 3)*

- **Décision :** acceptées (0 octet de pixel attendu, bloc D vide, affichage
  immédiat si largeur nulle). Fixture : `data/degenerate_0x0.mp`. L'arithmétique
  du format les gère naturellement ; rejeter ajouterait une règle que le sujet
  ne contient pas.

### B.10 Commentaires accentués — **« affichables » non défini pour les accents → ASCII seul** *(niveau 3, découvert à la relecture)*

Le sujet dit que le bloc C contient « une chaine de caractères affichables »,
sans définir « affichable ». Un é en UTF-8 (0xC3 0xA9) est affichable dans un
terminal moderne, mais pas en ASCII.

- **Décision :** ASCII imprimable strict, 0x20–0x7E ; tout autre octet est
  rejeté (`MPNG_ERR_COMMENT_CHARS`).
- **Pourquoi :** les octets bruts des commentaires vont au terminal — un octet
  ESC serait une **injection de terminal** ; la lecture stricte est la
  défense. Coût assumé et documenté : pas d'accents dans les commentaires
  (les échantillons du corpus sont tous en ASCII : « La lettre A »).
  Alternative rejetée : accepter l'UTF-8 imposerait de blanchir aussi les
  séquences de contrôle multi-octets, pour un bénéfice nul sur le corpus.

### B.11 Un bloc D peut couper un pixel — **implicite → légal par concaténation** *(niveau 3, découvert à la relecture)*

Rien n'impose qu'un bloc D se termine sur une frontière de pixel : en C24, un
bloc peut s'arrêter entre les composantes R et V d'un pixel ; en NEB, en plein
milieu d'un octet.

- **Décision :** légal. §2.4 impose la concaténation des contenus D en un
  unique bitmap ; les frontières de blocs sont du découpage de transport, pas
  de la structure de l'image. La vérification de quantité (Q3) porte sur le
  total, jamais sur chaque bloc — c'est ce qui rend ce cas sûr.

---

## C. Conventions d'affichage *(niveau 3)*

### C.1 Plusieurs blocs C — **non défini**

- **Décision :** une ligne `Commentaires = …` par bloc, dans l'ordre du
  fichier. Le sujet permet « zéro, un ou plusieurs » blocs C ; une ligne par
  bloc préserve l'ordre et ne perd rien.

### C.2 Aucun bloc C — **non défini**

- **Décision :** aucune ligne `Commentaires` (plutôt qu'un `Commentaires =`
  vide) — ne pas rapporter une information absente du fichier.

### C.3 Détails du rendu ANSI — **sous-défini**

Q8/Q10 disent « utilisez les séquences ANSI » mais pas *comment*.

- **Décisions :** couleur de fond (`ESC[48;2;R;G;Bm`), deux espaces par pixel
  (cellules de terminal ≈ 2:1 → pixels quasi carrés), reset `ESC[0m` en fin
  de ligne et en sortie anticipée (pas de couleur qui déborde sur l'invite).

### C.4 Pixels blancs en fin de ligne NEB — **implicite**

- **Décision :** afficher la ligne sur toute sa largeur (`"  XXXX  "`) : une
  grille de largeur fixe se rend fidèlement ; le PDF du sujet ne peut pas
  montrer les espaces finaux de toute façon.

---

## D. Conventions de la ligne de commande *(niveau 3)*

### D.1 Noms des sorties `--mpfy` en NVG/C24/P8C — **non défini**

Q6 définit `A → A.mp`, mais Q8/Q10/Q11 ne nomment jamais les autres sorties.

- **Décision :** `<LETTRE>.mp`, `<LETTRE>_nvg.mp`, `<LETTRE>_c24.mp`,
  `<LETTRE>_p8c.mp`, commentaire `« La lettre X »` — prolonge systématiquement
  le seul exemple concret du sujet.

### D.2 Syntaxe de la redéfinition de palette (Q12) — **totalement non défini**

- **Décision :** `--set <index>=<r>,<g>,<b>`, répétable ; un indice absent de
  la palette est une erreur — la redéfinition ne doit pas réintroduire le
  bug que `MPNG_ERR_PALETTE_INDEX` prévient.

### D.3 « Un code d'erreur répertorié » — **vague**

- **Décision :** code de retour non nul (`EXIT_FAILURE`) + message spécifique
  sur stderr ; en interne, chaque mode d'échec a sa valeur cataloguée
  (`enum mpng_status`, 20 codes) détaillée via `struct mpng_diag`. Le contrat
  de §1.1 (« code de retour non-nul et message explicite ») est exactement
  satisfait ; l'enum est le « répertoire ».

### D.4 Design de la police A–Z — **non défini, partiellement contraint**

- **Décision :** police 8×10 dessinée à la main ; le 'A' est calé sur
  l'échantillon (les tests de conformité Q1/Q4/Q6 l'exigent), le style des 25
  autres lettres est de niveau 3 (cohérence de style, même épaisseur de
  trait). Le seul endroit où le « goût » entre dans le format — à assumer à
  l'oral.

---

## E. Q13 — la sérialisation, la question la plus ouverte *(niveau 3)*

### E.1 « Expliquer et implémenter une méthode permettant de sérialiser » — **aucune méthode prescrite**

- **Décision :** affichage **progressif d'un flux incrémental** —
  `--stream <fichier|->` lit bloc par bloc (stdin accepté), redessine après
  chaque bloc D, simule la latence réseau, réaffiche cumulativement.
- **Pourquoi cette interprétation :** le paragraphe de motivation parle de
  bande passante et d'arrivée partielle (« donner d'abord une image floue ou
  incomplète et de l'affiner petit-à-petit ») ; le format découpe déjà ses
  données en plusieurs blocs D — *le fichier est sa propre sérialisation*,
  aucun changement de format n'est nécessaire. Testable avec un vrai tuyau
  lent : `cat image.mp | pv -L 1k | ./main --stream -`.
- **Sous-décisions :** pixels non arrivés → NVG/C24 blanc (0xff), NEB bits
  blancs, P8C entrée 0 (« page vierge », pas du noir) ; commentaires validés
  mais non affichés ; re-rendu final par `ESC[H ESC[2J`.
- **Interaction avec A.1/B.1 :** le stream décide l'endianness au H, donc le H
  doit être le premier bloc du flux (resserrage B.1).

---

## F. Trous de sécurité que le sujet n'énonce pas *(niveau 3, exigé par la règle I de §1.1)*

| Trou dans le sujet | Décision | Pourquoi |
|---|---|---|
| Taille maximale d'une entrée | plafond de 64 Mio dans `load_file` | tout charger en mémoire sans plafond = épuisement de la RAM |
| Le « fichier » est un répertoire / un fifo | `fstat` + `S_ISREG` uniquement | `fopen` réussit sur un répertoire ; `ftell` ment ensuite |
| Qu'est-ce qu'un caractère « affichable » en bloc C | 0x20–0x7E, imposé | injection de terminal (voir B.10) |
| Octets non fiables dans les *messages d'erreur* | `safe_block_type()` assainit | même classe d'injection, via le `fprintf` d'un type de bloc |
| Sémantique de `malloc(0)` | allouer 1 octet à la place | `malloc(0)` peut renvoyer NULL et ressembler à un OOM |
| Écrasement de fichiers existants / liens symboliques | `fopen(..., "wbx")` création exclusive | bloque un lien symbolique planté `A.mp → /etc/...` |
| Sortie à moitié écrite en cas d'échec | `remove()` du fichier partiel | ne jamais laisser un fichier corrompu qui semble valide |
| Épuisement mémoire pendant un parse multi-dialecte | validation complète avant toute allocation ; réessai BE sur struct remise à zéro | un échec de détection ne laisse jamais de tampon à moitié rempli |

---

## G. Posture face à l'ambiguïté

Un fichier venu d'un « autre dialecte » numérique (big-endian) est lu
correctement : sortie identique. Un fichier dont *aucun* dialecte ne valide la
structure est rejeté avec l'erreur du dialecte LE — jamais rendu illisible,
jamais un crash. *Fail loudly plutôt que render garbage* : une seule forme
acceptée par point ambigu, tout écart est explicite.

---

## Tableau récapitulatif

| # | Ambiguïté | Niveau | Décision | Fondement |
|---|---|---|---|---|
| A.1 | Endianness des champs | **2 — détecté** | LE essayé, BE ensuite ; priorité LE = déterminisme | λ du H = 9 rend chaque H dialecte-unique ; polyglotte documenté ; preuve A_be.mp |
| A.2 | Ordre des bits NEB | 3 — hérité | MSB en premier | PNG/RFC 2083 (cité par le sujet §1.1) ; indétectable |
| A.3 | Bourrage des lignes NEB | 3 — argumenté | flux continu | §2.4 « concaténés » ; indécidable sur tout le corpus |
| A.4 | Canaux C24 / palette | 1 / 3 | RVB / RVB par cohérence interne | texte énumère RVB (pixels) ; palette : double héritage |
| B.1 | Ordre des blocs | 3 | permissif (fichier) ; H-premier (stream) | §2.1 = cardinalités ; un flux doit connaître son en-tête et son endianness avant tout |
| B.2 | Plusieurs H | 3 | rejet | deux en-têtes = contradiction |
| B.3 | Longueur du H | 3 | exactement 9 | pas d'octets non définis |
| B.4 | Blocs λ = 0 | 3 | autorisés | non interdit |
| B.5 | Octets finaux orphelins | 3 | rejet | chaque octet est expliqué |
| B.6 | « mode vaut 2 » pour P8C | — | suivre la table : 3 = P8C | le sujet se contredit |
| B.7 | P hors P8C / plusieurs P | 3 | rejet | donnée sans sens / sémantique de fusion non définissable |
| B.8 | Indice de palette ≥ n | 3 | rejet du fichier | sûreté mémoire |
| B.9 | Images 0×0 | 3 | acceptées, dégénérées | aucune règle contre |
| B.10 | Commentaires accentués | 3 | ASCII 0x20–0x7E seul | injection de terminal ; coût assumé documenté |
| B.11 | Bloc D coupant un pixel | 3 | légal | concaténation §2.4 ; contrôle sur le total |
| C.1–C.4 | Affichage | 3 | un commentaire par bloc, ANSI fond + 2 espaces + reset, lignes pleine largeur | fidélité + hygiène du terminal |
| D.1–D.3 | CLI / noms / codes | 3 | suffixes `_nvg/_c24/_p8c`, `--set i=r,g,b`, EXIT_FAILURE + enum cataloguée | prolonge le seul exemple du sujet |
| D.4 | Glyphes A–Z | 2 (A) / 3 (autres) | police 8×10, 'A' calé sur l'échantillon | conformité ; style cohérent |
| E.1 | Méthode Q13 | 3 | streaming progressif par blocs D, stdin, remplissage par défaut | motivation « bande passante » ; zéro changement de format |
| F | Trous de sécurité | 3 | plafonds, S_ISREG, ASCII seul, `"wbx"`, nettoyage | règle I de §1.1 |

---

## Vérification

- `make test` → construit puis exécute la suite : échantillons lisibles,
  sortie identique LE/BE, 104 allers-retours A–Z (NEB/NVG/C24/P8C),
  redéfinition de palette (`--set`), cas d'erreur générés (16 codes
  atteignables), rejets, mode stream. (Le nombre total de tests suit le
  contenu de `data/` et les cas générés : aucun compte n'est codé en dur
  ici.)
- Portabilité : matrice et preuves détaillées dans
  [`docs/portabilite.md`](portabilite.md) — suite complète sur x86_64,
  32 bits, ARM32/ARM64 petit et gros-boutistes, s390x gros-boutiste ;
  compilation/édition de liens macOS et FreeBSD ; Windows partiel
  (lecteur, affichage, stream et `--set` fonctionnent, `--mpfy` est bloqué
  par `fopen("wbx")` sur MinGW) ; proxy RHEL 9 via glibc 2.34. Les limites
  sont explicites : QEMU, pas de machine ARM physique, pas de runtime
  macOS/FreeBSD, pas de RHEL 9 réel.
- Fixtures dédiées : `A_be.mp` (détection), `comment_before_header.mp`
  (asymétrie fichier/stream), `degenerate_0x0.mp` (cas dégénéré),
  `polyglot_le_be.mp` (fichier satisfaisant les deux dialectes : la priorité
  LE tranche), `stream_demo.mp` (P8C 24×16, 8 blocs D : démo stream),
  `esc_block_stream.mp` (assainissement des messages d'erreur).

## Phrase clé pour l'oral

> « Le texte sous-détermine le format. Quand le fichier peut me dire son
> dialecte, je le détecte ; quand il ne le peut pas, je prends une décision,
> je l'hérite du standard parent ou je l'argumente, et je la documente —
> chaque décision documentée est ma réponse à une faiblesse du standard. »

Trois points à mettre en avant pendant la soutenance :

1. **B.6** — la contradiction du sujet sur la catégorie 2 : preuve d'une
   lecture critique du standard.
2. **A.1** — la détection d'endianness et sa propriété réelle : le λ du H
   rend chaque bloc H dialecte-unique ; un fichier « polyglotte » construit
   à la main peut pourtant satisfaire les deux parcours — la priorité LE
   rend la détection déterministe, et le polyglotte documenté
   (`data/polyglot_le_be.mp`) montre que la limite a été trouvée et maîtrisée ;
   le mode stream montre pourquoi un flux doit exiger le H en premier.
3. **B.10/B.11** — les ambiguïtés découvertes à la relecture (accents,
   frontières de blocs) : preuve que l'analyse a été menée jusqu'au bout.
