/*
 * Prints the readings of nearby Solar_nRF boards on the serial port, one line
 * per burst, for SW/tempDashboard.py. Original by PocketConcepts.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/bluetooth/bluetooth.h>

#include "decode.h"

/* A board repeats each reading within half a second and sends the next one
 * five seconds later.
 */
#define REPEAT_MS  2000
#define MAX_BOARDS 8

/* Listens all the time. Repeats are dropped below and not by the Bluetooth
 * controller, which could also drop a board's later readings.
 */
static const struct bt_le_scan_param scan_param = {
	.type = BT_LE_SCAN_TYPE_PASSIVE,
	.options = BT_LE_SCAN_OPT_NONE,
	.interval = BT_GAP_SCAN_FAST_INTERVAL,
	.window = BT_GAP_SCAN_FAST_INTERVAL,
};

static bool is_repeat(const bt_addr_le_t *addr)
{
	static struct {
		bt_addr_le_t addr;
		int64_t time;
	} seen[MAX_BOARDS];
	int64_t now = k_uptime_get();
	int slot = 0;

	for (int i = 0; i < MAX_BOARDS; i++) {
		if (seen[i].time && bt_addr_le_eq(&seen[i].addr, addr)) {
			if (now - seen[i].time < REPEAT_MS) {
				return true;
			}
			slot = i;
			break;
		}
		if (seen[i].time < seen[slot].time) {
			slot = i; /* the one not heard for longest */
		}
	}
	seen[slot].addr = *addr;
	seen[slot].time = now;
	return false;
}

static void device_found(const bt_addr_le_t *addr, int8_t rssi,
			 uint8_t type, struct net_buf_simple *ad)
{
	struct reading r;
	char temp[8];

	if (!decode_adv(ad->data, ad->len, &r) || is_repeat(addr)) {
		return;
	}

	/* SW/tempDashboard.py looks for this text up to the bracket. */
	if (r.has_temp) {
		format_centi(temp, sizeof(temp), r.centi);
		printk("Temp from %s: %s C (RSSI %d)", TARGET_NAME, temp, rssi);
	} else {
		printk("No temperature from %s, its sensor does not answer (RSSI %d)",
		       TARGET_NAME, rssi);
	}
	if (r.has_mv) {
		printk(" supply %u mV", r.mv);
	}
	printk("\n");
}

int main(void)
{
	int err;

	printk("Starting BLE temperature listener...\n");

	err = bt_enable(NULL);
	if (err) {
		printk("Bluetooth init failed (err %d)\n", err);
		return 0;
	}

	printk("Bluetooth initialized\n");

	err = bt_le_scan_start(&scan_param, device_found);
	if (err) {
		printk("Scanning failed to start (err %d)\n", err);
		return 0;
	}

	printk("Scanning started\n");
	return 0;
}
