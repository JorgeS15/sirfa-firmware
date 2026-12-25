/* Display of the Waveshare module, 800 x 480 with 16-bit colour, and its backlight. */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

/* Starts the LTDC with a white image, and the backlight off. */
void display_init(void);

/* Copies a rectangle to the image. The corners belong to it. */
void display_copy(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom,
                  const uint16_t *pixels);

/* The first call turns the backlight on. */
void display_set_brightness(uint8_t percent);

#endif
