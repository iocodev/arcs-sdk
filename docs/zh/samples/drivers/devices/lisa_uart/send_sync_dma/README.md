# LISA UART DMA 模式同步发送示例

## 功能说明

演示如何在 **DMA 模式**下使用 LISA UART 驱动的同步发送接口发送数据。

### DMA 模式的特点

- **CPU 占用更低**：使用 DMA 传输数据，CPU 无需参与每个字节的传输
- **适合高速率场景**：适合高波特率、大数据量的串口通信
- **内存对齐要求**：发送缓冲区必须 32 字节对齐（`__attribute__((aligned(32)))`）

同步发送接口 `lisa_uart_write_sync()` 内部通过异步发送+信号量的方式实现，避免轮询，简化应用层代码。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## 编译运行

```bash
chmod +x build.sh
./build.sh
```

## 预期输出

**终端输出：**
```
=== LISA UART send sync (DMA mode) example ===
UART configured in DMA mode, start sending...

Sent: Hello UART (sync, DMA)! Counter: 0
Sent: Hello UART (sync, DMA)! Counter: 1
Sent: Hello UART (sync, DMA)! Counter: 2
...
```

**PC 串口工具接收：**
```
Hello UART (sync, DMA)! Counter: 0
Hello UART (sync, DMA)! Counter: 1
Hello UART (sync, DMA)! Counter: 2
...
```
