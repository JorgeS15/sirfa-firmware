/* Screen of the reader, 800 x 480, drawn with LVGL. It only needs the reader of
 * `core`, so the same code runs on the board, on the PC and in the web simulator. */
#ifndef UI_H
#define UI_H

#include "sirfa/reader.h"

#define UI_WIDTH 800
#define UI_HEIGHT 480

/* After lv_init() and lv_display_create(). */
void ui_init(reader_t *reader);

/* Does what the user asked for and brings the screen up to date. Call it in the main
 * loop, before lv_timer_handler(). It uses the reader and its memory, so nothing else
 * may use them meanwhile. lv_timer_handler() does not use them. */
void ui_poll(void);

/* Each point of a measurement: call it from the on_point callback of the reader. */
void ui_take_point(uint32_t index, const sweep_point_t *point);

#endif
