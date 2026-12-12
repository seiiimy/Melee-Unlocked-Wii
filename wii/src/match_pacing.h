/* Online diagnostics only. One producer per counter on the Wii CPU.
 * No allocations, logging, floating point or locks in either callback.
 * The Wii time base is 60.75 MHz. Delta arithmetic wraps at 32 bits. */
#ifndef MELEE_WII_MATCH_PACING_H
#define MELEE_WII_MATCH_PACING_H
#include <stdint.h>
typedef struct {
    uint32_t count, last, late, worst;
} MatchCadence;

static inline void cadence_record(volatile MatchCadence* c, uint32_t now, uint32_t threshold)
{
    uint32_t elapsed = now - c->last;
    if (c->count) {
        if (elapsed > threshold)
            c->late++;
        if (elapsed > c->worst)
            c->worst = elapsed;
    }
    c->last = now;
    c->count++;
}

extern volatile int melee_pacing_active;
extern volatile MatchCadence melee_audio_cadence;
static inline void cadence_sample(volatile MatchCadence* c, uint32_t threshold_ms)
{
    if (melee_pacing_active) {
        uint32_t tick;
        __asm__ volatile("mftb %0" : "=r"(tick));
        cadence_record(c, tick, 60750u * threshold_ms);
    }
}
#endif
