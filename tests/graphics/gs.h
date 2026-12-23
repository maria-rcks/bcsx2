/* Draws with plain GIF packets, reads the picture back and prints it. For a real console or bcsx2. */
#include <kernel.h>
#include <stdio.h>
#include <tamtypes.h>

#define R32(a) (*(volatile u32 *)(a))
#define R64(a) (*(volatile u64 *)(a))

enum { PRIM, RGBAQ, ST, UV, XYZF2, XYZ2, TEX0 = 6, CLAMP = 8, FOG = 10, TEX1 = 0x14, XYOFFSET = 0x18, PRMODECONT = 0x1a,
       TEXA = 0x3b, FOGCOL = 0x3d, TEXFLUSH = 0x3f, SCISSOR = 0x40, ALPHA = 0x42, DIMX = 0x44, DTHE, COLCLAMP, TEST,
       PABE = 0x49, FBA, FRAME = 0x4c, ZBUF = 0x4e, BITBLTBUF = 0x50, TRXPOS, TRXREG, TRXDIR, FINISH = 0x61 };
enum { POINT, LINE, LINESTRIP, TRI, STRIP, FAN, SPRITE };
enum { GOURAUD = 8, TME = 16, FGE = 32, ABE = 64, AA1 = 128, FST = 256 };
enum { CT32, CT24, CT16, CT16S = 10, Z32 = 0x30, Z24, Z16, Z16S = 0x3a };

/* The picture is at page 0, depth at page 64, textures at block 6144. Each 64 pixels wide. */
#define ZPAGE 64
#define TEXBLOCK 6144

static u64 packet[2 * 2048] __attribute__((aligned(64)));
static u32 back[64 * 64] __attribute__((aligned(64)));
static int used;

static void set(int reg, u64 value) {
  packet[2 + used * 2] = value;
  packet[3 + used * 2] = reg;
  used++;
}
static void send(void) {
  set(FINISH, 0);
  packet[0] = (u64)used | 1 << 15 | 1ull << 60;
  packet[1] = 14;
  R64(0x12001000) = 2;
  FlushCache(0);
  R32(0x1000a010) = (u32)packet & 0x1fffffff;
  R32(0x1000a020) = used + 1;
  R32(0x1000a000) = 0x101;
  while (R32(0x1000a000) & 0x100) ;
  while (!(R64(0x12001000) & 2)) ;
  used = 0;
}

#define MAYBE __attribute__((unused))
/* The bits of a float. */
static MAYBE u64 bits(float x) { union { float f; u32 u; } b = { x }; return b.u; }

static MAYBE u64 rgba(u32 r, u32 g, u32 b, u32 a) { return r | g << 8 | b << 16 | (u64)(a << 24) | 0x3f800000ull << 32; }
/* Sixteenths of a pixel. */
static u64 xyz(int x, int y, u32 z) { return (u64)((x + 0x6000) & 0xffff) | (u64)((y + 0x6000) & 0xffff) << 16 | (u64)z << 32; }
static MAYBE u64 uv(int u, int v) { return (u64)u | (u64)v << 16; }

/* A picture of 64 by 64 pixels in one color, with a depth buffer of zeros. */
static MAYBE void clear(int psm, int zpsm, u32 color) {
  set(PRMODECONT, 1); set(XYOFFSET, 0x6000 | 0x6000ull << 32); set(SCISSOR, 63ull << 16 | 63ull << 48);
  set(FRAME, 1 << 16 | (u64)psm << 24); set(ZBUF, ZPAGE | (u64)(zpsm & 15) << 24); set(TEST, 1 << 16 | 1 << 17);
  set(COLCLAMP, 1); set(DTHE, 0); set(PABE, 0); set(FBA, 0); set(TEXA, 0x80ull << 32); set(CLAMP, 0); set(TEX1, 0);
  set(PRIM, SPRITE); set(RGBAQ, color | 0x3f800000ull << 32); set(XYZ2, xyz(0, 0, 0)); set(XYZ2, xyz(1024, 1024, 0));
}

/* Reads w by h pixels at x, y of the buffer at `page` into `back`. The width has to be a multiple of 8. */
static void readback(int page, int psm, int x, int y, int w, int h) {
  int bits = (psm & 15) == CT24 ? 24 : (psm & 15) == CT32 ? 32 : 16, n = (w * h * bits / 8 + 15) / 16;
  send();
  set(BITBLTBUF, page * 32 | 1 << 16 | (u64)psm << 24); set(TRXPOS, x | y << 16); set(TRXREG, w | (u64)h << 32);
  set(TEXFLUSH, 0);
  send();
  /* TRXDIR has to be the last register written. */
  packet[0] = 1 | 1 << 15 | 1ull << 60; packet[1] = 14; packet[2] = 1; packet[3] = TRXDIR;
  FlushCache(0);
  R32(0x10003c00) = 1 << 23;
  R64(0x12001040) = 1;
  R32(0x1000a010) = (u32)packet & 0x1fffffff; R32(0x1000a020) = 2; R32(0x1000a000) = 0x101;
  while (R32(0x1000a000) & 0x100) ;
  R32(0x10009010) = (u32)back & 0x1fffffff; R32(0x10009020) = n; R32(0x10009000) = 0x100;
  while (R32(0x10009000) & 0x100) ;
  R64(0x12001040) = 0;
  R32(0x10003c00) = 0;
  FlushCache(0);
}

/* Pixels as letters: '.' where `color` is still there, '#' for `full`, and else the red part. */
static MAYBE void shapes(const char *name, u32 color, u32 full, int w, int h) {
  readback(0, CT32, 0, 0, w, h);
  volatile u32 *p = (volatile u32 *)((u32)back | 0x20000000);
  printf("%s\n", name);
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      u32 c = p[y * w + x];
      if (c == color) printf(" ."); else if (c == full) printf(" #"); else printf("%02x", (unsigned)(c & 255));
    }
    printf("\n");
  }
}
/* One row of numbers. */
static MAYBE void numbers(const char *name, int page, int psm, int y, int w) {
  readback(page, psm, 0, y, w, 1);
  int half = (psm & 15) == CT16 || (psm & 15) == CT16S;
  printf("%s:", name);
  for (int x = 0; x < w; x++) {
    if (half) printf(" %04x", ((volatile u16 *)((u32)back | 0x20000000))[x]);
    else printf(" %08x", (unsigned)((volatile u32 *)((u32)back | 0x20000000))[x]);
  }
  printf("\n");
}
/* A texture of w by h pixels of 32 bits, 64 wide in memory. */
static MAYBE void texture(const u32 *from, int w, int h) {
  set(BITBLTBUF, (u64)TEXBLOCK << 32 | 1ull << 48); set(TRXPOS, 0); set(TRXREG, w | (u64)h << 32); set(TRXDIR, 0);
  for (int i = 0; i < w * h; i += 2) set(0x54, from[i] | (u64)from[i + 1] << 32);
  set(TEXFLUSH, 0);
}
