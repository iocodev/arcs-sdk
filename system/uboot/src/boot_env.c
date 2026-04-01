/*
 * Boot环境管理
 * 
 * 使用EasyFlash存储启动配置：启动模式、活动槽位、更新状态等
 */

#include "boot_env.h"
#include "easyflash/easyflash.h"
#include "syslog.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* 最大重试次数 */
#define BOOT_MAX_RETRY  3

/*
 * 初始化启动环境
 */
int boot_env_init(uint32_t ef_base)
{
    EfErrCode err;
    
    printk("boot_env: init at 0x%08x\n", ef_base);
    
    /* 初始化EasyFlash，无默认环境变量 */
    err = ef_env_init(NULL, 0, ef_base);
    if (err != EF_NO_ERR) {
        printk("boot_env: ef_env_init failed %d\n", err);
        return -1;
    }
    
    return 0;
}

/*
 * 获取启动模式
 */
boot_mode_t boot_env_get_mode(void)
{
    char *val = ef_get_env(BOOT_ENV_KEY_MODE);
    
    if (val == NULL) {
        return BOOT_MODE_NORMAL;
    }
    
    if (strcmp(val, BOOT_MODE_VAL_UPDATE) == 0) {
        return BOOT_MODE_UPDATE_TXZ;
    }
    
    return BOOT_MODE_NORMAL;
}

/*
 * 设置启动模式
 */
int boot_env_set_mode(boot_mode_t mode)
{
    const char *val;
    
    switch (mode) {
    case BOOT_MODE_UPDATE_TXZ:
        val = BOOT_MODE_VAL_UPDATE;
        break;
    case BOOT_MODE_NORMAL:
    default:
        val = BOOT_MODE_VAL_NORMAL;
        break;
    }
    
    if (ef_set_and_save_env(BOOT_ENV_KEY_MODE, val) != EF_NO_ERR) {
        return -1;
    }
    
    return 0;
}

/*
 * 获取当前活动槽位
 */
boot_slot_t boot_env_get_active_slot(void)
{
    char *val = ef_get_env(BOOT_ENV_KEY_ACTIVE);
    
    if (val == NULL || strcmp(val, BOOT_SLOT_VAL_A) == 0) {
        return BOOT_SLOT_A;
    } else if (strcmp(val, BOOT_SLOT_VAL_B) == 0) {
        return BOOT_SLOT_B;
    }
    
    return BOOT_SLOT_A;
}

/*
 * 设置当前活动槽位
 */
int boot_env_set_active_slot(boot_slot_t slot)
{
    const char *val = (slot == BOOT_SLOT_B) ? BOOT_SLOT_VAL_B : BOOT_SLOT_VAL_A;
    
    if (ef_set_and_save_env(BOOT_ENV_KEY_ACTIVE, val) != EF_NO_ERR) {
        return -1;
    }
    
    printk("boot_env: active slot set to %s\n", val);
    return 0;
}

