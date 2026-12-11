# Bytes

`array` provides `validBytes` for arrays of integers from 0 through 255.
`hex` encodes bytes as lowercase hexadecimal and accepts either case when validating
or decoding. `base64url` encodes unpadded URL-safe Base64 and decodes only
canonical input within the requested byte limit.

The C implementation compiles directly into the importing application's ZX
image for both native and browser runners. `ziran_bytes.h` provides the
header-only C codec helpers used by other modules.
