#ifndef ZIRAN_BYTES_UNICODE_H
#define ZIRAN_BYTES_UNICODE_H

#include "utf8.h"
#include <math.h>

typedef struct {
  zx_value text;
  const char *code;
  double offset;
  double length;
} ZxWideDecoded;

static ZxWideDecoded zx_bytes_wide_error(const char *code, double at, double length) {
  ZxWideDecoded out = {zxv_string(""), code, at, length};
  return out;
}

/* Decode explicit-endian UTF-16 or UTF-32 without applying BOM or API error
 * policy. Invalid input reports its first byte span and produces no text. */
static ZxWideDecoded zx_bytes_decode_wide(zx_value bytes, int width, int little) {
  if (width != 2 && width != 4) {
    return zx_bytes_wide_error("width", 0, 0);
  }
  if (!zxv_equal(zxv_typeof(bytes), zxv_string("object")) ||
      zxv_equal(bytes, zxv_null())) {
    return zx_bytes_wide_error("input", 0, 0);
  }
  zx_value length_value = zxv_get(bytes, zxv_string("length"));
  double length = zxv_as_number(length_value);
  if (!zxv_is_number(length_value) || !(length >= 0 && length <= 2147483647) ||
      floor(length) != length) {
    return zx_bytes_wide_error("input", 0, 0);
  }
  for (double at = 0; at < length; at++) {
    zx_value byte = zxv_get(bytes, zxv_number(at));
    double value = zxv_as_number(byte);
    if (!zxv_is_number(byte) || !(value >= 0 && value <= 255) ||
        floor(value) != value) {
      return zx_bytes_wide_error("byte", at, 1);
    }
  }
  Text text_out = {zxv_array(), zxv_string(""), 0};
  for (double at = 0; at < length;) {
    if (length - at < width) {
      return zx_bytes_wide_error("truncated", at, length - at);
    }
    unsigned code = 0;
    for (int i = 0; i < width; i++) {
      int digit = little ? width - i - 1 : i;
      code = (code << 8) | (unsigned)byte_at(bytes, at + digit);
    }
    if (width == 2 && code >= 0xd800 && code <= 0xdbff) {
      if (length - at < 4) {
        return zx_bytes_wide_error("truncated", at, length - at);
      }
      unsigned low = (unsigned)byte_at(bytes, at + (little ? 2 : 3)) |
                     ((unsigned)byte_at(bytes, at + (little ? 3 : 2)) << 8);
      if (low < 0xdc00 || low > 0xdfff) {
        return zx_bytes_wide_error("surrogate", at, 2);
      }
      code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
      at += 2;
    } else if (code >= 0xd800 && code <= 0xdfff) {
      return zx_bytes_wide_error("surrogate", at, width);
    } else if (code > 0x10ffff) {
      return zx_bytes_wide_error("range", at, width);
    }
    append_code(&text_out, code);
    at += width;
  }
  ZxWideDecoded out = {joined(&text_out), "ok", length, 0};
  return out;
}

#endif
