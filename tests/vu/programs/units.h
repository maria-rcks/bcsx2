// What the small programs for the vector units share: their instructions as numbers, and how they are loaded and started.
// Every line that these programs print says ok or WRONG. No console has run them yet: what is right comes from ps2tek and
// from the console's own test results in ps2autotests where they touch the same thing.
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#define SAY(what, right) printf("%s %s\n", (right) ? "ok   " : "WRONG", what)
typedef unsigned long long u64_;
typedef volatile unsigned int reg;
#define PAIR(up, low) (((u64_)(up) << 32) | (unsigned)(low))
// Upper halves: nothing, and the bits that stand above it
#define UP 0x000002ffu
#define E_BIT 0x40000000u
#define M_BIT 0x20000000u
#define D_BIT 0x10000000u
#define T_BIT 0x08000000u
// Lower halves
#define LOW 0x8000033cu
#define IADDIU(t, s, n) (0x10000000u | (((n) >> 11 & 15) << 21) | ((t) << 16) | ((s) << 11) | ((n) & 0x7ff))
#define ISUBIU(t, s, n) (0x12000000u | (((n) >> 11 & 15) << 21) | ((t) << 16) | ((s) << 11) | ((n) & 0x7ff))
#define IBNE(t, s, to) (0x52000000u | ((t) << 16) | ((s) << 11) | ((to) & 0x7ff))
#define XGKICK(s) (0x800006fcu | ((s) << 11))
#define XTOP(t) (0x800006bcu | ((t) << 16))
#define ISW_X(t, n, s) (0x0b000000u | ((t) << 16) | ((s) << 11) | ((n) & 0x7ff))
// VF t, all four fields = VI s
#define MFIR(t, s) (0x81e003fdu | ((t) << 16) | ((s) << 11))
// VF d.w = VF00.w * Q
#define MULQ_W(d) PAIR(0x0020001cu | ((d) << 6), LOW)
// Counts VI r down from n and does nothing else: four pairs, about 3 n cycles
#define WAIT(r, n) PAIR(UP, IADDIU(r, 0, n)), PAIR(UP, ISUBIU(r, r, 1)), PAIR(UP, IBNE(r, 0, -2)), PAIR(UP, LOW)
#define END PAIR(UP | E_BIT, LOW), PAIR(UP, LOW)

#define VU0_CODE ((volatile u64_ *)0x11000000)
#define VU1_CODE ((volatile u64_ *)0x11008000)
#define VU1_DATA ((volatile unsigned *)0x1100c000)
#define CFC2(n, i) ({ int x_; __asm__ volatile("sync.p\n cfc2" i " %0, $" #n : "=r"(x_)); x_; })
#define CTC2(x, n, i) __asm__ volatile("ctc2" i " %0, $" #n "\n sync.p" : : "r"(x))
static inline void load(volatile u64_ *to, const u64_ *code, int pairs) { for (int i = 0; i < pairs; i++) to[i] = code[i]; __asm__ volatile("sync.l"); }
static inline void rest(int n) { for (volatile int i = 0; i < n; i++); }
static inline int over(void) { printf("the end\n"); SleepThread(); return 0; }
