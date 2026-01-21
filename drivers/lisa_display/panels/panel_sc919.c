/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file panel_sc919.c
 * @brief SC919 QSPI LCD 面板驱动
 */

#include <string.h>

#include "lisa_display_panel.h"
#include "mipi_dcs.h"
#include "lisa_mem.h"
#include "lisa_device.h"

#define LOG_TAG "panel.sc919"
#include "lisa_log.h"

#define SC919_CMD_BITS          32

#ifndef CONFIG_PANEL_SC919_WIDTH
#define CONFIG_PANEL_SC919_WIDTH 240
#endif

#ifndef CONFIG_PANEL_SC919_HEIGHT
#define CONFIG_PANEL_SC919_HEIGHT 320
#endif

#ifndef CONFIG_PANEL_SC919_X_OFFSET
#define CONFIG_PANEL_SC919_X_OFFSET 0
#endif

#ifndef CONFIG_PANEL_SC919_Y_OFFSET
#define CONFIG_PANEL_SC919_Y_OFFSET 0
#endif

#define SC919_CMD_CONCAT_CMD(cmd) (((cmd) & 0xFF) << 8 | (LCD_OPCODE_WRITE_CMD << 24))
#define SC919_CMD_CONCAT_IMG(cmd) (((cmd) & 0xFF) << 8 | (LCD_OPCODE_WRITE_IMG << 24))

struct panel_sc919_priv {
    lisa_display_orientation_t orientation;
};

/**
 * SC919 初始化序列
 * 每条记录格式: {cmd, data_len, data[]}
 */
typedef struct {
    uint8_t cmd;
    uint8_t data_len;
    uint8_t data[16];
} sc919_init_cmd_t;

