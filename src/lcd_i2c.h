#ifndef LCD_I2C_H
#define LCD_I2C_H

#include <stdint.h>

int lcd_init(void);
int lcd_clear(void);
int lcd_home(void);
int lcd_set_cursor(uint8_t col, uint8_t row);
int lcd_print(const char *text);

#endif