/* Serial port for the PC, over the USB-C connector. */
#ifndef USB_SERIAL_H
#define USB_SERIAL_H

#include <stdbool.h>
#include <stddef.h>

/* The reader is a virtual COM port. Its serial number is the unique ID of the MCU. */
void usb_serial_init(void);

/* Runs the USB stack. Call it often, always from the same context. */
void usb_serial_poll(void);

bool usb_serial_read(char *character);

/* Same rules as console_write_fn: true if the text was taken, or if no program has
 * the port open (DTR off), and then the text is lost. */
bool usb_serial_write(const char *text, size_t length);

#endif
