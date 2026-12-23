/* 2: how color, fog, depth and texture position change inside a primitive. */
#include "gs.h"
static void tri(int prim, int x0, u32 c0, int x1, u32 c1, u32 c2, u32 z0, u32 z1, u32 z2) {
  clear(CT32, Z32, 0); set(PRIM, prim);
  set(RGBAQ, c0 | 0x3f800000ull << 32); set(XYZ2, xyz(x0, 0, z0));
  set(RGBAQ, c1 | 0x3f800000ull << 32); set(XYZ2, xyz(x1, 0, z1));
  set(RGBAQ, c2 | 0x3f800000ull << 32); set(XYZ2, xyz(x0, 512, z2));
}
int main(void) {
  static const int widths[] = { 256, 160, 112, 251, 48 };
  char name[64];
  for (int i = 0; i < 5; i++) for (int up = 0; up < 2; up++) {
    u32 a = up ? 0x00000000 : 0xffffffff, b = up ? 0xffffffff : 0;
    tri(TRI | GOURAUD, 0, a, widths[i], b, a, up ? 0 : 0xffffffff, up ? 0xffffffff : 0, up ? 0 : 0xffffffff);
    sprintf(name, "color %s over %d/16", up ? "0 to 255" : "255 to 0", widths[i]); numbers(name, 0, CT32, 0, 16);
    sprintf(name, "depth %s over %d/16", up ? "up" : "down", widths[i]); numbers(name, ZPAGE, Z32, 0, 16);
    numbers("  row 5", 0, CT32, 5, 16);
  }
  tri(TRI | GOURAUD, 0, 0x20406080, 256, 0x81a3c5e7, 0x7f3b1d0f, 1000, 123456789, 0xfffffff0);
  for (int y = 0; y < 16; y += 5) { sprintf(name, "mixed, row %d", y); numbers(name, 0, CT32, y, 16); numbers("  depth", ZPAGE, Z32, y, 16); }
  for (int dx = 0; dx < 16; dx += 5) {
    tri(TRI | GOURAUD, dx, 0, 256 + dx, 0xffffffff, 0, 0, 65536, 0);
    sprintf(name, "color, x + %d/16", dx); numbers(name, 0, CT32, 0, 24); numbers("  depth", ZPAGE, Z32, 0, 24);
  }
  clear(CT32, Z32, 0); set(PRIM, LINE | GOURAUD);
  set(RGBAQ, rgba(0, 255, 7, 0)); set(XYZ2, xyz(0, 0, 0)); set(RGBAQ, rgba(255, 0, 99, 255)); set(XYZ2, xyz(240, 0, 999));
  numbers("line", 0, CT32, 0, 16); numbers("  depth", ZPAGE, Z32, 0, 16);
  return 0;
}
