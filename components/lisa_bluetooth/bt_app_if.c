/**
 * @file bt_app_if.c
 * @brief 
 * @version 0.1
 * @date 2025-12-05
 * 
 * @copyright Copyright (c) 2018 - 2025 shenzhen listenai co., ltd.
 * 
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <assert.h>
#include <stdlib.h>    // standard lib functions
#include <stddef.h>    // standard definitions
#include <stdint.h>    // standard integer definition
#include <stdbool.h>   // boolean definition

#include "nvs.h"

#include "ble_task.h"
#include "ble_drv.h"
#include "ble_plf_config.h"
#include "ble_gap.h"
#include "ble_prf.h"

#include "bt_stack_if.h"
#include "bt_ble_if.h"
#include "bt_app_if.h"
#include "bt_os_task.h"

#include "diss.h"

#include "lisa_bluetooth.h"
#include "lisa_bluetooth_gap.h"

#include "lisa_log.h"
#define TAG "bt_app_if"

#ifndef ASSERT_ERR
#define ASSERT_ERR( x ) configASSERT( x )
#endif

/*
 * LOCAL FUNCTIONS DECLARATION
 ****************************************************************************************
 */
extern uint8_t bt_stack_ble_hid_send(uint8_t conidx, uint8_t report_idx, uint8_t length, uint8_t* value);
extern void bt_stack_ble_adv_start(ble_adv_cfg_t *adv_cfg);
extern uint8_t bt_stack_nvs_get(uint8_t param_id, uint8_t * lengthPtr, uint8_t *buf);
extern void bt_stack_ble_adv_stop(uint8_t adv_id);

/*
 * LOCAL VARIABLES
 ****************************************************************************************
 */


/*
 * GLOBAL VARIABLES
 ****************************************************************************************
 */
#if (ADV_USER_DATA)
extern ble_gap_cfg_t bt_stack_dev_cfg;

// Company identifiers
// https://bitbucket.org/bluetooth-SIG/public/src/main/assigned_numbers/company_identifiers/company_identifiers.yaml
//  - value: 0x0AAB
//      name: Anhui Listenai Co., Ltd.
#define BLE_COMP_ID_LISTENAI    0xAB, 0x0A
// Manufacturer
uint8_t manufacturer_data[18] =
{
    BLE_COMP_ID_LISTENAI, // Company ID
    0xa1, 0xdc, 0xa8, 0x76, 0x83, 0x65, 0x73, 0x83,
    0x72, 0x65, 0x82, 0x67, 0x83, 0x68, 0x00, 0x78,
};



#if defined(__GNUC__)
__attribute__((weak))
#endif
const uint8_t* lisa_bt_get_adv_data(uint8_t *len)
{
    *len = 0;
    return NULL;
}

#if defined(__GNUC__)
__attribute__((weak))
#endif
const uint8_t* lisa_bt_get_scan_rsp_data(uint8_t *len)
{
    *len = 0;
    return NULL;
}

#endif
/*
 * LOCAL FUNCTIONS
 ****************************************************************************************
 */
/**
 ****************************************************************************************
 * @brief initialize platform
 *
 *
 ****************************************************************************************
 */

/*
 * GLOBAL FUNCTIONS
 ****************************************************************************************
 */
uint8_t app_ble_adv_start(uint8_t adv_id, uint8_t adv_type)
{
    uint8_t status = 0;

    btos_event_t ev;
    ble_adv_info_t *adv_info;
    uint16_t ev_len = sizeof(btos_msg_t) + sizeof(ble_adv_info_t);
    
    ev.msg_body = btos_malloc(ev_len);
    ev.msg_body->msg_id = BT_OS_ADV_START_EVT;
    ev.msg_body->param_len = ev_len;
    
    adv_info = (ble_adv_info_t *)ev.msg_body->param;
    adv_info->adv_id = adv_id;
    adv_info->adv_type = adv_type;

    LISA_LOGI(TAG, "adv start:%d,%d", adv_id, adv_type);

    status = btos_send_event(OS_TASK_ID_BT, &ev, (uint32_t)BTOS_TASK_MAX_DELAY);
    return status;
}

