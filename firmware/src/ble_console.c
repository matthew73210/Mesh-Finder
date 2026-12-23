#include "ble_console.h"

#include <errno.h>
#include <string.h>

#include <bluetooth/services/nus.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

struct console_line {
	uint32_t session;
	char text[CONSOLE_LINE_SIZE];
};

K_MSGQ_DEFINE(ble_lines, sizeof(struct console_line), 16, 4);

static struct k_spinlock link_lock;
static struct bt_conn *peer;
static uint32_t generation;
static bool subscribed;
static bool authenticated;
static atomic_t pairing_code = ATOMIC_INIT(-1);
static atomic_t dropped_lines;

static const struct bt_data advertising[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_NUS_VAL),
};

static const struct bt_data scan_response[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void start_advertising(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(advertise_work, start_advertising);

static void start_advertising(struct k_work *work)
{
	ARG_UNUSED(work);

	const int rc = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, advertising,
				       ARRAY_SIZE(advertising), scan_response,
				       ARRAY_SIZE(scan_response));

	if (rc != 0 && rc != -EALREADY) {
		printk("BLE advertising error=%d\n", rc);
		k_work_reschedule(&advertise_work, K_SECONDS(1));
	}
}

static void connected(struct bt_conn *conn, uint8_t error)
{
	if (error == 0) {
		k_spinlock_key_t key = k_spin_lock(&link_lock);

		peer = bt_conn_ref(conn);
		k_spin_unlock(&link_lock, key);
	}
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(reason);

	k_spinlock_key_t key = k_spin_lock(&link_lock);
	struct bt_conn *previous = peer;

	peer = NULL;
	subscribed = false;
	authenticated = false;
	k_spin_unlock(&link_lock, key);
	atomic_set(&pairing_code, -1);
	if (previous != NULL) {
		bt_conn_unref(previous);
	}
}

static void recycled(void)
{
	k_work_reschedule(&advertise_work, K_NO_WAIT);
}

static void security_changed(struct bt_conn *conn, bt_security_t level, enum bt_security_err err)
{
	ARG_UNUSED(conn);

	k_spinlock_key_t key = k_spin_lock(&link_lock);

	authenticated = err == BT_SECURITY_ERR_SUCCESS && level >= BT_SECURITY_L3;
	k_spin_unlock(&link_lock, key);
	atomic_set(&pairing_code, -1);
}

BT_CONN_CB_DEFINE(console_link) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = recycled,
	.security_changed = security_changed,
};

static void passkey_display(struct bt_conn *conn, unsigned int passkey)
{
	ARG_UNUSED(conn);
	atomic_set(&pairing_code, passkey);
}

static void pairing_cancel(struct bt_conn *conn)
{
	ARG_UNUSED(conn);
	atomic_set(&pairing_code, -1);
}

static const struct bt_conn_auth_cb auth_callbacks = {
	.passkey_display = passkey_display,
	.cancel = pairing_cancel,
};

static void notify_changed(enum bt_nus_send_status status)
{
	k_spinlock_key_t key = k_spin_lock(&link_lock);
	bool enabled = status == BT_NUS_SEND_STATUS_ENABLED;

	if (enabled && !subscribed) {
		if (++generation == 0) {
			++generation;
		}
	}
	subscribed = enabled;
	k_spin_unlock(&link_lock, key);
}

static struct bt_nus_cb nus_callbacks = {
	.send_enabled = notify_changed,
};

static void send_lines(void *unused1, void *unused2, void *unused3)
{
	ARG_UNUSED(unused1);
	ARG_UNUSED(unused2);
	ARG_UNUSED(unused3);

	while (true) {
		struct console_line line;

		k_msgq_get(&ble_lines, &line, K_FOREVER);
		k_spinlock_key_t key = k_spin_lock(&link_lock);
		struct bt_conn *conn = NULL;

		if (peer != NULL && authenticated && subscribed && line.session == generation) {
			conn = bt_conn_ref(peer);
		}
		k_spin_unlock(&link_lock, key);
		if (conn == NULL) {
			atomic_inc(&dropped_lines);
			continue;
		}
		const size_t length = strlen(line.text);
		size_t offset = 0;

		while (offset < length) {
			const uint16_t mtu = bt_gatt_get_mtu(conn);

			if (mtu <= 3) {
				atomic_inc(&dropped_lines);
				break;
			}
			const size_t chunk = MIN(length - offset, (size_t)mtu - 3);

			if (bt_nus_send(conn, (const uint8_t *)line.text + offset, chunk) != 0) {
				atomic_inc(&dropped_lines);
				break;
			}
			offset += chunk;
		}
		bt_conn_unref(conn);
	}
}

K_THREAD_DEFINE(ble_output, 1536, send_lines, NULL, NULL, NULL,
		K_PRIO_PREEMPT(8), 0, 0);

int ble_console_init(void)
{
	int rc = bt_conn_auth_cb_register(&auth_callbacks);

	if (rc == 0) {
		rc = bt_nus_init(&nus_callbacks);
	}
	if (rc == 0) {
		rc = bt_enable(NULL);
	}
	if (rc == 0) {
		k_work_schedule(&advertise_work, K_NO_WAIT);
	}
	return rc;
}

uint32_t ble_console_session(void)
{
	k_spinlock_key_t key = k_spin_lock(&link_lock);
	const uint32_t session = peer != NULL && authenticated && subscribed ? generation : 0;

	k_spin_unlock(&link_lock, key);
	return session;
}

bool ble_console_passkey(unsigned int *passkey)
{
	const atomic_val_t code = atomic_get(&pairing_code);

	if (code < 0) {
		return false;
	}
	*passkey = (unsigned int)code;
	return true;
}

void ble_console_write(uint32_t session, const char *line)
{
	struct console_line entry = {.session = session};

	strncpy(entry.text, line, sizeof(entry.text) - 1);
	if (k_msgq_put(&ble_lines, &entry, K_NO_WAIT) != 0) {
		atomic_inc(&dropped_lines);
	}
}

long ble_console_drops(void)
{
	return (long)atomic_get(&dropped_lines);
}
