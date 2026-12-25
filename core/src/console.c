/* The STM32 needs the full newlib: newlib-nano prints neither float nor 64-bit
 * numbers. */
#include "sirfa/console.h"

#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The Arm toolchain of Ubuntu 24.04 leaves this one out of <inttypes.h>. */
#ifndef PRIu64
#define PRIu64 "llu"
#endif

static const char *const output_names[SIRFA_OUT_COUNT] = {"TX", "RF8", "RF16", "RF32"};
static const char *const rf_names[] = {"off", "powering", "ready", "emitting", "fault"};
static const char *const fault_names[] = {"none", "supply", "rail", "lock"};
static const char *const rail_names[SIRFA_RAIL_COUNT] = {
    "buck", "boost", "ldo1", "ldo2", "ldo3", "ldo4", "ldo5", "ldo6", "cpi",
};
static const char *const task_names[] = {"none", "register", "verify", "tone", "sweep", "identify"};
static const char *const result_names[] = {
    "none", "done", "pass", "fail", "no_data", "stopped", "rf_fault", "lock_lost",
    "not_saved", "ambiguous", "no_profiles",
};

/* ---- Output ---- */

static size_t format(char *text, size_t size, const char *pattern, va_list args)
{
    int length = vsnprintf(text, size - 1U, pattern, args);
    if (length < 0) {
        length = 0;
    }
    if ((size_t)length > size - 2U) {
        length = (int)(size - 2U);
    }
    text[length] = '\n';
    text[length + 1] = '\0';
    return (size_t)length + 1U;
}

__attribute__((format(printf, 2, 3))) static bool event(console_t *c, const char *pattern, ...)
{
    char text[160];
    va_list args;
    va_start(args, pattern);
    const size_t length = format(text, sizeof text, pattern, args);
    va_end(args);
    return c->write(c->user, text, length);
}

static void flush_reply(console_t *c)
{
    if (c->reply_length != 0U && c->write(c->user, c->reply, c->reply_length)) {
        c->reply_length = 0;
    }
}

__attribute__((format(printf, 2, 3))) static void reply(console_t *c, const char *pattern, ...)
{
    va_list args;
    va_start(args, pattern);
    c->reply_length = format(c->reply, sizeof c->reply, pattern, args);
    va_end(args);
    flush_reply(c);
}

static void reply_status(console_t *c, sirfa_status_t status)
{
    static const char *const text[] = {"OK", "ERR arg", "ERR state", "ERR data"};
    reply(c, "%s", text[status]);
}

/* ---- Input ---- */

/* Next word of the line, or an empty one at the end. */
static char *next_word(char **rest)
{
    char *word = *rest + strspn(*rest, " ");
    char *end = word + strcspn(word, " ");
    if (*end != '\0') {
        *end++ = '\0';
    }
    *rest = end;
    return word;
}

static bool at_end(const char *rest)
{
    return rest[strspn(rest, " ")] == '\0';
}

static bool parse_number(const char *word, uint64_t *value)
{
    uint64_t result = 0;
    if (*word == '\0') {
        return false;
    }
    for (; *word != '\0'; word++) {
        if (*word < '0' || *word > '9') {
            return false;
        }
        const uint64_t digit = (uint64_t)(*word - '0');
        if (result > (UINT64_MAX - digit) / 10U) {
            return false;
        }
        result = result * 10U + digit;
    }
    *value = result;
    return true;
}

static bool parse_real(const char *word, float *value)
{
    char *end = NULL;
    *value = strtof(word, &end);
    return end != word && *end == '\0' && isfinite(*value);
}

static bool parse_output(const char *word, sirfa_output_t *output)
{
    for (int i = 0; i < SIRFA_OUT_COUNT; i++) {
        if (strcmp(word, output_names[i]) == 0) {
            *output = (sirfa_output_t)i;
            return true;
        }
    }
    return false;
}

/* Only argument of the command: a slot number. */
static bool parse_slot(char *rest, uint32_t *slot)
{
    uint64_t value = 0;
    if (!parse_number(next_word(&rest), &value) || !at_end(rest) || value > UINT32_MAX) {
        return false;
    }
    *slot = (uint32_t)value;
    return true;
}

/* ---- Settings ---- */

