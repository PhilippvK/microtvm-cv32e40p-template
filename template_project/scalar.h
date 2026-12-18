#pragma once
#include <stdint.h>
#define SCALAR(tile) \
__attribute__((noinline)) void scalar##tile(const int8_t *a, const int8_t *w, unsigned k, \
                                            unsigned stride, uint32_t *out) { \
    uint32_t sum[tile] = {0}; \
    for (unsigned i=0; i<k; ++i) \
        for (unsigned c=0; c<tile; ++c) sum[c] += (uint32_t)(a[i]*w[c*stride+i]); \
    for (unsigned c=0; c<tile; ++c) out[c]=sum[c]; \
}
SCALAR(1)
SCALAR(4)
#undef SCALAR
