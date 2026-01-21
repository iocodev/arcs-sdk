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

## 4. Display驱动代码
Display驱动代码主要关注 [drivers/lisa_display/panels/panel_sc919.c](../../../../../drivers/lisa_display/panels/panel_sc919.c) 文件