static void reply_settings(console_t *c)
{
    const settings_t *s = &c->reader->settings;
    reply(c,
          "OK start_hz=%" PRIu64 " stop_hz=%" PRIu64 " step_hz=%" PRIu64
          " register_samples=%u register_sweeps=%u verify_threshold=%.4f verify_samples=%u verify_sweeps=%u min_usable_pct=%u tx_target_dbm=%.2f"
          " rx_target_dbm=%.2f rf_idle_minutes=%u brightness_pct=%u tx_agc=%d tx_att_db=%.1f"
          " rx_agc=%d rx_att_db=%.1f language=%u identify_margin=%.4f privacy=%d",
          s->register_range.start_hz, s->register_range.stop_hz, s->register_range.step_hz,
          s->register_samples, s->register_sweeps, (double)s->verify_threshold, s->verify_samples,
          s->verify_sweeps, s->min_usable_pct,
          (double)s->tx_target_dbm, (double)s->rx_target_dbm, s->rf_idle_minutes,
          s->brightness_pct, s->tx_agc ? 1 : 0, (double)s->tx_att_db, s->rx_agc ? 1 : 0,
          (double)s->rx_att_db, s->language, (double)s->identify_margin, s->privacy ? 1 : 0);
}

/* Takes pairs, because changing the range may need more than one key at once. */
static void command_set(console_t *c, char *rest)
{
    settings_t s = c->reader->settings;
    if (at_end(rest)) {
        reply(c, "ERR arg");
        return;
    }
    while (!at_end(rest)) {
        const char *key = next_word(&rest);
        const char *word = next_word(&rest);
        float real = 0.0f;
        uint64_t number = 0;
        if (!parse_real(word, &real)) {
            reply(c, "ERR arg");
            return;
        }
        if (strcmp(key, "verify_threshold") == 0) {
            s.verify_threshold = real;
            continue;
        }
        if (strcmp(key, "tx_target_dbm") == 0) {
            s.tx_target_dbm = real;
            continue;
        }
        if (strcmp(key, "rx_target_dbm") == 0) {
            s.rx_target_dbm = real;
            continue;
        }
        if (strcmp(key, "tx_att_db") == 0) {
            s.tx_att_db = real;
            continue;
        }
        if (strcmp(key, "identify_margin") == 0) {
            s.identify_margin = real;
            continue;
        }
        if (strcmp(key, "rx_att_db") == 0) {
            s.rx_att_db = real;
            continue;
        }
        if (!parse_number(word, &number)) {
            reply(c, "ERR arg");
            return;
        }
        bool *const flag = (strcmp(key, "tx_agc") == 0)    ? &s.tx_agc
                           : (strcmp(key, "rx_agc") == 0)  ? &s.rx_agc
                           : (strcmp(key, "privacy") == 0) ? &s.privacy
                                                           : NULL;
        if (flag != NULL) {
            if (number > 1U) {
                reply(c, "ERR arg");
                return;
            }
            *flag = number == 1U;
            continue;
        }
        /* The narrow fields must not wrap around into a valid value. */
        const uint16_t narrow = (number > UINT16_MAX) ? UINT16_MAX : (uint16_t)number;
        const uint8_t byte = (number > UINT8_MAX) ? UINT8_MAX : (uint8_t)number;
        if (strcmp(key, "start_hz") == 0) {
            s.register_range.start_hz = number;
        } else if (strcmp(key, "stop_hz") == 0) {
            s.register_range.stop_hz = number;
        } else if (strcmp(key, "step_hz") == 0) {
            s.register_range.step_hz = number;
        } else if (strcmp(key, "register_samples") == 0) {
            s.register_samples = narrow;
        } else if (strcmp(key, "register_sweeps") == 0) {
            s.register_sweeps = byte;
        } else if (strcmp(key, "verify_sweeps") == 0) {
            s.verify_sweeps = byte;
        } else if (strcmp(key, "min_usable_pct") == 0) {
            s.min_usable_pct = byte;
        } else if (strcmp(key, "verify_samples") == 0) {
            s.verify_samples = narrow;
        } else if (strcmp(key, "rf_idle_minutes") == 0) {
            s.rf_idle_minutes = narrow;
        } else if (strcmp(key, "language") == 0) {
            s.language = byte;
        } else if (strcmp(key, "brightness_pct") == 0) {
            s.brightness_pct = byte;
        } else {
            reply(c, "ERR arg");
            return;
        }
    }
    reply_status(c, reader_apply_settings(c->reader, &s));
}

/* ---- Commands ---- */

/* Also finds the tasks that were started on the screen. */
static void follow_task(console_t *c)
{
    if (c->task == TASK_NONE && c->reader->task != TASK_NONE) {
        c->task = c->reader->task;
        c->start_pending = true;
    }
}

/* If the measurement was accepted, *START follows the reply. */
static void reply_start(console_t *c, sirfa_status_t status)
{
    follow_task(c);
    reply_status(c, status);
}

