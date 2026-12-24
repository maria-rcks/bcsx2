// VU0 while the main processor uses it as its coprocessor: who waits for whom.
#include "units.h"
#define CALL(at) __asm__ volatile("vcallms " #at)
#define RUNS() (CFC2(29, ".ni") & 1)

// At 0: a long wait, then VI03 = 7 and all of VF03 = 7.
static const u64_ slow[] = { WAIT(2, 2000), PAIR(UP, IADDIU(3, 0, 7)), PAIR(UP, MFIR(3, 3)), END };
// At 16: a wait, the M bit, a long wait, then VI04 = VI05.
static const u64_ meets[] = { WAIT(2, 300), PAIR(UP | M_BIT, LOW), WAIT(2, 2000), PAIR(UP, IADDIU(4, 5, 0)), END };
// At 32: VI06 = VI06 + 1 behind a wait.
static const u64_ counts[] = { WAIT(2, 500), PAIR(UP, IADDIU(6, 6, 1)), END };

// At 48: a wait, the M bit, and four pairs behind it VI04 = VI05. Then the same again, into VI07.
static const u64_ soon[] = { WAIT(2, 300), PAIR(UP | M_BIT, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, IADDIU(4, 5, 0)),
	WAIT(2, 300), PAIR(UP | M_BIT, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, IADDIU(7, 5, 0)), END };
// At 80: VF05w = VF00w * Q, which is Q, at once, and VF06w the same after 12 pairs.
static const u64_ divided[] = { MULQ_W(5), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW),
	PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), PAIR(UP, LOW), MULQ_W(6), PAIR(UP, LOW), END };

int main(void) {
	int x; static unsigned v[4] __attribute__((aligned(16)));
	load(VU0_CODE, slow, sizeof slow / 8); load(VU0_CODE + 16, meets, sizeof meets / 8); load(VU0_CODE + 32, counts, sizeof counts / 8); load(VU0_CODE + 48, soon, sizeof soon / 8); load(VU0_CODE + 80, divided, sizeof divided / 8);

	CTC2(0, 3, ".ni"); CALL(0); x = CFC2(3, ".ni");
	SAY("without an interlock CFC2 reads while the program runs", x == 0 && RUNS());
	x = CFC2(3, ".i");
	SAY("CFC2.I waits for the end", x == 7 && !RUNS());

	CTC2(0, 3, ".ni"); __asm__ volatile("vsub.xyzw $vf3, $vf3, $vf3"); CALL(0);
	__asm__ volatile("qmfc2.ni $8, $vf3\n sq $8, 0(%0)" : : "r"(v) : "$8", "memory"); x = v[0];
	__asm__ volatile("qmfc2.i $8, $vf3\n sq $8, 0(%0)" : : "r"(v) : "$8", "memory");
	SAY("QMFC2 reads at once, and QMFC2.I waits for the end", x == 0 && v[0] == 7 && v[3] == 7 && !RUNS());

	CTC2(1, 5, ".ni"); CTC2(0, 4, ".ni"); CALL(0x80); CTC2(2, 5, ".i"); x = RUNS();
	SAY("CTC2.I goes on at the M bit, before the end", x == 1);
	x = CFC2(4, ".i");
	SAY("and the program gets what it wrote", x == 2);

	CTC2(1, 5, ".ni"); CTC2(0, 4, ".ni"); CTC2(0, 7, ".ni"); CALL(0x180); CTC2(2, 5, ".i"); CTC2(3, 5, ".i"); x = CFC2(7, ".i");
	SAY("also when it reads it four pairs behind the M bit, twice", CFC2(4, ".i") == 2 && x == 3);

	// 1 / 1, waited for, then 1 / 2 and the program right behind it
	static float two[4] __attribute__((aligned(16))) = { 2, 2, 2, 2 };
	for (int turn = 0; turn < 3; turn++) {
		__asm__ volatile("lqc2 $vf7, 0(%0)\n vdiv $Q, $vf0w, $vf0w\n vwaitq\n vdiv $Q, $vf0w, $vf7w\n vcallms 0x280\n sqc2 $vf5, 0(%1)" : : "r"(two), "r"(v) : "memory"); x = v[3];
		__asm__ volatile("sqc2 $vf6, 0(%0)" : : "r"(v) : "memory");
	}
	SAY("a quotient that is on its way when a program starts arrives in it", x == 0x3f800000 && v[3] == 0x3f000000);

	CTC2(1, 5, ".ni"); CALL(0x80); x = CFC2(4, ".i");
	SAY("the M bit doesn't free CFC2.I", x == 1 && !RUNS());

	CTC2(0, 3, ".ni"); CALL(0); __asm__ volatile("vitof0.xyzw $vf4, $vf3"); x = RUNS();
	__asm__ volatile("sqc2 $vf4, 0(%0)" : : "r"(v) : "memory");
	SAY("a calculation waits for the end and uses its result", x == 0 && v[0] == 0x40e00000);

	CTC2(0, 6, ".ni"); CALL(0x100); CALL(0x100); CALL(0x100); x = CFC2(6, ".i");
	SAY("a program that is called while one runs waits for it", x == 3);

	CTC2(0, 6, ".ni"); CTC2(32, 27, ".ni"); __asm__ volatile("vcallmsr $vi27"); __asm__ volatile("vcallmsr $vi27"); x = CFC2(6, ".i");
	SAY("and the same with VCALLMSR, which takes its place from CMSAR0", x == 2);

	CTC2(0, 6, ".ni"); CALL(0x100); CTC2(1, 28, ".ni"); x = RUNS(); rest(3000);
	SAY("a break stops the program at once, and it doesn't go on", x == 0 && CFC2(6, ".i") == 0);
	CALL(0x100); x = CFC2(6, ".i");
	SAY("and the next one runs from its beginning", x == 1);
	return over();
}
