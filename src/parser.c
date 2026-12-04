#include "parser.h"
#include <stdlib.h>
#include <string.h>

#define MPNG_MAGIC     "Mini-PNG"
#define MPNG_MAGIC_LEN 8
#define BLOCK_HEAD_LEN 3 /* type (1 octet) + longueur lambda (2 octets) */
#define HEADER_LEN     9 /* bloc H : 4 + 4 + 1 octets                   */

// Lit un entier 16 bits / 32 bits octet par octet, dans l'un ou l'autre ordre
// d'octets. Le sujet ne définit pas l'ordre des octets des champs de
// longueur et de dimension, donc des fichiers existent dans les deux
// dialectes ; mpng_parse() détecte celui utilisé par l'encodeur. Contrairement
// à une conversion de pointeur, c'est sûr sur des adresses non alignées et le
// résultat est identique sur tous les processeurs (x86_64, ARM...).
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

// 1 si l'octet est un caractère ASCII imprimable (0x20..0x7E). Tout le reste
// (ESC, BEL, saut de ligne, NUL, octets >= 0x80...) pourrait piloter le
// terminal s'il était imprimé brut.
static int is_printable_ascii(unsigned char c) {
    return c >= 0x20 && c <= 0x7E;
}

/* Nombre d'octets de pixels requis par le bloc H. Partagé par la vérification
 * de pré-allocation dans validate_and_measure() et la vérification défensive
 * finale ci-dessous. */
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
    /* diag est volontairement conservé : l'appelant le lit après un échec
     * d'analyse. */
}

/* Un type de bloc est affiché dans les messages d'erreur. Ne jamais passer
 * d'octet arbitraire à printf() ; un ESC ou un autre octet de contrôle
 * pourrait manipuler le terminal. */
static char safe_block_type(unsigned char c) {
    return is_printable_ascii(c) ? (char)c : '?';
}

