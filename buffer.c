#include <math.h>
#include "utf8.h"

/* Node's Buffer for programs that use it. A buffer is a Uint8Array whose
   prototype carries the Buffer methods bound to that view, so indexing and
   the typed array methods stay direct. Text conversions run in portable ZX. */
enum { UTF8, LATIN1, HEX, BASE64, ASCII };

static zx_value prototype, bytes_class, storage_class;
static int ready;

static int missing(zx_value value) {
  return zxv_equal(value, zxv_undefined()) || zxv_equal(value, zxv_null());
}

static int is_object(zx_value value) {
  return !zxv_equal(value, zxv_null()) && zxv_equal(zxv_typeof(value), text("object"));
}

static void fail(const char *message) {
  zxv_throw(zxv_error(text(message)));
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

/* Latin-1 encodes text. A string of bytes that are not text has no such
 * form, and its bytes must not depend on whether they happen to be text. */
static zx_value unit_bytes(zx_value string, unsigned mask) {
  double length = zxv_length(string);
  if (zxv_is_bytes(string)) {
    for (double i = 0; i < length; i++) {
      if (zxv_char_code(string, i) > 127) {
        fail("latin1 encodes text; use utf8 to keep the bytes of a byte string");
      }
    }
  }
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
    zx_value pending = zxv_undefined();
    return read_utf8(bytes, start, end, &pending, 0, 0);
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

/* The methods of the shared prototype get the buffer and then its arguments. */
static zx_value argument(zx_value arguments, int index) {
  return zxv_get(arguments, zxv_number(index));
}

/* Text or an object in place of a number is an error. */
static double number(zx_value value) {
  if (missing(value)) {
    return 0;
  }
  if (zxv_equal(zxv_typeof(value), text("boolean"))) {
    return zxv_truth(value);
  }
  return zxv_as_number(value);
}

/* Shares the memory, as Node's does. */
static zx_value slice(zx_value context, zx_value arguments) {
  (void)context;
  zx_value start = argument(arguments, 1), end = argument(arguments, 2);
  return zxv_method2(argument(arguments, 0), "subarray", start, end);
}

static zx_value map(zx_value context, zx_value arguments) {
  (void)context;
  zx_value bytes = argument(arguments, 0), receiver = argument(arguments, 2);
  double length = zxv_length(bytes);
  zx_value out = zxv_new_bytes(zxv_number(length));
  for (double at = 0; at < length; at++) {
    zx_value parts = zxv_list(zxv_get(bytes, zxv_number(at)), zxv_number(at), bytes);
    zx_value made = zxv_call_receiver(argument(arguments, 1), receiver, parts);
    zxv_set(out, zxv_number(at), zxv_number(number(made)));
  }
  return wrap(out);
}

static zx_value filter(zx_value context, zx_value arguments) {
  (void)context;
  zx_value bytes = argument(arguments, 0), receiver = argument(arguments, 2);
  double length = zxv_length(bytes), count = 0;
  zx_value kept = zxv_array();
  for (double at = 0; at < length; at++) {
    zx_value item = zxv_get(bytes, zxv_number(at));
    zx_value parts = zxv_list(item, zxv_number(at), bytes);
    if (zxv_truth(zxv_call_receiver(argument(arguments, 1), receiver, parts))) {
      zxv_set(kept, zxv_number(count++), item);
    }
  }
  return wrap(zxv_new_bytes(kept));
}

#define METHOD(function, name, length)                                                 \
  zxv_set(                                                                             \
      prototype, text(name),                                                           \
      zxv_bind_receiver(function, zxv_undefined(), text(name), zxv_number(length)))

/* What every buffer inherits, before the methods of Uint8Array. */
static void make_prototype(void) {
  if (ready) {
    return;
  }
  ready = 1;
  zx_value sample = zxv_new_bytes(zxv_number(0));
  bytes_class = zxv_get(sample, text("constructor"));
  storage_class = zxv_get(zxv_get(sample, text("buffer")), text("constructor"));
  prototype = zxv_object();
  METHOD(slice, "slice", 2);
  METHOD(map, "map", 1);
  METHOD(filter, "filter", 1);
  zxv_set_prototype(prototype, zxv_get_prototype(sample));
}

static zx_value wrap(zx_value bytes) {
  make_prototype();
  /* Keep an ordinary view of the same range for operations such as subarray
     that the Buffer itself overrides. */
  zx_value view = zxv_method1(bytes, "subarray", zxv_number(0));
  zx_value methods = zxv_record(
      "_isBuffer", zxv_boolean(1), "toString", zxv_bind(to_string, view), "subarray",
      zxv_bind(subarray, view), "readUInt32BE", zxv_bind(read_uint32_be, view));
  zxv_set_prototype(methods, prototype);
  zxv_set_prototype(bytes, methods);
  return bytes;
}

static zx_value read_marker(zx_value value, zx_value arguments) {
  (void)arguments;
  return zxv_get(value, text("_isBuffer"));
}

/* A user-defined marker getter can throw. */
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

/* The memory of an ArrayBuffer itself, from a position on. */
static zx_value shared_bytes(zx_value storage, zx_value first, zx_value length) {
  double size = zxv_as_number(zxv_get(storage, text("byteLength")));
  double start = 0;
  if (zxv_is_string(first)) {
    encoding(first); /* Has no use here, but must be one. */
  } else {
    start = number(first);
  }
  start = start != start ? 0 : trunc(start);
  double count = zxv_equal(length, zxv_undefined()) ? size - start
                                                    : fmax(trunc(number(length)), 0);
  if (start < 0 || start > size) {
    zxv_throw(zxv_range_error(text("\"offset\" is outside of buffer bounds")));
  }
  if (count > size - start) {
    zxv_throw(zxv_range_error(text("\"length\" is outside of buffer bounds")));
  }
  zx_value parts = zxv_list(storage, zxv_number(start), zxv_number(count));
  return zxv_construct(bytes_class, parts, bytes_class);
}

/* Text converts by encoding. An ArrayBuffer is shared; arrays and views are copied. */
static zx_value buffer_from(zx_value value, zx_value encoding_name, zx_value length) {
  if (zxv_is_string(value)) {
    return wrap(string_bytes(value, encoding(encoding_name)));
  }
  if (!is_object(value)) {
    fail("The first argument must be a string, an array or a typed array");
  }
  make_prototype();
  if (zxv_equal(zxv_get(value, text("constructor")), storage_class)) {
    return wrap(shared_bytes(value, encoding_name, length));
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
  return buffer_from(value, encoding_name, zxv_undefined());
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
