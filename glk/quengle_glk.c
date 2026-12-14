/*
 *   quengle: what spatterlight's tads layer takes from spatterlight beyond glk. remglk-rs has none of these
 *   extensions, so each answers "not available" and the layer takes its plain-glk way (see glk/README.md)
 */
#include <stddef.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/random.h>
#include "glk.h"
#include "randomness.h"

glui32 gli_determinism = 0;
int gli_sa_delays = 0;

/* the page seeds getentropy for runs that must repeat (test runs, a fixed seed setting) */
void set_erkyrath_random(uint32_t seed) { (void)seed; }

uint32_t erkyrath_random(void)
{
    uint32_t v = 0;
    getentropy(&v, sizeof(v));
    return v;
}
