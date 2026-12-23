// Exceptions, and the small functions of the libraries for the bus, the channels, the timers and the threads.
// No console has printed these lines yet: what is right comes from ps2sdk's headers and its own modules.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <excepman.h>
#include <intrman.h>
#include <ssbusc.h>
#include <dmacman.h>
#include <timrman.h>
#include <xthbase.h>
#include <thsemap.h>
#include "say.h"
IRX_ID("exceptions", 1, 1);

// Three functions as the system wants them: two words for its own use, then code that may only change $1 and $26. The first
// counts and hands on to the next, the others count and go on behind the instruction. `cause` is what 0x40c holds.
extern u32 first[], second[], other[];
volatile int firsts, seconds, others;
volatile u32 cause;
#define COUNT(n) " lui $26, %hi(" #n ")\n addiu $26, $26, %lo(" #n ")\n lw $1, 0($26)\n nop\n addiu $1, $1, 1\n sw $1, 0($26)\n"
#define GO_ON " lw $26, 0x404($0)\n lw $1, 0x400($0)\n nop\n addiu $26, $26, 4\n jr $26\n rfe\n"
__asm__(".section .text\n.set push\n.set noreorder\n.set noat\n.globl first\n.globl second\n.globl other\n"
	"first: .word 0, 0\n" COUNT(firsts) " lui $26, %hi(first)\n lw $26, %lo(first)($26)\n nop\n jr $26\n nop\n"
	"second: .word 0, 0\n" COUNT(seconds) " lw $1, 0x40c($0)\n lui $26, %hi(cause)\n sw $1, %lo(cause)($26)\n" GO_ON
	"other: .word 0, 0\n" COUNT(others) GO_ON ".set pop\n.previous\n");
static int stop(int x) { __asm__ volatile("break 1" : : : "memory"); return x + 1; }

int _start(int argc, char **argv) {
	int r, i, before, all, ids[32];

	SAY("two functions for one exception", RegisterPriorityExceptionHandler(9, 3, (void *)second) == 0 && RegisterPriorityExceptionHandler(9, 1, (void *)first) == 0);
	SAY("none twice, and none for an exception that isn't there", RegisterExceptionHandler(9, (void *)first) == -52 && RegisterExceptionHandler(16, (void *)other) == -50);
	for (r = i = 0; i < 3; i++) r = stop(r);
	SAY("both are called, and the program goes on", r == 3 && firsts == 3 && seconds == 3);
	SAY("they see what it was", (cause & 0x7c) == 9 << 2);
	CpuSuspendIntr(&before);
	stop(0);
	SAY("interrupts that were off stay off", CpuSuspendIntr(&i) == -102);
	CpuResumeIntr(before);
	SAY("a function is taken back, once", ReleaseExceptionHandler(9, (void *)first) == 0 && ReleaseExceptionHandler(9, (void *)first) == -51);
	stop(0);
	SAY("then only the other is called", firsts == 4 && seconds == 5);
	r = ReleaseExceptionHandler(9, (void *)second);
	SAY("one for all the rest", r == 0 && RegisterDefaultExceptionHandler((void *)other) == 0);
	stop(0);
	__asm__ volatile(".word 0xffffffff\n.word 0x4c000000");
	SAY("gets a break, and instructions that aren't there", others == 3);
	SAY("and is taken back, once", ReleaseDefaultExceptionHandler((void *)other) == 0 && ReleaseDefaultExceptionHandler((void *)other) == -51);

	SetDelay(4, 0x1234);
	SAY("the bus keeps its settings", GetDelay(4) == 0x1234 && SetDelay(3, 1) == -1);
	SetCommonDelay(0x1325);
	SetRecoveryTime(5);
	SAY("the common ones are parts of one word", GetCommonDelay() == 0x1325 && GetHoldTime() == 2 && GetStrobeTime() == 1);
	dmac_set_dpcr3(0x777);
	SAY("so do the channels", dmac_get_dpcr3() == 0x777);
	r = AllocHardTimer(1, 32, 1);
	SetHoldMode(2, 5);
	SAY("and the timers", r > 0 && GetHoldMode(2) == 5);

	iop_sys_status_t s;
	iop_thread_run_status_t t;
	iop_sema_t plain = { 0, 0, 0, 1 }, by_priority = { SA_THPRI | SA_IHTHPRI, 0, 0, 1 }, wrong = { 2, 0, 0, 1 };
	int a = CreateSema(&plain), b = CreateSema(&by_priority);
	SAY("semaphores of every kind, and no other", a > 0 && b > 0 && CreateSema(&wrong) == -401);
	SAY("the state of the system", ReferSystemStatus(&s, sizeof s) == 0 && s.status == 0 && ReferSystemStatus(&s, 8) == -1);
	SAY("and of this thread", ReferThreadRunStatus(0, &t, sizeof t) == 0 && t.status == THS_RUN && t.currentPriority == 8);
	r = GetThreadmanIdList(2, ids, 32, &all);
	for (i = 0; i < r && ids[i] != a; i++) {}
	SAY("semaphores are listed", r == all && i < r);
	SAY("a list of an unknown kind isn't there", GetThreadmanIdList(77, ids, 32, &all) == -431);
	printf("done\n");
	return MODULE_NO_RESIDENT_END;
}
