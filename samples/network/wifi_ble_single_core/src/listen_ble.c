#include "listen_ble.h"
#include "bt_os_task.h"
#include "rom_uart.h"
#include "ble_drv.h"
#include "bt_stack_if.h"
#include "shell.h"
#include "shell_passthrough.h"

// const struct ble_eif_api uart_api =
// {
//     uart_read,
//     uart_write,
//     uart_flow_on,
//     uart_flow_off,
// };

const struct lsip_eif_api* lsip_eif_get(uint8_t idx)
{
    const struct lsip_eif_api* ret = NULL;
    switch(idx)
    {
        case 0:
        {
            ret = NULL;
        }
        break;
        #if PLF_UART2
        case 1:
        {
            ret = &uart2_api;
        }
        break;
        #endif // PLF_UART2
        default:
        {
            //ASSERT_INFO(0, idx, 0);
        }
        break;
    }
    return ret;
}

int ls_ble_init(void)
{
    extern os_task_cb_t *bt_stack_if_get_cb(void);
    bt_os_init((os_task_cb_t *)bt_stack_if_get_cb());
    os_task_init(NULL);
    
    // bt_uart_comm();
    return 0;
}

// 透传模式处理函数(在shell_task中运行,快速返回)
static int at_passthrough_handler(char *data, unsigned short len)
{
    atcmd_handler(data, len);

    return 0;  // 立即返回,不阻塞shell_task
}

// 初始化AT命令处理系统
void at_cmd_init(void)
{
    // shell任务同步执行AT命令,无需额外队列
}

// 注册透传模式命令
// 使用方式:
//   交互模式: AT (进入后可输入AT+?,不需要空格)
//   单行模式: AT AT+? (一次性执行)
SHELL_EXPORT_PASSTROUGH(SHELL_CMD_PERMISSION(0), AT, AT>>, at_passthrough_handler, AT command passthrough mode);
