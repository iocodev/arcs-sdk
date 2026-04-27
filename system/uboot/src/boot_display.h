/*
 * Copyright (c) 2026, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* 挂载 LCD 总线并发 panel 初始化序列，返回后屏幕仍暗（未 DISPLAY_ON / 未开背光）。*/
void boot_display_init(void);

/* 清屏、绘制 recovery 提示图，再打开 DISPLAY_ON 和背光。*/
void boot_display_show_recovery(void);

#ifdef __cplusplus
}
#endif
