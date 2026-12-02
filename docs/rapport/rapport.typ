// Mini-PNG — rapport de projet, version Typst.
// Compilation : typst compile --root . docs/rapport/rapport.typ Mini-PNG-rapport.pdf

#set document(
  title: "Parser d'images Mini-PNG",
  author: "Bouraoui Ziad Rafik",
  keywords: ("Mini-PNG", "C", "sécurité", "parser", "portabilité"),
)

#let ink = rgb("#1D2A36")
#let accent = rgb("#B35C3A")
#let teal = rgb("#2F6F6A")
#let soft = rgb("#F4E8DF")
#let paper = rgb("#FBF8F2")
#let rule = rgb("#D8D0C2")
#let muted = rgb("#6E747B")
#let pale = rgb("#FAF6EF")

#set page(
  paper: "a4",
  margin: (x: 2.1cm, y: 2.0cm),
  header: context {
    if counter(page).get().first() > 2 [
      #set text(size: 7.8pt, fill: muted)
      #grid(
        columns: (1fr, auto),
        [MINI-PNG · ANALYSE ET DÉCISIONS],
        [Bouraoui Ziad Rafik],
      )
      #v(-4pt)
      #line(length: 100%, stroke: 0.4pt + rule)
    ]
  },
  footer: context {
    if counter(page).get().first() > 1 [
      #align(center)[
        #text(size: 8pt, fill: muted)[#counter(page).display() / #counter(page).final().first()]
      ]
    ]
  },
)

#set text(
  font: "Libertinus Serif",
  size: 10.9pt,
  fill: ink,
  lang: "fr",
  hyphenate: true,
)
#set par(justify: true, leading: 0.70em, spacing: 1.0em)
#show raw: set text(font: "DejaVu Sans Mono", size: 8.7pt, fill: ink)
#show link: set text(fill: teal)

#let section(num, title) = block(
  above: 1.25em,
  below: 0.55em,
  breakable: false,
)[
  #heading(level: 1, outlined: true)[
    #text(size: 8.2pt, weight: "bold", fill: accent, tracking: 0.12em)[#num]
    #h(0.55em)
    #text(size: 17.5pt, weight: "bold", fill: ink)[#title]
  ]
  #v(-3pt)
  #line(length: 100%, stroke: 0.7pt + accent)
]

#let subsection(num, title) = block(
  above: 0.9em,
  below: 0.25em,
  breakable: false,
)[
  #heading(level: 2, outlined: true)[
    #text(size: 9pt, weight: "bold", fill: accent)[#num]
    #h(0.45em)
    #text(size: 12pt, weight: "bold", fill: ink)[#title]
  ]
]

#let subsubsection(title) = block(
  above: 0.65em,
  below: 0.2em,
  breakable: false,
)[
  #heading(level: 3, outlined: true)[
    #text(size: 10.4pt, weight: "bold", fill: ink)[#title]
  ]
]

#let callout(body) = block(
  width: 100%,
  fill: soft,
  inset: (x: 11pt, y: 9pt),
  radius: 2pt,
  stroke: (left: 3pt + accent),
)[#body]

#let note(body) = block(
  width: 100%,
  fill: pale,
  inset: (x: 10pt, y: 8pt),
  radius: 2pt,
  stroke: 0.4pt + rule,
)[#body]

#let stat(num, label) = [
  #text(size: 23pt, weight: "bold", fill: accent)[#num]
  #v(1pt)
  #text(size: 8pt, fill: muted)[#label]
]

#let th(body) = table.cell(fill: soft)[#text(weight: "bold", size: 8.6pt)[#body]]
#let cell(body) = table.cell(inset: (x: 5pt, y: 4pt))[#body]

