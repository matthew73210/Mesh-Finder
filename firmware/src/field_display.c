#include "field_display.h"

#include <errno.h>
#include <string.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

static const struct cfb_font *font;
/* ST7735S consumes each RGB565 word MSB first over SPI. */
static uint8_t pixels[FIELD_HEIGHT][FIELD_WIDTH][2];
static uint8_t presented[FIELD_HEIGHT][FIELD_WIDTH][2];
static bool presented_valid;

int field_display_init(const struct device *dev)
{
	struct display_capabilities caps;

	display_get_capabilities(dev, &caps);
	if (caps.x_resolution != FIELD_WIDTH || caps.y_resolution != FIELD_HEIGHT ||
	    !(caps.supported_pixel_formats & PIXEL_FORMAT_RGB_565X)) {
		return -ENOTSUP;
	}
	STRUCT_SECTION_FOREACH(cfb_font, entry) {
		if (entry->width == 10 && entry->height == 16 &&
		    (entry->caps & CFB_FONT_MONO_VPACKED) != 0) {
			font = entry;
			return 0;
		}
	}
	return -ENOENT;
}

void field_fill(unsigned int x, unsigned int y, unsigned int w, unsigned int h, uint16_t color)
{
	for (unsigned int row = y; row < MIN(y + h, FIELD_HEIGHT); ++row) {
		for (unsigned int col = x; col < MIN(x + w, FIELD_WIDTH); ++col) {
			pixels[row][col][0] = color >> 8;
			pixels[row][col][1] = color & 0xff;
		}
	}
}

static bool glyph_pixel(const uint8_t *glyph, unsigned int x, unsigned int y)
{
	const unsigned int bit = y % 8U;
	const bool msb_first = (font->caps & CFB_FONT_MSB_FIRST) != 0;

	return (glyph[x * (font->height / 8U) + y / 8U] & BIT(msb_first ? 7U - bit : bit)) != 0;
}

static bool compact_pixel(const uint8_t *glyph, unsigned int x, unsigned int y)
{
	enum { WIDTH = 8, HEIGHT = 12 };
	const unsigned int left = x * font->width;
	const unsigned int right = left + font->width;
	const unsigned int top = y * font->height;
	const unsigned int bottom = top + font->height;
	unsigned int ink = 0;

	/* Keep narrow strokes when shrinking the SDK's 10x16 font for list rows. */
	for (unsigned int sy = top / HEIGHT; sy * HEIGHT < bottom; ++sy) {
		const unsigned int dy = MIN(bottom, (sy + 1U) * HEIGHT) - MAX(top, sy * HEIGHT);

		for (unsigned int sx = left / WIDTH; sx * WIDTH < right; ++sx) {
			const unsigned int dx = MIN(right, (sx + 1U) * WIDTH) - MAX(left, sx * WIDTH);

			if (glyph_pixel(glyph, sx, sy)) {
				ink += dx * dy;
			}
		}
	}
	return 3U * ink >= font->width * font->height;
}

void field_text(unsigned int x, unsigned int y, const char *text, uint16_t color, bool compact)
{
	const unsigned int width = compact ? 8 : 10;
	const unsigned int height = compact ? 12 : 16;
	const unsigned int bytes_per_glyph = font->width * (font->height / 8U);

	for (; *text && x + width <= FIELD_WIDTH; ++text, x += width) {
		uint8_t code = (uint8_t)*text;

		if (code < font->first_char || code > font->last_char) {
			code = '?';
		}
		const uint8_t *glyph = (const uint8_t *)font->data +
				       (code - font->first_char) * bytes_per_glyph;

		for (unsigned int row = 0; row < height && y + row < FIELD_HEIGHT; ++row) {
			for (unsigned int col = 0; col < width; ++col) {
				if (compact ? compact_pixel(glyph, col, row) : glyph_pixel(glyph, col, row)) {
					pixels[y + row][x + col][0] = color >> 8;
					pixels[y + row][x + col][1] = color & 0xff;
				}
			}
		}
	}
}

int field_present(const struct device *dev)
{
	unsigned int first = 0;
	unsigned int end = FIELD_HEIGHT;

	if (presented_valid) {
		while (first < end && memcmp(pixels[first], presented[first], sizeof(pixels[0])) == 0) {
			first++;
		}
		if (first == end) {
			return 0;
		}
		while (end > first &&
		       memcmp(pixels[end - 1], presented[end - 1], sizeof(pixels[0])) == 0) {
			end--;
		}
	}

	const struct display_buffer_descriptor desc = {
		.buf_size = (end - first) * sizeof(pixels[0]),
		.width = FIELD_WIDTH,
		.height = end - first,
		.pitch = FIELD_WIDTH,
	};
	const int rc = display_write(dev, 0, first, &desc, pixels[first]);

	if (rc == 0) {
		memcpy(presented[first], pixels[first], desc.buf_size);
		presented_valid = true;
	}
	return rc;
}
