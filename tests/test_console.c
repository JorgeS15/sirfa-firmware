/* The serial protocol, as the PC sees it. */
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "sim_reader.h"
#include "sim_store.h"
#include "sirfa/console.h"

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;
static console_t console;
static const uint8_t reader_id[PROFILE_READER_SIZE] = {0xAB, 0x01};

static char out[400000];
static size_t out_length;
static bool room;
static unsigned refuse_every; /* refuses one line in each N */
static unsigned lines;

static bool take(void *user, const char *text, size_t length)
{
    (void)user;
    lines++;
    if (!room || (refuse_every != 0U && lines % refuse_every == 0U) ||
        out_length + length >= sizeof out) {
        return false;
    }
    memcpy(out + out_length, text, length);
    out_length += length;
    out[out_length] = '\0';
    return true;
}

static void clear(void)
{
    out_length = 0;
    out[0] = '\0';
}

static void start(void)
{
    const settings_t settings = settings_default();
    sim_init(&sim, &hal);
    sim_store_free(&memory);
    sim_store_init(&memory, &store);
    reader_init(&reader, &hal, &store, &settings, reader_id);
    console_init(&console, &reader, "0.0.0", true, take, NULL);
    room = true;
    refuse_every = 0;
    clear();
}

static void send(const char *command)
{
    for (long i = 0; i < 10000000L && !console_can_receive(&console); i++) {
        console_poll(&console);
    }
    clear();
    for (; *command != '\0'; command++) {
        console_receive(&console, *command);
    }
    console_receive(&console, '\n');
}

static bool wait_for(const char *text)
{
    for (long i = 0; i < 10000000L; i++) {
        if (strstr(out, text) != NULL) {
            return true;
        }
        console_poll(&console);
    }
    printf("never came: %s\n", text);
    return false;
}

static bool answers(const char *command, const char *expected)
{
    send(command);
    const bool same = strncmp(out, expected, strlen(expected)) == 0;
    if (!same) {
        printf("%s answered %s", command, out);
    }
    return same;
}

static unsigned count(const char *text)
{
    unsigned n = 0;
    for (const char *p = out; (p = strstr(p, text)) != NULL; p++) {
        n++;
    }
    return n;
}

static void rf_on(void)
{
    CHECK(answers("RF ON", "OK\n"));
    CHECK(wait_for("*RF ready none none\n"));
}

static void test_simple_commands(void)
{
    start();
    CHECK(answers("HELLO", "OK protocol=1 firmware=0.0.0 reader=ab0100000000000000000000 "
                           "simulated=1 point_us=3275 sample_ns=1000\n"));
    CHECK(wait_for("*RF off none none\n"));
    CHECK(answers("STATUS",
                  "OK rf=off fault=none rail=none task=none result=none points=0 total=0 sweep=0 sweeps=0\n"));
    CHECK(answers("HELLO\r", "OK "));
    CHECK(answers("hello", "ERR unknown\n"));
    CHECK(answers("TONE", "ERR arg\n"));
    CHECK(answers("TONE TX 5e9", "ERR arg\n"));
    CHECK(answers("TONE TX -5000000000", "ERR arg\n"));
    CHECK(answers("TONE TX 18446744073709551616", "ERR arg\n"));
    CHECK(answers("TONE TX 5000000000 1", "ERR arg\n"));
    CHECK(answers("TONE TX 5000000000", "ERR state\n"));
    CHECK(answers("SWEEP TX 4000000000 8000000000 10000000", "ERR arg\n"));
    CHECK(answers("VERIFY 0", "ERR data\n"));
    CHECK(answers("VERIFY 16000", "ERR data\n"));
    CHECK(answers("DELETE 0", "ERR data\n"));
    CHECK(answers("DELETE 4294967296", "ERR arg\n"));
    CHECK(answers("RF", "ERR arg\n"));
    CHECK(answers("STOP", "OK\n"));

    send("");
    CHECK_EQ(out_length, 0);

    char long_line[400];
    memset(long_line, 'A', sizeof long_line - 1U);
    long_line[sizeof long_line - 1U] = '\0';
    CHECK(answers(long_line, "ERR arg\n"));
    CHECK(answers("STATUS", "OK rf=off"));
}

