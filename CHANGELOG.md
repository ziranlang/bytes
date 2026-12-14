# Changelog

## Unreleased

- Declare BSD-3-Clause in the package manifest and include the license in the package.

- Provide streaming UTF-8 text decoding and bounded encoding. Preserve the
  typed array prototype and shared storage of Buffer slices on both runners.

- Compile byte validation and hex and Base64URL codecs directly into portable ZX.