// ── Page de couverture ────────────────────────────────────────────────
#page(
  background: rect(fill: ink, width: 100%, height: 100%),
  header: none,
  footer: none,
  margin: (x: 2.4cm, y: 2.1cm),
)[
  #set text(fill: paper)
  #set par(justify: false)

  #v(1.1cm)
  #text(size: 8pt, tracking: 0.2em, fill: accent)[LANGAGE C ET SÉCURITÉ · RAPPORT DE PROJET]

  #v(2.1cm)
  #text(size: 42pt, weight: "bold")[
    Parser d'images\ Mini-PNG
  ]

  #v(0.55cm)
  #text(size: 14pt, fill: rgb("#D8D1C5"))[
    Analyse d'un standard incomplet,\ décisions de conception\ et vérification
  ]

  #v(1.2cm)
  #line(length: 5.2cm, stroke: 1.1pt + accent)

  #v(1.2cm)
  #text(size: 9.5pt, fill: rgb("#C9C2B6"))[
    Lecture, affichage, génération et sérialisation\ noir et blanc · niveaux de gris · couleurs 24 bits · palette 256 couleurs
  ]

  #v(1fr)
  #grid(
    columns: (1fr, auto),
    align: (left + bottom, right + bottom),
    [Bouraoui Ziad Rafik],
    [Décembre 2026],
  )
  #v(4pt)
  #line(length: 100%, stroke: 0.4pt + rgb("#4A5560"))
]

// ── Sommaire et chiffres clés ─────────────────────────────────────────
#page(header: none)[
  #text(size: 8pt, weight: "bold", fill: accent, tracking: 0.12em)[SOMMAIRE]
  #v(0.25cm)
  #outline(title: none, depth: 2, indent: 1.15em)
  #v(0.7cm)
  #line(length: 100%, stroke: 0.4pt + rule)
  #v(0.45cm)
  #text(size: 8pt, weight: "bold", fill: accent, tracking: 0.12em)[LE PROJET EN CHIFFRES]
  #v(0.25cm)
  #grid(
    columns: (1fr, 1fr, 1fr, 1fr),
    gutter: 10pt,
    stat([13], [questions couvertes]),
    stat([32], [décisions documentées]),
    stat([53], [tests sur copie propre]),
    stat([0], [corruption mémoire]),
  )
  #v(0.45cm)
  #note[
    *Résumé.* Un parser Mini-PNG sûr, testé et documenté : lecture des quatre
    catégories de pixels, affichage terminal, génération de lettres, palette
    redéfinissable et affichage progressif d'un flux. Le format laisse de
    nombreuses zones ouvertes ; chacune est classée, décidée et vérifiée.
  ]
]

#pagebreak()

// ── 1. Introduction ──────────────────────────────────────────────────
#section("1", "Introduction et contexte")

L'objectif du projet est un parser (analyseur syntaxique) d'images *Mini-PNG*,
une version simplifiée du format standard PNG. Le programme forme un exécutable
unique prenant un fichier en argument et couvre cinq fonctionnalités : lecture
et affichage d'images noir et blanc ; affichage et génération ; niveaux de gris ;
couleurs 24 bits ; palette 256 couleurs. Une fonctionnalité avancée ajoute la
sérialisation progressive, c'est-à-dire l'affichage d'un flux qui arrive par
morceaux. Les questions Q1 à Q13 du sujet correspondent à ces capacités ; toutes
sont implémentées.

Le sujet impose trois règles transverses : concevoir en respectant les principes
de sécurité, de sûreté et de correction — et le prouver ; pouvoir justifier
chaque choix d'implémentation ; rendre la compilation, les vérifications et les
tests reproductibles. Ce rapport est organisé autour d'elles : la section 2
analyse le « standard » et ses faiblesses, la section 3 justifie
l'implémentation, la section 4 documente la sécurité et l'audit, les sections 5
et 6 décrivent le comportement et la reproductibilité.

#callout[
  *La thèse du rapport.* Le texte sous-détermine le format. Quand le fichier
  peut nous dire son dialecte, on le détecte ; quand il ne le peut pas, on
  décide, on hérite du standard parent ou on argumente — et on documente.
]

// ── 2. Analyse du format ─────────────────────────────────────────────
#section("2", "Analyse du format Mini-PNG")

#subsection("2.1", "Description du format")

Un fichier Mini-PNG commence par le marqueur *« Mini-PNG »* (8 octets), suivi
de blocs. Chaque bloc est formé d'un type (1 octet), d'une longueur λ (2 octets)
puis d'un contenu de λ octets.