uint8_t app_ble_adv_stop(uint8_t adv_id)
{
    btos_event_t ev;
    ble_adv_info_t *adv_info;
    uint16_t ev_len = sizeof(btos_msg_t) + sizeof(ble_adv_info_t);
    
    ev.msg_body = btos_malloc(ev_len);
    ev.msg_body->msg_id = BT_OS_ADV_STOP_EVT;
    ev.msg_body->param_len = ev_len;
    
    adv_info = (ble_adv_info_t *)ev.msg_body->param;
    adv_info->adv_id = adv_id;
    adv_info->adv_type = 0;

    LISA_LOGI(TAG, "adv stop:%d", adv_id);

    return btos_send_event(OS_TASK_ID_BT, &ev, (uint32_t)BTOS_TASK_MAX_DELAY);
}

#if (ADV_USER_DATA)

uint8_t ble_gen_user_adv_data(uint8_t *p_data)
{
    uint8_t nb_uuid = 1;

    // Remaining Length
    uint8_t rem_len = LEGA_ADV_DATA_LEN - 3;

    uint8_t *p_buf = p_data;
    uint8_t length = 0;

    /// add Manufacturer specific
    *p_buf ++ = sizeof(manufacturer_data) + 1;
    *p_buf ++ = 0xff; //GAP_AD_TYPE_MANU_SPECIFIC_DATA;
    memcpy(p_buf, manufacturer_data, 18);
    p_buf += sizeof(manufacturer_data);
    length += (sizeof(manufacturer_data) + 2);

    // Sanity check
    ASSERT_ERR(rem_len >= LEGA_ADV_DATA_LEN - 3);

    // Get remaining space in the Advertising Data - 2 bytes are used for name length/flag
    rem_len -= length;

    // Check if additional data can be added to the Advertising data - 2 bytes needed for type and length
    if (rem_len > 2)
    {
        uint8_t dev_name_length = MIN(bt_stack_dev_cfg.name_len, (rem_len - 2));

        // Device name length
        *p_buf = dev_name_length + 1;
        // Device name flag (check if device name is complete or not)
        *(p_buf + 1) = (dev_name_length == bt_stack_dev_cfg.name_len) ? 0x09 : 0x08;//GAP_AD_TYPE_COMPLETE_NAME : GAP_AD_TYPE_SHORTENED_NAME;
        // Copy device name
        memcpy(p_buf + 2, bt_stack_dev_cfg.name, dev_name_length);

        // Update advertising data length
        length += (dev_name_length + 2);
    }
    return length;
}
#endif

