#ifndef ZIRAN_BYTES_H
#define ZIRAN_BYTES_H

#include <math.h>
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

static inline void zx_hex_encode_byte(unsigned byte, char *output) {
  static const char digits[] = "0123456789abcdef";
  output[0] = digits[byte >> 4];
  output[1] = digits[byte & 15];
}

static inline void zx_hex_encode(const uint8_t *input, char *output, size_t length) {
  for (size_t i = 0; i < length; i++) {
    zx_hex_encode_byte(input[i], output + 2 * i);
  }
}

/* Encode one to three bytes. Missing input bytes are zero. */
static inline unsigned zx_base64url_encode_group(unsigned a, unsigned b, unsigned c,
                                                 unsigned count, char *output) {
  static const char digits[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  output[0] = digits[a >> 2];
  output[1] = digits[((a & 3) << 4) | (b >> 4)];
  if (count > 1) {
    output[2] = digits[((b & 15) << 2) | (c >> 6)];
  }
  if (count > 2) {
    output[3] = digits[c & 63];
  }
  return count + 1;
}

static inline int zx_base64url_digit(uint16_t code) {
  if (code >= 'A' && code <= 'Z') {
    return code - 'A';
  }
  if (code >= 'a' && code <= 'z') {
    return code - 'a' + 26;
  }
  if (code >= '0' && code <= '9') {
    return code - '0' + 52;
  }
  return code == '-' ? 62 : code == '_' ? 63 : -1;
}

static inline int zx_base64url_length_valid(double length, double maximum) {
  return floor(maximum) == maximum && maximum >= 0 && maximum <= 9007199254740991.0 &&
         fmod(length, 4) != 1 && floor(length * 3 / 4) <= maximum;
}

/* Return -1 for an invalid digit, 0 for an incomplete byte, or 1 for a byte.
   Start with both state words zero and reject nonzero unused bits at the end. */
static inline int zx_base64url_decode_digit(uint16_t code, unsigned *accumulator,
                                            unsigned *bits, unsigned *byte) {
  int value = zx_base64url_digit(code);
  if (value < 0) {
    return -1;
  }
  *accumulator = (*accumulator << 6) | (unsigned)value;
  *bits += 6;
  if (*bits < 8) {
    return 0;
  }
  *bits -= 8;
  *byte = *accumulator >> *bits;
  *accumulator &= (1u << *bits) - 1;
  return 1;
}

#endif
