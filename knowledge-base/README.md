# RoboMaster 自定义终端知识库

更新时间：2026-12-10

第一次上手先看：[16_从零上手总指南.md](16_从零上手总指南.md)

> 当前没有顶层 `LICENSE`，不能把整个目录宣称为 MIT/Apache 开源项目。
> 来源、第三方许可证和公开仓库边界见
> [17_来源授权与复用边界.md](17_来源授权与复用边界.md)。
> 生产主干推荐和当前自研骨架的定位见
> [18_成熟开源底座选型.md](18_成熟开源底座选型.md)。

## 上手资料

| 顺序 | 文档 | 用途 |
|---:|---|---|
| 1 | [从零上手总指南](16_从零上手总指南.md) | 一页看完整路线 |
| 2 | [接线与联调手册](13_接线与联调手册.md) | 电源、显示、RJ45 和端口 |
| 3 | [图像解析与 FFmpeg](14_图像解析与FFmpeg实现.md) | UDP、H.265、解码和显示 |
| 4 | [界面说明与操作 SOP](15_界面说明与操作SOP.md) | 界面怎么看和断链怎么处理 |

界面预览：[操作界面原型](operator_ui_demo/index.html)

![操作界面](operator_ui_demo/operator_ui_mockup.png)

![3V3 实时客户端](operator_ui_demo/actual_client_3v3_minimap_20261210.png)

![3V3 仿真运行态](operator_ui_demo/simulator_web_3v3_live_20261210.png)

## 先看结论

当前最稳妥的首版路线是：

```text
Qt 6 + C++20
  + MQTT 客户端库（libmosquitto 或 Paho）
  + Protobuf 官方 schema
  + FFmpeg HEVC 解码
  + UDP 视频分片重组
  + 追加式 JSONL 运行日志
```

这条路线不是“官方唯一指定实现”，而是从现有官方协议、公开战队中间件和比赛终端需求推导出的低风险方案：

- 2027 正式协议已明确使用 MQTT 作为发布/订阅传输，payload 为 Protobuf 二进制。
- 视频是 UDP 无重传 HEVC，FFmpeg 是最成熟、最容易定位问题的解码基础。
- Qt 原生事件循环、线程和图形栈适合长期运行的赛场 UI，打包也比浏览器壳更容易控制依赖。
- C++ 核心可以保持无 UI 依赖，以后替换界面、接入 Windows 或 Linux 都不必重写通信层。

ROS 2 不作为首版主链路。它适合研发、记录和算法联调，但会把 DDS、中间件版本、网络发现和环境变量引入赛场启动链，增加不必要的故障面。

## 当前正式基线

正式生产工程已经独立到：

```text
D:\Users\Desktop\rm\05_RM27_Terminal
```

该目录以 MIT 开源客户端 Yang27 为上游，使用独立 Git 管理。本知识库保留
协议、接线、测试工具和旧自研骨架，不再承担正式客户端主代码。

当前开发结论：

```text
Competition: RoboMaster 2027 RMUL 3V3
Active roster: red 1/3/7, blue 101/103/107
Branch: rmul2027/develop
Stage tag: team-step-09-rmul3v3-defaults-20261216
Stage commit: 7dc60bd
Release build: PASS, 180/180 targets
CTest: PASS, 37/37
Simulator HTTP: PASS, HTTP 200
Simulator MQTT: PASS, GameStatus protobuf decoded
Client <-> simulator MQTT: PASS, status and control topics exchanged
Client startup smoke: PASS, responsive in offscreen mode
Live MQTT boundaries: PASS, 3/3, 0 skipped
UDP HEVC: PASS, 902/902 frames assembled, 901 decoded
UI render smoke: PASS, tactical, dashboard and operation pages captured
Video stale overlay: PASS, visible after 1.5 seconds without frames
Serial 0x0310/0x0311 codec: PASS, golden frames and 60/300-byte boundaries
QSerialPort 921600 8N1/no-flow transport: PASS (build and probe)
Deployed probe self-test: PASS, golden frames and stream recovery
Serial require-command and TX/RX statistics: PASS
Minimap: PASS, RMUL 3V3 12 m × 8 m with six active robots only
3V3 defaults: PASS, no engineer/aerial fallback entries
Physical serial loopback / robot acknowledgement: NOT RUN
QRC assets: PLACEHOLDER ONLY, 299 references
```

生产客户端基于 MIT 开源项目 `Yang9008-max/27RM_Terminal`，上游血缘为
`ClearWei/RM26_Client`。不是本次从零另写。完整说明见：

```text
D:\Users\Desktop\rm\05_RM27_Terminal\team\TECH_STACK_AND_SCOPE.md
```

当前“构建通过”只表示代码、链接、协议和测试链通过。QRC 图片、QSS、字体和
动画仍是占位素材，不能把当前构建当成最终比赛界面或交付安装包。

阶段验收：

```text
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\05-rmul-3v3\VALIDATION.md
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\06-serial\VALIDATION.md
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\07-hil\PLAN.md
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\08-rmul3v3-minimap\VALIDATION.md
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\09-rmul3v3-defaults\VALIDATION.md
```

