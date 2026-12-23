#include "board_power.h"

#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/poweroff.h>

#define POWER_PINS DT_PATH(zephyr_user)

static const struct gpio_dt_spec fem_ctx = GPIO_DT_SPEC_GET(POWER_PINS, fem_ctx_gpios);
static const struct gpio_dt_spec fem_supply = GPIO_DT_SPEC_GET(POWER_PINS, fem_supply_gpios);
static const struct gpio_dt_spec gnss_supply = GPIO_DT_SPEC_GET(POWER_PINS, gnss_supply_gpios);
static const struct gpio_dt_spec gnss_reset = GPIO_DT_SPEC_GET(POWER_PINS, gnss_reset_gpios);
static const struct gpio_dt_spec panel_supply = GPIO_DT_SPEC_GET(POWER_PINS, panel_supply_gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);
static const struct gpio_dt_spec radio_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lora0), reset_gpios);

int board_radio_path_init(void)
{
	return gpio_is_ready_dt(&fem_ctx) ? gpio_pin_configure_dt(&fem_ctx, GPIO_OUTPUT_INACTIVE) :
		-ENODEV;
}

int board_radio_tx_path(bool transmit)
{
	/* SX1262 DIO2 already switches TX/RX. CTX bypasses the receive LNA in TX. */
	return gpio_pin_set_dt(&fem_ctx, transmit);
}

int board_arm_wake(void)
{
	const int pressed = gpio_pin_get_dt(&button);

	if (pressed != 0) {
		return pressed < 0 ? pressed : -EBUSY;
	}
	return gpio_pin_interrupt_configure_dt(&button, GPIO_INT_LEVEL_ACTIVE);
}

void board_power_off(void)
{
	gpio_pin_configure_dt(&radio_reset, GPIO_OUTPUT_ACTIVE);
	gpio_pin_set_dt(&fem_supply, 0);
	gpio_pin_set_dt(&gnss_reset, 1);
	gpio_pin_set_dt(&gnss_supply, 0);
	gpio_pin_set_dt(&panel_supply, 0);
	sys_poweroff();
}
