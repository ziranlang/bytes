#ifndef ZIRAN_BYTES_BINARY_H
#define ZIRAN_BYTES_BINARY_H
#include "ziran_bytes.h"
#include <stdlib.h>
#include <string.h>

/* RFC 4648 standard alphabet with optional line wrapping. */
static inline uint8_t *zb_encode(const uint8_t *p, size_t n, int hex, size_t line,
                                 size_t *length) {
  if (n > (SIZE_MAX - 16) / 3) {
    return NULL;
  }
  size_t chars = hex ? 2 * n : 4 * ((n + 2) / 3);
  line -= line % 4;
  uint8_t *out = malloc(chars + (line ? chars / line : 0) + 1);
  if (!out) {
    return NULL;
  }
  if (hex) {
    zx_hex_encode(p, (char *)out, n);
    *length = chars;
    return out;
  }
  static const char alphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t at = 0, i = 0, column = 0;
  while (n - i >= 3) {
    if (line && column == line) {
      out[at++] = '\n';
      column = 0;
    }
    unsigned v = p[i] << 16 | p[i + 1] << 8 | p[i + 2];
    out[at++] = alphabet[v >> 18];
    out[at++] = alphabet[(v >> 12) & 63];
    out[at++] = alphabet[(v >> 6) & 63];
    out[at++] = alphabet[v & 63];
    i += 3;
    column += 4;
  }
  if (i < n) {
    if (line && column == line) {
      out[at++] = '\n';
    }
    unsigned v = p[i] << 16 | (n - i == 2 ? p[i + 1] << 8 : 0);
    out[at++] = alphabet[v >> 18];
    out[at++] = alphabet[(v >> 12) & 63];
    out[at++] = n - i == 2 ? alphabet[(v >> 6) & 63] : '=';
    out[at++] = '=';
  }
  *length = at;
  return out;
}

/* Decode four symbols without padding. Missing digits contribute zero.
 * Strict decoders must check the result and process any padding separately. */
static inline int zb_base64_quad(const uint8_t *p, uint8_t *out) {
  static const uint8_t digit[256] = {['A'] = 1, 2,          3,          4,         5,
                                     6,         7,          8,          9,         10,
                                     11,        12,         13,         14,        15,
                                     16,        17,         18,         19,        20,
                                     21,        22,         23,         24,        25,
                                     26,        ['a'] = 27, 28,         29,        30,
                                     31,        32,         33,         34,        35,
                                     36,        37,         38,         39,        40,
                                     41,        42,         43,         44,        45,
                                     46,        47,         48,         49,        50,
                                     51,        52,         ['0'] = 53, 54,        55,
                                     56,        57,         58,         59,        60,
                                     61,        62,         ['+'] = 63, ['/'] = 64};
  unsigned a = digit[p[0]], b = digit[p[1]], c = digit[p[2]], d = digit[p[3]];
  int valid = a && b && c && d;
  a -= a != 0;
  b -= b != 0;
  c -= c != 0;
  d -= d != 0;
  out[0] = a << 2 | b >> 4;
  out[1] = b << 4 | c >> 2;
  out[2] = c << 6 | d;
  return valid;
}

static inline uint8_t *zb_decode(const uint8_t *p, size_t n, int hex, size_t *length) {
  if (n == SIZE_MAX) {
    return NULL;
  }
  uint8_t *out = malloc(n + 1);
  if (!out) {
    return NULL;
  }
  size_t at = 0;
  if (hex) {
    if (n % 2) {
      goto invalid;
    }
    for (size_t i = 0; i < n; i += 2) {
      int a = zx_hex_digit(p[i]), b = zx_hex_digit(p[i + 1]);
      if (a < 0 || b < 0) {
        goto invalid;
      }
      out[at++] = 16 * a + b;
    }
  } else {
    size_t i = 0;
    while (n - i >= 4 && zb_base64_quad(p + i, out + at)) {
      at += 3;
      i += 4;
    }
    unsigned bits = 0, acc = 0, pad = 0;
    for (; i < n; i++) {
      unsigned c = p[i], byte;
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        continue;
      }
      if (c == '=') {
        if (++pad > 2) {
          goto invalid;
        }
        continue;
      }
      if (pad || c == '-' || c == '_') {
        goto invalid;
      }
      int state = zx_base64url_decode_digit(c == '+'   ? '-'
                                            : c == '/' ? '_'
                                                       : c,
                                            &acc, &bits, &byte);
      if (state < 0) {
        goto invalid;
      }
      if (state) {
        out[at++] = byte;
      }
    }
    if (bits == 6 || (acc & ((1u << bits) - 1)) || (pad && bits != 2 * pad)) {
      goto invalid;
    }
  }
  *length = at;
  return out;
