/*
 * jhash.h — Jenkins hash function (from Linux kernel)
 *
 * lookup2.c, by Bob Jenkins, December 1996, Public Domain.
 * Modified for Linux kernel by David S. Miller.
 *
 * This version: self-contained, works on any C99 compiler.
 */
#ifndef _LITE_JHASH_H_
#define _LITE_JHASH_H_

#include <stdint.h>

#define __jhash_mix(a, b, c) \
{ \
  a -= b; a -= c; a ^= (c>>13); \
  b -= c; b -= a; b ^= (a<<8);  \
  c -= a; c -= b; c ^= (b>>13); \
  a -= b; a -= c; a ^= (c>>12); \
  b -= c; b -= a; b ^= (a<<16); \
  c -= a; c -= b; c ^= (b>>5);  \
  a -= b; a -= c; a ^= (c>>3);  \
  b -= c; b -= a; b ^= (a<<10); \
  c -= a; c -= b; c ^= (b>>15); \
}

#define JHASH_GOLDEN_RATIO  0x9e3779b9

/*
 * Hash an arbitrary sequence of bytes.
 * @key     - pointer to data
 * @length  - length of data in bytes
 * @initval - initial value (usually 0)
 */
static inline uint32_t jhash(const void *key, uint32_t length, uint32_t initval)
{
    uint32_t a, b, c, len;
    const uint8_t *k = (const uint8_t *)key;

    len = length;
    a = b = JHASH_GOLDEN_RATIO;
    c = initval;

    while (len >= 12) {
        a += (k[0] +((uint32_t)k[1]<<8) +((uint32_t)k[2]<<16) +((uint32_t)k[3]<<24));
        b += (k[4] +((uint32_t)k[5]<<8) +((uint32_t)k[6]<<16) +((uint32_t)k[7]<<24));
        c += (k[8] +((uint32_t)k[9]<<8) +((uint32_t)k[10]<<16)+((uint32_t)k[11]<<24));
        __jhash_mix(a,b,c);
        k += 12; len -= 12;
    }

    c += length;
    switch (len) {
    case 11: c += ((uint32_t)k[10]<<24); /* fallthrough */
    case 10: c += ((uint32_t)k[9]<<16);  /* fallthrough */
    case 9 : c += ((uint32_t)k[8]<<8);   /* fallthrough */
    case 8 : b += ((uint32_t)k[7]<<24);  /* fallthrough */
    case 7 : b += ((uint32_t)k[6]<<16);  /* fallthrough */
    case 6 : b += ((uint32_t)k[5]<<8);   /* fallthrough */
    case 5 : b += k[4];                  /* fallthrough */
    case 4 : a += ((uint32_t)k[3]<<24);  /* fallthrough */
    case 3 : a += ((uint32_t)k[2]<<16);  /* fallthrough */
    case 2 : a += ((uint32_t)k[1]<<8);   /* fallthrough */
    case 1 : a += k[0];
    };

    __jhash_mix(a,b,c);

    return c;
}

#endif /* _LITE_JHASH_H_ */
