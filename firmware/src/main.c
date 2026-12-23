#include <errno.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/lora.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>

static const struct device *const radio = DEVICE_DT_GET(DT_ALIAS(lora0));
static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static struct lora_modem_config listen_config = {
	.frequency = 869618000,
	.bandwidth = BW_62_KHZ,
	.datarate = SF_8,
	.coding_rate = CR_4_5,
	.preamble_len = 32,
	.tx = false,
	.public_network = false,
	.packet_crc_disable = false,
};

struct rx_status {
	uint32_t frames;
	uint16_t last_bytes;
	int16_t last_rssi_dbm;
	int8_t last_snr_db;
};

static struct k_spinlock status_lock;
static struct rx_status rx_status;

static void receive_frame(const struct device *dev, uint8_t *data,
			  uint16_t size, int16_t rssi, int8_t snr,
			  void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	if (data == NULL || size == 0) {
		return;
	}

	k_spinlock_key_t key = k_spin_lock(&status_lock);

	rx_status.frames++;
	rx_status.last_bytes = size;
	rx_status.last_rssi_dbm = rssi;
	rx_status.last_snr_db = snr;

	k_spin_unlock(&status_lock, key);
}

int main(void)
{
	int config_result = -ENODEV;
	int rx_result = -ENODEV;

	const bool radio_ready = device_is_ready(radio);

	if (radio_ready) {
		config_result = lora_config(radio, &listen_config);
		if (config_result == 0) {
			rx_result = lora_recv_async(radio, receive_frame, NULL);
		}
	}

	while (true) {
		uint32_t dtr = 0;

		if (device_is_ready(console)
		    && uart_line_ctrl_get(console, UART_LINE_CTRL_DTR, &dtr) == 0
		    && dtr != 0) {
			k_spinlock_key_t key = k_spin_lock(&status_lock);
			const struct rx_status status = rx_status;
			k_spin_unlock(&status_lock, key);

			printk("Mesh-Finder stage=2 mode=rx-only t_ms=%u ready=%d config=%d rx=%d frames=%u",
			       k_uptime_get_32(), radio_ready, config_result, rx_result,
			       status.frames);
			if (status.last_bytes != 0) {
				printk(" last_bytes=%u rssi_dbm=%d snr_db=%d",
				       status.last_bytes, status.last_rssi_dbm, status.last_snr_db);
			}
			printk("\n");
		}
		k_sleep(K_SECONDS(5));
	}
}
