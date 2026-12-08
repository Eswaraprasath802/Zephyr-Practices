#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "lcd_i2c.h"

int main(void)
{
    int ret;

    printk("LCD application starting\n");

    ret = lcd_init();

    if (ret != 0) {
        printk("LCD initialization failed: %d\n", ret);
        return 0;
    }

    while (1) {
        lcd_clear();

        lcd_set_cursor(0, 0);
        lcd_print("Hello Zephyr!");

        lcd_set_cursor(0, 1);
        lcd_print("RP2040 + I2C");

        k_msleep(3000);

        lcd_clear();

        lcd_set_cursor(0, 0);
        lcd_print("Custom LCD");

        lcd_set_cursor(0, 1);
        lcd_print("Driver Working");

        k_msleep(3000);
    }

    return 0;
}