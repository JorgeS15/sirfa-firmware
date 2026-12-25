/* ADC1 and ADC2, which always sample at the same instant. The reference is the
 * ADR4525, 2.5 V. */
#ifndef ANALOG_H
#define ANALOG_H

#include <stdint.h>

/* Time of one set of detector readings, with the loop around it. Calculated, to be
 * measured on the board. */
#define ANALOG_SAMPLE_NS 1700U

typedef struct {
    float rx_v;
    float txc_v; /* same instant as rx_v */
    float txi_v;
} analog_detectors_t;

typedef struct {
    float cc1_v;
    float cc2_v;
} analog_usb_t;

/* Includes the calibration of both converters. */
void analog_init(void);

/* Mean of `samples` readings of each detector. */
analog_detectors_t analog_read_detectors(uint16_t samples);

/* CC lines of the USB-C connector. */
analog_usb_t analog_read_usb(void);

#endif