已取得并校验《RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0（20261029）》：

```text
PDF 长度：3435583 bytes
PDF MD5：1ce2ec4322d6eb989122f6b651ef96a1
PDF SHA-256：109a5e2a82afd3f253a5ac15aef7bb5e0aa354c6b41e3a6ceca7fed889e619e1
```

2027 正式协议已经明确：

- 自定义终端统一原“自定义控制器”和“自定义客户端”；
- 赛事数据使用 MQTT，payload 为 Protobuf v3；
- 服务器 `192.168.12.1:3333`，终端 `192.168.12.2`；
- 键鼠和自定义控制最高 75 Hz，最高 QoS 1；
- 图传监听 UDP `3334`，1080p60 HEVC；
- 视频每包最多 1400 字节，8 字节大端分片头；
- 终端不得使用无线发射或接收装置。

PDF 第 53 至 75 页包含 33 个 `message` 定义。本知识库已将它们整理为：

```text
terminal_skeleton/proto/official/2027/robomaster_2027.proto
```

整理文件已通过 `protoc 35.1` 语法解析和 `protoc 36.2` 的 Python/C++ 代码生成检查。字段名、字段编号、`optional`、`repeated` 和 packed 标记以官方 PDF 为准。

## 目录

| 文件 | 用途 |
|---|---|
| `01_技术路线与方案对比.md` | 主流路径、优缺点和选型 |
| `02_规则边界与接口事实.md` | 2027 自定义终端边界、旧协议参考 |
| `03_推荐架构与模块设计.md` | 线程、数据流、状态机和目录结构 |
| `04_MQTT_Protobuf_适配指南.md` | 赛事数据总线落地方法 |
| `05_视频链路与低延迟解码.md` | UDP 重组、HEVC、FFmpeg 和指标 |
| `06_UI_交互与安全联锁.md` | 操作界面、输入和保护逻辑 |
| `07_开发路线与验收矩阵.md` | 分阶段施工顺序和验收标准 |
| `08_部署排障与赛场SOP.md` | 硬件、网络、启动和故障处理 |
| `09_日志与知识维护规范.md` | 每日日志、运行事件和版本管理 |
| `10_来源版本与待确认清单.md` | 证据等级、资料位置和缺口 |
| `11_直接照搬与适配清单.md` | 复制到正式项目时的操作单 |
| `12_2027_协议基线.md` | V1.0.0 正式事实和 2026 差异 |
| `13_接线与联调手册.md` | 电源、显示、RJ45、端口和分步联调 |
| `14_图像解析与FFmpeg实现.md` | UDP 图像、H.265、FFmpeg 和 Qt 显示 |
| `15_界面说明与操作SOP.md` | 界面区域、告警、操作和断链恢复 |
| `16_从零上手总指南.md` | 单页总流程和所有详细章节入口 |
| `17_来源授权与复用边界.md` | 原创、参考、官方资料和开源许可证边界 |
| `18_成熟开源底座选型.md` | 开源客户端候选、最终推荐和迁移门 |
| `20_真实客户端界面与验收.md` | 真实客户端截图、页面阅读、视频和断流提示 |
| `22_启动窗口与连接方式.md` | 仿真、客户端、浏览器和串口探针的启动方法 |
| `23_串口实车联调与HIL.md` | USB-TTL 回环、机器人接收、回传和压力测试步骤 |
| `THIRD_PARTY_NOTICES.md` | 第三方来源与商标声明 |
| `diagrams/` | 接线图和数据流图 SVG/PNG |
| `operator_ui_demo/` | 可打开的界面原型和截图 |
| `terminal_skeleton/` | 可编译核心骨架和测试 |
| `logs/` | 每日工作日志 |

## 快速运行骨架

```powershell
cd D:\Users\Desktop\rm\04_Custom_Terminal_KB\terminal_skeleton
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1
powershell -ExecutionPolicy Bypass -File .\tools\run_mock.ps1
```

骨架当前验证：

- MQTT 无数据、在线、超时、禁用四种状态；
- 视频链路独立超时；
- 控制命令限频；
- JSON 转义和 JSONL 追加；
- 比赛阶段枚举映射。
- 2027 视频 8 字节头解析、分片重组、缺片与冲突处理；
- 2027 `GameStatus` golden binary。

## 每日日志

新建当天日志：

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\New-DailyLog.ps1
```

日志必须回答六件事：为什么做、依据什么、怎么做、改了什么、如何验证、效果和风险是什么。

## 开发原则

1. 官方 schema 单独存放，不手抄字段到 UI。
2. 所有网络、解码和磁盘工作离开 UI 主线程。
3. 发布成功不等于机器人执行成功，以服务器同步或机器人回传为准。
4. 任何一条链路超时都要有可见状态和默认安全动作。
5. 原始包、解析事件、机器人状态和控制审计分开记录。
6. 不把 2026 字段、旧 IP 或示例 topic 写死进核心。
