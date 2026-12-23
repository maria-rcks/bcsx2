// The main processor's half of `disc.c`.
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libcdvd.h>
#include "say.h"
static unsigned char buf[4096] __attribute__((aligned(64)));

int main(void) {
	unsigned char b[64] = { 0 };
	u32 state = 99;
	int r, left = 0;
	u16 word = 0;
	u8 bad = 1;
	sceCdlFILE f;
	sceCdRMode how = { 0, SCECdSpinNom, SCECdSecS2048, 0 };
	sceCdCLOCK k;
	SifInitRpc(0);
	SifLoadFileInit();
	r = SifLoadStartModule("cdrom0:\\DISC.IRX;1", 0, NULL, &left);
	SAY("the module came from the disc and has left", r > 0 && left == 1);
	sceCdInit(SCECdINIT);
	SAY("the drive has a version", sceCdMV(b, &state) == 1 && b[0] == 1);
	SAY("the console has a model", sceCdRM((char *)b, &state) == 1 && !strncmp((char *)b, "SCPH-", 5));
	SAY("the module's word is there", sceCdReadNVM(20, &word, &bad) == 1 && bad == 0 && word == 0x1234);
	r = sceCdOpenConfig(1, 0, 2, &state) == 1 && sceCdReadConfig(b, &state) == 1 && sceCdCloseConfig(&state) == 1;
	SAY("and its two blocks", r && b[1] == 3 && b[29] == 87);
	SAY("and its time", sceCdReadClock(&k) == 1 && k.hour == 0x23 && k.day == 0x29 && k.month == 0x02 && k.year == 0x24);
	SAY("the disc is a DVD", sceCdGetDiskType() == SCECdPS2DVD);
	SAY("a file is found", sceCdSearchFile(&f, "\\ONE.TXT;1") == 1 && f.size == 16);
	FlushCache(0);
	r = sceCdRead(f.lsn, 1, buf, &how);
	sceCdSync(0);
	SAY("and read", r == 1 && !memcmp(buf, "the first layer\n", 16));
	SAY("the disc has its table", sceCdGetToc(buf) == 1 && buf[0] == 4 && buf[17] == 3);
	printf("done\n");
	return 0;
}
