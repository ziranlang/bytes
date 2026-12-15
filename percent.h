#ifndef ZIRAN_BYTES_PERCENT_H
#define ZIRAN_BYTES_PERCENT_H
#include "ziran_bytes.h"
#include <stdlib.h>
#include <string.h>

/* RFC 3986 percent encoding. Safe characters are ASCII. Form encoding maps
 * spaces to plus. Callers own the allocated result and supply byte lengths. */
static inline int zx_uri_unreserved(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
         c == '-' || c == '.' || c == '_' || c == '~';
}

static inline char *zx_percent_encode(const char *s, size_t len, const char *safe,
                                      int plus) {
  static const char *hex = "0123456789ABCDEF";
  if (len > (SIZE_MAX - 1) / 3) {
    return NULL;
  }
  char *out = malloc(len * 3 + 1);
  if (!out) {
    return NULL;
  }
  size_t pos = 0;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)s[i];
    if (plus && c == ' ') {
      out[pos++] = '+';
    } else if (zx_uri_unreserved(c) ||
               (c && c < 128 && safe && strchr(safe, (char)c))) {
      out[pos++] = (char)c;
    } else {
      out[pos++] = '%';
      out[pos++] = hex[c >> 4];
      out[pos++] = hex[c & 0xf];
    }
  }
  out[pos] = 0;
  return out;
}

/* Preserve malformed escapes verbatim. Decoded data may contain NULs. */
static inline char *zx_percent_decode(const char *s, size_t len, int plus,
                                      size_t *out_len) {
  if (len == SIZE_MAX) {
    return NULL;
  }
  char *out = malloc(len + 1);
  if (!out) {
    return NULL;
  }
  size_t pos = 0;
  for (size_t i = 0; i < len; i++) {
    if (plus && s[i] == '+') {
      out[pos++] = ' ';
    } else if (s[i] == '%' && i + 2 < len) {
      int hi = zx_hex_digit((unsigned char)s[i + 1]);
      int lo = zx_hex_digit((unsigned char)s[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out[pos++] = (char)((hi << 4) | lo);
        i += 2;
        continue;
      }
      out[pos++] = s[i];
    } else {
      out[pos++] = s[i];
    }
  }
  out[pos] = 0;
  if (out_len) {
    *out_len = pos;
  }
  return out;
}

#endif
