cmake_minimum_required(VERSION 3.20.0)

list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mesh_finder)

target_sources(app PRIVATE src/main.c src/survey.c src/field_display.c src/ble_console.c
  src/active.c src/board_power.c src/command.c src/history.c src/satellites.c src/uc6580.c src/tracker_position.c)

# Reuse the NMEA conversions and modem workqueue of the pinned SDK.
target_include_directories(app PRIVATE "${ZEPHYR_BASE}/drivers/gnss" "${ZEPHYR_BASE}/subsys/modem")

# Use Monocypher for MeshCore identity operations.
set(MONOCYPHER_SRC "${ZEPHYR_BASE}/../modules/lib/monocypher/src")
target_include_directories(app PRIVATE "${MONOCYPHER_SRC}" "${MONOCYPHER_SRC}/optional")
target_sources(app PRIVATE src/discovery.c
  "${MONOCYPHER_SRC}/monocypher.c"
  "${MONOCYPHER_SRC}/optional/monocypher-ed25519.c")
