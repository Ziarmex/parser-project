#ifndef STREAM_H
#define STREAM_H

#include <stdio.h>

/*
 * Read a Mini-PNG image from an open stream, block by block, and display it as
 * the D blocks arrive. Nothing is seeked: the parser keeps a small amount of
 * state (header, palette, pixels received so far) and redraws the image after
 * each data block.
 *
 * Returns 0 on success, -1 on error.
 */
int stream_display(FILE* in);

#endif /* STREAM_H */
