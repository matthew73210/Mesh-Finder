#ifndef MESH_FINDER_BLE_CONSOLE_H_
#define MESH_FINDER_BLE_CONSOLE_H_

#include <stdbool.h>
#include <stdint.h>

#define CONSOLE_LINE_SIZE 320

int ble_console_init(void);
uint32_t ble_console_session(void);
int ble_console_passkey(void);
void ble_console_wait_for_pairing_change(void);
void ble_console_print_pairing_events(void);
void ble_console_write(uint32_t session, const char *line);
long ble_console_drops(void);

#endif
