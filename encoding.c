#include "unicode.h"
#include "base64.h"
#include <stdlib.h>
#include <string.h>

static int absent(zx_value value) {
  return zxv_equal(value, zxv_undefined());
}

static int option(zx_value options, const char *key) {
  return zxv_truth(options) && zxv_truth(zxv_get(options, text(key)));
}

static zx_value encode(zx_value value) {
  return utf8_bytes(absent(value) ? text("") : zxv_to_string(value));
}

static zx_value encode_into(zx_value source, zx_value destination) {
  double read;
  double written = write_utf8(zxv_to_string(source), destination, &read);
  return zxv_record("read", zxv_number(read), "written", zxv_number(written));
}

static zx_value encoder(void) {
  return zxv_record("encoding", text("utf-8"), "encode", zxv_callback(encode),
                    "encodeInto", zxv_callback(encode_into));
}

static zx_value decode(zx_value state, zx_value arguments) {
  zx_value bytes = zxv_get(arguments, zxv_number(0));
  int stream = option(zxv_get(arguments, zxv_number(1)), "stream");
  int fatal = option(state, "fatal"), started = option(state, "started");
  zx_value pending = zxv_get(state, text("pending"));
  if (absent(bytes)) {
    bytes = zxv_array();
  } else if (absent(zxv_get(bytes, text("length")))) {
    bytes = zxv_new_bytes(bytes);
  }
  /* Clear the stream before decoding so a fatal error also resets it. */
  zxv_set(state, text("started"), zxv_boolean(0));
  zxv_set(state, text("pending"), zxv_undefined());
  zx_value result = read_utf8(bytes, 0, zxv_length(bytes), &pending, stream, fatal);
  if (stream) {
    zxv_set(state, text("started"), zxv_boolean(started || zxv_length(result) > 0));
    zxv_set(state, text("pending"), pending);
  }
  if (!started && !option(state, "ignoreBOM") && zxv_length(result) &&
      zxv_char_code(result, 0) == 0xfeff) {
    return zxv_method1(result, "slice", zxv_number(1));
  }
  return result;
}

static zx_value decoder(zx_value label, zx_value options) {
  if (!absent(label)) {
    zx_value name =
        zxv_method0(zxv_method0(zxv_to_string(label), "trim"), "toLowerCase");
    if (!zxv_equal(name, text("utf-8")) && !zxv_equal(name, text("utf8")) &&
        !zxv_equal(name, text("unicode-1-1-utf-8")) &&
        !zxv_equal(name, text("unicode11utf8")) &&
        !zxv_equal(name, text("unicode20utf8")) &&
        !zxv_equal(name, text("x-unicode20utf8"))) {
      zx_value error =
          zxv_range_error(zxv_concat(zxv_concat(text("The \""), zxv_to_string(label)),
                                     text("\" encoding is not supported")));
      zxv_set(error, text("code"), text("ERR_ENCODING_NOT_SUPPORTED"));
      zxv_throw(error);
    }
  }
  zx_value fatal = zxv_boolean(option(options, "fatal"));
  zx_value ignore = zxv_boolean(option(options, "ignoreBOM"));
  zx_value state = zxv_record("fatal", fatal, "ignoreBOM", ignore);
  return zxv_record("encoding", text("utf-8"), "fatal", fatal, "ignoreBOM", ignore,
                    "decode", zxv_bind(decode, state));
}

static zx_value wide_decoded(zx_value bytes, int width, zx_value little) {
  ZxWideDecoded result = zx_bytes_decode_wide(bytes, width, zxv_truth(little));
  return zxv_record("ok", zxv_boolean(strcmp(result.code, "ok") == 0), "text",
                    result.text, "code", zxv_string(result.code), "offset",
                    zxv_number(result.offset), "length", zxv_number(result.length));
}

static zx_value decode_utf16(zx_value bytes, zx_value little) {
  return wide_decoded(bytes, 2, little);
}

static zx_value decode_utf32(zx_value bytes, zx_value little) {
  return wide_decoded(bytes, 4, little);
}

