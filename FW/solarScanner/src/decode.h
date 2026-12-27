/*
 * Reads a sensor's advertisement, kept free of Zephyr so that it can be
 * tested on a PC (see FW/tests).
 */

#ifndef DECODE_H_
#define DECODE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TARGET_NAME "Solar_Harvester"

#define AD_NAME_SHORT 0x08
#define AD_NAME_FULL  0x09
#define AD_SVC_DATA16 0x16
#define AD_MFG_DATA   0xFF

#define BTHOME_UUID       0xFCD2
#define BTHOME_TEMP       0x02
#define BTHOME_VOLTAGE    0x0C
#define OLD_FW_COMPANY_ID 0x0059 /* Nordic's number, sent by firmware before v2.0 */

struct reading {
	bool has_temp;
	int16_t centi; /* 1/100 degree Celsius */
	bool has_mv;
	uint16_t mv;
};

static inline uint16_t le16(const uint8_t *p)
{
	return p[0] | (p[1] << 8);
}

/* The format of FW/peripheral_lbs/src/payload.h, starting after the UUID. */
static inline bool decode_bthome(const uint8_t *p, size_t len, struct reading *r)
{
	/* Version 2 and not encrypted */
	if (len < 1 || (p[0] & 0xE1) != 0x40) {
		return false;
	}
	for (size_t i = 1; i + 3 <= len; i += 3) {
		if (p[i] == BTHOME_TEMP) {
			r->has_temp = true;
			r->centi = (int16_t)le16(&p[i + 1]);
		} else if (p[i] == BTHOME_VOLTAGE) {
			r->has_mv = true;
			r->mv = le16(&p[i + 1]);
		} else {
			break; /* length unknown, so what follows can't be read */
		}
	}
	return true;
}

/* Returns true for an advertisement of a Solar_nRF board, old or new firmware. */
static inline bool decode_adv(const uint8_t *p, size_t len, struct reading *r)
{
	bool name_ok = false;
	bool data_ok = false;

	memset(r, 0, sizeof(*r));

	while (len > 1) {
		size_t field = p[0]; /* type and data, without this length byte */
		const uint8_t *data = &p[2];
		size_t data_len = field - 1;

		if (field == 0 || field > len - 1) {
			break;
		}
		switch (p[1]) {
		case AD_NAME_SHORT:
		case AD_NAME_FULL:
			name_ok = data_len == strlen(TARGET_NAME) &&
				  memcmp(data, TARGET_NAME, data_len) == 0;
			break;
		case AD_SVC_DATA16:
			if (data_len >= 2 && le16(data) == BTHOME_UUID) {
				data_ok = decode_bthome(&data[2], data_len - 2, r);
			}
			break;
		case AD_MFG_DATA:
			if (data_len >= 4 && le16(data) == OLD_FW_COMPANY_ID) {
				r->has_temp = true;
				r->centi = (int16_t)le16(&data[2]);
				data_ok = true;
			}
			break;
		default:
			break;
		}
		p += field + 1;
		len -= field + 1;
	}
	return name_ok && data_ok;
}

/* Writes 1/100 degrees as text. The sign is printed on its own, because
 * -50 / 100 is 0 and would lose it.
 */
static inline void format_centi(char *buf, size_t size, int16_t centi)
{
	int abs = centi < 0 ? -centi : centi;

	snprintf(buf, size, "%s%d.%02d", centi < 0 ? "-" : "", abs / 100, abs % 100);
}

#endif /* DECODE_H_ */