static void command_rf(console_t *c, char *rest)
{
    const char *word = next_word(&rest);
    if (!at_end(rest)) {
        reply(c, "ERR arg");
    } else if (strcmp(word, "ON") == 0) {
        reply_status(c, reader_rf_on(c->reader));
    } else if (strcmp(word, "OFF") == 0) {
        reader_rf_off(c->reader);
        reply(c, "OK");
    } else if (strcmp(word, "CONFIRM") == 0) {
        rf_chain_confirm_fault(&c->reader->chain);
        reply(c, "OK");
    } else {
        reply(c, "ERR arg");
    }
}

static void command_verify(console_t *c, char *rest)
{
    uint32_t slot = 0;
    if (!parse_slot(rest, &slot)) {
        reply(c, "ERR arg");
    } else if (c->reader->task != TASK_NONE) {
        reply(c, "ERR state"); /* `chosen` is in use */
    } else if (store_load(c->reader->store, slot, &c->chosen) != SIRFA_OK) {
        reply(c, "ERR data");
    } else {
        reply_start(c, reader_verify(c->reader, &c->chosen));
    }
}

static void command_tone(console_t *c, char *rest)
{
    sirfa_output_t output = SIRFA_OUT_TX;
    uint64_t freq = 0;
    if (!parse_output(next_word(&rest), &output) || !parse_number(next_word(&rest), &freq) ||
        !at_end(rest)) {
        reply(c, "ERR arg");
        return;
    }
    reply_start(c, reader_tone(c->reader, output, freq));
}

static void command_sweep(console_t *c, char *rest)
{
    sirfa_output_t output = SIRFA_OUT_TX;
    sirfa_range_t range = {0, 0, 0};
    uint64_t dwell = 0;
    if (!parse_output(next_word(&rest), &output) ||
        !parse_number(next_word(&rest), &range.start_hz) ||
        !parse_number(next_word(&rest), &range.stop_hz) ||
        !parse_number(next_word(&rest), &range.step_hz) ||
        !parse_number(next_word(&rest), &dwell) || !at_end(rest)) {
        reply(c, "ERR arg");
    } else if (dwell > 10000000U) {
        reply(c, "ERR arg");
    } else {
        reply_start(c, reader_sweep(c->reader, output, &range, (uint32_t)dwell));
    }
}

static void command_profile(console_t *c, char *rest)
{
    uint32_t slot = 0;
    if (!parse_slot(rest, &slot)) {
        reply(c, "ERR arg");
    } else if (c->listing != LIST_NONE || c->reader->task != TASK_NONE) {
        reply(c, "ERR state");
    } else if (store_load(c->reader->store, slot, &c->scratch) != SIRFA_OK) {
        reply(c, "ERR data");
    } else {
        c->listing = LIST_DATA;
        c->list_index = 0;
        reply(c, "OK slot=%" PRIu32 " points=%u start_hz=%" PRIu64 " step_hz=%" PRIu64
              " sweeps=%u",
              slot, c->scratch.count, c->scratch.range.start_hz, c->scratch.range.step_hz,
              c->scratch.sweeps);
    }
}

static void command_delete(console_t *c, char *rest)
{
    uint32_t slot = 0;
    if (!parse_slot(rest, &slot)) {
        reply(c, "ERR arg");
    } else if (c->listing != LIST_NONE || c->reader->task != TASK_NONE) {
        reply(c, "ERR state");
    } else if (store_delete(c->reader->store, slot) != SIRFA_OK) {
        reply(c, "ERR data");
    } else {
        reply(c, "OK");
    }
}

static void command_hello(console_t *c)
{
    char id[2U * PROFILE_READER_SIZE + 1U];
    for (size_t i = 0; i < PROFILE_READER_SIZE; i++) {
        snprintf(id + 2U * i, 3, "%02x", c->reader->id[i]);
    }
    reply(c, "OK protocol=%d firmware=%s reader=%s simulated=%d point_us=%u sample_ns=%" PRIu32,
          CONSOLE_PROTOCOL, c->version, id, c->simulated ? 1 : 0, SWEEP_POINT_US,
          c->reader->sweep.hal->sample_ns);
}

static const char *fault_rail(const rf_chain_t *chain)
{
    return chain->fault == RF_FAULT_RAIL ? rail_names[chain->fault_rail] : "none";
}

