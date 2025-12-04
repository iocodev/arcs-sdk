# LISA WDT AP核基础示例

## 功能说明

本示例演示如何使用 LISA WDT 驱动控制AP核的看门狗定时器

示例功能：
- 配置看门狗超时时间为1秒
- 设置超时行为为触发中断
- 以800ms间隔喂狗10次
- 第10次后停止喂狗，等待触发超时中断和系统复位

## 硬件要求

- ARCS 系列开发板
- USB 转串口工具（用于查看日志输出）

## 配置说明

本示例在 `prj.conf` 中配置：

```ini
CONFIG_ARCS_AP_CORE=y          # 配置为AP核
CONFIG_LISA_DEVICE=y           # 使能LISA设备框架
CONFIG_LISA_WDT=y              # 使能WDT驱动
CONFIG_LISA_WDT_AP=y           # 使能AP核WDT
```

## 编译运行

```bash
./build.sh
```

## 预期输出

```
********Arcs SDK@xxx********
Running on hart-id: 0
I/elog            [00:00:00.036 0 elog_async] EasyLogger V2.2.99 is initialize success.
I/lisa_wdt_arcs   [00:00:00.037 0 elog_async] WDT AP initialized successfully
I/sample          [00:00:00.038 0 main] === LISA WDT AP Core Example ===
I/sample          [00:00:00.038 0 main] wdt_ap device ready
I/lisa_wdt_arcs   [00:00:00.038 0 main] WDT configured: timeout=1000 ms, action=1, clk_src=0, int_time=7, rst_time=7
I/sample          [00:00:00.038 0 main] WDT configured: timeout=1000 ms
I/lisa_wdt_arcs   [00:00:00.038 0 main] WDT started
I/sample          [00:00:00.039 0 main] WDT started
I/sample          [00:00:00.039 0 main] Start feeding watchdog...
I/sample          [00:00:00.838 0 main] Feed 1/10 - WDT refreshed
I/sample          [00:00:01.638 0 main] Feed 2/10 - WDT refreshed
I/sample          [00:00:02.438 0 main] Feed 3/10 - WDT refreshed
I/sample          [00:00:03.238 0 main] Feed 4/10 - WDT refreshed
I/sample          [00:00:04.038 0 main] Feed 5/10 - WDT refreshed
I/sample          [00:00:04.838 0 main] Feed 6/10 - WDT refreshed
I/sample          [00:00:05.638 0 main] Feed 7/10 - WDT refreshed
I/sample          [00:00:06.438 0 main] Feed 8/10 - WDT refreshed
I/sample          [00:00:07.238 0 main] Feed 9/10 - WDT refreshed
I/sample          [00:00:08.038 0 main] Feed 10/10 - WDT refreshed
I/sample          [00:00:08.838 0 main] Stop feeding, waiting for WDT timeout...

********Arcs SDK@xxx********
Running on hart-id: 0
I/elog            [00:00:00.035 0 elog_async] EasyLogger V2.2.99 is initialize success.
I/lisa_wdt_arcs   [00:00:00.036 0 elog_async] WDT AP initialized successfully
...
```

**日志说明**：
- 程序启动并运行在 hart-id: 0（AP核）
- 喂狗 10 次后停止喂狗
- 约 1 秒后触发超时，系统自动复位重启
- 循环往复

## 注意事项

1. **超时时间**: 超时时间为1秒，喂狗间隔为800ms，小于超时时间，前10次不会触发超时
2. **喂狗间隔**: 必须在超时之前喂狗，否则会触发超时行为
3. **系统复位**: 停止喂狗后，系统会先触发中断，然后在复位阶段复位整个系统
4. **循环执行**: 系统复位后会重新启动程序，形成循环
5. **中断回调日志**: 虽然代码中设置了超时回调函数 `wdt_timeout_callback()`，但中断日志 **不会显示**，这是正常现象：
   - 原因1: 从中断触发到系统复位只有约0.5秒，时间非常短
   - 原因2: 中断上下文中执行日志输出可能不安全
   - 原因3: 日志缓冲区来不及刷新，系统就已经复位
   - 这与 HAL 库示例行为一致（HAL 示例也将回调中的打印注释掉了）
5. **中断回调日志**: 代码中虽然注册了超时回调函数 `wdt_timeout_callback()`，但实际运行时**不会看到中断日志输出**，原因如下：
   - 从中断触发到系统复位的时间非常短（约0.5秒）
   - 日志输出在中断上下文中可能不安全
   - 系统复位会打断日志输出，缓冲区来不及刷新
   - 这是正常现象，与HAL库示例行为一致

