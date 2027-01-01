# Wide Unicode decoding

The motivating call is a JSON HTTP response containing `Aé界😀` in UTF-16 or
UTF-32. Requests must choose the encoding and apply its error policy; another
caller, such as a Python codec adapter, can reuse explicit-endian decoding.

## Sources and reuse decision

| Source examined | License, portability and fit | Decision |
| --- | --- | --- |
| Local `utf8.h`, `encoding.h` and `ieee754.h` at `51a9f78b14c85bcc74dbcebb65acfabca9692662` | BSD-3-Clause; portable C99/ZX. `utf8.h` already assembles UTF-16 text in 256-unit pieces. The single-byte decoder and IEEE floating-point codecs do not decode wide Unicode. | Extend the bytes owner. Reuse byte access, codepoint assembly and one final join from `utf8.h`; do not add a second text builder. |
| [CPython 3.13.5 `unicodeobject.c`](https://github.com/python/cpython/blob/v3.13.5/Objects/unicodeobject.c), UTF-16 and UTF-32 decoders | PSF-2.0; C implementation coupled to Python Unicode writers, objects and error callbacks. | Use strict decode results and offending byte spans as an independent reference. Do not import the object runtime or its codec implementation. |
| [Requests 2.32.3 `utils.py`](https://github.com/psf/requests/blob/v2.32.3/src/requests/utils.py) and [response JSON method](https://github.com/psf/requests/blob/v2.32.3/src/requests/models.py) | Apache-2.0; Python implementation. Encoding detection and response error handling are API semantics. | Keep BOM/null-byte detection and Requests policy in the adapter. The shared decoder preserves BOMs and reports neutral failures. |
| [simdutf 7.0.0 implementation interface](https://github.com/simdutf/simdutf/blob/v7.0.0/include/simdutf/implementation.h) | Permissive MIT/Apache-2.0 project licensing; C++ implementation with ISA dispatch. | Its runtime and templates do not fit the portable C99/ZX execution path. No source imported. |
| [utf8proc 2.10.0](https://github.com/JuliaStrings/utf8proc/blob/v2.10.0/utf8proc.c) and [license](https://github.com/JuliaStrings/utf8proc/blob/v2.10.0/LICENSE.md) | MIT, with Unicode data notice; portable C but its decoder reads UTF-8. | Does not supply the missing UTF-16/32 operation. No source imported. |

The new implementation imports no third-party source. It reads one unit at a
time, joins surrogate pairs and uses existing text chunks. Work and output
storage scale with input size; it does not allocate from a declared codepoint
value. Byte validation precedes decoding. Results expose a code and byte span,
not Python exceptions, encoding aliases or replacement policy.

## Local measurements

`examples/module-libraries/specs_crypto.py` extends the existing
`bytes/encoding` entry without adding an inventory entry. It compares 16 valid
decode vectors, 24 malformed Unicode vectors and four invalid-byte arrays.
The reference values and malformed spans come from CPython strict codecs.
Both byte orders cover empty input, BMP and astral text, NUL, UTF boundaries,
noncharacters and BOM preservation. Error vectors cover truncated units,
unpaired surrogates, a high surrogate followed by a non-low unit, and UTF-32
values above U+10FFFF. Invalid bytes include negative, fractional and >255
values. Boundary text containing NUL is compared through every reencoded
UTF-8 byte.

Managed command `1c1b8f078d1ba4fa52e0ba39f48a837060f7` passes all six Linux ZX
frontends: Python, TypeScript, JavaScript, Lua, C99 and Java. Results are saved
in `/tmp/ziran-bytes-wide-vectors/results.json`. Two preceding attempts failed
because the new fixtures reused local names, emitted invalid NUL literals in
C/Lua and misclassified a reference surrogate error. The fixtures were fixed
before the successful run.

Managed command `2de66ace774df73f40dabad527f8b5f8d3bf` builds the Python example
once and checks that same image on Linux and in headless Chromium's portable
JavaScript runtime. All assertions pass; SHA-256:
`1319b56dda4847b45b1e02017712745e2ac4981863672110b47ff519da3feee5`.
Formatting and generated-binding checks also pass. These are focused local
observations, not exhaustive Unicode conformance, a CI result or evidence for
streaming/replacement modes. Those modes are not part of the wide decoder.

## Canonical Base64

The BSD-3-Clause `ziran_bytes.h` group encoder and digit lookup already implement the URL alphabet. `binary.h` accepts whitespace and optional padding, which would change strict wire formats. `base64.h` shares the group and digit operations, validates the final group separately and never allocates. The Rust base64 0.22.1 crate (MIT or Apache-2.0) is the independent reference for bounded decoding, invalid symbols, length, padding and unused bits. No third-party source was imported.

## UUID text

`ziran_uuid.h` reuses the BSD-3-Clause byte module's hexadecimal reader and writer.
The reference is Rust uuid 1.20.0 (MIT or Apache-2.0), including its lowercase
URN prefix and unrestricted version bits during parsing. The system libuuid
UUID parser only covers the hyphenated form and introduces a host dependency.
The portable core consumes an explicit byte count and leaves entropy acquisition
to callers. No external code was imported. `tests/uuid.c` runs natively and on ZX.

RFC 9562 sections 5.1, 5.6 and 5.7 define the three timestamp layouts. The
byte reader uses signed Unix ticks so pre-1970 values remain representable.
Consumers own date formatting and any unsigned legacy conversion.

The v7 generator uses RFC 9562 section 6.2 method 1 with the default uuid
1.20.0 counter layout. Its 41-bit seed leaves a carry bit and a separate
32-bit random suffix. The caller supplies time, entropy and synchronization.
The generator preserves ordering on clock rollback and rejects times beyond
the 48-bit field instead of silently truncating them.

For UUIDv5, Rust uuid 1.20.0 and RFC 9562 section 5.5 use the first 16
bytes of SHA-1 over the namespace and name. Ziran Crypto already hashes
scatter/gather input. Bytes only applies the version and variant fields,
keeping arbitrary binary names and nested namespaces allocation-free.

## File URI paths

Bytes `a923f0d` (BSD-3-Clause) provides a full percent decoder in `percent.h`.
Decoding first would allocate and turn `%2F` into a segment separator. The
POSIX `basename` interface in glibc 2.41 (LGPL-2.1-or-later) takes a writable,
NUL-terminated string and cannot return offsets into arbitrary byte spans.
Use independent C99 scans over the original bytes. Only drive detection and
NUL detection need to recognize escapes.