static void command_status(console_t *c)
{
    const reader_t *r = c->reader;
    reply(c, "OK rf=%s fault=%s rail=%s task=%s result=%s points=%" PRIu32 " total=%" PRIu32
          " sweep=%u sweeps=%u",
          rf_names[r->chain.state], fault_names[r->chain.fault], fault_rail(&r->chain),
          task_names[r->task], result_names[r->result], r->points_done, r->sweep.count, r->sweep_number,
          r->sweeps);
}

static void run_line(console_t *c)
{
    char *rest = c->line;
    const char *command = next_word(&rest);
    if (*command == '\0') {
        return; /* empty line */
    }
    rf_chain_activity(&c->reader->chain);

    if (strcmp(command, "RF") == 0) {
        command_rf(c, rest);
    } else if (strcmp(command, "REGISTER") == 0) {
        reply_start(c, reader_register(c->reader, rest));
    } else if (strcmp(command, "VERIFY") == 0) {
        command_verify(c, rest);
    } else if (strcmp(command, "TONE") == 0) {
        command_tone(c, rest);
    } else if (strcmp(command, "SWEEP") == 0) {
        command_sweep(c, rest);
    } else if (strcmp(command, "PROFILE") == 0) {
        command_profile(c, rest);
    } else if (strcmp(command, "DELETE") == 0) {
        command_delete(c, rest);
    } else if (strcmp(command, "SET") == 0) {
        command_set(c, rest);
    } else if (strcmp(command, "HELLO") == 0) {
        c->rf_known = false; /* the PC has just connected: tell it the RF state */
        command_hello(c);
    } else if (strcmp(command, "STATUS") == 0) {
        command_status(c);
    } else if (strcmp(command, "STOP") == 0) {
        reader_stop(c->reader);
        c->listing = (c->listing == LIST_NONE) ? LIST_NONE : LIST_END;
        reply(c, "OK");
    } else if (strcmp(command, "IDENTIFY") == 0) {
        reply_start(c, reader_identify(c->reader));
    } else if (strcmp(command, "GET") == 0) {
        reply_settings(c);
    } else if (strcmp(command, "PROFILES") == 0) {
        if (c->listing != LIST_NONE || c->reader->task != TASK_NONE) {
            reply(c, "ERR state");
        } else {
            c->listing = LIST_PROFILES;
            c->list_index = 0;
            reply(c, "OK slots=%" PRIu32, c->reader->store->slots);
        }
    } else {
        reply(c, "ERR unknown");
    }
}

bool console_can_receive(const console_t *c)
{
    /* One command at a time: the last one must have its reply and its events. */
    return c->reply_length == 0U && !c->start_pending && !c->done_pending;
}

void console_receive(console_t *c, char character)
{
    if (character == '\r') {
        return;
    }
    if (character != '\n') {
        if (c->length < CONSOLE_LINE_SIZE - 1U) {
            c->line[c->length++] = character;
        } else {
            c->too_long = true;
        }
        return;
    }
    c->line[c->length] = '\0';
    const bool complete = !c->too_long && strlen(c->line) == c->length;
    c->length = 0;
    c->too_long = false;
    if (complete) {
        run_line(c);
    } else {
        reply(c, "ERR arg");
    }
}

/* ---- Events ---- */

static void send_point(void *user, uint32_t index, const sweep_point_t *p)
{
    console_t *c = user;
    /* If there is no room the point is lost, and the PC sees it in the index. */
    if ((p->flags & POINT_VALID) == 0U || c->reader->sweep.cfg.output != SIRFA_OUT_TX) {
        (void)event(c, "*POINT %" PRIu32 " %" PRIu64 " nan nan nan nan %u %u", index, p->freq_hz,
                    p->flags, c->reader->sweep_number);
    } else {
        (void)event(c, "*POINT %" PRIu32 " %" PRIu64 " %.2f %.2f %.2f %.2f %u %u", index, p->freq_hz,
                    (double)p->tx_dbm, (double)p->reflected_dbm, (double)p->rx_dbm,
                    (double)p->response_db, p->flags,
                    c->reader->sweep_number);
    }
}

/* Written when the task ends, because the next one changes the results. */
static void prepare_done(console_t *c)
{
    const reader_t *r = c->reader;
    char extra[112] = "";
    if (c->task == TASK_REGISTER && r->result == RESULT_DONE) {
        snprintf(extra, sizeof extra, " slot=%d", r->saved_slot);
    } else if (c->task == TASK_VERIFY &&
               (r->result == RESULT_PASS || r->result == RESULT_FAIL)) {
        snprintf(extra, sizeof extra, " ncc=%.4f compared=%u", (double)r->score,
                 (unsigned)r->compared);
    } else if (c->task == TASK_IDENTIFY && (r->result == RESULT_PASS || r->result == RESULT_FAIL ||
                                            r->result == RESULT_AMBIGUOUS)) {
        snprintf(extra, sizeof extra,
                 " slot=%d ncc=%.4f second_slot=%d second_ncc=%.4f compared=%" PRIu32
                 " skipped=%" PRIu32,
                 r->best_slot, (double)r->score, r->second_slot, (double)r->second_score,
                 r->profiles, r->skipped);
    }
    snprintf(c->done, sizeof c->done, "%s %s%s", task_names[c->task], result_names[r->result],
             extra);
    c->done_pending = true;
}