#figure(
  block(
    width: 100%,
    fill: pale,
    inset: 10pt,
    radius: 3pt,
    stroke: 0.5pt + rule,
  )[
    #set text(size: 8pt, fill: muted)
    #grid(
      columns: (1.2fr, 1fr, 1fr, 1fr, 1.8fr),
      column-gutter: 4pt,
      [#box(fill: ink, inset: 7pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8pt)
        *Mini-PNG* #text(size: 7pt)[8 octets]
      ]],
      [#box(fill: accent, inset: 7pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8pt)
        *H* · dimensions
      ]],
      [#box(fill: teal, inset: 7pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8pt)
        *C* · commentaire
      ]],
      [#box(fill: rgb("#7C6A9A"), inset: 7pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8pt)
        *P* · palette
      ]],
      [#box(fill: rgb("#4F6B58"), inset: 7pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8pt)
        *D* · pixels (un ou plusieurs)
      ]],
    )
    #v(8pt)
    #grid(
      columns: (auto, 1fr, auto, 1fr),
      column-gutter: 5pt,
      align: horizon,
      [#box(stroke: 0.5pt + rule, inset: 4pt)[*Type* #text(size: 7pt)[1 octet]]],
      [#text(size: 7pt)[ ]],
      [#box(stroke: 0.5pt + rule, inset: 4pt)[*λ* #text(size: 7pt)[2 octets]]],
      [#box(stroke: 0.5pt + rule, inset: 4pt)[*Contenu* #text(size: 7pt)[λ octets]]],
    )
  ],
  caption: [Structure d'un fichier : le marqueur, puis les blocs H/C/P/D. Le bloc P n'existe que pour la catégorie 3 et précède directement le premier D.],
)

Le bloc *H* contient la largeur (4 octets), la hauteur (4 octets) et la
catégorie (1 octet) : 0 noir et blanc, 1 niveaux de gris, 2 couleurs 24 bits,
3 palette 256 couleurs. Le bloc *C* contient une chaîne de caractères
« affichables ». Le bloc *D* contient les pixels ; les contenus de tous les
blocs D doivent être *concaténés* pour obtenir le bitmap. Le bloc *P* contient
n couleurs 24 bits, avec n entre 1 et 256, et se place directement avant le
premier bloc D pour la catégorie 3.

#subsection("2.2", "Les zones non définies du standard")

Une lecture critique du sujet révèle que le format laisse ouverts de nombreux
points d'encodage. Aucun échantillon ne peut tenir lieu de définition : le
fichier d'exemple n'est qu'un cas parmi d'autres.

#table(
  columns: (1.1fr, 2fr),
  fill: (x, y) => if y == 0 { soft } else if calc.even(y) { pale } else { white },
  stroke: (x, y) => if y == 0 { (bottom: 1pt + accent) } else { (bottom: 0.3pt + rule) },
  inset: (x: 5pt, y: 4pt),
  table.header([*Point laissé ouvert*], [*Cas possibles*]),
  [Ordre des octets des nombres (λ, largeur, hauteur)], [little-endian ou big-endian],
  [Ordre des bits dans un octet noir et blanc], [poids fort ou poids faible d'abord],
  [Bourrage des lignes noir et blanc], [flux de bits continu ou lignes alignées sur des octets],
  [Ordre des canaux des entrées de palette], [le sujet énumère les composantes pour les pixels mais pas pour la palette],
  [Ordre des blocs], [la liste du sujet (« un H, des C, un ou plusieurs D ») est-elle un ordre ou des quantités ?],
  [« Caractères affichables »], [non défini pour les accents (octets supérieurs ou égaux à 0x80)],
)

Le sujet se contredit même une fois : la section qui définit les catégories
associe 2 aux couleurs 24 bits et 3 à la palette, tandis que la section qui
introduit la palette parle du « mode 2 ». Nous suivons le tableau des
catégories, définition structurante utilisée par toutes les autres questions —
et nous signalons la contradiction, puisqu'analyser le standard et ses
faiblesses est précisément la demande.

#subsection("2.3", "La hiérarchie des justifications")

Face à chaque zone non définie, les décisions se classent en trois niveaux
d'autorité.

#table(
  columns: (0.8fr, 1.1fr, 2.4fr),
  fill: (x, y) => if y == 0 { soft } else if calc.even(y) { pale } else { white },
  stroke: (x, y) => if y == 0 { (bottom: 1pt + accent) } else { (bottom: 0.3pt + rule) },
  inset: (x: 5pt, y: 4pt),
  table.header([*Niveau*], [*Autorité*], [*Points*]),
  [*1*], [le texte tranche], [8 : marqueur, structure des blocs, catégories, polarités, composantes des pixels, placement et taille de la palette],
  [*2*], [le fichier peut nous le dire], [*1* : l'ordre des octets],
  [*3*], [ni l'un ni l'autre], [≈ 32 : ordre des bits, bourrage, palette, politique de blocs, affichage, ligne de commande, huit mesures de sécurité…],
)

#subsection("2.4", "Le principe directeur : détecter ou décider")

#callout[
  #text(size: 11.5pt, style: "italic")[
    « Détecter quand le fichier peut nous le dire ; décider et justifier quand
    il ne peut pas. »
  ]
]

