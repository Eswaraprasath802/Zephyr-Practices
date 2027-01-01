#include "lcd_i2c.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>
#include <errno.h>

/* I2C controller (GPIO14 = SDA, GPIO15 = SCL on the Pico overlay) */
#define I2C_NODE DT_NODELABEL(i2c1)

static const struct device *const i2c_dev = DEVICE_DT_GET(I2C_NODE);

static uint8_t lcd_addr;

/* PCF8574 pin mapping: P0=RS P1=RW P2=EN P3=BL P4..P7=D4..D7 */
#define LCD_RS         0x01
#define LCD_EN         0x04
#define LCD_BACKLIGHT  0x08

/* HD44780 commands */
#define LCD_CLEAR_DISPLAY  0x01
#define LCD_RETURN_HOME    0x02
#define LCD_ENTRY_MODE     0x04
#define LCD_DISPLAY_CTRL   0x08
#define LCD_FUNCTION_SET   0x20
#define LCD_SET_DDRAM      0x80

#define LCD_ENTRY_LEFT     0x02
#define LCD_DISPLAY_ON     0x04
#define LCD_FUNC_4BIT      0x00
#define LCD_FUNC_2LINE     0x08
#define LCD_FUNC_5X8       0x00

static int expander_write(uint8_t data)
{
	return i2c_write(i2c_dev, &data, 1, lcd_addr);
}

/*
 * Scan the whole 7-bit address range and print every device that answers.
 * The backpack is the first responder in 0x20-0x27 (PCF8574) or
 * 0x38-0x3F (PCF8574A).
 */
static int lcd_probe(void)
{
	uint8_t bl = LCD_BACKLIGHT;
	int found = -1;
	int count = 0;
	int ret;

	for (uint8_t addr = 0x08; addr < 0x78; addr++) {
		ret = i2c_write(i2c_dev, &bl, 1, addr);
		if (ret == 0) {
			printk("I2C device at 0x%02X\n", addr);
			count++;
			if (found < 0 &&
			    ((addr >= 0x20 && addr <= 0x27) ||
			     (addr >= 0x38 && addr <= 0x3F))) {
				found = addr;
			}
		}
	}

	if (count == 0) {
		printk("I2C scan: no device answered (last error %d)\n", ret);
		return -ENODEV;
	}

	if (found < 0) {
		printk("I2C scan: devices found, but none at 0x20-0x27 / 0x38-0x3F\n");
		return -ENODEV;
	}

	lcd_addr = (uint8_t)found;
	printk("LCD backpack at 0x%02X\n", lcd_addr);
	return 0;
}

/* Latch one 4-bit nibble: EN high, then EN low */
static int lcd_write_nibble(uint8_t nibble, uint8_t rs)
{
	uint8_t data = (uint8_t)((nibble & 0x0F) << 4) | LCD_BACKLIGHT | rs;
	int ret;

	ret = expander_write(data | LCD_EN);
	if (ret != 0) {
		return ret;
	}
	k_busy_wait(2);

	ret = expander_write(data);
	if (ret != 0) {
		return ret;
	}
	k_busy_wait(50);

	return 0;
}

/* Send a full byte as two nibbles, high nibble first */
static int lcd_send(uint8_t value, uint8_t rs)
{
	int ret = lcd_write_nibble(value >> 4, rs);

	if (ret != 0) {
		return ret;
	}

	return lcd_write_nibble(value & 0x0F, rs);
}

static int lcd_command(uint8_t command)
{
	return lcd_send(command, 0);
}

static int lcd_data(uint8_t data)
{
	return lcd_send(data, LCD_RS);
}

int lcd_clear(void)
{
	int ret = lcd_command(LCD_CLEAR_DISPLAY);

	if (ret == 0) {
		k_msleep(2);
	}

	return ret;
}

int lcd_home(void)
{
	int ret = lcd_command(LCD_RETURN_HOME);

	if (ret == 0) {
		k_msleep(2);
	}

	return ret;
}

int lcd_init(void)
{
	int ret;

	if (!device_is_ready(i2c_dev)) {
		printk("i2c1 device not ready\n");
		return -ENODEV;
	}

	ret = lcd_probe();
	if (ret != 0) {
		return ret;
	}

	/* LCD needs more than 40 ms after power-up */
	k_msleep(50);

	/* Reset sequence: three 0x3 nibbles, then 0x2 to enter 4-bit mode */
	ret = lcd_write_nibble(0x03, 0);
	if (ret != 0) {
		return ret;
	}
	k_msleep(5);

	ret = lcd_write_nibble(0x03, 0);
	if (ret != 0) {
		return ret;
	}
	k_busy_wait(150);

	ret = lcd_write_nibble(0x03, 0);
	if (ret != 0) {
		return ret;
	}
	k_busy_wait(150);

	ret = lcd_write_nibble(0x02, 0);
	if (ret != 0) {
		return ret;
	}
	k_busy_wait(150);

	/* 4-bit, 2 lines, 5x8 font -> 0x28 */
	ret = lcd_command(LCD_FUNCTION_SET | LCD_FUNC_4BIT |
			  LCD_FUNC_2LINE | LCD_FUNC_5X8);
	if (ret != 0) {
		return ret;
	}

	/* Display on, cursor off, blink off -> 0x0C */
	ret = lcd_command(LCD_DISPLAY_CTRL | LCD_DISPLAY_ON);
	if (ret != 0) {
		return ret;
	}

	ret = lcd_clear();
	if (ret != 0) {
		return ret;
	}

	/* Cursor moves right, no display shift -> 0x06 */
	return lcd_command(LCD_ENTRY_MODE | LCD_ENTRY_LEFT);
}

int lcd_set_cursor(uint8_t col, uint8_t row)
{
	static const uint8_t row_offsets[] = { 0x00, 0x40, 0x14, 0x54 };

	if (row > 3 || col > 19) {
		return -EINVAL;
	}

	return lcd_command(LCD_SET_DDRAM | (row_offsets[row] + col));
}

int lcd_print(const char *text)
{
	int ret;

	while (*text) {
		ret = lcd_data((uint8_t)*text++);
		if (ret != 0) {
			return ret;
		}
	}

	return 0;
}
