#include "font.h"

/*
 * Police 8x10 noir et blanc pour les lettres majuscules A-Z.
 * Chaque ligne tient sur un octet, le bit de poids fort est le pixel le plus
 * à gauche, 1 = noir et 0 = blanc. Le 'A' correspond à l'image d'exemple A.mp.
 */
static const unsigned char FONT[26][FONT_H] = {
    /* A */ {0x3c, 0x42, 0x81, 0x81, 0x81, 0xff, 0x81, 0x81, 0x81, 0x81},
    /* B */ {0xfc, 0x82, 0x82, 0x82, 0xfc, 0x82, 0x82, 0x82, 0x82, 0xfc},
    /* C */ {0x3c, 0x42, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x42, 0x3c},
    /* D */ {0xfc, 0x82, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x82, 0xfc},
    /* E */ {0xff, 0x80, 0x80, 0x80, 0xfc, 0x80, 0x80, 0x80, 0x80, 0xff},
    /* F */ {0xff, 0x80, 0x80, 0x80, 0xfc, 0x80, 0x80, 0x80, 0x80, 0x80},
    /* G */ {0x3c, 0x42, 0x80, 0x80, 0x80, 0x9f, 0x82, 0x82, 0x42, 0x3c},
    /* H */ {0x81, 0x81, 0x81, 0x81, 0xff, 0x81, 0x81, 0x81, 0x81, 0x81},
    /* I */ {0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xff},
    /* J */ {0x1f, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x82, 0x44, 0x38},
    /* K */ {0x82, 0x84, 0x88, 0x90, 0xe0, 0x90, 0x88, 0x84, 0x82, 0x82},
    /* L */ {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xff},
    /* M */ {0x81, 0xc3, 0xa5, 0x99, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81},
    /* N */ {0x81, 0xc1, 0xa1, 0x91, 0x89, 0x85, 0x83, 0x81, 0x81, 0x81},
    /* O */ {0x3c, 0x42, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3c},
    /* P */ {0xfc, 0x82, 0x81, 0x81, 0x82, 0xfc, 0x80, 0x80, 0x80, 0x80},
    /* Q */ {0x3c, 0x42, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x4a, 0x3d},
    /* R */ {0xfc, 0x82, 0x81, 0x81, 0x82, 0xfc, 0x88, 0x84, 0x82, 0x81},
    /* S */ {0x3c, 0x42, 0x80, 0x80, 0x40, 0x3c, 0x02, 0x01, 0x82, 0x7c},
    /* T */ {0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18},
    /* U */ {0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3c},
    /* V */ {0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x42, 0x24, 0x18},
    /* W */ {0x81, 0x81, 0x81, 0x81, 0x81, 0x99, 0x99, 0xa5, 0xc3, 0x81},
    /* X */ {0x81, 0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81, 0x81},
    /* Y */ {0x81, 0x81, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18},
    /* Z */ {0xff, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0xff},
};

const unsigned char* font_neb(char letter) {
    if (letter < 'A' || letter > 'Z') {
        return NULL;
    }
    return FONT[letter - 'A'];
}

/*
 * Version en niveaux de gris (NVG) d'une lettre, écrite dans `out`
 * (FONT_W * FONT_H octets, un octet par pixel, 0x00 = noir, 0xff = blanc).
 * Elle part de la matrice de bits noir et blanc ci-dessus et étend chaque
 * bit en un octet : les pixels blancs deviennent 0xff, les pixels noirs
 * prennent un gris qui s'éclaircit ligne après ligne (foncé en haut, clair
 * en bas) afin que les niveaux restent visibles. Renvoie 0 en cas de succès,
 * -1 si la lettre n'est pas prise en charge.
 */
int font_nvg(char letter, unsigned char* out) {
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int y = 0; y < FONT_H; y++) {
        /* Niveau de gris de la ligne : 0, 20, 40 ... 180 (un octet). */
        unsigned char shade = (unsigned char)(y * 20);

        for (int x = 0; x < FONT_W; x++) {
            /* Pixel le plus à gauche = bit de poids fort de l'octet. */
            int black = (rows[y] >> (7 - x)) & 1;
            out[y * FONT_W + x] = black ? shade : 0xff;
        }
    }
    return 0;
}

/*
 * Version en couleurs 24 bits (C24) d'une lettre, écrite dans `out`
 * (FONT_W * FONT_H * 3 octets). Les pixels blancs restent blancs, les pixels
 * noirs prennent une couleur qui varie selon leur position : le rouge diminue
 * vers le bas, le vert augmente vers la droite et le bleu augmente vers le bas.
 * Renvoie 0 en cas de succès, -1 si la lettre n'est pas prise en charge.
 */
int font_c24(char letter, unsigned char* out) {
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int y = 0; y < FONT_H; y++) {
        for (int x = 0; x < FONT_W; x++) {
            /* Pixel le plus à gauche = bit de poids fort de l'octet. */
            int black = (rows[y] >> (7 - x)) & 1;
            unsigned char* p = out + ((size_t)y * FONT_W + x) * 3;

            p[0] = black ? (unsigned char)(255 - y * 20) : 255;
            p[1] = black ? (unsigned char)(x * 32) : 255;
            p[2] = black ? (unsigned char)(y * 20) : 255;
        }
    }
    return 0;
}

/*
 * Version palette (P8C) d'une lettre. `palette` reçoit 256 entrées de gris
 * (256 * 3 octets) : l'entrée i vaut (i, i, i). `out` reçoit FONT_W * FONT_H
 * indices : les pixels blancs utilisent 255, les pixels noirs utilisent la
 * même nuance de gris par ligne que font_nvg(). Renvoie 0 en cas de succès,
 * -1 si la lettre n'est pas prise en charge.
 */
int font_p8c(char letter, unsigned char* palette, unsigned char* out) {
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int i = 0; i < 256; i++) {
        palette[i * 3] = (unsigned char)i;
        palette[i * 3 + 1] = (unsigned char)i;
        palette[i * 3 + 2] = (unsigned char)i;
    }

    for (int y = 0; y < FONT_H; y++) {
        unsigned char shade = (unsigned char)(y * 20);

        for (int x = 0; x < FONT_W; x++) {
            /* Pixel le plus à gauche = bit de poids fort de l'octet. */
            int black = (rows[y] >> (7 - x)) & 1;
            out[y * FONT_W + x] = black ? shade : 0xff;
        }
    }
    return 0;
}