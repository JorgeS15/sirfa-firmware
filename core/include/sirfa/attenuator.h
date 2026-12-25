/* HMC425A digital attenuators. A code counts steps of 0.5 dB: 0 to 63. */
#ifndef SIRFA_ATTENUATOR_H
#define SIRFA_ATTENUATOR_H

#include "sirfa/types.h"

#define ATT_CODE_MAX 63U
#define ATT_STEP_DB 0.5f

/* Level of the six control lines for a code. Line 1 (bit 0) is the 16 dB
 * section, line 6 (bit 5) the 0.5 dB one, and a low level inserts it. */
uint8_t att_code_to_lines(uint8_t code);

/* Moves a code by `delta_db`, rounded to the step and limited to the range.
 * `step_db` is 0.5 for TX and 1.0 for the two RX attenuators in series. */
uint8_t att_adjust(uint8_t code, float delta_db, float step_db);

#endif
