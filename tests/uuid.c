#include "../ziran_uuid.h"
#include <assert.h>
#include <stdio.h>

static void ordered_ids(void) {
  uint64_t state[2] = {0, 0};
  uint8_t entropy[10] = {0};
  uint8_t id[16], previous[16];
  char text[36];
  assert(zx_uuid_v7(state, 0, entropy, previous));
  zx_uuid_format(previous, text);
  assert(!memcmp(text, "00000000-0000-7000-8000-000000000000", 36));
  memset(entropy, 255, sizeof entropy);
  assert(zx_uuid_v7(state, 0x0123456789abULL, entropy, previous));
  zx_uuid_format(previous, text);
  assert(!memcmp(text, "01234567-89ab-77ff-bfff-ffffffffffff", 36));
  memset(entropy, 0, sizeof entropy);
  assert(zx_uuid_v7(state, 1, entropy, id));
  zx_uuid_format(id, text);
  assert(!memcmp(text, "01234567-89ab-7800-8000-000000000000", 36));
  assert(memcmp(previous, id, 16) < 0);
  state[1] = (1ULL << 42) - 1;
  assert(zx_uuid_v7(state, 1, entropy, id));
  zx_uuid_format(id, text);
  assert(!memcmp(text, "01234567-89ac-7000-8000-000000000000", 36));
  assert(zx_uuid_v7(state, (1ULL << 48) - 1, entropy, previous));
  state[1] = (1ULL << 42) - 1;
  memcpy(id, previous, 16);
  assert(!zx_uuid_v7(state, 1, entropy, id));
  assert(!zx_uuid_v7(state, 1ULL << 48, entropy, id));
  assert(state[0] == (1ULL << 48) && state[1] == (1ULL << 42) - 1);
  assert(!memcmp(previous, id, 16));
}

int main(void) {
  ordered_ids();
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
    uint8_t digest[20];
    memset(digest, i, sizeof digest);
    zx_uuid_v5_from_sha1(digest, id);
    for (unsigned j = 0; j < 16; ++j) {
      assert(id[j] == (j == 6 ? (i & 15) | 80 : j == 8 ? (i & 63) | 128 : i));
    }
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
