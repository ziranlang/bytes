#ifndef ZIRAN_BYTES_UTF8_H
#define ZIRAN_BYTES_UTF8_H

#include "../text/ziran_text.h"
#include <ziran_value.h>

static zx_value text(const char *value) {
  return zxv_string(value);
}

static double byte_at(zx_value bytes, double index) {
  return zxv_as_number(zxv_get(bytes, zxv_number(index)));
}

static void put(zx_value bytes, double index, double value) {
  zxv_set(bytes, zxv_number(index), zxv_number(value));
}

/* A code point from UTF-16 units. A lone surrogate encodes as U+FFFD. */
static unsigned code_point(zx_value string, double *index, double length) {
  unsigned code = (unsigned)zxv_char_code(string, *index);
  if (code >= 0xd800 && code <= 0xdbff && *index + 1 < length) {
    unsigned low = (unsigned)zxv_char_code(string, *index + 1);
    if (low >= 0xdc00 && low <= 0xdfff) {
      *index += 1;
      return zx_text_join_pair(code, low);
    }
  }
  return code >= 0xd800 && code <= 0xdfff ? 0xfffd : code;
}

static double utf8_length(zx_value string) {
  string = zxv_to_string(string);
  double length = zxv_length(string), bytes = 0;
  if (zxv_is_bytes(string)) {
    return length;
  }
  for (double i = 0; i < length; i++) {
    unsigned code = code_point(string, &i, length);
    bytes += zx_text_utf8_width(code);
  }
  return bytes;
}

static double write_utf8(zx_value string, zx_value out, double *read) {
  string = zxv_to_string(string);
  double length = zxv_length(string), at = 0, capacity = zxv_length(out);
  double i = 0;
  int bytes = zxv_is_bytes(string);
  while (i < length) {
    double last = i;
    unsigned code = code_point(string, &last, length);
    /* A string of bytes, as Lua and native code make them, is encoded already.
     * It keeps its bytes whether or not they are valid text. */
    unsigned width = bytes ? 1 : (unsigned)zx_text_utf8_width(code);
    if (width > capacity - at) {
      break;
    }
    i = last + 1;
    if (width == 1) {
      put(out, at++, code);
    } else if (width == 2) {
      put(out, at++, ZX_TEXT_UTF8_FIRST(code, 2));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 0));
    } else if (width == 3) {
      put(out, at++, ZX_TEXT_UTF8_FIRST(code, 3));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 6));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 0));
    } else {
      put(out, at++, ZX_TEXT_UTF8_FIRST(code, 4));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 12));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 6));
      put(out, at++, ZX_TEXT_UTF8_LATER(code, 0));
    }
  }
  *read = i;
  return at;
}

static zx_value utf8_bytes(zx_value string) {
  zx_value out = zxv_new_bytes(zxv_number(utf8_length(string)));
  double read;
  write_utf8(string, out, &read);
  return out;
}

/* Strings grow in short pieces that are joined once at the end. */
typedef struct {
  zx_value parts;
  zx_value piece;
  int units;
} Text;

static void append(Text *out, unsigned unit) {
  out->piece = zxv_concat(out->piece, zxv_char(unit));
  if (++out->units == 256) {
    zxv_method1(out->parts, "push", out->piece);
    out->piece = text("");
    out->units = 0;
  }
}

static void append_code(Text *out, unsigned code) {
  if (code > 0xffff) {
    append(out, zx_text_high_unit(code));
    append(out, zx_text_low_unit(code));
  } else {
    append(out, code);
  }
}

static zx_value joined(Text *out) {
  zxv_method1(out->parts, "push", out->piece);
  return zxv_method1(out->parts, "join", text(""));
}

/* Only an incomplete prefix can span two calls. Keep at most three bytes,
   without retaining the chunk or copying the next input. */
static unsigned input_byte(zx_value bytes, double i, zx_value pending) {
  return (unsigned)(i < 0 ? byte_at(pending, zxv_length(pending) + i)
                          : byte_at(bytes, i));
}

/* Malformed input decodes like the WHATWG decoder: each maximal invalid
   prefix becomes one U+FFFD. */
/* FATAL picks the error: 0 replaces a broken sequence with U+FFFD, 1 throws,
   2 ignores it and keeps nothing. */
static zx_value read_utf8(zx_value bytes, double start, double end, zx_value *pending,
                          int stream, int fatal) {
  Text out = {zxv_array(), text(""), 0};
  zx_value prefix = *pending;
  *pending = zxv_undefined();
  double i = zxv_is_array(prefix) ? -zxv_length(prefix) : start;
  while (i < end) {
    unsigned first = input_byte(bytes, i, prefix);
    if (first < 0x80) {
      append(&out, first);
      i++;
      continue;
    }
    int need = (int)zx_text_continuation_count(first);
    unsigned code = first & (0x7fu >> (need + 1));
    unsigned lower = zx_text_second_low(first), upper = zx_text_second_high(first);
    int seen = 0;
    while (seen < need && i + 1 + seen < end) {
      unsigned next = input_byte(bytes, i + 1 + seen, prefix);
      if (next < lower || next > upper) {
        break;
      }
      code = (code << 6) | (next & 63);
      lower = 0x80;
      upper = 0xbf;
      seen++;
    }
    if (!need || seen < need) {
      if (stream && seen < need && i + 1 + seen == end) {
        *pending = zxv_array();
        while (i < end) {
          zxv_method1(*pending, "push", zxv_number(input_byte(bytes, i++, prefix)));
        }
        break;
      }
      if (fatal == 1) {
        zx_value error =
            zxv_type_error(text("The encoded data was not valid for encoding utf-8"));
        zxv_set(error, text("code"), text("ERR_ENCODING_INVALID_ENCODED_DATA"));
        zxv_throw(error);
      }
      if (fatal != 2) {
        append(&out, 0xfffd);
      }
    } else {
      append_code(&out, code);
    }
    i += 1 + seen;
  }
  return joined(&out);
}

#endif