static void test_settings(void)
{
    start();
    CHECK(answers("GET", "OK start_hz=4000000000 stop_hz=8000000000 step_hz=10000000 "
                         "register_samples=16 register_sweeps=3 verify_threshold=0.9500 verify_samples=16 "
                         "verify_sweeps=1 min_usable_pct=90 "
                         "tx_target_dbm=13.00 rx_target_dbm=-54.50 rf_idle_minutes=5 "
                         "brightness_pct=80 tx_agc=1 tx_att_db=10.0 rx_agc=1 rx_att_db=10.0 language=0 "
                         "identify_margin=0.0200 privacy=0\n"));
    CHECK(answers("SET verify_threshold 0.9 start_hz 5000000000 stop_hz 6000000000", "OK\n"));
    CHECK(answers("GET", "OK start_hz=5000000000 stop_hz=6000000000"));
    CHECK_NEAR(reader.settings.verify_threshold, 0.9, 1e-6);
    CHECK(answers("SET", "ERR arg\n"));
    CHECK(answers("SET verify_samples", "ERR arg\n"));
    CHECK(answers("SET verify_samples 65537", "ERR arg\n"));
    CHECK(answers("SET brightness_pct 300", "ERR arg\n"));
    CHECK(answers("SET verify_threshold nan", "ERR arg\n"));
    CHECK(answers("SET verify_sweeps 257", "ERR arg\n"));
    CHECK(answers("SET min_usable_pct 101", "ERR arg\n"));
    CHECK(answers("SET privacy 2", "ERR arg\n"));
    CHECK(answers("SET identify_margin 1.1", "ERR arg\n"));
    CHECK(answers("SET privacy 1 identify_margin 0", "OK\n"));
    CHECK(answers("SET tx_agc 2", "ERR arg\n"));
    CHECK(answers("SET tx_att_db 10.3", "ERR arg\n"));
    CHECK(answers("SET rx_att_db 0.5", "ERR arg\n"));
    CHECK(answers("SET tx_att_db 6", "ERR arg\n"));
    CHECK(answers("SET tx_att_db 32", "ERR arg\n"));
    CHECK(answers("SET tx_att_db -1", "ERR arg\n"));
    CHECK(answers("SET language 2", "ERR arg\n"));
    CHECK(answers("SET tx_agc 0 tx_att_db 31.5 rx_agc 0 rx_att_db 63 language 1", "OK\n"));
    CHECK(!reader.settings.tx_agc && !reader.settings.rx_agc);
    CHECK(answers("SET tx_agc 1 rx_agc 1", "OK\n"));
    CHECK(answers("SET colour 1", "ERR arg\n"));
    /* A wrong pair leaves the others unchanged too. */
    CHECK(answers("SET verify_samples 8 step_hz 1", "ERR arg\n"));
    CHECK_EQ(reader.settings.verify_samples, 16);
}

static void test_measurements(void)
{
    start();
    rf_on();
    send("REGISTER Tag number 1");
    CHECK(wait_for("*DONE register done slot=0\n"));
    CHECK(strncmp(out, "OK\n*START register 401 4000000000 10000000 TX 3\n", 48) == 0);
    CHECK_EQ(count("*POINT "), 3 * 401);
    CHECK_EQ(count(" 1 3\n"), 401); /* flags and sweep */
    CHECK_EQ(count("nan"), 0);

    send("VERIFY 0");
    CHECK(wait_for("*DONE verify pass ncc="));
    CHECK(strstr(out, " compared=401\n") != NULL);
    CHECK(answers("STATUS", "OK rf=ready fault=none rail=none task=none result=pass points=401 "
                            "total=401 sweep=1 sweeps=1\n"));

    send("IDENTIFY");
    CHECK(wait_for("*DONE identify pass slot=0 ncc="));
    CHECK(strstr(out, "*START identify 401 4000000000 10000000 TX 1\n") != NULL);
    CHECK(strstr(out, " second_slot=-1 second_ncc=0.0000 compared=1 skipped=0\n") != NULL);
    sim.tag = sim_make_tag(2);
    send("VERIFY 0");
    CHECK(wait_for("*DONE verify fail ncc="));

    CHECK(answers("PROFILES", "OK slots=16000\n"));
    CHECK(answers("PROFILE 0", "ERR state\n")); /* one list at a time */
    CHECK(wait_for("*END\n"));
    CHECK(strstr(out, "*PROFILE 0 401 4000000000 10000000 this Tag number 1\n") != NULL);

    refuse_every = 3; /* a slow PC must not lose data of a profile */
    CHECK(answers("PROFILE 0", "OK slot=0 points=401 start_hz=4000000000 step_hz=10000000 sweeps=3\n") ||
          wait_for("OK slot=0 points=401 "));
    CHECK(wait_for("*END\n"));
    refuse_every = 0;
    CHECK_EQ(count("*DATA "), 401);
    CHECK(strstr(out, "*DATA 400 8000000000 -") != NULL);

    memory.sector[0][100] ^= 1U;
    CHECK(answers("PROFILE 0", "ERR data\n"));
    CHECK(answers("VERIFY 0", "ERR data\n"));
    send("PROFILES");
    CHECK(wait_for("*DAMAGED 0\n*END\n"));
    CHECK(answers("DELETE 0", "OK\n"));
    send("PROFILES");
    CHECK(wait_for("*END\n"));
    CHECK_EQ(count("*PROFILE "), 0);
    CHECK_EQ(sim.violations, 0);
}

