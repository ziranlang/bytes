#ifndef ZIRAN_BYTES_H
#define ZIRAN_BYTES_H

#include <stddef.h>
#include <stdint.h>

static inline int zx_hex_digit(uint16_t code) {
  if (code >= '0' && code <= '9') {
    return code - '0';
  }
  if (code >= 'a' && code <= 'f') {
    return code - 'a' + 10;
  }
  if (code >= 'A' && code <= 'F') {
    return code - 'A' + 10;
  }
  return -1;
}

static inline int zx_hex_valid(const uint16_t *input, size_t length) {
  for (size_t i = 0; i < length; i++) {
    if (zx_hex_digit(input[i]) < 0) {
      return 0;
    }
  }
  return 1;
}

/* Callers supply two input units per byte for decoding, or two output bytes
   per input byte for encoding. Encoded output has no trailing NUL. */
static inline int zx_hex_decode(const uint16_t *input, uint8_t *output, size_t length) {
  for (size_t i = 0; i < length; i++) {
    int high = zx_hex_digit(input[2 * i]);
    int low = zx_hex_digit(input[2 * i + 1]);
    if (high < 0 || low < 0) {
      return 0;
    }
    output[i] = (uint8_t)(high * 16 + low);
  }
  return 1;
}

static inline void zx_hex_encode(const uint8_t *input, char *output, size_t length) {
  static const char digits[] = "0123456789abcdef";
  for (size_t i = 0; i < length; i++) {
    output[2 * i] = digits[input[i] >> 4];
    output[2 * i + 1] = digits[input[i] & 15];
  }
}

#endif
