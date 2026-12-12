#include "game_types.h"

static uint32_t g_rng_state = 0x19871218u; /* FF1 Japan NES release date! */

void rng_seed(uint32_t seed) {
    g_rng_state = (seed != 0u) ? seed : 0x19871218u;
}

uint32_t rng_u32(void) {
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

int rng_range(int min_val, int max_val) {
    if (max_val <= min_val) {
        return min_val;
    }
    uint32_t span = (uint32_t)(max_val - min_val) + 1u;
    return min_val + (int)(rng_u32() % span);
}
