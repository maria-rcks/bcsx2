// The sound chip's interrupts, which programs use to stream sound through a voice. `start.c` loads the library first: once the ROM's
// (ours) and once ps2sdk's, which only knows the chip.
// No console has printed these lines yet: what is right comes from the documents about the chip and its predecessor, and ps2sdk's library.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <thbase.h>
#include <libsd.h>
#include "say.h"
IRX_ID("sound", 1, 1);
#define AT 0x20000 // where the voice's sound lies, in bytes
#define BLOCKS 16
static unsigned char sound[BLOCKS * 16 + 64] __attribute__((aligned(64)));
static volatile int called, which, again, stream;
static volatile u32 last, shortest, longest;

static u32 samples(void) {
	iop_sys_clock_t t;
	GetSystemTime(&t);
	return t.lo / 768;
}
// The library has switched the interrupt off before it calls this.
static int ring(int cores, void *data) {
	u32 now = samples(), since = now - last;
	int c;
	if (called > 0 && since < shortest) shortest = since;
	if (called > 0 && since > longest) longest = since;
	last = now;
	called++;
	which |= cores;
	if (stream) sceSdSetAddr(SD_ADDR_IRQA, AT + (called & 1 ? BLOCKS / 2 * 16 : 0));
	for (c = 0; c < 2; c++) if (again && (cores >> c & 1)) sceSdSetCoreAttr(c | SD_CORE_IRQ_ENABLE, 1);
	return *(int *)data == 77;
}
// Counts the interrupts of `ms` milliseconds while half `c` watches the address `at`.
static int count(int c, u32 at, int ms) {
	called = which = 0;
	shortest = ~0u;
	longest = 0;
	sceSdSetAddr(c | SD_ADDR_IRQA, at);
	sceSdSetCoreAttr(c | SD_CORE_IRQ_ENABLE, 1);
	DelayThread(ms * 1000);
	sceSdSetCoreAttr(c | SD_CORE_IRQ_ENABLE, 0);
	return called;
}
static void play(int c, int voice, int volume, int pitch) {
	int v = c | (voice << 1);
	sceSdSetParam(v | SD_VPARAM_VOLL, volume);
	sceSdSetParam(v | SD_VPARAM_VOLR, volume);
	sceSdSetParam(v | SD_VPARAM_PITCH, pitch);
	sceSdSetParam(v | SD_VPARAM_ADSR1, 0x00ff);
	sceSdSetParam(v | SD_VPARAM_ADSR2, 0x1fc0);
	sceSdSetAddr(v | SD_VADDR_SSA, AT);
	sceSdSetSwitch(c | SD_SWITCH_KON, 1 << voice);
}
// By channel 0, because ps2sdk's library waits for ever when it reads by channel 1.
static void copy(int way, int at, int bytes) {
	sceSdVoiceTrans(0, way | SD_TRANS_MODE_DMA, sound, (void *)at, bytes);
	sceSdVoiceTransStatus(0, 1);
}

int _start(int argc, char **argv) {
	static int seventy_seven = 77;
	int n;
	memset(sound, 0, sizeof sound);
	for (n = 0; n < BLOCKS * 16; n++) sound[n] = n % 16 > 1 ? n * 37 : 0;
	for (n = 0; n < BLOCKS; n++) sound[n * 16] = 4;
	sound[1] = 4;                    // the loop begins here
	sound[(BLOCKS - 1) * 16 + 1] = 3; // and here it goes back
	sceSdInit(0);
	copy(SD_TRANS_WRITE, AT, BLOCKS * 16);
	sceSdSetSpu2IntrHandler(ring, &seventy_seven);

	// 100 ms are 4800 samples, a block has 28, and the loop 448.
	again = 1;
	SAY("nobody touches the address, so nothing comes", count(0, 0x60000, 50) == 0);
	play(0, 5, 0x1000, 0x1000);
	n = count(0, AT + 3 * 16, 100);
	SAY("a voice comes by once in every round of its loop", n == 10 || n == 11);
	SAY("in even steps", shortest >= 448 - 16 && longest <= 448 + 16);
	SAY("the first half of the chip asked", which == 1);
	n = count(1, AT + 3 * 16, 100);
	SAY("the other half sees the same memory", (n == 10 || n == 11) && which == 2);
	again = 0;
	SAY("it comes once when nobody switches it on again", count(0, AT + 3 * 16, 100) == 1);
	again = stream = 1;
	n = count(0, AT, 100);
	SAY("an address that moves on is met twice in a round", n >= 20 && n <= 22 && shortest >= 224 - 16 && longest <= 224 + 16);
	stream = 0;
	sceSdSetParam(0 | (5 << 1) | SD_VPARAM_PITCH, 0x2000);
	n = count(0, AT + 3 * 16, 100);
	SAY("twice as high is twice as often", n == 21 || n == 22);
	sceSdSetParam(0 | (5 << 1) | SD_VPARAM_VOLL, 0);
	sceSdSetParam(0 | (5 << 1) | SD_VPARAM_VOLR, 0);
	sceSdSetSwitch(0 | SD_SWITCH_KOFF, 1 << 5);
	DelayThread(20000);
	n = count(0, AT + 3 * 16, 100);
	SAY("a voice that is silent goes on reading", n == 21 || n == 22);
	sceSdSetParam(0 | (5 << 1) | SD_VPARAM_PITCH, 0);

	// The chip writes some of its voices and mixes into small rings of 512 samples.
	n = count(0, 0x800 + 0x100, 200);
	SAY("the rings at the start of the memory go around 94 times a second", n >= 18 && n <= 19 && shortest >= 512 - 16 && longest <= 512 + 16);

	again = 0;
	called = 0;
	sceSdSetAddr(0 | SD_ADDR_IRQA, AT + 0x1080);
	sceSdSetCoreAttr(0 | SD_CORE_IRQ_ENABLE, 1);
	copy(SD_TRANS_WRITE, AT + 0x1000, 128);
	DelayThread(2000);
	SAY("data that goes beside the address doesn't count", called == 0);
	copy(SD_TRANS_WRITE, AT + 0x1080, 64);
	DelayThread(2000);
	SAY("data that goes there does", called == 1);
	sceSdSetCoreAttr(0 | SD_CORE_IRQ_ENABLE, 1);
	copy(SD_TRANS_READ, AT + 0x1040, 128);
	DelayThread(2000);
	SAY("and data that is read from there", called == 2);
	sceSdSetCoreAttr(0 | SD_CORE_IRQ_ENABLE, 0);
	return MODULE_NO_RESIDENT_END;
}