static const sc919_init_cmd_t sc919_init_sequence[] = {
    {.cmd = 0xDF, .data_len = 4, .data = {0x5A, 0x69, 0x02, 0x03}}, // KeyOn
    {.cmd = 0xB0, .data_len = 2, .data = {0x80, 0xF0}},
    {.cmd = 0xB2, .data_len = 4, .data = {0x33, 0x41, 0x10, 0x00}},
    {.cmd = 0xB3, .data_len = 4, .data = {0x08, 0x30, 0x18, 0x0B}},
    {.cmd = 0xE4, .data_len = 4, .data = {0x00, 0x78, 0xA0, 0x00}},
    {.cmd = 0xE5, .data_len = 1, .data = {0x12}},
    {.cmd = 0x70, .data_len = 6, .data = {0xFF, 0xFF, 0x77, 0x2F, 0x00, 0x20}},
    {.cmd = 0x71, .data_len = 5, .data = {0x38, 0xAA, 0x00, 0x38, 0xAA}},
    {.cmd = 0x72, .data_len = 16, .data = {0x0B, 0x00, 0x00, 0x30, 0x0A, 0x00, 0x00, 0x30, 0x10, 0x86, 0x00, 0x33, 0x00, 0x02, 0x00, 0x03}},
    {.cmd = 0x73, .data_len = 16, .data = {0x00, 0x81, 0x00, 0x03, 0x00, 0x82, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x74, .data_len = 14, .data = {0x38, 0xAA, 0x00, 0x38, 0xAA, 0x35, 0x00, 0x35, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x75, .data_len = 16, .data = {0x03, 0x81, 0x02, 0x82, 0x01, 0x83, 0x00, 0x84, 0x07, 0x03, 0x06, 0x02, 0x05, 0x01, 0x04, 0x00}},
    {.cmd = 0x76, .data_len = 12, .data = {0x00, 0x00, 0x00, 0x38, 0x38, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x77, .data_len = 13, .data = {0x11, 0x32, 0x38, 0x0A, 0x00, 0x42, 0x00, 0x11, 0x07, 0x07, 0x11, 0x07, 0x07}},
    {.cmd = 0x78, .data_len = 9, .data = {0x90, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x79, .data_len = 5, .data = {0x07, 0x83, 0x03, 0xC3, 0x01}},
    {.cmd = 0x7A, .data_len = 12, .data = {0x00, 0xC3, 0x6B, 0x2A, 0x20, 0x22, 0x0A, 0x02, 0x00, 0x02, 0x02, 0x02}},
    {.cmd = 0x7B, .data_len = 9, .data = {0x58, 0x58, 0x22, 0x22, 0x22, 0x22, 0x22, 0x12, 0x12}},
    {.cmd = 0x7C, .data_len = 10, .data = {0x0E, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x7D, .data_len = 12, .data = {0x15, 0x14, 0x10, 0x19, 0x00, 0x0A, 0x02, 0x08, 0x07, 0x11, 0x05, 0x19}},
    {.cmd = 0x7E, .data_len = 12, .data = {0x15, 0x14, 0x12, 0x19, 0x01, 0x0A, 0x03, 0x09, 0x06, 0x13, 0x04, 0x19}},
    {.cmd = 0x7F, .data_len = 5, .data = {0x44, 0x44, 0x07, 0x55, 0x61}},
    {.cmd = 0x80, .data_len = 6, .data = {0xCD, 0x15, 0x00, 0x10, 0xCD, 0x02}},
    {.cmd = 0x81, .data_len = 4, .data = {0x45, 0x12, 0x00, 0x00}},
    {.cmd = 0x82, .data_len = 6, .data = {0xAE, 0x05, 0x20, 0x05, 0x8E, 0x05}},
    {.cmd = 0x83, .data_len = 4, .data = {0x00, 0x00, 0x00, 0x00}},
    {.cmd = 0x84, .data_len = 12, .data = {0x02, 0xED, 0x4E, 0xEE, 0xE2, 0xAA, 0xC4, 0x44, 0x00, 0x08, 0x00, 0x00}},
    {.cmd = 0x85, .data_len = 8, .data = {0xE2, 0xEA, 0xC4, 0x44, 0x00, 0xAA, 0x00, 0x00}},
    {.cmd = 0x86, .data_len = 6, .data = {0x21, 0xA2, 0x40, 0x80, 0x00, 0x00}},
    {.cmd = 0x87, .data_len = 4, .data = {0x21, 0xA2, 0x00, 0x00}},
    {.cmd = 0x88, .data_len = 2, .data = {0xF1, 0xF0}},
    {.cmd = 0x89, .data_len = 2, .data = {0x09, 0xC0}},
    {.cmd = 0x8A, .data_len = 2, .data = {0x00, 0x00}},
    {.cmd = 0xB7, .data_len = 2, .data = {0x0B, 0x0B}},
    {.cmd = 0xBB, .data_len = 4, .data = {0x18, 0x00, 0x01, 0x01}},
    {.cmd = 0x8B, .data_len = 5, .data = {0x10, 0x08, 0x00, 0x41, 0x21}},
    {.cmd = 0x8C, .data_len = 10, .data = {0x00, 0x10, 0x04, 0x24, 0x22, 0x22, 0x91, 0x00, 0x00, 0x00}},
    {.cmd = 0x8D, .data_len = 14, .data = {0x09, 0x44, 0x64, 0x04, 0x04, 0x04, 0x18, 0xE4, 0x09, 0x09, 0x09, 0x04, 0x18, 0xF4}},
    {.cmd = 0x8E, .data_len = 4, .data = {0x03, 0xE7, 0x00, 0x27}},
    {.cmd = 0xD0, .data_len = 3, .data = {0xA4, 0x3D, 0x19}},
    {.cmd = 0xE0, .data_len = 14, .data = {0xF0, 0x02, 0x06, 0x05, 0x06, 0x23, 0x2E, 0x54, 0x45, 0x38, 0x12, 0x12, 0x2B, 0x36}},
    {.cmd = 0xE1, .data_len = 14, .data = {0xF0, 0x06, 0x09, 0x0C, 0x0A, 0x25, 0x2D, 0x44, 0x45, 0x3A, 0x14, 0x14, 0x2C, 0x33}},
    {.cmd = 0xDF, .data_len = 4, .data = {0x5A, 0x69, 0x02, 0x02}},
    {.cmd = 0x3A, .data_len = 1, .data = {0x05}}, // COLMOD: RGB565
};

static int panel_sc919_init(lisa_display_panel_t *panel)
{
    // 1. 硬件复位
    panel_reset_pin_set(panel, 1);
    lisa_thread_mdelay(10);
    panel_reset_pin_set(panel, 0);
    lisa_thread_mdelay(10);
    panel_reset_pin_set(panel, 1);
    lisa_thread_mdelay(120);

    // 2. 发送 SLEEP_IN 和 DISPLAY_OFF 命令
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_SLEEP_IN), SC919_CMD_BITS, NULL, 0);
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_DISPLAY_OFF), SC919_CMD_BITS, NULL, 0);

    // 3. 发送初始化序列
    for (uint32_t i = 0; i < sizeof(sc919_init_sequence) / sizeof(sc919_init_sequence[0]); i++) {
        const sc919_init_cmd_t *cmd = &sc919_init_sequence[i];
        panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(cmd->cmd), SC919_CMD_BITS,
                           cmd->data, cmd->data_len);
    }

    // 4. 启用颜色反转
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_INVERT_ON), SC919_CMD_BITS, NULL, 0);

    // 5. 退出睡眠模式
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_SLEEP_OUT), SC919_CMD_BITS, NULL, 0);
    lisa_thread_mdelay(120);

    // 6. 开启显示
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_DISPLAY_ON), SC919_CMD_BITS, NULL, 0);

    // 7. 启用 TE（撕裂效应）信号
    const uint8_t te_data = 0x00;  // TE mode 0
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_TE_ON), SC919_CMD_BITS, &te_data, 1);

    // 8. 分配私有数据并设置能力
    struct panel_sc919_priv *priv = lisa_mem_alloc(sizeof(*priv));
    if (!priv) {
        return LISA_DEVICE_ERR_NO_MEM;
    }

    panel->priv_data = priv;
    panel->caps.width = CONFIG_PANEL_SC919_WIDTH;
    panel->caps.height = CONFIG_PANEL_SC919_HEIGHT;
    panel->caps.pixel_format = LISA_DISPLAY_PIXEL_FORMAT_RGB_565;
    panel->caps.orientation = LISA_DISPLAY_ORIENTATION_0;
    panel->caps.supported_pixel_formats = (1U << LISA_DISPLAY_PIXEL_FORMAT_RGB_565);
    priv->orientation = LISA_DISPLAY_ORIENTATION_0;

    LISA_LOGI(LOG_TAG, "SC919 initialized (240x320, RGB565, QSPI)");
    return LISA_DEVICE_OK;
}

