#ifndef MESH_FINDER_BLE_CONSOLE_H_
#define MESH_FINDER_BLE_CONSOLE_H_

#include <stdbool.h>
#include <stdint.h>
#include "command.h"

#define CONSOLE_LINE_SIZE 320

struct console_command {
	uint32_t session;
	char text[CONSOLE_COMMAND_SIZE];
};

int ble_console_init(void);
uint32_t ble_console_session(void);
int ble_console_passkey(void);
void ble_console_wait_for_pairing_change(void);
void ble_console_print_pairing_events(void);
void ble_console_write(uint32_t session, const char *line);
bool ble_console_has_room(unsigned int lines);
bool ble_console_idle(void);
long ble_console_drops(void);
long ble_console_command_drops(void);
bool ble_console_read_command(struct console_command *command);

#endif
