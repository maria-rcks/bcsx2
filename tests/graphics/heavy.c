/* Draws many large textured layers over one another in every field, more than a graphics card can
 * keep up with at a high resolution. For the step down in sharpness. LAYERS sets how many. */
#include "gs.h"
#ifndef LAYERS
#define LAYERS 12
#endif
static u32 image[64];
static void wait_for_field(void) { R64(0x12001000) = 8; while (!(R64(0x12001000) & 8)) ; }
int main(void) {
  for (int i = 0; i < 64; i++) image[i] = (i % 8) * 0x20 | (i / 8) * 0x2000 | (i * 4) << 16 | 0x40u << 24;
  __asm__ volatile("sync.p");
  SetGsCrt(1, 2, 0); /* interlaced, NTSC, whole frames */
  R64(0x12000000) = 1 | 1 << 5 | 1 << 6 | 0xff << 8; R64(0x12000020) = 3;
  R64(0x12000070) = 10 << 9; R64(0x12000080) = 0x27cull | 50 << 12 | 3 << 23 | 2559ull << 32 | 447ull << 44; R64(0x120000e0) = 0;
  for (int n = 0;; n++) {
    set(PRMODECONT, 1); set(XYOFFSET, 0x6000 | 0x6000ull << 32); set(SCISSOR, 639ull << 16 | 447ull << 48);
    set(FRAME, 10 << 16); set(ZBUF, 140 | 1ull << 32); set(TEST, 1 << 16 | 1 << 17); set(COLCLAMP, 1); set(DTHE, 0); set(PABE, 0); set(FBA, 0);
    set(TEXA, 0x80ull << 32); set(CLAMP, 0); set(TEX1, 0x60); set(ALPHA, 0x44);
    texture(image, 8, 8);
    set(TEX0, TEXBLOCK | 1 << 14 | 3 << 26 | 3ull << 30 | 1ull << 34); set(TEXFLUSH, 0);
    for (int i = 0; i < LAYERS; i++) {
      /* Two triangles that turn a little, so that nothing in them is a whole pixel. */
      int a = (n * 3 + i * 40) & 1023, b = 4096 + a;
      set(PRIM, STRIP | TME | ABE | FST); set(RGBAQ, 0x80808080 | 0x3f800000ull << 32);
      set(UV, uv(a, 0)); set(XYZ2, xyz(-200, -200, 1)); set(UV, uv(b, a)); set(XYZ2, xyz(640 * 16 + 200, -100, 1));
      set(UV, uv(0, b)); set(XYZ2, xyz(-100, 448 * 16 + 100, 1)); set(UV, uv(b, b)); set(XYZ2, xyz(640 * 16 + 200, 448 * 16 + 200, 1));
    }
    send(); wait_for_field();
  }
}
