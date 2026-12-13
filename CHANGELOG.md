# Changelog

## Unreleased

- Provide streaming UTF-8 text decoding and bounded encoding. Preserve the
  typed array prototype and shared storage of Buffer slices on both runners.

- Compile byte validation and hex and Base64URL codecs directly into portable ZX.
