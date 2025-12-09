/**
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BT_APP_IF_H_
#define BT_APP_IF_H_

/*
 * INCLUDE FILES
 ****************************************************************************************
 */
#include "os_task_init.h"
#include "ble_gap.h"

typedef struct ble_adv_info {
    ///  app adv id.
    uint8_t adv_id;
    /// app adv type @see enum app_adv_type
    uint8_t adv_type;
} ble_adv_info_t;
/*
 * ENUMERATIONS
 ****************************************************************************************
 */
enum app_adv_type {
    BLE_ADV_GEN = 0,
    BLE_ADV_GEN_PAIRED,
    BLE_ADV_DIR,
    BLE_ADV_DIR_HDC,
};

/*
 * GLOBAL VARIABLE DECLARATIONS
 ****************************************************************************************
 */
uint8_t app_ble_connected_state(uint8_t conidx);
uint8_t app_ble_adv_start(uint8_t adv_id, uint8_t adv_type);
uint8_t app_ble_adv_stop(uint8_t adv_id);
uint8_t app_ble_adv_start_handler(ble_adv_info_t *adv_info);
uint8_t app_ble_adv_stop_handler(ble_adv_info_t *adv_info);

/**
 * @brief Get BLE advertisement data
 * 
 * @param[out] len Pointer to store the length of the data
 * @return const uint8_t* Pointer to the advertisement data
 * 
 * @note This function is defined as weak in the component. 
 *       Users can override it in their application to provide custom advertisement data.
 */
const uint8_t* lisa_bt_get_adv_data(uint8_t *len);

/**
 * @brief Get BLE scan response data
 * 
 * @param[out] len Pointer to store the length of the data
 * @return const uint8_t* Pointer to the scan response data
 * 
 * @note This function is defined as weak in the component. 
 *       Users can override it in their application to provide custom scan response data.
 */
const uint8_t* lisa_bt_get_scan_rsp_data(uint8_t *len);

/**
 * @brief Configure BLE GAP parameters
 * 
 * @param[in,out] cfg Pointer to the GAP configuration structure
 * 
 * @note This function is defined as weak in the component. 
 *       Users can override it in their application to modify the default GAP configuration.
 */
void lisa_bt_gap_config(ble_gap_cfg_t *cfg);

#endif /* BT_APP_IF_H_ */
