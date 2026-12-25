/* Profiles and settings in the external flash. */
#ifndef STORAGE_H
#define STORAGE_H

#include "sirfa/settings.h"
#include "sirfa/store.h"

/* Fills in the interface of the core. Without a working flash or key it has no
 * slots, and the reader can still measure. */
void storage_init(sirfa_store_t *store);

/* The last saved settings, or the default ones. */
settings_t storage_load_settings(void);
bool storage_save_settings(const settings_t *settings);

#endif
