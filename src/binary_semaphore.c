/* Binary semaphore: a timer signals every second, main() waits and updates the LCD */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "lcd_i2c.h"

K_SEM_DEFINE(event_sem, 0, 1);

static void timer_handler(struct k_timer *timer)
{
	k_sem_give(&event_sem);
}

K_TIMER_DEFINE(event_timer, timer_handler, NULL);

int main(void)
{
	unsigned int events = 0;
	char line[17];
	int ret = lcd_init();

	if (ret != 0) {
		printk("lcd_init failed: %d\n", ret);
		return 0;
	}

	lcd_print("Binary semaphore");
	k_timer_start(&event_timer, K_SECONDS(1), K_SECONDS(1));

	while (1) {
		k_sem_take(&event_sem, K_FOREVER);
		events = (events + 1) % 1000;

		snprintk(line, sizeof(line), "Events: %03u", events);
		lcd_set_cursor(0, 1);
		lcd_print(line);
		printk("%s\n", line);
	}

	return 0;
}
