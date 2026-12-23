/* 3: which texel a pixel takes, and how several are mixed. */
#include "gs.h"
static u32 image[64];
static void begin(int tfx, int tcc, u64 tex1, int prim, u32 color) {
  clear(CT32, Z32, 0); texture(image, 8, 8);
  set(TEX0, TEXBLOCK | 1 << 14 | 3 << 26 | 3ull << 30 | (u64)tcc << 34 | (u64)tfx << 35); set(TEX1, tex1);
  set(PRIM, prim | TME); set(RGBAQ, color | 0x3f800000ull << 32);
}
static void sprite(int prim, int u0, int u1, int w) {
  if (prim & FST) { set(UV, uv(u0, 8)); set(XYZ2, xyz(0, 0, 0)); set(UV, uv(u1, 120)); set(XYZ2, xyz(w * 16, 128, 0)); return; }
  float s0 = u0 / 128.0f, s1 = u1 / 128.0f, t0 = 8 / 128.0f, t1 = 120 / 128.0f;
  set(ST, bits(s0) | bits(t0) << 32); set(XYZ2, xyz(0, 0, 0));
  set(ST, bits(s1) | bits(t1) << 32); set(XYZ2, xyz(w * 16, 128, 0));
}
int main(void) {
  char name[64];
  for (int i = 0; i < 64; i++) image[i] = (i % 8) * 0x20 | (i / 8) * 0x2000 | (i * 4) << 16 | (i * 2) << 24;
  static const int spans[][3] = { {0, 128, 8}, {8, 136, 8}, {0, 128, 16}, {0, 128, 10}, {0, 80, 16}, {1, 127, 16}, {128, 0, 16}, {120, 376, 16} };
  for (int fst = 0; fst < 2; fst++) for (int smooth = 0; smooth < 2; smooth++) for (int i = 0; i < 8; i++) {
    begin(1, 1, smooth ? 0x60 : 0, SPRITE | (fst ? FST : 0), 0x80808080); sprite(fst ? FST : 0, spans[i][0], spans[i][1], spans[i][2]);
    sprintf(name, "%s%s %d to %d over %d", fst ? "uv" : "st", smooth ? " smooth" : "", spans[i][0], spans[i][1], spans[i][2]);
    numbers(name, 0, CT32, 3, 16);
  }
  static const char *how[] = { "modulate", "decal", "highlight", "highlight2" };
  for (int f = 0; f < 4; f++) for (int tcc = 0; tcc < 2; tcc++) {
    begin(f, tcc, 0, SPRITE | FST, 0x90ff8040); sprite(FST, 0, 128, 8);
    sprintf(name, "%s, texture alpha %s", how[f], tcc ? "on" : "off"); numbers(name, 0, CT32, 6, 8);
  }
  for (int wrap = 0; wrap < 4; wrap++) {
    begin(1, 1, 0, SPRITE | FST, 0x80808080); set(CLAMP, wrap | wrap << 2 | 2 << 4 | 5 << 14 | 1 << 24 | 4ull << 34); sprite(FST, 0, 256, 16);
    sprintf(name, "wrap %d", wrap); numbers(name, 0, CT32, 3, 16);
  }
  /* Perspective: Q goes from 1 to 1/4. */
  for (int smooth = 0; smooth < 2; smooth++) {
    begin(1, 1, smooth ? 0x60 : 0, TRI, 0x80808080);
    float one = 1.0f, small = 0.25f, zero = 0.0f;
    set(RGBAQ, 0x80808080 | bits(one) << 32); set(ST, 0); set(XYZ2, xyz(0, 0, 0));
    set(RGBAQ, 0x80808080 | bits(small) << 32); set(ST, bits(small) | bits(zero) << 32); set(XYZ2, xyz(256, 0, 0));
    set(RGBAQ, 0x80808080 | bits(one) << 32); set(ST, bits(one) << 32); set(XYZ2, xyz(0, 256, 0));
    numbers(smooth ? "perspective smooth" : "perspective", 0, CT32, 0, 16); numbers("  row 7", 0, CT32, 7, 16);
  }
  return 0;
}
