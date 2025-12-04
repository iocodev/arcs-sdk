# LISA WDT 驱动

基于 lisa_device 框架的看门狗定时器（Watchdog Timer）设备驱动，为 ARCS 平台提供统一的看门狗管理接口。

## 功能特性

- **设备支持**: 分别支持 AP 核和 CP 核的看门狗定时器（`wdt_ap`、`wdt_cp`）
- **独立控制**: AP 核和 CP 核的看门狗可独立配置和控制
- **超时行为**: 支持系统复位和中断两种超时行为
- **灵活配置**: 支持毫秒级超时时间配置
- **状态查询**: 支持查询看门狗运行状态和剩余时间
- **回调支持**: 支持超时中断回调函数
- **线程安全**: 内部使用互斥锁保护并发访问

## 配置选项

在 `prj.conf` 中启用驱动：

```ini
CONFIG_LISA_WDT=y          # 使能 WDT 驱动框架
CONFIG_LISA_WDT_AP=y       # 使能 AP 核看门狗（可选）
CONFIG_LISA_WDT_CP=y       # 使能 CP 核看门狗（可选）
```

**注意**: 根据应用需求选择启用对应核心的看门狗设备。每个核心只能访问自己的看门狗设备。

## API 接口

### 配置接口

```c
int lisa_wdt_setup(lisa_device_t *dev, const lisa_wdt_config_t *config);
```

配置看门狗的超时时间和超时行为。**重要**: 必须先调用此函数配置设备后，才能启动看门狗。

### 控制接口

```c
int lisa_wdt_start(lisa_device_t *dev);
int lisa_wdt_stop(lisa_device_t *dev);
int lisa_wdt_feed(lisa_device_t *dev);
```

启动、停止看门狗定时器，以及喂狗（重置计数器）。

### 状态查询接口

```c
int lisa_wdt_get_remaining_time(lisa_device_t *dev, uint32_t *remaining_ms);
int lisa_wdt_get_state(lisa_device_t *dev, lisa_wdt_state_t *state);
```

获取看门狗的剩余时间和当前状态。

### 中断管理接口

```c
int lisa_wdt_set_callback(lisa_device_t *dev, lisa_wdt_callback_t callback, void *user_data);
```

设置超时中断回调函数。仅当超时行为设置为 `LISA_WDT_ACTION_INTERRUPT` 时有效。

## 使用方法

### 基本步骤

1. **获取设备**: 通过 `lisa_device_get()` 获取 WDT 设备
2. **配置设备**: 调用 `lisa_wdt_setup()` 配置超时时间和行为
3. **设置回调**（可选）: 调用 `lisa_wdt_set_callback()` 设置超时回调
4. **启动看门狗**: 调用 `lisa_wdt_start()` 启动看门狗
5. **定期喂狗**: 在超时之前调用 `lisa_wdt_feed()` 重置计数器

### AP 核复位模式示例

```c
#include "lisa_wdt.h"
#include "lisa_device.h"
#include "FreeRTOS.h"
#include "task.h"

// 1. 获取 AP 核 WDT 设备
lisa_device_t *wdt = lisa_device_get("wdt_ap");
if (!lisa_device_ready(wdt)) {
    // 设备未就绪
    return -1;
}

// 2. 配置看门狗：超时时间 500ms，超时后系统复位
lisa_wdt_config_t config = {
    .timeout_ms = 500,
    .action = LISA_WDT_ACTION_RESET,
};
int ret = lisa_wdt_setup(wdt, &config);
if (ret != LISA_DEVICE_OK) {
    return -1;
}

// 3. 启动看门狗
ret = lisa_wdt_start(wdt);
if (ret != LISA_DEVICE_OK) {
    return -1;
}

// 4. 在主循环中定期喂狗
while (1) {
    // 执行主要任务
    do_main_task();
    
    // 喂狗（每 300ms 喂一次，确保在 500ms 超时之前）
    lisa_wdt_feed(wdt);
    
    vTaskDelay(pdMS_TO_TICKS(300));
}
```

### CP 核中断模式示例

