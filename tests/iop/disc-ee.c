// The main processor's half of `disc.c`.
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libcdvd.h>
#define NEWLIB_PORT_AWARE
#include <iopcontrol.h>
#include <fileio.h>
#include "say.h"
static unsigned char buf[4096] __attribute__((aligned(64)));

// The version of a server, as a game's library asks for it before it does anything else with it.
static const char *version(int server) {
	static SifRpcClientData_t c __attribute__((aligned(64)));
	static char answer[64] __attribute__((aligned(64)));
	memset(&c, 0, sizeof c); memset(answer, 0, sizeof answer); FlushCache(0);
	while (sceSifBindRpc(&c, server, 0) >= 0 && !c.server);
	sceSifCallRpc(&c, 255, 0, 0, 0, answer, 4, 0, 0);
	return answer;
}

// Two modules set a table for messages one after the other. What each of them wants to hear has to arrive.
static int send(int command, int at, int value) {
	static unsigned packet[16] __attribute__((aligned(64)));
	int k, got[3] = { 0, 0, 0 };
	packet[4] = value; sceSifSendCmd(command, packet, 32, 0, 0, 0);
	for (k = 0; k < 100 && !got[1]; k++) SifIopGetVal((at & ~3) + 4, &got[1], LF_VAL_LONG);
	SifIopGetVal(at & ~3, &got[0], LF_VAL_LONG); SifIopGetVal((at & ~3) + 8, &got[2], LF_VAL_LONG);
	return got[1] == value && got[2] ? got[0] : 0;
}
static void messages(const char *size) {
	int first = 0, second = 0, a, b;
	a = SifLoadStartModule("cdrom0:\\PART1.IRX;1", strlen(size) + 1, size, &first);
	b = SifLoadStartModule("cdrom0:\\PART3.IRX;1", strlen(size) + 1, size, &second);
	SAY("two modules have a table for messages", a > 0 && b > 0 && (first & 3) == 2 && (second & 3) == 2);
	a = send(1, first, 77); b = send(3, second, 78);
	SAY("what the first one wants to hear still arrives", a > 0);
	SAY("and what the second one wants", b > 0);
	if (!strcmp(size, "12")) SAY("each with its own global pointer", a == 1 && b == 1);
}

// As a game begins: the second processor starts again with the image on the disc. Its file manager and loader are ps2sdk's own.
static void again(void) {
	int fd, r, left = 0;
	messages("8");
	SAY("without an image the loader fits any version", !memcmp(version(0x80000006), "....", 4));
	SAY("and the file manager is the ROM's", !memcmp(version(0x80000001), "1000", 4));
	fioExit(); SifLoadFileExit(); SifExitRpc();
	while (!SifIopReset("rom0:UDNL cdrom0:\\IOPRP.IMG;1", 0));
	while (!SifIopSync());
	SifInitRpc(0);
	SAY("the image's own loader says its version", !memcmp(version(0x80000006), "3100", 4));
	SifLoadFileInit(); fioInit();
	memset(buf, 0, sizeof buf); FlushCache(0);
	fd = fioOpen("cdrom0:\\ONE.TXT;1", 1);
	r = fioRead(fd, buf, sizeof buf);
	SAY("the image's file manager reads a file", fd >= 0 && r == 16 && !memcmp(buf, "the first layer\n", 16));
	SAY("and finds its place in it", fioLseek(fd, 4, 0) == 4 && fioRead(fd, buf, 5) == 5 && !memcmp(buf, "first", 5) && fioClose(fd) >= 0);
	SAY("one that isn't there is an error", fioOpen("cdrom0:\\NONE.TXT;1", 1) < 0);
	r = SifLoadStartModule("cdrom0:\\DISC.IRX;1", 0, NULL, &left);
	SAY("the image's loader loads a module", r > 0 && left == 1);
	SAY("and one of the ROM", SifLoadModule("rom0:SIO2MAN", 0, NULL) > 0);
	messages("12");
}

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
	again();
	printf("done\n");
	return 0;
}
