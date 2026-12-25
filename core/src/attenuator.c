#include "sirfa/attenuator.h"

#include <math.h>

uint8_t att_code_to_lines(uint8_t code)
{
    if (code > ATT_CODE_MAX) {
        code = ATT_CODE_MAX;
    }
    uint8_t lines = 0;
    for (unsigned bit = 0; bit < 6U; bit++) {
        if ((code & (1U << bit)) == 0U) {
            lines |= (uint8_t)(1U << (5U - bit));
        }
    }
    return lines;
}

uint8_t att_adjust(uint8_t code, float delta_db, float step_db)
{
    const float target = (float)code + roundf(delta_db / step_db);
    if (!(target > 0.0f)) {
        return 0;
    }
    return (target >= (float)ATT_CODE_MAX) ? (uint8_t)ATT_CODE_MAX : (uint8_t)target;
}
