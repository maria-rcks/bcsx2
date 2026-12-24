// The same calls as mac.m on a system without a window yet: pictures and sound go nowhere, at the
// right speed. For testing everything around them.
#define _GNU_SOURCE
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static _Atomic int closing, by_card, sharpness = 1;
static _Atomic uint64_t shown;
static uint64_t written, played, silent, since;
static char disc[4096];

static uint64_t now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec; }

void bcsx2_app_run(const char *path, int32_t without_focus) {
  (void)without_focus;
  strncpy(disc, path, sizeof disc - 1);
  while (!atomic_load(&closing)) usleep(1000);
}
void bcsx2_app_dress(const char *title, int32_t from_library) { (void)title; (void)from_library; }
int32_t bcsx2_app_quitting(void) { return 0; }
int32_t bcsx2_app_closing(void) { return atomic_load(&closing); }
uint64_t bcsx2_app_disc(uint8_t *to, uint64_t most) { uint64_t n = strlen(disc); if (n > most) n = most; memcpy(to, disc, n); return n; }
int32_t bcsx2_app_by_card(void) { return atomic_load(&by_card); }
void bcsx2_app_set_card(int32_t on) { atomic_store(&by_card, on > 0); }
void bcsx2_app_mute(void) {}
int32_t bcsx2_app_sharpness(void) { return atomic_load(&sharpness); }
void bcsx2_app_set_sharpness(int32_t chosen, int32_t drawn) { (void)drawn; if (chosen) atomic_store(&sharpness, chosen); }
int32_t bcsx2_app_page_wanted(void) { return 0; }
void bcsx2_app_open_page(const char *path) { (void)path; }
void bcsx2_app_end(void) { atomic_store(&closing, 1); }
void bcsx2_app_show(const uint8_t *rgba, uint32_t w, uint32_t h) { (void)rgba; if (w && h) atomic_fetch_add(&shown, 1); }
void bcsx2_app_show_after(uint64_t commands, uint64_t at, uint32_t w, uint32_t h, uint32_t row) { (void)commands; (void)at; (void)row; if (w && h) atomic_fetch_add(&shown, 1); }
uint64_t bcsx2_app_sound(const uint8_t *samples, uint64_t frames) {
  (void)samples;
  written += frames;
  if (!since) { if (written < 2400) return written; since = now(); }
  uint64_t due = (now() - since) * 48 / 1000000;
  if (due > played + silent) { uint64_t want = due - played - silent, have = written - played; if (want > have) { silent += want - have; want = have; } played += want; }
  return written - played;
}
uint64_t bcsx2_app_silent(void) { return silent; }
uint64_t bcsx2_app_missed(void) { return 0; }
uint64_t bcsx2_app_left_out(uint64_t i) { (void)i; return 0; }
int32_t bcsx2_app_up(void) { return 1; }
uint64_t bcsx2_app_buttons(void) { return (uint64_t)0x80808080 << 32; }
void bcsx2_app_rest(void) {}
void bcsx2_app_work_begins(void) {}
void bcsx2_app_work_ends(void) {}
uint64_t bcsx2_app_slow(void) { return 0; }
int32_t bcsx2_app_away(void) { return 0; }
int32_t bcsx2_app_punctual(uint64_t period_ns) { (void)period_ns; return 0; }
void bcsx2_app_sleep(uint64_t ns) { struct timespec t = { (time_t)(ns / 1000000000u), (long)(ns % 1000000000u) }; nanosleep(&t, 0); }
int32_t bcsx2_app_join(uint64_t period_ns, int32_t how) { (void)period_ns; (void)how; return 0; }
void bcsx2_app_interval(uint64_t ns) { (void)ns; }
uint64_t bcsx2_app_cores(void) { return 0; }
void bcsx2_app_ask_for(int32_t how) { (void)how; }
uint32_t bcsx2_app_level(void) { return 0; }

// Memory that several threads read and write. A plain read in a waiting loop may be moved out of it: with an acquire fence behind it
// LLVM 18 did that for x86-64, and the loop never ended. So these are real atomic reads and writes.
uint32_t bcsx2_see32(uint64_t at) { return atomic_load_explicit((_Atomic uint32_t *)at, memory_order_acquire); }
uint64_t bcsx2_see64(uint64_t at) { return atomic_load_explicit((_Atomic uint64_t *)at, memory_order_acquire); }
void bcsx2_tell32(uint64_t at, uint32_t x) { atomic_store_explicit((_Atomic uint32_t *)at, x, memory_order_release); }
void bcsx2_tell64(uint64_t at, uint64_t x) { atomic_store_explicit((_Atomic uint64_t *)at, x, memory_order_release); }
