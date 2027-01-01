#ifndef ZIRAN_BYTES_FILE_URI_H
#define ZIRAN_BYTES_FILE_URI_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Scan the original URI bytes. Only literal slashes separate segments. */
static inline size_t ziran_file_drive(const unsigned char *p, size_t n) {
  size_t i = 0;
  while (i < n && p[i] == '/') {
    i++;
  }
  if (n - i < 2 || !((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= 'a' && p[i] <= 'z'))) {
    return SIZE_MAX;
  }
  if (p[i + 1] == ':') {
    return n - i == 2 || p[i + 2] == '/' ? i : SIZE_MAX;
  }
  if (n - i >= 4 && p[i + 1] == '%' && p[i + 2] == '3' &&
      (p[i + 3] == 'a' || p[i + 3] == 'A') && (n - i == 4 || p[i + 4] == '/')) {
    return i;
  }
  return SIZE_MAX;
}

static inline size_t ziran_file_basename(const unsigned char *p, size_t n,
                                         size_t *end) {
  while (n && p[n - 1] == '/') {
    n--;
  }
  *end = n;
  while (n && p[n - 1] != '/') {
    n--;
  }
  return n;
}

static inline bool ziran_file_has_parent(const unsigned char *p, size_t n,
                                         bool windows) {
  bool skip_first = windows;
  for (size_t i = 0; i < n; i++) {
    if (p[i] != '/' && (i == 0 || p[i - 1] == '/')) {
      if (!skip_first) {
        return true;
      }
      skip_first = false;
    }
  }
  return false;
}

static inline bool ziran_file_has_nul(const unsigned char *p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (p[i] == 0 ||
        (p[i] == '%' && n - i >= 3 && p[i + 1] == '0' && p[i + 2] == '0')) {
      return true;
    }
  }
  return false;
}

#endif
