#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

#include "lcd_i2c.h"

LOG_MODULE_REGISTER(app, LOG_LEVEL_DBG);

#define CHECK(call)                                          \
	do {                                                 \
		int err = (call);                            \
		if (err != 0) {                              \
			LOG_ERR("%s failed: %d (line %d)",   \
				#call, err, __LINE__);       \
			return err;                          \
		}                                            \
		LOG_DBG("%s OK", #call);                     \
	} while (0)

static const struct device *const i2c = DEVICE_DT_GET(DT_NODELABEL(i2c1));

/* Each page is two lines, 16 characters max per line */
static const char *const pages[][2] = {
	{"Hello Zephyr!",   "RP2040 + I2C"},
	{"Custom LCD",      "Driver Working"},
	{"RTOS: Zephyr",    "Board: Pi Pico"},
	{"Learning",        "Embedded Systems"},
	{"I2C Bus: i2c1",   "SDA14  SCL15"},
	{"Debugging is",    "fun!"},
};

static void i2c_scan(void)
{
	uint8_t data;
	int found = 0;

	for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
		if (i2c_read(i2c, &data, 1, addr) == 0) {
			LOG_INF("I2C device at 0x%02x", addr);
			found++;
		}
	}

	if (found == 0) {
		LOG_ERR("No I2C device: check SDA, SCL, VCC, GND");
	}
}

static int show(const char *line1, const char *line2)
{
	LOG_INF("Display: '%s' / '%s'", line1, line2);

	CHECK(lcd_clear());
	CHECK(lcd_set_cursor(0, 0));
	CHECK(lcd_print(line1));
	CHECK(lcd_set_cursor(0, 1));
	CHECK(lcd_print(line2));

	return 0;
}

int main(void)
{
	uint32_t count = 0;
	char up[17];
	int ret;

	k_msleep(1000);
	LOG_INF("LCD application starting");

	if (!device_is_ready(i2c)) {
		LOG_ERR("I2C1 not ready");
		return 0;
	}

	i2c_scan();

	ret = lcd_init();
	if (ret != 0) {
		LOG_ERR("lcd_init failed: %d", ret);
		return 0;
	}

	while (1) {
		for (size_t i = 0; i < ARRAY_SIZE(pages); i++) {
			(void)show(pages[i][0], pages[i][1]);
			k_msleep(2000);
		}

		snprintk(up, sizeof(up), "%lld sec", k_uptime_get() / 1000);
		(void)show("Uptime:", up);
		k_msleep(2000);

		LOG_INF("Loop %u done", count++);
	}

	return 0;
}