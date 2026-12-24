#ifndef MESH_FINDER_BOARD_POWER_H
#define MESH_FINDER_BOARD_POWER_H

#include <stdbool.h>

int board_radio_path_init(void);
int board_radio_tx_path(bool transmit);
int board_gnss_start(void);
int board_park_rf_display(void);
int board_arm_wake(void);
int board_battery_mv(void);
void board_power_off(void);

#endif