/* The free slots are quick to check: this many in each call. */
#define SLOTS_PER_POLL 64U

static void send_profile(console_t *c)
{
    sirfa_store_t *store = c->reader->store;
    const profile_t *p = &c->scratch;
    for (uint32_t i = 0; i < SLOTS_PER_POLL && c->list_index < store->slots; i++) {
        if (store_used(store, c->list_index)) {
            break;
        }
        c->list_index++;
    }
    const uint32_t slot = c->list_index;
    if (slot >= store->slots) {
        c->listing = LIST_END;
        return;
    }
    if (!store_used(store, slot)) {
        return;
    }
    /* One profile in each call, so that the main loop keeps running. If there is
     * no room, it tries the same slot again. */
    bool sent = false;
    if (store_load(store, slot, &c->scratch) == SIRFA_OK) {
        const char *origin = reader_profile_is_foreign(c->reader, p) ? "other" : "this";
        sent = event(c, "*PROFILE %" PRIu32 " %u %" PRIu64 " %" PRIu64 " %s %s", slot, p->count,
                     p->range.start_hz, p->range.step_hz, origin, p->name);
    } else {
        sent = event(c, "*DAMAGED %" PRIu32, slot);
    }
    c->list_index += sent ? 1U : 0U;
}

static void send_data(console_t *c)
{
    const uint32_t i = c->list_index;
    const profile_t *p = &c->scratch;
    if (i >= p->count) {
        c->listing = LIST_END;
        return;
    }
    const uint64_t freq = p->range.start_hz + i * p->range.step_hz;
    const bool sent =
        (p->response_cdb[i] == PROFILE_NO_DATA)
            ? event(c, "*DATA %" PRIu32 " %" PRIu64 " nan", i, freq)
            : event(c, "*DATA %" PRIu32 " %" PRIu64 " %.2f", i, freq, p->response_cdb[i] / 100.0);
    c->list_index += sent ? 1U : 0U;
}

static void send_rf(console_t *c)
{
    const rf_chain_t *chain = &c->reader->chain;
    if ((!c->rf_known || c->rf != chain->state) &&
        event(c, "*RF %s %s %s", rf_names[chain->state], fault_names[chain->fault],
              fault_rail(chain))) {
        c->rf = chain->state;
        c->rf_known = true;
    }
}

void console_init(console_t *c, reader_t *reader, const char *version, bool simulated,
                  console_write_fn write, void *user)
{
    memset(c, 0, sizeof *c);
    c->reader = reader;
    c->version = version;
    c->simulated = simulated;
    c->write = write;
    c->user = user;
    reader->on_point = send_point;
    reader->on_point_user = c;
}

void console_poll(console_t *c)
{
    flush_reply(c);
    follow_task(c);
    if (c->start_pending && c->reply_length == 0U) {
        const sweep_config_t *cfg = &c->reader->sweep.cfg;
        c->start_pending = !event(c, "*START %s %" PRIu32 " %" PRIu64 " %" PRIu64 " %s %u",
                                  task_names[c->task], c->reader->sweep.count,
                                  cfg->range.start_hz, cfg->range.step_hz,
                                  output_names[cfg->output], c->reader->sweeps);
    }

    (void)reader_poll(c->reader);

    /* The task may also have ended by STOP, RF OFF or on the screen. */
    if (c->reader->task == TASK_NONE && c->task != TASK_NONE && !c->done_pending) {
        prepare_done(c);
    }
    if (c->done_pending && !c->start_pending && event(c, "*DONE %s", c->done)) {
        c->done_pending = false;
        c->task = TASK_NONE;
    }
    send_rf(c);

    if (c->reply_length != 0U) {
        return;
    }
    if (c->listing == LIST_PROFILES) {
        send_profile(c);
    } else if (c->listing == LIST_DATA) {
        send_data(c);
    } else if (c->listing == LIST_END && event(c, "*END")) {
        c->listing = LIST_NONE;
    }
}
