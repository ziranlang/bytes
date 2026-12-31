# Bytes

`array` provides `validBytes` for arrays of integers from 0 through 255.
`hex` encodes bytes as lowercase hexadecimal and accepts either case when validating
or decoding. `base64url` encodes unpadded URL-safe Base64 and decodes only
canonical input within the requested byte limit.

## UTF-8 text

Map `TextEncoder` and `TextDecoder` to `ziran/bytes/encoding` under `[globals]`.
`encode` returns a `Uint8Array`. `encodeInto` fills an existing view up to a
whole code point and reports UTF-16 units read and bytes written. `decode`
accepts a `Uint8Array` or an `ArrayBuffer`. With `{ stream: true }` it retains
up to three unfinished bytes. Call `decode()` to flush the last chunk.
By default the decoder strips a leading BOM and replaces malformed data with
U+FFFD. `ignoreBOM` preserves the BOM and `fatal` raises a `TypeError` for
malformed input. `TextDecoder` supports UTF-8.

## Explicit UTF-16 and UTF-32 decoding

The same `encoding` entry exports `decodeUtf16(bytes, littleEndian)` and
`decodeUtf32(bytes, littleEndian)`. Supply an array of integer bytes or a
`Uint8Array`, and choose the byte order explicitly. Both return
`{ ok, text, code, offset, length }`. On success, `code` is `ok`, `offset` is
the input byte length and `length` is zero. A leading U+FEFF is preserved.

On failure, `text` is empty. `truncated`, `surrogate` and `range` identify an
incomplete unit or pair, an invalid surrogate, or a value above U+10FFFF.
`offset` and `length` locate the first offending span in bytes. Input validation
runs before Unicode decoding: `input` rejects a value without a valid array
length and `byte` identifies the first item outside the integer range 0–255.
Decoding accepts empty input and Unicode noncharacters, and rejects lone
surrogates. These functions neither detect encodings nor strip a BOM, stream
partial input or replace errors. Callers own those policies.

C99 consumers can include `unicode.h` and call `zx_bytes_decode_wide` with
width 2 or 4 and an explicit byte order. An invalid width returns `width`.
The implementation shares UTF-16 text assembly with `utf8.h` and does not
depend on a host codec.

## Buffer

The `buffer` entry exports Node's `Buffer` for programs that use it without
importing it. Map `Buffer` to `ziran/bytes/buffer` in the project's
`[globals]` table. A buffer is a `Uint8Array`, so indexing, `length` and the
typed array methods work on it directly.

`Buffer.from` converts text in `utf8`, `latin1`, `binary`, `ascii`, `hex` or
`base64`, or copies an array or typed array. `Buffer.alloc(size)` returns zeroed
bytes, `Buffer.concat(list, totalLength)` joins views, `Buffer.byteLength`
measures text or a view and `Buffer.isBuffer` identifies buffers. An instance
adds `toString(encoding, start, end)`, `subarray(start, end)`, which shares the
same memory and returns a buffer, and `readUInt32BE(offset)`.

Text conversions follow Node. Malformed UTF-8 decodes to U+FFFD per invalid
sequence, hexadecimal input ends at the first invalid pair, and Base64 input
accepts both alphabets, skips other characters and ends at padding. The
remaining Buffer methods, `ArrayBuffer` sources and `instanceof Buffer` are
outside this subset.

The C implementation compiles directly into the importing application's ZX
image for both native and browser runners. `ziran_bytes.h` provides the
header-only C codec helpers used by other modules.

## Canonical Base64

`encoding.encodeBase64(bytes, url)` accepts byte arrays. `encoding.decodeBase64(text, url, maximum)` returns an array of bytes up to the supplied output limit. Both return null on invalid input. Use `false` for the standard alphabet with required padding and `true` for the URL-safe alphabet without padding. Both reject whitespace and nonzero unused bits. `base64.h` provides the same operations on caller-owned spans with byte offsets for malformed symbols.
