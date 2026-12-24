#include "board_power.h"

#include <errno.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/poweroff.h>

#define POWER_PINS DT_PATH(zephyr_user)

static const struct gpio_dt_spec fem_ctx = GPIO_DT_SPEC_GET(POWER_PINS, fem_ctx_gpios);
static const struct gpio_dt_spec fem_supply = GPIO_DT_SPEC_GET(POWER_PINS, fem_supply_gpios);
static const struct device *const gnss_power = DEVICE_DT_GET(DT_NODELABEL(gnss_power));
static const struct gpio_dt_spec gnss_reset = GPIO_DT_SPEC_GET(POWER_PINS, gnss_reset_gpios);
static const struct gpio_dt_spec panel_supply = GPIO_DT_SPEC_GET(POWER_PINS, panel_supply_gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);
static const struct gpio_dt_spec radio_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lora0), reset_gpios);
static const struct gpio_dt_spec battery_divider =
	GPIO_DT_SPEC_GET(POWER_PINS, battery_divider_gpios);
static const struct adc_dt_spec battery_adc = ADC_DT_SPEC_GET(POWER_PINS);
static atomic_t battery_mv;

static void sample_battery(void *unused1, void *unused2, void *unused3)
{
	ARG_UNUSED(unused1);
	ARG_UNUSED(unused2);
	ARG_UNUSED(unused3);

	if (!adc_is_ready_dt(&battery_adc) || !gpio_is_ready_dt(&battery_divider) ||
	    gpio_pin_configure_dt(&battery_divider, GPIO_OUTPUT_INACTIVE) != 0 ||
	    adc_channel_setup_dt(&battery_adc) != 0) {
		return;
	}

	int16_t sample;
	struct adc_sequence sequence = {.buffer = &sample, .buffer_size = sizeof(sample)};

	if (adc_sequence_init_dt(&battery_adc, &sequence) != 0) {
		return;
	}
	while (true) {
		int rc = gpio_pin_set_dt(&battery_divider, 1);
		int32_t millivolts = 0;

		if (rc == 0) {
			k_msleep(10); /* Let the switched divider settle. */
			rc = adc_read_dt(&battery_adc, &sequence);
			(void)gpio_pin_set_dt(&battery_divider, 0);
		}
		if (rc == 0) {
			millivolts = sample;
			rc = adc_raw_to_millivolts_dt(&battery_adc, &millivolts);
		}
		/* Heltec V0.2 uses a 390 kOhm / 100 kOhm divider. */
		atomic_set(&battery_mv, rc == 0 && millivolts > 0 ?
			   DIV_ROUND_CLOSEST(millivolts * 49, 10) : 0);
		k_sleep(K_SECONDS(5));
	}
}

K_THREAD_DEFINE(battery_sampler, 1024, sample_battery, NULL, NULL, NULL,
		K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);

int board_battery_mv(void)
{
	return atomic_get(&battery_mv);
}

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

int board_gnss_start(void)
{
	if (!device_is_ready(gnss_power) || !regulator_is_enabled(gnss_power) ||
	    !gpio_is_ready_dt(&gnss_reset)) {
		return -ENODEV;
	}

	/* NCS treats a fixed boot-on regulator as already enabled. Enforce the
	 * ZephCore board's settle time before releasing the boot reset hold. */
	k_usleep(DT_PROP(DT_NODELABEL(gnss_power), startup_delay_us));
	return gpio_pin_set_dt(&gnss_reset, 0);
}

int board_arm_wake(void)
{
	const int pressed = gpio_pin_get_dt(&button);

	if (pressed != 0) {
		return pressed < 0 ? pressed : -EBUSY;
	}
	return gpio_pin_interrupt_configure_dt(&button, GPIO_INT_LEVEL_ACTIVE);
}

int board_park_rf_display(void)
{
	const int radio = gpio_pin_configure_dt(&radio_reset, GPIO_OUTPUT_ACTIVE);
	const int fem = gpio_pin_set_dt(&fem_supply, 0);
	const int panel = gpio_pin_set_dt(&panel_supply, 0);

	return radio != 0 ? radio : (fem != 0 ? fem : panel);
}

void board_power_off(void)
{
	gpio_pin_set_dt(&battery_divider, 0);
	board_park_rf_display();
	gpio_pin_set_dt(&gnss_reset, 1);
	if (device_is_ready(gnss_power)) {
		regulator_disable(gnss_power);
	}
	sys_poweroff();
}
