/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.c
 * @brief LISA Touch 中断模式示例
 *
 * 本示例演示如何使用 LISA Touch 驱动的中断模式：
 * 1. 初始化Touch设备
 * 2. 配置I2C和GPIO总线
 * 3. 设置中断模式和回调函数
 * 4. 在GPIO中断触发时自动读取触摸数据并通过回调返回
 */

#include <stdbool.h>
#include <stdio.h>
#include "lisa_device.h"
#include "lisa_touch.h"
#include "lisa_gpio.h"
#include "IOMuxManager.h"
#include "board.h"
#include "pinmux.h"
#include <lisa_display.h>

#include "FreeRTOS.h"
#include "task.h"

#define LOG_TAG "sample_touch"
#include <lisa_log.h>

lisa_device_t *display_device = NULL;

enum color {
    COLOR_RED,
    COLOR_GREEN,
    COLOR_BLUE,
};

static void fill_buffer_with_color(uint16_t color, uint16_t *buf, size_t pixel_count)
{
    for (size_t i = 0; i < pixel_count; i++) {
        buf[i] = color;
    }
}

static void touch_event_callback(const lisa_touch_event_t *event, void *user_data)
{
    (void)user_data;

    switch (event->type) {
        case LISA_TOUCH_EVENT_PRESS:
            /* 按下事件：输出坐标 */
            if (event->point_count > 0) {
                LOGI("[Callback] Touch: x=%4d, y=%4d, type=PRESS\n",
                       event->points[0].x, event->points[0].y);
            }
            break;
            
        case LISA_TOUCH_EVENT_RELEASE:
            /* 释放事件 */
            LOGI("[Callback] Touch: type=RELEASE\n");
            break;
            
        case LISA_TOUCH_EVENT_NONE:
            /* 无事件，不处理 */
            break;
            
        default:
            break;
    }
}

int main(int argc, char **argv)
{
    lisa_device_t *gpiob_dev = lisa_device_get("gpiob");
    if (!lisa_device_ready(gpiob_dev)) {
        LOGE("Error: gpiob device not ready");
        return -1;
    }
    lisa_device_t *gpioa_dev = lisa_device_get("gpioa");
    if (!lisa_device_ready(gpioa_dev)) {
        LOGE("Error: gpioa device not ready");
        return -1;
    }

    lisa_device_t *qspi_dev = lisa_device_get("qspilcd0");
    if (!lisa_device_ready(qspi_dev)) {
        LOGE("Error: qspilcd0 device not ready");
        return -1;
    }
    
    lisa_display_config_t display_config = {
        .bus_type = LISA_DISPLAY_BUS_QSPI,
        .bus_config = {.qspi =
                           {
                                .qspi_dev = qspi_dev,
                                .cs_gpio = gpiob_dev,
                                .cs_pin = LCD_CS_PIN,
                                .qspi_freq = 10 * 1000 * 1000,
                           }},
        .rst_gpio = gpioa_dev,
        .rst_pin = LCD_RST_PIN,
    };

    display_device = lisa_device_get("display");
    if (!display_device) {
        LOGE("Failed to get display device");
        return -1;
    }

    lisa_display_attach_bus(display_device, &display_config);

    lisa_display_capabilities_t caps;
    lisa_display_get_capabilities(display_device, &caps);
    LOGI("Display capabilities: %d x %d", caps.width, caps.height);

    lisa_display_blanking_off(display_device);

    /* 获取设备 */
    lisa_device_t *touch_dev = lisa_device_get("touch_cst328");
    if (!lisa_device_ready(touch_dev)) {
        LOGE("Error: touch device not ready");
        return -1;
    }
    LOGI("touch device ready");

    /* 获取I2C设备 */
    lisa_device_t *i2c_dev = lisa_device_get("i2c0");
    if (!lisa_device_ready(i2c_dev)) {
        LOGE("Error: i2c0 device not ready");
        return -1;
    }
    LOGI("i2c0 device ready");


    /* 配置Touch总线 */
    lisa_touch_bus_config_t bus_config = {
        .bus_type = LISA_TOUCH_BUS_I2C,
        .config = {
            .i2c = {
                .i2c_dev = i2c_dev,
                .int_gpio = gpioa_dev,
                .int_pin = TP_INT_PIN,
                .rst_gpio = gpioa_dev,
                .rst_pin = TP_RST_PIN,
            }
        }
    };

    int ret = lisa_touch_attach_bus(touch_dev, &bus_config);
    if (ret != 0) {
        LOGE("Error: Touch bus attach failed (code: %d)", ret);
        return -1;
    }
    LOGI("Touch bus attached successfully");

    /* 设置触摸事件回调函数 */
    ret = lisa_touch_set_callback(touch_dev, touch_event_callback, NULL);
    if (ret != 0) {
        LOGE("Error: Touch callback set failed (code: %d)", ret);
        return -1;
    }
    LOGI("Touch callback set successfully");

    /* 设置中断模式 */
    ret = lisa_touch_set_int_mode(touch_dev, LISA_TOUCH_INT_MODE_INTERRUPT);
    if (ret != 0) {
        LOGE("Error: Touch interrupt mode set failed (code: %d)", ret);
        return -1;
    }
    LOGI("Touch interrupt mode enabled");

    /* 启用Touch设备 */
    ret = lisa_touch_enable(touch_dev);
    if (ret != 0) {
        LOGE("Error: Touch enable failed (code: %d)", ret);
        return -1;
    }
    LOGI("Touch device enabled");

    /* 获取设备能力 */
    lisa_touch_capabilities_t touch_caps;
    ret = lisa_touch_get_capabilities(touch_dev, &touch_caps);
    if (ret == 0) {
        LOGI("Touch capabilities: max_x=%d, max_y=%d, max_points=%d\n",
               touch_caps.max_x, touch_caps.max_y, touch_caps.max_points);
    }

    size_t buffer_pixels = caps.width * caps.height;
    size_t buffer_size = buffer_pixels * sizeof(uint16_t);
    uint16_t *buffer = lisa_mem_alloc(buffer_size);
    if (!buffer) {
        LOGI("Failed to allocate buffer");
        return -1;
    }

    lisa_display_buffer_desc_t desc = {
        .width = caps.width,
        .height = caps.height,
        .buf_size = buffer_size,
    };

    int color_idx = 0;
    while (1) {
        uint16_t current_color = LISA_DISPLAY_COLOR_RED;
        switch (color_idx) {
        case COLOR_RED:
            current_color = LISA_DISPLAY_COLOR_RED;
            break;
        case COLOR_GREEN:
            current_color = LISA_DISPLAY_COLOR_GREEN;
            break;
        case COLOR_BLUE:
            current_color = LISA_DISPLAY_COLOR_BLUE;
            break;
        default:
            break;
        }

        fill_buffer_with_color(current_color, buffer, buffer_pixels);
        lisa_display_write(display_device, 0, 0, &desc, buffer);

        // Update color index for next loop
        color_idx = (color_idx + 1) % 3;
        lisa_thread_mdelay(1000);
    }
}

