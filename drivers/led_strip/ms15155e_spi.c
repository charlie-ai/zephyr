/*
 * Copyright (c) 2017 Linaro Limited
 * Copyright (c) 2019, Nordic Semiconductor ASA
 * Copyright (c) 2021 Seagate Technology LLC
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT chinaasic_ms15155e_spi

#include <zephyr/drivers/led_strip.h>

#include <string.h>

#define LOG_LEVEL CONFIG_LED_STRIP_LOG_LEVEL
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(ms15515e_spi);

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/sys/math_extras.h>
#include <zephyr/sys/util.h>
#include <zephyr/dt-bindings/led/led.h>

/* spi-one-frame and spi-zero-frame in DT are for 8-bit frames. */
#define SPI_FRAME_BITS 8

/*
 * SPI master configuration:
 *
 * - mode 0 (the default), 8 bit, MSB first (arbitrary), one-line SPI
 * - no shenanigans (don't hold CS, don't hold the device lock, this
 *   isn't an EEPROM)
 */
#define SPI_OPER(idx) (SPI_OP_MODE_MASTER | SPI_TRANSFER_MSB | \
		  COND_CODE_1(DT_INST_PROP(idx, spi_cpol), (SPI_MODE_CPOL), (0)) | \
		  COND_CODE_1(DT_INST_PROP(idx, spi_cpha), (SPI_MODE_CPHA), (0)) | \
		  SPI_WORD_SET(SPI_FRAME_BITS))

struct ms15155e_spi_cfg {
	struct spi_dt_spec bus;
	uint8_t *px_buf;
	size_t px_buf_size;
	uint8_t one_frame;
	uint8_t zero_frame;
	uint8_t num_colors;
	const uint8_t *color_mapping;
	uint16_t reset_delay;
};

static const struct ms15155e_spi_cfg *dev_cfg(const struct device *dev)
{
	return dev->config;
}

/*
 * Serialize an 8-bit color channel value into an equivalent sequence
 * of SPI frames, MSbit first, where a one bit becomes SPI frame
 * one_frame, and zero bit becomes zero_frame.
 */
static inline void ms15155e_spi_ser(uint8_t buf[16], uint16_t color,
				  const uint8_t one_frame, const uint8_t zero_frame)
{
	int i;

	for (i = 0; i < 16; i++) {
		buf[i] = color & BIT(15 - i) ? one_frame : zero_frame;
	}
}

/*
 * Returns true if and only if cfg->px_buf is big enough to convert
 * num_pixels RGB color values into SPI frames.
 */
static inline bool num_pixels_ok(const struct ms15155e_spi_cfg *cfg,
				 size_t num_pixels)
{
	size_t nbytes;
	bool overflow;

	overflow = size_mul_overflow(num_pixels, cfg->num_colors * 16, &nbytes);
	return !overflow && (nbytes <= cfg->px_buf_size);
}

/*
 * Latch current color values on strip and reset its state machines.
 */
static inline void ms15155e_reset_delay(uint16_t delay)
{
	//k_usleep(delay);
}

static int ms15155e_strip_update_rgb(const struct device *dev,
				   struct led_rgb *pixels,
				   struct led_current_gain *current_gain,
				   size_t num_pixels)
{
	const struct ms15155e_spi_cfg *cfg = dev_cfg(dev);
	const uint8_t one = cfg->one_frame, zero = cfg->zero_frame;
	struct spi_buf buf = {
		.buf = cfg->px_buf,
		.len = cfg->px_buf_size,
	};
	const struct spi_buf_set tx = {
		.buffers = &buf,
		.count = 1
	};
	uint8_t *px_buf = cfg->px_buf;
	size_t i;
	int rc;

	//if (!num_pixels_ok(cfg, num_pixels)) {
	//	return -ENOMEM;
	//}

	/*
	 * Convert pixel data into SPI frames. Each frame has pixel data
	 * in color mapping on-wire format (e.g. GRB, GRBW, RGB, etc).
	 */
	for (i = 0; i < num_pixels; i++) {
		uint8_t j;

		for (j = 0; j < cfg->num_colors; j++) {
			uint16_t pixel;

			switch (cfg->color_mapping[j]) {
			/* White channel is not supported by LED strip API. */
			case LED_COLOR_ID_WHITE:
				pixel = 0;
				break;
			case LED_COLOR_ID_RED:
				pixel = pixels[i].r;
				break;
			case LED_COLOR_ID_GREEN:
				pixel = pixels[i].g;
				break;
			case LED_COLOR_ID_BLUE:
				pixel = pixels[i].b;
				break;
			case LED_COLOR_ID_AMBER:
				pixel = pixels[i].w;
				break;
			case LED_COLOR_ID_YELLOW:
				pixel = pixels[i].y;
				break;
			default:
				return -EINVAL;
			}
			ms15155e_spi_ser(px_buf, pixel, one, zero);
			px_buf += 16;
		}
	}

	unsigned int current_gain_val = 0x00000000;
	current_gain_val = (current_gain_val | (((current_gain->r)&0x1f) << 27));
	current_gain_val = (current_gain_val | (((current_gain->g)&0x1f) << 22));
	current_gain_val = (current_gain_val | (((current_gain->b)&0x1f) << 17));
	current_gain_val = (current_gain_val | (((current_gain->w)&0x1f) << 12));
	current_gain_val = (current_gain_val | (((current_gain->y)&0x1f) << 7));
	current_gain_val = (current_gain_val | (((current_gain->mode)&0x03) << 5));
	current_gain_val = (current_gain_val | (0x1f << 0));

	uint8_t k;
	for (k = 0; k < 2; k++) {
		uint16_t pixel;
		uint16_t* p_data = (uint16_t*)&current_gain_val;
		pixel = *(p_data + 1 - k);
		ms15155e_spi_ser(px_buf, pixel, one, zero);
		px_buf += 16;
	}

	/*
	 * Display the pixel data.
	 */
	//uint32_t key = irq_lock();
	rc = spi_write_dt(&cfg->bus, &tx);
	//irq_unlock(key);
	ms15155e_reset_delay(cfg->reset_delay);

	return rc;
}

