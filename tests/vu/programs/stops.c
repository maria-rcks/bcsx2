// The D and T bits: a unit that stops for them says so, interrupts the main processor and can go on later.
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
	return over();
}
