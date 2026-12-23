// Controllers, memory cards and the multitap with the drivers in the console's ROM, when there is no multitap: then every port has
// one slot, and no program may believe in more. `serial.c` asks the same from the serial port's library.
// Built for six sets of drivers: the ROM's, ps2sdk's on the ROM's library of the serial port, ps2sdk's alone, and the same three of the
// early kind (EARLY), as the first games bring them. Those know no multitap.
// No console has printed these lines yet: what is right is what ps2sdk's own drivers do.
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <libmc.h>
#include <libmtap.h>
#include "say.h"
#ifdef EARLY
#define CARDS MC_TYPE_MC
#else
#define CARDS MC_TYPE_XMC
#endif
static char first[256] __attribute__((aligned(64))), second[256] __attribute__((aligned(64)));
#ifndef EARLY
static int call(int number, int port, int value) {
	static SifRpcClientData_t client[5];
	static int data[16] __attribute__((aligned(64)));
	SifRpcClientData_t *c = &client[number > 0x80000903 ? number - 0x800009fe + 3 : number - 0x80000901];
	while (!c->server) if (SifBindRpc(c, number, 0) < 0) return -99;
	data[0] = port; data[1] = value;
	return SifCallRpc(c, 1, 0, data, 8, data, 8, NULL, NULL) < 0 ? -99 : data[1];
}
#endif
// Waits for the call to the card that was just made.
static int done(void) {
	int r = -99;
	mcSync(0, NULL, &r);
	return r;
}
static int card(int port, int slot, int *type, int *space, int *format) {
	int r = -99;
	*type = *space = *format = 77;
	mcGetInfo(port, slot, type, space, format);
	mcSync(0, NULL, &r);
	return r;
}

int main(void) {
	int r, type, space, format;
	struct padButtonStatus b;
	SifInitRpc(0);
	SifLoadFileInit();
	static const char *drivers[] = { DRIVERS };
	for (r = 1, type = 0; type < (int)(sizeof drivers / sizeof *drivers); type++) r = r && SifLoadModule(drivers[type], 0, NULL) > 0;
	SAY("the drivers are loaded", r);
#ifdef SERIAL
	r = SifLoadStartModule("host:parts/serial.irx", 0, NULL, &type);
	SAY("a module uses the serial port's library", r > 0 && type == 1);
#endif

#ifndef EARLY
	SAY("the multitap's servers answer", mtapInit() == 1);
	SAY("no multitap is there", mtapPortOpen(0) < 0 && mtapPortOpen(1) < 0 && mtapGetConnection(0) == 0 && mtapGetConnection(1) == 0);
	SAY("so a port has one slot", call(0x800009fe, 0, 0) == 1);
#ifdef SERIAL
	// ps2sdk's driver writes eight numbers into an array of four here, and that ends it.
	SAY("and only that one can be chosen", call(0x800009ff, 0, 0) == 1 && call(0x800009ff, 0, 1) < 0);
#endif
	SAY("a port can be closed", mtapPortClose(0) == 1);
#endif

	padInit(0);
	SAY("controllers have two ports with one slot", padGetPortMax() == 2 && padGetSlotMax(0) == 1 && padGetSlotMax(1) == 1);
	SAY("the first slot opens", padPortOpen(0, 0, first) == 1);
	// A later driver opens slots that aren't there, an early one doesn't. That gets the empty second port.
#ifdef EARLY
	SAY("and the second doesn't", padPortOpen(0, 1, second) == 0);
	SAY("the other port opens", padPortOpen(1, 0, second) == 1);
#else
	SAY("and so does the second", padPortOpen(0, 1, second) == 1);
#endif
	for (int i = 0; i < 200 && padGetState(0, 0) != PAD_STATE_STABLE; i++) for (volatile int k = 0; k < 200000; k++) {}
	SAY("a controller is in the first", padGetState(0, 0) == PAD_STATE_STABLE);
#ifdef EARLY
	SAY("and nothing in the other port", padGetState(1, 0) == PAD_STATE_DISCONN);
#else
	SAY("and nothing in the second", padGetState(0, 1) == PAD_STATE_DISCONN && padGetReqState(0, 1) == PAD_RSTAT_COMPLETE);
	SAY("the second can be closed, once", padPortClose(0, 1) == 1 && padPortClose(0, 1) == 0);
#endif
	for (volatile int k = 0; k < 20000000; k++) {}
	SAY("the first one stays as it is", padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &b) > 0 && b.btns == 0xffff);
	SAY("no motors in a slot that isn't there", padInfoAct(0, 1, -1, 0) <= 0);

	SAY("the cards' server answers", mcInit(CARDS) >= 0);
	r = card(0, 0, &type, &space, &format);
	int again = card(0, 0, &type, &space, &format);
	SAY("a card is in the first slot", r > -10 && again > -10 && type == MC_TYPE_PS2);
	// ps2sdk's drivers say only once that a card isn't formatted.
	if (r == -2) { mcFormat(0, 0); SAY("a new card is formatted", done() == 0); }
	static unsigned char out[3000] __attribute__((aligned(64))), in[3000] __attribute__((aligned(64)));
	for (int i = 0; i < 3000; i++) out[i] = i * 7 + (i >> 8);
	mcOpen(0, 0, "/slots", sceMcFileCreateFile | sceMcFileAttrWriteable);
	int file = done();
	mcWrite(file, out, 3000);
	int wrote = done();
	mcClose(file);
	SAY("a file is written", file >= 0 && wrote == 3000 && done() == 0);
	mcOpen(0, 0, "/slots", sceMcFileAttrReadable);
	file = done();
	mcRead(file, in, 3000);
	int got = done();
	mcClose(file);
	SAY("and read again", file >= 0 && got == 3000 && done() == 0 && !memcmp(in, out, 3000));
	mcDelete(0, 0, "/slots");
	SAY("and removed", done() == 0);
	again = card(0, 0, &type, &space, &format);
	r = card(1, 0, &type, &space, &format);
	SAY("and none in the other port", r <= -10 && type == 0 && space == 0);
	mcOpen(1, 0, "/none", O_RDONLY);
	mcSync(0, NULL, &r);
	SAY("so no file can be opened there", r <= -10);
#if defined SERIAL && !defined EARLY
	// ps2sdk's driver doesn't ask whether the slot could be changed, and finds the first slot's card again.
	r = card(0, 1, &type, &space, &format);
	SAY("and none in the second slot", r <= -10 && type == 0 && space == 0);
#endif
	SAY("and the first card is still there", card(0, 0, &type, &space, &format) == again && type == MC_TYPE_PS2);
	printf("done\n");
	return 0;
}
