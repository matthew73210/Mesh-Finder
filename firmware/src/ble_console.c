#include "ble_console.h"

#include <errno.h>
#include <zephyr/kernel.h>

#if defined(CONFIG_BT)

#include <string.h>

#include <bluetooth/services/nus.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/sys/printk.h>

struct console_line {
	uint32_t session;
	char text[CONSOLE_LINE_SIZE];
};

K_MSGQ_DEFINE(ble_lines, sizeof(struct console_line), 32, 4);
K_MSGQ_DEFINE(ble_commands, sizeof(struct console_command), 4, 4);
K_SEM_DEFINE(pairing_changed, 0, 1);

static struct k_spinlock link_lock;
static struct bt_conn *peer;
static uint32_t generation;
static bool subscribed;
static bool authenticated;
static atomic_t pairing_code = ATOMIC_INIT(-1);
static atomic_t dropped_lines;
static atomic_t pending_lines;
static atomic_t dropped_commands;

#ifdef CONFIG_MESH_FINDER_PAIRING_DEBUG
struct pairing_event {
	const char *format;
	int value;
	int extra;
};

K_MSGQ_DEFINE(pairing_events, sizeof(struct pairing_event), 16, 4);
static atomic_t pairing_event_drops;

static void trace_pairing(const char *format, int value, int extra)
{
	const struct pairing_event event = {format, value, extra};

	if (k_msgq_put(&pairing_events, &event, K_NO_WAIT) != 0) {
		atomic_inc(&pairing_event_drops);
	}
}

void ble_console_print_pairing_events(void)
{
	struct pairing_event event;

	while (k_msgq_get(&pairing_events, &event, K_NO_WAIT) == 0) {
		printk(event.format, event.value, event.extra);
	}
	const long drops = (long)atomic_set(&pairing_event_drops, 0);

	if (drops != 0) {
		printk("BLE pairing_events_dropped=%ld\n", drops);
	}
}
#else
#define trace_pairing(format, value, extra) do { } while (0)

void ble_console_print_pairing_events(void)
{
}
#endif

static void set_passkey(int passkey)
{
	atomic_set(&pairing_code, passkey);
	k_sem_give(&pairing_changed);
}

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
	trace_pairing("BLE connected error=%d\n", error, 0);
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
	set_passkey(-1);
	trace_pairing("BLE disconnected reason=%d\n", reason, 0);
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
	trace_pairing("BLE security_changed level=%d error=%d\n", level, err);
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
	trace_pairing("BLE passkey_display pin=%06d\n", (int)passkey, 0);
	set_passkey((int)passkey);
}

static void pairing_cancel(struct bt_conn *conn)
{
	ARG_UNUSED(conn);
	trace_pairing("BLE pairing_cancel\n", 0, 0);
	set_passkey(-1);
}

#ifdef CONFIG_MESH_FINDER_PAIRING_DEBUG
static enum bt_security_err trace_pairing_request(struct bt_conn *conn,
						 const struct bt_conn_pairing_feat *const feat)
{
	ARG_UNUSED(conn);
	trace_pairing("BLE pairing_request io=%d auth_req=%d\n",
		      feat->io_capability, feat->auth_req);
	return BT_SECURITY_ERR_SUCCESS;
}
#endif

static const struct bt_conn_auth_cb auth_callbacks = {
#ifdef CONFIG_MESH_FINDER_PAIRING_DEBUG
	.pairing_accept = trace_pairing_request,
#endif
	.passkey_display = passkey_display,
	.cancel = pairing_cancel,
};

static void pairing_complete(struct bt_conn *conn, bool bonded)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(bonded);
	trace_pairing("BLE pairing_complete bonded=%d\n", bonded, 0);
	set_passkey(-1);
}

static void pairing_failed(struct bt_conn *conn, enum bt_security_err reason)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(reason);
	trace_pairing("BLE pairing_failed reason=%d\n", reason, 0);
	set_passkey(-1);
}

