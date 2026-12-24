// Kernel functions that commercial programs use and ps2sdk's own don't: alarms after the library's repair, the address
// translation, the settings, video modes, a reset, the table of the kernel's functions and handing over to another program. Every line says ok or WRONG. No console has printed them yet: what is right comes from
// ps2sdk's headers and ps2tek.
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <osd_config.h>
#define SAY(what, right) printf("%s %s\n", (right) ? "ok   " : "WRONG", what)
// The library would put its own functions in the place of the kernel's, and then nothing here would reach those.
DISABLE_PATCHED_FUNCTIONS();
// A function of its own for the compiler, as in a library: what a program puts into the kernel changes registers like any other function.
__attribute__((noipa)) static int call(int n, int a, int b, int c, int d, int e) {
	register int v1 __asm__("$3") = n, a0 __asm__("$4") = a, a1 __asm__("$5") = b, a2 __asm__("$6") = c, a3 __asm__("$7") = d, t0 __asm__("$8") = e, v0 __asm__("$2");
	__asm__ volatile("syscall" : "=r"(v0) : "r"(v1), "r"(a0), "r"(a1), "r"(a2), "r"(a3), "r"(t0) : "memory");
	return v0;
}
static volatile int rang, theirs;
static void wake(int id, unsigned short time, void *arg) { (void)id; (void)time; iSignalSema((int)arg); }
static void ring(int id, unsigned short time, void *arg) { (void)id; (void)time; rang = (int)arg; }
// Stands for the repaired functions of a library. They count on timer 3, so none of them may ever run here.
static int never(void) { theirs++; return 0; }
static void wait(int lines) { for (volatile int i = 0; i < lines * 2000; i++) if (rang) break; }

// A function for exceptions, as the kernel calls it: notes Cause and BadVAddr, and goes on behind the instruction.
volatile unsigned cause, bad;
void skip(void);
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.globl skip\nskip:\n"
	"mfc0 $26, $13\nla $27, cause\nsw $26, 0($27)\nmfc0 $26, $8\nla $27, bad\nsw $26, 0($27)\n"
	"mfc0 $26, $14\naddiu $26, $26, 4\nmtc0 $26, $14\nsync.p\neret\nnop\n.set pop\n");
static int code(void) { int c = (cause >> 2) & 31; cause = 0; return c; }

// For a missing entry: writes one that leads to `lead`, for the address that the kernel left in EntryHi.
volatile unsigned lead, came;
void fill(void);
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.globl fill\nfill:\n"
	"la $26, lead\nlw $26, 0($26)\nmtc0 $26, $2\naddiu $26, $26, 0x40\nmtc0 $26, $3\nmtc0 $0, $5\nsync.p\ntlbwr\nsync.p\n"
	"la $27, came\nlw $26, 0($27)\naddiu $26, $26, 1\nsw $26, 0($27)\neret\nnop\n.set pop\n");
