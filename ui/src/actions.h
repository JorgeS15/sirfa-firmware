/* What the user can ask for. A button only leaves a command in a queue, because LVGL
 * calls it while the measurement may be running. ui_poll() then carries it out. */
#ifndef UI_ACTIONS_H
#define UI_ACTIONS_H

#include "widgets.h"

typedef enum {
    ACTION_NONE,
    ACTION_GO,           /* page_t */
    ACTION_RF_ON,
    ACTION_RF_OFF,
    ACTION_STOP,
    ACTION_LANGUAGE,
    ACTION_TOGGLE,       /* setting_key_t */
    ACTION_EDIT_SETTING, /* setting_key_t */
    ACTION_SETTINGS_PAGE,
    ACTION_EDIT_NAME,
    ACTION_REGISTER,
    ACTION_SELECT,       /* row of the list, or -1 for all the tags */
    ACTION_LIST_PAGE,    /* 1 or -1 */
    ACTION_VERIFY,       /* the chosen profile, or all of them */
    ACTION_DELETE,
    ACTION_TAB,          /* 0 = tone, 1 = sweep */
    ACTION_OUTPUT,       /* sirfa_output_t */
    ACTION_EDIT_MANUAL,  /* manual_field_t */
    ACTION_MANUAL,
    ACTION_DIALOG_YES,
    ACTION_DIALOG_NO,
    ACTION_KEY,          /* button of the keypad or of the keyboard */
} action_t;

#define COMMAND(name, value) ((command_t){.action = ACTION_##name, .argument = (int16_t)(value)})

void actions_push(command_t command);
/* False if there is none. */
bool actions_pop(command_t *command);

#endif
