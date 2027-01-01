#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/sys/printk.h>

#define MCP3002_NODE DT_NODELABEL(spi1)
/* SPI1: RX=GPIO8 (MISO), CSn=GPIO9, SCK=GPIO10, TX=GPIO11 (MOSI) */
static const struct device *const spi_dev = DEVICE_DT_GET(MCP3002_NODE);

/*
 * The RP2040 SPI driver only supports 8-bit words, so one conversion is
 * two bytes. Mode 3 (CPOL=1, CPHA=1) keeps the hardware CSn low across
 * both bytes. 1 MHz is within the MCP3002 limit (1.2 MHz at 2.7 V).
 */
static const struct spi_config spi_cfg = {
	.frequency = 1000000,
	.operation = SPI_OP_MODE_CONTROLLER | SPI_WORD_SET(8) | SPI_TRANSFER_MSB |
		     SPI_MODE_CPOL | SPI_MODE_CPHA,
};

/* Single-ended read of channel 0 or 1; returns 0 and a 10-bit value */
static int mcp3002_read(uint8_t channel, uint16_t *value)
{
	/*
	 * Byte 0: 0 | START | SGL/DIFF=1 | ODD(channel) | MSBF=1 | 000
	 *   CH0 = 0x68, CH1 = 0x78. Byte 1 is a dummy 0x00 to clock out the result.
	 */
	uint8_t tx_data[2] = { (uint8_t)(0x68 | ((channel & 1) << 4)), 0x00 };
	uint8_t rx_data[2] = { 0 };

	struct spi_buf tx_buf = { .buf = tx_data, .len = sizeof(tx_data) };
	struct spi_buf rx_buf = { .buf = rx_data, .len = sizeof(rx_data) };
	const struct spi_buf_set tx = { .buffers = &tx_buf, .count = 1 };
	const struct spi_buf_set rx = { .buffers = &rx_buf, .count = 1 };

	int ret = spi_transceive(spi_dev, &spi_cfg, &tx, &rx);

	if (ret != 0) {
		return ret;
	}

	/* Result: B9 B8 in the low 2 bits of byte 0, B7..B0 in byte 1 */
	*value = ((uint16_t)(rx_data[0] & 0x03) << 8) | rx_data[1];
	return 0;
}

int main(void)
{
	uint16_t ch0;
	uint16_t ch1;

	if (!device_is_ready(spi_dev)) {
		printk("SPI1 not ready\n");
		return 0;
	}

	printk("MCP3002 SPI demo (3.3 V reference)\n");

	while (1) {
		int r0 = mcp3002_read(0, &ch0);
		int r1 = mcp3002_read(1, &ch1);

		if (r0 == 0 && r1 == 0) {
			printk("CH0: %4u (%4u mV)   CH1: %4u (%4u mV)\n",
			       ch0, (unsigned int)(ch0 * 3300U / 1024U),
			       ch1, (unsigned int)(ch1 * 3300U / 1024U));
		} else {
			printk("SPI read failed: %d %d\n", r0, r1);
		}

		k_msleep(1000);
	}

	return 0;
}