/* 1: which pixels a primitive covers. */
#include "gs.h"
#define BLACK 0x80000000u
#define WHITE 0x80ffffffu
static void begin(int prim) { clear(CT32, Z32, BLACK); set(ALPHA, 0x44); set(PRIM, prim); set(RGBAQ, rgba(255, 255, 255, 128)); }
int main(void) {
  char name[64];
  for (int d = 0; d < 16; d += 5) {
    begin(POINT);
    for (int i = 0; i < 4; i++) set(XYZ2, xyz(16 + i * 64 + d, 32 + i * 5, 0));
    sprintf(name, "points, x + %d/16", d); shapes(name, BLACK, WHITE, 16, 6);
  }
  for (int d = 0; d < 16; d += 5) {
    begin(SPRITE); set(XYZ2, xyz(32 + d, 16 + d, 0)); set(XYZ2, xyz(160 + d, 64 + d, 0));
    sprintf(name, "sprite + %d/16", d); shapes(name, BLACK, WHITE, 16, 6);
  }
  static const int lines[][4] = { {16, 16, 208, 16}, {208, 16, 16, 16}, {16, 16, 208, 96}, {208, 96, 16, 16}, {20, 25, 201, 90},
    {16, 112, 112, 16}, {16, 16, 48, 160}, {48, 160, 16, 16}, {16, 16, 160, 160}, {23, 23, 151, 40} };
  for (int aa = 0; aa < 2; aa++) for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++) {
    const int *l = lines[i];
    begin(LINE | (aa ? AA1 : 0)); set(XYZ2, xyz(l[0], l[1], 0)); set(XYZ2, xyz(l[2], l[3], 0));
    sprintf(name, "line %d,%d %d,%d%s", l[0], l[1], l[2], l[3], aa ? " smooth" : ""); shapes(name, BLACK, WHITE, 16, 12);
  }
  static const int tris[][6] = { {16, 16, 208, 16, 16, 160}, {208, 16, 208, 160, 16, 160}, {16, 16, 230, 60, 90, 170},
    {8, 8, 200, 8, 104, 152}, {23, 41, 197, 23, 61, 173}, {16, 16, 32, 16, 230, 170}, {17, 17, 31, 17, 31, 31}, {0, 0, 240, 8, 0, 16} };
  for (int aa = 0; aa < 2; aa++) for (unsigned i = 0; i < sizeof tris / sizeof *tris; i++) {
    const int *t = tris[i];
    begin(TRI | (aa ? AA1 : 0));
    for (int k = 0; k < 6; k += 2) set(XYZ2, xyz(t[k], t[k + 1], 0));
    sprintf(name, "triangle %d,%d %d,%d %d,%d%s", t[0], t[1], t[2], t[3], t[4], t[5], aa ? " smooth" : ""); shapes(name, BLACK, WHITE, 16, 12);
  }
  /* Smooth edges together with blending and the alpha test: which alpha counts? */
  static const int ways[][3] = { {0, 128, 0}, {ABE, 128, 0}, {ABE, 64, 0}, {0, 64, 0}, {ABE, 0, 0}, {ABE, 0, 1}, {ABE, 64, 1}, {0, 0, 1} };
  for (unsigned i = 0; i < sizeof ways / sizeof *ways; i++) {
    begin(TRI | AA1 | ways[i][0]); set(RGBAQ, rgba(255, 255, 255, ways[i][1]));
    if (ways[i][2]) set(TEST, 1 | 7 << 1 | 1 << 16 | 1 << 17); /* only where alpha isn't 0 */
    set(XYZ2, xyz(23, 41, 0)); set(XYZ2, xyz(197, 23, 0)); set(XYZ2, xyz(61, 173, 0));
    sprintf(name, "smooth%s, alpha %d%s", ways[i][0] ? " and blended" : "", ways[i][1], ways[i][2] ? ", tested" : ""); shapes(name, BLACK, WHITE, 16, 12);
    numbers("  with alpha", 0, CT32, 3, 16);
  }
  return 0;
}