static unsigned entry(void *at) { return (((unsigned)at & 0x1fffffff) >> 12) << 6 | 0x1f; }
static unsigned char room[0x40000] __attribute__((aligned(0x20000)));
// Loops, so that translated code runs into the place too.
static unsigned sum(volatile unsigned *at, int n) { unsigned s = 0; for (int i = 0; i < n; i++) s = s * 3 + at[i]; return s; }
static void maps(void) {
	unsigned *a = (unsigned *)room, *b = (unsigned *)(room + 0x20000);
	for (int i = 0; i < 0x4000; i++) { a[i] = i * 7; b[i] = i * 5; }
	FlushCache(0);
	int i = call(0x55, 0x1e000, 0x50000000, entry(a), entry(room + 0x10000), 0);
	SAY("memory is also at a place that the program made", sum((unsigned *)0x50000000, 0x4000) == sum(a, 0x4000));
	((volatile unsigned *)0x50000000)[9] = 99; ((volatile unsigned *)0x5000fff0)[0] = 98; FlushCache(0);
	SAY("and what is written there is written", ((volatile unsigned *)a)[9] == 99 && ((volatile unsigned *)a)[0x3ffc] == 98);
	call(0x56, i, 0x1e000, 0x50000000, entry(b), entry(b));
	SAY("the place can lead elsewhere later", sum((unsigned *)0x50000000, 0x4000) == sum(b, 0x4000) && sum((unsigned *)0x50010000, 0x4000) == sum(b, 0x4000));
	int k = call(0x55, 0, 0x51002000, entry(room + 0x1000), entry(room + 0x5000), 0);
	SAY("pages of 4 KiB, which are smaller than some hosts'", sum((unsigned *)0x51002000, 0x400) == sum(a + 0x400, 0x400) && sum((unsigned *)0x51003000, 0x400) == sum(a + 0x1400, 0x400));
	int d = call(0x55, 0, 0x52000000, (0x10000000 >> 12) << 6 | 0x17, (0x10000000 >> 12) << 6 | 0x17, 0);
	*(volatile unsigned *)0x52000820 = 0x123; SAY("a device at another place", *(volatile unsigned *)0x10000820 == 0x123 && *(volatile unsigned *)0x52000820 == 0x123);
	call(0x56, i, 0, 0, 0, 0); call(0x56, k, 0, 0, 0, 0); call(0x56, d, 0, 0, 0, 0);
	call(0x0d, 2, (int)fill, 0, 0, 0); call(0x0d, 3, (int)fill, 0, 0, 0);
	lead = entry(b); came = 0; unsigned got = *(volatile unsigned *)0x54000010;
	SAY("a missing place is made by the program's own function", came == 1 && got == 4 * 5);
	lead = entry(a); *(volatile unsigned *)0x55000020 = 77; FlushCache(0);
	SAY("for a store too", came == 2 && ((volatile unsigned *)a)[8] == 77);
	got = *(volatile unsigned *)0x54000014; SAY("and once is enough", came == 2 && got == 5 * 5);
	call(0x0d, 2, 0, 0, 0, 0); call(0x0d, 3, 0, 0, 0, 0);
}

// How long a field is and how many lines pass in it, in every mode. The graphics chip says when one begins.
static unsigned count(void) { unsigned c; __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }
static void field(void) { *(volatile unsigned long *)0x12001000 = 8; while (!(*(volatile unsigned long *)0x12001000 & 8)); }
static int near(unsigned a, unsigned b, unsigned by) { return a - b + by <= 2 * by; }
static void videos(void) {
	// A field in thousandths of a hertz and twice its lines: from the standards of television and VESA.
	static const struct { short mode, both; unsigned rate, halves; const char *name; } all[] = {
		{ 3, 1, 50000, 625, "PAL" }, { 0x50, 0, 59940, 1050, "480p" }, { 0x51, 1, 59940, 1125, "1080i" }, { 0x52, 0, 59940, 1500, "720p" },
		{ 0x53, 0, 50000, 1250, "576p" }, { 0x1a, 0, 59940, 1050, "VGA" }, { 0x1c, 0, 75000, 1000, "VGA with 75 fields" }, { 2, 1, 59940, 525, "NTSC" } };
	for (int i = 0; i < 8; i++) {
		SetGsCrt(all[i].both, all[i].mode, 0);
		field(); field();
		*(volatile unsigned *)0x10000810 = 0x83; *(volatile unsigned *)0x10000800 = 0;
		unsigned from = count(); field(); field(); unsigned took = count() - from, lines = *(volatile unsigned *)0x10000800;
		unsigned right = (unsigned)(294912000ull * 2000 / all[i].rate);
		char what[80]; sprintf(what, "%s: as long as it should be, with its lines", all[i].name);
		SAY(what, near(took, right, right / 1000) && near(lines, all[i].halves, 1));
	}
	rang = 0; SetGsCrt(1, 3, 0); field(); field(); unsigned from = count(); call(0xfc, 100, (int)ring, 81, 0, 0); while (!rang && count() - from < 9000000); from = count() - from;
	SAY("an alarm counts PAL's lines", rang == 81 && near(from, 1887437, 6000));
	SetGsCrt(1, 2, 0); field(); field();
}

