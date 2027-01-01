#include "../file-uri.h"
#include <assert.h>
#include <string.h>

static void check(const unsigned char *p, size_t n) {
  size_t drive = SIZE_MAX, count = 0, base = 0, end = 0, actual = SIZE_MAX;
  for (size_t i = 0; i < n;) {
    const unsigned char *slash = memchr(p + i, '/', n - i);
    size_t j = slash ? (size_t)(slash - p) : n;
    if (j > i) {
      base = i;
      end = j;
      unsigned letter = p[i] | 32u;
      if (!count && letter >= 'a' && letter <= 'z' &&
          ((j - i == 2 && p[i + 1] == ':') ||
           (j - i == 4 &&
            (!memcmp(p + i + 1, "%3a", 3) || !memcmp(p + i + 1, "%3A", 3))))) {
        drive = i;
      }
      count++;
    }
    i = j + 1;
  }
  bool nul = n && memchr(p, 0, n);
  for (size_t i = 3; i <= n; i++) {
    nul |= !memcmp(p + i - 3, "%00", 3);
  }
  assert(ziran_file_drive(p, n) == drive);
  assert(ziran_file_basename(p, n, &actual) == base && actual == end);
  assert(ziran_file_has_parent(p, n, false) == (count > 0));
  assert(ziran_file_has_parent(p, n, true) == (count > 1));
  assert(ziran_file_has_nul(p, n) == nul);
}

int main(void) {
  static const char *const cases[] = {
      "////", "///A://b///", "z%3a/x", "/Z%3A//", "a:more", "C%3Ax", "x/D:", "@:",
      "[:",   "`:",          "{:",     "\xff:",   "a\\b",   "%2F",   "%%00", "%0/0"};
  check(NULL, 0);
  for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
    for (size_t n = 0; n <= strlen(cases[i]); n++) {
      check((const unsigned char *)cases[i], n);
    }
  }
  static const unsigned char raw[] = {'C', ':', 0, '/', 'x', 0};
  for (size_t n = 0; n <= sizeof(raw); n++) {
    check(raw, n);
  }

  static const unsigned char alphabet[] = "////aAZz::%%300";
  unsigned char storage[64];
  uint32_t state = 1;
  for (size_t trial = 0; trial < 10000; trial++) {
    size_t n = trial % (sizeof(storage) + 1);
    unsigned char *buf = storage + sizeof(storage) - n;
    for (size_t i = 0; i < n; i++) {
      state = state * 1664525u + 1013904223u;
      buf[i] = state >> 30 ? alphabet[(state >> 16) % sizeof(alphabet)]
                           : (unsigned char)(state >> 8);
    }
    check(buf, n);
  }
  return 0;
}
