/* Each function draws one page on an empty screen, from the state. */
#ifndef UI_PAGES_H
#define UI_PAGES_H

#include "state.h"

/* Bar at the top: title, state of the RF chain, and STOP while measuring. */
void draw_header(const char *title, bool back);

void draw_home(void);
void draw_register(void);
void draw_verify(void);
void draw_manual(void);
void draw_settings(void);

/* While measuring. update_running() changes only what moves. */
void draw_running(void);
void update_running(void);

void draw_result(void);

#endif
