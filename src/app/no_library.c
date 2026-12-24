// The same calls as library.m on a system without a window: what somebody does comes from the standard input, a line
// each with | between its parts, and what the window would show is printed. For testing everything around it.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void put(const char *name, uint64_t n, const uint8_t *text, uint64_t len) {
  printf("%s %llu ", name, (unsigned long long)n);
  for (uint64_t i = 0; i < len; i++) putchar(text[i] == 0x1f ? '|' : text[i] == 0x1e ? '\n' : text[i]);
  putchar('\n');
  fflush(stdout);
}
static int done[2];
void bcsx2_library_run(const char *support, const char *picture, int32_t look, int32_t width, int32_t height, int32_t trial) {
  (void)trial; (void)support; (void)picture; (void)look; (void)width; (void)height;
  char c;
  while (read(done[0], &c, 1) < 0) {}
}
__attribute__((constructor)) static void begin(void) { if (pipe(done)) _exit(1); }
void bcsx2_library_done(void) { while (write(done[1], "", 1) < 0) {} }
uint64_t bcsx2_library_next(uint8_t *to, uint64_t most) {
  if (!fgets((char *)to, (int)most, stdin)) return 0;
  uint64_t n = strcspn((char *)to, "\n");
  for (uint64_t i = 0; i < n; i++) if (to[i] == '|') to[i] = 0x1f;
  return n;
}
void bcsx2_library_show(const uint8_t *rows, uint64_t len, uint64_t choose) { put("show", choose, rows, len); }
void bcsx2_library_tell(const uint8_t *text, uint64_t len) { put("tell", 0, text, len); }
void bcsx2_library_busy(int32_t on) { put("busy", (uint64_t)on, 0, 0); }
void bcsx2_library_play(uint64_t id, const uint8_t *text, uint64_t len) { put("play", id, text, len); }
void bcsx2_library_gone(uint64_t id) { put("gone", id, 0, 0); }
void bcsx2_library_settled(void) { put("settled", 0, 0, 0); }
int32_t bcsx2_library_disc_inside(void) { return 0; }
