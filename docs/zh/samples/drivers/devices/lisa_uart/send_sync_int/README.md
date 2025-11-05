# LISA UART 同步发送示例（中断模式）

## 功能说明

演示在中断模式下使用 UART 同步发送接口。

底层使用中断方式异步发送，通过信号量实现同步等待，避免轮询，降低 CPU 占用。

## 硬件连接

- **PB2**: UART1 TX（发送）
- **PB3**: UART1 RX（接收）

连接到 PC 串口工具，配置为 **115200, 8N1, 无流控**

## 使用场景

适用于需要阻塞等待发送完成的场景，底层采用中断模式传输，应用层代码简洁。

## 示例步骤

1. 获取 UART 设备
2. 配置引脚和参数
3. 调用 `lisa_uart_write_sync()` 同步发送
4. 底层通过中断发送，任务等待信号量
5. 发送完成后自动返回

## 编译运行

```bash
chmod +x build.sh
./build.sh
```

## 预期输出

**终端输出：**
```
=== UART Sync Send (Interrupt Mode) ===
UART configured in INT  mode, start sending...

```

**PC 串口工具接收：**
```
Hello UART (sync, INT)! Counter: #0
Hello UART (sync, INT)! Counter: #1
Hello UART (sync, INT)! Counter: #2
Hello UART (sync, INT)! Counter: #3
...
```

每秒发送一条消息，计数器递增。