// Loops that ask with calls in them. The first two only wait, so their time may pass at once, but no more than that. The others do
// something in each round, and that has to happen.
static int (*volatile between)(void);
static volatile unsigned told;
static int asks(void) { return GetThreadId(); }
// Without a trace of the number in a register.
static int counts(void) { __asm__ volatile("lw $8, 0(%0)\n\taddiu $8, $8, 1\n\tsw $8, 0(%0)\n\tmove $8, $0" : : "r"(&told) : "$8", "memory"); return 0; }
static int starts_dma(void) { *(volatile unsigned *)0x1000e010 = 0; return 0; }
static unsigned until_field(void) {
	unsigned rounds = 0; *(volatile unsigned long *)0x12001000 = 8;
	while (!(*(volatile unsigned long *)0x12001000 & 8)) { int (*f)(void) = between; if (f) f(); rounds++; __asm__ volatile("" : "+r"(rounds)); }
	return rounds;
}
static void until_field_only(void) { *(volatile unsigned long *)0x12001000 = 8; while (!(*(volatile unsigned long *)0x12001000 & 8)) { int (*f)(void) = between; if (f) f(); } }
static void waits(void) {
	const unsigned one = 4920115; // cycles of an NTSC field
	between = asks; field(); unsigned from = count(); for (int i = 0; i < 4; i++) until_field_only();
	SAY("a wait with a call in it ends with the field", near(count() - from, 4 * one, 2000));
	ee_sema_t s; memset(&s, 0, sizeof s); s.max_count = 1; int id = CreateSema(&s);
	from = count(); call(0xfc, 100, (int)wake, id, 0, 0); while (PollSema(id) < 0) asks();
	SAY("one for a semaphore ends when it is there", near(count() - from, 100 * 18742, 30000)); DeleteSema(id);
	field(); from = count(); unsigned rounds = until_field(); SAY("rounds that are counted all happen", rounds > 10000 && near(count() - from, one, 2000));
	between = counts; told = 0; field(); until_field_only(); SAY("in memory too", told > 10000);
	between = starts_dma; field(); from = count(); until_field_only(); SAY("one that writes to a device goes on", near(count() - from, one, 2000));
	between = asks; from = count(); while (count() - from < 1000000) { asks(); (void)*(volatile unsigned *)0x1000f000; }
	SAY("a clock is read as often as the program wants", near(count() - from, 1000000, 1000));
	rounds = 0; from = count(); while (*(volatile unsigned *)0x1000f000 != 0xffffffff && ++rounds < 5000) asks();
	SAY("a wait gives up after its rounds", rounds == 5000 && count() - from < one);
	// Both ends are read anew in each round, as in a wait that gives up. Up and down, by one and by many, with every kind of comparison.
	static volatile unsigned end[6] = { 123400, 7, 77777, 0, 60001, 30000 }; unsigned n[6] = { 0, 90000, 1, 60000, 1, 0 }, took[6]; int right = 1;
#define UNTIL(i, step, more) from = count(); do { (void)*(volatile unsigned *)0x1000f000; __asm__ volatile("" : "+r"(n[i])); n[i] += step; } while (more); took[i] = count() - from
	UNTIL(0, 200, n[0] < end[0]); UNTIL(1, -3, n[1] > end[1]); UNTIL(2, 4, n[2] != end[2]); UNTIL(3, -2, (int)n[3] > 0); UNTIL(4, 5, (int)n[4] < 60000); UNTIL(5, 1, (int)n[5] <= (int)end[5]);
	static const unsigned ends[6] = { 123400, 6, 77777, 0, 60001, 30001 };
	for (int i = 0; i < 6; i++) if (n[i] != ends[i]) { printf("loop %d ends at %u\n", i, n[i]); right = 0; }
	SAY("a wait that counts gives up at exactly its number", right);
	SAY("and after its time", took[0] > 616 * 6 && took[1] > 29998 * 6 && took[2] > 19444 * 6 && took[3] > 30000 * 4 && took[4] > 12000 * 4 && took[5] > 30001 * 6);
	*(volatile unsigned long *)0x12001000 = 8; from = count(); rounds = 0; while (!(*(volatile unsigned long *)0x12001000 & 8)) { rounds += 3; if (rounds > end[0] * 1000) break; }
	SAY("a wait that counts sees what it waits for", (*(volatile unsigned long *)0x12001000 & 8) && count() - from <= one + 2000 && rounds > 10000);
}