static void panel_sc919_set_window(lisa_display_panel_t *panel, uint16_t x, uint16_t y,
                                 uint16_t w, uint16_t h)
{
    lisa_mem_coord_t x_coord, y_coord;

    lisa_display_panel_mem_area_t area = {
        .panel_w  = panel->caps.width,
        .panel_h  = panel->caps.height,
        .x_offset = CONFIG_PANEL_SC919_X_OFFSET,
        .y_offset = CONFIG_PANEL_SC919_Y_OFFSET,
        .x = x,
        .y = y,
        .w = w,
        .h = h,
    };
    panel_set_mem_area(panel, &area, x_coord, y_coord);

    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_CASET), SC919_CMD_BITS, x_coord, sizeof(x_coord));
    panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_RASET), SC919_CMD_BITS, y_coord, sizeof(y_coord));
}

static int panel_sc919_get_capabilities(lisa_display_panel_t *panel, lisa_display_capabilities_t *caps)
{
    if (!caps) {
        return LISA_DEVICE_ERR_INVALID;
    }
    memcpy(caps, &panel->caps, sizeof(*caps));
    return LISA_DEVICE_OK;
}

static int panel_sc919_write(lisa_display_panel_t *panel, uint16_t x, uint16_t y,
                      const lisa_display_buffer_desc_t *desc, const void *buf)
{
    if (!desc || !buf) {
        return LISA_DEVICE_ERR_INVALID;
    }

    panel_sc919_set_window(panel, x, y, desc->width, desc->height);

    return panel_draw_pixels(panel, SC919_CMD_CONCAT_IMG(LCD_CMD_RAMWR), SC919_CMD_BITS, x, y, desc->width, desc->height, buf);
}

static int panel_sc919_blanking_on(lisa_display_panel_t *panel)
{
    return panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_DISPLAY_OFF), SC919_CMD_BITS, NULL, 0);
}

static int panel_sc919_blanking_off(lisa_display_panel_t *panel)
{
    return panel_write_cmd_data(panel, SC919_CMD_CONCAT_CMD(LCD_CMD_DISPLAY_ON), SC919_CMD_BITS, NULL, 0);
}

static int panel_sc919_set_brightness(lisa_display_panel_t *panel, uint8_t brightness)
{
    return panel_set_backlight_brightness(&panel->backlight, brightness);
}

static int panel_sc919_set_orientation(lisa_display_panel_t *panel, lisa_display_orientation_t orientation)
{
    struct panel_sc919_priv *priv = (struct panel_sc919_priv *)panel->priv_data;

    panel->caps.orientation = orientation;
    priv->orientation = orientation;

    return LISA_DEVICE_OK;
}

const lisa_display_panel_driver_t lisa_display_sc919_driver = {
    .init             = panel_sc919_init,
    .write            = panel_sc919_write,
    .blanking_on      = panel_sc919_blanking_on,
    .blanking_off     = panel_sc919_blanking_off,
    .set_brightness   = panel_sc919_set_brightness,
    .set_orientation  = panel_sc919_set_orientation,
    .get_capabilities = panel_sc919_get_capabilities,
};

int panel_sc919_device_init(void)
{
    LISA_LOGD(LOG_TAG, "SC919 device registered");
    return LISA_DEVICE_OK;
}

LISA_DEVICE_REGISTER(lcd_panel, &lisa_display_sc919_driver, NULL, NULL, &panel_sc919_device_init, LISA_DEVICE_PRIORITY_HIGH);