invalid:
  free(out);
  return NULL;
}

typedef struct {
  const char *next;
  unsigned align, big;
} ZbFormat;

typedef struct {
  char code;
  unsigned size, padding;
} ZbField;

static inline int zb_digits(const char **s, int def) {
  if (**s < '0' || **s > '9') {
    return def;
  }
  unsigned x = 0;
  while (**s >= '0' && **s <= '9') {
    if (x > 100000000) {
      return -1;
    }
    x = x * 10 + *(*s)++ - '0';
  }
  return (int)x;
}

static inline unsigned zb_native_big(void) {
  uint16_t one = 1;
  return !*(const uint8_t *)&one;
}

/* Lua 5.3 binary layout. Parsing and bit representation are independent of
 * object storage and usable by both the Lua and C frontends. */
static inline int zb_next(ZbFormat *f, size_t offset, ZbField *field) {
  int align_only = 0;
  while (*f->next) {
    char c = *f->next++;
    int width;
    switch (c) {
    case ' ':
      continue;
    case '=':
    case '<':
    case '>':
      f->big = c == '=' ? zb_native_big() : c == '>';
      continue;
    case '!':
      width = zb_digits(&f->next, 8);
      if (width < 1 || width > 16) {
        return -1;
      }
      f->align = width;
      continue;
    case 'X':
      align_only = 1;
      continue;
    case 'b':
    case 'B':
    case 'x':
      width = 1;
      break;
    case 'h':
    case 'H':
      width = 2;
      break;
    case 'f':
      width = 4;
      break;
    case 'd':
    case 'n':
    case 'J':
    case 'j':
      width = 8;
      break;
    case 'l':
    case 'L':
      width = sizeof(long);
      break;
    case 'T':
      width = sizeof(size_t);
      break;
    case 'i':
    case 'I':
    case 's':
      width = zb_digits(&f->next, c == 's' ? (int)sizeof(size_t) : 4);
      if (width < 1 || width > 16) {
        return -1;
      }
      break;
    case 'c':
      width = zb_digits(&f->next, -1);
      if (width < 0 || align_only) {
        return -1;
      }
      break;
    case 'z':
      width = 0;
      if (align_only) {
        return -1;
      }
      break;
    default:
      return -1;
    }
    unsigned align = c == 'c' || !width ? 1 : (unsigned)width;
    if (align > f->align) {
      align = f->align;
    }
    if (align & (align - 1)) {
      return -1;
    }
    *field = (ZbField){align_only ? 'X' : c, align_only ? 0 : width,
                       (unsigned)(-offset) & (align - 1)};
    return 1;
  }
  return align_only ? -1 : 0;
}

static inline void zb_store(uint8_t *p, unsigned size, unsigned big, uint64_t word,
                            int negative) {
  for (unsigned i = 0; i < size; i++) {
    p[big ? size - i - 1 : i] = i < 8 ? (uint8_t)word : negative ? 255 : 0;
    word >>= 8;
  }
}

static inline uint64_t zb_load(const uint8_t *p, unsigned size, unsigned big) {
  uint64_t word = 0;
  for (unsigned i = 0; i < size; i++) {
    word = (word << 8) | p[big ? i : size - i - 1];
  }
  return word;
}
#endif
