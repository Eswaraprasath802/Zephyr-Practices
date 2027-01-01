/* Counting semaphore: four workers share three slots, main() shows the free count */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "lcd_i2c.h"

#define STACK_SIZE 1024
#define PRIORITY   5
#define SLOTS      3

K_SEM_DEFINE(slot_sem, SLOTS, SLOTS);

static void worker_thread(void *p1, void *p2, void *p3)
{
	int id = POINTER_TO_INT(p1);

	while (1) {
		k_sem_take(&slot_sem, K_FOREVER);
		printk("worker %d took a slot\n", id);
		k_msleep(1000 + id * 700);

		k_sem_give(&slot_sem);
		printk("worker %d gave a slot\n", id);
		k_msleep(500 + id * 400);
	}
}

/* Workers wait until main() has initialised the LCD */
K_THREAD_DEFINE(w1_th, STACK_SIZE, worker_thread, INT_TO_POINTER(1), NULL, NULL,
		PRIORITY, 0, SYS_FOREVER_MS);
K_THREAD_DEFINE(w2_th, STACK_SIZE, worker_thread, INT_TO_POINTER(2), NULL, NULL,
		PRIORITY, 0, SYS_FOREVER_MS);
K_THREAD_DEFINE(w3_th, STACK_SIZE, worker_thread, INT_TO_POINTER(3), NULL, NULL,
		PRIORITY, 0, SYS_FOREVER_MS);
K_THREAD_DEFINE(w4_th, STACK_SIZE, worker_thread, INT_TO_POINTER(4), NULL, NULL,
		PRIORITY, 0, SYS_FOREVER_MS);

int main(void)
{
	char line[17];
	int ret = lcd_init();

	if (ret != 0) {
		printk("lcd_init failed: %d\n", ret);
		return 0;
	}

	lcd_print("Counting sem");
	k_thread_start(w1_th);
	k_thread_start(w2_th);
	k_thread_start(w3_th);
	k_thread_start(w4_th);

	while (1) {
		snprintk(line, sizeof(line), "Free slots: %u/%d",
			 k_sem_count_get(&slot_sem), SLOTS);
		lcd_set_cursor(0, 1);
		lcd_print(line);
		k_msleep(100);
	}

	return 0;
}
