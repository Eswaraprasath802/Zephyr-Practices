#include "lcd_i2c.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <string.h>

/* I2C controller */
#define I2C_NODE DT_NODELABEL(i2c1)

/* LCD I2C address */
#define LCD_ADDR 0x27

static const struct device *i2c_dev = DEVICE_DT_GET(I2C_NODE);

/* PCF8574 pin mapping */
#define LCD_RS       0x01
#define LCD_EN       0x04
#define LCD_BACKLIGHT 0x08

/* HD44780 commands */
#define LCD_CLEAR_DISPLAY  0x01
#define LCD_RETURN_HOME    0x02
#define LCD_ENTRY_MODE     0x04
#define LCD_DISPLAY_CTRL   0x08
#define LCD_FUNCTION_SET   0x20
#define LCD_SET_DDRAM      0x80

#define LCD_DISPLAY_ON     0x04
#define LCD_CURSOR_OFF     0x00
#define LCD_BLINK_OFF      0x00

#define LCD_ENTRY_LEFT     0x02

/* Write one byte to the PCF8574 */
static int expander_write(uint8_t data)
{
    return i2c_write(i2c_dev, &data, 1, LCD_ADDR);
}

/* Send one 4-bit nibble to the LCD */
static int lcd_write_nibble(uint8_t nibble, uint8_t rs)
{
    uint8_t data;

    data = ((nibble & 0x0F) << 4)
         | LCD_BACKLIGHT
         | rs;

    /* Enable HIGH */
    if (expander_write(data | LCD_EN) != 0) {
        return -EIO;
    }

    k_busy_wait(1);

    /* Enable LOW: LCD captures the nibble */
    if (expander_write(data) != 0) {
        return -EIO;
    }

    k_busy_wait(50);

    return 0;
}

/* Send a complete 8-bit command or character */
static int lcd_send(uint8_t value, uint8_t rs)
{
    int ret;

    /* First send upper nibble */
    ret = lcd_write_nibble(value >> 4, rs);
    if (ret != 0) {
        return ret;
    }

    /* Then send lower nibble */
    return lcd_write_nibble(value & 0x0F, rs);
}

/* Send LCD command: RS = 0 */
static int lcd_command(uint8_t command)
{
    return lcd_send(command, 0);
}

/* Send LCD character: RS = 1 */
static int lcd_data(uint8_t data)
{
    return lcd_send(data, LCD_RS);
}

/* Initialize LCD */
int lcd_init(void)
{
    int ret;

    if (!device_is_ready(i2c_dev)) {
        return -ENODEV;
    }

    k_msleep(50);

    /* Turn on LCD backlight */
    ret = expander_write(LCD_BACKLIGHT);
    if (ret != 0) {
        return ret;
    }

    /*
     * HD44780 initialization sequence.
     * At this stage the LCD is in 8-bit startup mode.
     * Send individual nibbles to switch it to 4-bit mode.
     */

    ret = lcd_write_nibble(0x03, 0);
    if (ret != 0) return ret;
    k_msleep(5);

    ret = lcd_write_nibble(0x03, 0);
    if (ret != 0) return ret;
    k_busy_wait(150);

    ret = lcd_write_nibble(0x03, 0);
    if (ret != 0) return ret;
    k_busy_wait(150);

    /* Switch to 4-bit mode */
    ret = lcd_write_nibble(0x02, 0);
    if (ret != 0) return ret;

    /* Configure LCD: 4-bit, 2 lines, 5x8 font */
    ret = lcd_command(LCD_FUNCTION_SET | 0x08);
    if (ret != 0) return ret;

    /* Display ON, cursor OFF, blink OFF */
    ret = lcd_command(LCD_DISPLAY_CTRL |
                      LCD_DISPLAY_ON |
                      LCD_CURSOR_OFF |
                      LCD_BLINK_OFF);
    if (ret != 0) return ret;

    /* Clear display */
    ret = lcd_clear();
    if (ret != 0) return ret;

    /* Set entry mode */
    ret = lcd_command(LCD_ENTRY_MODE | LCD_ENTRY_LEFT);
    if (ret != 0) return ret;

    return 0;
}

/* Clear LCD */
int lcd_clear(void)
{
    int ret = lcd_command(LCD_CLEAR_DISPLAY);

    if (ret == 0) {
        k_msleep(2);
    }

    return ret;
}

/* Move cursor to home */
int lcd_home(void)
{
    int ret = lcd_command(LCD_RETURN_HOME);

    if (ret == 0) {
        k_msleep(2);
    }

    return ret;
}

/* Set cursor position */
int lcd_set_cursor(uint8_t col, uint8_t row)
{
    static const uint8_t row_offsets[] = {
        0x00, 0x40, 0x14, 0x54
    };

    if (row > 3 || col > 19) {
        return -EINVAL;
    }

    return lcd_command(LCD_SET_DDRAM |
                       (row_offsets[row] + col));
}

/* Print a string */
int lcd_print(const char *text)
{
    int ret;

    while (*text) {
        ret = lcd_data((uint8_t)*text);

        if (ret != 0) {
            return ret;
        }

        text++;
    }

    return 0;
}