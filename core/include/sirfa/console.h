/* Serial commands from the PC. The protocol is in docs/protocol.md. */
#ifndef SIRFA_CONSOLE_H
#define SIRFA_CONSOLE_H

#include "sirfa/reader.h"

#define CONSOLE_PROTOCOL 1
#define CONSOLE_LINE_SIZE 128U

/* Sends one whole line, or returns false if there is no room for it now.
 * Without a PC connected, it must discard the line and return true. */
typedef bool (*console_write_fn)(void *user, const char *text, size_t length);

typedef struct {
    reader_t *reader;
    console_write_fn write;
    void *user;
    const char *version;
    bool simulated;

    char line[CONSOLE_LINE_SIZE];
    size_t length;
    bool too_long;

    char reply[512]; /* waits here while there is no room */
    size_t reply_length;

    reader_task_t task; /* task whose events are being sent */
    char done[144];     /* *DONE of that task, kept until it is sent */
    bool start_pending;
    bool done_pending;
    bool rf_known;
    rf_state_t rf;

    enum { LIST_NONE, LIST_PROFILES, LIST_DATA, LIST_END } listing;
    uint32_t list_index;
    profile_t chosen;  /* used by Verify */
    profile_t scratch; /* used by the lists */
} console_t;

/* Takes the on_point callback of the reader. */
void console_init(console_t *c, reader_t *reader, const char *version, bool simulated,
                  console_write_fn write, void *user);

/* True if console_receive() can take a character. While it is false, leave the
 * characters in the serial driver. */
bool console_can_receive(const console_t *c);
void console_receive(console_t *c, char character);

/* Runs the reader and sends the events. Call it in the main loop, in place of
 * reader_poll(). */
void console_poll(console_t *c);

#endif
