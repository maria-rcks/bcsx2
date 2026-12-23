// Sound as in a large game: a stream by DMA, four voices streamed in halves, and 44 voices with notes. It writes down what it did in
// which sample, and `many-voices.py` works out how that has to sound.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <thbase.h>
#include <intrman.h>
#include <sysmem.h>
#include <libsd.h>
#include "out/parts/sample.h"
IRX_ID("many_voices", 1, 1);
#define R(at) (*(volatile u16 *)(0xbf900000 + (at)))
#define SAMPLE 0x5010
#define MILLISECONDS 1300

static u32 seed = 0x12345678;
static u32 mixed(u32 x) { x ^= x << 13; x ^= x >> 17; return x ^ x << 5; }
static u32 any(void) { return seed = mixed(seed); }
static u32 now(void) { iop_sys_clock_t t; GetSystemTime(&t); return t.lo; }
// Waits for the beginning of a sample, so that its number is certain. Interrupts are off.
static u32 edge(void) { u32 t; do t = now(); while (t % 768 > 90); return t / 768; }

// The stream goes round a table whose length fits nothing else.
#define TONE 4099
#define HALF 4096
static s16 tone[TONE];
static u8 *ring;
static u32 frame;
static volatile int halves, late, half = -1;
static void fill(int h) {
	u32 l = frame % TONE, r = (frame + 2000) % TONE;
	s16 *p = (s16 *)(ring + h * HALF);
	int b, i;
	for (b = 0; b < HALF / 1024; b++, p += 512) for (i = 0; i < 256; i++) {
		p[i] = tone[l];
		p[256 + i] = tone[r];
		if (++l == TONE) l = 0;
		if (++r == TONE) r = 0;
	}
	frame += HALF / 4;
}
static int heard(int core, void *data) {
	int h = sceSdBlockTransStatus(core, 0) >> 24 & 1;
	if (h == half) late++;
	half = h;
	halves++;
	fill(1 - h);
	return 1;
}

// Four voices play blocks of any data, which are replaced while they aren't heard.
#define PART 1024
#define PLACE(s) (0x10000 + (s) * PART * 2)
static u32 state[4], parts[4], behind;
static u8 blocks[PART] __attribute__((aligned(64)));
static void replace(int s, int h) {
	int b, i;
	for (b = 0; b < PART / 16; b++) {
		u32 *w = (u32 *)(blocks + b * 16);
		for (i = 0; i < 4; i++) w[i] = state[s] = mixed(state[s]);
		blocks[b * 16] = 3;
		blocks[b * 16 + 1] = b == 0 && h == 0 ? 4 : b == PART / 16 - 1 && h == 1 ? 3 : 0;
	}
	sceSdVoiceTrans(1, SD_TRANS_WRITE | SD_TRANS_MODE_DMA, blocks, (u32 *)(PLACE(s) + h * PART), PART);
	sceSdVoiceTransStatus(1, 1);
}
static int place(int s) { return sceSdGetAddr(s >> 1 | (s & 1) << 1 | SD_VADDR_NAX) - PLACE(s) >= PART; }

static struct { u32 when, from; u16 voice, l, r, pitch, a, b; } log[800];
static int logged;
static void play(int c, int v, int l, int r, int pitch, int a, int b, u32 from) {
	int o = c * 0x400 + v * 16, at = c * 0x400 + 0x1c0 + v * 12;
	log[logged].voice = c * 24 + v; log[logged].l = l; log[logged].r = r; log[logged].pitch = pitch; log[logged].a = a; log[logged].b = b; log[logged].from = from;
	R(o) = l; R(o + 2) = r; R(o + 4) = pitch; R(o + 6) = a; R(o + 8) = b;
	R(at) = from >> 17; R(at + 2) = from >> 1;
	R(c * 0x400 + (v < 16 ? 0x1a0 : 0x1a2)) = 1 << (v & 15);
}
static void stop(int c, int v) { R(c * 0x400 + (v < 16 ? 0x1a4 : 0x1a6)) = 1 << (v & 15); }

