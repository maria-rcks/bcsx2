// Work for the main processor, to measure how fast bcsx2 runs it. Each part prints a checksum, so
// that a wrong result can't pass for a fast one.
// build: make -C bench      needs ps2dev
// usage: bcsx2 --log bench/ee.elf      or bench/ee-int.elf, ee-mem.elf, ee-float.elf for one part,
//        or ee-long.elf for the whole numbers ten times: a Mac needs a while to raise its clock
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned seed = 1;
static unsigned rnd(void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static unsigned integers(void) {
	static unsigned table[256];
	static int list[20000];
	unsigned sum = 0;
	for (unsigned i = 0; i < 256; i++) {
		unsigned c = i;
		for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
		table[i] = c;
	}
	for (int round = 0; round < 12; round++) {
		for (int i = 0; i < 20000; i++) list[i] = rnd() & 0xffffff;
		qsort(list, 20000, sizeof(int), cmp);
		const unsigned char *p = (const unsigned char *)list;
		unsigned crc = ~0u;
		for (unsigned i = 0; i < sizeof(list); i++) crc = table[(crc ^ p[i]) & 255] ^ (crc >> 8);
		sum = sum * 31 + ~crc;
	}
	return sum;
}

static unsigned memory(void) {
	static unsigned char a[1 << 20], b[1 << 20];
	unsigned sum = 0;
	for (unsigned i = 0; i < sizeof(a); i++) a[i] = rnd();
	for (int round = 0; round < 10; round++) {
		memcpy(b, a + round, sizeof(b) - 16);
		for (unsigned i = 0; i < sizeof(b) / 4; i += 3) sum += ((unsigned *)b)[i] ^ i;
		memset(a + round * 1000, round, 5000);
	}
	return sum;
}

static unsigned floats(void) {
	static float v[4096][4], out[4096][4];
	float m[4][4];
	for (int i = 0; i < 16; i++) ((float *)m)[i] = (float)(rnd() & 1023) / 700.0f - 0.5f;
	for (int i = 0; i < 4096 * 4; i++) ((float *)v)[i] = (float)(rnd() & 4095) / 64.0f - 32.0f;
	for (int round = 0; round < 40; round++) {
		for (int i = 0; i < 4096; i++) {
			for (int r = 0; r < 4; r++)
				out[i][r] = m[r][0] * v[i][0] + m[r][1] * v[i][1] + m[r][2] * v[i][2] + m[r][3] * v[i][3];
			float w = out[i][3] * out[i][3] + 1.0f;
			for (int r = 0; r < 3; r++) v[i][r] = v[i][r] * 0.5f + out[i][r] / w;
		}
	}
	unsigned sum = 0;
	for (int i = 0; i < 4096 * 4; i++) sum = sum * 33 + ((unsigned *)out)[i];
	return sum;
}

int main(void) {
#ifndef TIMES
#define TIMES 1
#endif
#if !defined(PART) || PART == 1
	for (int i = 1; i < TIMES; i++) integers();
	printf("integers %08x\n", integers());
#endif
#if !defined(PART) || PART == 2
	printf("memory   %08x\n", memory());
#endif
#if !defined(PART) || PART == 3
	printf("floats   %08x\n", floats());
#endif
	return 0;
}
