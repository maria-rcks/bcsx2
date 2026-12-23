/* 4: blending, fog, dithering and frames with fewer bits. */
#include "gs.h"
static void fill(int prim, u32 color, int f) {
  set(PRIM, SPRITE | prim); set(RGBAQ, color | 0x3f800000ull << 32);
  set(XYZF2, (xyz(0, 0, 0) & 0xffffffff) | (u64)f << 56); set(XYZF2, (xyz(256, 256, 0) & 0xffffffff) | (u64)f << 56);
}
int main(void) {
  static const int alphas[] = { 0x44, 0x11, 0x48, 0x68, 0x42, 0x52, 0x54, 0x64, 0x00, 0x21, 0x89, 0xa1 };
  static const int fixes[] = { 0, 1, 127, 128, 129, 255 };
  char name[64];
  for (int clamp = 1; clamp >= 0; clamp--) for (int i = 0; i < 12; i++) for (int k = 0; k < 6; k++) {
    clear(CT32, Z32, 0x50c81e03); set(COLCLAMP, clamp); set(ALPHA, alphas[i] | (u64)fixes[k] << 32); fill(ABE, 0x7101ff64, 0);
    sprintf(name, "blend %02x fix %d%s", alphas[i], fixes[k], clamp ? "" : " unclamped"); numbers(name, 0, CT32, 0, 4);
  }
  for (int f = 0; f < 4; f++) {
    static const int fog[] = { 0, 1, 128, 255 };
    clear(CT32, Z32, 0); set(FOGCOL, 0x0080ff); fill(FGE, 0x80ff8001, fog[f]);
    sprintf(name, "fog %d", fog[f]); numbers(name, 0, CT32, 0, 4);
  }
  static const int psms[] = { CT32, CT24, CT16, CT16S };
  for (int p = 0; p < 4; p++) {
    clear(psms[p], Z32, 0x80402010); set(ALPHA, 0x54); fill(ABE, 0x7ff3f7ff, 0);
    sprintf(name, "destination alpha, format %d", psms[p]); numbers(name, 0, p == 1 ? CT32 : psms[p], 0, 8);
    for (int clamp = 0; clamp < 2; clamp++) {
      clear(psms[p], Z32, 0); set(DTHE, 1); set(DIMX, 0x7531642053172064ull); set(COLCLAMP, clamp); fill(0, 0x80fc8003, 0);
      for (int y = 0; y < 4; y++) { sprintf(name, "dither format %d%s row %d", psms[p], clamp ? "" : " unclamped", y); numbers(name, 0, p == 1 ? CT32 : psms[p], y, 8); }
    }
  }
  return 0;
}
