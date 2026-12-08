#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <stdint.h>
#include <stdbool.h>

/* I2C controller */
#define I2C_NODE DT_NODELABEL(i2c1)

/* LCD configuration */
#define LCD_ADDR      0x27
#define LCD_BACKLIGHT 0x08
#define LCD_ENABLE    0x04
#define LCD_RS        0x01

static const struct device *i2c_dev =
    DEVICE_DT_GET(I2C_NODE);


/* Send one byte to the PCF8574 */
static int expander_write(uint8_t data)
{
    return i2c_write(i2c_dev, &data, 1, LCD_ADDR);
}


/* Send one 4-bit nibble to the LCD */
static int lcd_write_nibble(uint8_t nibble, bool rs)
{
    uint8_t data = (nibble & 0xF0) | LCD_BACKLIGHT;

    if (rs) {
        data |= LCD_RS;
    }

    /* Enable pulse HIGH */
    int ret = expander_write(data | LCD_ENABLE);
    if (ret < 0) {
        return ret;
    }

    k_busy_wait(1);

    /* Enable pulse LOW */
    ret = expander_write(data);
    if (ret < 0) {
        return ret;
    }

    k_busy_wait(50);

    return 0;
}


/* Send one complete 8-bit command or data byte */
static int lcd_send(uint8_t value, bool rs)
{
    int ret;

    /* Higher 4 bits first */
    ret = lcd_write_nibble(value & 0xF0, rs);
    if (ret < 0) {
        return ret;
    }

    /* Lower 4 bits next */
    ret = lcd_write_nibble((value << 4) & 0xF0, rs);
    if (ret < 0) {
        return ret;
    }

    return 0;
}


/* Send LCD command */
static int lcd_command(uint8_t command)
{
    int ret = lcd_send(command, false);

    if (command == 0x01 || command == 0x02) {
        k_msleep(2);
    }

    return ret;
}


/* Send one character */
static int lcd_data(uint8_t data)
{
    return lcd_send(data, true);
}


/* Initialize LCD in 4-bit mode */
static int lcd_init(void)
{
    k_msleep(50);

    /* LCD initialization sequence */
    int ret = lcd_write_nibble(0x30, false);
    if (ret < 0) return ret;
    k_msleep(5);

    ret = lcd_write_nibble(0x30, false);
    if (ret < 0) return ret;
    k_busy_wait(150);

    ret = lcd_write_nibble(0x30, false);
    if (ret < 0) return ret;
    k_busy_wait(150);

    ret = lcd_write_nibble(0x20, false);
    if (ret < 0) return ret;
    k_busy_wait(150);

    /* 4-bit mode, 2 lines, 5x8 font */
    ret = lcd_command(0x28);
    if (ret < 0) return ret;

    /* Display ON, cursor OFF */
    ret = lcd_command(0x0C);
    if (ret < 0) return ret;

    /* Entry mode */
    ret = lcd_command(0x06);
    if (ret < 0) return ret;

    /* Clear display */
    ret = lcd_command(0x01);
    if (ret < 0) return ret;

    return 0;
}


/* Write a string */
static int lcd_print(const char *str)
{
    while (*str) {
        int ret = lcd_data(*str++);
        if (ret < 0) {
            return ret;
        }
    }

    return 0;
}


int main(void)
{
    if (!device_is_ready(i2c_dev)) {
        return 0;
    }

    if (lcd_init() < 0) {
        return 0;
    }

    lcd_print("Hello Zephyr!");

    return 0;
}