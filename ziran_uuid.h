#ifndef ZIRAN_BYTES_UUID_H
#define ZIRAN_BYTES_UUID_H

#include "ziran_bytes.h"
#include <string.h>

static inline int zx_uuid_separator(unsigned byte) {
  return byte == 4 || byte == 6 || byte == 8 || byte == 10;
}

/* Accept compact hex, 8-4-4-4-12, {8-4-4-4-12} or urn:uuid:8-4-4-4-12.
 * Parsing preserves every bit, including nil and non-RFC variants. */
static inline int zx_uuid_parse(const uint8_t *text, size_t size, uint8_t out[16]) {
  if (size == 38 && text[0] == '{' && text[37] == '}') {
    ++text;
    size = 36;
  } else if (size == 45 && !memcmp(text, "urn:uuid:", 9)) {
    text += 9;
    size = 36;
  }
  if (size != 32 && size != 36) {
    return 0;
  }
  uint8_t bytes[16];
  for (unsigned i = 0; i < 16; ++i) {
    if (size == 36 && zx_uuid_separator(i) && *text++ != '-') {
      return 0;
    }
    int hi = zx_hex_digit(text[0]);
    int lo = zx_hex_digit(text[1]);
    if (hi < 0 || lo < 0) {
      return 0;
    }
    bytes[i] = (uint8_t)(hi * 16 + lo);
    text += 2;
  }
  memcpy(out, bytes, sizeof bytes);
  return 1;
}

/* Lowercase ASCII, no terminator. The input is in network byte order. */
static inline void zx_uuid_format(const uint8_t bytes[16], char out[36]) {
  for (unsigned i = 0; i < 16; ++i) {
    if (zx_uuid_separator(i)) {
      *out++ = '-';
    }
    zx_hex_encode_byte(bytes[i], out);
    out += 2;
  }
}

/* RFC 9562 timestamp in signed 100 ns intervals since the Unix epoch.
 * Leave the output untouched for versions without a timestamp. */
static inline int zx_uuid_unix_ticks(const uint8_t bytes[16], int64_t *out) {
  unsigned version = bytes[6] >> 4;
  uint64_t prefix = 0;
  for (unsigned i = 0; i < 6; ++i) {
    prefix = (prefix << 8) | bytes[i];
  }
  if (version == 7) {
    *out = (int64_t)prefix * 10000;
    return 1;
  }
  uint64_t fragment = ((bytes[6] & 15) << 8) | bytes[7];
  uint64_t ticks;
  if (version == 1) {
    ticks = (fragment << 48) | ((prefix & 65535) << 32) | (prefix >> 16);
  } else if (version == 6) {
    ticks = (prefix << 12) | fragment;
  } else {
    return 0;
  }
  /* Gregorian UUID timestamps start on 1582-10-15. */
  *out = (int64_t)ticks - 122192928000000000LL;
  return 1;
}

/* The caller supplies 16 fresh random bytes. Only the six fixed bits change. */
static inline void zx_uuid_set_v4(uint8_t bytes[16]) {
  bytes[6] = (uint8_t)((bytes[6] & 15) | 64);
  bytes[8] = (uint8_t)((bytes[8] & 63) | 128);
}

static inline void zx_uuid_v4(const uint8_t random[16], char out[36]) {
  uint8_t bytes[16];
  memcpy(bytes, random, sizeof bytes);
  zx_uuid_set_v4(bytes);
  zx_uuid_format(bytes, out);
}

/* RFC 9562 section 5.5. The digest covers the network-order namespace
 * followed by the exact name bytes. Keep hashing in the crypto provider. */
static inline void zx_uuid_v5_from_sha1(const uint8_t digest[20], uint8_t out[16]) {
  memcpy(out, digest, 16);
  out[6] = (uint8_t)((out[6] & 15) | 80);
  out[8] = (uint8_t)((out[8] & 63) | 128);
}

/* RFC 9562 section 6.2, dedicated counter. Callers serialize access to a
 * zero-initialized pair (last millisecond plus one, counter) and supply ten
 * fresh random bytes per call. No state or output changes on exhaustion. */
static inline int zx_uuid_v7(uint64_t state[2], uint64_t millis, const uint8_t random[10],
                             uint8_t out[16]) {
  const uint64_t limit = 1ULL << 48;
  if (millis >= limit) {
    return 0;
  }
  uint64_t counter;
  if (millis < state[0] && state[1] < (1ULL << 42) - 1) {
    millis = state[0] - 1;
    counter = state[1] + 1;
  } else {
    if (millis < state[0]) {
      millis = state[0];
      if (millis >= limit) {
        return 0;
      }
    }
    /* Keep the high counter bit clear on reseed to allow a long burst. */
    counter = random[0] & 1;
    for (unsigned i = 1; i < 6; ++i) {
      counter = (counter << 8) | random[i];
    }
  }
  state[0] = millis + 1;
  state[1] = counter;
  for (unsigned i = 0; i < 6; ++i) {
    out[i] = (uint8_t)(millis >> (40 - 8 * i));
  }
  /* Split the counter around the variant, leaving 32 independent random bits. */
  out[6] = (uint8_t)(0x70 | (counter >> 38));
  out[7] = (uint8_t)(counter >> 30);
  out[8] = (uint8_t)(0x80 | ((counter >> 24) & 63));
  out[9] = (uint8_t)(counter >> 16);
  out[10] = (uint8_t)(counter >> 8);
  out[11] = (uint8_t)counter;
  memcpy(out + 12, random + 6, 4);
  return 1;
}

#endif
