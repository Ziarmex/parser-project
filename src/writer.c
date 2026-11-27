#include "writer.h"

#include <stdio.h>
#include <string.h>

/* Write a 16-bit little-endian value. Returns 0 on success, -1 on error. */
static int put_le16(FILE* f, uint16_t v)
{
    unsigned char b[2] = {
        (unsigned char) (v & 0xff),
        (unsigned char) ((v >> 8) & 0xff),
    };
    return fwrite(b, 1, sizeof(b), f) == sizeof(b) ? 0 : -1;
}

/* Write a block: [type:1][length:2][content:length]. */
static int put_block(FILE* f, char type, const unsigned char* content, size_t len)
{
    unsigned char t = (unsigned char) type;

    /* The length field is only 2 bytes: refuse what does not fit. */
    if (len > UINT16_MAX) {
        return -1;
    }

    if (fwrite(&t, 1, 1, f) != 1) {
        return -1;
    }
    if (put_le16(f, (uint16_t) len) != 0) {
        return -1;
    }
    if (len > 0 && fwrite(content, 1, len, f) != len) {
        return -1;
    }
    return 0;
}

/* Black & white image: same as mpng_write() with category 0 (NEB). */
int mpng_write_neb(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment)
{
    return mpng_write(filename, largeur, hauteur, 0, pixels, pixels_len,
                      comment);
}

/* Write the magic number, H, C, optional P and D blocks. */
static int write_image(const char* filename, uint32_t largeur,
                       uint32_t hauteur, uint8_t categorie,
                       const unsigned char* palette, size_t palette_len,
                       const unsigned char* pixels, size_t pixels_len,
                       const char* comment)
{
    // "x" = exclusive create (O_CREAT | O_EXCL): fail if the path already
    // exists. That also refuses to follow a symlink, so a planted
    // "A.mp -> /some/important/file" can never be truncated. We return
    // here without touching the path, so we only ever delete a file we
    // created ourselves (see the cleanup below).
    FILE* f = fopen(filename, "wbx");
    if (!f) {
        perror(filename);
        return -1;
    }

    int rc = -1;

    if (fwrite("Mini-PNG", 1, 8, f) != 8) {
        goto done;
    }

    /* H block: largeur (4), hauteur (4), categorie (1). */
    unsigned char h[9];
    h[0] = (unsigned char) (largeur & 0xff);
    h[1] = (unsigned char) ((largeur >> 8) & 0xff);
    h[2] = (unsigned char) ((largeur >> 16) & 0xff);
    h[3] = (unsigned char) ((largeur >> 24) & 0xff);
    h[4] = (unsigned char) (hauteur & 0xff);
    h[5] = (unsigned char) ((hauteur >> 8) & 0xff);
    h[6] = (unsigned char) ((hauteur >> 16) & 0xff);
    h[7] = (unsigned char) ((hauteur >> 24) & 0xff);
    h[8] = categorie;
    if (put_block(f, 'H', h, sizeof(h)) != 0) {
        goto done;
    }

    if (comment != NULL) {
        if (put_block(f, 'C', (const unsigned char*) comment, strlen(comment)) != 0) {
            goto done;
        }
    }

    /* Palette entries go directly before the first D block (P8C images). */
    if (palette != NULL) {
        if (put_block(f, 'P', palette, palette_len) != 0) {
            goto done;
        }
    }

    /* A block length is 16 bits, so large images need several D blocks. */
    size_t written = 0;
    do {
        size_t chunk = pixels_len - written;
        if (chunk > UINT16_MAX) {
            chunk = UINT16_MAX;
        }
        if (put_block(f, 'D', pixels + written, chunk) != 0) {
            goto done;
        }
        written += chunk;
    } while (written < pixels_len);

    rc = 0;

done:
    if (fclose(f) != 0) {
        rc = -1;
    }
    // Do not leave a truncated / half-written file behind.
    if (rc != 0) {
        remove(filename);
    }
    return rc;
}

/* Generic writer: the category (0 = NEB, 1 = NVG...) goes in the H block. */
int mpng_write(const char* filename, uint32_t largeur, uint32_t hauteur,
               uint8_t categorie, const unsigned char* pixels,
               size_t pixels_len, const char* comment)
{
    return write_image(filename, largeur, hauteur, categorie, NULL, 0, pixels,
                       pixels_len, comment);
}

/* Palette writer: category 3 (P8C), with a P block before the D block. */
int mpng_write_p8c(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* palette, size_t palette_len,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment)
{
    if (palette_len == 0 || palette_len > 256 * 3 || palette_len % 3 != 0) {
        return -1;
    }
    return write_image(filename, largeur, hauteur, 3, palette, palette_len,
                       pixels, pixels_len, comment);
}