La détection est réservée au seul point où l'information existe dans le
fichier : l'ordre des octets (section 3.3). Partout ailleurs, la décision
unique documentée est la réponse. Deux points sont même *indétectables par
construction* : l'ordre des bits — deux fichiers aux octets identiques rendent
deux images différentes, rien dans le format ne les distingue — et l'ordre des
canaux : un fichier aux canaux permutés, comme l'écrit le format BMP, s'affiche
sans aucune erreur possible. Pour l'ordre des bits, nous héritons de la règle
du standard parent : le sujet définit Mini-PNG comme une version simplifiée du
PNG et renvoie à la RFC 2083 ; le PNG range les pixels en commençant par le bit
de poids fort. C'est le choix le plus logique disponible, et nous l'assumons.

// ── 3. Implémentation ───────────────────────────────────────────────
#section("3", "Choix d'implémentation")

#subsection("3.1", "Architecture")

Six modules, chacun une responsabilité : le cœur (analyse des octets, sans
entrée/sortie ni affichage — donc testable sur n'importe quels octets),
l'affichage terminal, l'écriture de fichiers, la police de génération, le mode
progressif, et le module principal qui aiguille les modes et charge les
fichiers. Le module principal seul effectue les entrées/sorties de fichiers ;
aucune logique de format ne s'y trouve.

#figure(
  block(
    width: 100%,
    fill: pale,
    inset: 10pt,
    radius: 3pt,
    stroke: 0.5pt + rule,
  )[
    #grid(
      columns: (1fr, auto, 1fr, auto, 1fr),
      column-gutter: 6pt,
      align: center + horizon,
      [#box(fill: ink, inset: 8pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8.5pt)
        *main.c*\ #text(size: 7pt)[aiguillage]
      ]],
      [#text(size: 15pt, fill: accent)[→]],
      [#box(fill: accent, inset: 8pt, radius: 2pt, width: 100%)[
        #set text(fill: paper, size: 8.5pt)
        *parser.c*\ #text(size: 7pt)[validation]
      ]],
      [#text(size: 15pt, fill: accent)[→]],
      [#grid(
        rows: (auto, auto, auto),
        row-gutter: 3pt,
        [#box(fill: teal, inset: 5pt, radius: 2pt, width: 100%)[
          #set text(fill: paper, size: 7.5pt)
          *display.c*
        ]],
        [#box(fill: rgb("#7C6A9A"), inset: 5pt, radius: 2pt, width: 100%)[
          #set text(fill: paper, size: 7.5pt)
          *writer.c*
        ]],
        [#box(fill: rgb("#4F6B58"), inset: 5pt, radius: 2pt, width: 100%)[
          #set text(fill: paper, size: 7.5pt)
          *stream.c*
        ]],
      )],
    )
  ],
  caption: [Le cœur ne fait aucune entrée/sortie. Les trois sorties partagent le même modèle d'image validé.],
)

#subsection("3.2", "Le parser : tout vérifier avant d'allouer")

Le cœur travaille en deux passes sur un tampon en mémoire. La première passe
valide *toute* la structure — chaque bloc entier, exactement un en-tête de
9 octets, des commentaires affichables, une palette conforme, et surtout une
quantité de pixels *exactement* égale à ce qu'annonce l'en-tête — et ne alloue
rien. L'allocation et la copie n'ont lieu qu'ensuite. Un fichier mal formé ne
peut donc jamais laisser un tampon à moitié rempli : c'est la garantie de
sûreté centrale du programme, prouvée par l'audit (section 4.5).

