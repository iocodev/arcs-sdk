# LISA WebSocket 示例

本示例演示了如何在 ARCS 平台上使用 LISA WebSocket 组件进行客户端通信，包括 WiFi 连接、WebSocket 连接建立、数据收发等完整流程。

## 示例概述

### 主要功能
- **WiFi 连接管理**: 自动连接到指定的 WiFi 网络
- **WebSocket 客户端**: 建立 WebSocket 连接到服务器
- **事件驱动通信**: 通过回调函数处理连接事件和数据收发
- **多数据类型支持**: 支持文本和二进制数据传输
- **自动重连机制**: 连接断开时的重试机制
- **实时通信演示**: 循环发送测试消息并接收服务器响应

### 技术特点
- 基于事件驱动的异步通信架构
- 支持 FreeRTOS 多任务环境
- 完整的错误处理和状态管理
- 可配置的连接参数和重试策略

## 文件结构

```
websocket/
├── src/
│   ├── main.c                    # 主程序入口
│   ├── listen_wifi.c             # WiFi 连接管理
│   ├── listen_wifi.h             # WiFi 相关头文件
│   └── utils/                    # 工具类
│       ├── evs_event.c           # 事件处理
│       ├── evs_event.h
│       ├── evs_utils.c           # 通用工具
│       ├── evs_utils.h
│       ├── ico_codec.c           # 编解码工具
│       └── ico_codec.h
├── CMakeLists.txt                # 构建配置
├── sample.yaml                   # 示例配置
├── websocket-server.py           # Python WebSocket 服务器
└── README.MD                     # 本文档
```

## 环境准备

### 硬件要求
- ARCS 开发板
- 支持 WiFi 的网络环境

### 软件依赖
- Python 3.6+
- websocket-server 库

### 服务器环境搭建

1. **安装 Python 依赖**
   ```bash
   # 进入示例目录
   cd samples/network/websocket

   # 创建虚拟环境（可选）
   python -m venv .venv
   source .venv/bin/activate  # Linux/Mac
   # 或
   .venv\Scripts\activate     # Windows

   # 安装依赖
   pip install websocket-server
   ```

2. **配置服务器 IP**

   编辑 `websocket-server.py` 文件，修改第 25 行的 IP 地址：
   ```python
   # 将 192.168.32.152 修改为运行服务器机器的 IP 地址
   server = WebsocketServer(host="YOUR_IP_ADDRESS", port=9001, loglevel=logging.INFO)
   ```

3. **启动服务器**
   ```bash
   python websocket-server.py
   ```

   服务器启动后会显示：
   ```
   INFO:websocket_server.websocket_server:Listening on port 9001 for clients..
   ```

### 客户端配置

编辑 `src/main.c` 文件中的连接参数：

```c
// 修改为你的服务器 IP 地址
#define WS_TEST_HOST    "192.168.32.152"
#define WS_TEST_PORT    "9001"
#define WS_TEST_PATH    "/"
```

## 编译和烧录

### 1. 编译项目

```bash
# 进入示例目录
cd samples/network/websocket

# 编译
./build.sh -C -DBOARD=arcs_evb
```

### 2. 烧录固件

```bash
# 使用 USB-Serial 连接开发板
# 确认设备路径（Linux 通常是 /dev/ttyACM0 或 /dev/ttyUSB0）
cskburn -s /dev/ttyACM0 -b 3000000 0x0 build/arcs.bin -C arcs
```

**烧录参数说明:**
- `-s`: 串口设备路径
- `-b`: 波特率（3Mbps）
- `0x0`: Flash 起始地址
- `-C arcs`: 目标芯片类型

## 运行测试

### 1. 启动服务器

```bash
# 确保服务器在运行
python websocket-server.py
```

### 2. 启动客户端设备

- 给开发板上电
- 设备会自动连接 WiFi
- 连接成功后会自动连接 WebSocket 服务器
- 开始发送测试消息

### 3. 观察输出

**服务器端输出示例：**
```
New client connected and was given id 1
Client(1) sent[9]
Client(1) sent[9]
...
```

**客户端串口输出示例：**
```
Wifi Stack Init Done
mgr connection: 1
WebSocket connected
WebSocket on connected
WebSocket send text success
WebSocket on data, len: 9, type: 0
WebSocket send text success
...
```

