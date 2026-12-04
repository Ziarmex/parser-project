#ifndef FONT_H_INCLUDED
#define FONT_H_INCLUDED

#include <stddef.h>
#include <stdint.h>

#define FONT_W 8
#define FONT_H 10

/*
 * Renvoie la matrice de bits noir et blanc (NEB) 8x10 d'une lettre majuscule :
 * FONT_H octets, 1 bit par pixel, bit de poids fort en premier, une ligne
 * après l'autre. Renvoie NULL si la lettre n'est pas prise en charge.
 */
const unsigned char* font_neb(char letter);

int font_nvg(char letter, unsigned char* out);

/*
 * Version en couleurs 24 bits (C24) d'une lettre, écrite dans `out`
 * (FONT_W * FONT_H * 3 octets, trois octets par pixel). Les pixels blancs
 * restent blancs, les pixels noirs prennent une couleur qui varie sur toute
 * la lettre.
 * Renvoie 0 en cas de succès, -1 si la lettre n'est pas prise en charge.
 */
int font_c24(char letter, unsigned char* out);

/*
 * Version palette (P8C) d'une lettre. `palette` reçoit 256 entrées de gris
 * (256 * 3 octets) : l'entrée i est la couleur (i, i, i). `out` reçoit
 * FONT_W * FONT_H indices de palette, un octet par pixel.
 * Renvoie 0 en cas de succès, -1 si la lettre n'est pas prise en charge.
 */
int font_p8c(char letter, unsigned char* palette, unsigned char* out);

#endif /* FONT_H_INCLUDED */
