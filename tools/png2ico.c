/* png2ico.c - wraps a PNG into a one-image .ico (the PNG stored as it is, as Windows Vista and later
 * read it). The build uses it for the executable's icon: the game's own TitleIcon.png (64x64) from
 * assets\, so the icon comes from the player's copy of the game like everything else of it.
 *
 *   png2ico <in.png> <out.ico>
 */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put16(unsigned char* p, unsigned v) {
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
}

static void put32(unsigned char* p, unsigned long v) {
  put16(p, (unsigned)(v & 0xFFFF));
  put16(p + 2, (unsigned)(v >> 16));
}

int main(int argc, char** argv) {
  static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  if (argc != 3) {
    fprintf(stderr, "usage: png2ico <in.png> <out.ico>\n");
    return 2;
  }
  FILE* f = fopen(argv[1], "rb");
  if (!f) {
    fprintf(stderr, "png2ico: cannot open %s\n", argv[1]);
    return 1;
  }
  fseek(f, 0, SEEK_END);
  const long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  unsigned char* png = size > 0 ? (unsigned char*)malloc((size_t)size) : NULL;
  if (!png || fread(png, 1, (size_t)size, f) != (size_t)size) {
    fprintf(stderr, "png2ico: cannot read %s\n", argv[1]);
    return 1;
  }
  fclose(f);
  /* signature, then IHDR: width and height big-endian at 16 and 20 */
  if (size < 33 || memcmp(png, sig, 8) != 0 || memcmp(png + 12, "IHDR", 4) != 0) {
    fprintf(stderr, "png2ico: %s is not a PNG\n", argv[1]);
    return 1;
  }
  const unsigned long w = (unsigned long)png[16] << 24 | (unsigned long)png[17] << 16 | png[18] << 8 | png[19];
  const unsigned long h = (unsigned long)png[20] << 24 | (unsigned long)png[21] << 16 | png[22] << 8 | png[23];
  if (w == 0 || h == 0 || w > 256 || h > 256) {
    fprintf(stderr, "png2ico: %lux%lu does not fit an icon (256x256 at most)\n", w, h);
    return 1;
  }
  unsigned char head[22] = {0};
  put16(head + 2, 1);               /* type: icon */
  put16(head + 4, 1);               /* one image */
  head[6] = (unsigned char)(w & 0xFF); /* 0 = 256 */
  head[7] = (unsigned char)(h & 0xFF);
  put16(head + 10, 1);              /* planes */
  put16(head + 12, 32);             /* bits per pixel */
  put32(head + 14, (unsigned long)size);
  put32(head + 18, sizeof head);    /* the image's offset */
  FILE* o = fopen(argv[2], "wb");
  if (!o || fwrite(head, 1, sizeof head, o) != sizeof head || fwrite(png, 1, (size_t)size, o) != (size_t)size) {
    fprintf(stderr, "png2ico: cannot write %s\n", argv[2]);
    return 1;
  }
  fclose(o);
  free(png);
  return 0;
}
