/**
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define TAG "lisa_wifi"

#include "lisa_log.h"
#include "rf_cali.h"
#include "ls_crypto.h"
#include "ls_event.h"
#include "ls_wifi_type.h"
#include "net_def.h"
#include "ls_misc.h"
#include "lisa_wifi.h"
#include "sys_init.h"

#include <string.h>

// 保存用户设置的 ops
static lisa_wifi_ops_t g_user_ops = {0};

#if CONFIG_WIFI_LWIP_DIFF_CORE
#include "ic_lock.h"
#if CONFIG_WIFI
#include "ipc_slave.h"
#include "net_al.h"
#include "wifi_api.h"
#elif CONFIG_LWIP
#include "ipc_master.h"
#include "wlif.h"
#endif
#endif

static int _app_wifi_event_cb(void *arg, event_module_t event_module, int event_id, void *event_data)
{
    event_ap_sta_add_param_t *sta_add_param;
    event_ap_sta_del_param_t *sta_del_param;
    event_connect_fail_param_t *conn_fail_evt;
    event_disconnect_param_t *disc_evt;

    switch (event_id) 
    {
        case EVENT_WIFI_INIT_DONE:
        LISA_LOGI(TAG, "EVENT_WIFI_INIT_DONE");
        if (g_user_ops.init_done) {
            g_user_ops.init_done();
        }
        break;
        case EVENT_WIFI_CONNECTED:
        LISA_LOGI(TAG, "EVENT_WIFI_CONNECTED");
        break;
        case EVENT_WIFI_GOT_IP:
        LISA_LOGI(TAG, "EVENT_WIFI_GOT_IP");
        break;
        case EVENT_WIFI_STA_DHCP_FAIL:
        LISA_LOGI(TAG, "EVENT_WIFI_STA_DHCP_FAIL");
        break;
        case EVENT_WIFI_DISCONNECT:
        disc_evt = (event_disconnect_param_t *)event_data;
        LISA_LOGI(TAG, "EVENT_WIFI_DISCONNECT");
        break;
        case EVENT_WIFI_SCAN_DONE:
        LISA_LOGI(TAG, "EVENT_WIFI_SCAN_DONE");
        break;
        case EVENT_WIFI_STA_CONNECT_FAIL:
        conn_fail_evt = (event_connect_fail_param_t *)event_data;
        LISA_LOGI(TAG, "EVENT_WIFI_STA_CONNECT_FAIL, reason: %d", conn_fail_evt->reason_code);
        break;
        case EVENT_WIFI_AP_STARTED:
        LISA_LOGI(TAG, "EVENT_WIFI_AP_STARTED");
        break;
        case EVENT_WIFI_AP_STA_ADD:
        sta_add_param = (event_ap_sta_add_param_t *)event_data;
        LISA_LOGI(TAG, "EVENT_WIFI_AP_STA_ADD, sta_idx: %d", sta_add_param->sta_idx);
        break;
        case EVENT_WIFI_AP_STA_DEL:
        sta_del_param = (event_ap_sta_del_param_t *)event_data;
        LISA_LOGI(TAG, "EVENT_WIFI_AP_STA_DEL, sta_idx: %d", sta_del_param->sta_idx);
        break;
        case EVENT_WIFI_AP_STOPPED:
        LISA_LOGI(TAG, "EVENT_WIFI_AP_STOPPED");
        break;
        default:
        LISA_LOGI(TAG, "rx event <%d %d>", event_module, event_id);
        break;
    }

    return 0;
}

static int single_core_wifi_init(lisa_wifi_ops_t *ops)
{
    int ret = 0;

    if (ops == NULL || ops->custom_mac == NULL) {
        LOGE("ops or ops->custom_mac is NULL");
        return -1;
    }

    // 保存用户的 ops
    memcpy(&g_user_ops, ops, sizeof(lisa_wifi_ops_t));

    struct wifi_ops wifi_ops = {
        .get_mac = ops->custom_mac,
        .temp_update = ls_temp_por_update,
    };

    memset(_sshram, 0, (_eshram - _sshram));

    ret = ls_rf_cali_proc();
    if (ret != 0) {
        LOGE("WiFi calibration failed with error: %d", ret);
        return ret;
    }

    ls_crypto_init();

    ret = ls_event_init();
    if (ret != 0) {
        LOGE("Failed to initialize event system: %d", ret);
        return ret;
    }

    ret = ls_event_register_cb(EVENT_WIFI, EVENT_ID_ALL, _app_wifi_event_cb, NULL);
    if (ret != 0) {
        LOGE("Failed to register WiFi event callback: %d", ret);
        return ret;
    }

    ret = wifi_ops_register(&wifi_ops);
    if (ret != 0) {
        LOGE("Failed to register WiFi ops: %d", ret);
        return ret;
    }

    ret = wifi_init();
    if (ret != 0) {
        LOGE("Failed to initialize WiFi: %d", ret);
        return ret;
    }

    vrtc_init();
}


static int diff_core_lwip_init(void)
{
    ipc_master_wifi_init();

    // register event
    ls_event_init();
    ls_event_register_cb(EVENT_WIFI, EVENT_ID_ALL, _app_wifi_event_cb, NULL);

    return 0;
}


#if CONFIG_WIFI_LWIP_DIFF_CORE
#if CONFIG_WIFI

/**
 * @brief 双核模式下，WIFI协议栈侧，必须用这个实现，才能实现跨核获取mac地址（由LWIP侧提供）
 */
