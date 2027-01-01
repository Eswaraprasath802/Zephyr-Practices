#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#define UART_NODE DT_NODELABEL(uart1)

const struct device *uart_dev = DEVICE_DT_GET(UART_NODE);

int main(void)
{
    if (!device_is_ready(uart_dev)) {
        return 0;
    }

    const char *message = "UART1 is ready!\r\n";

    /* Send the startup message */
    while (*message) {
        uart_poll_out(uart_dev, *message);
        message++;
    }

    unsigned char received_char;

    while (1) {
        /* Check whether a character has arrived */
        if (uart_poll_in(uart_dev, &received_char) == 0) {

            /* Send the received character back */
            uart_poll_out(uart_dev, received_char);
        }

        k_msleep(1);
    }

    return 0;
}