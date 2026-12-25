cmake_minimum_required(VERSION 3.20.0)

list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mesh_finder)

if(CONFIG_BT)
  message(WARNING "Bluetooth LE console is enabled. Bluetooth is suspected to affect GNSS acquisition on the Heltec T096. Use only for diagnostic builds.")
endif()

target_sources(app PRIVATE src/main.c src/survey.c src/field_display.c src/ble_console.c
  src/active.c src/board_power.c src/command.c src/history.c src/diag_record.c
  src/diag_log.c src/satellites.c src/tracker_position.c)

# Use Monocypher for MeshCore identity operations.
set(MONOCYPHER_SRC "${ZEPHYR_BASE}/../modules/lib/monocypher/src")
target_include_directories(app PRIVATE "${MONOCYPHER_SRC}" "${MONOCYPHER_SRC}/optional")
target_sources(app PRIVATE src/discovery.c
  "${MONOCYPHER_SRC}/monocypher.c"
  "${MONOCYPHER_SRC}/optional/monocypher-ed25519.c")
