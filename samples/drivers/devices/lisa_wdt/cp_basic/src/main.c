/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.c
 * @brief LISA WDT CP核基础示例 - 看门狗定时器功能演示
 *
 * 本示例演示CP核看门狗定时器的基本功能：
 * - 配置看门狗超时时间和行为
 * - 定期喂狗防止系统复位
 * - 停止喂狗后触发超时复位
 */

#define LOG_TAG "sample"
#include <lisa_log.h>

#include <stdbool.h>
#include <stdio.h>
#include "lisa_device.h"
#include "lisa_wdt.h"

#include "FreeRTOS.h"
#include "task.h"

#define WDT_DEVICE "wdt_cp"

/* 看门狗超时回调函数 */
static void wdt_timeout_callback(void *user_data)
{
    /* 注意: 此回调在中断上下文中执行，应尽快返回 */
    LISA_LOGW(LOG_TAG, "WDT timeout interrupt triggered!");
}

int main(int argc, char **argv)
{
    LISA_LOGI(LOG_TAG, "=== LISA WDT CP Core Example ===");

    /* 获取WDT设备 */
    lisa_device_t *wdt_dev = lisa_device_get(WDT_DEVICE);
    if (!lisa_device_ready(wdt_dev)) {
        LISA_LOGE(LOG_TAG, "Error: %s device not ready", WDT_DEVICE);
        return -1;
    }
    LISA_LOGI(LOG_TAG, "%s device ready", WDT_DEVICE);

    /* 配置看门狗 */
    lisa_wdt_config_t wdt_cfg = {
        /* 超时时间为1秒 */
        .timeout_ms = 1000,
        /* 超时后触发中断 */
        .action = LISA_WDT_ACTION_INTERRUPT,
    };

    int ret = lisa_wdt_setup(wdt_dev, &wdt_cfg);
    if (ret < 0) {
        LISA_LOGE(LOG_TAG, "Error: WDT setup failed");
        return -1;
    }
    LISA_LOGI(LOG_TAG, "WDT configured: timeout=%lu ms", wdt_cfg.timeout_ms);

    /* 设置超时回调函数 */
    ret = lisa_wdt_set_callback(wdt_dev, wdt_timeout_callback, NULL);
    if (ret < 0) {
        LISA_LOGE(LOG_TAG, "Error: set callback failed");
        return -1;
    }

    /* 启动看门狗 */
    ret = lisa_wdt_start(wdt_dev);
    if (ret < 0) {
        LISA_LOGE(LOG_TAG, "Error: WDT start failed");
        return -1;
    }
    LISA_LOGI(LOG_TAG, "WDT started");

    /* 喂狗10次，然后停止喂狗等待超时 */
    uint32_t feed_count = 0;
    const uint32_t max_feed = 10;
    const uint32_t feed_interval_ms = 800;

    LISA_LOGI(LOG_TAG, "Start feeding watchdog...");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(feed_interval_ms));

        if (feed_count < max_feed) {
            /* 喂狗 */
            ret = lisa_wdt_feed(wdt_dev);
            if (ret < 0) {
                LISA_LOGE(LOG_TAG, "Error: WDT feed failed");
            } else {
                feed_count++;
                LISA_LOGI(LOG_TAG, "Feed %lu/%lu - WDT refreshed", feed_count, max_feed);
            }
        } else {
            /* 停止喂狗，等待超时 */
            LISA_LOGI(LOG_TAG, "Stop feeding, waiting for WDT timeout...");
        }
    }

    return 0;
}

