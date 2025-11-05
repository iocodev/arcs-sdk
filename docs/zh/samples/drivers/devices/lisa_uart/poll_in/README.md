# LISA UART 轮询接收示例

## 功能说明

演示如何使用 `lisa_uart_poll_in()` API 以轮询方式接收单字节数据。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## API 说明

`lisa_uart_poll_in()` 是一个**非阻塞**的单字节接收接口：
- 尝试接收一个字节
- 立即返回（不阻塞）
- 有数据时返回 0，无数据时返回错误码
- 适用于轮询检查是否有数据到达

## 示例步骤

```c
1. 获取 UART 设备
2. 配置引脚
3. 配置 UART
4. 循环轮询检查是否有数据
   - 调用 lisa_uart_poll_in()
   - 如果成功，处理接收到的字节
   - 短暂延时，避免CPU占用过高
```

## 编译运行

```bash
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART poll_in example ===
UART ready, waiting for data...
Please send data via serial tool.

Received: 0x48 ('H')
Received: 0x65 ('e')
Received: 0x6C ('l')
Received: 0x6C ('l')
Received: 0x6F ('o')
...
```

## 使用说明

1. 编译并运行程序
2. 通过 PC 串口工具发送数据
3. 程序会实时显示接收到的每个字节
4. 可打印字符会同时显示十六进制值和字符

## 核心 API

| API | 说明 |
|-----|------|
| `lisa_uart_poll_in()` | 轮询接收单字节（非阻塞） |

## 返回值说明

- `0`: 成功接收到数据
- `LISA_DEVICE_ERR_TIMEOUT`: 无数据可读
- 其他负数: 错误码

## 使用场景

- 简单的字符输入
- 命令行交互
- 低速率字节接收
- 不需要中断/事件的场景
