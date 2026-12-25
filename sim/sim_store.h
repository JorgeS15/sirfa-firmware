/* Profile memory of the simulated reader. It is lost when the program ends. */
#ifndef SIM_STORE_H
#define SIM_STORE_H

#include "sirfa/store.h"

/* The MX25LM51245G has 16384 sectors of 4 kB. The last 384 (1.5 MB) stay free for
 * settings, calibration and images. */
#define SIM_STORE_SLOTS 16000U

typedef struct {
    uint8_t *sector[SIM_STORE_SLOTS]; /* NULL = erased */
    uint8_t key[32];
    uint64_t random_state;
    bool failing; /* writes fail */
} sim_store_t;

void sim_store_init(sim_store_t *s, sirfa_store_t *store);
void sim_store_free(sim_store_t *s);

#endif
