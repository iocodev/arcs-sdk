# LISA UART 同步接收示例（DMA 模式）

## 功能说明

演示在 DMA 模式下使用 UART 同步接收接口。

底层使用 DMA 方式异步接收，通过信号量实现同步等待。

### DMA 模式的特点

- **CPU 占用更低**：使用 DMA 传输数据，CPU 无需参与每个字节的传输
- **适合高速率场景**：适合高波特率、大数据量的串口通信
- **内存对齐要求**：接收缓冲区必须 32 字节对齐（`__attribute__((aligned(32)))`）

同步接收接口 `lisa_uart_read_sync()` 内部通过异步接收+信号量的方式实现，避免轮询，简化应用层代码。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## 使用场景

适用于需要阻塞等待接收固定长度数据的高速率场景，底层采用 DMA 模式传输，CPU 占用更低。

## 示例步骤

1. 获取 UART 设备
2. 配置引脚和参数（配置为 DMA 模式）
3. 使能接收
4. 调用 `lisa_uart_read_sync()` 同步接收
5. 底层通过 DMA 接收，任务等待信号量
6. 接收完成后自动返回

**注意**：接收缓冲区必须 32 字节对齐：
```c
char rx_buffer[RX_BUF_SIZE] __attribute__((aligned(32)));
```

## 编译运行

```bash
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART Recv Sync (DMA Mode) ===
UART configured in DMA mode, waiting for data...
Please send data via serial port (115200, 8N1)

Received 8 bytes: 48 65 6C 6C 6F 21 0D 0A  (Hello!..)
Timeout: No data received within 5000 ms
...
```

**PC 串口工具发送：**
```
Hello!
```

## 核心 API

| API | 说明 |
|-----|------|
| `lisa_device_get()` | 获取 UART 设备 |
| `lisa_uart_configure()` | 配置 UART 参数 |
| `lisa_uart_rx_enable()` | 使能 UART 接收 |
| `lisa_uart_read_sync()` | 同步接收数据（阻塞等待） |

## DMA 模式同步接收说明

`lisa_uart_read_sync()` 在 DMA 模式下的工作原理：
- **底层实现**：通过 DMA 方式异步接收数据，使用信号量实现同步等待
- **阻塞行为**：调用后会阻塞等待，直到接收到指定数量的数据或超时
- **CPU 占用**：DMA 传输不占用 CPU，适合高速率、大数据量场景
- **内存对齐**：接收缓冲区必须 32 字节对齐
- **返回值**：
  - 成功时返回实际接收到的字节数（> 0）
  - 超时时返回 `LISA_DEVICE_ERR_TIMEOUT`
  - 出错时返回其他负数错误码

## 关键代码

```c
/* 接收缓冲区必须 32 字节对齐 */
char rx_buffer[RX_BUF_SIZE] __attribute__((aligned(32)));

/* 配置 UART 为 DMA 模式 */
lisa_uart_config_t config = LISA_UART_CONFIG_DMA();
lisa_uart_configure(uart_dev, &config);

/* 同步接收数据，底层使用 DMA 方式，通过信号量实现阻塞等待 */
memset(rx_buffer, 0, sizeof(rx_buffer));
int ret = lisa_uart_read_sync(uart_dev, rx_buffer, sizeof(rx_buffer), RX_TIMEOUT_MS);

if (ret > 0) {
    /* 成功接收到数据 */
    printf("Received %d bytes: ", ret);
    for (int i = 0; i < ret; i++) {
        printf("%02X ", rx_buffer[i]);
    }
    printf("\n");
} else if (ret == LISA_DEVICE_ERR_TIMEOUT) {
    /* 接收超时 */
    printf("Timeout: No data received\n");
} else {
    /* 接收出错 */
    printf("Error: Failed to read (ret=%d)\n", ret);
}
```

