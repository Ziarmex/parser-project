#ifndef STREAM_H
#define STREAM_H

#include <stdio.h>

/*
 * Lit une image Mini-PNG depuis un flux ouvert, bloc par bloc, et l'affiche
 * au fur et à mesure que les blocs D arrivent. Aucun déplacement n'est
 * effectué : l'analyseur conserve un petit état (en-tête, palette, pixels
 * reçus jusqu'ici) et redessine l'image après chaque bloc de données.
 *
 * Renvoie 0 en cas de succès, -1 en cas d'erreur.
 */
int stream_display(FILE* in);

#endif /* STREAM_H */
