#include <assert.h>
#include <stdio.h>
#include "match_pacing.h"

int main(void)
{
    for (uint32_t ms = 7; ms <= 20; ms += 13) {
        MatchCadence c = {0};
        uint32_t t = UINT32_MAX - 5, limit = 60750 * ms;
        cadence_record(&c, t, limit);
        assert(!c.late && !c.worst && c.count == 1);
        cadence_record(&c, t += limit, limit);
        assert(!c.late && c.worst == limit);
        for (unsigned i = 1; i <= 100000; ++i) {
            cadence_record(&c, t += limit + (i % 2), limit);
            assert(c.late == (i + 1) / 2 && c.count == i + 2 && c.worst == limit + 1);
        }
    }
    puts("audio/video cadence boundary, start and 32-bit wrap checks passed");
}