static int8_t custom_get_wifi_mac(uint8_t mac_addr[6])
{
    int8_t ret = 0;

    if (!mac_addr)
        return -1;
    ret = ls_get_mac_customized(mac_addr);
    return ret;
}

static int diff_core_wifi_init(void)
{
    int ret = 0;

    struct wifi_ops ops = {
        .get_mac = custom_get_wifi_mac,
        .temp_update = ls_temp_por_update,
    };
    ls_crypto_init();

    ret = ls_rf_cali_proc();
    if (ret != 0) {
        LOGE("WiFi calibration failed with error: %d", ret);
        return ret;
    }

    wifi_ops_register(&ops);

    ret = wifi_init();
    if (ret != 0) {
        LOGE("Failed to initialize WiFi: %d", ret);
        return ret;
    }

    vrtc_init();

    return ret;
}

/**
 * @brief 如果是双核模式，WIFI协议栈侧，不支持设置OPS
 */
int lisa_wifi_init(void){
    int ret = 0;

    ret = diff_core_wifi_init();
}
#elif CONFIG_LWIP

static lisa_wifi_ops_t m_ops;

/**
 * @brief 这个函数是被IPC调用的，用于WiFi协议栈侧获取MAC地址（用户设置自定义MAC地址）
 */
int8_t ls_get_mac_customized(uint8_t mac_addr[6])
{
    if (m_ops.custom_mac) {
        // 重定向到用户设置的custom_mac接口
        return m_ops.custom_mac(mac_addr);
    } else {
        LOGE("User not set custom_mac interface, peer core get mac failed");
        return -1;
    }
}

/**
 * @brief 如果是双核模式，LWIP侧，支持设置OPS
 */
int lisa_wifi_init(lisa_wifi_ops_t *ops)
{
    int ret = 0;
    if (ops == NULL) {
        LOGE("ops is NULL");
        return -1;
    }
    memcpy(&m_ops, ops, sizeof(lisa_wifi_ops_t));
    memcpy(&g_user_ops, ops, sizeof(lisa_wifi_ops_t));
    ret = diff_core_lwip_init();

    return ret;
}
#endif
#elif CONFIG_WIFI_LWIP_SAME_CORE
int lisa_wifi_init(lisa_wifi_ops_t *ops)
{
    int ret = 0;

    ret = single_core_wifi_init(ops);
    return ret;
}
#endif //CONFIG_WIFI_LWIP_DIFF_CORE



#if CONFIG_WIFI_LWIP_DIFF_CORE
#if CONFIG_WIFI
static int app_ipc_init(void)
{
    struct ipc_slave_cb_tag ipc_cb = {
        .ipc_wifi_tx = net_ipc_send,
        .ipc_wifi_rx_cfm = net_ipc_rx_cfm,
    };

    ipc_mem_init(1);
    ic_lock_init();
    ipc_slave_init(&ipc_cb);
    extern uint8_t _sshram[], _eshram[];
    memset(_sshram, 0, (_eshram - _sshram));

    return 0;
}

SYS_INIT(app_ipc_init, SYS_INIT_LEVEL_PRE_DEVICES_INIT, SYS_INIT_SUB_PRIORITY_MAX); /* 优先级 */
#elif CONFIG_LWIP
static int app_ipc_init(void)
{
    struct ipc_master_cb_tag ipc_cb = {
            .wifi_tx_data_cfm   = wlif_tx_cfm,
            .wifi_rx_data       = wlif_rx_buf_forward,
            .indication_handler = ipc_master_indication_handler
    };

    ic_lock_init();
    ipc_master_init(&ipc_cb);
    return 0;
}

SYS_INIT(app_ipc_init,SYS_INIT_LEVEL_PRE_DEVICES_INIT, SYS_INIT_SUB_PRIORITY_MAX);
#endif //CONFIG_WIFI
#endif //CONFIG_WIFI_LWIP_DIFF_CORE
