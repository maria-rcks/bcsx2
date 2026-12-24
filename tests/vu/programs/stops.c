// The D and T bits: a unit that stops for them says so, interrupts the main processor and can go on later. And the interrupt bit
// of VIF1's commands: which of them stop it, and that each interrupt comes by itself, as programs count them.
#include "units.h"
#define STATE() CFC2(29, ".ni")
#define GS_CSR (*(volatile u64_ *)0x12001000)
static volatile int rang[2];
static int ring0(int c) { (void)c; rang[0]++; ExitHandler(); return 0; }
static int ring1(int c) { (void)c; rang[1]++; ExitHandler(); return 0; }
static void clear(void) { rang[0] = rang[1] = 0; CTC2(0, 3, ".ni"); }
// One command for VIF1, and nothing behind it. The interface takes 128 bits at a time.
static void vif1(unsigned a) {
	static unsigned q[4] __attribute__((aligned(16))); q[0] = a;
	__asm__ volatile("lq $8, 0(%0)\n sq $8, 0(%1)\n sync.l" : : "r"(q), "r"(0x10005000) : "$8", "memory");
}

// At 0: VI03 = 1, a pair with the bit, and VI03 = 7 at the end. The same with the other bit at 16.
#define PROGRAM(bit) WAIT(2, 50), PAIR(UP, IADDIU(3, 0, 1)), PAIR(UP | (bit), LOW), PAIR(UP, LOW), PAIR(UP, IADDIU(3, 0, 7)), END
static const u64_ d[] = { PROGRAM(D_BIT) }, t[] = { PROGRAM(T_BIT) };
// VU1 stores VI03 where the main processor can see it: before and behind the bit. VI04 is 0.
#define PROGRAM1(bit) WAIT(2, 50), PAIR(UP, IADDIU(3, 0, 1)), PAIR(UP, ISW_X(3, 32, 0)), PAIR(UP | (bit), LOW), PAIR(UP, LOW), PAIR(UP, IADDIU(3, 0, 7)), PAIR(UP, ISW_X(3, 32, 0)), END
static const u64_ d1[] = { PROGRAM1(D_BIT) }, t1[] = { PROGRAM1(T_BIT) };
// XGKICK of quadword 16, and the bit in the pair behind it
static const u64_ kicks[] = { PAIR(UP, IADDIU(1, 0, 16)), PAIR(UP, LOW), PAIR(UP, XGKICK(1)), PAIR(UP | D_BIT, LOW), PAIR(UP, LOW), END };
#define SEEN1 VU1_DATA[32 * 4]

