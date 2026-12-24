// A module that `loader.c` loads, starts, stops and removes. It has a library `tlib`, version 1.V.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <thbase.h>
#include <thsemap.h>
#include "say.h"
#define TEXT_(a) #a
#define TEXT(a) TEXT_(a)
IRX_ID("tmod" TEXT(V), 1, V);

int answer(void) { return 100 + V; }
void nothing(void) {}
int numbers[4] = { 1, 2, 3, 4 }, *third = &numbers[2];
char empty[300];
int _start(int argc, char **argv);
DECLARE_EXPORT_TABLE(tlib, 1, V)
DECLARE_EXPORT(_start) DECLARE_EXPORT(nothing) DECLARE_EXPORT(nothing) DECLARE_EXPORT(nothing) DECLARE_EXPORT(answer)
END_EXPORT_TABLE

// As drivers for the network do it: the thread first, and then the semaphore that it waits for.
static int sema = -1, waited;
static void waiter(void *arg) { (void)arg; waited = 1; SAY("  then it runs, and what it waits for is there", WaitSema(sema) == 0); ExitDeleteThread(); }
static int late(void) {
	iop_thread_t t = { 0x2000000, 0, waiter, 0x800, 48 };
	iop_sema_t s = { 0, 0, 1, 1 };
	iop_thread_info_t me;
	StartThread(CreateThread(&t), 0);
	SAY("  a thread that it starts waits until it has ended its own start", !waited);
	sema = CreateSema(&s);
	SAY("  it runs on a thread for itself, of priority 8", ReferThreadStatus(0, &me) == 0 && me.currentPriority == 8 && me.stackSize == 0x1000);
	return MODULE_REMOVABLE_END;
}

int _start(int argc, char **argv) {
	SAY("  a module's pointers lead to its own data, and what is empty is 0", *third == 3 && empty[299] == 0);
	// A count below 0 means: stop.
	if (argc < 0) {
		SAY("  it is told to stop, with its arguments", argc == -2);
		if (!strcmp(argv[1], "no")) return MODULE_REMOVABLE_END;
		ReleaseLibraryEntries(&_exp_tlib);
		return MODULE_NO_RESIDENT_END;
	}
	if (argc == 3) SAY("  its path and its arguments arrive", !strcmp(argv[0], "path") && !strcmp(argv[1], "one") && !strcmp(argv[2], "two"));
	if (argc == 2 && !strcmp(argv[1], "late")) return late();
	if (argc == 2 && !strcmp(argv[1], "leave")) return MODULE_NO_RESIDENT_END;
	SAY("  its library is new", RegisterLibraryEntries(&_exp_tlib) == 0);
	return MODULE_REMOVABLE_END;
}
