/*
 * Mutex: two threads share one LCD.
 * Each thread writes both rows while holding the mutex, so the screen never
 * shows one row from thread A and the other from thread B.
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "lcd_i2c.h"

#define STACK_SIZE 1024
#define PRIORITY   5

K_MUTEX_DEFINE(lcd_mtx);

static void lcd_thread(void *p1, void *p2, void *p3)
{
	const char *name = p1;
	int period_ms = POINTER_TO_INT(p2);
	char line[17];

	while (1) {
		k_mutex_lock(&lcd_mtx, K_FOREVER);

		snprintk(line, sizeof(line), "Thread %s has LCD", name);
		lcd_set_cursor(0, 0);
		lcd_print(line);

		/* Sleep while holding the lock: the other thread must wait */
		k_msleep(500);

		snprintk(line, sizeof(line), "Line 2 from %s  ", name);
		lcd_set_cursor(0, 1);
		lcd_print(line);
		k_msleep(1000);

		k_mutex_unlock(&lcd_mtx);

		printk("Thread %s released the LCD\n", name);
		k_msleep(period_ms);
	}
}

/* Threads wait until main() has initialised the LCD */
K_THREAD_DEFINE(a_th, STACK_SIZE, lcd_thread, "A", INT_TO_POINTER(100), NULL,
		PRIORITY, 0, SYS_FOREVER_MS);
K_THREAD_DEFINE(b_th, STACK_SIZE, lcd_thread, "B", INT_TO_POINTER(200), NULL,
		PRIORITY, 0, SYS_FOREVER_MS);

int main(void)
{
	int ret = lcd_init();

	if (ret != 0) {
		printk("lcd_init failed: %d\n", ret);
		return 0;
	}

	k_thread_start(a_th);
	k_thread_start(b_th);

	return 0;
}
