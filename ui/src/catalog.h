/* Which slots of the memory have a profile. */
#ifndef UI_CATALOG_H
#define UI_CATALOG_H

#include "sirfa/store.h"

/* Looks at some slots each time, and starts again when the memory changes. The first
 * look at 16000 slots is spread over many calls. True while it is complete. */
bool catalog_poll(sirfa_store_t *store);

uint32_t catalog_count(void);
/* Slot of the profile number `n`, or -1. */
int catalog_slot(uint32_t n);
/* Slot that the next profile will take, or -1 if the memory is full. */
int catalog_next_free(void);

#endif
