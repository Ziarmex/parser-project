#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "display.h"
#include "font.h"
#include "parser.h"
#include "stream.h"
#include "writer.h"

// Largest input file we accept (64 MiB). The whole file is loaded in memory,
// so without a cap a huge file would exhaust RAM.
#define MAX_FILE_SIZE ((off_t)64 * 1024 * 1024)

static void print_usage(const char* prog) {
    fprintf(stderr, "Usage: %s <file.mp> [--set <i>=<r>,<g>,<b>]...\n", prog);
    fprintf(stderr, "       %s --mpfy <LETTER> [--nvg|--c24|--p8c]\n", prog);
    fprintf(stderr, "       %s --stream <file.mp|->\n", prog);
}

// Parse an "index=r,g,b" palette override (every value in 0..255).
// Returns 0 on success, -1 if the text is invalid.
static int parse_color(const char* text, unsigned int* index,
                       unsigned char* rgb) {
    unsigned int values[4];

    for (int i = 0; i < 4; i++) {
        char* end;
        unsigned long value = strtoul(text, &end, 10);

        if (end == text || value > 255) {
            return -1;
        }
        values[i] = (unsigned int)value;

        if (i == 0) {
            if (*end != '=') {
                return -1;
            }
        } else if (i < 3) {
            if (*end != ',') {
                return -1;
            }
        } else if (*end != '\0') {
            return -1;
        }
        text = end + 1;
    }

    *index = values[0];
    rgb[0] = (unsigned char)values[1];
    rgb[1] = (unsigned char)values[2];
    rgb[2] = (unsigned char)values[3];
    return 0;
}

