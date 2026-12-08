#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "lcd_i2c.h"

static int show(const char *line1, const char *line2)
{
	int ret;

	ret = lcd_clear();
	if (ret != 0) {
		return ret;
	}

	ret = lcd_set_cursor(0, 0);
	if (ret != 0) {
		return ret;
	}

	ret = lcd_print(line1);
	if (ret != 0) {
		return ret;
	}

	ret = lcd_set_cursor(0, 1);
	if (ret != 0) {
		return ret;
	}

	return lcd_print(line2);
}

int main(void)
{
	int ret;

	printk("LCD application starting\n");

	ret = lcd_init();
	if (ret != 0) {
		printk("LCD init failed: %d\n", ret);
		return 0;
	}

	while (1) {
		ret = show("Hello Zephyr!", "RP2040 + I2C");
		if (ret != 0) {
			printk("LCD write failed: %d\n", ret);
			return 0;
		}
		k_msleep(3000);

		ret = show("Custom LCD", "Driver Working");
		if (ret != 0) {
			printk("LCD write failed: %d\n", ret);
			return 0;
		}
		k_msleep(3000);
	}

	return 0;
}
