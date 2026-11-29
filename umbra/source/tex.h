// Prozedural erzeugter Texturatlas (256x256, 4x4 Kacheln a 64x64), Pixel 0xRRGGBBAA, Zeile 0 = t 0
#pragma once
#define TEX_SIZE 256
void tex_generate(unsigned* rgba);
void tex_generate_extra(int which, unsigned* rgba64); // 1 = Lava, 2 = Wasser (64x64, kachelnd)
