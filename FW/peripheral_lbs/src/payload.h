/*
 * What the sensor puts on the air, kept free of Zephyr so that it can be
 * tested on a PC (see FW/tests).
 *
 * The format is BTHome version 2, https://bthome.io/format/. Its Bluetooth
 * service number 0xFCD2 is free for anyone to use, so no company ID is needed.
 */

#ifndef PAYLOAD_H_
#define PAYLOAD_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* UUID, device information, temperature, voltage */
#define PAYLOAD_MAX_LEN (2 + 1 + 3 + 3)

/* The TMP112 gives 1/16 degree steps in the upper 12 bits. Returns 1/100 degree. */
static inline int16_t tmp112_to_centi(uint16_t reg)
{
	int32_t quarters = ((int16_t)reg >> 4) * 25;

	return (int16_t)((quarters + (quarters < 0 ? -2 : 2)) / 4);
}

/* Leaves out what could not be measured. Returns the number of bytes used. */
static inline size_t payload_build(uint8_t buf[PAYLOAD_MAX_LEN], bool has_temp, int16_t centi,
				   bool has_mv, uint16_t mv)
{
	size_t n = 0;

	buf[n++] = 0xD2; /* 0xFCD2, low byte first */
	buf[n++] = 0xFC;
	buf[n++] = 0x44; /* version 2, not encrypted, sends at irregular times */

	if (has_temp) {
		buf[n++] = 0x02; /* temperature, signed, 0.01 degree */
		buf[n++] = (uint16_t)centi & 0xFF;
		buf[n++] = (uint16_t)centi >> 8;
	}
	if (has_mv) {
		buf[n++] = 0x0C; /* voltage, 0.001 V */
		buf[n++] = mv & 0xFF;
		buf[n++] = mv >> 8;
	}
	return n;
}

#endif /* PAYLOAD_H_ */
