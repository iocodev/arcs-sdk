# ARCS Mini 开发板

## 板型概述

ARCS Mini 是一款紧凑型开发板，适用于快速原型开发和嵌入式应用学习。

**板型标识：** `arcs_mini`

## 硬件特性

### 主要参数

- **芯片平台**：基于 ARCS 架构
- **板型尺寸**：紧凑型设计
- **适用场景**：快速原型开发、教学演示、功能验证

### 外设支持

#### 串口通信（UART）

- **UART0**：主串口（AP 日志输出）
  - TX: PAD_A[3] - AP_LOG_TX（功能码 2）
  - RX: PAD_A[2] - AP_LOG_RX（功能码 2）

- **UART1**：辅助串口（CP 日志输出）
  - TX: PAD_B[2] - CP_LOG_TX（功能码 3）

#### I2C 总线

- **I2C0**：主 I2C 总线
  - SCL: PAD_B[6]（功能码 8）
  - SDA: PAD_B[7]（功能码 8）

#### SPI 总线

- **SPI0**：主 SPI 总线
  - CLK: PAD_A[22]（功能码 5）
  - MISO: PAD_A[24]（功能码 5）
  - MOSI: PAD_A[25]（功能码 5）

#### GPIO（通用输入/输出）

**GPIO_A 组：**
- CAMERA_RST: PAD_A[0]（功能码 1）- 摄像头复位控制
- PA_EN: PAD_A[1]（功能码 1）- 功放使能控制
- LCD_CD: PAD_A[23]（功能码 0）- LCD 命令/数据选择
- LCD_TE: PAD_A[27]（功能码 0）- LCD 撕裂效应信号

**GPIO_B 组：**
- USB_DET: PAD_B[0]（功能码 0）- USB 检测
- LED: PAD_B[1]（功能码 0）- LED 指示灯控制
- POWER_EN: PAD_B[3]（功能码 0）- 电源使能控制
- POWER_KEY: PAD_B[4]（功能码 0）- 电源按键输入
- CHARGE_DET: PAD_B[8]（功能码 0）- 充电检测
- LCD_RST: PAD_B[9]（功能码 0）- LCD 复位控制

#### PWM（脉宽调制）

- **PWM**：背光控制
  - LCD_PWM: PAD_A[21]（功能码 12）- LCD 背光亮度调节

#### SDIO

- **SDIO**：SD 卡/eMMC 接口
  - 数据/控制线: PAD_A[4-9]（共 6 个引脚，功能码 15）

#### DVP（数字视频接口）

- **DVP**：摄像头接口
  - 数据线: PAD_A[10-20, 26]（共 12 个引脚，功能码 16）

#### ADC（模数转换）

- **ADC**：模拟信号采集
  - 通道: PAD_B[5] - BAT_ADC（功能码 3，AON 域）- 电池电压检测

## 引脚配置说明

所有外设的引脚复用配置定义在 [pinmux.h](pinmux.h) 和 [pinmux.c](pinmux.c) 中。这些文件由 LISA Pinmux Tool 自动生成，建议使用工具进行修改。

### 引脚别名

为方便使用，常用引脚已定义别名（参见 [pinmux.h:26-41](pinmux.h#L26-L41)）：
```c
CAMERA_RST_PIN   // PAD_A[0]
PA_EN_PIN        // PAD_A[1]
AP_LOG_RX_PIN    // PAD_A[2]
AP_LOG_TX_PIN    // PAD_A[3]
LCD_PWM_PIN      // PAD_A[21]
LCD_CD_PIN       // PAD_A[23]
LCD_TE_PIN       // PAD_A[27]
CP_LOG_TX_PIN    // PAD_B[2]
POWER_EN_PIN     // PAD_B[3]
POWER_KEY_PIN    // PAD_B[4]
BAT_ADC_PIN      // PAD_B[5]
CHARGE_DET_PIN   // PAD_B[8]
LCD_RST_PIN      // PAD_B[9]
USB_DET_PIN      // PAD_B[0]
LED_PIN          // PAD_B[1]
```


