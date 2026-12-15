#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

/* Register logging module */
LOG_MODULE_REGISTER(sensor_demo, LOG_LEVEL_INF);

#define GLED_NODE DT_NODELABEL(gled)

static const struct gpio_dt_spec gled =
    GPIO_DT_SPEC_GET(GLED_NODE, gpios);

/* Message format */
struct sensor_msg {
    uint8_t  id;
    uint32_t ts;
    int32_t  value;
};

/* Message queue: 8 messages, 4-byte aligned */
K_MSGQ_DEFINE(sensor_q, sizeof(struct sensor_msg), 8, 4);

/* Producer configuration */
struct producer_cfg {
    uint8_t id;
    uint32_t period_ms;
};

static const struct producer_cfg soil_cfg = {
    .id = 1,
    .period_ms = 500
};

static const struct producer_cfg ldr_cfg = {
    .id = 2,
    .period_ms = 300
};

/* Producer thread */
static void producer(void *p1, void *p2, void *p3)
{
    const struct producer_cfg *cfg = p1;
    uint32_t count = 0;

    while (1) {

        struct sensor_msg msg = {
            .id = cfg->id,
            .ts = k_uptime_get_32(),
            .value = 500 + (count++ * 37) % 200
        };

        /* Send message to queue */
        int ret = k_msgq_put(&sensor_q, &msg, K_MSEC(10));

        if (ret != 0) {
            LOG_WRN("Producer %u: queue full, message dropped",
                    cfg->id);
        }

        k_msleep(cfg->period_ms);
    }
}

/* Consumer thread */
static void consumer(void *p1, void *p2, void *p3)
{
    struct sensor_msg msg;

    int ret = gpio_pin_configure_dt(&gled, GPIO_OUTPUT_INACTIVE);

    if (ret != 0) {
        LOG_ERR("LED configuration failed: %d", ret);
        return;
    }

    LOG_INF("Consumer started");

    while (1) {

        /* Wait until a message arrives */
        k_msgq_get(&sensor_q, &msg, K_FOREVER);

        gpio_pin_toggle_dt(&gled);

        LOG_INF("[%u ms] Sensor %u = %d (queued: %u)",
                msg.ts,
                msg.id,
                msg.value,
                k_msgq_num_used_get(&sensor_q));
    }
}

/* Main application */
int main(void)
{
    LOG_INF("Message passing demo started");

    return 0;
}

/* Thread definitions */
K_THREAD_DEFINE(soil_th, 1024,
                producer, (void *)&soil_cfg,
                NULL, NULL, 5, 0, 0);

K_THREAD_DEFINE(ldr_th, 1024,
                producer, (void *)&ldr_cfg,
                NULL, NULL, 5, 0, 0);

K_THREAD_DEFINE(cons_th, 1024,
                consumer, NULL,
                NULL, NULL, 4, 0, 0);