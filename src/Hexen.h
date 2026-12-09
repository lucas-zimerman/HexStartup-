#pragma once
#include "Image.h"

Image *Image_Create_IndexedHexenGraphic(Image *image, Pixel *palette);
// A lump image made of palette indexes already chosen (width * height bytes, malloc'ed: the image keeps them).
Image *Hexen_CreateIndexedImage(int width, int height, unsigned char *indexes, Pixel *palette);
void Save_HexenPlanarLump(char *PATH, Image *HexenLump);
void Save_HexenBitmapLump(char *PATH, Image *HexenLump);