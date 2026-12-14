/* quengle: spatterlight's shared rng (terps/common_utils/randomness.c), here from the page's random numbers */
#ifndef QUENGLE_RANDOMNESS_H
#define QUENGLE_RANDOMNESS_H
#include <stdint.h>
void set_erkyrath_random(uint32_t seed);
uint32_t erkyrath_random(void);
#endif
