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
malformed input. Only UTF-8 is supported.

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
