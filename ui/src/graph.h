/* Response against frequency: magnitude in dB on Y and frequency on X. */
#ifndef UI_GRAPH_H
#define UI_GRAPH_H

#include "sirfa/profile.h"
#include "widgets.h"

typedef enum { CURVE_PROFILE, CURVE_MEASURED, CURVE_COUNT } curve_t;

/* There is one graph at a time. `with_profile` shows both curves and their names. */
void graph_create(lv_obj_t *parent, box_t box, const sirfa_range_t *range, uint32_t count,
                  bool with_profile);

/* Values in 0.01 dB, or PROFILE_NO_DATA. They are copied. */
void graph_set(curve_t curve, const int16_t *values);

/* Call it after graph_set(): fits the scale and draws again. */
void graph_refresh(void);

#endif
