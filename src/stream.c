#include "stream.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "display.h"

/* Borne supérieure du nombre d'octets de pixels qu'un flux peut annoncer.
 * Reflète la limite d'entrée de 64 Mio du mode fichier : un fichier légal
 * ne peut jamais transporter plus de données de pixels que cela, donc un
 * en-tête qui en annonce davantage est hostile ou inutile. Sans elle, un
 * flux de 20 octets pourrait réserver des gigaoctets lors du malloc(). */
#define MAX_PIXEL_BYTES ((uint64_t)64 * 1024 * 1024)

// Lire un entier de 16 bits / 32 bits dans l'ordre d'octets détecté au
// premier bloc. Le sujet ne définit pas l'ordre des octets des champs de
// longueur et de dimension ; un flux le décide une fois, à partir du bloc H.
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

static int is_printable_ascii(unsigned char c) {
    return c >= 0x20 && c <= 0x7E;
}

static char safe_block_type(unsigned char c) {
    return is_printable_ascii(c) ? (char)c : '?';
}

// Redessiner les pixels reçus jusqu'ici. Les pixels manquants ont la couleur
// initiale (blanc, sauf pour les images palettisées où ils sont l'entrée 0
// de la palette).
static void draw(const unsigned char* pixels, size_t pixels_len,
                 uint32_t largeur, uint32_t hauteur, uint8_t categorie,
                 const unsigned char* palette, unsigned int palette_colors) {
    printf("\x1b[H\x1b[2J"); // retour au début + effacement de l'écran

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
    usleep(100000); // simuler le temps que met le bloc suivant à arriver
}

