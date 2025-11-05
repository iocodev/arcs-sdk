# LISA UART 轮询发送示例

## 功能说明

演示如何使用 `lisa_uart_poll_out()` API 以轮询方式发送单字节数据。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## API 说明

`lisa_uart_poll_out()` 是一个**同步阻塞**的单字节发送接口：
- 发送单个字节
- 阻塞等待直到发送完成
- 适用于简单的字节级发送场景

## 示例步骤

```c
1. 获取 UART 设备
2. 配置引脚
3. 配置 UART
4. 循环轮询发送每个字节
```

## 编译运行

```bash
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART poll_out example ===
UART ready, start polling send...

Sending message 0: Sent
Sending message 1: Sent
Sending message 2: Sent
...
```

**PC 串口工具接收：**
```
Hello UART!
Hello UART!
Hello UART!
...
```

## 核心 API

| API | 说明 |
|-----|------|
| `lisa_uart_poll_out()` | 轮询发送单字节（阻塞） |

## 使用场景

- 简单的调试输出
- 低速率字节发送
- 不需要中断/DMA的场景
- 对实时性要求不高的应用
