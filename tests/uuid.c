#include "../ziran_uuid.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  const char *forms[] = {"00112233445566778899aAbBcCdDeEfF",
                         "00112233-4455-6677-8899-aabbccddeeff",
                         "{00112233-4455-6677-8899-AABBCCDDEEFF}",
                         "urn:uuid:00112233-4455-6677-8899-aabbccddeeff"};
  uint8_t id[16], saved[16];
  char out[36];
  for (unsigned i = 0; i < 4; ++i) {
    size_t size = strlen(forms[i]);
    assert(zx_uuid_parse((const uint8_t *)forms[i], size, id));
    zx_uuid_format(id, out);
    assert(!memcmp(out, forms[1], 36));
    memcpy(saved, id, 16);
    for (size_t j = 0; j < size; ++j) {
      uint8_t bad[45];
      memcpy(bad, forms[i], size);
      bad[j] = 0;
      assert(!zx_uuid_parse(bad, size, id));
      assert(!memcmp(saved, id, 16));
    }
  }
  for (unsigned i = 0; i < 256; ++i) {
    memset(saved, i, 16);
    zx_uuid_v4(saved, out);
    assert(zx_uuid_parse((const uint8_t *)out, sizeof out, id));
    assert(id[6] == ((i & 15) | 64) && id[8] == ((i & 63) | 128));
    zx_uuid_set_v4(saved);
    assert(!memcmp(saved, id, 16));
  }
  const char *times[] = {"13814001-1dd2-11b2-8000-000000000000",
                         "1b21dd21-3814-6001-8000-000000000000",
                         "00000000-0001-7fff-8000-000000000000",
                         "13813fff-1dd2-11b2-8000-000000000000",
                         "ffffffff-ffff-7fff-8000-000000000000"};
  const int64_t expected[] = {1, 1, 10000, -1, 2814749767106550000LL};
  int64_t ticks = 0;
  assert(!zx_uuid_unix_ticks(id, &ticks) && ticks == 0);
  for (unsigned i = 0; i < 5; ++i) {
    assert(zx_uuid_parse((const uint8_t *)times[i], 36, id));
    assert(zx_uuid_unix_ticks(id, &ticks));
    assert(ticks == expected[i]);
  }
  puts("UUID vectors passed");
  return 0;
}