/// user app handler
uint8_t app_ble_adv_start_handler(ble_adv_info_t *adv_info)
{
    uint8_t status = 0;
    LISA_LOGI(TAG, "app_ble_adv_start_handler:%d", adv_info->adv_type);

    ble_adv_cfg_t adv_param;
    memset(&adv_param, 0x00, sizeof(ble_adv_cfg_t));
    adv_param.adv_id = adv_info->adv_id;
    adv_param.adv_type = GAPM_ADV_TYPE_LEGACY;
    adv_param.intv_min = BLE_ADV_MIN;
    adv_param.intv_max = BLE_ADV_MAX;

    switch(adv_info->adv_type)
    {
        case BLE_ADV_GEN :
            LISA_LOGI(TAG, "ble adv general");
        case BLE_ADV_GEN_PAIRED :
        {
            LISA_LOGI(TAG, "ble adv general paired");
            adv_param.disc_mode = GAPM_ADV_MODE_GEN_DISC;
            adv_param.flags = GAPM_ADV_PROP_CONNECTABLE | GAPM_ADV_PROP_SCANNABLE;
            adv_param.adv_filter = GAP_ADV_SCAN_ANY_CON_ANY;
#if (ADV_USER_DATA)
            {
                /* 从可覆盖接口获取广告数据，sample 可自行实现 `lisa_bt_get_adv_data` 来定制 */
                uint8_t adv_len = 0;
                const uint8_t *adv_ptr = lisa_bt_get_adv_data(&adv_len);
                if (adv_ptr && adv_len) {
                    adv_param.adv_param.gen_adv.user_data_len = adv_len;
                    adv_param.adv_param.gen_adv.user_data = (uint8_t*)adv_ptr;
                } else {
                    uint8_t adv_user_data[LEGA_ADV_DATA_LEN];
                    /* fallback: 无实现或返回空则使用组件内置默认数据 */
                    adv_param.adv_param.gen_adv.user_data_len = ble_gen_user_adv_data(adv_user_data);
                    adv_param.adv_param.gen_adv.user_data = (uint8_t*)adv_user_data;
                }
            }
#else
            adv_param.adv_param.gen_adv.user_data_len = 0;
#endif
            {
                /* 从可覆盖接口获取扫描响应数据，sample 可自行实现 `lisa_bt_get_scan_rsp_data` 来定制 */
                uint8_t rsp_len = 0;
                const uint8_t *rsp_ptr = lisa_bt_get_scan_rsp_data(&rsp_len);
                if (rsp_ptr && rsp_len) {
                    adv_param.adv_param.gen_adv.rsp_data_len = rsp_len;
                    adv_param.adv_param.gen_adv.rsp_data = (uint8_t*)rsp_ptr;
                } else {
                    /* fallback: 无实现或返回空则使用组件内置默认数据 */
                    adv_param.adv_param.gen_adv.rsp_data_len = sizeof(APP_UUID_DATA) - 1;
                    adv_param.adv_param.gen_adv.rsp_data = (uint8_t*)APP_UUID_DATA;
                }
            }
#if WHITE_LIST_ADV_ENABLE
            if(adv_info->adv_type == BLE_ADV_GEN_PAIRED)
            {
                adv_param.adv_filter = GAP_ADV_SCAN_WLST_CON_WLST;
            }
#endif
            bt_stack_ble_adv_start(&adv_param);
        }break;
        case BLE_ADV_DIR :
        {
            LISA_LOGI(TAG, "ble adv direct");
            uint16_t len = 6;
            if(bt_stack_nvs_get(NVS_ID_PEER_ADDRESS, (uint8_t*)&len, adv_param.adv_param.dir_adv.peer_addr) == NVDS_OK) 
            {
                adv_param.disc_mode = GAPM_ADV_MODE_NON_DISC;
                adv_param.flags = GAPM_ADV_PROP_CONNECTABLE | GAPM_ADV_PROP_DIRECTED;
                adv_param.adv_filter = GAP_ADV_SCAN_ANY_CON_WLST;

                bt_stack_ble_adv_start(&adv_param);
            }
            else
            {
                status = 0x01;
                LISA_LOGW(TAG, "dir adv fail, no peer!");
            }
        }break;
        case BLE_ADV_DIR_HDC :
        {
            LISA_LOGI(TAG, "ble adv hdc direct");
            uint16_t len = 6;
            if(bt_stack_nvs_get(NVS_ID_PEER_ADDRESS, (uint8_t*)&len, adv_param.adv_param.dir_adv.peer_addr) == NVDS_OK) 
            {
                adv_param.disc_mode = GAPM_ADV_MODE_NON_DISC;
                adv_param.flags = GAPM_ADV_PROP_CONNECTABLE | GAPM_ADV_PROP_DIRECTED | GAPM_ADV_PROP_HDC;
                adv_param.adv_filter = GAP_ADV_SCAN_ANY_CON_ANY;

                bt_stack_ble_adv_start(&adv_param);
            }
            else
            {
                status = 0x02;
                LISA_LOGW(TAG, "hdc adv fail, no peer!");
            }

        }break;
    }
    return status;
}

uint8_t app_ble_adv_stop_handler(ble_adv_info_t *adv_info)
{
    bt_stack_ble_adv_stop(adv_info->adv_id);
    return 0;
}

uint8_t app_ble_connected_state(uint8_t conidx)
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();
    return stack_env->bt_ble_connected;
}
