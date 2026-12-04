#include "parser.h"
#include <stdlib.h>
#include <string.h>

#define MPNG_MAGIC     "Mini-PNG"
#define MPNG_MAGIC_LEN 8
#define BLOCK_HEAD_LEN 3 /* type (1 byte) + length lambda (2 bytes) */
#define HEADER_LEN     9 /* H block: 4 + 4 + 1 bytes                */

// Read a 16-bit / 32-bit integer byte by byte, in either byte order. The
// framework does not define the endianness of the length and dimension
// fields, so files exist in both dialects; mpng_parse() detects which one
// the encoder used. Unlike a pointer cast, this is safe on unaligned
// addresses and gives the same result on every CPU (x86_64, ARM...).
static uint16_t read_u16(const unsigned char* p, int big) {
    if (big) {
        return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
    }
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const unsigned char* p, int big) {
    if (big) {
        return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
               ((uint32_t)p[2] << 8) | (uint32_t)p[3];
    }
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

// 1 if the byte is printable ASCII (0x20..0x7E). Anything else (ESC, BEL,
// newline, NUL, bytes >= 0x80...) could drive the terminal if printed raw.
static int is_printable_ascii(unsigned char c) {
    return c >= 0x20 && c <= 0x7E;
}

/* Number of pixel bytes the H block calls for. Shared by the pre-allocation
 * check in validate_and_measure() and the final defensive check below. */
static enum mpng_status expected_pixel_bytes(uint8_t categorie,
                                             uint32_t largeur, uint32_t hauteur,
                                             uint64_t* expected);

void mpng_free(struct mpng* img) {
    free(img->pixels);
    free(img->comments);
    img->pixels = NULL;
    img->pixels_len = 0;
    img->comments = NULL;
    img->n_comments = 0;
    img->has_header = 0;
    img->largeur = 0;
    img->hauteur = 0;
    img->categorie = 0;
    img->big_endian = 0;
    img->palette_colors = 0;
    /* diag is deliberately kept: the caller reads it after a failed parse. */
}

/* A block type is printed in error messages. Never pass an arbitrary byte to
 * printf(); an ESC or other control byte could manipulate the terminal. */
static char safe_block_type(unsigned char c) {
    return is_printable_ascii(c) ? (char)c : '?';
}

// Single validation/measurement pass, in one given byte order (big = 0 for
// little-endian, 1 for big-endian). This is the ONLY place that decides
// whether the block structure is legal; mpng_parse() afterwards only copies
// the bytes this pass has already accepted. Everything is checked before any
// allocation, so a malformed file can never leave a half-filled buffer behind.
static enum mpng_status
validate_and_measure(const unsigned char* buf, size_t len, int big,
                     struct mpng* out, size_t* pixels_total, size_t* n_comments,
                     struct mpng_diag* diag) {
    size_t pos = MPNG_MAGIC_LEN;
    int seen_header = 0;
    int seen_data = 0;
    int seen_palette = 0;
    int palette_before_data = 0;
    char last_type = 0;

    *pixels_total = 0;
    *n_comments = 0;
    out->palette_colors = 0;

    /* The magic is present but not a single block follows it. */
    if (len == MPNG_MAGIC_LEN) {
        return MPNG_ERR_NO_HEADER;
    }

    while (pos < len) {
        char type;
        uint16_t lambda;
        const unsigned char* content;

        /* One or two stray bytes after the last complete block. */
        if (len - pos < BLOCK_HEAD_LEN) {
            diag->block_type = safe_block_type(buf[pos]);
            return MPNG_ERR_TRAILING_BYTES;
        }

        type = (char)buf[pos];
        lambda = read_u16(buf + pos + 1, big);
        content = buf + pos + BLOCK_HEAD_LEN;

        /* The block content must fit inside the file. */
        if ((size_t)lambda > len - pos - BLOCK_HEAD_LEN) {
            diag->block_type = safe_block_type((unsigned char)type);
            return MPNG_ERR_TRUNCATED;
        }

        switch (type) {
        case 'H':
            /* Exactly one H. Its position is free: C and D may precede it. */
            if (seen_header) {
                return MPNG_ERR_DUPLICATE_HEADER;
            }
            /* Be strict: 9 bytes, no undefined trailing bytes in H. */
            if (lambda != HEADER_LEN) {
                return MPNG_ERR_HEADER_LEN;
            }
            if (content[8] > MPNG_CAT_P8C) {
                return MPNG_ERR_BAD_CATEGORY;
            }
            seen_header = 1;
            out->has_header = 1;
            out->largeur = read_u32(content, big);
            out->hauteur = read_u32(content + 4, big);
            out->categorie = content[8];
            break;

        case 'C':
            /* A comment is legal before or after H, even after a D block. */
            for (uint16_t i = 0; i < lambda; i++) {
                if (!is_printable_ascii(content[i])) {
                    return MPNG_ERR_COMMENT_CHARS;
                }
            }
            (*n_comments)++;
            break;

        case 'P':
            /* A single palette, only before the first D block. */
            if (seen_palette) {
                return MPNG_ERR_MULTIPLE_PALETTE;
            }
            if (seen_data) {
                return MPNG_ERR_PALETTE_ORDER;
            }
            if (lambda == 0 || lambda % 3 != 0 ||
                lambda > sizeof(out->palette)) {
                return MPNG_ERR_PALETTE_SIZE;
            }
            out->palette_colors = lambda / 3;
            memcpy(out->palette, content, lambda);
            seen_palette = 1;
            break;

        case 'D':
            /* D may appear before H; just remember it, no copy yet. */
            if (!seen_data) {
                seen_data = 1;
                palette_before_data = (last_type == 'P');
            }
            *pixels_total += lambda;
            break;

        default:
            diag->block_type = safe_block_type((unsigned char)type);
            return MPNG_ERR_UNKNOWN_BLOCK;
        }

        last_type = type;
        pos += BLOCK_HEAD_LEN + (size_t)lambda;
    }

    if (!seen_header) {
        return MPNG_ERR_NO_HEADER;
    }
    if (!seen_data) {
        return MPNG_ERR_NO_DATA;
    }

    /* P8C needs a palette immediately before the first D; every other
     * category must not carry one. */
    if (out->categorie == MPNG_CAT_P8C) {
        if (!seen_palette || !palette_before_data) {
            return MPNG_ERR_PALETTE_ORDER;
        }
    } else if (seen_palette) {
        return MPNG_ERR_PALETTE_ORDER;
    }

    /* Check the pixel count BEFORE allocating anything. H may have been the
     * last block, so this is the first point where dimensions are known. */
    {
        uint64_t expected;
        enum mpng_status st = expected_pixel_bytes(out->categorie, out->largeur,
                                                   out->hauteur, &expected);
        if (st != MPNG_OK) {
            return st;
        }
        if ((uint64_t)*pixels_total != expected) {
            diag->expected = expected;
            diag->got = *pixels_total;
            return MPNG_ERR_PIXEL_COUNT;
        }
    }
    return MPNG_OK;
}

// Number of pixel bytes requested by the H block. uint64_t arithmetic keeps
// largeur * hauteur (and * 3) from overflowing on 32-bit size_t platforms.
static enum mpng_status expected_pixel_bytes(uint8_t categorie,
                                             uint32_t largeur, uint32_t hauteur,
                                             uint64_t* expected) {
    uint64_t nb_pixels = (uint64_t)largeur * hauteur;

    switch (categorie) {
    case MPNG_CAT_NEB:
        *expected = (nb_pixels + 7) / 8; /* 1 bit per pixel */
        return MPNG_OK;
    case MPNG_CAT_NVG:
        *expected = nb_pixels; /* 1 byte per pixel */
        return MPNG_OK;
    case MPNG_CAT_C24:
        if (nb_pixels > UINT64_MAX / 3) {
            return MPNG_ERR_TOO_LARGE;
        }
        *expected = nb_pixels * 3; /* 3 bytes per pixel */
        return MPNG_OK;
    case MPNG_CAT_P8C:
        *expected = nb_pixels; /* 1 palette index per pixel */
        return MPNG_OK;
    default:
        return MPNG_ERR_BAD_CATEGORY;
    }
}

// Final defensive check, after the second pass has filled pixels_len. The
// authoritative comparison already happened before any allocation.
static enum mpng_status check_pixel_len(struct mpng* img) {
    uint64_t expected;
    enum mpng_status st = expected_pixel_bytes(img->categorie, img->largeur,
                                               img->hauteur, &expected);

    if (st != MPNG_OK) {
        return st;
    }
    if (img->pixels_len != expected) {
        img->diag.expected = expected;
        img->diag.got = img->pixels_len;
        return MPNG_ERR_PIXEL_COUNT;
    }
    return MPNG_OK;
}

enum mpng_status mpng_parse(const unsigned char* buf, size_t len,
                            struct mpng* out) {
    enum mpng_status st = MPNG_OK;
    enum mpng_status le_st = MPNG_OK;
    struct mpng_diag le_diag = {0};
    size_t pixels_total = 0;
    size_t n_comments = 0;
    int big = 0;

    // Each block is [type:1 byte][lambda:2 bytes][content:lambda bytes].
    // The first block starts right after the 8-byte magic number.
    size_t offset = MPNG_MAGIC_LEN;

    memset(out, 0, sizeof(*out));

    if (len < MPNG_MAGIC_LEN || memcmp(buf, MPNG_MAGIC, MPNG_MAGIC_LEN) != 0) {
        st = MPNG_ERR_MAGIC;
        goto cleanup;
    }

    // The framework does not define the byte order of the length and
    // dimension fields, so both little- and big-endian files are legal.
    // Try little-endian first (the dialect of the reference samples and of
    // every x86/ARM encoder), then big-endian; if both fail the file is
    // corrupt and the little-endian error is reported. Each individual H
    // block is dialect-unique (its lambda must read exactly 9), but a
    // hand-crafted file can still satisfy both whole-file walks -- the
    // little-endian priority rule keeps the detection deterministic.
    for (;;) {
        st = validate_and_measure(buf, len, big, out, &pixels_total,
                                  &n_comments, &out->diag);
        if (st == MPNG_OK) {
            break;
        }
        if (big == 0) {
            le_st = st;
            le_diag = out->diag;
            big = 1;
            // out holds no allocated pointer yet: resetting it is safe.
            memset(out, 0, sizeof(*out));
            continue;
        }
        st = le_st;
        out->diag = le_diag;
        goto cleanup;
    }
    out->big_endian = big;

    // No D data (or no C block) keeps the pointer NULL with a length of 0.
    if (pixels_total > 0) {
        out->pixels = malloc(pixels_total);
        if (!out->pixels) {
            st = MPNG_ERR_NOMEM;
            goto cleanup;
        }
    }
    if (n_comments > 0) {
        out->comments = calloc(n_comments, sizeof(*out->comments));
        if (!out->comments) {
            st = MPNG_ERR_NOMEM;
            goto cleanup;
        }
    }

    // Walk the blocks one by one. The counters below cannot overrun the
    // buffers because validate_and_measure() accepted exactly these blocks.
    while (offset + BLOCK_HEAD_LEN <= len) {
        const unsigned char* block = buf + offset;
        char type = (char)block[0];
        uint16_t lambda = read_u16(block + 1, big);
        const unsigned char* content = block + BLOCK_HEAD_LEN;

        // The block must fit inside the buffer, otherwise we would read
        // (and copy) bytes that are past its end.
        if ((size_t)lambda > len - offset - BLOCK_HEAD_LEN) {
            out->diag.block_type =
                is_printable_ascii((unsigned char)type) ? type : '?';
            st = MPNG_ERR_TRUNCATED;
            goto cleanup;
        }

        if (type == 'H') {
            if (lambda < HEADER_LEN) {
                st = MPNG_ERR_HEADER_SHORT;
                goto cleanup;
            }
            out->has_header = 1;
            out->largeur = read_u32(content, big);
            out->hauteur = read_u32(content + 4, big);
            out->categorie = content[8];
        } else if (type == 'C') {
            // The spec says a C block holds printable characters. Enforce
            // it so the caller can print the text without surprises.
            for (uint16_t i = 0; i < lambda; i++) {
                if (!is_printable_ascii(content[i])) {
                    st = MPNG_ERR_COMMENT_CHARS;
                    goto cleanup;
                }
            }
            out->comments[out->n_comments].text = content;
            out->comments[out->n_comments].len = lambda;
            out->n_comments++;
        } else if (type == 'P') {
            // Copied and validated in the first pass; nothing to do here.
        } else if (type == 'D') {
            // Empty blocks are skipped so we never memcpy into a NULL buffer.
            if (lambda > 0) {
                memcpy(out->pixels + out->pixels_len, content, lambda);
                out->pixels_len += lambda;
            }
        }

        offset += BLOCK_HEAD_LEN + (size_t)lambda;
    }

    st = check_pixel_len(out);
    if (st != MPNG_OK) {
        goto cleanup;
    }

    // Every P8C pixel is an index into the validated palette.
    if (out->categorie == MPNG_CAT_P8C) {
        for (size_t i = 0; i < out->pixels_len; i++) {
            if (out->pixels[i] >= out->palette_colors) {
                st = MPNG_ERR_PALETTE_INDEX;
                goto cleanup;
            }
        }
    }

cleanup:
    if (st != MPNG_OK) {
        mpng_free(out);
    }
    return st;
}
