/**
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

 /*
 * INCLUDES
 ****************************************************************************************
 */
#include <string.h>
#include <assert.h>
#include <stdlib.h>  // standard lib functions
#include <stddef.h>  // standard definitions
#include <stdint.h>  // standard integer definition
#include <stdbool.h> // boolean definition

#include "nvs.h"

#include "ble_task.h"
#include "ble_drv.h"
#include "ble_plf_config.h"
#include "ble_gap.h"
#include "ble_prf.h"

#include "bt_stack_if.h"
#include "bt_ble_if.h"
#include "bt_app_if.h"

// profile
#include "bass.h"
#include "diss.h"

#include "lisa_log.h"
#define TAG "bt_ble_if"

/*
 * LOCAL FUNCTIONS DECLARATION
 ****************************************************************************************
 */
extern uint8_t app_ble_adv_start(uint8_t adv_id, uint8_t adv_type);
extern uint8_t bt_stack_nvs_get(uint8_t param_id, uint8_t *lengthPtr, uint8_t *buf);
extern uint8_t bt_stack_nvs_del(uint8_t param_id);

extern void gapc_con_param_clear_peer_feat(uint8_t conidx);
extern uint16_t dis_profile_get_cb(uint8_t conidx, uint8_t att_idx, uint8_t *p_value, uint16_t max_len,
                                   uint16_t *ret_len);
extern uint8_t ble_gap_get_ltk_nocon(gap_addr_t *addr, uint8_t *p_ltk);
void bt_stack_ble_parameter_update_by_timer(uint32_t milli_seconds);

/*
 * LOCAL VARIABLES
 ****************************************************************************************
 */

/*
 * GLOBAL VARIABLES
 ****************************************************************************************
 */
extern struct ble_rf_api lsip_rf;

const diss_cb_t bt_stack_ble_diss_msg_cb = {
    .cb_value_get = NULL, // dis_profile_get_cb,
};

__attribute__((weak)) void app_ble_init_cmp(void)
{
}

void bt_stack_ble_enable_cmp(uint16_t status)
{
    LISA_LOGI(TAG, "ble enable cmp, sta:%d", status);
    // profile init

    // enable diss.
    ble_diss_init((diss_cb_t *)&bt_stack_ble_diss_msg_cb);

    app_ble_init_cmp();

#if BLE_PEER_FEAT_CON_PARAM_DIS
    ble_gap_set_con_param_dis(1);
#endif

    /// start adv
    app_ble_adv_start(0, BLE_ADV_GEN);
}

void bt_stack_ble_conn_ind(uint8_t conidx, uint16_t conhdl, gap_bdaddr_t *peer_addr)
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();

    stack_env->bt_ble_connected = 1;
    LISA_LOGI(TAG, "ble device connected! addr: %02X:%02X:%02X:%02X:%02X:%02X", peer_addr->addr[5], peer_addr->addr[4],
              peer_addr->addr[3], peer_addr->addr[2], peer_addr->addr[1], peer_addr->addr[0]);
    /// save last device address
    bt_stack_nvs_set(NVS_ID_PEER_ADDRESS, GAP_BD_ADDR_LEN, peer_addr->addr);

    // some bt dev send connected ind that have connected param,will impact smp and gatt,so exit latency until param
    // update.
    ble_gap_exit_latency(GAP_EXIT_LATENCY_CONNECT);

    /// get remote feature
    ble_gap_get_con_info(conidx, GAP_INFO_FETURES);
}

void bt_stack_ble_disc_ind(uint8_t conidx, uint16_t conhdl, uint16_t reason)
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();
    gap_bdaddr_t peer = {0};
    uint8_t len = GAP_BD_ADDR_LEN;

    stack_env->bt_ble_connected = 0;
    stack_env->bt_ble_encryption = 0;

    bt_stack_nvs_get(NVS_ID_PEER_ADDRESS, &len, peer.addr);

    LISA_LOGI(TAG, "disconnect device addr: %02X:%02X:%02X:%02X:%02X:%02X", peer.addr[0], peer.addr[1], peer.addr[2],
              peer.addr[3], peer.addr[4], peer.addr[5]);
    LISA_LOGI(TAG, "disconnect reason: %d", reason);
    /// profile reinit

    /// clear all exit latency
    ble_gap_entry_latency(GAP_EXIT_LATENCY_ALL);
}

void bt_stack_ble_key_req(uint8_t conidx, uint8_t key_type, uint32_t key)
{
    ble_gap_key_cfm(conidx, 1, 123456);
}

