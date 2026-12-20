# RMUL 2027 3V3 Custom Terminal

RoboMaster 2027 RMUL 3V3 自定义终端，基于成熟开源客户端二次开发，包含生产客户端、本地仿真器、现场串口探针和完整中文知识库。

![RMUL 3V3 客户端界面](knowledge-base/operator_ui_demo/actual_client_3v3_minimap_20261210.png)

## 项目定位

这不是 RoboMaster 官方客户端，也不是从零重写的独立项目。

- 上游底座：[Yang9008-max/27RM_Terminal](https://github.com/Yang9008-max/27RM_Terminal)
- 固定上游提交：`9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1`
- 上游许可证：MIT
- 开源血缘：`ClearWei/RM26_Client`（复旦大学 EGA）
- 当前工程是在该底座上完成 RMUL 3V3 收口、串口实现、仿真与测试后的工程快照

## 当前比赛范围

```text
Competition: RoboMaster 2027 RMUL 3V3
Red roster:   1 重装 / 3 步兵 / 7 哨兵
Blue roster:  101 重装 / 103 步兵 / 107 哨兵
Match time:   300 seconds
```

活动界面只按以上六台机器人组织：

- 地图比例：`12 m × 8 m`
- 小地图只显示 RMUL 3V3 场地和六个活动机器人
- 不显示工程机器人、空中支援、空中机器人、飞镖、能量机关和科技核心默认入口
- 协议中保留的 `4/104` 槽只用于兼容解析，不进入活动阵容

## 已实现

- MQTT + Protobuf 赛事数据接收与控制发布
- UDP 3334 视频分片重组、FFmpeg HEVC 解码和断流 STALE 提示
- RMUL 3V3 顶部 HUD、战术页、操作页和 3V3 小地图
- Python 3V3 仿真服务器和网页控制台
- `0x0310 / 0x0311` 串口帧编解码、CRC8、CRC16 和流式重同步
- QSerialPort 8N1、无硬件流控、默认 921600 传输层
- 部署后串口探针自检、TX/RX 统计和指定命令验收
- 本地 MQTT、控制边界、视频和 UI 自动回归

## 技术栈

```text
C++17
CMake 4.5 + Ninja
Qt 6.12 Widgets / QML / Quick / SerialPort
Paho MQTT C
Protobuf 36
FFmpeg 9
ONNX Runtime 1.31
Python 3.13 simulator
MSYS2 UCRT64 GCC 16.2
```

## 仓库结构

```text
terminal/
  src/                 C++ 核心、网络、视频、QML 和 Qt 界面
  sim/                 Python 3V3 仿真器、网页、MQTT 和视频模拟
  tests/               单元测试和 QML 渲染测试
  tools/serial/        串口现场探针
  team/                启动、构建、阶段验收和项目管理文档
  team/scripts/        仿真、探针、离线检查和观测版启动脚本
  docs/                上游开发与协议说明
  resources.qrc        Qt 资源清单，当前仍使用占位素材

knowledge-base/
  README.md            中文知识库总入口
  13_接线与联调手册.md
  14_图像解析与FFmpeg实现.md
  15_界面说明与操作SOP.md
  22_启动窗口与连接方式.md
  23_串口实车联调与HIL.md
  diagrams/            接线图和数据流图
  operator_ui_demo/    实际客户端截图和界面原型
  terminal_skeleton/   早期自研协议骨架，仅作参考
```

## 快速开始

### 1. Windows 构建与测试

在仓库根目录执行：

```powershell
cd .\terminal
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\build.ps1 -Test
```

预期结果：

```text
37/37 tests passed
RoboMasterClient2025.exe
rm_serial_probe.exe
```

### 2. 本地 3V3 仿真

双击：

```text
terminal\start-simulator.cmd
```

浏览器打开：

```text
http://127.0.0.1:8000/
```

另开窗口双击：

```text
terminal\start-client.cmd
```

### 3. 串口部署后自检

```powershell
cd .\terminal
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --self-test
```

预期：

```text
SELF-TEST PASS
```

现场只监听机器人 `0x0310`：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 --listen-ms 10000 --require-cmd 0310
```

完整接线、电平检查、机器人固件契约和压力顺序见：

```text
knowledge-base\23_串口实车联调与HIL.md
terminal\team\integration\07-hil\PLAN.md
```

## 验证状态

| 项目 | 状态 |
|---|---|
| Release 构建 | PASS |
| CTest | `37/37 passed` |
| Python 仿真测试 | `56 passed, 6 skipped` |
| Node 地图测试 | `3/3 passed` |
| QSerialPort 编译与探针自检 | PASS |
| 3V3 小地图专属渲染测试 | PASS |
| 离线快照检查 | PASS，0 缺失、0 漂移 |
| 本地模拟器运行 | PASS |
| 物理串口回环 | 未执行，需要 USB-TTL |
| 机器人接收 `0x0311` / 回传 `0x0310` | 未执行，需要机器人和图传调试 UART |
| 真实赛事 MQTT、图传和 HIL | 未执行 |
| 正式 QRC 素材 | 当前为占位资源，需要替换 |

软件层通过不代表真实现场闭环通过。最终交付前必须完成物理串口和架空机器人 HIL。

## 串口口径

```text
0x0310  robot -> terminal  max 300 bytes  50 Hz  -> CustomByteBlock.data
0x0311  terminal -> robot  max 60 bytes   75 Hz  -> CustomControl.data

921600 baud, 8 data bits, 1 stop bit, no parity, no hardware flow control
```

正式链路是 PC → MQTT → 图传发送端 → UART，不是比赛电脑直接打开 COM 口。USB-TTL 仅用于队内调试和 HIL。

## 许可证与来源

- 本项目代码和原创文档使用 MIT 许可证，见根目录 `LICENSE`。
- 上游客户端保留其原始 MIT 许可证，见 `terminal/LICENSE`。
- 第三方组件和素材声明见：

```text
terminal/THIRD_PARTY_NOTICES.md
knowledge-base/THIRD_PARTY_NOTICES.md
knowledge-base/17_来源授权与复用边界.md
```

RoboMaster 及相关名称、规则和素材归其权利人所有。公开仓库不包含官方规则 PDF、完整大型演示资源包、私人配置和每日运行日志。
