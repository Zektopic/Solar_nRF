/*
 * Checks on a PC that what the sensor sends is what the scanner prints:
 *
 *   gcc -Wall -Wextra -o test_payload FW/tests/test_payload.c && ./test_payload
 */

#include <stdio.h>
#include <stdlib.h>

#include "../peripheral_lbs/src/payload.h"
#include "../solarScanner/src/decode.h"

static int failed;

#define CHECK(cond, ...)                                                       \
	do {                                                                   \
		if (!(cond)) {                                                 \
			failed++;                                              \
			printf("FAILED line %d: ", __LINE__);                  \
			printf(__VA_ARGS__);                                   \
			printf("\n");                                          \
		}                                                              \
	} while (0)

static size_t add(uint8_t *adv, size_t n, uint8_t type, const void *data, size_t len)
{
	adv[n] = len + 1;
	adv[n + 1] = type;
	memcpy(&adv[n + 2], data, len);
	return n + 2 + len;
}

/* The whole advertisement, in the order that main.c sends it */
static size_t build_adv(uint8_t *adv, bool has_temp, int16_t centi, bool has_mv, uint16_t mv)
{
	uint8_t svc[PAYLOAD_MAX_LEN];
	size_t n = add(adv, 0, 0x01, "\x06", 1);

	n = add(adv, n, 0x16, svc, payload_build(svc, has_temp, centi, has_mv, mv));
	return add(adv, n, 0x09, TARGET_NAME, strlen(TARGET_NAME));
}

static void check_text(int16_t centi, const char *want)
{
	char text[8];

	format_centi(text, sizeof(text), centi);
	CHECK(strcmp(text, want) == 0, "%d gives %s, not %s", centi, text, want);
}

int main(void)
{
	uint8_t adv[64];
	struct reading r;
	size_t n;

	/* Register values from the temperature table in the TMP112 datasheet */
	CHECK(tmp112_to_centi(0x7FF0) == 12794, "127.9375");
	CHECK(tmp112_to_centi(0x6400) == 10000, "100");
	CHECK(tmp112_to_centi(0x1900) == 2500, "25");
	CHECK(tmp112_to_centi(0x0040) == 25, "0.25");
	CHECK(tmp112_to_centi(0x0000) == 0, "0");
	CHECK(tmp112_to_centi(0xFFC0) == -25, "-0.25");
	CHECK(tmp112_to_centi(0xE700) == -2500, "-25");
	CHECK(tmp112_to_centi(0xC900) == -5500, "-55");

	check_text(2256, "22.56");
	check_text(5, "0.05");
	check_text(0, "0.00");
	check_text(-1, "-0.01");
	check_text(-50, "-0.50");
	check_text(-99, "-0.99");
	check_text(-100, "-1.00");
	check_text(-5500, "-55.00");

	/* Every value the sensor can give, from register to printed text */
	for (int step = -55 * 16; step <= 127 * 16 + 15; step++) {
		int16_t centi = tmp112_to_centi((uint16_t)(step * 16));
		char text[8];

		n = build_adv(adv, true, centi, true, 3012);
		CHECK(n == 31, "advertisement is %zu bytes, 31 fit", n);
		CHECK(decode_adv(adv, n, &r) && r.has_temp && r.has_mv, "step %d not decoded", step);
		CHECK(r.centi == centi && r.mv == 3012, "step %d", step);
		format_centi(text, sizeof(text), r.centi);
		CHECK(abs((int)(atof(text) * 10000) - step * 625) <= 51, "step %d prints %s",
		      step, text);
		CHECK((text[0] == '-') == (step < 0), "step %d prints %s", step, text);
	}

	/* What could not be measured is left out */
	n = build_adv(adv, false, 0, true, 3012);
	CHECK(decode_adv(adv, n, &r) && !r.has_temp && r.has_mv, "no temperature");
	n = build_adv(adv, true, -50, false, 0);
	CHECK(decode_adv(adv, n, &r) && r.centi == -50 && !r.has_mv, "no voltage");

	/* Old firmware */
	n = add(adv, 0, 0x01, "\x06", 1);
	n = add(adv, n, 0x09, TARGET_NAME, strlen(TARGET_NAME));
	n = add(adv, n, 0xFF, "\x59\x00\xCE\xFF", 4);
	CHECK(decode_adv(adv, n, &r) && r.has_temp && r.centi == -50, "old format");

	/* Other devices, and advertisements that are cut short or damaged */
	n = add(adv, 0, 0x16, "\xD2\xFC\x44\x02\x10\x00", 6);
	CHECK(!decode_adv(adv, n, &r), "no name");
	n = add(adv, n, 0x09, "Solar_Harvester2", 16);
	CHECK(!decode_adv(adv, n, &r), "other name");
	n = build_adv(adv, true, 100, true, 3000);
	for (size_t cut = 0; cut < n; cut++) {
		uint8_t *copy = malloc(cut ? cut : 1); /* so that -fsanitize sees overruns */

		memcpy(copy, adv, cut);
		CHECK(!decode_adv(copy, cut, &r), "cut to %zu", cut);
		free(copy);
	}
	srand(1);
	for (int i = 0; i < 200000; i++) {
		size_t len = rand() % 32;
		uint8_t *copy = malloc(len ? len : 1);

		for (size_t k = 0; k < len; k++) {
			copy[k] = rand() % 4 ? rand() : rand() % 24;
		}
		(void)decode_adv(copy, len, &r);
		free(copy);
	}

	printf(failed ? "%d checks FAILED\n" : "All checks passed\n", failed);
	return failed != 0;
}