// Passe unique de validation/mesure, dans un ordre d'octets donné (big = 0
// pour little-endian, 1 pour big-endian). C'est le SEUL endroit qui décide si
// la structure des blocs est légale ; mpng_parse() ne fait ensuite que copier
// les octets déjà acceptés par cette passe. Tout est vérifié avant toute
// allocation, donc un fichier malformé ne peut jamais laisser derrière lui un
// tampon à moitié rempli.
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

    /* Le nombre magique est présent mais aucun bloc ne le suit. */
    if (len == MPNG_MAGIC_LEN) {
        return MPNG_ERR_NO_HEADER;
    }

    while (pos < len) {
        char type;
        uint16_t lambda;
        const unsigned char* content;

        /* Un ou deux octets parasites après le dernier bloc complet. */
        if (len - pos < BLOCK_HEAD_LEN) {
            diag->block_type = safe_block_type(buf[pos]);
            return MPNG_ERR_TRAILING_BYTES;
        }

        type = (char)buf[pos];
        lambda = read_u16(buf + pos + 1, big);
        content = buf + pos + BLOCK_HEAD_LEN;

        /* Le contenu du bloc doit tenir dans le fichier. */
        if ((size_t)lambda > len - pos - BLOCK_HEAD_LEN) {
            diag->block_type = safe_block_type((unsigned char)type);
            return MPNG_ERR_TRUNCATED;
        }

        switch (type) {
        case 'H':
            /* Exactement un H. Sa position est libre : C et D peuvent le
             * précéder. */
            if (seen_header) {
                return MPNG_ERR_DUPLICATE_HEADER;
            }
            /* Soyons stricts : 9 octets, aucun octet de fin indéfini dans H. */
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
            /* Un commentaire est autorisé avant ou après H, même après un
             * bloc D. */
            for (uint16_t i = 0; i < lambda; i++) {
                if (!is_printable_ascii(content[i])) {
                    return MPNG_ERR_COMMENT_CHARS;
                }
            }
            (*n_comments)++;
            break;

        case 'P':
            /* Une seule palette, uniquement avant le premier bloc D. */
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
            /* D peut apparaître avant H ; on le mémorise simplement, sans
             * copie pour l'instant. */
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

    /* P8C exige une palette immédiatement avant le premier D ; toute autre
     * catégorie ne doit pas en porter. */
    if (out->categorie == MPNG_CAT_P8C) {
        if (!seen_palette || !palette_before_data) {
            return MPNG_ERR_PALETTE_ORDER;
        }
    } else if (seen_palette) {
        return MPNG_ERR_PALETTE_ORDER;
    }

    /* Vérifier le nombre de pixels AVANT toute allocation. H peut avoir été
     * le dernier bloc, c'est donc le premier moment où les dimensions sont
     * connues. */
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

// Nombre d'octets de pixels demandés par le bloc H. L'arithmétique en uint64_t
// évite que largeur * hauteur (et * 3) ne déborde sur les plateformes où
// size_t fait 32 bits.
static enum mpng_status expected_pixel_bytes(uint8_t categorie,
                                             uint32_t largeur, uint32_t hauteur,
                                             uint64_t* expected) {
    uint64_t nb_pixels = (uint64_t)largeur * hauteur;

    switch (categorie) {
    case MPNG_CAT_NEB:
        *expected = (nb_pixels + 7) / 8; /* 1 bit par pixel */
        return MPNG_OK;
    case MPNG_CAT_NVG:
        *expected = nb_pixels; /* 1 octet par pixel */
        return MPNG_OK;
    case MPNG_CAT_C24:
        if (nb_pixels > UINT64_MAX / 3) {
            return MPNG_ERR_TOO_LARGE;
        }
        *expected = nb_pixels * 3; /* 3 octets par pixel */
        return MPNG_OK;
    case MPNG_CAT_P8C:
        *expected = nb_pixels; /* 1 index de palette par pixel */
        return MPNG_OK;
    default:
        return MPNG_ERR_BAD_CATEGORY;
    }
}

// Vérification défensive finale, après que la seconde passe a rempli
// pixels_len. La comparaison de référence a déjà eu lieu avant toute
// allocation.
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

    // Chaque bloc est [type:1 octet][lambda:2 octets][contenu:lambda octets].
    // Le premier bloc commence juste après le nombre magique de 8 octets.
    size_t offset = MPNG_MAGIC_LEN;

    memset(out, 0, sizeof(*out));

    if (len < MPNG_MAGIC_LEN || memcmp(buf, MPNG_MAGIC, MPNG_MAGIC_LEN) != 0) {
        st = MPNG_ERR_MAGIC;
        goto cleanup;
    }

    // Le sujet ne définit pas l'ordre des octets des champs de longueur et
    // de dimension, donc les fichiers little-endian et big-endian sont légaux.
    // On essaie d'abord little-endian (le dialecte des échantillons de
    // référence et de tout encodeur x86/ARM), puis big-endian ; si les deux
    // échouent, le fichier est corrompu et l'erreur little-endian est
    // rapportée. Chaque bloc H pris isolément est propre à un dialecte (son
    // lambda doit valoir exactement 9), mais un fichier fabriqué à la main
    // peut encore satisfaire les deux parcours complets ; la priorité au
    // little-endian rend la détection déterministe.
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
            // out ne contient encore aucun pointeur alloué : le réinitialiser
            // est sans danger.
            memset(out, 0, sizeof(*out));
            continue;
        }
        st = le_st;
        out->diag = le_diag;
        goto cleanup;
    }
    out->big_endian = big;

    // Sans données D (ou sans bloc C), le pointeur reste NULL avec une
    // longueur de 0.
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

    // Parcourir les blocs un par un. Les compteurs ci-dessous ne peuvent pas
    // déborder des tampons, car validate_and_measure() a accepté exactement
    // ces blocs.
    while (offset + BLOCK_HEAD_LEN <= len) {
        const unsigned char* block = buf + offset;
        char type = (char)block[0];
        uint16_t lambda = read_u16(block + 1, big);
        const unsigned char* content = block + BLOCK_HEAD_LEN;

        // Le bloc doit tenir dans le tampon, sinon on lirait (et copierait) des
        // octets situés au-delà de sa fin.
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
            // La spécification dit qu'un bloc C contient des caractères
            // imprimables. On l'impose pour que l'appelant puisse afficher le
            // texte sans surprise.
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
            // Copié et validé lors de la première passe ; rien à faire ici.
        } else if (type == 'D') {
            // Les blocs vides sont ignorés pour ne jamais faire de memcpy
            // dans un tampon NULL.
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

    // Chaque pixel P8C est un index dans la palette validée.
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
