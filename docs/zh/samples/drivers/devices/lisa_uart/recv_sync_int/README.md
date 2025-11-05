# LISA UART 同步接收示例（中断模式 + 循环缓冲区）

## 功能说明

演示在中断模式下使用 UART 同步接收接口，配合循环缓冲区和空闲中断。

新特性：
1. 使用 Ping-Pong 循环缓冲区，支持定长和不定长数据接收
2. 启用空闲中断，自动检测不定长数据包结束
3. 应用层调用 `rx_enable` 启动接收，`read_sync` 阻塞读取
4. 支持三种返回条件：收满指定长度、空闲中断、缓冲区溢出

底层使用中断方式异步接收，通过信号量实现同步等待，避免轮询，降低 CPU 占用。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## 使用场景

适用于以下场景：
- 需要阻塞等待接收定长或不定长数据
- 数据包长度不固定，依靠空闲中断判断结束
- 需要使用循环缓冲区提高接收效率
- 底层采用中断模式传输，降低 CPU 占用

## 示例步骤

1. 获取 UART 设备
2. 配置引脚
3. 配置 UART 参数（中断模式 + 循环缓冲区）
4. 使能接收（启动循环缓冲区自动接收）
5. 调用 `lisa_uart_read_sync()` 同步接收（阻塞等待）
6. 底层通过中断 + 循环缓冲区 + 空闲中断自动接收
7. 满足返回条件后自动返回（收满、空闲、溢出）
8. 如遇缓冲区溢出，调用 `rx_disable` + `rx_enable` 恢复接收

## 编译运行

```bash
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART Recv Sync (Interrupt Mode + Circular Buffer) ===
UART configured:
  - Interrupt mode with idle interrupt
  - 2 circular buffers x 16 bytes
  - Auto-detect variable length packets
Please send data via serial port (115200, 8N1)

Received 6 bytes: 48 65 6C 6C 6F 0A  ("Hello.")
Received 5 bytes: 54 65 73 74 0A  ("Test.")
Received 16 bytes: 31 32 33 34 35 36 37 38 39 30 41 42 43 44 45 46  ("1234567890ABCDEF")
...
```

**PC 串口工具发送：**
```
Hello
Test
1234567890ABCDEF
```

**缓冲区溢出处理：**
```
Error: Failed to read (ret=-6)
ERROR: Buffer overflow! Reception stopped.
Please call rx_disable + rx_enable to recover.
Reception restarted.
```

## 核心 API

| API | 说明 |
|-----|------|
| `lisa_device_get()` | 获取 UART 设备 |
| `lisa_uart_configure()` | 配置 UART 参数（含循环缓冲区配置） |
| `lisa_uart_rx_enable()` | 使能 UART 接收（启动循环缓冲区） |
| `lisa_uart_read_sync()` | 同步接收数据（阻塞等待） |
| `lisa_uart_rx_disable()` | 禁用 UART 接收（用于恢复） |

## 中断模式 + 循环缓冲区同步接收说明

`lisa_uart_read_sync()` 在中断模式 + 循环缓冲区下的工作原理：

### 底层机制
- **循环缓冲区**：使用 Ping-Pong 双缓冲区机制，一个缓冲区接收数据时，另一个可供应用读取
- **中断接收**：通过中断方式自动接收数据到循环缓冲区
- **空闲中断**：检测到 UART 空闲时触发，用于判断不定长数据包结束
- **信号量同步**：应用层调用阻塞等待，底层接收完成后释放信号量

### 返回条件
调用 `lisa_uart_read_sync()` 后，满足以下任一条件即返回：
1. **收满指定长度**：接收到的字节数达到应用层请求的长度
2. **空闲中断触发**：检测到不定长数据包结束（UART 空闲）
3. **缓冲区溢出**：循环缓冲区已满，且应用层未及时读取

