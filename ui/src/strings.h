/* Texts of the screen, in English and Portuguese. */
#ifndef UI_STRINGS_H
#define UI_STRINGS_H

typedef enum { LANGUAGE_ENGLISH, LANGUAGE_PORTUGUESE } language_t;

typedef enum {
#define TEXT(id, english, portuguese) T_##id,
#include "strings.def"
#undef TEXT
    TEXT_COUNT
} text_t;

void strings_set_language(language_t language);

/* The text in the language in use. */
const char *tr(text_t text);

#endif
