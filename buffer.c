#include <math.h>
#include <ziran_value.h>

/* Node's Buffer for programs that use it. A buffer is a Uint8Array whose
   prototype carries the Buffer methods bound to that view, so indexing and
   the typed array methods stay direct. Text conversions run in portable ZX. */
enum { UTF8, LATIN1, HEX, BASE64, ASCII };

static zx_value text(const char *value) {
  return zxv_string(value);
}

static int missing(zx_value value) {
  return zxv_equal(value, zxv_undefined()) || zxv_equal(value, zxv_null());
}

static int is_object(zx_value value) {
  return !zxv_equal(value, zxv_null()) && zxv_equal(zxv_typeof(value), text("object"));
}

static void fail(const char *message) {
  zxv_throw(zxv_error(text(message)));
}

static double byte_at(zx_value bytes, double index) {
  return zxv_as_number(zxv_get(bytes, zxv_number(index)));
}

static void put(zx_value bytes, double index, double value) {
  zxv_set(bytes, zxv_number(index), zxv_number(value));
}

static int encoding(zx_value name) {
  if (missing(name)) {
    return UTF8;
  }
  zx_value lower = zxv_method0(zxv_to_string(name), "toLowerCase");
  if (zxv_equal(lower, text("utf8")) || zxv_equal(lower, text("utf-8"))) {
    return UTF8;
  }
  if (zxv_equal(lower, text("latin1")) || zxv_equal(lower, text("binary"))) {
    return LATIN1;
  }
  if (zxv_equal(lower, text("hex"))) {
    return HEX;
  }
  if (zxv_equal(lower, text("base64"))) {
    return BASE64;
  }
  if (zxv_equal(lower, text("ascii"))) {
    return ASCII;
  }
  zxv_throw(zxv_error(zxv_concat(text("Unknown encoding: "), zxv_to_string(name))));
  return UTF8;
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
  double length = zxv_length(string), bytes = 0;
  for (double i = 0; i < length; i++) {
    unsigned code = code_point(string, &i, length);
    bytes += code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
  }
  return bytes;
}

