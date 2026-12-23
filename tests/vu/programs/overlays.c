// Programs that are loaded over each other: every start has to run what is in the memory now.
#include "units.h"
#define SEEN(i) VU1_DATA[(48 + (i)) * 4]
static unsigned list[4 * 300] __attribute__((aligned(16)));
static int words;
static void begin(void) { words = 0; }
static void put(unsigned x) { list[words++] = x; }
// MPG: `pairs` pairs to pair `at`. Its data begins at a multiple of 8 bytes.
static void mpg(int at, const u64_ *code, int pairs) {
	while ((words & 1) == 0) put(0);
	put(0x4a000000 | (pairs << 16) | at);
	for (int i = 0; i < pairs; i++) { put((unsigned)code[i]); put((unsigned)(code[i] >> 32)); }
}
static void mscal(int at) { put(0x14000000 | at); }
static void send(void) {
	put(0x10000000); while (words & 3) put(0);
	FlushCache(0);
	*(reg *)0x10009010 = (unsigned)list & 0x1fffffff; *(reg *)0x10009020 = words / 4; *(reg *)0x10009000 = 0x101; __asm__ volatile("sync.l");
	while (*(reg *)0x10009000 & 0x100);
	rest(200); while (CFC2(29, ".ni") & 0x100); rest(200);
}
#define STORE(n, i) PAIR(UP, IADDIU(3, 0, n)), PAIR(UP, ISW_X(3, 48 + (i), 0))
// VI04 counts how often anything ran.
#define COUNT PAIR(UP, IADDIU(4, 4, 1)), PAIR(UP, ISW_X(4, 48 + 7, 0))
#define JR(s) (0x48000000u | ((s) << 11))
#define BAL(t, to) (0x42000000u | ((t) << 16) | ((to) & 0x7ff))
static const u64_ a[] = { STORE(1, 0), COUNT, END }, b[] = { STORE(2, 0), COUNT, END };
// Longer, with a loop: what is left of it behind a shorter one doesn't matter
static const u64_ longer[] = { COUNT, WAIT(2, 5), STORE(3, 0), WAIT(2, 3), STORE(4, 1), END };
// The first half stays, the second is loaded over: it only jumps there.
static const u64_ first[] = { COUNT, PAIR(UP, 0x40000000u | ((40 - 3) & 0x7ff)), PAIR(UP, LOW) };
static const u64_ second1[] = { STORE(11, 2), END }, second2[] = { STORE(12, 2), END };
// A call, a return, and a jump to where VI05 says
static const u64_ jumps[] = { PAIR(UP, BAL(15, 6)), PAIR(UP, LOW), PAIR(UP, JR(5)), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), STORE(5, 3), PAIR(UP, JR(15)), PAIR(UP, LOW) };
static const u64_ there1[] = { STORE(21, 4), END }, there2[] = { STORE(22, 4), END };
#define N(x) (int)(sizeof x / 8)

int main(void) {
	int bad = 0, i;
	for (i = 0; i < 60; i++) { begin(); mpg(0, i & 1 ? b : a, N(a)); mscal(0); send(); if (SEEN(0) != (i & 1 ? 2 : 1)) bad++; }
	SAY("two programs at the same place, one after the other", !bad);
	bad = 0;
	for (i = 0; i < 60; i++) {
		begin(); mpg(0, longer, N(longer)); mscal(0); mpg(0, i & 1 ? b : a, N(a)); mscal(0); send();
		if (SEEN(0) != (i & 1 ? 2 : 1) || SEEN(1) != 4) bad++;
	}
	SAY("a short one over a long one, in one go", !bad);
	bad = 0; begin(); mpg(0, first, N(first)); send();
	for (i = 0; i < 60; i++) { begin(); mpg(40, i & 1 ? second2 : second1, N(second1)); mscal(0); send(); if (SEEN(2) != (i & 1 ? 12 : 11)) bad++; }
	SAY("only the part that it jumps to is new", !bad);
	bad = 0; begin(); mpg(0, jumps, N(jumps)); send();
	for (i = 0; i < 60; i++) {
		static const u64_ set60[] = { PAIR(UP, IADDIU(5, 0, 60)), END }, set70[] = { PAIR(UP, IADDIU(5, 0, 70)), END };
		int far = i >> 1 & 1;
		begin(); mpg(80, far ? set70 : set60, N(set60)); mscal(80); mpg(far ? 70 : 60, i & 1 ? there2 : there1, N(there1)); mscal(0); send();
		if (SEEN(3) != 5 || SEEN(4) != (i & 1 ? 22 : 21)) bad++;
	}
	SAY("and where it only gets by a register", !bad);
	bad = 0;
	for (i = 0; i < 60; i++) { load(VU1_CODE, i & 1 ? b : a, N(a)); CTC2(0, 31, ".ni"); rest(300); if (SEEN(0) != (i & 1 ? 2 : 1)) bad++; }
	SAY("written by the main processor itself", !bad);
	bad = 0;
	// 24 leftovers of different length behind the same two programs
	for (i = 0; i < 480; i++) {
		static u64_ rest_of[24]; for (int k = 0; k < 24; k++) rest_of[k] = PAIR(UP, IADDIU(9, 0, i % 24 + 1));
		begin(); mpg(20, rest_of, i % 24 + 1); mpg(0, i & 1 ? b : a, N(a)); mscal(0); send(); if (SEEN(0) != (i & 1 ? 2 : 1)) bad++;
	}
	SAY("with something else behind them each time", !bad);
	return over();
}