### 返回值
- 成功时返回实际接收到的字节数（> 0）
- 缓冲区溢出时返回 `LISA_DEVICE_ERR_OVERFLOW` (-6)，需要调用 `rx_disable` + `rx_enable` 恢复
- 出错时返回其他负数错误码

### 优势
- **自动接收**：底层自动管理缓冲区切换，应用层只需调用读取接口
- **支持不定长**：通过空闲中断自动检测数据包边界
- **低 CPU 占用**：中断驱动，无需轮询
- **高效率**：双缓冲区设计，接收和读取可并行进行

## 关键代码

### 1. 配置循环缓冲区
```c
/* 配置 UART (115200, 8N1, 中断模式, 循环缓冲区) */
lisa_uart_config_t config = LISA_UART_CONFIG_DEFAULT();
/* 配置循环缓冲区：2个缓冲区（Ping-Pong），每个16字节 */
config.rx_buf_config.buffer_count = CIRC_BUF_COUNT;  /* 2 */
config.rx_buf_config.buffer_size = CIRC_BUF_SIZE;    /* 16 */

if (lisa_uart_configure(uart_dev, &config) != 0) {
    printf("Error: UART configure failed\n");
    return -1;
}
```

### 2. 启动接收
```c
/* 使能接收（启动循环缓冲区自动接收） */
if (lisa_uart_rx_enable(uart_dev) != 0) {
    printf("Error: Failed to enable RX\n");
    return -1;
}
```

### 3. 同步接收数据
```c
/* 同步接收数据（阻塞等待）
 * 返回条件：
 * 1. 收到指定长度数据 (APP_RX_BUF_SIZE)
 * 2. 检测到空闲中断（不定长数据包结束）
 * 3. 缓冲区溢出（驱动停止接收）
 */
memset(rx_buffer, 0, sizeof(rx_buffer));
int ret = lisa_uart_read_sync(uart_dev, rx_buffer, sizeof(rx_buffer));

if (ret > 0) {
    /* 成功接收到数据 */
    printf("Received %d bytes: ", ret);
    for (int i = 0; i < ret; i++) {
        printf("%02X ", (unsigned char)rx_buffer[i]);
    }
    printf("\n");
} else if (ret == LISA_DEVICE_ERR_OVERFLOW) {
    /* 缓冲区溢出：应用层读取太慢，驱动已停止接收 */
    printf("ERROR: Buffer overflow! Reception stopped.\n");
    printf("Please call rx_disable + rx_enable to recover.\n");

    /* 恢复接收 */
    lisa_uart_rx_disable(uart_dev);
    vTaskDelay(pdMS_TO_TICKS(100));
    if (lisa_uart_rx_enable(uart_dev) == 0) {
        printf("Reception restarted.\n\n");
    } else {
        printf("Failed to restart reception!\n");
    }
} else {
    /* 接收出错 */
    printf("Error: Failed to read (ret=%d)\n", ret);
}
```

## 循环缓冲区配置说明

### buffer_count（缓冲区数量）
- **建议值**：2（Ping-Pong 模式）
- **说明**：使用双缓冲区，一个接收数据时另一个可供读取

### buffer_size（单个缓冲区大小）
- **建议值**：根据应用层一次读取的数据量设置
- **说明**：本示例中设置为 16 字节，与应用层读取缓冲区大小一致
- **注意**：如果缓冲区过小且应用层读取不及时，可能导致溢出

## 注意事项

1. **及时读取**：应用层应及时调用 `lisa_uart_read_sync()` 读取数据，避免缓冲区溢出
2. **溢出处理**：如果返回 `LISA_DEVICE_ERR_OVERFLOW`，表示缓冲区已满，需要调用 `rx_disable` + `rx_enable` 恢复接收
3. **空闲中断**：本示例启用空闲中断，可自动检测不定长数据包结束，无需手动设置超时
4. **缓冲区大小**：根据实际应用场景合理配置缓冲区大小，平衡内存占用和溢出风险

