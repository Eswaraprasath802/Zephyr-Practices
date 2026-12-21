/*
 * Binary semaphore, counting semaphore and mutex on a 16x2 I2C LCD
 *
 * Row 0: a timer gives a binary semaphore every second, one thread takes it
 * Row 1: four workers share three slots of a counting semaphore
 * A mutex lets only one thread write to the LCD at a time
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "lcd_i2c.h"

#define STACK_SIZE 1024
#define PRIORITY   5
#define SLOTS      3

K_SEM_DEFINE(event_sem, 0, 1);         /* binary */
K_SEM_DEFINE(slot_sem, SLOTS, SLOTS);  /* counting */
K_MUTEX_DEFINE(lcd_mtx);

static void timer_handler(struct k_timer *timer)
{
	k_sem_give(&event_sem);
}

K_TIMER_DEFINE(event_timer, timer_handler, NULL);

/* Caller must hold lcd_mtx: cursor move and print must not be split */
static void lcd_line(uint8_t row, const char *text)
{
	if (lcd_set_cursor(0, row) != 0 || lcd_print(text) != 0) {
		printk("LCD write failed\n");
	}
}

static void binary_thread(void *p1, void *p2, void *p3)
{
	unsigned int events = 0;
	char line[17];

	while (1) {
		k_sem_take(&event_sem, K_FOREVER);
		events = (events + 1) % 1000;
		snprintk(line, sizeof(line), "BIN events: %03u", events);

		k_mutex_lock(&lcd_mtx, K_FOREVER);
		lcd_line(0, line);
		k_mutex_unlock(&lcd_mtx);
	}
}

static void show_free_slots(void)
{
	char line[17];

	k_mutex_lock(&lcd_mtx, K_FOREVER);
	/* Read the count inside the lock so the LCD never shows an old value */
	snprintk(line, sizeof(line), "CNT free: %u/%d",
		 k_sem_count_get(&slot_sem), SLOTS);
	lcd_line(1, line);
	k_mutex_unlock(&lcd_mtx);
}

static void worker_thread(void *p1, void *p2, void *p3)
{
	int id = POINTER_TO_INT(p1);

	while (1) {
		k_sem_take(&slot_sem, K_FOREVER);
		printk("worker %d took a slot\n", id);
		show_free_slots();
		k_msleep(1000 + id * 700);

		k_sem_give(&slot_sem);
		printk("worker %d gave a slot\n", id);
		show_free_slots();
		k_msleep(500 + id * 400);
	}
}

/* SYS_FOREVER_MS: threads wait until main() has initialised the LCD */
K_THREAD_DEFINE(bin_th, STACK_SIZE, binary_thread, NULL, NULL, NULL,
		PRIORITY, 0, SYS_FOREVER_MS);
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
	int ret = lcd_init();

	if (ret != 0) {
		printk("lcd_init failed: %d\n", ret);
		return 0;
	}

	k_thread_start(bin_th);
	k_thread_start(w1_th);
	k_thread_start(w2_th);
	k_thread_start(w3_th);
	k_thread_start(w4_th);
	k_timer_start(&event_timer, K_SECONDS(1), K_SECONDS(1));

	return 0;
}