int stream_display(FILE* in) {
    uint32_t largeur = 0;
    uint32_t hauteur = 0;
    uint8_t categorie = 0;
    int big = -1; /* ordre d'octets, décidé par le premier bloc (le bloc H) */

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
    if (fread(magic, 1, sizeof(magic), in) != sizeof(magic) ||
        memcmp(magic, "Mini-PNG", 8) != 0) {
        fprintf(stderr, "Ce n'est pas un fichier Mini-PNG\n");
        goto done;
    }

    for (;;) {
        unsigned char block_header[3];
        size_t got = fread(block_header, 1, sizeof(block_header), in);

        if (got == 0) {
            break; // fin de flux propre
        }
        if (got != sizeof(block_header)) {
            fprintf(stderr, "En-tête de bloc tronqué\n");
            goto done;
        }

        char type = (char)block_header[0];

        /* L'en-tête doit venir en premier : un flux ne peut pas savoir quoi
         * faire des blocs précédents, et leur lambda ne pourrait même pas
         * être lue avant que l'ordre d'octets ne soit décidé. L'analyseur de
         * fichier reste permissif. */
        if (first_block && type != 'H') {
            fprintf(stderr, "Le bloc H doit être le premier bloc\n");
            goto done;
        }
        first_block = 0;

        /* Décider l'ordre d'octets à partir du bloc H : sa lambda vaut
         * exactement 9 dans le dialecte de l'encodeur, quel qu'il soit. */
        if (type == 'H' && big < 0) {
            uint16_t le =
                (uint16_t)(block_header[1] | ((uint16_t)block_header[2] << 8));
            uint16_t be =
                (uint16_t)(((uint16_t)block_header[1] << 8) | block_header[2]);
            if (le == 9) {
                big = 0;
            } else if (be == 9) {
                big = 1;
            }
        }

        uint16_t lambda = big >= 0 ? read_u16(block_header + 1, big) : 0;

        unsigned char* content = malloc(lambda > 0 ? lambda : 1);
        if (content == NULL) {
            perror("allocation");
            goto done;
        }

        if (lambda > 0 && fread(content, 1, lambda, in) != lambda) {
            fprintf(stderr, "Bloc '%c' tronqué\n",
                    safe_block_type((unsigned char)type));
            free(content);
            goto done;
        }

        if (type == 'H') {
            if (seen_header) {
                fprintf(stderr, "Plusieurs blocs H\n");
                free(content);
                goto done;
            }
            if (lambda != 9) {
                fprintf(stderr,
                        "Le bloc H doit contenir exactement 9 octets\n");
                free(content);
                goto done;
            }

            largeur = read_u32(content, big);
            hauteur = read_u32(content + 4, big);
            categorie = content[8];

            if (categorie > 3) {
                fprintf(stderr, "Catégorie de pixel inconnue %u\n", categorie);
                free(content);
                goto done;
            }

            // Calculer le nombre d'octets de pixels que l'image finale aura.
            uint64_t nb_pixels = (uint64_t)largeur * hauteur;
            uint64_t expected;

            if (categorie == 0) {
                expected = (nb_pixels + 7) / 8;
            } else if (categorie == 1 || categorie == 3) {
                expected = nb_pixels;
            } else {
                if (nb_pixels > UINT64_MAX / 3) {
                    fprintf(stderr, "Image trop grande\n");
                    free(content);
                    goto done;
                }
                expected = nb_pixels * 3;
            }

            if (expected > SIZE_MAX || expected > MAX_PIXEL_BYTES) {
                fprintf(stderr, "Image trop grande\n");
                free(content);
                goto done;
            }

            pixels_len = (size_t)expected;
            pixels = malloc(pixels_len > 0 ? pixels_len : 1);
            if (pixels == NULL) {
                perror("allocation");
                free(content);
                goto done;
            }

            // NEB/NVG/C24 démarrent en blanc ; les indices de palette
            // démarrent à l'entrée 0.
            memset(pixels, (categorie == 1 || categorie == 2) ? 0xff : 0,
                   pixels_len);
            seen_header = 1;
        } else if (type == 'C') {
            // La spécification dit que les commentaires sont imprimables ;
            // rejeter tout le reste même si ce mode ne les affiche jamais.
            for (uint16_t i = 0; i < lambda; i++) {
                if (!is_printable_ascii(content[i])) {
                    fprintf(stderr,
                            "Le bloc C contient un octet non imprimable\n");
                    free(content);
                    goto done;
                }
            }
        } else if (type == 'P') {
            if (seen_data) {
                fprintf(stderr, "Bloc P après un bloc D\n");
                free(content);
                goto done;
            }
            if (seen_palette) {
                fprintf(stderr, "Plusieurs blocs P\n");
                free(content);
                goto done;
            }
            if (lambda == 0 || lambda % 3 != 0 || lambda > sizeof(palette)) {
                fprintf(stderr, "Taille de bloc P invalide\n");
                free(content);
                goto done;
            }

            palette_colors = lambda / 3;
            memcpy(palette, content, lambda);
            seen_palette = 1;
        } else if (type == 'D') {
            if (!seen_header) {
                fprintf(stderr, "Bloc D avant le bloc H\n");
                free(content);
                goto done;
            }
            /* P doit précéder directement uniquement le PREMIER bloc D :
             * après lui, un nombre quelconque de blocs D est légal (images
             * multi-blocs). */
            if (categorie == 3 && !seen_data &&
                (!seen_palette || last_type != 'P')) {
                fprintf(stderr,
                        "Le bloc P doit précéder directement le premier bloc "
                        "D\n");
                free(content);
                goto done;
            }
            if (categorie != 3 && seen_palette) {
                fprintf(stderr, "Bloc P inattendu\n");
                free(content);
                goto done;
            }
            if ((size_t)lambda > pixels_len - received) {
                fprintf(stderr, "Trop de données de pixels\n");
                free(content);
                goto done;
            }

            if (categorie == 3) {
                for (uint16_t i = 0; i < lambda; i++) {
                    if (content[i] >= palette_colors) {
                        fprintf(stderr,
                                "Indice de palette invalide %u (la palette "
                                "contient %u couleurs)\n",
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
            fprintf(stderr, "Type de bloc inconnu '%c'\n",
                    safe_block_type((unsigned char)type));
            free(content);
            goto done;
        }

        last_type = type;
        free(content);
    }

    if (ferror(in)) {
        perror("lecture");
        goto done;
    }

    if (!seen_header) {
        fprintf(stderr, "Aucun bloc H trouvé\n");
        goto done;
    }
    if (!seen_data) {
        fprintf(stderr, "Aucun bloc D trouvé\n");
        goto done;
    }
    if (categorie == 3 && !seen_palette) {
        fprintf(stderr,
                "Le bloc P doit précéder directement le premier bloc D\n");
        goto done;
    }
    if (categorie != 3 && seen_palette) {
        fprintf(stderr, "Bloc P inattendu\n");
        goto done;
    }
    if (received != pixels_len) {
        fprintf(stderr,
                "Quantité de données de pixels incorrecte : attendu %zu "
                "octets, obtenu %zu\n",
                pixels_len, received);
        goto done;
    }

    /* Même politique que le mode fichier : ne jamais signaler un succès si
     * l'image n'a pas pu être réellement écrite (disque plein, tube fermé). */
    if (fflush(stdout) != 0 || ferror(stdout)) {
        perror("sortie standard");
        goto done;
    }

    rc = 0;

done:
    free(pixels);
    return rc;
}