int _start(int argc, char **argv) {
	int c, i, s, old, step = 0;
	u32 begun;
	sceSdInit(0);
	for (i = 0; i < TONE; i++) tone[i] = (s16)any() >> 5;
	ring = AllocSysMemory(0, HALF * 2, 0);
	fill(0);
	fill(1);
	sceSdVoiceTrans(1, SD_TRANS_WRITE | SD_TRANS_MODE_DMA, sample, (u32 *)SAMPLE, sizeof sample);
	sceSdVoiceTransStatus(1, 1);
	for (c = 0; c < 2; c++) {
		sceSdSetParam(c | SD_PARAM_MVOLL, 0x3fff); sceSdSetParam(c | SD_PARAM_MVOLR, 0x3fff);
		sceSdSetParam(c | SD_PARAM_BVOLL, 0x7fff); sceSdSetParam(c | SD_PARAM_BVOLR, 0x7fff);
		sceSdSetParam(c | SD_PARAM_AVOLL, c ? 0x7fff : 0); sceSdSetParam(c | SD_PARAM_AVOLR, c ? 0x7fff : 0);
		sceSdSetParam(c | SD_PARAM_EVOLL, 0); sceSdSetParam(c | SD_PARAM_EVOLR, 0);
		sceSdSetSwitch(c | SD_SWITCH_VMIXL, 0xffffff); sceSdSetSwitch(c | SD_SWITCH_VMIXR, 0xffffff);
	}
	for (s = 0; s < 4; s++) { state[s] = 0x1000 + s; replace(s, 0); replace(s, 1); }
	sceSdSetTransIntrHandler(0, heard, 0);
	printf("stream %d\n", (int)(now() / 768));
	sceSdBlockTrans(0, SD_TRANS_LOOP | SD_TRANS_WRITE, ring, HALF * 2);
	DelayThread(120000);
	for (s = 0; s < 4; s++) {
		CpuSuspendIntr(&old);
		log[logged].when = edge();
		play(s >> 1, s & 1, 0x1800, 0x0c00 + s * 0x300, 0x0e00 + s * 0x100, 0x00ff, 0x1fc0, PLACE(s));
		logged++;
		CpuResumeIntr(old);
	}
	for (begun = now(); now() - begun < MILLISECONDS * 36864u; DelayThread(500)) {
		for (s = 0; s < 4; s++) {
			int h = place(s);
			if (h == (parts[s] & 1)) continue;
			replace(s, parts[s]++ & 1);
			if (place(s) != h) behind++;
		}
		// A new note every 4 ms, and the one of 22 before ends.
		if (now() - begun >= step * 4 * 36864u && logged < 799) {
			int k = step % 44, gone = (step + 22) % 44, volumes = any(), pitch = 0x400 + any() % 0x2c00;
			u32 x = any();
			int a = (x & 15) << 10 | (x >> 13 & 3) << 8 | (x >> 5 & 15) << 4 | (x >> 9 & 15), b = 0x1fc0 | (x >> 19 & 1) << 5 | ((x >> 15 & 15) + 3);
			CpuSuspendIntr(&old);
			log[logged].when = edge();
			stop(gone & 1, 2 + (gone >> 1));
			play(k & 1, 2 + (k >> 1), (volumes & 0x3ff) + 0x80, (volumes >> 10 & 0x3ff) + 0x80, pitch, a, b, SAMPLE);
			if (now() / 768 != log[logged].when) printf("WRONG the log is too slow\n");
			logged++;
			CpuResumeIntr(old);
			step++;
		}
	}
	for (i = 0; i < logged; i++) printf("note %d %d %d %d %d %d %d %d\n", (int)log[i].when, log[i].voice, log[i].l, log[i].r, log[i].pitch, log[i].a, log[i].b, (int)log[i].from);
	printf("%s %d halves of the stream and %d of voices in time\n", late || behind ? "WRONG" : "ok   ", halves, (int)(parts[0] + parts[1] + parts[2] + parts[3]));
	return MODULE_NO_RESIDENT_END;
}
