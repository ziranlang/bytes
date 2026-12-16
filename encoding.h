#ifndef ZIRAN_BYTES_ENCODING_H
#define ZIRAN_BYTES_ENCODING_H

#include "utf8.h"

/* Decode a single-byte character set. Policy 0 reports the first invalid
 * ASCII byte, 1 replaces it and 2 omits it. Latin-1 maps every byte directly.
 * The caller owns API-specific errors and encoding-name aliases. */
static zx_value zx_bytes_decode_single(zx_value bytes, int ascii, int policy,
                                       double *invalid) {
  Text out = {zxv_array(), zxv_string(""), 0};
  *invalid = -1;
  for (double at = 0; at < zxv_length(bytes); at++) {
    unsigned value = (unsigned)byte_at(bytes, at);
    if (ascii && value > 127) {
      if (!policy) {
        *invalid = at;
        return zxv_undefined();
      }
      if (policy == 2) {
        continue;
      }
      value = 0xfffd;
    }
    append(&out, value);
  }
  return joined(&out);
}

#endif