## 示例代码说明

### 主要流程

1. **WiFi 连接初始化**
   ```c
   static int wifi_connect(wifi_mgr_sta_config_t *cfg)
   {
       // WiFi 驱动初始化
       ls_wifi_pre_init(_main_wifi_stack_init_done_cb);

       // WiFi 管理初始化
       wifi_mgr_init(wifi_mgr_ops_get());
       wifi_mgr_sta_enable();

       // 连接到 WiFi 网络
       wifi_mgr_sta_connect(cfg, false);
   }
   ```

2. **WebSocket 事件回调**
   ```c
   static void websocket_event_handler(lisa_ws_event_t *event)
   {
       switch (event->what) {
       case LISA_WS_ON_CONNECTED:
           g_event = LISA_WS_ON_CONNECTED;
           break;
       case LISA_WS_ON_DISCONNECTED:
           g_event = LISA_WS_ON_DISCONNECTED;
           break;
       // ... 其他事件处理
       }
   }
   ```

3. **WebSocket 数据处理**
   ```c
   static void websocket_data_handler(lisa_ws_data_t *data)
   {
       // 处理接收到的数据
       LOGI("WebSocket on data, len: %d, type: %d", data->len, data->type);
   }
   ```

4. **消息发送循环**
   ```c
   for (int i = 0; i < WS_TEST_MAX_COUNT; i++) {
       // 发送测试消息
       lisa_ws_send_text(g_websocket, (uint8_t *)WS_TEST_CONTENT);

       // 延迟等待
       vTaskDelay(pdMS_TO_TICKS(2000));
   }
   ```

### 配置参数

主要配置常量定义：

```c
#define WS_TEST_SCHEME  "ws"              // WebSocket 协议
#define WS_TEST_HOST    "192.168.32.152"  // 服务器 IP
#define WS_TEST_PORT    "9001"           // 服务器端口
#define WS_TEST_PATH    "/"              // 服务器路径
#define WS_TEST_CONTENT "lisa_test"      // 测试消息内容
#define WS_TEST_MAX_COUNT  (10)          // 发送次数
```

## 故障排除

### 常见问题

1. **WiFi 连接失败**
   - 检查 WiFi 名称和密码是否正确
   - 确认 WiFi 信号强度足够
   - 检查网络配置

2. **WebSocket 连接失败**
   - 确认服务器 IP 地址配置正确
   - 检查防火墙设置
   - 确认服务器是否正常运行

3. **编译错误**
   - 检查依赖库是否正确安装
   - 确认工具链配置正确
   - 检查路径设置

4. **烧录失败**
   - 确认串口设备路径正确
   - 检查开发板连接
   - 尝试降低波特率

### 调试技巧

1. **启用详细日志**
   ```c
   // 在代码中增加日志输出
   LOGI("Debug info: %s", debug_info);
   ```

2. **网络连通性测试**
   ```bash
   # 在服务器机器上测试端口连通性
   telnet 192.168.32.152 9001
   ```

3. **使用 Wireshark 抓包**
   - 监控网络通信过程
   - 分析 WebSocket 握手过程
   - 检查数据传输

## 性能优化建议

1. **缓冲区大小优化**
   - 根据应用需求调整发送缓冲区大小
   - 合理设置接收缓冲区

2. **网络优化**
   - 使用合适的心跳间隔
   - 优化重连策略
   - 实现数据压缩

3. **内存管理**
   - 及时释放不需要的资源
   - 使用内存池减少碎片

4. **并发处理**
   - 合理设计任务优先级
   - 使用队列进行数据传递

## 注意事项

1. **网络依赖**: 示例需要稳定的网络连接
2. **IP 配置**: 确保客户端和服务器的 IP 地址配置正确
3. **防火墙**: 检查防火墙设置，确保端口 9001 可访问
4. **资源管理**: 注意 WebSocket 连接的生命周期管理
5. **线程安全**: 在多线程环境中注意资源同步
6. **错误处理**: 实现完整的错误处理和恢复机制

## 相关文档

- [LISA WebSocket 组件文档](../../../components/lisa_websocket/README.md)
- [WiFi 管理器文档](../../../components/wifi_manager/README.md)
- [ARCS 平台开发指南](../../../docs/README.md)

---

**版本信息**: v1.0
**最后更新**: 2025-12-04