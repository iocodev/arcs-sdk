#include "listen_ble.h"
#include "bt_os_task.h"
#include "rom_uart.h"
#include "ble_drv.h"
#include "bt_stack_if.h"
#include "shell.h"
#include "shell_passthrough.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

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

// AT命令队列
static QueueHandle_t at_cmd_queue = NULL;

// AT命令结构
typedef struct {
    char cmd[256];
    uint16_t len;
} at_cmd_t;

// AT命令处理任务
static void at_command_task(void *param)
{
    at_cmd_t cmd;

    while (1) {
        // 阻塞等待AT命令(在独立任务中,不影响shell_task)
        if (xQueueReceive(at_cmd_queue, &cmd, portMAX_DELAY) == pdTRUE) {
            // 执行AT命令
            atcmd_handler(cmd.cmd, cmd.len);
        }
    }
}

// 透传模式处理函数(在shell_task中运行,快速返回)
static int at_passthrough_handler(char *data, unsigned short len)
{
    at_cmd_t cmd;
    
    atcmd_handler(data, len);

    return 0;  // 立即返回,不阻塞shell_task
}

// 初始化AT命令处理系统
void at_cmd_init(void)
{
    // 创建队列(深度10,支持10个待处理命令)
    at_cmd_queue = xQueueCreate(10, sizeof(at_cmd_t));

    if (at_cmd_queue == NULL) {
        // 队列创建失败
        return;
    }

    // 创建任务(优先级略低于shell_task)
    BaseType_t ret = xTaskCreate(at_command_task, "at_cmd",
                                  1024,  // 堆栈大小(1KB)
                                  NULL,
                                  4,     // 优先级(shell是5)
                                  NULL);

    if (ret != pdPASS) {
        // 任务创建失败,删除队列
        vQueueDelete(at_cmd_queue);
        at_cmd_queue = NULL;
    }
}

// 注册透传模式命令
// 使用方式:
//   交互模式: AT (进入后可输入AT+?,不需要空格)
//   单行模式: AT AT+? (一次性执行)
SHELL_EXPORT_PASSTROUGH(SHELL_CMD_PERMISSION(0), AT, AT>>, at_passthrough_handler, AT command passthrough mode);
