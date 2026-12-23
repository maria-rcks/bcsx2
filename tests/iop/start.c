// Loads the modules in MODULES, one after the other. The last is a test that says itself what is wrong.
#include <stdio.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include "say.h"
int main(void) {
	static const char *modules[] = { MODULES };
	int i, id = 1, left = 0;
	SifInitRpc(0);
	SifLoadFileInit();
	for (i = 0; i < (int)(sizeof modules / sizeof *modules) && id > 0; i++) id = SifLoadStartModule(modules[i], 0, NULL, &left);
	SAY("the modules were loaded, and the test has left", id > 0 && left == 1);
	printf("done\n");
	return 0;
}