// ---- The interrupt bit. A list lies in `list`, four words a line, and goes to VIF1 by channel 1.
#define VIF1_STAT (*(reg *)0x10003c00)
#define VIF1_FBRST (*(reg *)0x10003c10)
#define VIF1_MARK (*(reg *)0x10003c30)
#define VIF1_CODE (*(reg *)0x10003c80)
#define LABELS() (*(volatile unsigned *)0x12001084)
#define CH(n, r) (*(reg *)(0x10008000 + (n) * 0x1000 + (r)))
#define BIT 0x80000000u
#define MARK(n) (0x07000000u | (n))
#define FLUSH 0x11000000u
#define DIRECT(n) (0x50000000u | (n))
static unsigned list[4096 * 4] __attribute__((aligned(16))), third[8] __attribute__((aligned(16)));
static int lines, seen, others;
static volatile unsigned codes[8];
static void line(unsigned a, unsigned b, unsigned c, unsigned d) { unsigned *p = list + lines++ * 4; p[0] = a; p[1] = b; p[2] = c; p[3] = d; }
static void nothing(int n) { while (n--) line(0, 0, 0, 0); }
// A packet for the graphics chip that writes one bit to LABEL
static void label(unsigned bit) { line(0x8001, 0x10000000, 0xe, 0); line(bit, bit, 0x62, 0); }
static void clean(void) {
	VIF1_FBRST = 1; lines = seen = others = 0; memset((void *)codes, 0, sizeof codes); memset(list, 0, sizeof list);
	volatile unsigned *q = VU1_DATA; q[0] = 0x8001; q[1] = 0x10000000; q[2] = 0xe; q[3] = 0; q[4] = 0; q[5] = 0xff; q[6] = 0x62; q[7] = 0;
	FlushCache(0); static unsigned none[8] __attribute__((aligned(16))) = { 0x8001, 0x10000000, 0xe, 0, 0, 0xff, 0x62, 0 };
	CH(2, 0x10) = (unsigned)none; CH(2, 0x20) = 2; CH(2, 0) = 0x101; while (CH(2, 0) & 0x100); rest(500);
}
static void send(void) { FlushCache(0); CH(1, 0x10) = (unsigned)list; CH(1, 0x20) = lines; CH(1, 0) = 0x101; }
static void chain(void) { FlushCache(0); CH(1, 0x20) = 0; CH(1, 0x30) = (unsigned)list; CH(1, 0) = 0x145; }
static int note(int c) { (void)c; codes[seen++ & 7] = VIF1_CODE; ExitHandler(); return 0; }
// As a game does it: a FLUSH stops the interface until its own work is done. Of the others every second one starts a picture's
// data on path 3 and lets VIF1 go on, and the first one is only counted.
static int pairs(int c) {
	(void)c; unsigned code = VIF1_CODE; codes[seen++ & 7] = code;
	if (code == (FLUSH | BIT)) VIF1_FBRST = 8; else if (++others == 2) { others = 0; CH(2, 0x10) = (unsigned)third; CH(2, 0x20) = 2; CH(2, 0) = 0x101; VIF1_FBRST = 8; }
	ExitHandler(); return 0;
}
// Before any STCYCL, as a program begins. Then a cycle of 0, which means 256: only its first lines take data.
#define STCYCL(cl, wl) (0x01000000u | (wl) << 8 | (cl))
#define UNPACK(n) (0x6c000000u | (n) << 16)
static void unpacks(void) {
	volatile unsigned *q = VU1_DATA; clean();
	line(0, 0, 0, UNPACK(2)); line(0x45000000, 2, 3, 4); line(5, 6, 7, 0x45000008); line(MARK(9), 0, 0, 0); send(); rest(2000);
	SAY("an UNPACK before any STCYCL takes its data", q[0] == 0x45000000 && q[3] == 4 && q[4] == 5 && q[7] == 0x45000008 && VIF1_MARK == 9 && !(VIF1_STAT & 0x2000));
	clean(); line(0, 0, STCYCL(2, 0), UNPACK(4)); line(11, 12, 13, 14); line(21, 22, 23, 24); line(MARK(10), STCYCL(1, 1), 0, 0); send(); rest(2000);
	SAY("a write cycle of 0 is one of 256, and fills", q[0] == 11 && q[4] == 21 && q[8] == 21 && q[15] == 24 && VIF1_MARK == 10);
	clean(); line(0, 0, 0, UNPACK(2)); line(31, 32, 33, 34); line(41, 42, 43, 44); line(MARK(11), 0, 0, 0); send(); rest(2000);
	SAY("a reset leaves the cycle as it is", q[0] == 31 && q[4] == 41 && VIF1_MARK == 11);
}
static void interrupts(void) {
	int id = AddIntcHandler(5, note, 0); EnableIntc(5);
	clean(); line(MARK(5) | BIT, 0, 0, MARK(6)); send(); rest(2000);
	SAY("MARK with the bit interrupts and doesn't stop", seen == 1 && VIF1_MARK == 6 && !(VIF1_STAT & 0x400) && !(CH(1, 0) & 0x100));
	clean(); line(FLUSH | BIT, MARK(7), 0, 0); send(); rest(2000);
	SAY("FLUSH with it stops before the next command", seen == 1 && codes[0] == (FLUSH | BIT) && VIF1_MARK != 7 && (VIF1_STAT & 0xc00) == 0xc00);
	VIF1_FBRST = 8; rest(500);
	SAY("which comes when it is let go", seen == 1 && VIF1_MARK == 7 && !(VIF1_STAT & 0xc00));
	clean(); line(0, 0, 0, DIRECT(2) | BIT); label(1); line(MARK(8), 0, 0, 0); send(); rest(2000);
	SAY("DIRECT with it sends its packet, interrupts and stops", seen == 1 && LABELS() == 1 && VIF1_MARK != 8 && codes[0] == (DIRECT(2) | BIT));
	VIF1_FBRST = 8; rest(500); SAY("and goes on", seen == 1 && VIF1_MARK == 8);
	clean(); line(MARK(1) | BIT, 0, 0, 0); nothing(3000); line(MARK(2) | BIT, 0, 0, 0); nothing(900); line(0, 0, 0, MARK(3) | BIT); send(); rest(30000);
	SAY("three far apart in one transfer are three interrupts", seen == 3 && VIF1_MARK == 3);
	clean(); line(FLUSH | BIT, 0, 0, 0); nothing(100); send(); rest(3000); int held = CH(1, 0) & 0x100; VIF1_FBRST = 8; rest(3000);
	SAY("the channel waits while it stands, and then ends", held && !(CH(1, 0) & 0x100) && seen == 1);
	RemoveIntcHandler(5, id); id = AddIntcHandler(5, pairs, 0);

	// The same with commands in the tags, and a game's order: twice counted, twice let go.
	static const unsigned packet[8] = { 0x8001, 0x10000000, 0xe, 0, 0x10, 0x10, 0x62, 0 }; memcpy(third, packet, sizeof packet);
	clean();
	line(0x10000000 | 1200, 0, MARK(1) | BIT, 0); nothing(1200);
	line(0x10000002, 0, FLUSH, DIRECT(2) | BIT); label(1);
	line(0x10000002, 0, FLUSH | BIT, DIRECT(2)); label(2);
	line(0x10000000 | 1200, 0, MARK(2) | BIT, 0); nothing(1200);
	line(0x10000000, 0, FLUSH | BIT, 0x10000000 | BIT);
	line(0x70000002, 0, 0, DIRECT(2)); label(4);
	chain(); rest(60000);
	SAY("a list with all of it, as a game counts them, comes to its end", !(CH(1, 0) & 0x100) && !(VIF1_STAT & 0xc00) && seen == 6 && !others);
	SAY("in the right order, with path 3 beside", LABELS() == 0x17 && (codes[1] >> 24) == 0xd0 && codes[2] == (FLUSH | BIT) && codes[4] == (FLUSH | BIT));
	RemoveIntcHandler(5, id); VIF1_FBRST = 1;
}

