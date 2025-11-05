# LISA GPIO 基础输出示例

## 功能说明

本示例演示如何使用 LISA GPIO 驱动控制 LED 闪烁。

## 硬件连接

- **PB09**: LED 控制引脚（外接 LED 与限流电阻，ARCS-EVB 板载接口）

## 示例内容

1. 初始化 GPIO 设备
2. 配置 PB09 引脚为输出模式
3. 循环输出高低电平实现 LED 闪烁

## 编译运行

```bash
./build.sh
```

## 预期输出

```
=== LISA GPIO output example ===
LED on PB09 toggles every second

GPIOA device ready
PB09 IOMUX configured
PB09 configured as output

Start toggling LED...
LED is ON
LED is OFF
...
```
