// Noise, pitch modulation and reverb, on the second half of the chip. Everything that it writes to the chip is written down with its
// sample, and `effects.py` plays the same on a model.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <thbase.h>
#include <intrman.h>
#include <libsd.h>
#include "out/parts/sample.h"
IRX_ID("effects", 1, 1);
#define R(at) (*(volatile u16 *)(0xbf900000 + (at)))
#define SAMPLE 0x5010
#define CORE 0x400
#define ATTR 0x59a
#define ON 0x5a0
#define OFF 0x5a4
#define WET_VOLUME 0x78c

static struct { u32 when; u16 at, x; } log[2600];
static int logged, old;
static u32 when, seed = 0x2545f491;
static u32 any(void) { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
static u32 now(void) { iop_sys_clock_t t; GetSystemTime(&t); return t.lo; }
// What is written between these two belongs to one sample.
static void begin(void) { CpuSuspendIntr(&old); while (now() % 768 > 60) {} when = now() / 768; }
static void end(void) { int late = now() / 768 != when; CpuResumeIntr(old); if (late) printf("WRONG the log is too slow\n"); }
static void put(int at, int x) { R(at) = x; log[logged].when = when; log[logged].at = at; log[logged++].x = x; }
static void bits(int at, u32 mask) { put(CORE + at, mask & 0xffff); put(CORE + at + 2, mask >> 16); }
static void voice(int v, int l, int r, int pitch, int a, int b, u32 from) {
	int o = CORE + v * 16, at = CORE + 0x1c0 + v * 12;
	put(o, l); put(o + 2, r); put(o + 4, pitch); put(o + 6, a); put(o + 8, b);
	put(at, from >> 17); put(at + 2, from >> 1 & 0xffff);
}
static void volume(int l, int r) { put(WET_VOLUME, l); put(WET_VOLUME + 2, r); }

// In the order of the first PlayStation's registers, with distances in 8 bytes. The third is far too loud.
static const u16 rooms[3][32] = {
	{ 0x7d, 0x5b, 0x6d80, 0x54b8, 0xbed0, 0, 0, 0xba80, 0x5800, 0x5300, 0x4d6, 0x333, 0x3f0, 0x227, 0x374, 0x1ef, 0x334, 0x1b5, 0, 0, 0, 0, 0, 0, 0, 0, 0x1b4, 0x136, 0xb8, 0x5c, 0x8000, 0x8000 },
	{ 0x1a5, 0x139, 0x6000, 0x5000, 0x4c00, 0xb800, 0xbc00, 0xc000, 0x6000, 0x5c00, 0x15ba, 0x11bb, 0x14c2, 0x10bd, 0x11bc, 0xdc1, 0x11c0, 0xdc3, 0xdc0, 0x9c1, 0xbc4, 0x7c1, 0xa00, 0x6cd, 0x9c2, 0x5c1, 0x5c0, 0x41a, 0x274, 0x13a, 0x8000, 0x8000 },
	{ 0x33, 0x25, 0x7ff0, 0x7fff, 0x6000, 0x4410, 0x7000, 0x7f00, 0x7280, 0x9000, 0x3e4, 0x31b, 0x3a4, 0x2af, 0x372, 0x266, 0x31c, 0x25d, 0x25c, 0x18e, 0x22f, 0x135, 0x1d2, 0xb7, 0x18f, 0xb5, 0xb4, 0x80, 0x4c, 0x26, 0x7fff, 0x8000 },
};
static void room(const u16 *p, u32 from) {
	static const u8 volumes[10] = { 2, 3, 4, 5, 6, 7, 8, 9, 30, 31 };
	int i;
	for (i = 0; i < 10; i++) { begin(); put(0x79c + i * 2, p[volumes[i]]); end(); }
	for (i = 0; i < 22; i++) {
		u32 far = p[i < 2 ? i : i + 8] * 4;
		begin(); put(0x6e4 + i * 4, far >> 16); put(0x6e6 + i * 4, far & 0xffff); end();
	}
	begin(); put(0x73c, from >> 17); put(0x6e0, from >> 17); put(0x6e2, from >> 1 & 0xffff); end();
}

int _start(int argc, char **argv) {
	static unsigned char zeros[0x4000] __attribute__((aligned(64)));
	int c, i, k;
	sceSdInit(0);
	sceSdVoiceTrans(1, SD_TRANS_WRITE | SD_TRANS_MODE_DMA, sample, (u32 *)SAMPLE, sizeof sample);
	sceSdVoiceTransStatus(1, 1);
	for (c = 0; c < 2; c++) {
		sceSdSetParam(c | SD_PARAM_MVOLL, 0x3fff); sceSdSetParam(c | SD_PARAM_MVOLR, 0x3fff);
		sceSdSetParam(c | SD_PARAM_AVOLL, 0); sceSdSetParam(c | SD_PARAM_AVOLR, 0);
	}
	begin(); bits(0x188, 0xffffff); bits(0x190, 0xffffff); bits(0x18c, 0); bits(0x194, 0); end();
	begin(); put(0x598, 0xff0); put(ATTR, 0xfc00); volume(0, 0); end();
	// The noise's clock goes on at its first, slowest pace until that has run out.
	DelayThread(750000);

	begin(); bits(0x184, 1 << 6); voice(6, 0x3fff, 0x2000, 0x1000, 0x00ff, 0x1fc0, SAMPLE); put(ON, 1 << 6); end();
	printf("part %d noise\n", (int)when);
	DelayThread(4000);
	for (k = 0; k < 24; k++) {
		int clock = (any() % 14 + 2) << 10;
		begin(); put(ATTR, 0xc000 | clock | (any() & 3) << 8); end();
		DelayThread(6000);
		if (k == 10) { begin(); bits(0x184, 1 << 6 | 1 << 9); voice(9, 0x800, 0x1800, 0x0c00, 0x2a6a, 0x5488, SAMPLE); put(ON, 1 << 9); end(); }
	}
	begin(); put(OFF, 1 << 6 | 1 << 9); end();
	DelayThread(30000);

	// Voice 3 bends 4, and 4 bends 5. Nothing stands before voice 0, so it can't be bent.
	begin(); bits(0x184, 0); bits(0x180, 1 << 0 | 1 << 4 | 1 << 5 | 1 << 16); end();
	printf("part %d pitch\n", (int)when + 1);
	for (k = 0; k < 14; k++) {
		static const u16 pitches[7] = { 0x1000, 0x2345, 0x0333, 0x3fff, 0x5000, 0x7fff, 0x9000 };
		begin();
		voice(3, k & 1 ? 0x300 : 0, 0, 0x80 << k % 5, 0xff, 0x1fc0, SAMPLE);
		voice(4, 0x1000, 0x800, pitches[k % 7], k < 7 ? 0xff : 0x2a6a, 0x1fc0, SAMPLE);
		voice(5, 0x800, 0x1000, 0x1000 + k * 0x111, 0xff, 0x1fc0, SAMPLE);
		put(ON, 7 << 3);
		end();
		begin(); voice(0, 0x500, 0x300, 0x1000, 0xff, 0x1fc0, SAMPLE); put(ON, 1); end();
		DelayThread(20000);
	}
	begin(); put(OFF, 0x39); end();
	DelayThread(30000);
	begin(); bits(0x180, 0); end();

	for (k = 0; k < 3; k++) {
		static const u16 wet[3] = { 0x4000, 0x7fff, 0x8000 };
		begin(); put(ATTR, 0xd000); end();
		for (i = 0; i < 8; i++) { sceSdVoiceTrans(1, SD_TRANS_WRITE | SD_TRANS_MODE_DMA, zeros, (u32 *)(0x1e0000 + i * 0x4000), 0x4000); sceSdVoiceTransStatus(1, 1); }
		room(rooms[k], 0x1e0000 + k * 0x1000);
		begin(); volume(wet[k], 0x5000); bits(0x18c, 0x3f00); bits(0x194, 0x2f00); bits(0x188, k == 1 ? 0 : 0xffffff); put(ATTR, 0xd080); end();
		printf("part %d reverb %d\n", (int)when, k + 1);
		for (i = 0; i < 16; i++) {
			int v = 8 + i % 6, l = any() & 0x1fff, r = any() & 0x1fff, pitch = 0x400 + any() % 0x2800;
			begin();
			if (k == 2) voice(v, 0x3fff, 0x3fff, pitch, 0xff, 0x1fc0, SAMPLE + SQUARE);
			else voice(v, l, r, pitch, 0xff, 0x1fcc, SAMPLE);
			put(ON, 1 << v);
			end();
			DelayThread(9000);
			if (i % 5 == 4) { begin(); put(OFF, 0x3f00 & ~(1 << v)); end(); }
		}
		begin(); put(OFF, 0x3f00); end();
		DelayThread(90000);
		// Switched off, it still plays what lies in its memory.
		begin(); put(ATTR, 0xd000); end();
		DelayThread(20000);
		begin(); volume(0, 0); bits(0x18c, 0); bits(0x194, 0); end();
		DelayThread(k == 2 ? 5000 : 150000);
	}
	for (i = 0; i < logged; i++) printf("put %d %x %x\n", (int)log[i].when, log[i].at, log[i].x);
	return MODULE_NO_RESIDENT_END;
}
