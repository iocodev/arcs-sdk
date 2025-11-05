# LISA ADC 基础读取示例

## 功能说明

本示例演示如何使用 LISA ADC 驱动读取模拟信号并转换为电压值。

## 硬件连接

- **PB04**: ADC 通道2输入引脚（连接模拟信号源，电压范围0-3.6V）

## 示例内容

1. 初始化 ADC 设备
2. 配置 PB04 引脚为 ADC 输入
3. 循环读取 ADC 通道2的原始值
4. 将原始值转换为电压值（毫伏）

## 编译运行

```bash
./build.sh
```

## 预期输出

```
=== LISA ADC read example ===
PB04 configured as ADC input
adc0 device ready
Start reading ADC channel 2...

Channel 2: raw=0x0123 ( 291), voltage=1022 mV
Channel 2: raw=0x0125 ( 293), voltage=1029 mV
Channel 2: raw=0x0124 ( 292), voltage=1025 mV
...
```

## 参数说明

- **参考电压**: LISA_ADC_REFERENCE_MILLIV (Vbg)
- **采样深度**: LISA_ADC_SAMPLE_DEPTH (10-bit)
- **电压计算公式**: voltage(mV) = (raw_value × LISA_ADC_REFERENCE_MILLIV) / LISA_ADC_SAMPLE_DEPTH
