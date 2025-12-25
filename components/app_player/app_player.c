/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#include <stdio.h>
#include <string.h>
#include "lisa_mem.h"
#include "lisa_log.h"
#include "lisa_mutex.h"
#include "lisa_semaphore.h"
#include "lisa_thread.h"
#include "lisa_typedef.h"
#include "lisa_player.h"
#include "app_player.h"
#include "pa_manager.h"

#define TAG "APP_PLAYER"

#define APP_PLAYER_VOL_MIN (1)
#define APP_PLAYER_VOL_MAX (100)

#define CALLBACK_THREAD_STACK_SIZE (4096)
#define CALLBACK_THREAD_PRIORITY   (5)

/**
 * @brief 全局播放器 ID 计数器
 */
static uint32_t s_player_id_counter = 0;

/**
 * @brief 全局 ID 计数器锁
 */
static lisa_mutex_t *s_id_counter_lock = NULL;

/**
 * @brief 全局模块初始化标志
 */
static bool s_app_player_initialized = false;

/**
 * @brief 全局实例链表节点
 */
typedef struct player_instance_node {
    app_player_t *player;           /**< 播放器实例 */
    struct player_instance_node *next; /**< 下一个节点 */
} player_instance_node_t;

/**
 * @brief 全局实例链表头
 */
static player_instance_node_t *s_player_list_head = NULL;

/**
 * @brief 全局实例链表锁
 */
static lisa_mutex_t *s_player_list_lock = NULL;

/**
 * @brief 回调事件项
 */
typedef struct callback_event {
    app_player_event_t event;       /**< 事件类型 */
    struct callback_event *next;    /**< 链表指针 */
} callback_event_t;

/**
 * @brief 回调事件队列
 */
typedef struct {
    callback_event_t *head;         /**< 队列头 */
    callback_event_t *tail;         /**< 队列尾 */
    lisa_mutex_t *lock;             /**< 队列锁 */
    lisa_semaphore_t *sem;          /**< 队列信号量 */
    bool running;                   /**< 线程运行标志 */
} callback_queue_t;

/**
 * @brief 回调映射管理
 */
typedef struct {
    lisa_mutex_t *lock;            /**< 回调锁 */
    app_player_event_cb_t callback; /**< 事件回调函数 */
    void *user_data;                /**< 用户数据 */
} callback_map_t;

/**
 * @brief 播放器实例内部结构
 */
struct app_player_s {
    char *name;                     /**< 播放器名称 */
    uint32_t id;                    /**< 播放器 ID */
    PLAYER_HANDLE hld;              /**< lisa_player 句柄 */

    callback_map_t cb_map;          /**< 回调管理 */

    app_player_state_t state;       /**< 当前状态 */
    PlayerEvt last_evt;             /**< 最后一次事件 */

    bool is_preparing;              /**< 准备中标志 */
    bool wait_prepare_intercepted;  /**< 等待准备中断标志 */
    bool pause_preparing;           /**< 准备时暂停标志 */
    lisa_semaphore_t *preparing_sem; /**< 准备同步信号量 */

    uint8_t vol_min;                /**< 音量最小值 */
    uint8_t vol_max;                /**< 音量最大值 */

    bool is_stream_mode;            /**< 流式播放模式标志 */

    callback_queue_t *cb_queue;     /**< 回调事件队列 */
    lisa_thread_t *cb_thread;       /**< 回调处理线程 */
};

/**
 * @brief 初始化全局实例链表锁
 */
static void __init_player_list(void)
{
    if (!s_player_list_lock) {
        s_player_list_lock = lisa_mutex_create();
    }
}

/**
 * @brief 注册播放器实例到全局链表
 * @param player 播放器实例
 * @return 0成功，负数失败
 */
static int __register_player_instance(app_player_t *player)
{
    if (!player) {
        return -1;
    }

    __init_player_list();

    player_instance_node_t *node = lisa_mem_calloc(1, sizeof(player_instance_node_t));
    if (!node) {
        LISA_LOGE(TAG, "Register instance failed: no memory");
        return -1;
    }

    node->player = player;

    lisa_mutex_lock(s_player_list_lock, LISA_OS_WAIT_FOREVER);
    node->next = s_player_list_head;
    s_player_list_head = node;
    lisa_mutex_unlock(s_player_list_lock);

    LISA_LOGD(TAG, "Instance registered: id=%u", player->id);
    return 0;
}

/**
 * @brief 从全局链表注销播放器实例
 * @param player 播放器实例
 */
static void __unregister_player_instance(app_player_t *player)
{
    if (!player || !s_player_list_lock) {
        return;
    }

    lisa_mutex_lock(s_player_list_lock, LISA_OS_WAIT_FOREVER);

    player_instance_node_t **curr = &s_player_list_head;
    while (*curr) {
        if ((*curr)->player == player) {
            player_instance_node_t *to_free = *curr;
            *curr = (*curr)->next;
            lisa_mem_free(to_free);
            LISA_LOGD(TAG, "Instance unregistered: id=%u", player->id);
            break;
        }
        curr = &((*curr)->next);
    }

    lisa_mutex_unlock(s_player_list_lock);
}