void bt_stack_ble_bond_ind(uint8_t conidx, uint16_t status)
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();

    LISA_LOGI(TAG, "bond status: %d, condix: %d", status, (conidx & GAP_ENCRYPT_REQ));
#if 1
    if (status == 10) // Link encrypted
    {
        // ble_gap_mtu_exch(conidx, 0);
        if (BLE_CON_PHY & GAP_PHY_LE_2MBPS) {
            ble_gap_get_con_info(conidx, GAP_INFO_FETURES);
        }
    } else {
        /// encrtpt request
        if (conidx & GAP_ENCRYPT_REQ) {
            LISA_LOGI(TAG, "encrtpt request: %d", status);
            if (1 == status) {
            } else if (0 == status) {
                stack_env->bt_ble_encryption = 1;
            }
        } else /// bond indicate
        {
            if (0 == status) {
#if WHITE_LIST_ADD
                bt_stack_ble_add_paired_to_wlist();
#endif
#if RESOVLE_LIST_ADD
                ble_gap_add_paired_rpa_to_rlist();
#endif
                stack_env->bt_ble_encryption = 1;
            } else if (1 == status) {
#if (BT_STACK_NVDS_SUPPORT)
                ble_gap_delete_bond(NULL); // clear all
                bt_stack_nvs_del(NVS_ID_PEER_ADDRESS);
                LISA_LOGI(TAG, "user dis: 0x18");
                ble_gap_disconnect(0, 0x18);
#endif
            }
        }

        if (0 == status) {
            bt_stack_ble_parameter_update_by_timer(6000);
        }
    }
#endif
}

void bt_stack_ble_para_update_ind(uint8_t conidx, uint16_t interval, uint16_t latency, uint16_t super_to)
{
    LISA_LOGI(TAG, "interval: %d; latency: %d; super: %d", interval, latency, super_to);
}

void bt_stack_ble_info_ind(uint8_t conidx, uint8_t type, ble_info_data_t *data)
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();

    if (type == GAP_INFO_FETURES) {
        stack_env->bt_ble_peer_info.phy_2m = data->features[1] & 0x01;
        if ((stack_env->bt_ble_peer_info.phy_2m) && (BLE_CON_PHY != GAP_PHY_LE_1MBPS)) {
            ble_gap_get_con_info(conidx, GAP_INFO_VERSION);
        }
    } else if (type == GAP_INFO_VERSION) {
        stack_env->bt_ble_peer_info.bt_core = data->lmp_version;
        stack_env->bt_ble_peer_info.comp_id = data->compid;

        // Check 2M
        // set connect phy, support 2m and bt core later than 0x0a(core 5.1);
        if (stack_env->bt_ble_peer_info.phy_2m && (BLE_CON_PHY & GAP_PHY_LE_2MBPS) &&
            (stack_env->bt_ble_peer_info.bt_core >= 0x0a)) {
            LISA_LOGI(TAG, "set connect PHY: 2M");
            ble_gap_set_phy(conidx, BLE_CON_PHY, BLE_CON_PHY, 0);
        }
    }
}

void bt_stack_ble_adv_report_ind(uint8_t flag, gap_bdaddr_t *peer_addr, int8_t rssi, uint8_t len, uint8_t *data)
{
    LISA_LOGI(TAG, "adv report ind, flag :%d, addr:%2x, %2x, %2x, %2x", flag, peer_addr->addr[0], peer_addr->addr[1],
              peer_addr->addr[2], peer_addr->addr[3]);
}
bool bt_stack_ble_connected()
{
    bt_stack_if_env_tag_t *stack_env = bt_stack_if_get_env();

    return stack_env->bt_ble_connected;
}

void bt_stack_ble_adv_start(ble_adv_cfg_t *adv_cfg)
{
    gap_bdaddr_t peer = {0};

    LISA_LOGI(TAG, "ble adv start");

    ble_gap_adv_prepare(adv_cfg->adv_id, adv_cfg->adv_type, adv_cfg->disc_mode, adv_cfg->flags, adv_cfg->adv_filter,
                        adv_cfg->intv_min, adv_cfg->intv_max, peer, 0);

    if (adv_cfg->adv_param.gen_adv.user_data_len == 0) {
        // ble_gap_adv_gen_data(adv_cfg->adv_id, 1, uuid);
    } else {
        ble_gap_adv_user_data(adv_cfg->adv_id, adv_cfg->adv_param.gen_adv.user_data_len,
                              adv_cfg->adv_param.gen_adv.user_data);
    }
    ble_gap_adv_set_data(adv_cfg->adv_id, 0, NULL, adv_cfg->adv_param.gen_adv.rsp_data_len,
                         adv_cfg->adv_param.gen_adv.rsp_data);
    ble_gap_adv_start(adv_cfg->adv_id);
}