// Generate mode: ./main --mpfy <LETTER> [--nvg|--c24|--p8c]
//   without option: writes <LETTER>.mp      (black & white)
//   with --nvg:     writes <LETTER>_nvg.mp  (grayscale)
//   with --c24:     writes <LETTER>_c24.mp  (true colours)
//   with --p8c:     writes <LETTER>_p8c.mp  (256-colour palette)
static int run_mpfy(int argc, char* argv[]) {
    int gray = (argc == 4 && strcmp(argv[3], "--nvg") == 0);
    int color = (argc == 4 && strcmp(argv[3], "--c24") == 0);
    int palette_mode = (argc == 4 && strcmp(argv[3], "--p8c") == 0);
    // argv[2] must be exactly one character: check [0] before [1], so an
    // empty string never makes us read past its terminating NUL.
    if (argc > 4 || (argc == 4 && !gray && !color && !palette_mode) ||
        argv[2][0] == '\0' || argv[2][1] != '\0') {
        fprintf(stderr, "Usage: %s --mpfy <LETTER> [--nvg|--c24|--p8c]\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    char letter = argv[2][0];
    char filename[16];
    char comment[32];
    const char* suffix = ".mp";
    if (gray) {
        suffix = "_nvg.mp";
    } else if (color) {
        suffix = "_c24.mp";
    } else if (palette_mode) {
        suffix = "_p8c.mp";
    }
    snprintf(filename, sizeof(filename), "%c%s", letter, suffix);
    snprintf(comment, sizeof(comment), "La lettre %c", letter);

    int rc;
    if (gray) {
        unsigned char bitmap[FONT_W * FONT_H];
        if (font_nvg(letter, bitmap) != 0) {
            fprintf(stderr, "Unsupported letter: %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write(filename, FONT_W, FONT_H, 1, bitmap, sizeof(bitmap),
                        comment);
    } else if (color) {
        unsigned char bitmap[FONT_W * FONT_H * 3];
        if (font_c24(letter, bitmap) != 0) {
            fprintf(stderr, "Unsupported letter: %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write(filename, FONT_W, FONT_H, 2, bitmap, sizeof(bitmap),
                        comment);
    } else if (palette_mode) {
        unsigned char palette[256 * 3];
        unsigned char bitmap[FONT_W * FONT_H];
        if (font_p8c(letter, palette, bitmap) != 0) {
            fprintf(stderr, "Unsupported letter: %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write_p8c(filename, FONT_W, FONT_H, palette, sizeof(palette),
                            bitmap, sizeof(bitmap), comment);
    } else {
        const unsigned char* bitmap = font_neb(letter);
        if (bitmap == NULL) {
            fprintf(stderr, "Unsupported letter: %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write_neb(filename, FONT_W, FONT_H, bitmap, FONT_H, comment);
    }

    if (rc != 0) {
        fprintf(stderr, "Failed to write %s\n", filename);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

// Read a whole regular file into a freshly allocated buffer.
// Returns 0 and hands the buffer to the caller (who must free it), or -1
// after printing an error; nothing is left allocated or open on failure.
static int load_file(const char* path, unsigned char** buf_out,
                     size_t* len_out) {
    int rc = -1;
    FILE* file = NULL;
    unsigned char* buf = NULL;
    struct stat st;
    size_t size;

    file = fopen(path, "rb");
    if (!file) {
        perror(path);
        goto cleanup;
    }

    // Ask the OS what we opened. fopen() succeeds on a directory, and ftell()
    // on one gives a huge bogus size, so insist on a regular file.
    if (fstat(fileno(file), &st) != 0) {
        perror("fstat");
        goto cleanup;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "%s: not a regular file\n", path);
        goto cleanup;
    }
    if (st.st_size > MAX_FILE_SIZE) {
        fprintf(stderr, "%s: file too large (max %lld bytes)\n", path,
                (long long)MAX_FILE_SIZE);
        goto cleanup;
    }

    size = (size_t)st.st_size;

    // malloc(0) may return NULL, which would look like an allocation failure.
    // An empty buffer is fine: the parser rejects it as "not a Mini-PNG".
    buf = malloc(size > 0 ? size : 1);
    if (!buf) {
        perror("malloc");
        goto cleanup;
    }

    if (fread(buf, 1, size, file) != size) {
        perror("fread");
        goto cleanup;
    }

    *buf_out = buf;
    *len_out = size;
    buf = NULL; // ownership passed to the caller
    rc = 0;

cleanup:
    free(buf);
    if (file) {
        fclose(file);
    }
    return rc;
}

static void report_parse_error(enum mpng_status st, const struct mpng* img) {
    switch (st) {
    case MPNG_OK:
        break;
    case MPNG_ERR_MAGIC:
        fprintf(stderr, "Not a Mini-PNG file\n");
        break;
    case MPNG_ERR_TRUNCATED:
        fprintf(stderr, "Truncated block '%c'\n", img->diag.block_type);
        break;
    case MPNG_ERR_HEADER_SHORT:
        fprintf(stderr, "H block too short\n");
        break;
    case MPNG_ERR_COMMENT_CHARS:
        fprintf(stderr, "C block contains a non-printable byte\n");
        break;
    case MPNG_ERR_TOO_LARGE:
        fprintf(stderr, "Image too large\n");
        break;
    case MPNG_ERR_PIXEL_COUNT:
        fprintf(stderr,
                "Wrong amount of pixel data: expected %llu bytes, got %zu\n",
                (unsigned long long)img->diag.expected, img->diag.got);
        break;
    case MPNG_ERR_NOMEM:
        fprintf(stderr, "Out of memory\n");
        break;
    case MPNG_ERR_NO_HEADER:
        fprintf(stderr, "No H block found\n");
        break;
    case MPNG_ERR_DUPLICATE_HEADER:
        fprintf(stderr, "More than one H block\n");
        break;
    case MPNG_ERR_HEADER_LEN:
        fprintf(stderr, "H block must contain exactly 9 bytes\n");
        break;
    case MPNG_ERR_BAD_CATEGORY:
        fprintf(stderr, "Invalid pixel category (expected 0..3)\n");
        break;
    case MPNG_ERR_UNSUPPORTED_CAT:
        fprintf(stderr, "Unsupported pixel category\n");
        break;
    case MPNG_ERR_UNKNOWN_BLOCK:
        fprintf(stderr, "Unknown block type '%c'\n", img->diag.block_type);
        break;
    case MPNG_ERR_BLOCK_ORDER:
        /* Kept for compatibility; the parser no longer enforces an order. */
        fprintf(stderr, "Invalid block order\n");
        break;
    case MPNG_ERR_NO_DATA:
        fprintf(stderr, "No D block found\n");
        break;
    case MPNG_ERR_TRAILING_BYTES:
        fprintf(stderr, "Trailing bytes after the last block\n");
        break;
    case MPNG_ERR_PALETTE_SIZE:
        fprintf(stderr, "P block must contain 1..256 RGB colours\n");
        break;
    case MPNG_ERR_MULTIPLE_PALETTE:
        fprintf(stderr, "More than one P block\n");
        break;
    case MPNG_ERR_PALETTE_ORDER:
        fprintf(
            stderr,
            "P block must directly precede the first D block of a P8C image\n");
        break;
    case MPNG_ERR_PALETTE_INDEX:
        fprintf(stderr, "Invalid palette index\n");
        break;
    }
}

static void print_image(const struct mpng* img) {
    if (img->has_header) {
        printf("Largeur = %u\n", img->largeur);
        printf("Hauteur = %u\n", img->hauteur);
        printf("Catégorie de pixel = %u\n", img->categorie);
    }

    for (size_t i = 0; i < img->n_comments; i++) {
        printf("Commentaires = %.*s\n", (int)img->comments[i].len,
               (const char*)img->comments[i].text);
    }

    switch (img->categorie) {
    case MPNG_CAT_NEB:
        display_neb(img->largeur, img->hauteur, img->pixels, img->pixels_len);
        break;
    case MPNG_CAT_NVG:
        display_nvg(img->largeur, img->hauteur, img->pixels, img->pixels_len);
        break;
    case MPNG_CAT_C24:
        display_c24(img->largeur, img->hauteur, img->pixels, img->pixels_len);
        break;
    case MPNG_CAT_P8C:
        display_p8c(img->largeur, img->hauteur, img->pixels, img->pixels_len,
                    img->palette, img->palette_colors);
        break;
    default:
        break;
    }
}

static int apply_overrides(struct mpng* img, const unsigned char* set,
                           const unsigned char* rgb) {
    for (unsigned int i = 0; i < 256; i++) {
        if (!set[i]) {
            continue;
        }
        if (img->categorie != MPNG_CAT_P8C || i >= img->palette_colors) {
            fprintf(stderr, "Colour %u is not in the palette\n", i);
            return -1;
        }
        img->palette[i * 3] = rgb[i * 3];
        img->palette[i * 3 + 1] = rgb[i * 3 + 1];
        img->palette[i * 3 + 2] = rgb[i * 3 + 2];
    }
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && strcmp(argv[1], "--mpfy") == 0) {
        return run_mpfy(argc, argv);
    }

    // Stream mode: ./main --stream <file.mp|-> displays pixels as they arrive.
    if (argc >= 2 && strcmp(argv[1], "--stream") == 0) {
        if (argc != 3) {
            print_usage(argv[0]);
            return EXIT_FAILURE;
        }

        FILE* in = strcmp(argv[2], "-") == 0 ? stdin : fopen(argv[2], "rb");
        if (!in) {
            perror(argv[2]);
            return EXIT_FAILURE;
        }

        int rc = stream_display(in);
        if (in != stdin) {
            fclose(in);
        }
        return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (argc < 2 || (argv[1][0] == '-' && argv[1][1] == '-')) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    // Palette overrides: --set <index>=<red>,<green>,<blue> (repeatable).
    unsigned char override_rgb[256 * 3] = {0};
    unsigned char override_set[256] = {0};

    for (int i = 2; i < argc; i += 2) {
        unsigned int index;
        unsigned char rgb[3];

        if (strcmp(argv[i], "--set") != 0 || i + 1 >= argc ||
            parse_color(argv[i + 1], &index, rgb) != 0) {
            fprintf(stderr, "Invalid palette override\n");
            print_usage(argv[0]);
            return EXIT_FAILURE;
        }

        override_set[index] = 1;
        override_rgb[index * 3] = rgb[0];
        override_rgb[index * 3 + 1] = rgb[1];
        override_rgb[index * 3 + 2] = rgb[2];
    }

    int rc = EXIT_FAILURE;
    unsigned char* buf = NULL;
    size_t len = 0;
    struct mpng img = {0}; // zeroed so mpng_free() is safe on every path
    enum mpng_status st;

    if (load_file(argv[1], &buf, &len) != 0) {
        goto cleanup;
    }

    st = mpng_parse(buf, len, &img);
    if (st != MPNG_OK) {
        report_parse_error(st, &img);
        goto cleanup;
    }

    if (apply_overrides(&img, override_set, override_rgb) != 0) {
        goto cleanup;
    }

    print_image(&img);

    /* A silent write failure (full disk, closed pipe) must not be
     * reported as success: check the stream state before exiting. */
    if (fflush(stdout) != 0 || ferror(stdout)) {
        perror("stdout");
        goto cleanup;
    }
    rc = EXIT_SUCCESS;

cleanup:
    mpng_free(&img);
    free(buf);
    return rc;
}
