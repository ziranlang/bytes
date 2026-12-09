#include "zx/runtime.h"

#include <math.h>
#include <stdlib.h>

static const char hex_digits[] = "0123456789abcdef";
static const char base64_digits[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static ZxHeap *sequence(const ZxValue *args, size_t count, int type,
                        const char *function) {
  if (!count || args[0].type != type) {
    zx_error("%s requires %s", function, type == ZX_ARRAY ? "an array" : "a string");
  }
  return args[0].heap;
}

static int valid(const ZxHeap *bytes) {
  for (size_t i = 0; i < bytes->length; i++) {
    ZxValue value = bytes->items[i];
    if (value.type != ZX_NUMBER || floor(value.number) != value.number ||
        value.number < 0 || value.number > 255) {
      return 0;
    }
  }
  return 1;
}

static int hex_value(uint16_t code) {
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

static int base64_value(uint16_t code) {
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

static char *encoded_buffer(size_t capacity) {
  char *out = malloc(capacity + 1);
  if (!out) {
    zx_error("out of memory");
  }
  return out;
}

static ZxValue valid_bytes(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  (void)r;
  (void)self;
  return zx_boolean(valid(sequence(args, count, ZX_ARRAY, "bytes.validBytes")));
}

static ZxValue encode_hex(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  (void)self;
  ZxHeap *bytes = sequence(args, count, ZX_ARRAY, "bytes.encodeHex");
  if (!valid(bytes)) {
    return zx_utf8(r, "");
  }
  char *out = encoded_buffer(bytes->length * 2);
  for (size_t i = 0; i < bytes->length; i++) {
    unsigned byte = (unsigned)bytes->items[i].number;
    out[i * 2] = hex_digits[byte >> 4];
    out[i * 2 + 1] = hex_digits[byte & 15];
  }
  ZxValue result = zx_utf8_bytes(r, out, bytes->length * 2);
  free(out);
  return result;
}

static ZxValue is_hex(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)r;
  (void)self;
  ZxHeap *input = sequence(args, count, ZX_STRING, "bytes.isHex");
  double length = zx_check_number(args, count, 1, "bytes.isHex");
  if ((double)input->length != length) {
    return zx_boolean(0);
  }
  for (size_t i = 0; i < input->length; i++) {
    if (hex_value(input->text[i]) < 0) {
      return zx_boolean(0);
    }
  }
  return zx_boolean(1);
}

static ZxValue decode_hex(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  (void)self;
  ZxHeap *input = sequence(args, count, ZX_STRING, "bytes.decodeHex");
  if (input->length % 2) {
    return zx_void();
  }
  ZxValue bytes = zx_array(r, NULL, 0);
  for (size_t i = 0; i < input->length; i += 2) {
    int high = hex_value(input->text[i]), low = hex_value(input->text[i + 1]);
    if (high < 0 || low < 0) {
      return zx_void();
    }
    zx_set(r, bytes, zx_number(i / 2), zx_number(high * 16 + low));
  }
  return bytes;
}

static ZxValue encode_base64(ZxRuntime *r, ZxValue self, const ZxValue *args,
                             size_t count) {
  (void)self;
  ZxHeap *bytes = sequence(args, count, ZX_ARRAY, "bytes.encodeBase64Url");
  if (!valid(bytes)) {
    return zx_void();
  }
  char *out = encoded_buffer((bytes->length + 2) / 3 * 4);
  size_t length = 0;
  for (size_t i = 0; i < bytes->length; i += 3) {
    size_t remaining = bytes->length - i;
    unsigned a = (unsigned)bytes->items[i].number;
    unsigned b = remaining > 1 ? (unsigned)bytes->items[i + 1].number : 0;
    unsigned c = remaining > 2 ? (unsigned)bytes->items[i + 2].number : 0;
    out[length++] = base64_digits[a >> 2];
    out[length++] = base64_digits[((a & 3) << 4) | (b >> 4)];
    if (remaining > 1) {
      out[length++] = base64_digits[((b & 15) << 2) | (c >> 6)];
    }
    if (remaining > 2) {
      out[length++] = base64_digits[c & 63];
    }
  }
  ZxValue result = zx_utf8_bytes(r, out, length);
  free(out);
  return result;
}

static ZxValue decode_base64(ZxRuntime *r, ZxValue self, const ZxValue *args,
                             size_t count) {
  (void)self;
  ZxHeap *input = sequence(args, count, ZX_STRING, "bytes.decodeBase64Url");
  double maximum = zx_check_number(args, count, 1, "bytes.decodeBase64Url");
  size_t length = input->length;
  if (floor(maximum) != maximum || maximum < 0 || maximum > 9007199254740991.0 ||
      length % 4 == 1 || floor((double)length * 3 / 4) > maximum) {
    return zx_void();
  }
  ZxValue bytes = zx_array(r, NULL, 0);
  unsigned accumulator = 0, bits = 0;
  for (size_t i = 0; i < length; i++) {
    int value = base64_value(input->text[i]);
    if (value < 0) {
      return zx_void();
    }
    accumulator = (accumulator << 6) | (unsigned)value;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      zx_set(r, bytes, zx_number(bytes.heap->length), zx_number(accumulator >> bits));
      accumulator &= (1u << bits) - 1;
    }
  }
  // Reject alternate encodings with nonzero unused bits.
  return accumulator == 0 ? bytes : zx_void();
}

void zx_bytes_register(ZxRuntime *r, void *platform) {
  (void)platform;
  zx_register_native(r, "bytes.validBytes", valid_bytes);
  zx_register_native(r, "bytes.encodeHex", encode_hex);
  zx_register_native(r, "bytes.isHex", is_hex);
  zx_register_native(r, "bytes.decodeHex", decode_hex);
  zx_register_native(r, "bytes.encodeBase64Url", encode_base64);
  zx_register_native(r, "bytes.decodeBase64Url", decode_base64);
}
