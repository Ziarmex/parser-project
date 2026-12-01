#!/usr/bin/env python3
"""Construit Mini-PNG-ambiguites-et-decisions.pdf (WeasyPrint).

La source de vérité du contenu est docs/decisions.md : ce script la met en
page sous forme de rapport A4 (page de titre, sommaire avec numéros de page,
en-têtes courants). Mettre à jour le HTML ci-dessous depuis decisions.md en
cas d'évolution des décisions.

Usage : python3 docs/rapport/build_pdf.py
"""

import pathlib

from weasyprint import HTML, CSS

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
TARGET = ROOT / "Mini-PNG-ambiguites-et-decisions.pdf"
STYLE = pathlib.Path(__file__).resolve().parent / "style.css"

HTML_CONTENT = """
<!DOCTYPE html>
<html lang="fr">
<head><meta charset="utf-8"><title>Mini-PNG — Ambiguïtés et décisions</title></head>
<body>

<section class="titlepage">
  <p class="doc-kind">PROJET — LANGAGE C ET SÉCURITÉ</p>
  <h1>Mini-PNG<br>Ambiguïtés du format<br>et décisions de conception</h1>
  <p class="subtitle">Analyser chaque zone non définie du standard,<br>y répondre par une décision détectée, héritée ou argumentée</p>
  <p class="context">
    Parser d'images Mini-PNG — analyse du « standard », de ses faiblesses
    et des choix d'implémentation qui en découlent.<br>
    Document de travail : base du rapport et de l'oral.
  </p>
  <p class="date">Décembre 2026</p>
</section>

<section class="toc">
  <h2>Sommaire</h2>
  <ol>
    <li><a href="#contexte">Contexte et question de recherche</a></li>
    <li><a href="#format">Le format en deux minutes</a></li>
    <li><a href="#methode">Méthode : la hiérarchie des justifications</a></li>
    <li><a href="#endianness">La seule ambiguïté détectable : l'endianness</a></li>
    <li><a href="#indecidables">Les ambiguïtés indétectables</a></li>
    <li><a href="#inventaire">Inventaire complet des ambiguïtés</a></li>
    <li><a href="#arbre">Le principe en action : l'arbre de décision</a></li>
    <li><a href="#limites">Limites et risques résiduels</a></li>
    <li><a href="#recap">Tableau récapitulatif</a></li>
    <li><a href="#conclusion">Conclusion</a></li>
  </ol>
</section>

<h2 id="contexte">1. Contexte et question de recherche</h2>

<p>Le projet consiste à écrire un parser (analyseur syntaxique) d'images
<b>Mini-PNG</b>, une version simplifiée du format standard PNG, définie par
un sujet de cours. Le programme doit lire, afficher et générer des images
en noir et blanc, en niveaux de gris, en couleurs 24 bits et en palette
256 couleurs — et le faire de façon sûre, sécurisée et correcte.</p>

<p>Le sujet demande explicitement d'« analyser et évaluer le standard
Mini-PNG, ses faiblesses et ses risques ». Ce document répond
précisément à cette demande : il inventorie chaque point que le cadre du
format (le sujet) ne définit <i>pas</i>, et pour chacun montre la décision
d'implémentation prise et la justification qui la porte.</p>

<p>Un élément de cadrage a changé la donne en cours de projet : le
professeur a précisé que le fichier d'exemple <span class="bytes">A.mp</span>
n'est <b>qu'un cas parmi d'autres</b>. Un échantillon ne peut donc plus servir
d'autorité sur des questions que le texte du format laisse ouvertes : le
programme doit accepter toutes les variantes plausibles du format —
plusieurs entrées possibles, une sortie figée — ou, quand c'est
informationnellement impossible, justifier une décision unique.</p>

<blockquote>Question de recherche : pour chaque point que le cadre Mini-PNG ne définit pas,
peut-on accepter tous les cas possibles ? Et si non, quelle décision prendre
et comment la justifier ?</blockquote>

<h2 id="format">2. Le format en deux minutes</h2>

<p>Un fichier Mini-PNG commence par le marqueur <span class="bytes">Mini-PNG</span>
(8 octets), suivi de blocs. Chaque bloc est constitué d'un type (1 octet),
d'une longueur λ (2 octets) et d'un contenu (λ octets) :</p>

<ul>
  <li><b>H</b> — en-tête : largeur (4 octets), hauteur (4 octets), catégorie
  (1 octet : 0 noir et blanc, 1 niveaux de gris, 2 couleurs 24 bits,
  3 palette 256 couleurs) ;</li>
  <li><b>C</b> — commentaire : une chaîne de caractères « affichables » ;</li>
  <li><b>D</b> — données : les contenus de tous les blocs D doivent être
  « concaténés pour obtenir un bitmap de l'image » ;</li>
  <li><b>P</b> — palette (mode 256 couleurs) : n couleurs 24 bits,
  n entre 1 et 256, placée « directement avant le premier bloc D ».</li>
</ul>

<p>Pour une image noir et blanc, chaque pixel occupe un bit (1 = noir,
0 = blanc). Les premiers octets du fichier d'exemple, donnés ici comme
<i>données</i> du format :</p>

<p class="bytes">Mini-PNG · H · 09 00 · 08 00 00 00 · 0a 00 00 00 · 00 ·
C · 0b 00 · « La lettre A » · D · 0a 00 · [10 octets de pixels]</p>

<h2 id="methode">3. Méthode : la hiérarchie des justifications</h2>

<p>Toutes les décisions ne reposent pas sur le même type d'autorité. Trois
niveaux structurent l'analyse :</p>

<table>
<tr><th>Niveau</th><th>Autorité</th><th>Exemples</th></tr>
<tr><td><b>1 — Imposé par le texte</b></td>
<td>Le sujet énonce explicitement la règle.</td>
<td>Polarité noir et blanc (1 = noir) ; catégories 0 à 3 ; structure
type / λ / contenu ; marqueur ; palette avant le premier D ; ordre des
composantes des pixels couleurs.</td></tr>
<tr><td><b>2 — Détecté</b></td>
<td>Le cadre ne dit rien, mais le fichier porte l'information : le
programme identifie seul le cas, la sortie reste figée.</td>
<td><b>Endianness</b> des champs numériques : little-endian essayé
d'abord, big-endian ensuite (voir section 4).</td></tr>
<tr><td><b>3 — Décision héritée ou argumentée</b></td>
<td>Ni le texte ni le fichier ne peuvent trancher ; toute décision est
défendable si elle est auto-cohérente (générateur et parser symétriques)
et documentée.</td>
<td>Ordre des bits (héritage du PNG) ; bourrage des lignes (argument
textuel) ; conventions d'affichage ; ligne de commande ; sécurité.</td></tr>
</table>

<p>Ce classement entraîne le <b>principe directeur</b> de tout le
projet :</p>

<blockquote><b>Détecter quand le fichier peut nous le dire ; décider et
justifier quand il ne peut pas.</b></blockquote>

<p>Le statut de l'échantillon découle de la consigne du professeur :
<span class="bytes">A.mp</span> n'est plus une autorité, mais il garde un
rôle — celui de <b>test de conformité</b> (le sujet fixe sa sortie attendue
et exige que la génération puis la relecture produisent la même image), et
de dialecte essayé en premier lors de la détection.</p>

<h2 id="endianness">4. La seule ambiguïté détectable : l'endianness</h2>

<h3>4.1 Le point non défini</h3>

<p>La longueur λ « 2 octets » et les dimensions « 4 octets » : le sujet ne
dit jamais dans quel ordre. Deux dialectes d'encodage sont donc légaux —
little-endian (poids faible d'abord : la valeur 9 s'écrit
<span class="bytes">09 00</span>) et big-endian
(<span class="bytes">00 09</span>). Un encodeur inspiré du PNG écrirait
naturellement en big-endian — le vrai PNG est big-endian — et ne
ferait rien de faux : le cadre le permet.</p>

<h3>4.2 La détection</h3>

<p>Le programme valide d'abord le fichier en le lisant en little-endian
(le dialecte des échantillons du cours et de toute machine x86 ou ARM).
Si la <i>validation structurelle complète</i> échoue, il recommence en
big-endian. Si les deux échouent, le fichier est corrompu et l'erreur
du dialecte little-endian est rapportée. La priorité au little-endian
rend la détection déterministe en toute circonstance.</p>

<h3>4.3 Ce que ce que la longueur du H fixe vraiment — et sa limite</h3>

<p>Le λ du bloc H doit valoir <b>exactement 9</b> : cette contrainte rend
<b>chaque bloc H individuellement</b> dialecte-unique —
<span class="bytes">09 00</span> en little-endian,
<span class="bytes">00 09</span> en big-endian, et une écriture
« symétrique » <span class="bytes">09 09</span> se lit 2313 dans les deux
ordres, jamais 9.</p>

<p>Ce raisonnement ne s'étend <b>pas</b> au fichier entier : deux dialectes
lisent des longueurs différentes et avancent donc à des vitesses
différentes ; chacun peut partitionner la même suite d'octets à sa façon
et trouver <b>son propre</b> en-tête. Un fichier de 279 octets construit à
la main le démontre : lu en little-endian c'est une image 8×253, lu en
big-endian une image 8×256 — les deux lectures valident intégralement.
Un tel « polyglotte » relève de la construction délibérée, pas d'un
encodeur réel.</p>

<p>La détection reste pourtant <b>déterministe</b> : le little-endian est
essayé en premier et la validation complète est exigée pour chaque dialecte.
Il n'existe aucun départage arbitraire — une règle de priorité explicite
tranche, et un fichier ambigu relève de la malveillance documentée, pas de
l'incertitude du programme.</p>

<h3>4.4 La preuve par l'exemple</h3>

<p>Une version big-endian de l'image d'exemple
(<span class="bytes">A_be.mp</span> : mêmes contenus, λ et dimensions
inversés octet par octet) est lue avec <b>exactement la même sortie</b> que
l'original — vérifié automatiquement par la suite de régression du projet
(comparaison des deux sorties). L'information d'endianness est portée par les
nombres ; les commentaires, pixels et palettes sont des suites d'octets
sans ordre, la détection ne les concerne donc pas.</p>

<h3>4.5 Conséquence pour le flux (mode sérialisé)</h3>

<p>Le mode d'affichage progressif lit le fichier bloc par bloc. Il ne peut
savoir dans quel ordre lire λ qu'au bloc H — qui est aussi le seul bloc
dont il a besoin pour connaître les dimensions avant le premier pixel. Le
H devient donc <b>obligatoirement le premier bloc d'un flux</b> (le parser
de fichiers complets, lui, reste permissif : un fichier avec le H « au
milieu » reste légal). Cette asymétrie est assumée et documentée : un
parser mémoire peut se permettre de re-parcourir, un flux non.</p>

<h2 id="indecidables">5. Les ambiguïtés indétectables</h2>

<h3>5.1 L'ordre des bits dans un octet noir et blanc</h3>

<p>Chaque pixel noir et blanc occupe un bit — mais poids fort ou poids
faible d'abord ? Deux fichiers aux octets <i>identiques</i> rendent deux
images différentes selon la convention, et <b>rien dans le format ne dit
laquelle</b> : aucune quantité à comparer, aucune métadonnée. Coder « pour
les deux » reviendrait à afficher deux images : informationnellement
impossible.</p>

<p><b>Décision : poids fort d'abord (MSB), par héritage du standard
parent.</b> Le sujet définit lui-même Mini-PNG comme « une version
simplifiée du format d'images standard PNG » et renvoie à la RFC 2083.
Le PNG range les pixels en commençant par le bit de poids fort : quand le
cadre se tait, la règle du standard parent est le choix le plus logique.
Ce choix reste compatible avec le test de conformité de l'exemple.</p>

<h3>5.2 Le bourrage des lignes noir et blanc</h3>

<p>Pour une largeur non multiple de 8, chaque ligne peut être alignée sur
un octet (bits de remplissage ignorés en fin de ligne) ou toute l'image
peut être un flux de bits continu. Aucun échantillon ne peut trancher :
toutes les images du corpus ont une largeur multiple de 8, les deux
conventions y produisent des octets identiques.</p>

<p><b>Décision : flux continu, par argument textuel.</b> Le sujet impose
que les contenus des blocs D soient « <b>concaténés</b> pour obtenir un
bitmap de l'image » — un padding par ligne rendrait les frontières
dépendantes de la largeur et casserait cette concaténation pure entre
blocs découpés n'importe où. La détection était possible (les deux
conventions donnent des quantités de données différentes, la vérification
de quantité aurait pu trancher) : elle a été envisagée puis écartée pour
ne pas sur-compliquer le projet — un encodeur qui aligne ses lignes serait
un archaïsme hérité du format BMP qu'aucun encodeur du cours n'écrira.</p>

<h2 id="inventaire">6. Inventaire complet des ambiguïtés</h2>

<h3>6.1 Ordre des composantes couleurs</h3>

<p><b>Le sujet dit</b> : les pixels couleurs sont « 3 octets représentant
les trois composantes RVB (Rouge, Vert, Bleu) » — l'énumération fixe
l'ordre de stockage. Le contre-exemple du monde réel (le BMP stocke
l'ordre inverse) est rejeté sur deux fronts : le texte et le standard
parent.</p>

<p><b>Le sujet ne dit pas</b>, en revanche, l'ordre des composantes des
<b>entrées de palette</b> : la table du bloc P parle seulement de « couleurs
24 bits », sans même énumérer les canaux — un mutisme un cran au-dessus.
<b>Décision : cohérence interne</b> — les entrées de palette suivent la
même convention que les pixels couleurs du même standard, confirmée par le
PNG. Deux niveaux d'absence de définition différents dans un même format : un point
d'analyse en soi.</p>

<h3>6.2 Règles au niveau des blocs</h3>

<table>
<tr><th>Point muet</th><th>Décision</th><th>Pourquoi</th></tr>
<tr><td>Ordre des blocs : la liste du sujet (un H, des C, des D) est-elle
un ordre ou des quantités ?</td>
<td>Lue comme des <b>cardinalités</b> : tout ordre accepté (H « au
milieu », commentaires entre les données…). Le mode flux exige le H en
premier.</td>
<td>Un parser mémoire peut collecter puis interpréter ; un flux a besoin
des dimensions et du endianness avant tout pixel.</td></tr>
<tr><td>Plusieurs blocs H</td><td>Rejet</td>
<td>Deux en-têtes = deux jeux de dimensions contradictoires ; en choisir
un reviendrait à deviner.</td></tr>
<tr><td>Longueur du H</td><td>Exactement 9 octets, pas plus</td>
<td>Des octets non définis dans un en-tête sont un trou de spécification ;
rejeter est la lecture sûre.</td></tr>
<tr><td>Blocs vides (λ = 0)</td><td>Autorisés</td>
<td>Rien ne les interdit ; le générateur en émet même un (image vide) pour
garantir le « au moins un bloc D ».</td></tr>
<tr><td>Octets orphelins après le dernier bloc</td><td>Rejet</td>
<td>L'invariant « chaque octet du fichier est expliqué » prévaut sur
l'ignorance silencieuse.</td></tr>
<tr><td>Palette sur une image non-palette / plusieurs palettes</td>
<td>Rejet</td>
<td>Une palette qu'aucun indice ne référence est une donnée sans sens ;
fusionner des palettes aurait une sémantique inventée.</td></tr>
<tr><td>Indice de palette hors bornes</td><td>Rejet du fichier</td>
<td>Décision de <b>sûreté mémoire</b> : afficher un indice hors bornes
lirait au-delà du tampon de palette.</td></tr>
<tr><td>Largeur ou hauteur nulle</td><td>Acceptées (image dégénérée)</td>
<td>L'arithmétique du format les gère naturellement ; rejeter ajouterait
une règle que le sujet ne contient pas.</td></tr>
<tr><td>Commentaires accentués</td><td>ASCII imprimable strict</td>
<td>Voir 6.3.</td></tr>
<tr><td>Un bloc de données peut couper un pixel en deux</td><td>Légal</td>
<td>La concaténation impose que les frontières de blocs ne soient que du
transport ; la vérification porte sur le total, jamais bloc par bloc.</td></tr>
</table>

<h3>6.3 « Caractères affichables » — les accents impossibles</h3>

<p>Le sujet exige des commentaires « affichables » sans définir le mot.
Un « é » encodé en UTF-8 est affichable dans un terminal moderne… mais ses
octets sont ≥ 0x80, hors de l'ASCII. <b>Décision : ASCII imprimable
strict (0x20 à 0x7E), tout le reste rejeté.</b> La raison est un risque de
sécurité : les octets bruts des commentaires vont au terminal, et une
séquence d'échappement insérée dans un fichier malveillant manipulerait ce
terminal (couleurs, curseur, contenus de l'historique). Le coût est assumé
et documenté : <b>pas d'accents dans les commentaires</b> — les échantillons
du corpus sont tous en ASCII.</p>

<h3>6.4 Une contradiction dans le sujet lui-même</h3>

<p>La section qui définit les catégories associe 2 aux couleurs 24 bits et
3 à la palette 256 couleurs ; mais la section qui introduit le bloc de
palette parle du « mode 2 » pour la palette. <b>Décision : suivre le
tableau des catégories</b> — c'est la définition structurante, utilisée par
toutes les autres questions, et les questions dédiées à la palette la
rattachent sans ambiguïté au mode 256 couleurs. Signaler cette
contradiction est précisément le travail d'analyse que le sujet
demande.</p>

<h3>6.5 Conventions d'affichage</h3>

<p>Les questions « niveaux de gris » et « couleurs » imposent les séquences
ANSI sans dire comment les utiliser. Décisions : couleur de <b>fond</b>
(les « pixels » se lisent comme un raster rempli), <b>deux espaces par
pixel</b> (les cellules de terminal sont environ deux fois plus hautes que
larges : deux espaces donnent un pixel quasi carré), <b>réinitialisation en
fin de ligne</b> (la couleur ne déborde pas sur l'invite du shell). En
noir et blanc, les lignes sont rendues sur toute leur largeur, espaces
finaux compris : une grille fixe s'affiche fidèlement.</p>

<h3>6.6 Ligne de commande et codes d'erreur</h3>

<p>Le sujet exige un « code d'erreur répertorié » sans fournir de
répertoire. Décision : code de retour non nul et message spécifique pour
chaque échec, plus un catalogue interne de vingt codes distincts qui
distinguent chaque mode de défaillance. Les noms de fichiers générés
(suffixes par catégorie) et la syntaxe de redéfinition de palette
prolongent systématiquement le seul exemple concret que le sujet
donne.</p>

<h3>6.7 La sérialisation (question ouverte)</h3>

<p>La dernière question demande « d'expliquer et d'implémenter une méthode
permettant de sérialiser » sans prescrire aucune méthode. Décision :
<b>affichage progressif d'un flux qui arrive incrémentalement</b> — le
programme lit bloc par bloc (l'entrée standard est acceptée) et redessine
l'image au fil de l'arrivée des blocs de données, les pixels manquants
restant blancs. La justification tient en trois points : la motivation du
sujet parle explicitement de bande passante et d'arrivée partielle ; le
format découpe déjà ses données en plusieurs blocs D — <b>le fichier est
sa propre sérialisation</b>, aucun changement de format n'est nécessaire ;
la méthode reste testable avec un vrai tuyau ralenti.</p>

<h3>6.8 Les trous de sécurité que le sujet n'énonce pas</h3>

<p>Le sujet exige « sécurité, sureté et correction » sans dire où sont
les risques. Chaque décision ci-dessous répond à une exigence non
énoncée :</p>

<table>
<tr><th>Risque</th><th>Décision</th><th>Motivation</th></tr>
<tr><td>Fichier arbitrairement grand lu en mémoire</td>
<td>Plafond de 64 Mio</td><td>Épuisement de la mémoire</td></tr>
<tr><td>Le « fichier » est un répertoire ou un tube</td>
<td>Fichier régulier exigé</td><td>L'ouverture réussit quand même et la
taille obtenue est mensongère</td></tr>
<tr><td>Octets de contrôle dans un commentaire</td>
<td>ASCII strict</td><td>Injection de terminal (voir 6.3)</td></tr>
<tr><td>Octets de contrôle dans un <i>message d'erreur</i></td>
<td>Assainissement systématique</td><td>Même classe d'injection, via
l'affichage du type d'un bloc</td></tr>
<tr><td>Écrasement d'un fichier existant ou d'un lien symbolique planté</td>
<td>Création exclusive, refus de suivre les liens</td>
<td>Un fichier généré ne doit jamais tronquer autre chose que lui-même</td></tr>
<tr><td>Fichier de sortie écrit à moitié en cas d'erreur</td>
<td>Suppression du fichier partiel</td><td>Ne jamais laisser un fichier
corrompu qui semble valide</td></tr>
</table>

<h2 id="arbre">7. Le principe en action : l'arbre de décision</h2>

<div class="box">
<p class="flow"><b>Un fichier arrive</b></p>
<p class="flow">↓</p>
<p class="flow">Lire le marqueur — s'il manque : <b>rejet immédiat</b></p>
<p class="flow">↓</p>
<p class="flow">Valider <b>toute</b> la structure en little-endian :
chaque bloc entier · un seul H de 9 octets · quantité de pixels
<b>exacte</b> · palette valide</p>
<p class="flow">↓ succès ?</p>
<p class="flow"><b>oui</b> → image rendue (dialecte little-endian)</p>
<p class="flow"><b>non</b> → revalider intégralement en big-endian</p>
<p class="flow">↓ succès ?</p>
<p class="flow"><b>oui</b> → image rendue (dialecte big-endian —
même sortie que son équivalent little-endian)</p>
<p class="flow"><b>non</b> → <b>fichier corrompu</b> : rejet avec
l'erreur du dialecte little-endian, jamais un rendu illisible, jamais un
plantage</p>
</div>

<p>Cet arbre se veut une politique générale face à un standard ambigu :
<b>une seule forme acceptée par point ambigu quand il est indécidable,
toutes les formes acceptées quand le fichier peut prouver la sienne — et
tout écart rendu explicite.</b></p>

<h2 id="limites">8. Limites et risques résiduels</h2>

<ul>
<li><b>Ordre des bits :</b> un fichier écrit en convention inverse
(poids faible d'abord) serait rendu en image miroir octet par octet sans
aucun moyen de le détecter. C'est une limite du format, pas du programme :
aucune information dans le fichier ne distingue les deux conventions.
L'héritage du PNG est la meilleure justification disponible.</li>
<li><b>Bourrage des lignes :</b> un encodeur qui alignerait ses lignes
(archaïsme du BMP) serait rejeté pour quantité de données incorrecte —
rejet explicite, cohérent avec la politique « échec bruit plutôt que
rendu approximatif ».</li>
<li><b>Accents :</b> les commentaires en UTF-8 sont rejetés (voir 6.3) ;
le coût est assumé au nom de la sécurité du terminal.</li>
<li><b>Tolérance :</b> accepter deux dialectes élargit la surface
d'acceptation — un fichier corrompu pourrait par coïncidence valider sous
le second dialecte. Le risque est jugé faible : la validation complète
restant exigée pour chaque dialecte, un échec partiel élimine le
candidat.</li>
</ul>

<h2 id="recap">9. Tableau récapitulatif</h2>

<table>
<tr><th>Ambiguïté</th><th>Niveau</th><th>Décision</th><th>Fondement</th></tr>
<tr><td>Endianness des champs numériques</td><td><b>Détecté</b></td>
<td>Little-endian essayé, big-endian ensuite ; priorité au
little-endian</td>
<td>λ du H = 9 rend chaque H dialecte-unique ; polyglotte construit
documenté ; détection déterministe</td></tr>
<tr><td>Ordre des bits noir et blanc</td><td>Hérité</td>
<td>Poids fort d'abord</td><td>PNG / RFC 2083, cité par le sujet ;
indétectable</td></tr>
<tr><td>Bourrage des lignes</td><td>Argumenté</td><td>Flux continu</td>
<td>« Concaténés » ; indécidable sur tout le corpus</td></tr>
<tr><td>Composantes des pixels couleurs</td><td>Texte</td>
<td>Rouge, Vert, Bleu</td><td>Énumérés par le sujet</td></tr>
<tr><td>Composantes des palettes</td><td>Cohérence interne</td>
<td>Rouge, Vert, Bleu</td><td>Même standard, même convention ; confirmé
par le PNG</td></tr>
<tr><td>Ordre des blocs</td><td>Argumenté</td>
<td>Permissif (fichier) ; H en premier (flux)</td>
<td>Le sujet liste des quantités, pas des positions ; un flux doit
connaître son en-tête et son endianness</td></tr>
<tr><td>Plusieurs H / longueur du H</td><td>Argumenté</td>
<td>Rejet / exactement 9</td><td>Pas d'en-tête contradictoire ni d'octets
non définis</td></tr>
<tr><td>Blocs vides / octets orphelins</td><td>Argumenté</td>
<td>Autorisés / rejet</td><td>Ce que le format permet ; chaque octet
expliqué</td></tr>
<tr><td>« Mode 2 » pour la palette (contradiction du sujet)</td>
<td>Analyse</td><td>Suivre le tableau : 3</td><td>La contradiction du
texte est signalée, la définition structurante prévaut</td></tr>
<tr><td>Indice de palette hors bornes</td><td>Sûreté</td>
<td>Rejet du fichier</td><td>Lecture hors bornes sinon</td></tr>
<tr><td>Images de taille nulle</td><td>Argumenté</td>
<td>Acceptées, dégénérées</td><td>Aucune règle contre</td></tr>
<tr><td>Commentaires accentués</td><td>Sécurité</td>
<td>ASCII strict</td><td>Injection de terminal ; coût assumé</td></tr>
<tr><td>Bloc de données coupant un pixel</td><td>Argumenté</td>
<td>Légal</td><td>Concaténation ; contrôle sur le total</td></tr>
<tr><td>Affichage ANSI</td><td>Argumenté</td>
<td>Fond, deux espaces par pixel, reset par ligne</td><td>Pixels carrés,
pas de débordement de couleur</td></tr>
<tr><td>Noms de fichiers générés, syntaxe de palette, codes d'erreur</td>
<td>Argumenté</td>
<td>Prolongent le seul exemple du sujet ; catalogue interne de vingt
codes</td><td>Conventions lisibles et justifiables</td></tr>
<tr><td>Méthode de sérialisation</td><td>Argumenté</td>
<td>Affichage progressif, entrée standard acceptée</td>
<td>Motivation « bande passante » ; aucun changement de format</td></tr>
<tr><td>Huit trous de sécurité</td><td>Sécurité</td>
<td>Plafonds, fichier régulier, ASCII, création exclusive, nettoyage…</td>
<td>Exigence de sûreté du sujet</td></tr>
</table>

<h2 id="conclusion">10. Conclusion</h2>

<blockquote>« Le texte sous-détermine le format. Quand le fichier peut me
dire son dialecte, je le détecte ; quand il ne le peut pas, je prends une
décision, je l'hérite du standard parent ou je l'argumente, et je la
documente — chaque décision documentée est ma réponse à une faiblesse du
standard. »</blockquote>

<p>Trois résultats méritent une attention particulière lors de la
soutenance :</p>

<ol>
<li><b>La contradiction du sujet lui-même</b> sur la catégorie de la
palette : la preuve que le standard a été lu de façon critique, pas
seulement implémenté.</li>
<li><b>La détection du endianness et sa limite maîtrisée</b> : la longueur du
bloc d'en-tête rend chaque en-tête dialecte-unique ; un fichier
« polyglotte » construit à la main peut pourtant satisfaire les deux
lectures — la priorité au little-endian rend la détection déterministe, et
le polyglotte documenté prouve que la limite a été trouvée et domptée.</li>
<li><b>Les ambiguïtés découvertes à la relecture</b> — les accents
impossibles dans les commentaires, les blocs qui coupent un pixel : la
preuve que l'analyse a été menée jusqu'au bout.</li>
</ol>

<p class="small">Ce document ne contient aucune ligne de code, conformément
aux consignes du rapport : identifiants et exemples d'octets seulement.
La suite de régression du projet vérifie automatiquement chaque
comportement décrit ici : échantillons lisibles, sortie identique pour les
deux endiannesss, allers-retours de génération, rejets des fichiers
corrompus.</p>

</body>
</html>
"""


def main() -> None:
    doc = HTML(string=HTML_CONTENT, base_url=str(ROOT)).render(
        stylesheets=[CSS(filename=str(STYLE))]
    )
    doc.write_pdf(str(TARGET))
    print(f"{TARGET.name}: {len(doc.pages)} pages")


if __name__ == "__main__":
    main()
