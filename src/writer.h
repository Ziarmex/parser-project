#ifndef WRITER_H
#define WRITER_H

#include <stddef.h>
#include <stdint.h>

/*
 * Écrit une image Mini-PNG en noir et blanc (NEB) dans `filename`.
 *
 * `pixels` contient 1 bit par pixel, bit de poids fort en premier, stocké de
 * gauche à droite puis de haut en bas (le contenu concaténé du bloc D).
 * `comment` est une chaîne optionnelle terminée par NUL (NULL pour omettre le
 * bloc C).
 *
 * Renvoie 0 en cas de succès, une valeur non nulle en cas d'erreur.
 */

int mpng_write(const char* filename, uint32_t largeur, uint32_t hauteur,
               uint8_t categorie, const unsigned char* pixels,
               size_t pixels_len, const char* comment);

int mpng_write_neb(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment);

/*
 * Écrit une image Mini-PNG à palette (P8C) dans `filename`.
 *
 * `palette` contient `palette_len` octets, soit n couleurs de 3 octets chacune
 * (1 <= n <= 256) ; elle est écrite dans un bloc P juste avant le bloc D.
 * `pixels` contient un index de palette par pixel (w * h octets).
 * `comment` est une chaîne optionnelle terminée par NUL (NULL pour omettre le
 * bloc C).
 *
 * Renvoie 0 en cas de succès, une valeur non nulle en cas d'erreur.
 */
int mpng_write_p8c(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* palette, size_t palette_len,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment);

#endif /* WRITER_H */
