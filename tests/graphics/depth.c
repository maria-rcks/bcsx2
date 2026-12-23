/* 5: depth writes with the test off, and values too large for the format. */
#include "gs.h"
int main(void) {
  static const int formats[] = { Z32, Z24, Z16, Z16S };
  static const u32 depths[] = { 5, 0xffff, 0x10005, 0xffffff, 0x1000005, 0xffffffff };
  char name[64];
  for (int f = 0; f < 4; f++) for (int i = 0; i < 6; i++) {
    clear(CT32, formats[f], 0); set(PRIM, SPRITE); set(RGBAQ, rgba(1, 2, 3, 4)); set(XYZ2, xyz(0, 0, depths[i])); set(XYZ2, xyz(128, 128, depths[i]));
    sprintf(name, "depth %08x in format %02x", (unsigned)depths[i], formats[f]); numbers(name, ZPAGE, f == 1 ? Z32 : formats[f], 0, 8);
  }
  for (int method = 0; method < 4; method++) for (int on = 0; on < 2; on++) {
    clear(CT32, Z32, 0); set(TEST, on << 16 | method << 17); set(PRIM, SPRITE); set(RGBAQ, rgba(9, 9, 9, 9));
    set(XYZ2, xyz(0, 0, 77)); set(XYZ2, xyz(128, 128, 77));
    sprintf(name, "test %s, method %d", on ? "on" : "off", method); numbers(name, 0, CT32, 0, 8); numbers("  depth", ZPAGE, Z32, 0, 8);
  }
  return 0;
}