#grid(
  columns: (1fr, auto, 1fr, auto, 1fr),
  column-gutter: 5pt,
  align: center + horizon,
  [#box(fill: pale, stroke: 0.5pt + rule, inset: 7pt, radius: 2pt, width: 100%)[
    #text(weight: "bold", size: 9pt)[1 · Valider]\ #text(size: 8pt, fill: muted)[structure, H, D, P, quantité]
  ]],
  [#text(size: 14pt, fill: accent)[→]],
  [#box(fill: pale, stroke: 0.5pt + rule, inset: 7pt, radius: 2pt, width: 100%)[
    #text(weight: "bold", size: 9pt)[2 · Mesurer]\ #text(size: 8pt, fill: muted)[taille exacte, sans malloc]
  ]],
  [#text(size: 14pt, fill: accent)[→]],
  [#box(fill: pale, stroke: 0.5pt + rule, inset: 7pt, radius: 2pt, width: 100%)[
    #text(weight: "bold", size: 9pt)[3 · Allouer et copier]\ #text(size: 8pt, fill: muted)[puis contrôle final]
  ]],
)

#subsection("3.3", "Détection de l'ordre des octets")

Puisque le format ne définit pas l'ordre des octets, les fichiers little-endian
et big-endian sont tous deux légaux. Le programme valide d'abord en
little-endian (le dialecte des échantillons et de toute machine x86 ou ARM) ;
si la structure complète échoue, il réessaie en big-endian ; si les deux
échouent, le fichier est corrompu et l'erreur du premier essai est rapportée.
La lecture des nombres se fait octet par octet : le même source, recompilée,
produit le même résultat sur toute architecture hôte, petite ou grosse
boutiste.

Une propriété garantit la solidité de cette détection : la longueur du bloc H
doit valoir exactement 9, ce qui rend chaque en-tête individuellement
dialecte-unique. Un fichier « polyglotte » construit à la main peut néanmoins
satisfaire les deux lectures complètes avec des images différentes — les deux
dialectes partitionnent différemment la même suite d'octets. La règle est alors
explicite : la priorité au little-endian tranche, la détection reste
déterministe, et le polyglotte — documenté, avec sa fixture de test — relève de
la construction délibérée, pas d'un encodeur réel.

Le mode progressif impose un corollaire assumé : son premier bloc doit être le
H, car c'est le seul endroit où l'ordre des octets peut être décidé — et un flux
a de toute façon besoin des dimensions avant le premier pixel. Le mode fichier,
lui, reste permissif : un en-tête « au milieu » du fichier est légal. Un parser
mémoire peut se permettre de re-parcourir, un flux non.

#subsection("3.4", "Génération et police")

Le mode génération produit le fichier d'une lettre majuscule à partir d'une
police 8×10 dessinée pour le projet. Le glyphe du A est calé par le test de
conformité du sujet ; les vingt-cinq autres suivent le même style. L'écriture
utilise la création exclusive : le programme refuse d'écraser un fichier
existant ou de suivre un lien symbolique — un fichier planté ne peut donc
jamais faire tronquer autre chose que lui-même. En cas d'échec en cours
d'écriture, le fichier partiel est supprimé.

#subsection("3.5", "Sérialisation : le flux est sa propre sérialisation")

Le sujet demande d'« expliquer et implémenter une méthode permettant de
sérialiser » sans en prescrire aucune. Notre interprétation est l'*affichage
progressif d'un flux qui arrive par morceaux*. La motivation du sujet parle de
bande passante et d'arrivée partielle (« donner d'abord une image floue ou
incomplète et l'affiner petit-à-petit ») ; le format découpe déjà ses données
en plusieurs blocs D — le fichier est sa propre sérialisation, aucun changement
de format n'est nécessaire. Les pixels non encore reçus sont remplis de blanc
(pour une palette : par l'entrée 0). L'entrée standard est acceptée, ce qui
rend la méthode testable avec un vrai tuyau ralenti.

La fixture `stream_demo.mp` illustre ce comportement : 24×16 pixels, 496
octets, huit blocs D, donc huit redraws progressifs dans un terminal standard.
Elle remplace l'ancienne démo Mandelbrot de 160×120, trop haute pour l'écran.

#subsection("3.6", "Ligne de commande et erreurs")

Trois modes : lecture (avec redéfinition de palette à l'exécution, syntaxe
`index=r,g,b` répétable), génération, flux progressif. Tout échec affiche un
message spécifique sur la sortie d'erreur et rend un code de retour non nul ;
en interne, un catalogue de vingt codes distincts distingue chaque mode de
défaillance, et un diagnostic chiffré accompagne les erreurs de quantité. Un
échec d'écriture sur la sortie standard (disque plein, tuyau fermé) fait
échouer le programme : le succès n'est jamais mensonger.

#figure(
  block(
    width: 100%,
    fill: pale,
    inset: 10pt,
    radius: 3pt,
    stroke: 0.5pt + rule,
  )[
    #set text(font: "DejaVu Sans Mono", size: 8pt, fill: ink)
    #set par(justify: false)
    *Mini-PNG*  │  *H* largeur 8, hauteur 10, catégorie 0  │  *C* « La lettre A »  │  *D* 10 octets
    #v(5pt)
    3C 42 81 81 81 FF 81 81 81 81
    #v(4pt)
    #text(font: "Libertinus Serif", size: 8.2pt, fill: muted)[
      → 80 bits, donc 80 pixels : les blocs D sont concaténés avant
      interprétation, puis affichés en croix et espaces.
    ]
  ],
  caption: [Le fichier `A.mp` : dix octets de données suffisent pour une image 8×10.],
)