static void test_events(void)
{
    start();
    rf_on();

    /* No detector on this output, and no lock at one point of TX. */
    send("SWEEP RF16 8000000000 8200000000 100000000 0");
    CHECK(wait_for("*DONE sweep done\n"));
    CHECK(strstr(out, "*START sweep 3 8000000000 100000000 RF16 1\n") != NULL);
    CHECK(strstr(out, "*POINT 2 8200000000 nan nan nan nan 1 1\n") != NULL);
    sim.no_lock_from_ghz = 4.95;
    sim.no_lock_to_ghz = 5.05;
    send("SWEEP TX 4900000000 5100000000 100000000 0");
    CHECK(wait_for("*DONE sweep done\n"));
    CHECK(strstr(out, "*POINT 1 5000000000 nan nan nan nan 2 1\n") != NULL);
    sim.no_lock_from_ghz = sim.no_lock_to_ghz = 0.0;

    /* STOP right after the command: the PC still gets the start and the end. */
    send("TONE TX 5000000000");
    CHECK(wait_for("*START tone 1 5000000000"));
    CHECK(answers("REGISTER x", "ERR state\n"));
    CHECK(answers("STOP", "OK\n"));
    CHECK(wait_for("*DONE tone stopped\n"));

    /* Started on the screen. */
    clear();
    CHECK_EQ(reader_tone(&reader, SIRFA_OUT_RF8, 100000000ULL), SIRFA_OK);
    CHECK(wait_for("*START tone 1 100000000"));

    /* The jack is pulled out. */
    sim.supply = false;
    CHECK(wait_for("*DONE tone rf_fault\n"));
    CHECK(wait_for("*RF fault supply none\n"));
    sim.supply = true;
    CHECK(answers("RF ON", "ERR state\n"));
    CHECK(answers("RF CONFIRM", "OK\n"));

    sim.rail_broken[SIRFA_RAIL_LDO5] = true;
    CHECK(answers("RF ON", "OK\n"));
    CHECK(wait_for("*RF fault rail ldo5\n"));
    CHECK_EQ(sim.violations, 0);
}

/* The PC stops reading: replies and *DONE wait, and points are lost. */
static void test_no_room(void)
{
    start();
    rf_on();
    clear();
    room = false;
    CHECK(console_can_receive(&console));
    const char *command = "SWEEP TX 4000000000 4100000000 10000000 0\n";
    for (; *command != '\0'; command++) {
        console_receive(&console, *command);
    }
    CHECK(!console_can_receive(&console));
    while (reader.task != TASK_NONE) {
        console_poll(&console);
    }
    console_poll(&console);
    CHECK_EQ(out_length, 0);
    room = true;
    CHECK(wait_for("*DONE sweep done\n"));
    CHECK(strncmp(out, "OK\n*START sweep 11 ", 19) == 0);
    CHECK_EQ(count("*POINT "), 0);
    CHECK(answers("STATUS", "OK rf=ready"));
}

int main(void)
{
    test_simple_commands();
    test_settings();
    test_measurements();
    test_events();
    test_no_room();
    sim_store_free(&memory);
    return CHECK_RESULT();
}
