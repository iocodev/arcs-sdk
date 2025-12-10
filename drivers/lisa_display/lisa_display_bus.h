/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "lisa_display.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Display 总线驱动接口 API 结构体
 *
 * 这是对显示数据总线的抽象，每个具体的数据总线驱动（第3层）
 * 都必须实现该接口，供上层 Panel 驱动（第2层）调用。
 */
typedef struct {
    /**
     * @brief 附加并初始化总线
     *
     * @param bus_dev 总线设备实例
     * @param bus_type 总线类型
     * @param bus_config 总线配置信息
     * @return 0 成功, <0 失败
     */
    int (*attach)(lisa_device_t *bus_dev,lisa_display_bus_type_t bus_type, const lisa_display_bus_config_u *bus_config);

    /**
     * @brief 传输命令和数据
     *
     * @param bus_dev 总线设备实例
     * @param cmd 要发送的命令
     * @param cmd_bits 命令位宽
     * @param data 指向数据的指针
     * @param len 数据长度
     * @return 0 成功, <0 失败
     */
    int (*trans_cmd_data)(lisa_device_t *bus_dev, uint32_t cmd, uint8_t cmd_bits, const void *data, size_t len);

    /**
     * @brief 发送像素数据（用于刷新屏幕）
     *
     * 这个接口可以为特定总线进行优化，例如使用DMA。
     *
     * @param bus_dev 总线设备实例
     * @param pixels 指向像素数据缓冲区的指针
     * @param len 缓冲区大小（字节）
     * @return 0 成功, <0 失败
     */
    int (*write_pixels)(lisa_device_t *bus_dev, const void *pixels, size_t len);

    /**
     * @brief 控制传输周期，CS 信号管理
     *
     * 在进行批量数据传输（如分块旋转传输）时调用，
     * enable=true 时 CS 信号保持低电平用于连续传输，
     * enable=false 时 CS 信号拉高结束当前传输周期。
     * 这可以减少 CS 信号操作次数，提高传输效率。
     *
     * @param bus_dev 总线设备实例
     * @param enable true: 启用连续传输模式（CS 保持低电平）, false: 结束连续传输（CS 拉高）
     */
    void (*transfer_control)(lisa_device_t *bus_dev, bool enable);

    /**
     * @brief 等待异步传输完成
     *
     * 等待由 write_pixels_async 启动的异步 DMA 传输完成。
     *
     * @param bus_dev 总线设备实例
     * @param timeout_ms 超时时间（毫秒），0 表示无限等待
     * @return 0 传输成功完成, <0 失败或超时
     */
    int (*wait_for_completion)(lisa_device_t *bus_dev, int32_t timeout_ms);

} lisa_display_bus_api_t;

#ifdef __cplusplus
}
#endif