// ── 4. Sécurité ─────────────────────────────────────────────────────
#section("4", "Sécurité et sûreté")

#subsection("4.1", "Mesures défensives et leurs motivations")

#table(
  columns: (1fr, 1fr, 1.9fr),
  fill: (x, y) => if y == 0 { soft } else if calc.even(y) { pale } else { white },
  stroke: (x, y) => if y == 0 { (bottom: 1pt + accent) } else { (bottom: 0.3pt + rule) },
  inset: (x: 5pt, y: 3.6pt),
  table.header([*Risque*], [*Mesure*], [*Motivation*]),
  [Fichier arbitrairement grand], [plafond de 64 Mio], [chargement complet en mémoire : sans plafond, épuisement de la mémoire],
  [Le « fichier » est un répertoire ou un tube], [fichier régulier exigé], [l'ouverture réussit quand même et la taille obtenue est mensongère],
  [Octets de contrôle dans un commentaire], [ASCII affichable strict], [les octets bruts vont au terminal : une séquence d'échappement y serait une injection ; coût assumé : pas d'accents],
  [Octets de contrôle dans un message], [assainissement systématique], [même classe d'attaque, via l'affichage d'un type de bloc],
  [Allocation ambiguë de taille nulle], [contournement explicite], [un résultat nul ressemblerait à un échec d'allocation],
  [Écrasement ou lien planté], [création exclusive], [le générateur ne doit jamais tronquer autre chose que lui-même],
  [Sortie à moitié écrite], [suppression du partiel, contrôle de stdout], [ne jamais laisser un fichier ni un succès mensonger],
  [Dimensions délirantes], [arithmétique 64 bits, plafond pixels], [le débordement est prouvé impossible ; un flux de 20 octets ne peut plus engager des gigaoctets],
)

#subsection("4.2", "Un audit mené comme une attaque")

Plutôt que de seulement raisonner, nous avons attaqué : chaque constat repose
sur une preuve reproduite (charge construite, sortie mesurée, temps et mémoire
chronométrés), puis une seconde analyse a été menée *en aveugle* — sans accès
à nos conclusions — et ses constats vérifiés un à un avant d'être retenus.
Cette passe a inclus environ 4 900 exécutions sous détecteurs d'erreurs mémoire
et d'usage incorrect, du fuzzing des deux modes et une analyse statique :
aucune corruption mémoire, aucune fuite, aucun signal anormal.

#subsection("4.3", "Constats corrigés pendant l'audit")

Trois constats ont été découverts par l'audit et corrigés, avec un test de
non-régression chacun :

- *Rejet à tort des images à palette multi-blocs* en mode progressif : le
  contrôle « la palette précède directement le premier bloc de données » était
  appliqué à chaque bloc au lieu du premier — notre propre échantillon à palette
  devenait illisible en flux. Corrigé et couvert par `stream_demo.mp`.
- *Allocation sur la seule foi de l'en-tête* en mode progressif : vingt octets
  déclarant dix mille pixels sur dix mille engageaient cent méga-octets avant
  toute donnée. Un plafond de 64 Mio sur les pixels annoncés ramène le même
  essai à 1,25 Mio de mémoire.
- *Succès mensonger malgré un échec d'écriture* : une sortie vers un
  périphérique plein rendait un code de succès. L'état de la sortie standard
  est désormais vérifié avant de rendre le succès.

#subsection("4.4", "Risques résiduels, assumés et documentés")

Le risque dominant est la *disponibilité*, jamais la corruption : toutes nos
défenses visent les fichiers mal formés, et ce qui passe est un fichier *bien
formé*. Constats documentés plutôt que corrigés, chacun avec sa reproduction
mesurée :

- *Bombe à commentaires* : un fichier valide de 63 Mio rempli de blocs de
  commentaire vides occupe environ 410 Mio de mémoire et imprime 22 millions de
  lignes. Le plafond d'entrée borne le risque absolu.
- *Amplification du flux* : chaque bloc de données redessine toute l'image avec
  une pause de 100 ms ; un flux hostile peut transformer une entrée minuscule en
  heures de rendu (mesuré : 251 Kio → 254 Mio de sortie).
- *Flux sans fin* : un « serveur » qui n'envoie jamais la fin maintient la
  boucle de dessin indéfiniment — la nature même du streaming.
- *Polyglotte* : la substitution d'image décrite en 3.3, déterministe et bornée
  par la priorité little-endian.
- *Canaux permutés* : un fichier écrit à la manière du BMP s'affiche aux canaux
  près, sans erreur possible — une limite du format, héritée par tout encodeur
  conforme.

#subsection("4.5", "Défenses prouvées")

Chaque attaque suivante a été réellement tentée et proprement rejetée (message
précis, code d'échec, aucune allocation inutile) :

#table(
  columns: (1.5fr, 1.7fr),
  fill: (x, y) => if y == 0 { soft } else if calc.even(y) { pale } else { white },
  stroke: (x, y) => if y == 0 { (bottom: 1pt + accent) } else { (bottom: 0.3pt + rule) },
  inset: (x: 5pt, y: 3.6pt),
  table.header([*Attaque*], [*Verdict*]),
  [Dimensions maximales (les quatre catégories)], [rejet avant toute allocation],
  [Longueur de bloc maximale, blocs inconnus, octets orphelins], [rejet],
  [Fichiers mal formés volumineux], [aucune allocation au-delà du tampon d'entrée],
  [Contrainte mémoire stricte], [échec propre, message d'erreur],
  [Injection de séquences de terminal], [filtrée et assainie],
  [Indices de palette hors bornes (palette de 1 à 256 entrées)], [rejet du fichier],
  [Bloc de données coupant un pixel en deux], [reconstitué à l'identique par la concaténation],
  [Fichier lu pendant son écriture], [erreur propre, pas de corruption silencieuse],
  [Génération des 26 lettres (quatre modes)], [104 aller-retours, rendu conforme bit à bit],
)

// ── 5. Comportement ─────────────────────────────────────────────────
#section("5", "Comportement du programme")

Le programme se compile par *make* et forme l'exécutable unique. Sans argument,
il affiche son usage ; tout échec rend un code non nul avec un message
explicite.

- *Lecture* : les dimensions, la catégorie, puis chaque commentaire sont
  affichés, suivis du rendu — croix et espaces en noir et blanc, fond coloré par
  pixel sinon (deux espaces par pixel pour des cellules quasi carrées, remise à
  zéro en fin de ligne pour ne pas colorer l'invite). Exemple sur le fichier du
  sujet : largeur 8, hauteur 10, catégorie 0, commentaire « La lettre A », puis
  la lettre.
- *Génération* : une lettre majuscule produit son fichier ; une option choisit
  niveaux de gris, couleurs ou palette.
- *Flux* : l'image se dessine au fil de l'arrivée des blocs de données, l'entrée
  standard étant acceptée comme source.

#subsection("5.1", "Portabilité vérifiée")

La lecture des nombres se fait octet par octet : le *même source*, recompilé,
produit le même comportement sur toute architecture hôte, petite ou grosse
boutiste. La cible imposée RHEL 9 a été validée sur la machine UBS. Les
vérifications d'architecture et de système sont résumées ci-dessous ; le détail
et les commandes sont dans `docs/portabilite.md`.

#table(
  columns: (1fr, 2.5fr),
  fill: (x, y) => if y == 0 { soft } else if calc.even(y) { pale } else { white },
  stroke: (x, y) => if y == 0 { (bottom: 1pt + accent) } else { (bottom: 0.3pt + rule) },
  inset: (x: 5pt, y: 3.6pt),
  table.header([*Cible*], [*Résultat*]),
  [RHEL 9 / UBS], [compilation et suite de régression validées sur la machine UBS],
  [Architectures], [x86_64, 32 bits, ARM32/ARM64 petit et gros-boutistes, s390x gros-boutiste : suites complètes sous QEMU],
  [macOS / FreeBSD], [compilation et édition de liens vérifiées ; exécution non testée],
  [Windows / MinGW], [lecture, affichage, flux et `--set` fonctionnent ; `--mpfy` reste à corriger (mode `wbx`)],
)

#note[
  *Limites assumées.* Les architectures sont vérifiées sous QEMU, pas sur du
  matériel physique ; macOS et FreeBSD sont compilés et liés, pas exécutés ;
  Windows est un test MinGW partiel, pas MSVC. La portabilité multi-OS complète
  reste un travail futur, documenté dans le journal de portabilité.
]

// ── 6. Vérification ─────────────────────────────────────────────────
#section("6", "Vérification et reproductibilité")

#grid(
  columns: (1fr, 1fr, 1fr),
  gutter: 10pt,
  [#box(fill: pale, stroke: 0.4pt + rule, inset: 8pt, radius: 2pt)[
    #text(size: 20pt, weight: "bold", fill: accent)[53]\
    #text(size: 8pt, fill: muted)[tests sur une copie propre]
  ]],
  [#box(fill: pale, stroke: 0.4pt + rule, inset: 8pt, radius: 2pt)[
    #text(size: 20pt, weight: "bold", fill: accent)[104]\
    #text(size: 8pt, fill: muted)[aller-retours A–Z]
  ]],
  [#box(fill: pale, stroke: 0.4pt + rule, inset: 8pt, radius: 2pt)[
    #text(size: 20pt, weight: "bold", fill: accent)[4 900]\
    #text(size: 8pt, fill: muted)[exécutions instrumentées]
  ]],
)

