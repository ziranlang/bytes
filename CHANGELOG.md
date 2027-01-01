# Changelog

## Unreleased

- Scan file URI paths for drive letters, basenames, parent segments and literal or encoded NUL bytes.

- Parse compact, hyphenated, braced and URN UUIDs and generate random v4, name-based v5 and ordered v7 IDs. Read timestamps from versions 1, 6 and 7.

- Encode canonical Base64 and reject malformed or oversized input in both standard and URL-safe decoding.

- Pack IEEE 754 values with integer byte extraction.
- `slice` of a `Buffer` shares its memory, `map` and `filter` give a `Buffer`, and `Buffer.from(arrayBuffer, offset, length)` takes the part asked for, as in Node.
- Encode and decode with the shared rules of `ziran/text`.
- Restore the TypeScript types of `bytes/encoding`.
- UTF-8 encoding keeps the bytes of a byte string. `latin1` refuses a byte string that is not text.
- Share strict explicit-endian UTF-16 and UTF-32 decoding, preserving BOMs and
  reporting neutral byte spans for malformed input. Export both decoders from
  `encoding` for all supported frontends.

- Share Base64 group decoding with clients that handle padding and invalid symbols differently.

- Decode UTF-8 byte strings at UTF-8 encoding boundaries, preserving Unicode
  text and explicit binary encodings across ZX frontends.

- Share byte-oriented URL percent encoding and decoding, including form data.

- Expose the UTF-8 header and share IEEE 754 binary16, binary32 and binary64 encoders and decoders across byte orders.

- Declare BSD-3-Clause in the package manifest and include the license in the package.

- Provide streaming UTF-8 text decoding and bounded encoding. Preserve the
  typed array prototype and shared storage of Buffer slices on both runners.

- Compile byte validation and hex and Base64URL codecs directly into portable ZX.