// What the console's own libraries do before a game's first line: they put two functions into the kernel, one that looks for a word
// and one that copies, find the kernel's table with them, and then read it, change it and put code beside it.
static unsigned *look(unsigned *from, unsigned *to, unsigned what) { for (; from < to; from++) if (*(volatile unsigned *)from == what) return from; return 0; }
static int copy(unsigned *to, const unsigned *from, int bytes) { for (int i = 0; i < bytes / 4; i++) to[i] = from[i]; return 0; }
static unsigned table;
static unsigned in_table(int n) { volatile unsigned x = 0; call(0x5a, (int)&x, table + n * 4, 4, 0, 0); return x; }
static void to_table(int n, unsigned x) { volatile unsigned y = x; call(0x5a, table + n * 4, (int)&y, 4, 0, 0); }
static volatile int waited = 1;
static int (*their_wait)(int);
static int my_wait(int id) { waited++; return their_wait(id); }
static int answer(int a) { return a + 11; }
static int held(void) { field(); field(); return rang; }
static void in_kernel(void) {
	call(0x74, 0x83, (int)look, 0, 0, 0); call(0x74, 0x5a, (int)copy, 0, 0, 0);
	unsigned from = 0x80000000, a, b; int tries = 0;
	do {
		a = call(0x83, from, 0x80080000, (int)look, 0, 0); b = call(0x83, from, 0x80080000, (int)copy, 0, 0);
		from = (a < b ? a : b) + 4;
	} while (a && b && a - 0x83 * 4 != b - 0x5a * 4 && ++tries < 100);
	table = a - 0x83 * 4;
	SAY("the kernel's table is found by what a program put into it", a && b && table == b - 0x5a * 4);
	if (!a || !b || table != b - 0x5a * 4) return;
	SAY("at once, and nowhere else", !tries && !call(0x83, a + 4, 0x80080000, (int)look, 0, 0) && !call(0x83, b + 4, 0x80080000, (int)copy, 0, 0));
	SAY("it's also where the kernel's own code says", (unsigned)GetSyscallHandler(0x2f) == in_table(0x2f));
	SAY("the kernel says the same address", (unsigned)call(0x5b, 0x2f, 0, 0, 0, 0) == in_table(0x2f) && in_table(0x2f));
	SAY("a function of the kernel can be called there", ((int (*)(void))in_table(0x2f))() == GetThreadId());
	int moved[4] = { 5, 6, 7, 8 }; if (in_table(0x80)) _GetGsDxDyOffset(0x50, &moved[0], &moved[1], &moved[2], &moved[3]);
	SAY("the picture isn't moved, and that is written down", !(moved[0] | moved[1] | moved[2] | moved[3]));
	their_wait = (int (*)(int))in_table(0x44); call(0x74, 0x44, (int)my_wait, 0, 0, 0);
	ee_sema_t s; memset(&s, 0, sizeof s); s.max_count = 1; int id = CreateSema(&s), was = waited; call(0xfc, 100, (int)wake, id, 0, 0);
	SAY("a function around one of the kernel's waits as that one does", WaitSema(id) == id && waited == was + 1);
	unsigned old = in_table(0x50); to_table(0x50, (unsigned)answer);
	SAY("what a program writes into the table by itself counts", call(0x50, 31, 0, 0, 0, 0) == 42);
	to_table(0x50, old); SAY("and it can be put back", call(0x50, 31, 0, 0, 0, 0) != 42);
	static const unsigned sum[] = { 0x00851021, 0x03e00008, 0, 0 }; // addu v0, a0, a1; jr ra
	call(0x5a, 0x80075000, (int)sum, sizeof sum, 0, 0); FlushCache(0); FlushCache(2); call(0x74, 0x51, 0x80075000, 0, 0, 0);
	SAY("code that was put into the kernel runs", call(0x51, 30, 12, 0, 0, 0) == 42);
	call(0x74, 0x52, (int)held, 0, 0, 0); rang = 0; call(0xfc, 20, (int)ring, 83, 0, 0);
	int inside = call(0x52, 0, 0, 0, 0, 0); wait(400);
	SAY("no interrupt comes into such a function, but behind it", inside == 0 && rang == 83);
}