Une suite de régression s'exécute par *make test* : elle couvre chaque
échantillon du corpus, l'identité de sortie entre les deux ordres d'octets, les
104 aller-retours de génération A–Z dans les quatre catégories, la redéfinition
de palette, les cas d'erreur générés, le mode progressif — y compris l'image à
palette multi-blocs —, le polyglotte et l'assainissement des messages. Chaque
correctif de l'audit est couvert par un test qui l'a vu échouer avant d'être
corrigé.

La méthodologie de développement elle-même était itérative et prouvée : chaque
fonctionnalité écrite après son test, chaque revue indépendante vérifiée avant
d'être acceptée — y compris un faux positif de l'analyse externe, documenté,
qui illustre pourquoi chaque constat doit être reproduit avant d'être cru. Des
fixtures dédiées versionnées documentent les cas limites : fichier big-endian,
polyglotte, image dégénérée, bloc non imprimable, et `stream_demo.mp` pour la
palette P8C multi-blocs.

// ── 7. Conclusion ───────────────────────────────────────────────────
#section("7", "Prise de recul et conclusion")

Ce projet avait deux objets : un format et une discipline. Le format s'est
révélé un terrain d'analyse plus riche que prévu : huit points où le texte
tranche, un seul où le fichier peut se dire lui-même — et que nous détectons —,
une trentaine où ni l'un ni l'autre ne parlent, une contradiction interne du
sujet, et deux ambiguïtés indécidables par construction. La réponse à ce
sous-défini n'était pas de deviner mais de *classer* : détecter ce qui est
détectable, hériter du standard parent pour ce qui ne l'est pas, argumenter à
partir du texte pour le reste, et tout écrire.

La discipline, elle, a porté ses fruits de façon mesurable : un audit mené
comme une attaque n'a trouvé aucune corruption mémoire en près de cinq mille
exécutions instrumentées ; ce qu'il a trouvé — trois défauts dont un bug
fonctionnel — a été corrigé avec son test, et les risques restants sont des
choix assumés plutôt que des angles morts.

Si le format devait évoluer, trois ajouts suffiraient à éliminer l'essentiel de
l'ambiguïté : un ordre des octets explicite, ne serait-ce qu'une phrase ; une
convention de rangement des bits énoncée ; et, pour l'ordre des canaux, la même
énumération dans la table de la palette que dans celle des pixels. Jusqu'alors,
la position défendue ici est simple :

#callout[
  #text(size: 11pt, style: "italic")[
    « La seule tolérance que nous implémentons est celle que le fichier peut
    prouver lui-même ; tout le reste est une décision héritée, argumentée et
    documentée. »
  ]
]