static struct bt_conn_auth_info_cb pairing_callbacks = {
	.pairing_complete = pairing_complete,
	.pairing_failed = pairing_failed,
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
	trace_pairing("BLE uart_notifications enabled=%d\n", enabled, 0);
}

static void receive_command(struct bt_conn *conn, const uint8_t *data, uint16_t length)
{
	static struct command_line line;
	static uint32_t previous_session;
	const uint32_t session = ble_console_session();

	if (session == 0 || bt_conn_get_security(conn) < BT_SECURITY_L3) {
		return;
	}
	if (previous_session != session) {
		previous_session = session;
		line.used = 0;
		line.discard = false;
	}
	for (size_t i = 0; i < length; ++i) {
		const enum command_line_result state = command_line_feed(&line, data[i]);

		if (state == COMMAND_READY) {
			struct console_command command = {.session = session};

			memcpy(command.text, line.text, strlen(line.text) + 1);
			if (k_msgq_put(&ble_commands, &command, K_NO_WAIT) != 0) {
				atomic_inc(&dropped_commands);
			}
		} else if (state == COMMAND_DROPPED) {
			atomic_inc(&dropped_commands);
		}
	}
}

static struct bt_nus_cb nus_callbacks = {
	.send_enabled = notify_changed,
	.received = receive_command,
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
			atomic_dec(&pending_lines);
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
		atomic_dec(&pending_lines);
	}
}

K_THREAD_DEFINE(ble_output, 1536, send_lines, NULL, NULL, NULL,
		K_PRIO_PREEMPT(8), 0, 0);

int ble_console_init(void)
{
	int rc = bt_conn_auth_cb_register(&auth_callbacks);

	trace_pairing("BLE auth_register rc=%d\n", rc, 0);
	if (rc == 0) {
		rc = bt_conn_auth_info_cb_register(&pairing_callbacks);
		trace_pairing("BLE pairing_info_register rc=%d\n", rc, 0);
	}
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

int ble_console_passkey(void)
{
	return (int)atomic_get(&pairing_code);
}

void ble_console_wait_for_pairing_change(void)
{
	k_sem_take(&pairing_changed, K_MSEC(100));
}

void ble_console_write(uint32_t session, const char *line)
{
	struct console_line entry = {.session = session};

	strncpy(entry.text, line, sizeof(entry.text) - 1);
	atomic_inc(&pending_lines);
	if (k_msgq_put(&ble_lines, &entry, K_NO_WAIT) != 0) {
		atomic_dec(&pending_lines);
		atomic_inc(&dropped_lines);
	}
}

bool ble_console_has_room(unsigned int lines)
{
	return k_msgq_num_free_get(&ble_lines) >= lines;
}

bool ble_console_idle(void)
{
	return atomic_get(&pending_lines) == 0;
}

long ble_console_drops(void)
{
	return (long)atomic_get(&dropped_lines);
}

long ble_console_command_drops(void)
{
	return (long)atomic_get(&dropped_commands);
}

bool ble_console_read_command(struct console_command *command)
{
	return k_msgq_get(&ble_commands, command, K_NO_WAIT) == 0;
}

#else /* !CONFIG_BT */

int ble_console_init(void)
{
	return -ENOTSUP;
}

uint32_t ble_console_session(void)
{
	return 0;
}

int ble_console_passkey(void)
{
	return -1;
}

void ble_console_wait_for_pairing_change(void)
{
	k_sleep(K_MSEC(100));
}

void ble_console_print_pairing_events(void)
{
}

void ble_console_write(uint32_t session, const char *line)
{
	ARG_UNUSED(session);
	ARG_UNUSED(line);
}

bool ble_console_has_room(unsigned int lines)
{
	ARG_UNUSED(lines);
	return true;
}

bool ble_console_idle(void)
{
	return true;
}

long ble_console_drops(void)
{
	return 0;
}

long ble_console_command_drops(void)
{
	return 0;
}

bool ble_console_read_command(struct console_command *command)
{
	ARG_UNUSED(command);
	return false;
}

#endif /* CONFIG_BT */