// The program hands over to itself, as a game's starter does to the game. These keep their values: the start only clears what
// has none. `old` counts what the first program's thread and handler still do.
static volatile int old = 1, first = -1;
static int late(int cause) { (void)cause; old++; return 0; }
static void forever(void *arg) { (void)arg; for (;;) old++; }
static int sema(void) { ee_sema_t s; memset(&s, 0, sizeof s); s.max_count = 1; return CreateSema(&s); }
static void hand_over(void) {
	static unsigned char stack[4096] __attribute__((aligned(16)));
	extern void __start(void);
	ee_thread_t t; memset(&t, 0, sizeof t); t.func = forever; t.stack = stack; t.stack_size = sizeof stack; t.gp_reg = &_gp; t.initial_priority = 0x40;
	StartThread(CreateThread(&t), 0); AddIntcHandler(2, late, 0); EnableIntc(2);
	field(); field(); SAY("a handler of its own runs", old > 1);
	static char *args[] = { "starter", "again", "and more" }; old = 1; FlushCache(0);
	call(7, (int)__start, (int)&_gp, 3, (int)args, 0);
}
static int second(int count, char **args) {
	int same = sema() == first; // before anything is printed, because the library makes some for that
	SAY("a program that another one started gets what it was given", count == 3 && !strcmp(args[0], "starter") && !strcmp(args[2], "and more"));
	SAY("it has the first thread, and semaphores count from the beginning", GetThreadId() == 1 && same);
	rang = 0; call(0xfc, 200, (int)ring, 82, 0, 0); field(); field();
	ee_sema_t s; memset(&s, 0, sizeof s); s.max_count = 1; int id = CreateSema(&s); call(0xfc, 100, (int)wake, id, 0, 0); WaitSema(id);
	SAY("the threads and handlers of the one before are gone", rang == 82 && old == 1);
	int was = waited; SignalSema(id); WaitSema(id); SAY("and what it put into the kernel", waited == was);
	printf("done\n");
	return 0;
}

int main(int count, char **args) {
	if (count == 3 && !strcmp(args[1], "again")) return second(count, args);
	first = sema(); DeleteSema(first);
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

	maps();
	videos();
	waits();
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
	static char text[] = "ok    a text for developers is printed\n"; char *said = text; FlushCache(0); call(0x7c, 0x10, (int)&said, 0, 0, 0);
	unsigned open[4] = { 0x210, 0, (unsigned)never, (unsigned)room }; SAY("no developer's machine is there, and that is said", call(0x7c, 1, (int)open, 0, 0, 0) < 0);
	in_kernel();
	hand_over();
	return 0;
}
