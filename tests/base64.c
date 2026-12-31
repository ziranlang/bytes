#include "../base64.h"
#include <assert.h>
#include <string.h>

int main(void) {
  uint8_t src[256], dst[256];
  char encoded[344];
  for (size_t n = 0; n < sizeof(src); n++) {
    src[n] = (uint8_t)n;
  }
  for (int url = 0; url <= 1; url++) {
    for (size_t n = 0; n <= sizeof(src); n++) {
      size_t count = zx_b64_encoded_size(n, url), written;
      assert(zx_b64_encode(src, n, url, encoded, count) == ZX_B64_OK);
      if (n) {
        assert(zx_b64_encode(src, n, url, encoded, count - 1) == ZX_B64_CAPACITY);
        memset(dst, 0, sizeof(dst));
        assert(zx_b64_decode((uint8_t *)encoded, count, url, dst, n - 1, &written) ==
               ZX_B64_CAPACITY);
        assert(dst[n - 1] == 0);
      }
      assert(zx_b64_decode((uint8_t *)encoded, count, url, dst, n, &written) ==
             ZX_B64_OK);
      assert(n == written && !memcmp(src, dst, n));
    }
  }
  size_t at;
  assert(zx_b64_encoded_size(SIZE_MAX, 0) == SIZE_MAX);
  assert(zx_b64_decode((const uint8_t *)"AA=A", 4, 0, dst, 3, &at) == ZX_B64_SYMBOL &&
         at == 2);
  assert(zx_b64_decode((const uint8_t *)"AB==", 4, 0, dst, 3, &at) ==
             ZX_B64_TRAILING_BITS &&
         at == 1);
  return 0;
}
