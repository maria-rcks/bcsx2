// The same calls as mac.m on a system without a window yet: pictures and sound go nowhere, at the
// right speed. For testing everything around them.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <ucontext.h>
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

// Where the console's thread is, a thousand times in a second, for `--sample`. Only addresses are kept.
enum { SAMPLES = 1 << 20 };
static uint64_t *sampled;
static _Atomic uint64_t sample_count, samples_missed;
static _Atomic int sampling;   // 1 while somebody wants samples, 2 when the thread that takes them should end
static pthread_t sampler;
static _Atomic uint64_t place;
static void here(int signal, siginfo_t *info, void *context) {
  (void)signal; (void)info;
#ifdef __x86_64__
  atomic_store(&place, (uint64_t)((ucontext_t *)context)->uc_mcontext.gregs[REG_RIP]);
#else
  atomic_store(&place, (uint64_t)((ucontext_t *)context)->uc_mcontext.pc);
#endif
}
static uint64_t place_of(void *of) {
  atomic_store(&place, 0);
  if (pthread_kill((pthread_t)of, SIGPROF)) return 0;
  // Asleep, not spinning: on a busy machine this thread may be on the very core that the other one needs to answer.
  for (int i = 0; i < 100; i++) { usleep(50); uint64_t x = atomic_load(&place); if (x) return x; }
  return 0;
}
static void *take_samples(void *of) {
  while (atomic_load(&sampling) == 1 && atomic_load(&sample_count) < SAMPLES) {
    usleep(1000);
    uint64_t pc = place_of(of);
    if (pc) sampled[atomic_fetch_add(&sample_count, 1)] = pc; else atomic_fetch_add(&samples_missed, 1);
  }
  return NULL;
}
// For the thread that is to be watched.
void bcsx2_sample_begins(void) {
  if (sampled || !(sampled = calloc(SAMPLES, sizeof *sampled))) return;
  atomic_store(&sampling, 1);
  struct sigaction a = { .sa_sigaction = here, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
  sigaction(SIGPROF, &a, NULL);
  if (pthread_create(&sampler, NULL, take_samples, (void *)pthread_self())) atomic_store(&sampling, 0);
}
uint64_t bcsx2_sample_ends(void) {
  if (atomic_load(&sampling) == 1) { atomic_store(&sampling, 2); pthread_join(sampler, NULL); }
  return atomic_load(&sample_count);
}
uint64_t bcsx2_samples_missed(void) { return atomic_load(&samples_missed); }
uint64_t bcsx2_sample(uint64_t i) { return i < SAMPLES && sampled ? sampled[i] : 0; }
// The function that an address of this program or the system is in, and how far from its start. Returns the name's length.
uint64_t bcsx2_name_of(uint64_t at, uint8_t *to, uint64_t most, uint64_t *offset) {
  Dl_info i;
  *offset = 0;
  if (!dladdr((void *)at, &i)) return 0;
  // Without a name there is still the file, and how far into it.
  const char *name = i.dli_sname ? i.dli_sname : i.dli_fname;
  if (!name) return 0;
  if (!i.dli_sname && strrchr(name, '/')) name = strrchr(name, '/') + 1;
  *offset = at - (uint64_t)(i.dli_sname ? i.dli_saddr : i.dli_fbase);
  uint64_t n = strlen(name);
  if (n > most) n = most;
  memcpy(to, name, n);
  return n;
}
