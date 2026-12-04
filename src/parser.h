#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include <stdint.h>

/*
 * Analyseur Mini-PNG.
 *
 * Ce module ne considère que des octets déjà en mémoire : il n'effectue
 * aucune E/S de fichier et n'affiche rien. L'appelant lit le fichier, appelle
 * mpng_parse(), puis affiche ou présente le résultat.
 */

/* Catégories de pixels stockées dans le bloc H. */
enum mpng_category {
    MPNG_CAT_NEB = 0, /* noir et blanc, 1 bit par pixel    */
    MPNG_CAT_NVG = 1, /* niveaux de gris, 1 octet/pixel   */
    MPNG_CAT_C24 = 2, /* couleurs 24 bits, 3 octets/pixel */
    MPNG_CAT_P8C = 3  /* palette 256 couleurs, 1 index/px */
};

enum mpng_status {
    MPNG_OK = 0,
    MPNG_ERR_MAGIC,            /* marqueur "Mini-PNG" absent ou faux      */
    MPNG_ERR_TRUNCATED,        /* bloc dépassant la fin du tampon         */
    MPNG_ERR_HEADER_SHORT,     /* bloc H de moins de 9 octets             */
    MPNG_ERR_COMMENT_CHARS,    /* octet du bloc C hors de 0x20..0x7E      */
    MPNG_ERR_TOO_LARGE,        /* largeur * hauteur * octets/px déborde    */
    MPNG_ERR_PIXEL_COUNT,      /* données D incohérentes avec l'en-tête   */
    MPNG_ERR_NOMEM,            /* mémoire insuffisante                    */
    MPNG_ERR_NO_HEADER,        /* aucun bloc H                            */
    MPNG_ERR_DUPLICATE_HEADER, /* bloc H en double                        */
    MPNG_ERR_HEADER_LEN,       /* longueur de H != 9 octets               */
    MPNG_ERR_BAD_CATEGORY,     /* catégorie hors de 0..3                  */
    MPNG_ERR_UNSUPPORTED_CAT, /* conservé ; n'est plus renvoyé           */
    MPNG_ERR_UNKNOWN_BLOCK,   /* type de bloc != H/C/P/D                 */
    MPNG_ERR_BLOCK_ORDER,     /* conservé ; n'est plus renvoyé           */
    MPNG_ERR_NO_DATA,         /* aucun bloc D                            */
    MPNG_ERR_TRAILING_BYTES,  /* 1 ou 2 octets après le dernier bloc      */
    MPNG_ERR_PALETTE_SIZE,    /* bloc P vide ou taille invalide          */
    MPNG_ERR_MULTIPLE_PALETTE, /* bloc P en double                       */
    MPNG_ERR_PALETTE_ORDER,    /* P manquant, mal placé, ou non-P8C      */
    MPNG_ERR_PALETTE_INDEX     /* index P8C >= palette_colors            */
};

/* Un bloc C. `text` pointe DANS le tampon fourni à mpng_parse(). */
struct mpng_comment {
    const unsigned char* text;
    uint16_t len;
};

/* Détail supplémentaire sur le dernier échec ; n'a de sens que lorsque
 * mpng_parse() a renvoyé l'erreur correspondante. */
struct mpng_diag {
    char block_type;   /* TRUNCATED / UNKNOWN_BLOCK / TRAILING_BYTES :
                          l'octet fautif, ou '?' s'il n'est pas imprimable */
    uint64_t expected; /* MPNG_ERR_PIXEL_COUNT : octets attendus      */
    size_t got;        /* MPNG_ERR_PIXEL_COUNT : octets reçus         */
};

struct mpng {
    int has_header;    /* 1 si l'unique bloc H a été trouvé   */
    uint32_t largeur;  /* largeur, issue du bloc H            */
    uint32_t hauteur;  /* hauteur, issue du bloc H            */
    uint8_t categorie; /* valeur de l'enum mpng_category      */
    int big_endian;    /* ordre des octets des champs de longueur/dimension :
                          0 = little-endian, 1 = big-endian (détecté) */

    struct mpng_comment* comments; /* chaque bloc C, dans l'ordre du fichier */
    size_t n_comments;

    unsigned char* pixels; /* tous les blocs D concaténés (alloués) */
    size_t pixels_len;

    unsigned char palette[256 * 3]; /* palette P8C, jusqu'à 256 entrées RVB */
    unsigned int palette_colors;    /* nombre d'entrées valides (0..256)   */

    struct mpng_diag diag;
};

/*
 * Analyse le Mini-PNG contenu dans buf[0..len). Les blocs peuvent apparaître
 * dans n'importe quel ordre après le nombre magique, à condition qu'il y ait
 * exactement un H valide et au moins un D. Un bloc P n'est valide que pour la
 * catégorie 3 et doit venir juste avant le premier bloc D.
 *
 * Renvoie MPNG_OK, ou un code d'erreur. `out` est toujours écrasé :
 *  - en cas de succès, il possède la mémoire allouée : libérez-la avec
 *    mpng_free() ;
 *  - en cas d'échec, il est déjà vide (rien à libérer) et seul `diag` est
 *    significatif.
 *
 * `buf` doit rester vivant et inchangé tant que `out->comments[i].text` est
 * utilisé, car ces pointeurs pointent à l'intérieur.
 */
enum mpng_status mpng_parse(const unsigned char* buf, size_t len,
                            struct mpng* out);

/* Libère ce que mpng_parse() a alloué. Sûr sur une structure zéro-initialisée,
 * sur une structure issue d'une analyse échouée, et en cas de double appel. */
void mpng_free(struct mpng* img);

#endif /* PARSER_H */