# 开源来源、技术栈与 3V3 边界

更新日期：2026-12-09

## 1. 这是基于什么做的

生产客户端不是这次从零另写的，而是基于成熟开源项目：

```text
Upstream: Yang9008-max/27RM_Terminal
Commit: 9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1
License: MIT
Lineage: ClearWei/RM26_Client，复旦大学星云 EGA
```

明确边界：

- 上游已有的客户端框架、QML、赛事协议、模拟器和测试来自开源项目；
- 本队在独立分支 `rmul2027/develop` 上做 3V3 收口、配置、验证和现场适配；
- 本队新增的断流安全提示、3V3 活动阵容、部署脚本和知识库不冒充上游原创；
- 不把整套工程说成“完全从零开发”。

## 2. 比赛形态

本项目面向 RoboMaster 2027 RMUL 3V3，不是 7V7。

| 项目 | 3V3 约定 |
|---|---|
| 每方活动机器人 | 3 台 |
| 红方活动 ID | `1 / 3 / 7` |
| 蓝方活动 ID | `101 / 103 / 107` |
| 角色 | 重装、步兵、哨兵 |
| 正式战斗时长 | 5 分钟，300 秒 |
| 身份配置 | 只接受以上 6 个 ID |
| 战术名单 | 只展示每方 3 台活动机器人 |

### 为什么协议里还会看到 8 个血量值

2027 协议的 `GlobalUnitStatus.robot_health` 仍为双方各 4 槽，共 8 个值：

```text
红方协议槽：1 / 3 / 4 / 7
蓝方协议槽：101 / 103 / 104 / 107
```

RMUL 3V3 中 `4 / 104` 是保留槽，应保持 0。客户端保留协议解析兼容，但界面、
身份、战术名单和模拟器操作只使用 `1/3/7` 与 `101/103/107`。

## 3. 技术栈

| 层 | 技术 | 用途 |
|---|---|---|
| 语言 | C++17 | 核心状态、网络、视频和 UI 集成 |
| 构建 | CMake 4.5.1 + Ninja | Windows Release 和测试构建 |
| UI | Qt 6.12.1 Widgets + QML/Quick | 操作 HUD、战术页、设置和缩放 |
| MQTT | Eclipse Paho MQTT C 1.3.15 | 赛事 topic、QoS、断链和限频 |
| 协议 | Protobuf 36.2 | 2027 官方消息序列化 |
| 视频 | FFmpeg 9.1 | H.264/H.265 解码 |
| 推理 | ONNX Runtime 1.31.1 | 上游视觉接口预留；模型不在公开仓库 |
| 本地 Broker | Mosquitto 2.1.4 | 模拟器和链路测试 |
| 模拟器 | Python 3.13 + FastAPI + Socket.IO | 状态、控制、视频和比赛流程 |
| 编译器 | MSYS2 UCRT64 GCC 16.2.0 | Windows Release 和 CTest |
| 测试 | CTest/QtTest + Python unittest + Node test | 协议、UI、视频、地图和模拟器 |

## 4. 数据流

```text
赛事服务器
  -> MQTT 3333 / Protobuf
  -> 状态校验与 Topic Router
  -> 3V3 GameData
  -> Qt Widgets + QML HUD

主图传
  -> UDP 3334
  -> 8 字节分片头
  -> 帧重组
  -> FFmpeg HEVC
  -> 视频背景 + STALE 安全提示

键鼠/自定义控制
  -> 输入许可
  -> 75 Hz 限频
  -> Protobuf
  -> MQTT 发布
  -> 断链中立帧/旧动作丢弃
```

## 5. 目录责任

```text
D:\Users\Desktop\rm\05_RM27_Terminal    生产客户端 Git 工程
D:\Users\Desktop\rm\04_Custom_Terminal_KB  知识库、接线、图像、UI 和日志
```

`05` 中：

```text
src/tests/sim/docs/tools   上游维护或派生代码
team/                      本队管理、配置、阶段验收和脚本
.deps/build                本地依赖与构建产物，不提交
resources/                 素材，当前为 QRC 占位，正式版需替换
```

## 6. 当前状态

```text
Release 构建：PASS
CTest：37/37
2027 3V3 活动阵容：6 台，双方各 3 台
小地图：12 m × 8 m，仅六个活动机器人
MQTT 边界：60 字节 CustomControl、300 字节 CustomByteBlock
串口：0x0310/0x0311 编解码、QSerialPort 与部署后自检 PASS
控制释放：断链中立帧、旧动作不重放
视频：902/902 帧完整重组，901 帧解码
视频 STALE：1.5 秒无新帧显示
真实 QRC 素材：未完成
真实串口回环/机器人固件/HIL：未完成
```

## 7. 最短构建命令

```powershell
cd D:\Users\Desktop\rm\05_RM27_Terminal
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\build.ps1 -Test
```

启动本地模拟器：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\start-simulator.ps1
```

启动客户端：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\start-client.ps1
```

## 8. 定时收工

```text
Automation: robomaster-2
Name: RoboMaster 下午两点收工
Timezone: Asia/Shanghai
Daily: 14:00
```

14:00 后不再启动新的构建、测试、下载、模拟器联调或代码修改，只做保存和证据
收尾。正在写入的命令会自然结束，不强制中断。
