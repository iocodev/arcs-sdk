# LISA UART DMA 模式异步发送示例

## 功能说明

演示在 DMA 模式下使用 `lisa_uart_write_async()` 异步发送数据，通过事件回调接收发送完成通知。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## 示例步骤

```c
1. 创建信号量 (用于同步 DMA 回调)
2. 获取 UART 设备
3. 配置引脚 (PB2=TX, PB3=RX)
4. 配置 UART (115200, 8N1, DMA 模式)
5. 设置事件回调函数 (接收 DMA 传输完成通知)
6. 循环发送数据
   - 调用 lisa_uart_write_async() 异步发送
   - DMA 传输完成后触发 LISA_UART_EVENT_TX_DONE 事件
   - 回调函数释放信号量
   - 确认发送完成
```

## 编译运行

```bash
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART async send (DMA mode) example ===
UART ready, start sending...

Sent: Hello UART! Counter: 0
Sent: Hello UART! Counter: 1
Sent: Hello UART! Counter: 2
...
```

**PC 串口工具接收：**
```
Hello UART! Counter: 0
Hello UART! Counter: 1
Hello UART! Counter: 2
...
```

## 核心 API

| API | 说明 |
|-----|------|
| `lisa_device_get()` | 获取 UART 设备 |
| `lisa_uart_configure()` | 配置 UART 参数 |
| `lisa_uart_set_callback()` | 设置事件回调函数 |
| `lisa_uart_write_async()` | 异步发送数据 |

## 事件说明

示例中监测 `LISA_UART_EVENT_TX_DONE` 事件：
- 当 DMA 传输完成数据发送后，通过中断触发
- 在中断上下文中调用回调函数通知应用层
- 应用层通过信号量同步，确认发送完成后可发送下一帧数据

## 关键代码

```c
/* 创建信号量 */
tx_sem = xSemaphoreCreateBinary();

/* 配置为 DMA 模式 */
lisa_uart_config_t config = LISA_UART_CONFIG_DEFAULT();
config.tx_dma_enable = true;
lisa_uart_configure(uart_dev, &config);

/* 设置回调 */
lisa_uart_set_callback(uart_dev, uart_event_callback, NULL);

/* DMA 传输完成回调函数 */
static void uart_event_callback(lisa_uart_event_t event, void *user_data)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (event & LISA_UART_EVENT_TX_DONE) {
        /* 从中断中释放信号量 */
        xSemaphoreGiveFromISR(tx_sem, &xHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/* 异步发送并等待完成 */
lisa_uart_write_async(uart_dev, data, len);
xSemaphoreTake(tx_sem, pdMS_TO_TICKS(100));  // 等待 DMA 传输完成回调释放信号量
```
