/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#ifndef __LISTENAI_APP_PLAYER_H__
#define __LISTENAI_APP_PLAYER_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==================== 前置声明 ====================
typedef struct app_player_s app_player_t;

/**
 * @brief 播放器错误码
 */
typedef enum {
    APP_PLAYER_OK = 0,                 /**< 成功 */
    APP_PLAYER_ERR_INVALID_PARAM = -1, /**< 无效参数 */
    APP_PLAYER_ERR_NO_MEMORY = -2,     /**< 内存不足 */
    APP_PLAYER_ERR_INVALID_STATE = -3, /**< 状态错误 */
    APP_PLAYER_ERR_NOT_SUPPORTED = -4, /**< 不支持的操作 */
    APP_PLAYER_ERR_TIMEOUT = -5,       /**< 超时 */
    APP_PLAYER_ERR_IO = -6,            /**< IO 错误 */
} app_player_err_t;

/**
 * @brief PA 控制回调函数类型
 * @param onoff  1: 打开PA, 0: 关闭PA
 * @return 0: 成功, 其他值: 失败
 */
typedef int (*app_player_pa_ctrl_cb_t)(int onoff);

/**
 * @brief app_player 初始化配置结构体
 */
typedef struct {
    app_player_pa_ctrl_cb_t pa_ctrl_callback;  /**< PA 控制回调函数（必填） */
} app_player_config_t;

/**
 * @brief 播放器状态
 */
typedef enum {
    APP_PLAYER_STATE_IDLE = 0,  /**< 空闲状态 */
    APP_PLAYER_STATE_PREPARING, /**< 准备中 */
    APP_PLAYER_STATE_PREPARED,  /**< 准备完成 */
    APP_PLAYER_STATE_PLAYING,   /**< 播放中 */
    APP_PLAYER_STATE_PAUSED,    /**< 已暂停 */
    APP_PLAYER_STATE_STOPPED,   /**< 已停止 */
    APP_PLAYER_STATE_ERROR      /**< 错误状态 */
} app_player_state_t;

/**
 * @brief 播放器事件类型
 */
typedef enum {
    APP_PLAYER_EVENT_ERROR = 0,     /**< 播放错误 */
    APP_PLAYER_EVENT_PREPARED,      /**< 准备完成 */
    APP_PLAYER_EVENT_PLAYING,       /**< 播放中 */
    APP_PLAYER_EVENT_PAUSED,        /**< 已暂停 */
    APP_PLAYER_EVENT_STOPPED,       /**< 已停止 */
    APP_PLAYER_EVENT_COMPLETED,     /**< 播放完成 */
    APP_PLAYER_EVENT_SEEK_COMPLETE, /**< Seek 完成 */
} app_player_event_t;

/**
 * @brief 播放器事件回调函数
 * @param player 播放器实例
 * @param event 事件类型
 * @param user_data 用户自定义数据
 */
typedef void (*app_player_event_cb_t)(app_player_t *player, app_player_event_t event, void *user_data);

/**
 * @brief 高级播放选项
 */
typedef struct {
    const char *url;        /**< 播放 URL（必填） */
    uint32_t throw_time_ms; /**< 跳过开头时长（毫秒，0=不跳过） */
    bool throw_low_energy;  /**< 是否跳过低能量段 */
} app_player_play_opt_t;

/**
 * @brief   初始化 app_player 模块
 * @param   config 初始化配置参数
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    必须在创建播放器实例前调用此函数
 * @note    config 中的 pa_ctrl_callback 不能为 NULL
 */
int app_player_init(const app_player_config_t *config);

/**
 * @brief   创建播放器实例
 * @param   name 播放器名称
 * @return  播放器实例指针，失败返回 NULL
 */
app_player_t *app_player_create(const char *name);

/**
 * @brief   销毁播放器实例
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_destroy(app_player_t *player);

/**
 * @brief   注册事件回调
 * @param   player 播放器实例
 * @param   event_cb 事件回调函数
 * @param   user_data 用户数据
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    建议在首次播放前调用
 */
int app_player_register_callback(app_player_t *player, app_player_event_cb_t event_cb, void *user_data);

/**
 * @brief   播放指定 URL
 * @param   player 播放器实例
 * @param   url 播放地址（支持 http://, https://, mem:// 等）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_play(app_player_t *player, const char *url);

/**
 * @brief   高级播放接口（支持更多选项）
 * @param   player 播放器实例
 * @param   opt 播放选项
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_play_ex(app_player_t *player, const app_player_play_opt_t *opt);

/**
 * @brief   停止播放（异步）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_stop(app_player_t *player);

/**
 * @brief   停止播放（同步，等待停止完成）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_stop_sync(app_player_t *player);

/**
 * @brief   暂停播放
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_pause(app_player_t *player);

/**
 * @brief   恢复播放（异步）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_resume(app_player_t *player);

/**
 * @brief   恢复播放（同步，等待恢复完成）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_resume_sync(app_player_t *player);

/**
 * @brief   重置播放器到初始状态
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_reset(app_player_t *player);

/**
 * @brief   跳转到指定位置
 * @param   player 播放器实例
 * @param   seek_ms 跳转位置（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_seek(app_player_t *player, uint32_t seek_ms);

/**
 * @brief   获取播放器状态
 * @param   player 播放器实例
 * @return  播放器状态
 */
app_player_state_t app_player_get_state(app_player_t *player);

/**
 * @brief   获取当前播放位置
 * @param   player 播放器实例
 * @param   position 输出参数，当前位置（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_get_position(app_player_t *player, uint32_t *position);

/**
 * @brief   获取总时长
 * @param   player 播放器实例
 * @param   duration 输出参数，总时长（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_get_duration(app_player_t *player, uint32_t *duration);

/**
 * @brief   设置音量
 * @param   player 播放器实例
 * @param   volume 音量值（1-100）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_set_volume(app_player_t *player, uint8_t volume);

/**
 * @brief   开始流式播放
 * @param   player 播放器实例
 * @param   sample_rate 采样率（Hz，如 8000, 16000, 48000）
 * @param   channels 声道数（1=单声道, 2=立体声）
 * @param   bits 位深度（8, 16, 24, 32）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_play_stream(app_player_t *player, uint32_t sample_rate, uint8_t channels, uint8_t bits);

/**
 * @brief   写入流数据
 * @param   player 播放器实例
 * @param   data 数据指针
 * @param   size 数据大小（字节）
 * @param   timeout_ms 超时时间（毫秒）
 * @return  实际写入的字节数，<0 表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_write_stream(app_player_t *player, const uint8_t *data, uint32_t size, uint32_t timeout_ms);

/**
 * @brief   结束流式播放
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_finish_stream(app_player_t *player);

#ifdef __cplusplus
}
#endif

#endif // __LISTENAI_APP_PLAYER_H__
