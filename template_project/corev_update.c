#include "corev.h"
#include "scalar.h"
typedef void Dot(const int8_t *, const int8_t *, unsigned, unsigned, uint32_t *);
extern Dot staged4, pihw1u2;

/* MetaSchedule splits reductions. Each whole-dot result updates the existing tile. */
void corev_update(int8_t *a, int8_t *b, int32_t *c, int32_t outputs,
                  int64_t sa, int64_t row, int64_t sb, int64_t sc) {
    uint32_t delta[4] = {0};
    if (sa == 1 && sb == 1) {
        (outputs == 4 ? staged4 : pihw1u2)(a, b, 16, row, delta);
    } else {
        for (int i = 0; i < outputs; ++i)
            for (int k = 0; k < 16; ++k)
                delta[i] += (uint32_t)(a[k * sa] * b[i * row + k * sb]);
    }
    for (int i = 0; i < outputs; ++i)
        ((uint32_t *)c)[i * sc] += delta[i];
}
