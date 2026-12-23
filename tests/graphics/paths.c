/* 6: what happens to data of path 3 while it is masked, and when the transfer counts as done. */
#include "gs.h"
#define STAT R32(0x10003020)
static void start(void) {
  packet[0] = (u64)used | 1 << 15 | 1ull << 60; packet[1] = 14;
  FlushCache(0);
  R32(0x1000a010) = (u32)packet & 0x1fffffff; R32(0x1000a020) = used + 1; R32(0x1000a000) = 0x101;
  for (volatile int i = 0; i < 10000; i++) ;
}
static void show(const char *when) {
  printf("%s: status %08x, dma %s, %d left\n", when, (unsigned)STAT, R32(0x1000a000) & 0x100 ? "runs" : "done", (int)R32(0x1000a020));
}
int main(void) {
  for (int more = 0; more < 20; more += 11) {
    clear(CT32, Z32, 0); send();
    show("before");
    R32(0x10003010) = 1;
    show("masked");
    set(PRIM, SPRITE); set(RGBAQ, rgba(1, 2, 3, 4)); set(XYZ2, xyz(0, 0, 0)); set(XYZ2, xyz(128, 128, 0));
    for (int i = 0; i < more; i++) set(TEXFLUSH, 0);
    start();
    printf("%d quadwords, ", used + 1); show("sent");
    R32(0x10003010) = 0;
    for (volatile int i = 0; i < 10000; i++) ;
    show("unmasked");
    used = 0;
    numbers("picture", 0, CT32, 0, 8);
  }
  return 0;
}
