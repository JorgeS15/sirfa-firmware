/* Windows over a page: a question, a keypad for numbers and a keyboard for names. */
#ifndef UI_DIALOGS_H
#define UI_DIALOGS_H

#include "widgets.h"

/* `no` can be NULL: a question with only one answer. The texts are copied. */
void dialog_ask(const char *title, const char *text, const char *no, const char *yes, bool bad,
                void (*accepted)(void));

/* `save` returns false if the number is not valid, and the keypad stays open. */
void dialog_keypad(const char *name, const char *unit, double value, const char *hint,
                   bool (*save)(double value));

void dialog_keyboard(const char *text, void (*save)(const char *text));

bool dialog_is_open(void);
void dialog_close(void);

/* The commands DIALOG_YES and KEY. */
void dialog_accept(void);
void dialog_key(int button);

/* Draws the open window, if there is one. */
void dialog_draw(void);

#endif
