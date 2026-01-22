# SC919 TOUCH调试环境

## 1. 示例功能
该示例循环显示红、绿、蓝三种颜色

## 2. Touch驱动代码
Touch驱动代码暂时复用 [drivers/lisa_touch/lisa_touch_cst328.c](../../../../../drivers/lisa_touch/lisa_touch_cst328.c) 代码

### 2.1 从地址配置
核心关注 `CST328_I2C_SLAVE_ADDRESS` 从地址

### 2.2 事件读取函数
`cst328_touch_read_event_internal` 函数: I2C读取寄存器解析按压坐标和事件

## 3. 引脚定义
引脚定义查看以下文件:
- [boards/arcs_evb/pinmux.c](../../../../../boards/arcs_evb/pinmux.c)
- [boards/arcs_evb/pinmux.h](../../../../../boards/arcs_evb/pinmux.h)

### 3.1 引脚配置表

| 引脚编号 | 功能 | 别名 |
|---------|------|------|
| PA02 | uart0_rxd | CP_LOG_RX |
| PA03 | uart0_txd | CP_LOG_TX |
| PA22 | i2c0_sda | - |
| PA23 | i2c0_scl | - |
| PA24 | gpioa_24 | TP_INT |
| PA25 | gpioa_25 | TP_RST |
| PA01 | gpioa_01 | LCD_RST |
| PB00 | qspi_lcd_io1 | - |
| PB01 | qspi_lcd_io0 | - |
| PB02 | qspi_lcd_io3 | - |
| PB03 | qspi_lcd_clk | - |
| PB04 | qspi_lcd_io2 | - |
| PB05 | gpiob_05 | LCD_CS |

#### 重要引脚说明
- **TP_INT (PA24)**: 触摸中断引脚，用于检测触摸事件
- **TP_RST (PA25)**: 触摸复位引脚，用于复位触摸控制器
- **I2C0 (PA22/PA23)**: 用于与触摸控制器CST328通信
- **LCD_RST (PA01)**: 显示屏复位引脚
- **LCD_CS (PB05)**: 显示屏片选引脚
- **QSPI_LCD (PB00-PB04)**: QSPI接口用于高速显示数据传输

## 4. Display驱动代码
Display驱动代码主要关注 [drivers/lisa_display/panels/panel_sc919.c](../../../../../drivers/lisa_display/panels/panel_sc919.c) 文件