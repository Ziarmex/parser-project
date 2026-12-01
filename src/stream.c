#include "stream.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "display.h"

/* Upper bound on the pixel bytes a stream may announce. Mirrors the
 * file-mode 64 MiB input cap: a legal file can never carry more pixel
 * data than that, so a header announcing more is hostile or pointless.
 * Without it, a 20-byte stream could commit gigabytes on malloc(). */
#define MAX_PIXEL_BYTES ((uint64_t) 64 * 1024 * 1024)

// Read a 16-bit / 32-bit integer in the byte order detected at the first
// block. The framework does not define the endianness of the length and
// dimension fields; a stream decides it once, from the H block.
static uint16_t read_u16(const unsigned char* p, int big)
{
    if (big) {
        return (uint16_t) (((uint16_t) p[0] << 8) | (uint16_t) p[1]);
    }
    return (uint16_t) (p[0] | ((uint16_t) p[1] << 8));
}

static uint32_t read_u32(const unsigned char* p, int big)
{
    if (big) {
        return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16)
               | ((uint32_t) p[2] << 8) | (uint32_t) p[3];
    }
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16)
           | ((uint32_t) p[3] << 24);
}

static int is_printable_ascii(unsigned char c)
{
    return c >= 0x20 && c <= 0x7E;
}

static char safe_block_type(unsigned char c)
{
    return is_printable_ascii(c) ? (char) c : '?';
}

// Redraw the pixels received so far. Missing pixels are the initial colour
// (white, except for paletted images where they are palette entry 0).
static void draw(const unsigned char* pixels, size_t pixels_len, uint32_t largeur,
                 uint32_t hauteur, uint8_t categorie,
                 const unsigned char* palette, unsigned int palette_colors)
{
    printf("\x1b[H\x1b[2J"); // home + clear screen

    if (categorie == 0) {
        display_neb(largeur, hauteur, pixels, pixels_len);
    } else if (categorie == 1) {
        display_nvg(largeur, hauteur, pixels, pixels_len);
    } else if (categorie == 2) {
        display_c24(largeur, hauteur, pixels, pixels_len);
    } else if (categorie == 3) {
        display_p8c(largeur, hauteur, pixels, pixels_len, palette,
                    palette_colors);
    }

    fflush(stdout);
    usleep(100000); // simulate the time it takes for the next block to arrive
}

