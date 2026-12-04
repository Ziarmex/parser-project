#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "display.h"
#include "font.h"
#include "parser.h"
#include "stream.h"
#include "writer.h"

// Taille maximale du fichier d'entrée accepté (64 MiB). Le fichier entier est
// chargé en mémoire : sans limite, un fichier énorme épuiserait la RAM.
#define MAX_FILE_SIZE ((off_t)64 * 1024 * 1024)

static void print_usage(const char* prog) {
    fprintf(stderr,
            "Utilisation : %s <fichier.mp> [--set <i>=<r>,<g>,<b>]...\n",
            prog);
    fprintf(stderr,
            "            %s --mpfy <LETTRE> [--nvg|--c24|--p8c]\n", prog);
    fprintf(stderr, "            %s --stream <fichier.mp|->\n", prog);
}

// Analyse une redéfinition de palette « index=r,g,b » (chaque valeur entre 0
// et 255). Retourne 0 en cas de succès, -1 si le texte est invalide.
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

// Mode génération : ./main --mpfy <LETTRE> [--nvg|--c24|--p8c]
//   sans option : écrit <LETTRE>.mp      (noir et blanc)
//   avec --nvg :  écrit <LETTRE>_nvg.mp  (niveaux de gris)
//   avec --c24 :  écrit <LETTRE>_c24.mp  (couleurs 24 bits)
//   avec --p8c :  écrit <LETTRE>_p8c.mp  (palette de 256 couleurs)
static int run_mpfy(int argc, char* argv[]) {
    int gray = (argc == 4 && strcmp(argv[3], "--nvg") == 0);
    int color = (argc == 4 && strcmp(argv[3], "--c24") == 0);
    int palette_mode = (argc == 4 && strcmp(argv[3], "--p8c") == 0);
    // argv[2] doit contenir exactement un caractère : vérifier [0] avant [1],
    // afin qu'une chaîne vide ne nous fasse jamais lire au-delà du NUL final.
    if (argc > 4 || (argc == 4 && !gray && !color && !palette_mode) ||
        argv[2][0] == '\0' || argv[2][1] != '\0') {
        fprintf(stderr,
                "Utilisation : %s --mpfy <LETTRE> [--nvg|--c24|--p8c]\n",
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
            fprintf(stderr, "Lettre non prise en charge : %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write(filename, FONT_W, FONT_H, 1, bitmap, sizeof(bitmap),
                        comment);
    } else if (color) {
        unsigned char bitmap[FONT_W * FONT_H * 3];
        if (font_c24(letter, bitmap) != 0) {
            fprintf(stderr, "Lettre non prise en charge : %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write(filename, FONT_W, FONT_H, 2, bitmap, sizeof(bitmap),
                        comment);
    } else if (palette_mode) {
        unsigned char palette[256 * 3];
        unsigned char bitmap[FONT_W * FONT_H];
        if (font_p8c(letter, palette, bitmap) != 0) {
            fprintf(stderr, "Lettre non prise en charge : %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write_p8c(filename, FONT_W, FONT_H, palette, sizeof(palette),
                            bitmap, sizeof(bitmap), comment);
    } else {
        const unsigned char* bitmap = font_neb(letter);
        if (bitmap == NULL) {
            fprintf(stderr, "Lettre non prise en charge : %c\n", letter);
            return EXIT_FAILURE;
        }
        rc = mpng_write_neb(filename, FONT_W, FONT_H, bitmap, FONT_H, comment);
    }

    if (rc != 0) {
        fprintf(stderr, "Échec de l'écriture de %s\n", filename);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

// Lit un fichier régulier entier dans un tampon fraîchement alloué.
// Retourne 0 et confie le tampon à l'appelant (qui doit le libérer), ou -1
// après une erreur ; rien ne reste alloué ni ouvert en cas d'échec.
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

    // Demander à l'OS ce que l'on a ouvert. fopen() réussit sur un répertoire,
    // et ftell() y renvoie une taille énorme et erronée : exiger un fichier
    // régulier.
    if (fstat(fileno(file), &st) != 0) {
        perror("fstat");
        goto cleanup;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "%s : n'est pas un fichier régulier\n", path);
        goto cleanup;
    }
    if (st.st_size > MAX_FILE_SIZE) {
        fprintf(stderr, "%s : fichier trop volumineux (max %lld octets)\n",
                path, (long long)MAX_FILE_SIZE);
        goto cleanup;
    }

    size = (size_t)st.st_size;

    // malloc(0) peut renvoyer NULL, ce qui ressemblerait à un échec
    // d'allocation. Un tampon vide convient : l'analyseur le rejette comme
    // « Ce n'est pas un fichier Mini-PNG ».
    buf = malloc(size > 0 ? size : 1);
    if (!buf) {
        perror("allocation");
        goto cleanup;
    }

    if (fread(buf, 1, size, file) != size) {
        perror("lecture");
        goto cleanup;
    }

    *buf_out = buf;
    *len_out = size;
    buf = NULL; // propriété transférée à l'appelant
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
        fprintf(stderr, "Ce n'est pas un fichier Mini-PNG\n");
        break;
    case MPNG_ERR_TRUNCATED:
        fprintf(stderr, "Bloc '%c' tronqué\n", img->diag.block_type);
        break;
    case MPNG_ERR_HEADER_SHORT:
        fprintf(stderr, "Bloc H trop court\n");
        break;
    case MPNG_ERR_COMMENT_CHARS:
        fprintf(stderr, "Le bloc C contient un octet non imprimable\n");
        break;
    case MPNG_ERR_TOO_LARGE:
        fprintf(stderr, "Image trop grande\n");
        break;
    case MPNG_ERR_PIXEL_COUNT:
        fprintf(stderr,
                "Quantité de données de pixels incorrecte : attendu %llu "
                "octets, obtenu %zu\n",
                (unsigned long long)img->diag.expected, img->diag.got);
        break;
    case MPNG_ERR_NOMEM:
        fprintf(stderr, "Mémoire insuffisante\n");
        break;
    case MPNG_ERR_NO_HEADER:
        fprintf(stderr, "Aucun bloc H trouvé\n");
        break;
    case MPNG_ERR_DUPLICATE_HEADER:
        fprintf(stderr, "Plusieurs blocs H\n");
        break;
    case MPNG_ERR_HEADER_LEN:
        fprintf(stderr, "Le bloc H doit contenir exactement 9 octets\n");
        break;
    case MPNG_ERR_BAD_CATEGORY:
        fprintf(stderr, "Catégorie de pixel invalide (attendu 0..3)\n");
        break;
    case MPNG_ERR_UNSUPPORTED_CAT:
        fprintf(stderr, "Catégorie de pixel non prise en charge\n");
        break;
    case MPNG_ERR_UNKNOWN_BLOCK:
        fprintf(stderr, "Type de bloc inconnu '%c'\n", img->diag.block_type);
        break;
    case MPNG_ERR_BLOCK_ORDER:
        /* Conservé pour compatibilité ; l'analyseur n'impose plus d'ordre. */
        fprintf(stderr, "Ordre des blocs invalide\n");
        break;
    case MPNG_ERR_NO_DATA:
        fprintf(stderr, "Aucun bloc D trouvé\n");
        break;
    case MPNG_ERR_TRAILING_BYTES:
        fprintf(stderr, "Octets en trop après le dernier bloc\n");
        break;
    case MPNG_ERR_PALETTE_SIZE:
        fprintf(stderr,
                "Le bloc P doit contenir entre 1 et 256 couleurs RGB\n");
        break;
    case MPNG_ERR_MULTIPLE_PALETTE:
        fprintf(stderr, "Plusieurs blocs P\n");
        break;
    case MPNG_ERR_PALETTE_ORDER:
        fprintf(stderr,
                "Le bloc P doit précéder directement le premier bloc D d'une "
                "image P8C\n");
        break;
    case MPNG_ERR_PALETTE_INDEX:
        fprintf(stderr, "Indice de palette invalide\n");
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
            fprintf(stderr, "La couleur %u n'est pas dans la palette\n", i);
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

    // Mode flux : ./main --stream <fichier.mp|-> affiche les pixels à mesure
    // qu'ils arrivent.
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

    // Redéfinitions de palette : --set <index>=<rouge>,<vert>,<bleu>
    // (répétable).
    unsigned char override_rgb[256 * 3] = {0};
    unsigned char override_set[256] = {0};

    for (int i = 2; i < argc; i += 2) {
        unsigned int index;
        unsigned char rgb[3];

        if (strcmp(argv[i], "--set") != 0 || i + 1 >= argc ||
            parse_color(argv[i + 1], &index, rgb) != 0) {
            fprintf(stderr, "Redéfinition de palette invalide\n");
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
    struct mpng img = {0}; // initialisé à zéro pour que mpng_free() soit sûr
                           // sur tous les chemins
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

    /* Un échec d'écriture silencieux (disque plein, tube fermé) ne doit pas
     * être signalé comme un succès : vérifier l'état du flux avant de
     * quitter. */
    if (fflush(stdout) != 0 || ferror(stdout)) {
        perror("sortie standard");
        goto cleanup;
    }
    rc = EXIT_SUCCESS;

cleanup:
    mpng_free(&img);
    free(buf);
    return rc;
}
