#include "strings.h"

static const char *const texts[TEXT_COUNT][2] = {
#define TEXT(id, english, portuguese) {english, portuguese},
#include "strings.def"
#undef TEXT
};

static language_t language;

void strings_set_language(language_t new_language)
{
    language = new_language;
}

const char *tr(text_t text)
{
    return texts[text][language];
}
