#ifndef MESH_FINDER_FIELD_DISPLAY_H
#define MESH_FINDER_FIELD_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

struct device;

#define FIELD_RGB(r, g, b) ((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))

enum {
	FIELD_WIDTH = 160,
	FIELD_HEIGHT = 80,
	FIELD_BG = FIELD_RGB(10, 19, 32),
	FIELD_BAR = FIELD_RGB(22, 38, 57),
	FIELD_TEXT = FIELD_RGB(244, 249, 253),
	FIELD_MUTED = FIELD_RGB(170, 192, 211),
	FIELD_ACCENT = FIELD_RGB(111, 226, 238),
	FIELD_SELECTED = FIELD_RGB(27, 73, 91),
	FIELD_AMBER = FIELD_RGB(255, 197, 104),
	FIELD_GREEN = FIELD_RGB(153, 241, 172),
};

int field_display_init(const struct device *dev);
void field_fill(unsigned int x, unsigned int y, unsigned int w, unsigned int h, uint16_t color);
void field_text(unsigned int x, unsigned int y, const char *text, uint16_t color, bool compact);
int field_present(const struct device *dev);

#endif
