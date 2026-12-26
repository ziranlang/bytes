#ifndef ZIRAN_IEEE754_H
#define ZIRAN_IEEE754_H
#include <math.h>
#include <stdint.h>

/* Little-endian binary16, binary32 or binary64 (width 2, 4 or 8).
 * ZX scalar locals need not share the C host's byte representation. Compute
 * IEEE-754 fields explicitly. The leading byte holds the sign bit separately,
 * leaving each intermediate exactly representable even for binary64. */
static inline void ziran_pack_float(uint8_t *buf, double x, int width) {
  int mantissa = width == 8   ? 52
                 : width == 4 ? 23
                              : 10,
      bias = width == 8   ? 1023
             : width == 4 ? 127
                          : 15,
      maximum = bias * 2 + 1, exp = 0;
  double frac = 0, unit = (double)(UINT64_C(1) << mantissa);
  if (!isfinite(x)) {
    exp = maximum;
    if (isnan(x)) {
      frac = unit / 2;
    }
  } else if (x != 0) {
    double m = frexp(fabs(x), &exp);
    exp += bias - 1;
    if (exp <= 0) {
      frac = nearbyint(ldexp(fabs(x), mantissa + bias - 1));
      exp = 0;
    } else {
      frac = nearbyint((m * 2 - 1) * unit);
    }
    if (frac == unit) {
      exp++;
      frac = 0;
    }
    if (exp >= maximum) {
      exp = maximum;
      frac = 0;
    }
  }
  uint64_t bits = (uint64_t)frac;
  for (int i = 0; i < width - 2; i++) {
    buf[i] = (uint8_t)bits;
    bits >>= 8;
  }
  unsigned high = (unsigned)bits | ((unsigned)exp << (mantissa - 8 * (width - 2)));
  buf[width - 2] = (uint8_t)(high & 255u);
  buf[width - 1] = (uint8_t)((high >> 8) | (signbit(x) ? 128u : 0u));
}

static inline double ziran_unpack_float(const uint8_t *buf, int width) {
  int mantissa = width == 8   ? 52
                 : width == 4 ? 23
                              : 10,
      bias = width == 8   ? 1023
             : width == 4 ? 127
                          : 15,
      shift = mantissa - 8 * (width - 2);
  unsigned high = ((unsigned)(buf[width - 1] & 127) << 8) | buf[width - 2];
  int exp = (int)(high >> shift);
  double frac = high & ((1u << shift) - 1);
  for (int i = width - 3; i >= 0; i--) {
    frac = frac * 256 + buf[i];
  }
  double v = exp == bias * 2 + 1
                 ? (frac ? NAN : INFINITY)
                 : ldexp(frac + (exp ? (double)(UINT64_C(1) << mantissa) : 0.0),
                         (exp ? exp : 1) - bias - mantissa);
  return buf[width - 1] & 128 ? -v : v;
}

static inline void ziran_pack_float_ordered(uint8_t *dst, double value, int width,
                                            int big) {
  ziran_pack_float(dst, value, width);
  if (big) {
    for (int i = 0; i < width / 2; i++) {
      uint8_t tmp = dst[i];
      dst[i] = dst[width - 1 - i];
      dst[width - 1 - i] = tmp;
    }
  }
}

static inline double ziran_unpack_float_ordered(const uint8_t *src, int width,
                                                int big) {
  if (!big) {
    return ziran_unpack_float(src, width);
  }
  uint8_t bytes[8];
  for (int i = 0; i < width; i++) {
    bytes[i] = src[width - 1 - i];
  }
  return ziran_unpack_float(bytes, width);
}
#endif
