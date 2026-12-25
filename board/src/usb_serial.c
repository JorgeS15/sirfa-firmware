/* The charger looks at D+ and D- first, to find out what is on the other side of the
 * cable (BC1.2). USB_SEL then switches the two lines to the MCU, and only after that
 * does the reader show itself to the PC. */
#include "usb_serial.h"

#include "clock.h"
#include "gpio.h"
#include "tusb.h"

#define CHARGER_DETECTION_US 1000000U /* MAX77757: up to 0.9 s */
#define INTERRUPT_PRIORITY 1U

static uint32_t started_at;
static bool running;

void usb_serial_init(void)
{
    gpio_output(PIN_USB_SEL, false);
    started_at = clock_us();
}

static void start(void)
{
    gpio_write(PIN_USB_SEL, true);
    gpio_alternate(PINS_USB, GPIO_AF10_OTG1_HS, GPIO_SPEED_FREQ_VERY_HIGH);
    HAL_PWREx_EnableUSBVoltageDetector();
    __HAL_RCC_USB1_OTG_HS_CLK_ENABLE();
    /* The internal PHY has no ULPI clock, and would stop in Sleep with it on. */
    __HAL_RCC_USB1_OTG_HS_ULPI_CLK_SLEEP_DISABLE();
    NVIC_SetPriority(OTG_HS_IRQn, INTERRUPT_PRIORITY);

    /* VBUS is not connected to the MCU. */
    tud_configure_param_t options = {.dwc2 = {.vbus_sensing = false}};
    (void)tud_configure(0, TUD_CFGID_DWC2, &options);
    const tusb_rhport_init_t port = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    running = tusb_init(0, &port);
}

void usb_serial_poll(void)
{
    if (running) {
        tud_task();
    } else if (clock_us() - started_at >= CHARGER_DETECTION_US) {
        start();
        started_at = clock_us(); /* tries again later if it failed */
    }
}

bool usb_serial_read(char *character)
{
    const int32_t c = running ? tud_cdc_read_char() : -1;
    if (c < 0) {
        return false;
    }
    *character = (char)c;
    return true;
}

bool usb_serial_write(const char *text, size_t length)
{
    if (!running || !tud_cdc_connected()) {
        return true;
    }
    if (tud_cdc_write_available() < length) {
        return false;
    }
    (void)tud_cdc_write(text, (uint32_t)length);
    (void)tud_cdc_write_flush();
    return true;
}

/* A program that opens the port must not get what the previous one left. */
void tud_cdc_line_state_cb(uint8_t instance, bool dtr, bool rts)
{
    (void)instance;
    (void)rts;
    if (!dtr) {
        (void)tud_cdc_write_clear();
    }
}

void OTG_HS_IRQHandler(void)
{
    tusb_int_handler(0, true);
}
