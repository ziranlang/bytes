#include "unicode.h"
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

static void zx_module_init(void) {
  zxv_type_source(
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
  zxv_export("TextEncoder", zxv_callback(encoder));
  zxv_export("TextDecoder", zxv_callback(decoder));
  zxv_export("decodeUtf16", zxv_callback(decode_utf16));
  zxv_export("decodeUtf32", zxv_callback(decode_utf32));
}