static zx_value encode_base64(zx_value input, zx_value url) {
  if (!zxv_equal(zxv_typeof(input), text("object")) || zxv_equal(input, zxv_null())) {
    return zxv_null();
  }
  zx_value size = zxv_get(input, text("length"));
  if (!zxv_is_number(size)) {
    return zxv_null();
  }
  double length = zxv_as_number(size);
  if (!(length >= 0 && length <= 2147483647) || floor(length) != length) {
    return zxv_null();
  }
  size_t n = (size_t)length;
  size_t count = zx_b64_encoded_size(n, zxv_truth(url));
  if (count > 2147483647) {
    return zxv_null();
  }
  uint8_t *src = malloc(n + 1);
  char *dst = malloc(count + 1);
  zx_value result = zxv_null();
  if (src && dst) {
    size_t i = 0;
    for (; i < n; i++) {
      zx_value item = zxv_get(input, zxv_number(i));
      if (!zxv_is_number(item)) {
        break;
      }
      double value = zxv_as_number(item);
      if (!(value >= 0 && value <= 255) || floor(value) != value) {
        break;
      }
      src[i] = (uint8_t)value;
    }
    if (i == n && zx_b64_encode(src, n, zxv_truth(url), dst, count) == ZX_B64_OK) {
      result = zxv_string_from_utf8(dst, count);
    }
  }
  free(dst);
  free(src);
  return result;
}

static zx_value decode_base64(zx_value input, zx_value url, zx_value limit) {
  if (!zxv_is_string(input) || !zxv_is_number(limit)) {
    return zxv_null();
  }
  double maximum = zxv_as_number(limit), length = zxv_length(input);
  if (!(maximum >= 0 && maximum <= 9007199254740991.0) || floor(maximum) != maximum ||
      length > 2147483647) {
    return zxv_null();
  }
  size_t n = (size_t)length;
  size_t cap = n / 4 * 3 + n % 4 * 3 / 4;
  if (cap > maximum + 2) {
    return zxv_null();
  }
  if (cap > maximum) {
    cap = (size_t)maximum;
  }
  uint8_t *src = malloc(n + 1), *dst = malloc(cap + 1);
  zx_value result = zxv_null();
  if (src && dst) {
    size_t i = 0, count;
    for (; i < n; i++) {
      unsigned c = (unsigned)zxv_char_code(input, i);
      if (c > 127) {
        break;
      }
      src[i] = (uint8_t)c;
    }
    if (i == n &&
        zx_b64_decode(src, n, zxv_truth(url), dst, cap, &count) == ZX_B64_OK) {
      result = zxv_array();
      for (i = 0; i < count; i++) {
        zxv_set(result, zxv_number(i), zxv_number(dst[i]));
      }
    }
  }
  free(dst);
  free(src);
  return result;
}

static void zx_module_init(void) {
  zxv_type_source(
      "export declare const encodeBase64: (bytes: number[] | Uint8Array, url: boolean) "
      "=> string | null;\n"
      "export declare const decodeBase64: (input: string, url: boolean, maximum: "
      "number) => number[] | null;\n"
      "export interface TextEncoder { readonly encoding: string; encode(input?: "
      "string): Uint8Array; encodeInto(source: string, destination: "
      "Uint8Array): { read: number; written: number; }; }\n"
      "export interface UnicodeDecoded { ok: boolean; text: string; code: "
      "string; offset: number; length: number; }\n"
      "export interface TextDecoder { readonly encoding: string; readonly "
      "fatal: boolean; readonly ignoreBOM: boolean; decode(input?: Uint8Array | "
      "ArrayBuffer, options?: { stream?: boolean; }): string; }\n"
      "export declare const TextEncoder: { new (): TextEncoder; };\n"
      "export declare const TextDecoder: { new (label?: string, options?: { "
      "fatal?: boolean; ignoreBOM?: boolean; }): TextDecoder; };\n"
      "export declare const decodeUtf16: (bytes: Uint8Array | number[], "
      "littleEndian: boolean) => UnicodeDecoded;\n"
      "export declare const decodeUtf32: (bytes: Uint8Array | number[], "
      "littleEndian: boolean) => UnicodeDecoded;\n");
  zxv_export("encodeBase64", zxv_callback(encode_base64));
  zxv_export("decodeBase64", zxv_callback(decode_base64));
  zxv_export("TextEncoder", zxv_callback(encoder));
  zxv_export("TextDecoder", zxv_callback(decoder));
  zxv_export("decodeUtf16", zxv_callback(decode_utf16));
  zxv_export("decodeUtf32", zxv_callback(decode_utf32));
}
