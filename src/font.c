#include "font.h"

/*
 * 8x10 black & white font for the uppercase letters A-Z.
 * Each row is one byte, most significant bit is the leftmost pixel,
 * 1 = black and 0 = white. 'A' matches the sample image A.mp.
 */
static const unsigned char FONT[26][FONT_H] = {
    /* A */ { 0x3c, 0x42, 0x81, 0x81, 0x81, 0xff, 0x81, 0x81, 0x81, 0x81 },
    /* B */ { 0xfc, 0x82, 0x82, 0x82, 0xfc, 0x82, 0x82, 0x82, 0x82, 0xfc },
    /* C */ { 0x3c, 0x42, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x42, 0x3c },
    /* D */ { 0xfc, 0x82, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x82, 0xfc },
    /* E */ { 0xff, 0x80, 0x80, 0x80, 0xfc, 0x80, 0x80, 0x80, 0x80, 0xff },
    /* F */ { 0xff, 0x80, 0x80, 0x80, 0xfc, 0x80, 0x80, 0x80, 0x80, 0x80 },
    /* G */ { 0x3c, 0x42, 0x80, 0x80, 0x80, 0x9f, 0x82, 0x82, 0x42, 0x3c },
    /* H */ { 0x81, 0x81, 0x81, 0x81, 0xff, 0x81, 0x81, 0x81, 0x81, 0x81 },
    /* I */ { 0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xff },
    /* J */ { 0x1f, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x82, 0x44, 0x38 },
    /* K */ { 0x82, 0x84, 0x88, 0x90, 0xe0, 0x90, 0x88, 0x84, 0x82, 0x82 },
    /* L */ { 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xff },
    /* M */ { 0x81, 0xc3, 0xa5, 0x99, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81 },
    /* N */ { 0x81, 0xc1, 0xa1, 0x91, 0x89, 0x85, 0x83, 0x81, 0x81, 0x81 },
    /* O */ { 0x3c, 0x42, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3c },
    /* P */ { 0xfc, 0x82, 0x81, 0x81, 0x82, 0xfc, 0x80, 0x80, 0x80, 0x80 },
    /* Q */ { 0x3c, 0x42, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x4a, 0x3d },
    /* R */ { 0xfc, 0x82, 0x81, 0x81, 0x82, 0xfc, 0x88, 0x84, 0x82, 0x81 },
    /* S */ { 0x3c, 0x42, 0x80, 0x80, 0x40, 0x3c, 0x02, 0x01, 0x82, 0x7c },
    /* T */ { 0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18 },
    /* U */ { 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3c },
    /* V */ { 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x42, 0x42, 0x24, 0x18 },
    /* W */ { 0x81, 0x81, 0x81, 0x81, 0x81, 0x99, 0x99, 0xa5, 0xc3, 0x81 },
    /* X */ { 0x81, 0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81, 0x81 },
    /* Y */ { 0x81, 0x81, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18 },
    /* Z */ { 0xff, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0xff },
};

const unsigned char* font_neb(char letter)
{
    if (letter < 'A' || letter > 'Z') {
        return NULL;
    }
    return FONT[letter - 'A'];
}

/*
 * Grayscale (NVG) version of a letter, written into `out`
 * (FONT_W * FONT_H bytes, one byte per pixel, 0x00 = black, 0xff = white).
 * It starts from the black & white bitmap above and expands each bit into a
 * byte: white pixels become 0xff, black pixels become a gray that gets lighter
 * row after row (dark at the top, light at the bottom) so the levels are
 * visible. Returns 0 on success, -1 if the letter is not supported.
 */
int font_nvg(char letter, unsigned char* out)
{
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int y = 0; y < FONT_H; y++) {
        /* Gray level of this row: 0, 20, 40 ... 180 (fits in one byte). */
        unsigned char shade = (unsigned char) (y * 20);

        for (int x = 0; x < FONT_W; x++) {
            /* Leftmost pixel is the most significant bit of the row byte. */
            int black = (rows[y] >> (7 - x)) & 1;
            out[y * FONT_W + x] = black ? shade : 0xff;
        }
    }
    return 0;
}

/*
 * True colour (C24) version of a letter, written into `out`
 * (FONT_W * FONT_H * 3 bytes). White pixels stay white, black pixels get a
 * colour that varies with their position: red fades down, green grows to the
 * right and blue grows down. Returns 0 on success, -1 if not supported.
 */
int font_c24(char letter, unsigned char* out)
{
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int y = 0; y < FONT_H; y++) {
        for (int x = 0; x < FONT_W; x++) {
            /* Leftmost pixel is the most significant bit of the row byte. */
            int black = (rows[y] >> (7 - x)) & 1;
            unsigned char* p = out + ((size_t) y * FONT_W + x) * 3;

            p[0] = black ? (unsigned char) (255 - y * 20) : 255;
            p[1] = black ? (unsigned char) (x * 32) : 255;
            p[2] = black ? (unsigned char) (y * 20) : 255;
        }
    }
    return 0;
}

/*
 * Palette (P8C) version of a letter. `palette` receives 256 grey entries
 * (256 * 3 bytes): entry i is (i, i, i). `out` receives FONT_W * FONT_H
 * indices: white pixels use 255, black pixels use the same row shade as
 * font_nvg(). Returns 0 on success, -1 if the letter is not supported.
 */
int font_p8c(char letter, unsigned char* palette, unsigned char* out)
{
    const unsigned char* rows = font_neb(letter);
    if (rows == NULL) {
        return -1;
    }

    for (int i = 0; i < 256; i++) {
        palette[i * 3] = (unsigned char) i;
        palette[i * 3 + 1] = (unsigned char) i;
        palette[i * 3 + 2] = (unsigned char) i;
    }

    for (int y = 0; y < FONT_H; y++) {
        unsigned char shade = (unsigned char) (y * 20);

        for (int x = 0; x < FONT_W; x++) {
            /* Leftmost pixel is the most significant bit of the row byte. */
            int black = (rows[y] >> (7 - x)) & 1;
            out[y * FONT_W + x] = black ? shade : 0xff;
        }
    }
    return 0;
}