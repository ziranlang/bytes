#ifndef ZIRAN_BYTES_UTF8_H
#define ZIRAN_BYTES_UTF8_H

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

/* A string of bytes, as Lua and native code make them, is encoded already.
 * It keeps its bytes whether or not they are valid text. */
static unsigned encoded_width(unsigned code, int bytes) {
  return bytes || code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
}

/* A code point from UTF-16 units. A lone surrogate encodes as U+FFFD. */
static unsigned code_point(zx_value string, double *index, double length) {
  unsigned code = (unsigned)zxv_char_code(string, *index);
  if (code >= 0xd800 && code <= 0xdbff && *index + 1 < length) {
    unsigned low = (unsigned)zxv_char_code(string, *index + 1);
    if (low >= 0xdc00 && low <= 0xdfff) {
      *index += 1;
      return 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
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
    bytes += encoded_width(code, 0);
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
    unsigned width = encoded_width(code, bytes);
    if (width > capacity - at) {
      break;
    }
    i = last + 1;
    if (width == 1) {
      put(out, at++, code);
    } else if (code < 0x800) {
      put(out, at++, 0xc0 | (code >> 6));
      put(out, at++, 0x80 | (code & 63));
    } else if (code < 0x10000) {
      put(out, at++, 0xe0 | (code >> 12));
      put(out, at++, 0x80 | ((code >> 6) & 63));
      put(out, at++, 0x80 | (code & 63));
    } else {
      put(out, at++, 0xf0 | (code >> 18));
      put(out, at++, 0x80 | ((code >> 12) & 63));
      put(out, at++, 0x80 | ((code >> 6) & 63));
      put(out, at++, 0x80 | (code & 63));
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
    code -= 0x10000;
    append(out, 0xd800 + (code >> 10));
    append(out, 0xdc00 + (code & 1023));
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
static zx_value read_utf8(zx_value bytes, double start, double end, zx_value *pending,
                          int stream, int fatal) {
  Text out = {zxv_array(), text(""), 0};
  zx_value prefix = *pending;
  *pending = zxv_undefined();
  double i = zxv_is_array(prefix) ? -zxv_length(prefix) : start;
  while (i < end) {
    unsigned first = input_byte(bytes, i, prefix);
    unsigned lower = 0x80, upper = 0xbf, code = first;
    int need = 0;
    if (first < 0x80) {
      append(&out, first);
      i++;
      continue;
    }
    if (first >= 0xc2 && first <= 0xdf) {
      need = 1;
      code = first & 31;
    } else if (first >= 0xe0 && first <= 0xef) {
      need = 2;
      code = first & 15;
      lower = first == 0xe0 ? 0xa0 : 0x80;
      upper = first == 0xed ? 0x9f : 0xbf;
    } else if (first >= 0xf0 && first <= 0xf4) {
      need = 3;
      code = first & 7;
      lower = first == 0xf0 ? 0x90 : 0x80;
      upper = first == 0xf4 ? 0x8f : 0xbf;
    }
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
      if (fatal) {
        zx_value error =
            zxv_type_error(text("The encoded data was not valid for encoding utf-8"));
        zxv_set(error, text("code"), text("ERR_ENCODING_INVALID_ENCODED_DATA"));
        zxv_throw(error);
      }
      append(&out, 0xfffd);
    } else {
      append_code(&out, code);
    }
    i += 1 + seen;
  }
  return joined(&out);
}

#endif