/**
 * @brief 根据ID查找播放器实例
 * @param id 播放器ID
 * @return 播放器实例指针，未找到返回NULL
 */
static app_player_t *__find_player_by_id(uint32_t id)
{
    if (!s_player_list_lock) {
        return NULL;
    }

    app_player_t *result = NULL;

    lisa_mutex_lock(s_player_list_lock, LISA_OS_WAIT_FOREVER);

    player_instance_node_t *curr = s_player_list_head;
    while (curr) {
        if (curr->player && curr->player->id == id) {
            result = curr->player;
            break;
        }
        curr = curr->next;
    }

    lisa_mutex_unlock(s_player_list_lock);

    return result;
}

/**
 * @brief   初始化 app_player 模块
 * @param   config 初始化配置参数
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    必须在创建播放器实例前调用此函数
 */
int app_player_init(const app_player_config_t *config)
{
    if (!config) {
        LISA_LOGE(TAG, "Init failed: config is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!config->pa_ctrl_callback) {
        LISA_LOGE(TAG, "Init failed: pa_ctrl_callback is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (s_app_player_initialized) {
        LISA_LOGW(TAG, "App player already initialized");
        return APP_PLAYER_OK;
    }

    LISA_LOGI(TAG, "Initializing app_player module");

    // 初始化 PA 管理器
    pa_manager_config_t pa_config = {
        .ctrl_callback = config->pa_ctrl_callback
    };

    int ret = pa_manager_init(&pa_config);
    if (ret != 0) {
        LISA_LOGE(TAG, "Init failed: pa_manager_init error %d", ret);
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    lisa_player_set_loglev(3);

    s_app_player_initialized = true;

    LISA_LOGI(TAG, "App player module initialized successfully");
    return APP_PLAYER_OK;
}

/**
 * @brief   分配唯一的播放器 ID（线程安全）
 * @return  分配的 ID
 */
static uint32_t __alloc_player_id(void)
{
    // 延迟初始化全局锁（首次调用时创建）
    if (!s_id_counter_lock) {
        s_id_counter_lock = lisa_mutex_create();
        if (!s_id_counter_lock) {
            LISA_LOGE(TAG, "Failed to create ID counter lock");
            return 0;  // 返回 0 表示失败
        }
    }

    lisa_mutex_lock(s_id_counter_lock, LISA_OS_WAIT_FOREVER);
    uint32_t id = s_player_id_counter++;
    lisa_mutex_unlock(s_id_counter_lock);

    return id;
}

/**
 * @brief 将lisa_player事件转换为app_player事件
 * @param evt lisa_player事件
 * @return app_player事件
 */
static app_player_event_t __convert_player_evt_to_app_event(PlayerEvt evt)
{
    switch (evt) {
        case PLAYER_EVT_PREPARED:
            return APP_PLAYER_EVENT_PREPARED;
        case PLAYER_EVT_PLAYING:
            return APP_PLAYER_EVENT_PLAYING;
        case PLAYER_EVT_PAUSED:
            return APP_PLAYER_EVENT_PAUSED;
        case PLAYER_EVT_STOPED:
            return APP_PLAYER_EVENT_STOPPED;
        case PLAYER_EVT_PLAYBACK_COMPLETE:
            return APP_PLAYER_EVENT_COMPLETED;
        case PLAYER_EVT_SEEK_COMPLETE:
            return APP_PLAYER_EVENT_SEEK_COMPLETE;
        case PLAYER_EVT_ERROR:
        default:
            return APP_PLAYER_EVENT_ERROR;
    }
}

/**
 * @brief 将事件加入回调队列
 * @param player 播放器实例
 * @param event 事件类型
 * @return 0成功，负数失败
 */
static int __enqueue_callback_event(app_player_t *player, app_player_event_t event)
{
    if (!player || !player->cb_queue) {
        return -1;
    }

    // 创建事件
    callback_event_t *evt = lisa_mem_calloc(1, sizeof(callback_event_t));
    if (!evt) {
        LISA_LOGE(TAG, "Enqueue event failed: no memory");
        return -1;
    }

    evt->event = event;
    evt->next = NULL;

    // 加入队列
    callback_queue_t *queue = player->cb_queue;
    lisa_mutex_lock(queue->lock, LISA_OS_WAIT_FOREVER);

    if (queue->tail) {
        queue->tail->next = evt;
    } else {
        queue->head = evt;
    }
    queue->tail = evt;

    lisa_mutex_unlock(queue->lock);

    // 通知回调线程
    lisa_semaphore_give(queue->sem);

    return 0;
}

/**
 * @brief 回调处理线程（每个实例独立）
 * @param arg 播放器实例指针
 */
static void __callback_thread_func(void *arg)
{
    app_player_t *player = (app_player_t *)arg;
    if (!player || !player->cb_queue) {
        return;
    }

    callback_queue_t *queue = player->cb_queue;

    LISA_LOGI(TAG, "Callback thread started for player[%d] %s", player->id, player->name);

    while (queue->running) {
        // 等待事件
        if (lisa_semaphore_take(queue->sem, LISA_OS_WAIT_FOREVER) != 0) {
            continue;
        }

        while (1) {
            // 从队列取出事件
            lisa_mutex_lock(queue->lock, LISA_OS_WAIT_FOREVER);
            callback_event_t *evt = queue->head;
            if (evt) {
                queue->head = evt->next;
                if (!queue->head) {
                    queue->tail = NULL;
                }
            }
            lisa_mutex_unlock(queue->lock);

            if (!evt) {
                break; // 队列为空
            }

            // 读取回调信息
            lisa_mutex_lock(player->cb_map.lock, LISA_OS_WAIT_FOREVER);
            app_player_event_cb_t cb = player->cb_map.callback;
            void *user_data = player->cb_map.user_data;
            lisa_mutex_unlock(player->cb_map.lock);

            // 调用用户回调（不持锁）
            if (cb) {
                cb(player, evt->event, user_data);
            }

            // 释放事件内存
            lisa_mem_free(evt);
        }
    }

    LISA_LOGI(TAG, "Callback thread stopped for player[%d] %s", player->id, player->name);
}

/**
 * @brief lisa_player回调处理函数（中间层，快速返回）
 * @param evt lisa_player事件
 * @param arg1 参数1
 * @param arg2 参数2（保留）
 * @param id 播放器ID
 * @return 0成功，负数失败
 *
 * @note 关键逻辑：
 * 1. PREPARED事件：根据标志决定是否自动播放
 * 2. 播放结束事件：关闭PA
 * 3. ERROR事件：自动reset播放器
 * 4. 中断标志处理：唤醒等待的preparing信号量
 */
static int __lisa_player_callback_handler(PlayerEvt evt, int arg1, int arg2, int id)
{
    // 通过ID查找实例
    app_player_t *player = __find_player_by_id(id);
    if (!player) {
        LISA_LOGE(TAG, "Callback: player not found for id=%d", id);
        return -1;
    }

    LISA_LOGI(TAG, "Player[%d] %s evt=%d", id, player->name, evt);

    // 标志：是否忽略自动播放
    bool ignore_play = false;

    // 清除preparing标志
    player->is_preparing = false;

    // 如果正在等待中断，唤醒信号量
    if (player->wait_prepare_intercepted) {
        ignore_play = true;
        lisa_semaphore_give(player->preparing_sem);
    }

    // 特殊事件处理（同步执行，快速返回）
    switch (evt) {
        case PLAYER_EVT_PREPARED: {
            if (!ignore_play) {
                if (!player->pause_preparing) {
                    // 自动开始播放
                    if (lisa_player_play(player->hld) == PLAYER_OP_FAIL) {
                        LISA_LOGE(TAG, "Auto play failed: %s", player->name);
                        // 播放失败，通知错误事件
                        __enqueue_callback_event(player, APP_PLAYER_EVENT_ERROR);
                        return 0;
                    }
                } else {
                    // 准备时被暂停，直接通知暂停事件
                    LISA_LOGD(TAG, "Player %s has pause when preparing", player->name);
                    __enqueue_callback_event(player, APP_PLAYER_EVENT_PAUSED);
                    return 0;
                }
            }
            // PREPARED事件不通知用户（因为会自动触发PLAYING）
            return 0;
        }

        case PLAYER_EVT_PAUSED:
        case PLAYER_EVT_STOPED:
        case PLAYER_EVT_PLAYBACK_COMPLETE:
        case PLAYER_EVT_ERROR: {
            // 特殊情况：Stop后立即来Error，不需要再关闭PA
            if (player->last_evt == PLAYER_EVT_STOPED && evt == PLAYER_EVT_ERROR) {
                LISA_LOGD(TAG, "Player %s: skip PA off after stop+error", player->name);
            } else {
                // 播放结束，延迟关闭PA
                pa_manager_control(0, CONFIG_APP_PLAYER_PA_OFF_DELAY_MS);
            }

            // ERROR事件需要自动reset
            if (evt == PLAYER_EVT_ERROR) {
                LISA_LOGW(TAG, "Player %s error, auto reset", player->name);
                lisa_player_reset(player->hld);
            }

            // fall through，继续处理
            break;
        }

        case PLAYER_EVT_PLAYING: {
            // 播放中，确保PA开启
            pa_manager_control(1, 0);
            break;
        }

        default:
            break;
    }

    // 更新内部状态
    player->last_evt = evt;

    // 转换事件并加入队列（异步通知用户）
    app_player_event_t app_evt = __convert_player_evt_to_app_event(evt);
    __enqueue_callback_event(player, app_evt);

    return 0;
}

/**
 * @brief   创建播放器实例
 * @param   name 播放器名称
 * @return  播放器实例指针，失败返回 NULL
 */
app_player_t *app_player_create(const char *name)
{
    if (!name) {
        LISA_LOGE(TAG, "Create failed: name is NULL");
        return NULL;
    }

    if (!s_app_player_initialized) {
        LISA_LOGE(TAG, "Create failed: app_player not initialized, call app_player_init first");
        return NULL;
    }

    LISA_LOGI(TAG, "Creating player: %s", name);

    // 分配播放器结构体
    app_player_t *player = (app_player_t *)lisa_mem_calloc(1, sizeof(app_player_t));
    if (!player) {
        LISA_LOGE(TAG, "Create failed: no memory for player");
        return NULL;
    }

    // 复制名称
    player->name = lisa_mem_alloc(strlen(name) + 1);
    if (!player->name) {
        LISA_LOGE(TAG, "Create failed: no memory for name");
        goto _err;
    }
    strcpy(player->name, name);

    // 分配唯一 ID（线程安全）
    player->id = __alloc_player_id();

    // 创建底层播放器句柄
    player->hld = lisa_player_create(name, player->id);
    if (!player->hld) {
        LISA_LOGE(TAG, "Create failed: lisa_player_create failed");
        goto _err;
    }

    // 初始化回调管理
    player->cb_map.lock = lisa_mutex_create();
    if (!player->cb_map.lock) {
        LISA_LOGE(TAG, "Create failed: mutex create failed");
        goto _err;
    }
    player->cb_map.callback = NULL;
    player->cb_map.user_data = NULL;

    // 创建准备信号量
    player->preparing_sem = lisa_semaphore_create(1);
    if (!player->preparing_sem) {
        LISA_LOGE(TAG, "Create failed: semaphore create failed");
        goto _err;
    }

    // 初始化状态
    player->state = APP_PLAYER_STATE_IDLE;
    player->last_evt = PLAYER_EVT_INIT;
    player->is_preparing = false;
    player->wait_prepare_intercepted = false;
    player->pause_preparing = false;
    player->is_stream_mode = false;

    // 初始化音量范围
    player->vol_min = APP_PLAYER_VOL_MIN;
    player->vol_max = APP_PLAYER_VOL_MAX;

    // 创建回调事件队列
    player->cb_queue = lisa_mem_calloc(1, sizeof(callback_queue_t));
    if (!player->cb_queue) {
        LISA_LOGE(TAG, "Create failed: no memory for callback queue");
        goto _err;
    }

    player->cb_queue->lock = lisa_mutex_create();
    if (!player->cb_queue->lock) {
        LISA_LOGE(TAG, "Create failed: callback queue mutex create failed");
        goto _err;
    }

    player->cb_queue->sem = lisa_semaphore_create(1);
    if (!player->cb_queue->sem) {
        LISA_LOGE(TAG, "Create failed: callback queue semaphore create failed");
        goto _err;
    }

    player->cb_queue->head = NULL;
    player->cb_queue->tail = NULL;
    player->cb_queue->running = true;

    // 创建回调处理线程
    char thread_name[32];
    snprintf(thread_name, sizeof(thread_name), "cb_%s", name);
    lisa_thread_attr_t thread_attr = {
        .name = (uint8_t *)thread_name,
        .stack_size = CALLBACK_THREAD_STACK_SIZE,
        .priority = CALLBACK_THREAD_PRIORITY
    };
    player->cb_thread = lisa_thread_create(&thread_attr,
                                           __callback_thread_func,
                                           player);
    if (!player->cb_thread) {
        LISA_LOGE(TAG, "Create failed: callback thread create failed");
        player->cb_queue->running = false;
        goto _err;
    }

    // 注册lisa_player回调
    if (lisa_player_set_callback(player->hld, __lisa_player_callback_handler) != PLAYER_OK) {
        LISA_LOGE(TAG, "Create failed: set lisa_player callback failed");
        player->cb_queue->running = false;
        lisa_semaphore_give(player->cb_queue->sem); // 唤醒线程退出
        player->cb_thread = NULL;
        goto _err;
    }

    // 注册实例到全局链表
    if (__register_player_instance(player) != 0) {
        LISA_LOGE(TAG, "Create failed: register instance failed");
        player->cb_queue->running = false;
        lisa_semaphore_give(player->cb_queue->sem); // 唤醒线程退出
        player->cb_thread = NULL;
        goto _err;
    }

    LISA_LOGI(TAG, "Player created successfully: %s (id=%u, handle=%p)", name, player->id, player);

    return player;

_err:
    // 统一错误处理：按相反顺序清理资源
    if (player->cb_queue) {
        if (player->cb_queue->sem) {
            lisa_semaphore_delete(player->cb_queue->sem);
        }
        if (player->cb_queue->lock) {
            lisa_mutex_delete(player->cb_queue->lock);
        }
        lisa_mem_free(player->cb_queue);
    }

    if (player->preparing_sem) {
        lisa_semaphore_delete(player->preparing_sem);
    }

    if (player->cb_map.lock) {
        lisa_mutex_delete(player->cb_map.lock);
    }

    if (player->hld) {
        lisa_player_destory(player->hld);
    }

    if (player->name) {
        lisa_mem_free(player->name);
    }

    lisa_mem_free(player);

    return NULL;
}

/**
 * @brief   注册事件回调
 * @param   player 播放器实例
 * @param   event_cb 事件回调函数
 * @param   user_data 用户数据
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    建议在首次播放前调用
 */
int app_player_register_callback(app_player_t *player, app_player_event_cb_t event_cb, void *user_data)
{
    if (!player) {
        LISA_LOGE(TAG, "Register callback failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!event_cb) {
        LISA_LOGE(TAG, "Register callback failed: event_cb is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Registering callback for player: %s (id=%u)", player->name, player->id);

    // 加锁保护回调注册
    lisa_mutex_lock(player->cb_map.lock, LISA_OS_WAIT_FOREVER);

    player->cb_map.callback = event_cb;
    player->cb_map.user_data = user_data;

    lisa_mutex_unlock(player->cb_map.lock);

    LISA_LOGD(TAG, "Callback registered successfully: %s (cb=%p, user_data=%p)",
              player->name, event_cb, user_data);

    return APP_PLAYER_OK;
}

/**
 * @brief 准备状态检查，如果正在准备则等待并中断
 * @param player 播放器实例
 * @return true 需要reset，false 已处理完毕
 *
 * @note 关键逻辑：
 * 1. 如果播放器正在preparing状态，需要先中断当前准备过程
 * 2. 调用lisa_player_pre_close关闭准备流程
 * 3. 等待preparing完成（通过信号量同步）
 * 4. 停止并reset播放器
 */
static bool __player_prepare_check(app_player_t *player)
{
    if (!player) {
        return false;
    }

    if (player->is_preparing) {
        // is_preparing判断完后打印后，可能引起时间片由player回调线程调度
        LISA_LOGD(TAG, "Wait %s prepare complete...", player->name);
        lisa_player_pre_close(player->hld);

        // 回调线程执行后，is_preparing会被置为false
        // 因此此处信号量可能会一直等待
        if (player->is_preparing) {
            player->wait_prepare_intercepted = true;
            lisa_semaphore_take(player->preparing_sem, LISA_OS_WAIT_FOREVER);
            player->wait_prepare_intercepted = false;
        }

        LISA_LOGD(TAG, "Pre %s prepare complete", player->name);
        lisa_player_stop_sync(player->hld);
        lisa_player_reset(player->hld);
        LISA_LOGD(TAG, "Pre %s status check end", player->name);
        return false;
    }

    return true;
}

/**
 * @brief   播放音频（扩展版本，支持播放选项）
 * @param   player 播放器实例
 * @param   opt 播放选项
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    支持URL播放和流式播放模式
 */
int app_player_play_ex(app_player_t *player, const app_player_play_opt_t *opt)
{
    if (!player) {
        LISA_LOGE(TAG, "Play failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!opt) {
        LISA_LOGE(TAG, "Play failed: opt is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Play ex: %s, url=%s, throw_time=%d",
              player->name,
              opt->url ? opt->url : "NULL",
              opt->throw_time_ms);

    if (!opt->url) {
        LISA_LOGE(TAG, "Play failed: url is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    // 开启PA
    pa_manager_control(1, 0);

    // 检查并处理preparing状态
    if (__player_prepare_check(player)) {
        // 如果返回true，需要reset
        lisa_player_reset(player->hld);
    }

    // 设置流式模式标志为false（URL播放模式）
    player->is_stream_mode = false;

    // 设置低能量抛弃时间（用于抛掉开头静音）
    if (opt->throw_time_ms > 0) {
        lisa_player_throw_low_energy(player->hld, opt->throw_time_ms);
    }

    // 设置preparing标志
    player->is_preparing = true;
    player->pause_preparing = false;

    // 设置URL并准备
    PlayerErr ret = lisa_player_seturl(player->hld, opt->url);
    if (ret != PLAYER_OK) {
        LISA_LOGE(TAG, "Play failed: seturl error %d", ret);
        player->is_preparing = false;
        return APP_PLAYER_ERR_IO;
    }

    LISA_LOGI(TAG, "Play started: %s", player->name);
    return APP_PLAYER_OK;
}

/**
 * @brief   播放音频（简化版本）
 * @param   player 播放器实例
 * @param   url 音频资源URL
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_play(app_player_t *player, const char *url)
{
    if (!player) {
        LISA_LOGE(TAG, "Play failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!url) {
        LISA_LOGE(TAG, "Play failed: url is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    // 构造播放选项
    app_player_play_opt_t opt = {
        .url = url,
        .throw_time_ms = 0,
    };

    return app_player_play_ex(player, &opt);
}

/**
 * @brief   停止播放（异步）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    异步停止，立即返回，停止完成后会收到STOPPED事件
 */
int app_player_stop(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Stop failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Stop: %s", player->name);

    // 关闭PA
    pa_manager_control(0, CONFIG_APP_PLAYER_PA_OFF_DELAY_MS);

    // 检查并处理preparing状态
    if (__player_prepare_check(player)) {
        // 不在preparing状态，直接调用stop
        lisa_player_stop(player->hld);
    }
    // 如果在preparing状态，__player_prepare_check已经处理完毕（stop_sync + reset）

    return APP_PLAYER_OK;
}

/**
 * @brief   停止播放（同步，等待停止完成）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    同步停止，等待停止完成后返回
 */
int app_player_stop_sync(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Stop sync failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Stop sync: %s", player->name);

    // 关闭PA
    pa_manager_control(0, CONFIG_APP_PLAYER_PA_OFF_DELAY_MS);

    // 检查并处理preparing状态
    if (__player_prepare_check(player)) {
        // 不在preparing状态，调用同步stop
        int ret = lisa_player_stop_sync(player->hld);
        if (ret != PLAYER_OK) {
            // 同步stop失败，手动发送STOPPED事件
            LISA_LOGW(TAG, "Stop sync failed: %d, manually send event", ret);
            __enqueue_callback_event(player, APP_PLAYER_EVENT_STOPPED);
        }
    } else {
        // 在preparing状态，__player_prepare_check已经处理完毕
        // 手动发送STOPPED事件（因为已经reset，不会有回调）
        __enqueue_callback_event(player, APP_PLAYER_EVENT_STOPPED);
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   暂停播放
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    如果正在准备阶段，则设置pause_preparing标志，准备完成后不会自动播放
 */
int app_player_pause(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Pause failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Pause: %s", player->name);

    // 关闭PA
    pa_manager_control(0, CONFIG_APP_PLAYER_PA_OFF_DELAY_MS);

    // 如果正在准备中，设置pause_preparing标志
    // 准备完成后会直接进入暂停状态，不会自动播放
    if (player->is_preparing) {
        LISA_LOGD(TAG, "Player %s is preparing, set pause_preparing flag", player->name);
        player->pause_preparing = true;
    } else {
        // 否则直接调用底层暂停
        PlayerErr ret = lisa_player_pause(player->hld);
        if (ret != PLAYER_OK) {
            LISA_LOGE(TAG, "Pause failed: lisa_player_pause error %d", ret);
            return APP_PLAYER_ERR_INVALID_STATE;
        }
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   恢复播放（异步）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    如果在准备阶段被暂停，则清除pause_preparing标志并开始播放
 */
int app_player_resume(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Resume failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Resume: %s", player->name);

    // 开启PA
    pa_manager_control(1, 0);

    // 如果是在准备阶段被暂停的，清除pause_preparing标志并开始播放
    if (player->pause_preparing) {
        LISA_LOGD(TAG, "Player %s was paused during preparing, start playing", player->name);
        player->pause_preparing = false;
        PlayerErr ret = lisa_player_play(player->hld);
        if (ret != PLAYER_OK) {
            LISA_LOGE(TAG, "Resume failed: lisa_player_play error %d", ret);
            return APP_PLAYER_ERR_INVALID_STATE;
        }
    } else {
        // 否则调用底层的恢复接口
        PlayerErr ret = lisa_player_resume(player->hld);
        if (ret != PLAYER_OK) {
            LISA_LOGE(TAG, "Resume failed: lisa_player_resume error %d", ret);
            return APP_PLAYER_ERR_INVALID_STATE;
        }
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   恢复播放（同步，等待恢复完成）
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    同步版本，等待恢复完成后返回
 */
int app_player_resume_sync(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Resume sync failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Resume sync: %s", player->name);

    // 开启PA
    pa_manager_control(1, 0);

    // 如果是在准备阶段被暂停的，清除pause_preparing标志并开始播放
    if (player->pause_preparing) {
        LISA_LOGD(TAG, "Player %s was paused during preparing, start playing", player->name);
        player->pause_preparing = false;
        PlayerErr ret = lisa_player_play(player->hld);
        if (ret != PLAYER_OK) {
            LISA_LOGE(TAG, "Resume sync failed: lisa_player_play error %d", ret);
            return APP_PLAYER_ERR_INVALID_STATE;
        }
    } else {
        // 否则调用底层的同步恢复接口
        PlayerErr ret = lisa_player_resume_sync(player->hld);
        if (ret != PLAYER_OK) {
            LISA_LOGE(TAG, "Resume sync failed: lisa_player_resume_sync error %d", ret);
            return APP_PLAYER_ERR_INVALID_STATE;
        }
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   重置播放器到初始状态
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    重置后播放器回到IDLE状态，清除所有播放相关的标志和状态
 */
int app_player_reset(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Reset failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Reset: %s", player->name);

    // 清除准备中标志
    player->is_preparing = false;
    player->wait_prepare_intercepted = false;
    player->pause_preparing = false;

    // 调用底层reset
    PlayerErr ret = lisa_player_reset(player->hld);
    if (ret != PLAYER_OK) {
        LISA_LOGE(TAG, "Reset failed: lisa_player_reset error %d", ret);
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    // 更新状态为IDLE
    player->state = APP_PLAYER_STATE_IDLE;
    player->last_evt = PLAYER_EVT_INIT;

    LISA_LOGD(TAG, "Player %s reset to IDLE state", player->name);

    return APP_PLAYER_OK;
}

/**
 * @brief   跳转到指定位置
 * @param   player 播放器实例
 * @param   seek_ms 跳转位置（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    异步操作，跳转完成后会收到 SEEK_COMPLETE 事件
 */
int app_player_seek(app_player_t *player, uint32_t seek_ms)
{
    if (!player) {
        LISA_LOGE(TAG, "Seek failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Seek: %s to %u ms", player->name, seek_ms);

    // 调用底层seek
    PlayerErr ret = lisa_player_seek(player->hld, seek_ms);
    if (ret != PLAYER_OK) {
        LISA_LOGE(TAG, "Seek failed: lisa_player_seek error %d", ret);
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   获取播放器状态
 * @param   player 播放器实例
 * @return  播放器状态
 */
app_player_state_t app_player_get_state(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Get state failed: player is NULL");
        return APP_PLAYER_STATE_ERROR;
    }

    // 获取底层播放器状态
    PlayerState state = lisa_player_get_state(player->hld);

    // 转换为app_player状态
    app_player_state_t app_state;
    switch (state) {
        case PLAYER_ST_NONE:
            app_state = APP_PLAYER_STATE_IDLE;
            break;
        case PLAYER_ST_READY_TO_PLAY:
            app_state = APP_PLAYER_STATE_PREPARING;
            break;
        case PLAYER_ST_PREPARED:
            app_state = APP_PLAYER_STATE_PREPARED;
            break;
        case PLAYER_ST_PLAYING:
            app_state = APP_PLAYER_STATE_PLAYING;
            break;
        case PLAYER_ST_PAUSED:
            app_state = APP_PLAYER_STATE_PAUSED;
            break;
        case PLAYER_ST_STOPED:
            app_state = APP_PLAYER_STATE_STOPPED;
            break;
        case PLAYER_ST_PLAYBACK_COMPLETE:
            app_state = APP_PLAYER_STATE_STOPPED;
            break;
        case PLAYER_ST_ERROR:
        default:
            app_state = APP_PLAYER_STATE_ERROR;
            break;
    }

    // 更新内部状态缓存
    player->state = app_state;

    return app_state;
}

/**
 * @brief   获取当前播放位置
 * @param   player 播放器实例
 * @param   position 输出参数，当前位置（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_get_position(app_player_t *player, uint32_t *position)
{
    if (!player) {
        LISA_LOGE(TAG, "Get position failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!position) {
        LISA_LOGE(TAG, "Get position failed: position is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    // 获取底层播放位置
    int32_t pos = lisa_player_get_pos(player->hld);
    if (pos < 0) {
        LISA_LOGE(TAG, "Get position failed: lisa_player_get_pos error %d", pos);
        *position = 0;
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    *position = (uint32_t)pos;

    return APP_PLAYER_OK;
}

/**
 * @brief   获取总时长
 * @param   player 播放器实例
 * @param   duration 输出参数，总时长（毫秒）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_get_duration(app_player_t *player, uint32_t *duration)
{
    if (!player) {
        LISA_LOGE(TAG, "Get duration failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!duration) {
        LISA_LOGE(TAG, "Get duration failed: duration is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    // 获取底层播放时长
    int32_t dur = lisa_player_get_duration(player->hld);
    if (dur < 0) {
        LISA_LOGE(TAG, "Get duration failed: lisa_player_get_duration error %d", dur);
        *duration = 0;
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    *duration = (uint32_t)dur;

    return APP_PLAYER_OK;
}

/**
 * @brief   设置音量
 * @param   player 播放器实例
 * @param   volume 音量值（1-100）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    音量会根据播放器的音量范围进行映射转换
 */
int app_player_set_volume(app_player_t *player, uint8_t volume)
{
    if (!player) {
        LISA_LOGE(TAG, "Set volume failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    // 检查音量范围
    if (volume < APP_PLAYER_VOL_MIN || volume > APP_PLAYER_VOL_MAX) {
        LISA_LOGE(TAG, "Set volume failed: volume %d out of range [%d, %d]",
                  volume, APP_PLAYER_VOL_MIN, APP_PLAYER_VOL_MAX);
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Set volume: %d", volume);

    // 调用底层设置音量
    PlayerErr ret = lisa_player_set_vol(player->hld, volume);
    if (ret != PLAYER_OK) {
        LISA_LOGE(TAG, "Set volume failed: lisa_player_set_vol error %d", ret);
        return APP_PLAYER_ERR_INVALID_STATE;
    }

    return APP_PLAYER_OK;
}

/**
 * @brief   开始流式播放
 * @param   player 播放器实例
 * @param   sample_rate 采样率（Hz，如 8000, 16000, 48000）
 * @param   channels 声道数（1=单声道, 2=立体声）
 * @param   bits 位深度（8, 16, 24, 32）
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_play_stream(app_player_t *player, uint32_t sample_rate, uint8_t channels, uint8_t bits)
{
    if (!player) {
        LISA_LOGE(TAG, "Play stream failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGW(TAG, "Play stream not supported: sample_rate=%u, channels=%u, bits=%u",
              sample_rate, channels, bits);

    return APP_PLAYER_ERR_NOT_SUPPORTED;
}

/**
 * @brief   写入流数据
 * @param   player 播放器实例
 * @param   data 数据指针
 * @param   size 数据大小（字节）
 * @param   timeout_ms 超时时间（毫秒）
 * @return  实际写入的字节数，<0 表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_write_stream(app_player_t *player, const uint8_t *data, uint32_t size, uint32_t timeout_ms)
{
    if (!player) {
        LISA_LOGE(TAG, "Write stream failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    if (!data) {
        LISA_LOGE(TAG, "Write stream failed: data is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGW(TAG, "Write stream not supported: size=%u, timeout=%u", size, timeout_ms);

    return APP_PLAYER_ERR_NOT_SUPPORTED;
}

/**
 * @brief   结束流式播放
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 * @note    此接口暂未实现，预留用于未来支持
 */
int app_player_finish_stream(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Finish stream failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGW(TAG, "Finish stream not supported");

    return APP_PLAYER_ERR_NOT_SUPPORTED;
}

/**
 * @brief   销毁播放器实例
 * @param   player 播放器实例
 * @return  APP_PLAYER_OK 成功，其他表示错误
 */
int app_player_destroy(app_player_t *player)
{
    if (!player) {
        LISA_LOGE(TAG, "Destroy failed: player is NULL");
        return APP_PLAYER_ERR_INVALID_PARAM;
    }

    LISA_LOGI(TAG, "Destroying player: %s (id=%u)", player->name, player->id);

    // 从全局链表注销实例
    __unregister_player_instance(player);

    // 停止回调线程
    if (player->cb_queue) {
        player->cb_queue->running = false;
        lisa_semaphore_give(player->cb_queue->sem); // 唤醒线程退出
        player->cb_thread = NULL;
    }

    // 清空并销毁回调队列
    if (player->cb_queue) {
        // 清空队列中的所有事件
        lisa_mutex_lock(player->cb_queue->lock, LISA_OS_WAIT_FOREVER);
        callback_event_t *evt = player->cb_queue->head;
        while (evt) {
            callback_event_t *next = evt->next;
            lisa_mem_free(evt);
            evt = next;
        }
        player->cb_queue->head = NULL;
        player->cb_queue->tail = NULL;
        lisa_mutex_unlock(player->cb_queue->lock);

        // 销毁队列资源
        if (player->cb_queue->sem) {
            lisa_semaphore_delete(player->cb_queue->sem);
        }
        if (player->cb_queue->lock) {
            lisa_mutex_delete(player->cb_queue->lock);
        }
        lisa_mem_free(player->cb_queue);
        player->cb_queue = NULL;
    }

    // 销毁底层播放器
    if (player->hld) {
        lisa_player_destory(player->hld);
        player->hld = NULL;
    }

    // 销毁准备信号量
    if (player->preparing_sem) {
        lisa_semaphore_delete(player->preparing_sem);
        player->preparing_sem = NULL;
    }

    // 销毁回调管理锁
    if (player->cb_map.lock) {
        lisa_mutex_delete(player->cb_map.lock);
        player->cb_map.lock = NULL;
    }

    // 释放名称内存
    if (player->name) {
        LISA_LOGI(TAG, "Player destroyed: %s (id=%u)", player->name, player->id);
        lisa_mem_free(player->name);
        player->name = NULL;
    }

    // 释放播放器结构体
    lisa_mem_free(player);

    return APP_PLAYER_OK;
}