```c
#include "lisa_wdt.h"
#include "lisa_device.h"
#include "FreeRTOS.h"
#include "task.h"

// 超时回调函数
void wdt_timeout_callback(void *user_data)
{
    lisa_device_t *wdt = (lisa_device_t *)user_data;
    printf("WDT timeout! Taking recovery action...\n");
    
    // 执行恢复操作
    // ...
    
    // 可选：重新启动看门狗
    lisa_wdt_feed(wdt);
}

int main(void)
{
    // 1. 获取 CP 核 WDT 设备
    lisa_device_t *wdt = lisa_device_get("wdt_cp");
    if (!lisa_device_ready(wdt)) {
        return -1;
    }

    // 2. 配置看门狗：超时时间 1000ms，超时后触发中断
    lisa_wdt_config_t config = {
        .timeout_ms = 1000,
        .action = LISA_WDT_ACTION_INTERRUPT,
    };
    lisa_wdt_setup(wdt, &config);

    // 3. 设置超时回调
    lisa_wdt_set_callback(wdt, wdt_timeout_callback, wdt);

    // 4. 启动看门狗
    lisa_wdt_start(wdt);

    // 5. 在主循环中定期喂狗
    while (1) {
        do_main_task();
        lisa_wdt_feed(wdt);
        vTaskDelay(pdMS_TO_TICKS(800));
    }
}
```

## 硬件配置

### ARCS 看门狗定时器特性

ARCS 平台的看门狗定时器具有以下特性：

1. **两阶段超时**:
   - 中断阶段：首先触发中断
   - 复位阶段：如果未及时处理，触发系统复位

2. **时钟源选择**:
   - 32K 时钟：低功耗，适合长时间超时（默认）
   - APB 时钟：高精度，适合短时间超时

3. **写保护**:
   - 配置寄存器需要先写入特定的魔法值（0x5AA5）才能修改
   - 喂狗需要写入特定的重启值（0xCAFE）

### 超时时间范围

看门狗的超时时间受硬件限制，实际可配置的范围取决于时钟源：

- **32K 时钟源**（默认）:
  - 中断阶段: 2^6 ~ 2^31 时钟周期（约 2ms ~ 67s）
  - 复位阶段: 2^7 ~ 2^14 时钟周期（约 4ms ~ 512ms）
  - 推荐超时时间: 100ms ~ 10000ms

- **APB 时钟源**（运行时频率）:
  - 超时时间范围取决于 APB 时钟频率
  - 中断阶段: 2^6 ~ 2^31 时钟周期
  - 复位阶段: 2^7 ~ 2^14 时钟周期

**注意**: 
- 驱动会自动将超时时间转换为最接近的硬件可配置值（2^N 倍时钟周期）
- 实际超时时间可能与配置值略有差异
- 推荐使用 32K 时钟源，功耗更低且精度足够

## 注意事项

1. **设备选择**: 每个核心只能访问自己的看门狗设备
   - AP 核程序使用 `wdt_ap` 设备
   - CP 核程序使用 `wdt_cp` 设备

2. **配置顺序**: 必须先调用 `lisa_wdt_setup()` 配置，再调用 `lisa_wdt_start()` 启动

3. **喂狗频率**: 必须在超时之前定期喂狗，建议在超时时间的 80% 以内喂狗

4. **中断回调**: 回调函数在中断上下文中执行，应尽量简短快速

5. **线程安全**: 驱动内部已实现线程保护，可在多线程环境中使用

6. **停止限制**: ARCS 看门狗支持停止，但建议谨慎使用

7. **超时精度**: 实际超时时间可能与配置值略有差异，因为硬件使用 2^N 倍时钟周期

8. **核心配置**: 编译时需要在 `prj.conf` 中正确配置核心类型（`CONFIG_ARCS_AP_CORE` 或 `CONFIG_ARCS_CP_CORE`）

## 文件说明

- `lisa_wdt.h` - 驱动头文件，包含所有 API 和类型定义
- `lisa_wdt_arcs.c` - ARCS 平台适配实现
- `CMakeLists.txt` - 构建配置
- `Kconfig` - 配置选项
- `README.md` - 驱动使用说明

## 示例程序

完整的示例程序位于：

- `samples/drivers/devices/lisa_wdt/ap_basic/` - AP 核看门狗基础示例
- `samples/drivers/devices/lisa_wdt/cp_basic/` - CP 核看门狗基础示例
