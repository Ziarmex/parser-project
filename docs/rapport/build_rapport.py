#!/usr/bin/env python3
"""Construit Mini-PNG-rapport.pdf — le rapport officiel du projet.

Source de vérité : docs/decisions.md (ambiguïtés et décisions) et
docs/risques.md (registre des risques). Aucune ligne de code dans le
document (règle du sujet) : identifiants et exemples d'octets seulement.

Usage : python3 docs/rapport/build_rapport.py
"""

import pathlib

from weasyprint import HTML, CSS

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
TARGET = ROOT / "Mini-PNG-rapport.pdf"
STYLE = pathlib.Path(__file__).resolve().parent / "style.css"

HTML_CONTENT = """
<!DOCTYPE html>
<html lang="fr">
<head><meta charset="utf-8"><title>Rapport Mini-PNG</title></head>
<body>

<section class="titlepage">
  <p class="doc-kind">LANGAGE C ET SÉCURITÉ — RAPPORT DE PROJET</p>
  <h1>Parser d'images<br>Mini-PNG</h1>
  <p class="subtitle">Analyse du standard, de ses faiblesses,<br>et des décisions de conception qui en découlent</p>
  <p class="context">
    Lecture, affichage, génération et sérialisation d'images<br>
    noir et blanc, niveaux de gris, couleurs 24 bits et palette 256 couleurs.
  </p>
  <p class="date">Bouraoui Ziad Rafik — Décembre 2026</p>
</section>

<section class="toc">
  <h2>Sommaire</h2>
  <ol>
    <li><a href="#intro">Introduction et contexte</a></li>
    <li><a href="#format">Analyse du format Mini-PNG</a></li>
    <li><a href="#impl">Choix d'implémentation</a></li>
    <li><a href="#secu">Sécurité et sûreté</a></li>
    <li><a href="#comportement">Comportement du programme</a></li>
    <li><a href="#repro">Vérification et reproductibilité</a></li>
    <li><a href="#recul">Prise de recul et conclusion</a></li>
  </ol>
</section>

<h2 id="intro">1. Introduction et contexte</h2>

<p>L'objectif du projet est un parser (analyseur syntaxique) d'images
<b>Mini-PNG</b>, une version simplifiée du format standard PNG. Le programme
forme un exécutable unique prenant un fichier en argument, et couvre cinq
fonctionnalités : lecture et affichage d'images noir et blanc ; affichage et
génération ; niveaux de gris ; couleurs 24 bits ; palette 256 couleurs. Une
fonctionnalité avancée ajoute la sérialisation progressive (affichage d'un
flux qui arrive par morceaux). Les questions Q1 à Q13 du sujet correspondent
à ces capacités ; toutes sont implémentées.</p>

<p>Le sujet impose trois règles transverses : concevoir en respectant les
principes de sécurité, de sureté et de correction — et le prouver ;
pouvoir justifier chaque choix d'implémentation ; rendre la compilation, les
vérifications et les tests reproductibles. Ce rapport est organisé autour
d'elles : la section 2 analyse le « standard » (le sujet exige d'évaluer ses
faiblesses et ses risques), la section 3 justifie l'implémentation, la
section 4 documente la sécurité et l'audit mené, les sections 5 et 6
décrivent le comportement du programme et la reproductibilité.</p>

<h2 id="format">2. Analyse du format Mini-PNG</h2>

<h3>2.1 Description du format</h3>

<p>Un fichier Mini-PNG commence par le marqueur <b>« Mini-PNG »</b> (8 octets),
suivi de blocs. Chaque bloc est formé d'un type (1 octet), d'une longueur λ
(2 octets) puis d'un contenu de λ octets :</p>

<ul>
<li><b>H</b> (en-tête) : largeur (4 octets), hauteur (4 octets), catégorie
(1 octet) — 0 noir et blanc, 1 niveaux de gris, 2 couleurs 24 bits,
3 palette 256 couleurs ;</li>
<li><b>C</b> (commentaire) : une chaîne de caractères « affichables » ;</li>
<li><b>D</b> (données) : les contenus de tous les blocs D doivent être
« concaténés pour obtenir un bitmap de l'image » ;</li>
<li><b>P</b> (palette) : n couleurs 24 bits, n entre 1 et 256, placée
« directement avant le premier bloc D » pour la catégorie 3.</li>
</ul>

<h3>2.2 Les zones non définies du standard</h3>

<p>Une lecture critique du sujet révèle que le format laisse ouvert un
nombre remarquable de points d'encodage. Aucun échantillon ne peut tenir
lieu de définition : le fichier d'exemple n'est qu'un cas parmi d'autres.
L'inventaire complet :</p>

<table>
<tr><th>Point laissé ouvert</th><th>Cas possibles</th></tr>
<tr><td>Ordre des octets des nombres (λ, largeur, hauteur)</td>
<td>little-endian ou big-endian</td></tr>
<tr><td>Ordre des bits dans un octet noir et blanc</td>
<td>poids fort ou poids faible d'abord</td></tr>
<tr><td>Bourrage des lignes noir et blanc</td>
<td>flux de bits continu ou lignes alignées sur des octets</td></tr>
<tr><td>Ordre des canaux des entrées de palette</td>
<td>le sujet énumère les composantes pour les pixels mais pas pour la
palette</td></tr>
<tr><td>Ordre des blocs</td>
<td>la liste du sujet (« un H, des C, un ou plusieurs D ») est-elle un
ordre ou des quantités ?</td></tr>
<tr><td>« Caractères affichables »</td>
<td>non défini pour les accents (octets supérieurs ou égaux à 0x80)</td></tr>
</table>

<p>Le sujet se contredit même une fois : la section qui définit les
catégories associe 2 aux couleurs 24 bits et 3 à la palette, tandis que la
section qui introduit la palette parle du « mode 2 ». Nous suivons le
tableau des catégories, définition structurante utilisée par toutes les
autres questions — et nous signalons la contradiction, puisqu'analyser le
standard et ses faiblesses est précisément la demande.</p>

<h3>2.3 La hiérarchie des justifications</h3>

<p>Face à chaque zone non définie, nos décisions se classent en trois
niveaux d'autorité :</p>

<table>
<tr><th>Niveau</th><th>Autorité</th><th>Points</th></tr>
<tr><td><b>1 — le texte tranche</b></td><td>conformité directe</td>
<td>8 (marqueur, structure des blocs, catégories, polarités noir et blanc
et niveaux de gris, composantes des pixels couleurs, placement de la
palette, taille de la palette)</td></tr>
<tr><td><b>2 — le fichier peut nous le dire</b></td><td>détection</td>
<td><b>1</b> : l'ordre des octets</td></tr>
<tr><td><b>3 — ni l'un ni l'autre ne parlent</b></td><td>décision
héritée ou argumentée, documentée</td>
<td>≈ 32 (ordre des bits, bourrage, composantes de palette, politique de
blocs, affichage, ligne de commande, huit mesures de sécurité…)</td></tr>
</table>

<h3>2.4 Le principe directeur : détecter ou décider</h3>

<blockquote><b>Détecter quand le fichier peut nous le dire ; décider et
justifier quand il ne peut pas.</b></blockquote>

<p>La détection est réservée au seul point où l'information existe dans le
fichier : l'ordre des octets (section 3.3). Partout ailleurs, la décision
unique documentée est la réponse. Deux points sont même
<b>indétectables par construction</b> : l'ordre des bits (deux fichiers aux
octets identiques rendent deux images différentes, rien dans le format ne
les distingue) et l'ordre des canaux (un fichier aux canaux permutés,
comme l'écrit le format BMP, s'affiche sans aucune erreur possible). Pour
l'ordre des bits, nous héritons de la règle du standard parent : le sujet
définit lui-même Mini-PNG comme une version simplifiée du PNG et renvoie à
la RFC 2083 ; le PNG range les pixels en commençant par le bit de poids
fort. C'est le choix le plus logique disponible, et nous l'assumons.</p>

<h2 id="impl">3. Choix d'implémentation</h2>

<h3>3.1 Architecture</h3>

<p>Six modules, chacun une responsabilité : le cœur (analyse des octets,
sans aucune entrée/sortie ni affichage — donc testable sur n'importe
quels octets), l'affichage terminal, l'écriture de fichiers, la police de
génération, le mode progressif, et le module principal qui aiguille les
modes et charge les fichiers. Le module principal seul effectue les
entrées/sorties de fichiers ; aucune logique de format ne s'y trouve.</p>

<h3>3.2 Le parser : tout vérifier avant d'allouer</h3>

<p>Le cœur travaille en deux passes sur un tampon en mémoire. La première
passe valide <b>toute</b> la structure — chaque bloc entier, exactement un
en-tête de 9 octets, des commentaires affichables, une palette conforme,
et surtout une quantité de pixels <b>exactement</b> égale à ce qu'annonce
l'en-tête — et ne <b>rien</b> alloue. L'allocation et la copie n'ont lieu
qu'ensuite. Un fichier mal formé ne peut donc jamais laisser un tampon à
moitié rempli : c'est la garantie de sûreté centrale du programme, prouvée
par l'audit (section 4.5).</p>

<h3>3.3 Détection de l'ordre des octets</h3>

<p>Puisque le format ne définit pas l'ordre des octets, les fichiers
little-endian et big-endian sont tous deux légaux. Le programme valide
d'abord en little-endian (le dialecte des échantillons et de toute machine
x86 ou ARM) ; si la structure complète échoue, il réessaie en big-endian ;
si les deux échouent, le fichier est corrompu et l'erreur du premier
essai est rapportée. La lecture des nombres se fait octet par octet, ce
qui rend le même exécutable identique sur toute architecture hôte,
petit ou gros-boutiste.</p>

<p>Une propriété garantit la solidité de cette détection : la longueur du
bloc H doit valoir exactement 9, ce qui rend chaque en-tête individuellement
dialecte-unique. Un fichier « polyglotte » construit à la main peut
néanmoins satisfaire les deux lectures complètes avec des images
différentes — les deux dialectes partitionnent différemment la même suite
d'octets. La règle est alors explicite : la priorité au little-endian
tranche, la détection reste déterministe, et le polyglotte (documenté,
avec sa fixture de test) relève de la construction délibérée, pas d'un
encodeur réel.</p>

<p>Le mode progressif impose un corollaire assumé : son premier bloc doit
être le H, car c'est le seul endroit où l'ordre des octets peut être
décidé — et un flux a de toute façon besoin des dimensions avant le
premier pixel. Le mode fichier, lui, reste permissif (un en-tête « au
milieu » du fichier est légal) : un parser mémoire peut se permettre de
re-parcourir, un flux non.</p>

<h3>3.4 Génération et police</h3>

<p>Le mode génération produit le fichier d'une lettre majuscule à partir
d'une police 8×10 dessinée pour le projet. Le glyphe du A est calé par le
test de conformité du sujet (la sortie attendue de l'exemple est
exécutoire) ; les vingt-cinq autres suivent le même style. L'écriture
utilise la création exclusive : le programme refuse d'écraser un fichier
existent ou de suivre un lien symbolique — un fichier planté ne peut donc
jamais faire tronquer autre chose que lui-même. En cas d'échec en cours
d'écriture, le fichier partiel est supprimé.</p>

<h3>3.5 Sérialisation (question ouverte)</h3>

<p>Le sujet demande d'« expliquer et implémenter une méthode permettant de
sérialiser » sans en prescrire aucune. Notre interprétation :
l'<b>affichage progressif d'un flux qui arrive par morceaux</b>. La
motivation du sujet parle de bande passante et d'arrivée partielle
(« donner d'abord une image floue ou incomplète et de l'affiner
petit-à-petit ») ; le format découpe déjà ses données en plusieurs blocs
D — le fichier est sa propre sérialisation, aucun changement de format
n'est nécessaire. Les pixels non encore reçus sont remplis de blanc
(pour une palette : par l'entrée 0). L'entrée standard est acceptée,
ce qui rend la méthode testable avec un vrai tuyau ralenti.</p>

<h3>3.6 Ligne de commande et erreurs</h3>

<p>Trois modes : lecture (avec redéfinition de palette à l'exécution,
syntaxe <b>index=r,g,b</b> répétable), génération, flux progressif. Tout
échec affiche un message spécifique sur la sortie d'erreur et rend un code
de retour non nul ; en interne, un catalogue de vingt codes distincts
distingue chaque mode de défaillance, et un diagnostic chiffré accompagne
les erreurs de quantité. Un échec d'écriture sur la sortie standard
(disque plein, tuyau fermé) fait échouer le programme : le succès n'est
jamais mensonger.</p>

<h2 id="secu">4. Sécurité et sûreté</h2>

<h3>4.1 Mesures défensives et leurs motivations</h3>

<table>
<tr><th>Risque</th><th>Mesure</th><th>Motivation</th></tr>
<tr><td>Fichier arbitrairement grand</td><td>plafond de 64 Mio</td>
<td>chargement complet en mémoire : sans plafond, épuisement de la
mémoire</td></tr>
<tr><td>Le « fichier » est un répertoire ou un tube</td>
<td>fichier régulier exigé</td><td>l'ouverture réussit quand même et la
taille obtenue est mensongère</td></tr>
<tr><td>Octets de contrôle dans un commentaire</td>
<td>ASCII affichable strict</td><td>les octets bruts vont au terminal :
une séquence d'échappement y serait une injection ; coût assumé : pas
d'accents</td></tr>
<tr><td>Octets de contrôle dans un message d'erreur</td>
<td>assainissement systématique</td><td>même classe d'attaque, via
l'affichage d'un type de bloc</td></tr>
<tr><td>Allocation ambiguë de taille nulle</td><td>contournement
explicite</td><td>un résultat nul ressemblerait à un échec d'allocation</td></tr>
<tr><td>Écrasement d'un fichier existant ou d'un lien planté</td>
<td>création exclusive</td><td>le générateur ne doit jamais tronquer autre
chose que lui-même</td></tr>
<tr><td>Sortie à moitié écrite</td><td>suppression du partiel, contrôle
de la sortie standard</td><td>ne jamais laisser un fichier ni un succès
mensonger</td></tr>
<tr><td>Dimensions délirantes</td><td>arithmétique 64 bits, plafond sur
les pixels annoncés</td><td>le débordement est prouvé impossible ; un flux
de 20 octets ne peut plus engager des gigaoctets</td></tr>
</table>

<h3>4.2 Démarche d'évaluation : un audit mené comme une attaque</h3>

<p>Plutôt que de seulement raisonner, nous avons attaqué : chaque constat
repose sur une preuve reproduite (charge construite, sortie mesurée, temps
et mémoire chronométrés), puis une seconde analyse a été menée <b>en
aveugle</b> — sans accès à nos conclusions — et ses constats vérifiés un à
un avant d'être retenus. Cette passe a inclus environ 4 900 exécutions
sous détecteurs d'erreurs mémoire et d'usage incorrect (fuzzing des deux
modes), et une analyse statique : aucune corruption mémoire, aucune fuite,
aucun signal anormal.</p>

<h3>4.3 Constats corrigés pendant l'audit</h3>

<p>Trois constats ont été découverts par l'audit et corrigés, avec un test
de non-régression chacun :</p>

<ul>
<li><b>Rejet à tort des images à palette multi-blocs</b> en mode progressif :
le contrôle « la palette précède directement le premier bloc de données »
était appliqué à chaque bloc au lieu du premier — notre propre échantillon
à palette devenait illisible en flux. Corrigé et couvert par un test.</li>
<li><b>Allocation sur la seule foi de l'en-tête</b> en mode progressif :
vingt octets déclarant dix mille pixels sur dix mille engageaient cent
méga-octets avant toute donnée. Un plafond de 64 Mio sur les pixels
annoncés (miroir du plafond d'entrée du mode fichier) ramène le même essai
à 1,25 Mio de mémoire.</li>
<li><b>Succès mensonger malgré un échec d'écriture</b> : une sortie vers un
périphérique plein rendait un code de succès. L'état de la sortie standard
est désormais vérifié avant de rendre le succès.</li>
</ul>

<h3>4.4 Risques résiduels, assumés et documentés</h3>

<p>Le risque dominant est la <b>disponibilité</b>, jamais la corruption :
toutes nos défenses visent les fichiers mal formés, et ce qui passe est un
fichier <b>bien formé</b>. Constats documentés plutôt que corrigés, chacun
avec sa reproduction mesurée :</p>

<ul>
<li><b>Bombe à commentaires :</b> un fichier valide de 63 Mio rempli de
blocs de commentaire vides occupe environ 410 Mio de mémoire (une
structure de 16 octets par bloc de 3 octets) et imprime 22 millions de
lignes. Le plafond d'entrée borne le risque absolu.</li>
<li><b>Amplification du flux :</b> chaque bloc de données redessine toute
l'image avec une pause de 100 ms ; un flux hostile peut transformer une
entrée minuscule en heures de rendu (mesuré : 251 Kio → 254 Mio de
sortie).</li>
<li><b>Flux sans fin :</b> un « serveur » qui n'envoie jamais la fin
maintient la boucle de dessin indéfiniment — la nature même du
streaming.</li>
<li><b>Polyglotte :</b> la substitution d'image décrite en 3.3, déterministe
et bornée par la priorité little-endian.</li>
<li><b>Canaux permutés :</b> un fichier écrit à la manière du BMP
s'affiche aux canaux près, sans erreur possible — une limite du format,
héritée par tout encodeur conforme.</li>
</ul>

<h3>4.5 Défenses prouvées</h3>

<p>Chaque attaque suivante a été réellement tentée et proprement rejetée
(message précis, code d'échec, aucune allocation inutile) :</p>

<table>
<tr><th>Attaque</th><th>Verdict</th></tr>
<tr><td>Dimensions maximales (les quatre catégories)</td><td>rejet avant
toute allocation</td></tr>
<tr><td>Longueur de bloc maximale, blocs inconnus, octets orphelins</td>
<td>rejet</td></tr>
<tr><td>Fichiers mal formés volumineux</td><td>aucune allocation au-delà
du tampon d'entrée</td></tr>
<tr><td>Contrainte mémoire stricte</td><td>échec propre, message
d'erreur</td></tr>
<tr><td>Injection de séquences de terminal (commentaires et messages)</td>
<td>filtrée et assainie</td></tr>
<tr><td>Indices de palette hors bornes (palette de 1 à 256 entrées)</td>
<td>rejet du fichier</td></tr>
<tr><td>Bloc de données coupant un pixel en deux</td><td>reconstitué à
l'identique par la concaténation</td></tr>
<tr><td>Fichier lu pendant son écriture</td><td>erreur propre, pas de
corruption silencieuse</td></tr>
<tr><td>Chaînes de format</td><td>tous les formats sont des
littéraux</td></tr>
<tr><td>Génération des 26 lettres (quatre modes)</td><td>104
aller-retours, rendu conforme bit à bit à la police</td></tr>
</table>

<h2 id="comportement">5. Comportement du programme</h2>

<p>Le programme se compile par <b>make</b> et forme l'exécutable unique.
Sans argument, il affiche son usage ; tout échec rend un code non nul avec
un message explicite.</p>

<ul>
<li><b>Lecture :</b> les dimensions, la catégorie, puis chaque commentaire
sont affichés, suivis du rendu — croix et espaces en noir et blanc, fond
coloré par pixel sinon (deux espaces par pixel pour des cellules quasi
carrées, remise à zéro en fin de ligne pour ne pas colorer l'invite).
Exemple sur le fichier du sujet : largeur 8, hauteur 10, catégorie 0,
commentaire « La lettre A », puis la lettre.</li>
<li><b>Génération :</b> une lettre majuscule produit son fichier ; une
option choisit niveaux de gris, couleurs ou palette.</li>
<li><b>Flux :</b> l'image se dessine au fil de l'arrivée des blocs de
données, l'entrée standard étant acceptée comme source.</li>
</ul>

<p>La <b>portabilité</b> est traitée : lecture des nombres octet par octet
(le même exécutable est identique sur tout hôte, petit ou gros-boutiste),
aucune dépendance externe, compilation vérifiée sans avertissement avec
les options strictes.</p>

<h2 id="repro">6. Vérification et reproductibilité</h2>

<p>Une suite de régression s'exécute par <b>make test</b> : elle couvre
chaque échantillon du corpus, l'identité de sortie entre les deux ordres
d'octets, les 104 aller-retours de génération A–Z dans les quatre
catégories, la redéfinition de palette, les cas d'erreur générés, le mode
progressif (y compris l'image à palette multi-blocs), le polyglotte et
l'assainissement des messages. Chaque correctif de l'audit est couvert par
un test qui l'a vu échouer avant d'être corrigé. Des fixtures dédiées
versionnées documentent les cas limites : fichier big-endian, polyglotte,
image dégénérée, bloc non imprimable, et la palette P8C multi-blocs.</p>

<p>La méthodologie de développement elle-même était itérative et prouvée :
chaque fonctionnalité écrite après son test, chaque revue indépendante
vérifiée avant d'être acceptée — y compris un faux positif de l'analyse
externe, documenté, qui illustre pourquoi chaque constat doit être
reproduit avant d'être cru.</p>

<h2 id="recul">7. Prise de recul et conclusion</h2>

<p>Ce projet avait deux objets : un format et une discipline. Le format
s'est révélé être un terrain d'analyse plus riche que prévu : huit points
où le texte tranche, un seul où le fichier peut se dire lui-même — et que
nous détectons —, une trentaine où ni l'un ni l'autre ne parlent, une
contradiction interne du sujet, et deux ambiguïtés indécidables par
construction. La réponse à ce sous-défini n'était pas de deviner mais de
<b>classer</b> : détecter ce qui est détectable, hériter du standard
parent (que le sujet cite lui-même) pour ce qui ne l'est pas, argumenter
à partir du texte pour le reste, et tout écrire.</p>

<p>La discipline, elle, a porté ses fruits de façon mesurable : un audit
mené comme une attaque n'a trouvé aucune corruption mémoire en près de
cinq mille exécutions instrumentées ; ce qu'il a trouvé — trois défauts
dont un bug fonctionnel — a été corrigé avec son test, et les risques
restants sont des choix assumés plutôt que des angles morts.</p>

<p>Si le format devait évoluer, trois ajouts suffiraient à éliminer
l'essentiel de l'ambiguïté : un ordre des octets explicite (ne serait-ce
qu'une phrase), une convention de rangement des bits énoncée, et — pour
l'ordre des canaux — la même énumération dans la table de la palette que
dans celle des pixels. Jusqu'alors, la position défendue ici est simple :
<b>la seule tolérance que nous implémentons est celle que le fichier peut
prouver lui-même ; tout le reste est une décision héritée, argumentée et
documentée.</b></p>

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
