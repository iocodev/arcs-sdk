# LISA GPIO 中断示例

## 功能说明

本示例演示如何使用 GPIO 中断功能

## 硬件连接

- **PA23**: 输入引脚

## 示例内容

1. 配置 PA23 为上拉输入
2. 配置下降沿中断
3. 中断触发时打印日志

## 中断触发模式

- `LISA_GPIO_IRQ_EDGE_RISING` - 上升沿触发
- `LISA_GPIO_IRQ_EDGE_FALLING` - 下降沿触发
- `LISA_GPIO_IRQ_EDGE_BOTH` - 双边沿触发
- `LISA_GPIO_IRQ_LEVEL_HIGH` - 高电平触发
- `LISA_GPIO_IRQ_LEVEL_LOW` - 低电平触发

## 编译运行

```bash
./build.sh
```

## 预期输出

```
=== LISA GPIO interrupt example ===
Waiting for interrupt...
Interrupt triggered on PA23
Interrupt triggered on PA23
...
```
