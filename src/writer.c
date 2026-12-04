#include "writer.h"

#include <stdio.h>
#include <string.h>

/* Écrit une valeur 16 bits en little-endian. Renvoie 0 en cas de succès,
 * -1 en cas d'erreur. */
static int put_le16(FILE* f, uint16_t v) {
    unsigned char b[2] = {
        (unsigned char)(v & 0xff),
        (unsigned char)((v >> 8) & 0xff),
    };
    return fwrite(b, 1, sizeof(b), f) == sizeof(b) ? 0 : -1;
}

/* Écrit un bloc : [type:1][longueur:2][contenu:longueur]. */
static int put_block(FILE* f, char type, const unsigned char* content,
                     size_t len) {
    unsigned char t = (unsigned char)type;

    /* Le champ de longueur fait seulement 2 octets : on refuse ce qui ne
     * tient pas. */
    if (len > UINT16_MAX) {
        return -1;
    }

    if (fwrite(&t, 1, 1, f) != 1) {
        return -1;
    }
    if (put_le16(f, (uint16_t)len) != 0) {
        return -1;
    }
    if (len > 0 && fwrite(content, 1, len, f) != len) {
        return -1;
    }
    return 0;
}

/* Image noir et blanc : identique à mpng_write() avec la catégorie 0 (NEB). */
int mpng_write_neb(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment) {
    return mpng_write(filename, largeur, hauteur, 0, pixels, pixels_len,
                      comment);
}

/* Écrit le nombre magique, puis les blocs H, C, P facultatif et D. */
static int write_image(const char* filename, uint32_t largeur, uint32_t hauteur,
                       uint8_t categorie, const unsigned char* palette,
                       size_t palette_len, const unsigned char* pixels,
                       size_t pixels_len, const char* comment) {
    // "x" = création exclusive (O_CREAT | O_EXCL) : échoue si le chemin
    // existe déjà. Cela empêche aussi de suivre un lien symbolique, donc un
    // "A.mp -> /un/fichier/important" planté ne pourra jamais être tronqué.
    // On revient ici sans toucher au chemin, si bien que l'on ne supprime
    // jamais qu'un fichier que nous avons créé nous-mêmes (voir le nettoyage
    // ci-dessous).
    FILE* f = fopen(filename, "wbx");
    if (!f) {
        perror(filename);
        return -1;
    }

    int rc = -1;

    if (fwrite("Mini-PNG", 1, 8, f) != 8) {
        goto done;
    }

    /* Bloc H : largeur (4), hauteur (4), catégorie (1). */
    unsigned char h[9];
    h[0] = (unsigned char)(largeur & 0xff);
    h[1] = (unsigned char)((largeur >> 8) & 0xff);
    h[2] = (unsigned char)((largeur >> 16) & 0xff);
    h[3] = (unsigned char)((largeur >> 24) & 0xff);
    h[4] = (unsigned char)(hauteur & 0xff);
    h[5] = (unsigned char)((hauteur >> 8) & 0xff);
    h[6] = (unsigned char)((hauteur >> 16) & 0xff);
    h[7] = (unsigned char)((hauteur >> 24) & 0xff);
    h[8] = categorie;
    if (put_block(f, 'H', h, sizeof(h)) != 0) {
        goto done;
    }

    if (comment != NULL) {
        if (put_block(f, 'C', (const unsigned char*)comment, strlen(comment)) !=
            0) {
            goto done;
        }
    }

    /* Les entrées de palette se placent juste avant le premier bloc D
     * (images P8C). */
    if (palette != NULL) {
        if (put_block(f, 'P', palette, palette_len) != 0) {
            goto done;
        }
    }

    /* La longueur d'un bloc fait 16 bits, donc les grandes images
     * nécessitent plusieurs blocs D. */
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
    // Ne pas laisser derrière soi un fichier tronqué ou à moitié écrit.
    if (rc != 0) {
        remove(filename);
    }
    return rc;
}

/* Écrivain générique : la catégorie (0 = NEB, 1 = NVG...) va dans le bloc H. */
int mpng_write(const char* filename, uint32_t largeur, uint32_t hauteur,
               uint8_t categorie, const unsigned char* pixels,
               size_t pixels_len, const char* comment) {
    return write_image(filename, largeur, hauteur, categorie, NULL, 0, pixels,
                       pixels_len, comment);
}

/* Écrivain avec palette : catégorie 3 (P8C), avec un bloc P avant le bloc D. */
int mpng_write_p8c(const char* filename, uint32_t largeur, uint32_t hauteur,
                   const unsigned char* palette, size_t palette_len,
                   const unsigned char* pixels, size_t pixels_len,
                   const char* comment) {
    if (palette_len == 0 || palette_len > 256 * 3 || palette_len % 3 != 0) {
        return -1;
    }
    return write_image(filename, largeur, hauteur, 3, palette, palette_len,
                       pixels, pixels_len, comment);
}