static zx_value utf8_bytes(zx_value string) {
  double length = zxv_length(string), at = 0;
  zx_value out = zxv_new_bytes(zxv_number(utf8_length(string)));
  for (double i = 0; i < length; i++) {
    unsigned code = code_point(string, &i, length);
    if (code < 0x80) {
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
  return out;
}

static zx_value unit_bytes(zx_value string, unsigned mask) {
  double length = zxv_length(string);
  zx_value out = zxv_new_bytes(zxv_number(length));
  for (double i = 0; i < length; i++) {
    put(out, i, (unsigned)zxv_char_code(string, i) & mask);
  }
  return out;
}

static int hex_digit(unsigned unit) {
  if (unit >= '0' && unit <= '9') {
    return (int)(unit - '0');
  }
  unit |= 32;
  return unit >= 'a' && unit <= 'f' ? (int)(unit - 'a' + 10) : -1;
}

/* Decoding stops at the first pair that is not two hexadecimal digits. */
static zx_value hex_bytes(zx_value string) {
  double pairs = floor(zxv_length(string) / 2), count = 0;
  while (count < pairs && hex_digit((unsigned)zxv_char_code(string, count * 2)) >= 0 &&
         hex_digit((unsigned)zxv_char_code(string, count * 2 + 1)) >= 0) {
    count++;
  }
  zx_value out = zxv_new_bytes(zxv_number(count));
  for (double i = 0; i < count; i++) {
    put(out, i,
        hex_digit((unsigned)zxv_char_code(string, i * 2)) * 16 +
            hex_digit((unsigned)zxv_char_code(string, i * 2 + 1)));
  }
  return out;
}

static int base64_digit(unsigned unit) {
  if (unit >= 'A' && unit <= 'Z') {
    return (int)(unit - 'A');
  }
  if (unit >= 'a' && unit <= 'z') {
    return (int)(unit - 'a' + 26);
  }
  if (unit >= '0' && unit <= '9') {
    return (int)(unit - '0' + 52);
  }
  if (unit == '+' || unit == '-') {
    return 62;
  }
  return unit == '/' || unit == '_' ? 63 : -1;
}

/* Both alphabets are accepted. Other characters are skipped and padding
   ends the data. A final single digit carries no byte. */
static double base64_digits(zx_value string) {
  double length = zxv_length(string), digits = 0;
  for (double i = 0; i < length; i++) {
    unsigned unit = (unsigned)zxv_char_code(string, i);
    if (unit == '=') {
      break;
    }
    digits += base64_digit(unit) >= 0;
  }
  return digits;
}

static zx_value base64_bytes(zx_value string) {
  double digits = base64_digits(string), length = zxv_length(string);
  double size = floor(digits * 3 / 4), at = 0;
  zx_value out = zxv_new_bytes(zxv_number(size));
  unsigned buffer = 0;
  int bits = 0;
  for (double i = 0; i < length && at < size; i++) {
    unsigned unit = (unsigned)zxv_char_code(string, i);
    int digit = base64_digit(unit);
    if (unit == '=') {
      break;
    }
    if (digit < 0) {
      continue;
    }
    buffer = (buffer << 6) | (unsigned)digit;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      put(out, at++, (buffer >> bits) & 255);
    }
  }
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

/* Malformed input decodes like the WHATWG decoder: each maximal invalid
   prefix becomes one U+FFFD. */
static zx_value utf8_text(zx_value bytes, double start, double end) {
  Text out = {zxv_array(), text(""), 0};
  double i = start;
  while (i < end) {
    unsigned first = (unsigned)byte_at(bytes, i);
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
      unsigned next = (unsigned)byte_at(bytes, i + 1 + seen);
      if (next < lower || next > upper) {
        break;
      }
      code = (code << 6) | (next & 63);
      lower = 0x80;
      upper = 0xbf;
      seen++;
    }
    if (!need || seen < need) {
      append(&out, 0xfffd);
    } else {
      append_code(&out, code);
    }
    i += 1 + seen;
  }
  return joined(&out);
}

static zx_value unit_text(zx_value bytes, double start, double end, unsigned mask) {
  Text out = {zxv_array(), text(""), 0};
  for (double i = start; i < end; i++) {
    append(&out, (unsigned)byte_at(bytes, i) & mask);
  }
  return joined(&out);
}

/* An offset argument: absent values take the default and the rest clamp. */
static double offset(zx_value value, double fallback, double length) {
  if (missing(value)) {
    return fallback;
  }
  double number = zxv_is_number(value) ? trunc(zxv_as_number(value)) : NAN;
  if (number != number) {
    return 0;
  }
  return number < 0 ? 0 : number > length ? length : number;
}

static zx_value wrap(zx_value bytes);

static zx_value to_string(zx_value bytes, zx_value arguments) {
  double length = zxv_length(bytes);
  int kind = encoding(zxv_get(arguments, zxv_number(0)));
  double start = offset(zxv_get(arguments, zxv_number(1)), 0, length);
  double end = offset(zxv_get(arguments, zxv_number(2)), length, length);
  if (end <= start) {
    return text("");
  }
  if (kind == UTF8) {
    return utf8_text(bytes, start, end);
  }
  if (kind == LATIN1 || kind == ASCII) {
    return unit_text(bytes, start, end, kind == ASCII ? 127 : 255);
  }
  zx_value part = zxv_method2(bytes, "subarray", zxv_number(start), zxv_number(end));
  return kind == HEX ? zxv_method0(part, "toHex") : zxv_method0(part, "toBase64");
}

/* Negative positions count from the end, as for typed arrays. The result
   shares the same memory. */
static zx_value subarray(zx_value bytes, zx_value arguments) {
  zx_value start = zxv_get(arguments, zxv_number(0));
  zx_value end = zxv_get(arguments, zxv_number(1));
  return wrap(zxv_method2(bytes, "subarray", missing(start) ? zxv_number(0) : start,
                          missing(end) ? zxv_number(zxv_length(bytes)) : end));
}

static zx_value read_uint32_be(zx_value bytes, zx_value arguments) {
  zx_value position = zxv_get(arguments, zxv_number(0));
  double at = missing(position) ? 0 : zxv_as_number(position);
  if (!(at >= 0 && at + 4 <= zxv_length(bytes) && floor(at) == at)) {
    fail("The value of \"offset\" is out of range");
  }
  return zxv_number(byte_at(bytes, at) * 16777216 + byte_at(bytes, at + 1) * 65536 +
                    byte_at(bytes, at + 2) * 256 + byte_at(bytes, at + 3));
}

static zx_value wrap(zx_value bytes) {
  zxv_set_prototype(bytes, zxv_record("_isBuffer", zxv_boolean(1), "toString",
                                      zxv_bind(to_string, bytes), "subarray",
                                      zxv_bind(subarray, bytes), "readUInt32BE",
                                      zxv_bind(read_uint32_be, bytes)));
  return bytes;
}

static zx_value read_marker(zx_value value, zx_value arguments) {
  (void)arguments;
  return zxv_get(value, text("_isBuffer"));
}

/* A typed array without the Buffer prototype rejects the marker read. */
static int is_buffer(zx_value value) {
  if (!is_object(value)) {
    return 0;
  }
  zx_value outcome = zxv_protect(zxv_bind(read_marker, value));
  return zxv_truth(zxv_get(outcome, zxv_number(0))) &&
         zxv_equal(zxv_get(outcome, zxv_number(1)), zxv_boolean(1));
}

static zx_value string_bytes(zx_value string, int kind) {
  return kind == UTF8     ? utf8_bytes(string)
         : kind == HEX    ? hex_bytes(string)
         : kind == BASE64 ? base64_bytes(string)
                          : unit_bytes(string, 255);
}

/* Text converts by encoding. Arrays and views are copied. */
static zx_value buffer_from(zx_value value, zx_value encoding_name) {
  if (zxv_is_string(value)) {
    return wrap(string_bytes(value, encoding(encoding_name)));
  }
  if (!is_object(value)) {
    fail("The first argument must be a string, an array or a typed array");
  }
  return wrap(zxv_new_bytes(value));
}

static zx_value buffer_alloc(zx_value size) {
  double length = zxv_is_number(size) ? zxv_as_number(size) : NAN;
  if (!(length >= 0 && floor(length) == length && length <= 4294967295.0)) {
    fail("The value of \"size\" is out of range");
  }
  return wrap(zxv_new_bytes(zxv_number(length)));
}

/* Without a total the result has the summed length. A shorter total
   truncates and a longer one leaves zeroes at the end. */
static zx_value buffer_concat(zx_value list, zx_value total) {
  if (!zxv_is_array(list)) {
    fail("The \"list\" argument must be an array");
  }
  double count = zxv_length(list), size = 0;
  for (double i = 0; i < count; i++) {
    size += zxv_length(zxv_get(list, zxv_number(i)));
  }
  if (!missing(total)) {
    size = offset(total, 0, 4294967295.0);
  }
  zx_value out = zxv_new_bytes(zxv_number(size));
  double at = 0;
  for (double i = 0; i < count && at < size; i++) {
    zx_value item = zxv_get(list, zxv_number(i));
    double length = zxv_length(item);
    if (at + length > size) {
      item = zxv_method2(item, "subarray", zxv_number(0), zxv_number(size - at));
      length = size - at;
    }
    zxv_method2(out, "set", item, zxv_number(at));
    at += length;
  }
  return wrap(out);
}

static zx_value buffer_byte_length(zx_value value, zx_value encoding_name) {
  if (!zxv_is_string(value)) {
    return zxv_number(zxv_length(value));
  }
  int kind = encoding(encoding_name);
  double length = zxv_length(value);
  if (kind == UTF8) {
    return zxv_number(utf8_length(value));
  }
  if (kind == HEX) {
    return zxv_number(floor(length / 2));
  }
  if (kind == BASE64) {
    /* Node estimates from the text length and its final padding alone. */
    double digits = length;
    if (digits && zxv_char_code(value, digits - 1) == '=') {
      digits--;
    }
    if (digits && zxv_char_code(value, digits - 1) == '=') {
      digits--;
    }
    return zxv_number(floor(digits * 3 / 4));
  }
  return zxv_number(length);
}

static zx_value buffer_is_buffer(zx_value value) {
  return zxv_boolean(is_buffer(value));
}

/* Other modules turn bytes they produce into a buffer without copying. */
zx_value zx_buffer_wrap(zx_value bytes) {
  return wrap(bytes);
}

zx_value zx_buffer_from(zx_value value, zx_value encoding_name) {
  return buffer_from(value, encoding_name);
}

zx_value zx_buffer_concat(zx_value list) {
  return buffer_concat(list, zxv_undefined());
}

zx_value zx_buffer_constructor(void) {
  return zxv_record("from", zxv_callback(buffer_from), "alloc",
                    zxv_callback(buffer_alloc), "concat", zxv_callback(buffer_concat),
                    "byteLength", zxv_callback(buffer_byte_length), "isBuffer",
                    zxv_callback(buffer_is_buffer));
}
