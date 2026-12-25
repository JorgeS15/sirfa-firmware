/* What the screen remembers. ui.c changes it and the pages show it. */
#ifndef UI_STATE_H
#define UI_STATE_H

#include "actions.h"
#include "sirfa/reader.h"

typedef enum {
    PAGE_HOME, PAGE_REGISTER, PAGE_VERIFY, PAGE_MANUAL, PAGE_SETTINGS,
    PAGE_RESULT /* of the last measurement */
} page_t;

/* Fields of Manual control: MHz, and ms for the dwell time. */
typedef enum { MANUAL_TONE, MANUAL_FROM, MANUAL_TO, MANUAL_STEP, MANUAL_DWELL, MANUAL_COUNT } manual_field_t;

#define LIST_ROWS 4

typedef struct {
    int slot;
    bool damaged;
    uint16_t points;
    char name[PROFILE_NAME_SIZE];
} list_row_t;

typedef struct {
    reader_t *reader;
    page_t page;

    /* Register tag */
    char name[PROFILE_NAME_SIZE];

    /* Verify tag */
    bool list_ready;     /* false until the memory was looked at once */
    uint32_t list_count; /* profiles in the memory */
    uint32_t list_first; /* position of the first row among the profiles */
    int row_count;
    list_row_t rows[LIST_ROWS];
    int chosen_slot;     /* -1 = all the tags */
    bool chosen_damaged;
    profile_t profile;   /* the chosen one, or the one that Identify found */

    /* Manual control */
    bool manual_sweep;
    sirfa_output_t output;
    double manual[SIRFA_OUT_COUNT][MANUAL_COUNT];

    bool settings_reader; /* second page of the settings */

    /* The measurement that is running, or the last one */
    reader_task_t task;
    double total_s; /* expected time */
    char best[PROFILE_NAME_SIZE];
    char second[PROFILE_NAME_SIZE];
    int16_t live_cdb[SIRFA_MAX_POINTS]; /* response of the current sweep */
} ui_state_t;

extern ui_state_t ui;

extern const char *const output_names[SIRFA_OUT_COUNT];

/* Range of Manual control. False if the fields do not make a valid one. */
bool manual_range(sirfa_range_t *range);

#endif