int stream_display(FILE* in)
{
    uint32_t largeur = 0;
    uint32_t hauteur = 0;
    uint8_t categorie = 0;
    int big = -1; /* byte order, decided by the first block (the H block) */

    unsigned char palette[256 * 3];
    unsigned int palette_colors = 0;

    unsigned char* pixels = NULL;
    size_t pixels_len = 0;
    size_t received = 0;

    int seen_header = 0;
    int seen_palette = 0;
    int seen_data = 0;
    int first_block = 1;
    char last_type = 0;
    int rc = -1;

    char magic[8];
    if (fread(magic, 1, sizeof(magic), in) != sizeof(magic)
        || memcmp(magic, "Mini-PNG", 8) != 0) {
        fprintf(stderr, "Not a Mini-PNG file\n");
        goto done;
    }

    for (;;) {
        unsigned char block_header[3];
        size_t got = fread(block_header, 1, sizeof(block_header), in);

        if (got == 0) {
            break; // clean end of stream
        }
        if (got != sizeof(block_header)) {
            fprintf(stderr, "Truncated block header\n");
            goto done;
        }

        char type = (char) block_header[0];

        /* The header must come first: a stream cannot know what to do with
         * earlier blocks, and their lambda could not even be read before
         * the byte order is decided. The file parser stays permissive. */
        if (first_block && type != 'H') {
            fprintf(stderr, "H block must be the first block\n");
            goto done;
        }
        first_block = 0;

        /* Decide the byte order from the H block: its lambda is exactly 9
         * in the encoder's own dialect, whichever it is. */
        if (type == 'H' && big < 0) {
            uint16_t le = (uint16_t) (block_header[1]
                                      | ((uint16_t) block_header[2] << 8));
            uint16_t be = (uint16_t) (((uint16_t) block_header[1] << 8)
                                      | block_header[2]);
            if (le == 9) {
                big = 0;
            } else if (be == 9) {
                big = 1;
            }
        }

        uint16_t lambda = big >= 0 ? read_u16(block_header + 1, big) : 0;

        unsigned char* content = malloc(lambda > 0 ? lambda : 1);
        if (content == NULL) {
            perror("malloc");
            goto done;
        }

        if (lambda > 0 && fread(content, 1, lambda, in) != lambda) {
            fprintf(stderr, "Truncated block '%c'\n",
                    safe_block_type((unsigned char) type));
            free(content);
            goto done;
        }

        if (type == 'H') {
            if (seen_header) {
                fprintf(stderr, "Multiple H blocks\n");
                free(content);
                goto done;
            }
            if (lambda != 9) {
                fprintf(stderr, "H block must contain exactly 9 bytes\n");
                free(content);
                goto done;
            }

            largeur = read_u32(content, big);
            hauteur = read_u32(content + 4, big);
            categorie = content[8];

            if (categorie > 3) {
                fprintf(stderr, "Unknown pixel category %u\n", categorie);
                free(content);
                goto done;
            }

            // Work out how many pixel bytes the final image will have.
            uint64_t nb_pixels = (uint64_t) largeur * hauteur;
            uint64_t expected;

            if (categorie == 0) {
                expected = (nb_pixels + 7) / 8;
            } else if (categorie == 1 || categorie == 3) {
                expected = nb_pixels;
            } else {
                if (nb_pixels > UINT64_MAX / 3) {
                    fprintf(stderr, "Image too large\n");
                    free(content);
                    goto done;
                }
                expected = nb_pixels * 3;
            }

            if (expected > SIZE_MAX || expected > MAX_PIXEL_BYTES) {
                fprintf(stderr, "Image too large\n");
                free(content);
                goto done;
            }

            pixels_len = (size_t) expected;
            pixels = malloc(pixels_len > 0 ? pixels_len : 1);
            if (pixels == NULL) {
                perror("malloc");
                free(content);
                goto done;
            }

            // NEB/NVG/C24 start white; palette indices start at entry 0.
            memset(pixels, (categorie == 1 || categorie == 2) ? 0xff : 0,
                   pixels_len);
            seen_header = 1;
        } else if (type == 'C') {
            // The spec says comments are printable; reject anything else even
            // though this mode never prints them.
            for (uint16_t i = 0; i < lambda; i++) {
                if (!is_printable_ascii(content[i])) {
                    fprintf(stderr, "C block contains a non-printable byte\n");
                    free(content);
                    goto done;
                }
            }
        } else if (type == 'P') {
            if (seen_data) {
                fprintf(stderr, "P block after D block\n");
                free(content);
                goto done;
            }
            if (seen_palette) {
                fprintf(stderr, "Multiple P blocks\n");
                free(content);
                goto done;
            }
            if (lambda == 0 || lambda % 3 != 0 || lambda > sizeof(palette)) {
                fprintf(stderr, "Invalid P block size\n");
                free(content);
                goto done;
            }

            palette_colors = lambda / 3;
            memcpy(palette, content, lambda);
            seen_palette = 1;
        } else if (type == 'D') {
            if (!seen_header) {
                fprintf(stderr, "D block before H block\n");
                free(content);
                goto done;
            }
            /* P must directly precede the FIRST D block only: after it,
             * any number of D blocks is legal (multi-block images). */
            if (categorie == 3 && !seen_data
                && (!seen_palette || last_type != 'P')) {
                fprintf(stderr,
                        "P block must directly precede the first D block\n");
                free(content);
                goto done;
            }
            if (categorie != 3 && seen_palette) {
                fprintf(stderr, "Unexpected P block\n");
                free(content);
                goto done;
            }
            if ((size_t) lambda > pixels_len - received) {
                fprintf(stderr, "Too much pixel data\n");
                free(content);
                goto done;
            }

            if (categorie == 3) {
                for (uint16_t i = 0; i < lambda; i++) {
                    if (content[i] >= palette_colors) {
                        fprintf(stderr,
                                "Invalid palette index %u (palette has %u colours)\n",
                                content[i], palette_colors);
                        free(content);
                        goto done;
                    }
                }
            }

            memcpy(pixels + received, content, lambda);
            received += lambda;
            seen_data = 1;

            draw(pixels, pixels_len, largeur, hauteur, categorie, palette,
                 palette_colors);
        } else {
            fprintf(stderr, "Unknown block type '%c'\n",
                    safe_block_type((unsigned char) type));
            free(content);
            goto done;
        }

        last_type = type;
        free(content);
    }

    if (ferror(in)) {
        perror("fread");
        goto done;
    }

    if (!seen_header) {
        fprintf(stderr, "No H block found\n");
        goto done;
    }
    if (!seen_data) {
        fprintf(stderr, "No D block found\n");
        goto done;
    }
    if (categorie == 3 && !seen_palette) {
        fprintf(stderr, "P block must directly precede the first D block\n");
        goto done;
    }
    if (categorie != 3 && seen_palette) {
        fprintf(stderr, "Unexpected P block\n");
        goto done;
    }
    if (received != pixels_len) {
        fprintf(stderr,
                "Wrong amount of pixel data: expected %zu bytes, got %zu\n",
                pixels_len, received);
        goto done;
    }

    /* Same policy as file mode: never report success if the image could
     * not actually be written out (full disk, closed pipe). */
    if (fflush(stdout) != 0 || ferror(stdout)) {
        perror("stdout");
        goto done;
    }

    rc = 0;

done:
    free(pixels);
    return rc;
}
