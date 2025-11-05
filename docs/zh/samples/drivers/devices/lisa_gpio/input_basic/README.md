# LISA GPIO 基础输入示例

## 功能说明

本示例演示如何使用 LISA GPIO 驱动读取引脚电平状态

## 硬件连接

- **PA23**: 输入引脚

## 编译运行

```bash
./build.sh
```

## 预期输出

```
=== LISA GPIO input example ===
GPIOA device ready

Start input monitoring...
PA23 level: HIGH
PA23 level: LOW
PA23 level: HIGH
...
```
