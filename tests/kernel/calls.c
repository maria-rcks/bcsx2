// Kernel functions that commercial programs use and ps2sdk's own don't: alarms after the library's repair, the address
// translation, the settings and a reset. Every line says ok or WRONG. No console has printed them yet: what is right comes from
// ps2sdk's headers and ps2tek.
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <osd_config.h>
#define SAY(what, right) printf("%s %s\n", (right) ? "ok   " : "WRONG", what)
// The library would put its own functions in the place of the kernel's, and then nothing here would reach those.
DISABLE_PATCHED_FUNCTIONS();
static int call(int n, int a, int b, int c, int d, int e) {
	register int v1 __asm__("$3") = n, a0 __asm__("$4") = a, a1 __asm__("$5") = b, a2 __asm__("$6") = c, a3 __asm__("$7") = d, t0 __asm__("$8") = e, v0 __asm__("$2");
	__asm__ volatile("syscall" : "=r"(v0) : "r"(v1), "r"(a0), "r"(a1), "r"(a2), "r"(a3), "r"(t0) : "memory");
	return v0;
}
static volatile int rang, theirs;
static void ring(int id, unsigned short time, void *arg) { (void)id; (void)time; rang = (int)arg; }
// Stands for the repaired functions of a library. They count on timer 3, so none of them may ever run here.
static int never(void) { theirs++; return 0; }
static void wait(int lines) { for (volatile int i = 0; i < lines * 2000; i++) if (rang) break; }

// A function for exceptions, as the kernel calls it: notes Cause and BadVAddr, and goes on behind the instruction.
unsigned cause, bad;
void skip(void);
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.globl skip\nskip:\n"
	"mfc0 $26, $13\nla $27, cause\nsw $26, 0($27)\nmfc0 $26, $8\nla $27, bad\nsw $26, 0($27)\n"
	"mfc0 $26, $14\naddiu $26, $26, 4\nmtc0 $26, $14\nsync.p\neret\nnop\n.set pop\n");
static int code(void) { int c = (cause >> 2) & 31; cause = 0; return c; }

int main(void) {
	for (int n = 0xfc; n <= 0xff; n++) call(0x74, n, (int)never, 0, 0, 0);
	call(0x74, 0x12c, (int)never, 0, 0, 0);
	rang = 0; int id = call(0xfc, 20, (int)ring, 77, 0, 0); wait(400);
	SAY("an alarm goes off after a library has repaired the alarms", rang == 77 && theirs == 0 && id >= 0);
	rang = 0; id = call(0xfc, 40, (int)ring, 78, 0, 0); call(0xfe, id, 0, 0, 0, 0); wait(200);
	SAY("one that was taken back doesn't", rang == 0);

	unsigned mask = 1, high = 1, even = 1, odd = 1;
	int i = call(0x55, 0x1e000, 0x50000000, 0x00000000 | 0x1f, 0x1f, 0);
	SAY("an entry of the translation can be made", i >= 0 && i < 48);
	SAY("and read", call(0x57, i, (int)&mask, (int)&high, (int)&even, (int)&odd) == i && mask == 0x1e000 && high == 0x50000000 && even == 0x1f && odd == 0x1f);
	SAY("and found by its address", call(0x58, 0x50000000, (int)&mask, (int)&even, (int)&odd, 0) == i);
	SAY("and changed", call(0x56, i, 0x1e000, 0x60000000, 0x1f, 0x1f) == i && call(0x58, 0x50000000, (int)&mask, (int)&even, (int)&odd, 0) < 0);
	SAY("there are 48 and no more", call(0x57, 48, (int)&mask, (int)&high, (int)&even, (int)&odd) < 0);

	ee_kmode_enter(); *(volatile unsigned *)0x80078010 = 0x12345678; unsigned corner = *(volatile unsigned *)0xffff8010; ee_kmode_exit();
	SAY("the kernel's corner is also at the end of the addresses", corner == 0x12345678);

	ConfigParam c; memset(&c, 0, sizeof c); GetOsdConfigParam(&c);
	SAY("the owner speaks English", c.japLanguage == 1 && c.version == 1 && c.language == LANGUAGE_ENGLISH && c.screenType == TV_SCREEN_43);
	unsigned char in[4] = { 0, 0x90, 2, 9 }, out[4] = { 1, 1, 1, 1 };
	call(0x6e, (int)in, 4, 0, 0, 0); call(0x6f, (int)out, 2, 1, 0, 0);
	SAY("the newer settings are kept, from any byte on", out[0] == 0x90 && out[1] == 2 && out[2] == 1);

	int zero = 0, x = 5;
	for (int n = 4; n <= 13; n++) call(0x0e, n, (int)skip, 0, 0, 0);
	__asm__ volatile("teq %0, $0" : : "r"(zero)); SAY("a trap goes to the program's own function, and the program goes on", code() == 13);
	__asm__ volatile("break"); SAY("a break too", code() == 9);
	__asm__ volatile("tne %0, $0" : : "r"(zero)); SAY("a trap that isn't taken doesn't", code() == 0);
	__asm__ volatile("lw %0, 0(%1)" : "+r"(x) : "r"(0x100001)); SAY("a load from an odd address too, and its register stays", code() == 4 && x == 5);
	SAY("which it was is known", bad == 0x100001);
	static int two[2] = { 7, 7 }; __asm__ volatile("sw $0, 2(%0)" : : "r"(two)); SAY("a store to one too, and nothing is written", code() == 5 && two[0] == 7 && two[1] == 7);
	__asm__ volatile("sw $0, 4(%0)\n\tlw %1, 0(%0)" : : "r"(two), "r"(x)); SAY("right ones go on as before", code() == 0 && two[1] == 0);
	__asm__ volatile(".word 0x4c000000"); SAY("an unknown instruction too", code() == 10);
	rang = 0; call(0xfc, 20, (int)ring, 80, 0, 0); wait(400);
	SAY("interrupts come again afterwards", rang == 80);
	for (int n = 4; n <= 13; n++) call(0x0e, n, 0, 0, 0, 0);

	*(volatile unsigned *)0x1000a020 = 5; call(1, 0x7f, 0, 0, 0, 0);
	SAY("a reset empties the channel to the graphics chip", *(volatile unsigned *)0x1000a020 == 0);
	rang = 0; call(0xfc, 20, (int)ring, 79, 0, 0); wait(400);
	SAY("and alarms go on after it", rang == 79);
	printf("done\n");
	return 0;
}
