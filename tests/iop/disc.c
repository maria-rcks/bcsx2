// The disc library from a module. `disc-ee.c` loads it from the disc, and then asks the same from the main processor.
// `disc.sh` makes the two discs, one with one layer and one with two.
// No console has printed these lines yet: what is right comes from ps2sdk's headers and ps2tek.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysmem.h>
#include <sysclib.h>
#include <cdvdman.h>
#include <thevent.h>
#include "say.h"
IRX_ID("disc", 1, 1);
static volatile int told;
// Function 31 of ioman, which ps2sdk's header doesn't name: an order to a device.
extern int order(const char *device, int what, void *in, unsigned size, void *out, unsigned room);
__asm__(".section .text\n.set push\n.set noreorder\n.globl order\n.word 0x41e00000, 0, 0x104\n.ascii \"ioman\\0\\0\\0\"\norder: jr $31\n li $0, 31\n.word 0, 0\n.set pop\n.previous\n");
static void tell(int why) { told = told * 10 + why; }

int _start(int argc, char **argv) {
	unsigned char b[64], in[30], out[30];
	u32 state = 99;
	unsigned second = 0;
	int r, i, layers = 0;
	u16 word = 0;
	u8 bad;
	sceCdlFILE f;
	sceCdRMode how = { 0, SCECdSpinNom, SCECdSecS2048, 0 };
	sceCdCLOCK k;
	unsigned char *buf = AllocSysMemory(0, 8192, 0);

	sceCdInit(SCECdINIT);
	SAY("the drive has a version", sceCdMV(b, &state) == 1 && b[0] == 1);
	SAY("the console has a model", sceCdRM((char *)b, &state) == 1 && state == 0 && !strncmp((char *)b, "SCPH-", 5));
	r = sceCdWriteNVM(20, 0x1234, &bad);
	SAY("a word of its settings is kept", r == 1 && bad == 0 && sceCdReadNVM(20, &word, &bad) == 1 && bad == 0 && word == 0x1234);
	SAY("behind the last one is none", sceCdReadNVM(9999, &word, &bad) == 1 && bad != 0);
	for (i = 0; i < 30; i++) in[i] = i * 3;
	memset(out, 0, 30);
	r = sceCdOpenConfig(1, 1, 2, &state) == 1 && sceCdWriteConfig(in, &state) == 1 && sceCdCloseConfig(&state) == 1;
	r = r && sceCdOpenConfig(1, 0, 2, &state) == 1 && sceCdReadConfig(out, &state) == 1 && sceCdCloseConfig(&state) == 1;
	SAY("and two blocks of them", r && !memcmp(in, out, 30));
	memset(&k, 0, sizeof k);
	k.second = 0x58; k.minute = 0x59; k.hour = 0x23; k.day = 0x29; k.month = 0x02; k.year = 0x24;
	r = sceCdWriteClock(&k);
	memset(&k, 0, sizeof k);
	SAY("the clock can be set", r == 1 && sceCdReadClock(&k) == 1 && k.minute == 0x59 && k.hour == 0x23 && k.day == 0x29 && k.month == 0x02 && k.year == 0x24);

	// The disc itself says with a file how many layers it has.
	int one = sceCdSearchFile(&f, "\\SINGLE.TXT;1");
	r = sceCdReadDvdDualInfo(&layers, &second);
	SAY("the disc knows its layers", r == 1 && layers == !one && (second != 0) == !one);
	SAY("its table too", sceCdGetToc(buf) == 1 && buf[0] == 4 && buf[14] == (one ? 0x01 : 0x21) && buf[17] == 3 && (one || ((buf[25] << 16) | (buf[26] << 8) | buf[27]) == 0));
	SAY("a file is found", sceCdSearchFile(&f, "\\ONE.TXT;1") == 1 && f.size == 16);
	SAY("and isn't on the second layer", sceCdLayerSearchFile(&f, "\\ONE.TXT;1", 1) == 0);
	r = sceCdLayerSearchFile(&f, "\\SUB\\TWO.BIN;1", 1);
	SAY(one ? "without a second layer nothing is found there" : "a file on the second layer is found there", one ? r == 0 : r == 1 && f.size == 3000 && f.lsn >= second);
	if (!one) {
		sceCdCallback(tell);
		r = sceCdRead(f.lsn, 2, buf, &how);
		sceCdSync(0);
		for (i = 0; i < 3000 && buf[i] == (unsigned char)(i * 7 + (i >> 8)); i++) {}
		SAY("and read", r == 1 && sceCdGetError() == 0 && i == 3000);
		SAY("and the program is told once", told == SCECdFuncRead);
		sceCdCallback(NULL);
	}
	r = sceCdReadDVDV(second, 1, buf, &how);
	sceCdSync(0);
	SAY("a whole sector says its layer and its number", r == 1 && buf[0] == (one ? 0x20 : 0x21) && buf[1] == 3 && buf[2] == 0 && buf[3] == 0);
	SAY("the second layer begins with its own description", one || !memcmp(buf + 12, "\1CD001", 6));
	SAY("a waiting time for known things only", sceCdSetTimeout(1, 5000) == 1 && sceCdSetTimeout(7, 1) == 0);
	int flag = 0, kind = 0; iop_event_info_t e;
	r = order("cdrom0:", 0x4391, 0, 0, &flag, 4);
	SAY("the drive has an event flag, by both ways", r == 0 && flag > 0 && sceCdSC(0xfffffff5, &layers) == flag);
	r = ReferEventFlagStatus(flag, &e) == 0 && (e.currBits & 0x15) == 1;
	sceCdRead(16, 4, buf, &how); ReferEventFlagStatus(flag, &e); i = e.currBits & 1;
	SAY("which says when it has nothing to do", r && i == 0 && WaitEventFlag(flag, 1, WEF_AND, &state) == 0 && sceCdSync(1) == 0);
	SAY("its driver knows what disc it is", order("cdrom0:", 0x431f, 0, 0, &kind, 4) == 0 && kind == sceCdGetDiskType());
	SAY("and an order that it doesn't know is an error", order("cdrom0:", 0x4300, 0, 0, &kind, 4) == -5);
	SAY("an unknown order is refused", sceCdApplyNCmd(2, 0, 0) == 1 && sceCdApplyNCmd(0x77, 0, 0) == 0);
	b[0] = 0;
	SAY("the version by the drive's own order", sceCdApplySCmd(3, b, 1, b + 8) == 1 && b[8] == 1);
	SAY("the disc's key can't be read, and that is said", sceCdReadKey(0, 0, 16, b) == 0);
	return MODULE_NO_RESIDENT_END;
}
