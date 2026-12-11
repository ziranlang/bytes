#include "ziran_bytes.h"

#include <math.h>
#include <ziran_value.h>

static void require_array(zx_value value, const char *message) {
  if (!zxv_is_array(value)) {
    zxv_throw(zxv_string(message));
  }
}

static void require_string(zx_value value, const char *message) {
  if (!zxv_is_string(value)) {
    zxv_throw(zxv_string(message));
  }
}

static zx_value argument_type(zx_value value) {
  if (zxv_equal(value, zxv_undefined()) || zxv_equal(value, zxv_null())) {
    return zxv_string("nil");
  }
  zx_value type = zxv_typeof(value);
  if (zxv_equal(type, zxv_string("object"))) {
    return zxv_string("table");
  }
  return type;
}

static double require_number(zx_value value, const char *prefix) {
  if (!zxv_is_number(value)) {
    zx_value message = zxv_concat(zxv_string(prefix), argument_type(value));
    zxv_throw(zxv_concat(message, zxv_char(')')));
  }
  return zxv_as_number(value);
}

static int valid_bytes(zx_value bytes) {
  double length = zxv_length(bytes);
  for (double i = 0; i < length; i++) {
    zx_value item = zxv_get(bytes, zxv_number(i));
    if (!zxv_is_number(item)) {
      return 0;
    }
    double value = zxv_as_number(item);
    if (value < 0 || value > 255 || floor(value) != value) {
      return 0;
    }
  }
  return 1;
}

static unsigned int read_byte(zx_value bytes, double index) {
  return (unsigned int)zxv_as_number(zxv_get(bytes, zxv_number(index)));
}

zx_value zx_bytes_valid(zx_value bytes) {
  require_array(bytes, "bytes.validBytes requires an array");
  return zxv_boolean(valid_bytes(bytes));
}

static zx_value hex_chunk(zx_value bytes, double first, double end) {
  zx_value out = zxv_string("");
  for (double i = first; i < end; i++) {
    char text[2];
    zx_hex_encode_byte(read_byte(bytes, i), text);
    out = zxv_concat(out, zxv_char(text[0]));
    out = zxv_concat(out, zxv_char(text[1]));
  }
  return out;
}

static zx_value base64_chunk(zx_value bytes, double first, double end) {
  zx_value out = zxv_string("");
  for (double i = first; i < end; i += 3) {
    unsigned int count = end - i < 3 ? (unsigned int)(end - i) : 3;
    unsigned int a = read_byte(bytes, i);
    unsigned int b = count > 1 ? read_byte(bytes, i + 1) : 0;
    unsigned int c = count > 2 ? read_byte(bytes, i + 2) : 0;
    char text[4];
    unsigned int length = zx_base64url_encode_group(a, b, c, count, text);
    for (unsigned int j = 0; j < length; j++) {
      out = zxv_concat(out, zxv_char(text[j]));
    }
  }
  return out;
}

typedef zx_value (*EncodeChunk)(zx_value, double, double);

/* Concatenating balanced chunks bounds copying on runners that store flat
 * strings. Split between encoding groups so only the last chunk has a tail. */
static zx_value encode(zx_value bytes, double first, double end, double group,
                       EncodeChunk chunk) {
  double length = end - first;
  if (length <= group * 32) {
    return chunk(bytes, first, end);
  }
  double middle = first + group * floor(length / (2 * group));
  zx_value left = encode(bytes, first, middle, group, chunk);
  zx_value right = encode(bytes, middle, end, group, chunk);
  return zxv_concat(left, right);
}

zx_value zx_bytes_encode_hex(zx_value bytes) {
  require_array(bytes, "bytes.encodeHex requires an array");
  if (!valid_bytes(bytes)) {
    return zxv_string("");
  }
  return encode(bytes, 0, zxv_length(bytes), 1, hex_chunk);
}

zx_value zx_bytes_is_hex(zx_value text, zx_value length) {
  require_string(text, "bytes.isHex requires a string");
  double expected =
      require_number(length, "bad argument #2 to 'bytes.isHex' (number expected, got ");
  double units = zxv_length(text);
  if (units != expected) {
    return zxv_boolean(0);
  }
  for (double i = 0; i < units; i++) {
    if (zx_hex_digit((uint16_t)zxv_char_code(text, i)) < 0) {
      return zxv_boolean(0);
    }
  }
  return zxv_boolean(1);
}

zx_value zx_bytes_decode_hex(zx_value text) {
  require_string(text, "bytes.decodeHex requires a string");
  double length = zxv_length(text);
  if (fmod(length, 2) != 0) {
    return zxv_undefined();
  }
  zx_value bytes = zxv_array();
  for (double i = 0; i < length; i += 2) {
    int high = zx_hex_digit((uint16_t)zxv_char_code(text, i));
    int low = zx_hex_digit((uint16_t)zxv_char_code(text, i + 1));
    if (high < 0 || low < 0) {
      return zxv_undefined();
    }
    zxv_set(bytes, zxv_number(i / 2), zxv_number(high * 16 + low));
  }
  return bytes;
}

zx_value zx_bytes_encode_base64url(zx_value bytes) {
  require_array(bytes, "bytes.encodeBase64Url requires an array");
  if (!valid_bytes(bytes)) {
    return zxv_undefined();
  }
  return encode(bytes, 0, zxv_length(bytes), 3, base64_chunk);
}

zx_value zx_bytes_decode_base64url(zx_value text, zx_value limit) {
  require_string(text, "bytes.decodeBase64Url requires a string");
  double maximum = require_number(
      limit, "bad argument #2 to 'bytes.decodeBase64Url' (number expected, got ");
  double length = zxv_length(text);
  if (!zx_base64url_length_valid(length, maximum)) {
    return zxv_undefined();
  }
  zx_value bytes = zxv_array();
  unsigned int accumulator = 0, bits = 0;
  double index = 0;
  for (double i = 0; i < length; i++) {
    unsigned int byte;
    int status = zx_base64url_decode_digit((uint16_t)zxv_char_code(text, i),
                                           &accumulator, &bits, &byte);
    if (status < 0) {
      return zxv_undefined();
    }
    if (status) {
      zxv_set(bytes, zxv_number(index), zxv_number(byte));
      index++;
    }
  }
  /* Reject alternate encodings with nonzero unused bits. */
  if (accumulator) {
    return zxv_undefined();
  }
  return bytes;
}
