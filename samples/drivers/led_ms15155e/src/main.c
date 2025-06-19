/*
 * Copyright (c) 2017 Linaro Limited
 * Copyright (c) 2018 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#define LOG_LEVEL 4
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(main);

#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/sys/util.h>

#define STRIP_NODE		DT_ALIAS(led_strip)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)

#define DELAY_TIME K_MSEC(500)

#define RGB(_r, _g, _b, _w, _y) { .r = (_r), .g = (_g), .b = (_b), .w = (_w), .y = (_y) }

static const struct led_rgb colors[] = {
	RGB(0xf731, 0x0000, 0x0000, 0x0000, 0x0000), /* red */
	RGB(0x0000, 0xf731, 0x0000, 0x0000, 0x0000), /* green */
	RGB(0x0000, 0x0000, 0xf731, 0x0000, 0x0000), /* blue */
	RGB(0x0000, 0x0000, 0x0000, 0xf731, 0x0000), /* white */
	RGB(0x0000, 0x0000, 0x0000, 0x0000, 0xf731), /* yellow */
};

static struct led_current_gain current_gain = {
	.r = 0x09,
	.g = 0x09,
	.b = 0x09,
	.w = 0x09,
	.y = 0x09,
	.mode = 0x03,
};

struct led_rgb pixels[STRIP_NUM_PIXELS];

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);

int main(void)
{
	size_t cursor = 0, color = 0;
	int rc;

	if (device_is_ready(strip)) {
		LOG_INF("Found LED strip device %s", strip->name);
	} else {
		LOG_ERR("LED strip device %s is not ready", strip->name);
		return 0;
	}

	LOG_INF("Displaying pattern on strip");
	while (1) {
		memset(&pixels, 0x00, sizeof(pixels));
		memcpy(&pixels[cursor], &colors[color], sizeof(struct led_rgb));
		rc = led_strip_update_rgb(strip, pixels, &current_gain, STRIP_NUM_PIXELS);

		if (rc) {
			LOG_ERR("couldn't update strip: %d", rc);
		}

		cursor++;
		if (cursor >= STRIP_NUM_PIXELS) {
			cursor = 0;
			color++;
			if (color == ARRAY_SIZE(colors)) {
				color = 0;
			}
		}

		k_sleep(DELAY_TIME);
	}
	return 0;
}