static int ms15155e_strip_update_channels(const struct device *dev,
					uint8_t *channels,
					size_t num_channels)
{
	LOG_ERR("update_channels not implemented");
	return -ENOTSUP;
}

static int ms15155e_spi_init(const struct device *dev)
{
	const struct ms15155e_spi_cfg *cfg = dev_cfg(dev);
	uint8_t i;

	if (!spi_is_ready_dt(&cfg->bus)) {
		LOG_ERR("SPI device %s not ready", cfg->bus.bus->name);
		return -ENODEV;
	}

	for (i = 0; i < cfg->num_colors; i++) {
		switch (cfg->color_mapping[i]) {
		case LED_COLOR_ID_WHITE:
		case LED_COLOR_ID_RED:
		case LED_COLOR_ID_GREEN:
		case LED_COLOR_ID_BLUE:
		case LED_COLOR_ID_AMBER:
		case LED_COLOR_ID_YELLOW:
			break;
		default:
			LOG_ERR("%s: invalid channel to color mapping."
				"Check the color-mapping DT property",
				dev->name);
			return -EINVAL;
		}
	}

	return 0;
}

static const struct led_strip_driver_api ms15155e_spi_api = {
	.update_rgb = ms15155e_strip_update_rgb,
	.update_channels = ms15155e_strip_update_channels,
};

#define MS15155E_SPI_NUM_PIXELS(idx) \
	(DT_INST_PROP(idx, chain_length))
#define MS15155E_SPI_HAS_WHITE(idx) \
	(DT_INST_PROP(idx, has_white_channel) == 1)
#define MS15155E_SPI_ONE_FRAME(idx) \
	(DT_INST_PROP(idx, spi_one_frame))
#define MS15155E_SPI_ZERO_FRAME(idx) \
	(DT_INST_PROP(idx, spi_zero_frame))
#define MS15155E_SPI_BUFSZ(idx) \
	(MS15155E_NUM_COLORS(idx) * 16 * MS15155E_SPI_NUM_PIXELS(idx) + 32)

/*
 * Retrieve the channel to color mapping (e.g. RGB, BGR, GRB, ...) from the
 * "color-mapping" DT property.
 */
#define MS15155E_COLOR_MAPPING(idx)				  \
	static const uint8_t ms15155e_spi_##idx##_color_mapping[] = \
		DT_INST_PROP(idx, color_mapping)

#define MS15155E_NUM_COLORS(idx) (DT_INST_PROP_LEN(idx, color_mapping))

/* Get the latch/reset delay from the "reset-delay" DT property. */
#define MS15155E_RESET_DELAY(idx) DT_INST_PROP(idx, reset_delay)

#define MS15155E_SPI_DEVICE(idx)						 \
									 \
	static uint8_t ms15155e_spi_##idx##_px_buf[MS15155E_SPI_BUFSZ(idx)]; \
									 \
	MS15155E_COLOR_MAPPING(idx);					 \
									 \
	static const struct ms15155e_spi_cfg ms15155e_spi_##idx##_cfg = {	 \
		.bus = SPI_DT_SPEC_INST_GET(idx, SPI_OPER(idx), 0),	 \
		.px_buf = ms15155e_spi_##idx##_px_buf,			 \
		.px_buf_size = MS15155E_SPI_BUFSZ(idx),			 \
		.one_frame = MS15155E_SPI_ONE_FRAME(idx),			 \
		.zero_frame = MS15155E_SPI_ZERO_FRAME(idx),		 \
		.num_colors = MS15155E_NUM_COLORS(idx),			 \
		.color_mapping = ms15155e_spi_##idx##_color_mapping,	 \
		.reset_delay = MS15155E_RESET_DELAY(idx),			 \
	};								 \
									 \
	DEVICE_DT_INST_DEFINE(idx,					 \
			      ms15155e_spi_init,				 \
			      NULL,					 \
			      NULL,					 \
			      &ms15155e_spi_##idx##_cfg,			 \
			      POST_KERNEL,				 \
			      CONFIG_LED_STRIP_INIT_PRIORITY,		 \
			      &ms15155e_spi_api);

DT_INST_FOREACH_STATUS_OKAY(MS15155E_SPI_DEVICE)
