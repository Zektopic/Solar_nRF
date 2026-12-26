/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/*
 * Solar_nRF temperature sensor, original firmware by PocketConcepts.
 *
 * The board has no battery, only a few hundred uF that the harvester switches
 * on at about 3.1 V and off again at about 2.4 V. Each reading is therefore
 * sent in a short burst whose length follows the supply voltage, and the chip
 * sleeps in between. FW/README.md has the energy budget behind the numbers.
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/bluetooth/bluetooth.h>

#include "payload.h"

#define WAKE_PERIOD_MS 5000
/* Enough charge for a full burst. Below this the board only waits. */
#define SEND_ABOVE_MV  2900
/* Ends a burst early: one more advertisement could reach the 2.4 V switch-off. */
#define STOP_BELOW_MV  2600
#define BURST_EVENTS   3

/* Each advertisement comes 100 ms after the last, plus 0 to 10 ms that the
 * Bluetooth standard adds at random.
 */
#define ADV_INTERVAL     160 /* x 0.625 ms */
#define ADV_SPACING_MS   105
#define ADV_FIRST_HALF_MS 50

#define TMP112_REG_TEMP   0x00
#define TMP112_REG_CONFIG 0x01
#define TMP112_SHUTDOWN   0x61 /* upper config byte, power-up value plus SD */
#define TMP112_ONE_SHOT   0xE1 /* the same plus OS */
#define TMP112_CONFIG_LOW 0xA0 /* lower config byte, power-up value */
#define TMP112_OS_BIT     0x80

static const struct i2c_dt_spec tmp112 = I2C_DT_SPEC_GET(DT_NODELABEL(tmp112));
static const struct adc_dt_spec vdd = ADC_DT_SPEC_GET(DT_PATH(zephyr_user));

static uint8_t svc_data[PAYLOAD_MAX_LEN];

static const uint8_t adv_flags[] = {BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR};

/* Cannot be connected to. The board's own fixed address lets a receiver see
 * that all readings come from the same sensor.
 */
static const struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(
	BT_LE_ADV_OPT_USE_IDENTITY, ADV_INTERVAL, ADV_INTERVAL, NULL);

static int tmp112_write_config(uint8_t upper)
{
	const uint8_t msg[] = {TMP112_REG_CONFIG, upper, TMP112_CONFIG_LOW};

	return i2c_write_dt(&tmp112, msg, sizeof(msg));
}

/* Takes one measurement, after which the sensor switches itself off again. */
static int temperature_read(int16_t *centi)
{
	uint8_t val[2];
	int err = tmp112_write_config(TMP112_ONE_SHOT);

	/* 10 ms on current parts, up to 35 ms on older ones */
	for (int i = 0; i < 5 && !err; i++) {
		k_msleep(12);
		err = i2c_burst_read_dt(&tmp112, TMP112_REG_CONFIG, val, sizeof(val));
		if (!err && (val[0] & TMP112_OS_BIT)) {
			err = i2c_burst_read_dt(&tmp112, TMP112_REG_TEMP, val, sizeof(val));
			if (!err) {
				*centi = tmp112_to_centi(sys_get_be16(val));
			}
			return err;
		}
	}
	return err ? err : -ETIMEDOUT;
}

/* Supply voltage in mV, or a negative error. */
static int vdd_read_mv(void)
{
	int16_t raw = 0;
	int32_t mv;
	struct adc_sequence seq = {
		.buffer = &raw,
		.buffer_size = sizeof(raw),
	};
	int err = adc_sequence_init_dt(&vdd, &seq);

	if (!err) {
		err = adc_read_dt(&vdd, &seq);
	}
	if (err) {
		return err;
	}
	mv = raw;
	err = adc_raw_to_millivolts_dt(&vdd, &mv);
	return err ? err : MAX(mv, 0);
}

/* Sends one reading 1 to BURST_EVENTS times, as far as the charge allows. */
static int send_burst(bool has_temp, int16_t centi, int mv)
{
	const struct bt_data ad[] = {
		BT_DATA(BT_DATA_FLAGS, adv_flags, sizeof(adv_flags)),
		BT_DATA(BT_DATA_SVC_DATA16, svc_data,
			payload_build(svc_data, has_temp, centi, mv >= 0, mv)),
		BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
			sizeof(CONFIG_BT_DEVICE_NAME) - 1),
	};
	int err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);

	if (err) {
		return err;
	}

	/* The first advertisement goes out at once, so half an interval later
	 * it is over and the supply has settled.
	 */
	k_msleep(ADV_FIRST_HALF_MS);
	for (int sent = 1; sent < BURST_EVENTS; sent++) {
		mv = vdd_read_mv();
		if (mv >= 0 && mv < STOP_BELOW_MV) {
			break;
		}
		k_msleep(ADV_SPACING_MS);
	}
	return bt_le_adv_stop();
}

int main(void)
{
	int16_t centi = 0;
	bool has_temp;
	int mv;
	int err;

	/* On an error the voltage is left out and bursts keep their full length. */
	(void)adc_channel_setup_dt(&vdd);

	/* The sensor powers up measuring four times a second. Switch it off and
	 * let a measurement that is still running end.
	 */
	(void)tmp112_write_config(TMP112_SHUTDOWN);
	k_msleep(40);

	mv = vdd_read_mv();
	has_temp = temperature_read(&centi) == 0;

	err = bt_enable(NULL);
	while (!err) {
		err = send_burst(has_temp, centi, mv);

		/* In good light the capacitors refill during this sleep. In poor
		 * light the supply is cut off and the next charge starts over.
		 */
		do {
			k_msleep(WAKE_PERIOD_MS);
			mv = vdd_read_mv();
		} while (mv >= 0 && mv < SEND_ABOVE_MV);

		has_temp = temperature_read(&centi) == 0;
	}

	/* Bluetooth failed. In good light the supply never drops out to clear
	 * that, so start over here, slowly enough for the capacitors to refill.
	 */
	k_msleep(WAKE_PERIOD_MS);
	sys_reboot(SYS_REBOOT_COLD);
	return 0;
}
