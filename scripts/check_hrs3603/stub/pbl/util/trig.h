/* Host stand-in for PebbleOS pbl/util/trig.h: same angle and ratio quantisation. */
#pragma once
#include <math.h>
#include <stdint.h>
#define TRIG_MAX_RATIO 0xffff
#define TRIG_MAX_ANGLE 0x10000
static inline int32_t sin_lookup(int32_t a) {
  return (int32_t)lrintf(sinf((float)(a & 0xffff) * 6.2831853f / TRIG_MAX_ANGLE) * TRIG_MAX_RATIO);
}
static inline int32_t cos_lookup(int32_t a) { return sin_lookup(a + TRIG_MAX_ANGLE / 4); }
