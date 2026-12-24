// XGKICK while another path has the way: the first packet waits by itself, the second stops VU1.
#include "units.h"
#define GIF_STAT (*(reg *)0x10003020)
#define RUNS() (CFC2(29, ".ni") >> 8 & 1)
// What LABEL left, which the packets here write one bit each of.
#define LABELS() (*(volatile unsigned *)0x12001084)
#define SEEN VU1_DATA[64 * 4]
static unsigned words[8] __attribute__((aligned(16)));
static void path3(unsigned a, unsigned b, unsigned c, unsigned d) {
	words[0] = a; words[1] = b; words[2] = c; words[3] = d;
	__asm__ volatile("lq $8, 0(%0)\n sq $8, 0(%1)\n sync.l" : : "r"(words), "r"(0x10006000) : "$8", "memory");
}
// A packet of our own begins and stays open: a tag for two registers, and the first of them. Register 15 does nothing.
static void close_way(void) { path3(0x8002, 0x10000000, 0xe, 0); path3(0, 0, 0xf, 0); rest(50); }
static void open_way(void) { path3(0, 0, 0xf, 0); rest(2000); }
static void packet(int at, unsigned bit) {
	volatile unsigned *q = VU1_DATA + at * 4;
	q[0] = 0x8001; q[1] = 0x10000000; q[2] = 0xe; q[3] = 0; q[4] = bit; q[5] = bit; q[6] = 0x62; q[7] = 0; __asm__ volatile("sync.l");
}
static void begin(int bits) {
	path3(0x8001, 0x10000000, 0xe, 0); path3(0, bits, 0x62, 0); rest(200); SEEN = 0; __asm__ volatile("sync.l");
}
#define MARK(n) PAIR(UP, IADDIU(3, 0, n)), PAIR(UP, ISW_X(3, 64, 0))
#define KICK(at) PAIR(UP, IADDIU(1, 0, at)), PAIR(UP, LOW), PAIR(UP, XGKICK(1)), PAIR(UP, LOW)
// At 0: one packet. At 32: two, and marks between. At 64: two, the second in the last instruction but one.
static const u64_ one[] = { KICK(16), MARK(1), END };
static const u64_ two[] = { KICK(16), MARK(1), KICK(20), MARK(2), END };
static const u64_ last[] = { KICK(16), MARK(1), PAIR(UP, IADDIU(1, 0, 20)), PAIR(UP, LOW), PAIR(UP | E_BIT, XGKICK(1)), PAIR(UP, LOW) };
#define START(at) CTC2(at, 31, ".ni")

int main(void) {
	int before, label;
	load(VU1_CODE, one, sizeof one / 8); load(VU1_CODE + 32, two, sizeof two / 8); load(VU1_CODE + 64, last, sizeof last / 8);
	packet(16, 1); packet(20, 2);

	begin(3); START(0); rest(1000);
	SAY("a packet goes out", SEEN == 1 && !RUNS() && LABELS() == 1);

	begin(3); close_way(); START(0); rest(1000); before = SEEN; label = LABELS();
	SAY("with its way closed it waits, and the program goes on to its end", before == 1 && !RUNS() && label == 0 && (GIF_STAT & 0x100));
	open_way();
	SAY("and goes out when the way is free", LABELS() == 1 && !(GIF_STAT & 0x100));

	begin(3); START(32); rest(1000);
	SAY("two packets go out", SEEN == 2 && !RUNS() && LABELS() == 3);

	begin(3); close_way(); START(32); rest(1000); before = SEEN;
	SAY("a second one stops the unit while the first waits", before == 1 && RUNS() && LABELS() == 0);
	open_way();
	SAY("and then both go out and the program ends", SEEN == 2 && !RUNS() && LABELS() == 3);

	begin(3); close_way(); START(64); rest(1000);
	SAY("also when it is in the last instruction but one", SEEN == 1 && RUNS() && LABELS() == 0);
	packet(20, 4); open_way();
	SAY("and it is read when it goes out, not before", !RUNS() && (LABELS() & 7) == 5);

	packet(20, 2); begin(7); close_way(); START(32); rest(1000); CTC2(0x200, 28, ".ni"); before = RUNS(); open_way();
	SAY("a reset of the unit takes the second one back", !before && LABELS() == 1 && SEEN == 1);
	begin(7); START(32); rest(1000);
	SAY("and everything works after it", SEEN == 2 && !RUNS() && LABELS() == 3);
	return over();
}
