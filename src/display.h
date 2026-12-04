#ifndef DISPLAY_H
#define DISPLAY_H

#include <stddef.h>
#include <stdint.h>

/*
 * Affiche une image noir et blanc (NEB) sur la sortie standard.
 *
 * pixels contient le contenu concaténé des blocs D : un bit par pixel,
 * bit de poids fort en premier, les pixels étant stockés de gauche à droite
 * puis de haut en bas.
 * Un bit à 1 est un pixel noir (affiché par 'X'), 0 est blanc (une espace).
 */
void display_neb(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

void display_nvg(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

/*
 * Affiche une image en couleurs 24 bits (C24) sur la sortie standard.
 *
 * pixels contient le contenu concaténé des blocs D : 3 octets par pixel
 * (rouge, vert, bleu), stockés de gauche à droite puis de haut en bas.
 */
void display_c24(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

/*
 * Affiche une image à palette (P8C) sur la sortie standard.
 *
 * pixels contient un indice de palette par pixel (les blocs D concaténés).
 * `palette` contient `palette_colors` entrées de 3 octets (rouge, vert, bleu).
 * Les indices doivent être inférieurs à `palette_colors`.
 */
void display_p8c(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len,
                 const unsigned char* palette, unsigned int palette_colors);

#endif /* DISPLAY_H */
