/* Profile memory of the simulated reader. It is lost when the program ends. */
#ifndef SIM_STORE_H
#define SIM_STORE_H

#include "sirfa/store.h"

typedef struct {
    uint8_t data[STORE_SLOTS][4096];
    bool failing; /* writes fail */
} sim_store_t;

void sim_store_init(sim_store_t *s, sirfa_store_t *store);

#endif