void bt_stack_ble_adv_stop(uint8_t adv_id)
{
    ble_gap_adv_stop(adv_id);
}

void bt_stack_ble_scan_start(uint8_t scan_id, uint8_t type, uint8_t phy, uint16_t scan_intv, uint16_t scan_win)
{
    ble_gap_scan_prepare(scan_id);
    ble_gap_scan_start(scan_id, type, phy, scan_intv, scan_win);
}

void bt_stack_ble_scan_stop(uint8_t scan_id)
{
    ble_gap_scan_stop(scan_id);
}

void bt_stack_ble_pre_sync_start(uint8_t type, gap_per_adv_bdaddr_t *adv_addr, uint8_t report_en, uint8_t past_conidx,
                                 uint16_t time_out)
{
    ble_gap_per_sync_start(type, adv_addr, report_en, past_conidx, time_out);
}

void bt_stack_ble_pre_sync_stop(void)
{
    ble_gap_per_sync_stop();
}

void bt_stack_ble_parameter_update(void)
{
    LISA_LOGI(TAG, "ble para update");
    if (ble_gap_get_con_param_dis() != 0) {
        LISA_LOGI(TAG, "clear connect param failed");
        gapc_con_param_clear_peer_feat(0);
    }
    ble_gap_connect_update(0, BLE_CON_INTERVAL_MIN, BLE_CON_INTERVAL_MAX, BLE_CON_LATENCY, BLE_CON_SUPERVISION_TIMEOUT);
}

void bt_stack_ble_parameter_update_cb(TimerHandle_t time_id)
{
    LISA_LOGI(TAG, "ble para update by timer");
    bt_stack_ble_parameter_update();
    ble_gap_entry_latency(GAP_EXIT_LATENCY_CONNECT);
    btos_timer_cancel(time_id);
}

void bt_stack_ble_parameter_update_by_timer(uint32_t milli_seconds)
{
    TimerHandle_t update_id = btos_timer_creat(TIMER_TYPE_SINGLE, milli_seconds, bt_stack_ble_parameter_update_cb);
}

void bt_stack_ble_print_link_key(void)
{
    gap_bdaddr_t peer = {0};
    uint8_t ltk[32];
    uint8_t len = GAP_BD_ADDR_LEN;

    bt_stack_nvs_get(NVS_ID_PEER_ADDRESS, &len, peer.addr);
    LISA_LOGI(TAG, "peer: %02X:%02X:%02X:%02X:%02X:%02X", peer.addr[5], peer.addr[4], peer.addr[3], peer.addr[2],
              peer.addr[1], peer.addr[0]);
    uint8_t ret = ble_gap_get_ltk_nocon((gap_addr_t *)&peer, ltk);
    LISA_LOGI(TAG, "ltk: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", ltk[15],
              ltk[14], ltk[13], ltk[12], ltk[11], ltk[10], ltk[9], ltk[8], ltk[7], ltk[6], ltk[5], ltk[4], ltk[3],
              ltk[2], ltk[1], ltk[0]);
}

void bt_stack_ble_add_paired_to_wlist(void)
{
    uint8_t i = 0;

    gap_bdaddr_t paired_peer[NVS_COUNT_LTK] = {0};
    gap_bdaddr_t *peer_addr = paired_peer;
    uint8_t num = ble_gap_get_paired_addr(paired_peer);
    ble_gap_get_dev_info(GAP_INFO_WHITE_LIST_SIZE);

    if (num > BLE_MAX_WLIST_NUM) {
        num = BLE_MAX_WLIST_NUM;
    }

    ble_gap_wl_list_set(num, paired_peer);
#if 0
    for(i = 0; i < num; i++)
    {
        LISA_LOGI(TAG, "PAIRED TYPE:%d, ADDR:0x%2x%2x%2x%2x%2x%2x",peer_addr->addr_type, peer_addr->addr[0], peer_addr->addr[1], peer_addr->addr[2], \
        peer_addr->addr[3], peer_addr->addr[4], peer_addr->addr[5]);
        peer_addr++;
    }
#endif
}