int main(void) {
	int x, bits;
	load(VU0_CODE, d, sizeof d / 8); load(VU0_CODE + 16, t, sizeof t / 8);
	load(VU1_CODE, d1, sizeof d1 / 8); load(VU1_CODE + 16, t1, sizeof t1 / 8); load(VU1_CODE + 32, kicks, sizeof kicks / 8);
	AddIntcHandler(6, ring0, 0); AddIntcHandler(7, ring1, 0); EnableIntc(6); EnableIntc(7);

	clear(); CTC2(0, 28, ".ni"); __asm__ volatile("vcallms 0"); x = CFC2(3, ".i"); rest(100);
	SAY("VU0 doesn't care for the D bit unless it is asked to", x == 7 && (STATE() & 0xff) == 0 && !rang[0]);
	__asm__ volatile("vcallms 0x80"); x = CFC2(3, ".i"); rest(100);
	SAY("nor for the T bit", x == 7 && (STATE() & 0xff) == 0 && !rang[0]);

	clear(); CTC2(4, 28, ".ni"); __asm__ volatile("vcallms 0"); x = CFC2(3, ".i"); bits = STATE() & 0xff; rest(100);
	SAY("asked for D it stops there, says so and interrupts", x == 1 && bits == 2 && rang[0] == 1);
	CTC2(CFC2(26, ".ni"), 27, ".ni"); __asm__ volatile("vcallmsr $vi27"); x = CFC2(3, ".i"); rest(100);
	SAY("and goes on from where it stood", x == 7 && (STATE() & 0xff) == 0 && rang[0] == 1);
	clear(); __asm__ volatile("vcallms 0x80"); x = CFC2(3, ".i"); rest(100);
	SAY("asked for D it runs through T", x == 7 && !rang[0]);

	clear(); CTC2(8, 28, ".ni"); __asm__ volatile("vcallms 0x80"); x = CFC2(3, ".i"); bits = STATE() & 0xff; rest(100);
	SAY("asked for T it stops there", x == 1 && bits == 4 && rang[0] == 1);
	CTC2(2, 28, ".ni");
	SAY("a reset takes the bit away", (STATE() & 0xff) == 0);

	clear(); SEEN1 = 0; CTC2(0x400, 28, ".ni"); CTC2(0, 31, ".ni"); rest(2000); bits = STATE() & 0xff00;
	SAY("VU1 stops for D as well", SEEN1 == 1 && bits == 0x200 && rang[1] == 1 && !rang[0]);
	vif1(0x17000000); rest(2000);
	SAY("and MSCNT lets it go on", SEEN1 == 7 && (STATE() & 0xff00) == 0 && rang[1] == 1);
	clear(); SEEN1 = 0; CTC2(0x800, 28, ".ni"); CTC2(16, 31, ".ni"); rest(2000); bits = STATE() & 0xff00;
	SAY("and for T", SEEN1 == 1 && bits == 0x400 && rang[1] == 1);

	// A packet that writes SIGNAL, which the main processor sees in CSR
	volatile unsigned *q = VU1_DATA + 16 * 4;
	q[0] = 0x8001; q[1] = 0x10000000; q[2] = 0xe; q[3] = 0; q[4] = 1; q[5] = 1; q[6] = 0x60; q[7] = 0; __asm__ volatile("sync.l");
	GS_CSR = 1; clear(); CTC2(0x400, 28, ".ni"); CTC2(32, 31, ".ni"); rest(2000);
	SAY("a packet right before the stop still goes out", rang[1] == 1 && (GS_CSR & 1));
	unpacks();
	interrupts();
	return over();
}
