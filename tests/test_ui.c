/* The screen, used as a person would: by touching what is written on it. With a folder
 * as argument, it saves a picture of each page there. */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "lvgl.h"
#include "sim_reader.h"
#include "sim_store.h"
#include "ui.h"

#define STEP_MS 5U

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;

static uint16_t image[UI_HEIGHT][UI_WIDTH];
static const char *folder;
static uint32_t now_ms;
static lv_point_t finger;
static bool touching;

/* ---- Hardware ---- */

static uint32_t tick(void)
{
    return now_ms;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    const size_t line = (size_t)lv_area_get_width(area) * 2U;
    for (int32_t y = area->y1; y <= area->y2; y++) {
        memcpy(&image[y][area->x1], pixels, line);
        pixels += line;
    }
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *device, lv_indev_data_t *data)
{
    (void)device;
    data->point = finger;
    data->state = touching ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void take_point(void *user, uint32_t index, const sweep_point_t *point)
{
    (void)user;
    ui_take_point(index, point);
}

static void run_ms(uint32_t time_ms)
{
    for (uint32_t end = now_ms + time_ms; now_ms < end; now_ms += STEP_MS) {
        for (uint32_t start = sim.time_us; sim.time_us - start < STEP_MS * 1000U;) {
            (void)reader_poll(&reader);
            sim.time_us += 20U;
        }
        ui_poll();
        (void)lv_timer_handler();
    }
}

/* ---- The person ---- */

static lv_obj_t *find(lv_obj_t *object, const char *text)
{
    if (lv_obj_check_type(object, &lv_label_class) &&
        strcmp(lv_label_get_text(object), text) == 0) {
        return object;
    }
    /* From the end, to find the windows before the page behind them. */
    for (int32_t i = (int32_t)lv_obj_get_child_count(object) - 1; i >= 0; i--) {
        lv_obj_t *found = find(lv_obj_get_child(object, i), text);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

static bool visible(const char *text)
{
    return find(lv_screen_active(), text) != NULL;
}

static void touch(int32_t x, int32_t y)
{
    finger = (lv_point_t){x, y};
    touching = true;
    run_ms(60);
    touching = false;
    run_ms(100);
}

static void tap(const char *text)
{
    lv_obj_t *object = find(lv_screen_active(), text);
    if (object == NULL) {
        printf("not on the screen: %s\n", text);
        check_failures++;
        return;
    }
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    touch((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
}

/* Keys of the keypad and of the keyboard, by row and column. */
static void pad(int row, int column)
{
    touch(170 + 20 + 53 + 107 * column, 20 + 120 + 36 + 77 * row);
}

static void number(const char *text)
{
    static const char keys[] = "789 456 123 -0. ";
    for (; *text != '\0'; text++) {
        const int key = (int)(strchr(keys, *text) - keys);
        pad(key / 4, key % 4);
    }
}

static void pad_ok(void)
{
    pad(3, 3);
}

/* ---- Checks of the drawing ---- */

static bool overlap(const lv_area_t *a, const lv_area_t *b)
{
    return a->x1 <= b->x2 && b->x1 <= a->x2 && a->y1 <= b->y2 && b->y1 <= a->y2;
}

static bool inside(const lv_area_t *a, const lv_area_t *room)
{
    return a->x1 >= room->x1 && a->x2 <= room->x2 && a->y1 >= room->y1 && a->y2 <= room->y2;
}

/* No text may leave its parent or the screen, or be cut. */
static void check_texts(const char *page, lv_obj_t *object)
{
    if (lv_obj_check_type(object, &lv_label_class)) {
        lv_area_t text, room;
        lv_obj_get_coords(object, &text);
        lv_obj_get_coords(lv_obj_get_parent(object), &room);
        if (!inside(&text, &room)) {
            printf("%s: out of its place: %s\n", page, lv_label_get_text(object));
            check_failures++;
        }
        /* Texts next to each other */
        lv_obj_t *parent = lv_obj_get_parent(object);
        for (uint32_t i = 0; i < lv_obj_get_child_count(parent); i++) {
            lv_obj_t *other = lv_obj_get_child(parent, (int32_t)i);
            lv_area_t area;
            lv_obj_get_coords(other, &area);
            if (other != object && lv_obj_check_type(other, &lv_label_class) &&
                lv_label_get_text(other)[0] != '\0' && lv_label_get_text(object)[0] != '\0' &&
                overlap(&text, &area)) {
                printf("%s: \"%s\" over \"%s\"\n", page, lv_label_get_text(object),
                       lv_label_get_text(other));
                check_failures++;
            }
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
        check_texts(page, lv_obj_get_child(object, (int32_t)i));
    }
}

static void put_u32(uint8_t *bytes, uint32_t value)
{
    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)(value >> (8 * i));
    }
}

/* Windows bitmap, 24 bits. */
static void save_picture(const char *page)
{
    static uint8_t pixels[UI_HEIGHT][UI_WIDTH][3];
    uint8_t header[54] = {'B', 'M', [10] = 54, [14] = 40, [26] = 1, [28] = 24};
    char path[512];
    put_u32(header + 2, sizeof header + sizeof pixels);
    put_u32(header + 18, UI_WIDTH);
    put_u32(header + 22, UI_HEIGHT);
    for (int y = 0; y < UI_HEIGHT; y++) {
        for (int x = 0; x < UI_WIDTH; x++) {
            const uint16_t c = image[UI_HEIGHT - 1 - y][x];
            pixels[y][x][0] = (uint8_t)((c & 0x1FU) * 255U / 31U);
            pixels[y][x][1] = (uint8_t)(((c >> 5) & 0x3FU) * 255U / 63U);
            pixels[y][x][2] = (uint8_t)((c >> 11) * 255U / 31U);
        }
    }
    snprintf(path, sizeof path, "%s/%s.bmp", folder, page);
    FILE *file = fopen(path, "wb");
    if (file == NULL || fwrite(header, sizeof header, 1, file) != 1U ||
        fwrite(pixels, sizeof pixels, 1, file) != 1U) {
        printf("cannot write %s\n", path);
        check_failures++;
    }
    if (file != NULL) {
        fclose(file);
    }
}

static void look(const char *page)
{
    run_ms(100);
    lv_obj_update_layout(lv_screen_active());
    check_texts(page, lv_screen_active());
    if (folder != NULL) {
        save_picture(page);
    }
}

/* ---- Tests ---- */

static void start(void)
{
    static uint8_t buffer[UI_WIDTH * 48 * 2];
    static const uint8_t id[PROFILE_READER_SIZE] = {1};
    const settings_t settings = settings_default();
    sim_init(&sim, &hal);
    sim_store_init(&memory, &store);
    reader_init(&reader, &hal, &store, &settings, id);
    reader.on_point = take_point;

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(UI_WIDTH, UI_HEIGHT);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, buffer, NULL, sizeof buffer, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(device, read_touch);
    ui_init(&reader);
    sim.tag = sim_make_tag(1);
    run_ms(200);
}

/* Registers with the proposed name, and goes back to Home. */
static void register_tag(uint32_t tag)
{
    sim.tag = sim_make_tag(tag);
    tap("Register tag");
    tap("Start");
    run_ms(5000);
    CHECK_EQ(reader.result, RESULT_DONE);
    tap("Home");
}

static void test_register(void)
{
    look("01-home");
    CHECK(visible("v" SIRFA_VERSION));
    tap("Register tag");
    look("02-register");
    CHECK(visible("Sample 01"));
    tap("Start");
    CHECK(visible("The RF chain is off"));
    look("03-rf-is-off");
    tap("Cancel");
    CHECK_EQ(reader.chain.state, RF_OFF);
    tap("Start");
    tap("Turn on");
    run_ms(1500);
    CHECK_EQ(reader.task, TASK_REGISTER);
    look("04-registering");
    run_ms(4500);
    CHECK_EQ(reader.task, TASK_NONE);
    CHECK(visible("Sample 01 saved"));
    look("05-registered");
    tap("Home");
}

static void test_verify(void)
{
    register_tag(2);
    sim.tag = sim_make_tag(1);
    tap("Verify tag");
    CHECK(visible("2 in memory"));
    look("06-verify-all");
    tap("Start");
    run_ms(700);
    look("07-identifying");
    run_ms(1500);
    CHECK_EQ(reader.result, RESULT_PASS);
    CHECK(visible("PASS"));
    look("08-identified");

    tap("Again");
    tap("Sample 02");
    look("09-verify-one");
    tap("Start");
    run_ms(700);
    look("10-verifying");
    run_ms(1500);
    CHECK_EQ(reader.result, RESULT_FAIL);
    CHECK(visible("FAIL"));
    look("11-verified");

    /* Another copy of tag 1: the reader cannot choose. */
    tap("Home");
    register_tag(1);
    tap("Verify tag");
    tap("Start");
    run_ms(2000);
    CHECK_EQ(reader.result, RESULT_AMBIGUOUS);
    look("12-unclear");
    sim.tag = sim_make_tag(7);
    tap("Again");
    tap("Start");
    run_ms(2000);
    CHECK_EQ(reader.result, RESULT_FAIL);
    look("13-no-match");
    tap("Home");
}

static void test_list(void)
{
    for (uint32_t tag = 3; tag < 6; tag++) {
        register_tag(tag);
    }
    tap("Verify tag");
    CHECK(visible("1 to 4 of 6"));
    look("14-list");
    tap("Next");
    CHECK(visible("5 to 6 of 6"));
    CHECK(visible("Sample 06"));
    tap("Sample 06");
    tap("Delete profile");
    look("15-delete");
    tap("Delete");
    CHECK(visible("5 to 5 of 5"));
    CHECK(!visible("Sample 06"));
    CHECK(!store_used(&store, 5));
    tap("Back");
}

static void test_keyboard(void)
{
    tap("Register tag");
    tap("Sample 06");
    look("16-keyboard");
    touch(700, 420); /* OK, without changes */
    CHECK(visible("Sample 06"));
    tap("Sample 06");
    touch(12 + 20 + 74 + 40, 20 + 94 + 100); /* "w" */
    touch(700, 420);
    CHECK(visible("Sample 06w"));
    tap("Back");
}

static void test_manual(void)
{
    tap("Manual control");
    look("17-tone");
    tap("5000 MHz");
    look("18-keypad");
    number("4500.5");
    pad_ok();
    CHECK(visible("4500.5 MHz"));
    tap("4500.5 MHz");
    number("9000");
    pad_ok();
    CHECK(visible("Not possible. 4000 to 8000 MHz"));
    look("19-not-possible");
    pad(2, 3); /* Cancel */
    tap("Start");
    run_ms(200);
    CHECK_EQ(reader.task, TASK_TONE);
    look("20-tone-on");
    tap("STOP");
    CHECK_EQ(reader.task, TASK_NONE);
    look("21-stopped");
    tap("Again");
    tap("Linear sweep");
    look("22-sweep");
    tap("RF16");
    look("23-sweep-rf16");
    tap("Start");
    run_ms(500);
    look("24-sweep-running");
    run_ms(2500);
    CHECK_EQ(reader.result, RESULT_DONE);
    look("25-sweep-done");
    tap("Home");
}

static void test_settings(void)
{
    tap("Settings");
    look("26-settings");
    tap("0.95");
    number("0.9");
    pad_ok();
    CHECK_NEAR(reader.settings.verify_threshold, 0.9, 1e-6);
    tap("TX AGC");
    CHECK(!reader.settings.tx_agc);
    CHECK(visible("TX attenuation"));
    tap("TX AGC");
    tap("Reader");
    look("27-settings-reader");
    tap("Privacy");
    CHECK(reader.settings.privacy);
    tap("Language");
    CHECK(visible("Definições"));
    look("28-settings-pt");
    tap("Medição");
    look("29-settings-pt-measurement");
    tap("Voltar");
}

/* In Portuguese and in privacy mode. */
static void test_portuguese(void)
{
    look("30-home-pt");
    sim.tag = sim_make_tag(2);
    tap("Registar tag");
    look("31-register-pt");
    tap("Voltar");
    tap("Validar tag");
    look("32-verify-pt");
    tap("Iniciar");
    run_ms(700);
    look("33-private-running-pt");
    run_ms(1500);
    CHECK_EQ(reader.result, RESULT_PASS);
    look("34-private-result-pt");
    tap("Repetir");
    tap("Sample 02");
    look("35-verify-one-pt");
    tap("Apagar perfil");
    look("36-delete-pt");
    tap("Cancelar");
    tap("Voltar");
    tap("Controlo manual");
    look("37-manual-pt");
    tap("RF32");
    look("38-manual-rf32-pt");
    tap("Voltar");
}

static void test_faults(void)
{
    tap("EN");
    sim.supply = false;
    run_ms(200);
    CHECK(visible("RF fault"));
    look("39-fault");
    sim.supply = true;
    tap("Confirm");
    CHECK_EQ(reader.chain.state, RF_OFF);
    CHECK(!visible("Confirm"));

    /* The PC starts a measurement while a window is open. */
    tap("Turn RF on");
    run_ms(1000);
    tap("Register tag");
    tap("Change settings");
    tap("0.9");
    CHECK_EQ(reader_identify(&reader), SIRFA_OK);
    run_ms(200);
    CHECK(visible("STOP"));
    tap("STOP");
    CHECK(visible("Stopped"));
    tap("Home");
    CHECK_EQ(sim.violations, 0);
}

int main(int argc, char **argv)
{
    folder = argc > 1 ? argv[1] : NULL;
    start();
    test_register();
    test_verify();
    test_list();
    test_keyboard();
    test_manual();
    test_settings();
    test_portuguese();
    test_faults();
    lv_mem_monitor_t use;
    lv_mem_monitor(&use);
    printf("LVGL memory: %u of %u bytes at most\n", (unsigned)use.max_used,
           (unsigned)use.total_size);
    sim_store_free(&memory);
    return CHECK_RESULT();
}
