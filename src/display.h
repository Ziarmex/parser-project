#ifndef DISPLAY_H
#define DISPLAY_H

#include <stddef.h>
#include <stdint.h>

/*
 * Display a black & white (NEB) image on stdout.
 *
 * pixels holds the concatenated contents of the D blocks: one bit per pixel,
 * most significant bit first, pixels stored left to right then top to bottom.
 * A bit set to 1 is a black pixel (printed as 'X'), 0 is white (a space).
 */
void display_neb(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

void display_nvg(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

/*
 * Display a 24-bit colour (C24) image on stdout.
 *
 * pixels holds the concatenated contents of the D blocks: 3 bytes per pixel
 * (red, green, blue), stored left to right then top to bottom.
 */
void display_c24(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len);

/*
 * Display a palette (P8C) image on stdout.
 *
 * pixels holds one palette index per pixel (the concatenated D blocks).
 * `palette` holds `palette_colors` entries of 3 bytes (red, green, blue).
 * Indices must be smaller than `palette_colors`.
 */
void display_p8c(uint32_t largeur, uint32_t hauteur,
                 const unsigned char* pixels, size_t pixels_len,
                 const unsigned char* palette, unsigned int palette_colors);

#endif /* DISPLAY_H */
