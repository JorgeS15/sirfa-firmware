/* What the reader tells the PC about itself. */
#include "stm32h7xx_hal.h"
#include "tusb.h"

/* Development numbers from the examples of TinyUSB. A product needs its own. The PC
 * application looks for these two, so change them in both places. */
#define VENDOR_ID 0xCAFEU
#define PRODUCT_ID 0x4001U

enum { INTERFACE_CDC, INTERFACE_CDC_DATA, INTERFACE_COUNT };
enum { STRING_LANGUAGE, STRING_MANUFACTURER, STRING_PRODUCT, STRING_SERIAL };

#define ENDPOINT_NOTIFY 0x81U
#define ENDPOINT_OUT 0x02U
#define ENDPOINT_IN 0x82U
#define MAX_CURRENT_MA 500U

static const tusb_desc_device_t device = {
    .bLength = sizeof device,
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = VENDOR_ID,
    .idProduct = PRODUCT_ID,
    .bcdDevice = 0x0100,
    .iManufacturer = STRING_MANUFACTURER,
    .iProduct = STRING_PRODUCT,
    .iSerialNumber = STRING_SERIAL,
    .bNumConfigurations = 1,
};

static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, INTERFACE_COUNT, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0,
                          MAX_CURRENT_MA),
    TUD_CDC_DESCRIPTOR(INTERFACE_CDC, 0, ENDPOINT_NOTIFY, 8, ENDPOINT_OUT, ENDPOINT_IN, 64),
};

const uint8_t *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)&device;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return configuration;
}

/* The 96-bit unique ID, in hexadecimal. */
static size_t serial_number(uint16_t *text)
{
    static const char digits[] = "0123456789ABCDEF";
    const uint32_t id[3] = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()};
    for (size_t i = 0; i < 24U; i++) {
        text[i] = (uint16_t)digits[(id[i / 8U] >> (28U - 4U * (i % 8U))) & 0xFU];
    }
    return 24;
}

/* Strings are UTF-16 and start with their size and type. */
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t language)
{
    static uint16_t buffer[32];
    const char *text;
    size_t length = 0;
    (void)language;
    switch (index) {
    case STRING_LANGUAGE:
        buffer[1] = 0x0409; /* English */
        length = 1;
        break;
    case STRING_SERIAL:
        length = serial_number(buffer + 1);
        break;
    case STRING_MANUFACTURER:
    case STRING_PRODUCT:
        text = (index == STRING_PRODUCT) ? "SIRFA reader" : "SIRFA";
        while (text[length] != '\0') {
            buffer[1U + length] = (uint16_t)text[length];
            length++;
        }
        break;
    default:
        return NULL;
    }
    buffer[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2U * length + 2U));
    return buffer;
}
