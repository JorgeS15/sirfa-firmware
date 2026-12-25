/* Joins the screen of `ui`, the display and the touch panel. */
#ifndef SCREEN_H
#define SCREEN_H

/* After measure_init(). */
void screen_init(void);

/* Call it often from the main loop, without the measurement lock. */
void screen_poll(void);

#endif
