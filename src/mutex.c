/* Mutex: two threads share one counter and one LCD */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "lcd_i2c.h"

#define STACK_SIZE 1024
#define PRIORITY   5

K_MUTEX_DEFINE(lcd_mtx);

static unsigned int total; /* protected by lcd_mtx */

static void writer_thread(void *p1, void *p2, void *p3)
{
	const char *name = p1;
	int row = POINTER_TO_INT(p2);
	int period_ms = POINTER_TO_INT(p3);
	char line[17];

	while (1) {
		k_mutex_lock(&lcd_mtx, K_FOREVER);
		total = (total + 1) % 1000;
		snprintk(line, sizeof(line), "Thread %s: %03u", name, total);
		lcd_set_cursor(0, row);
		lcd_print(line);
		k_mutex_unlock(&lcd_mtx);

		printk("%s\n", line);
		k_msleep(period_ms);
	}
}

/* Writers wait until main() has initialised the LCD */
K_THREAD_DEFINE(a_th, STACK_SIZE, writer_thread, "A", INT_TO_POINTER(0),
		INT_TO_POINTER(700), PRIORITY, 0, SYS_FOREVER_MS);
K_THREAD_DEFINE(b_th, STACK_SIZE, writer_thread, "B", INT_TO_POINTER(1),
		INT_TO_POINTER(1100), PRIORITY, 0, SYS_FOREVER_MS);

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
