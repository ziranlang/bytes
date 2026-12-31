#ifndef ZIRAN_BYTES_BASE64_H
#define ZIRAN_BYTES_BASE64_H
#include "ziran_bytes.h"

/* Canonical RFC 4648 profiles. Standard requires padding, URL forbids it.
 * Buffers must not overlap. A failed decode may leave a partial prefix. */
enum {
  ZX_B64_OK,
  ZX_B64_SYMBOL,
  ZX_B64_LENGTH,
  ZX_B64_PADDING,
  ZX_B64_TRAILING_BITS,
  ZX_B64_CAPACITY
};

static inline size_t zx_b64_encoded_size(size_t n, int url) {
  if (n / 3 > (SIZE_MAX - 4) / 4) {
    return SIZE_MAX;
  }
  return n / 3 * 4 + (n % 3 ? (url ? n % 3 + 1 : 4) : 0);
}

static inline int zx_b64_encode(const uint8_t *src, size_t n, int url, char *dst,
                                size_t cap) {
  size_t size = zx_b64_encoded_size(n, url);
  if (size == SIZE_MAX || size > cap) {
    return ZX_B64_CAPACITY;
  }
  while (n) {
    unsigned take = n >= 3 ? 3 : (unsigned)n;
    unsigned count = zx_base64url_encode_group(src[0], take > 1 ? src[1] : 0,
                                               take > 2 ? src[2] : 0, take, dst);
    if (!url) {
      for (unsigned i = 0; i < count; i++) {
        if (dst[i] == '-') {
          dst[i] = '+';
        } else if (dst[i] == '_') {
          dst[i] = '/';
        }
      }
      while (count < 4) {
        dst[count++] = '=';
      }
    }
    src += take;
    dst += count;
    n -= take;
  }
  return ZX_B64_OK;
}

static inline int zx_b64_digit(uint8_t c, int url) {
  if (!url) {
    if (c == '+') {
      return 62;
    }
    if (c == '/') {
      return 63;
    }
    if (c == '-' || c == '_') {
      return -1;
    }
  }
  return zx_base64url_digit(c);
}

/* On success, result holds the bytes written. For malformed input it holds
 * the offending symbol offset or the length before missing symbols. */
static inline int zx_b64_decode(const uint8_t *src, size_t n, int url, uint8_t *dst,
                                size_t cap, size_t *result) {
  *result = 0;
  if (!n) {
    return ZX_B64_OK;
  }
  if (n % 4 == 1 && src[n - 1] != '=' && zx_b64_digit(src[n - 1], url) < 0) {
    *result = n - 1;
    return ZX_B64_SYMBOL;
  }
  size_t prefix = (n - 1) / 4 * 4;
  if (prefix / 4 * 3 > cap) {
    return ZX_B64_CAPACITY;
  }
  size_t written = 0;
  for (size_t i = 0; i < prefix; i += 4) {
    unsigned value = 0;
    for (unsigned k = 0; k < 4; k++) {
      int d = zx_b64_digit(src[i + k], url);
      if (d < 0) {
        *result = i + k;
        return ZX_B64_SYMBOL;
      }
      value = (value << 6) | (unsigned)d;
    }
    dst[written++] = (uint8_t)(value >> 16);
    dst[written++] = (uint8_t)(value >> 8);
    dst[written++] = (uint8_t)value;
  }
  size_t end = prefix;
  unsigned value = 0;
  while (end < n && src[end] != '=') {
    int d = zx_b64_digit(src[end], url);
    if (d < 0) {
      *result = end;
      return ZX_B64_SYMBOL;
    }
    value = (value << 6) | (unsigned)d;
    ++end;
  }
  *result = end;
  size_t digits = end - prefix;
  if (end < n && digits < 2) {
    return ZX_B64_SYMBOL;
  }
  for (size_t i = end; i < n; i++) {
    if (src[i] != '=') {
      return ZX_B64_SYMBOL;
    }
  }
  if (digits < 2) {
    return ZX_B64_LENGTH;
  }
  if (url ? end != n : n % 4 != 0) {
    return ZX_B64_PADDING;
  }
  unsigned unused = (unsigned)(4 - digits) * 2;
  if (value & ((1u << unused) - 1)) {
    *result = end - 1;
    return ZX_B64_TRAILING_BITS;
  }
  value >>= unused;
  if (digits - 1 > cap - written) {
    return ZX_B64_CAPACITY;
  }
  for (size_t i = digits - 1; i; i--) {
    dst[written++] = (uint8_t)(value >> ((i - 1) * 8));
  }
  *result = written;
  return ZX_B64_OK;
}
#endif
