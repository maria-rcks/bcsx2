// A module that `loader.c` loads, starts, stops and removes. It has a library `tlib`, version 1.V.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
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
	if (argc == 2 && !strcmp(argv[1], "leave")) return MODULE_NO_RESIDENT_END;
	SAY("  its library is new", RegisterLibraryEntries(&_exp_tlib) == 0);
	return MODULE_REMOVABLE_END;
}
