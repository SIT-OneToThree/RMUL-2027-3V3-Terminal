# 自定义终端骨架

这是一个无第三方依赖、可编译的核心骨架。它验证三件事：

1. MQTT 与视频链路的存活状态必须分开判断；
2. 所有控制发布必须经过频率限制与后续安全联锁；
3. 运行数据采用追加式 JSONL，便于离线复现和每日汇总。

许可证状态：当前没有根 `LICENSE`，不能对外宣称整个目录已经 MIT/Apache
开源。来源和复用边界见上级目录的 `17_来源授权与复用边界.md` 与
`THIRD_PARTY_NOTICES.md`。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1
```

## 运行模拟

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\run_mock.ps1
```

程序会模拟 MQTT 中断、视频中断和控制频率超限，日志写入
`logs/runtime/terminal_mock_*.jsonl`。

## 适配顺序

1. 把当前官方 `.proto` 放入独立目录并由 `protoc` 生成代码。
2. 实现 `IGameDataSource` 的 MQTT/Protobuf 适配器。
3. 实现 `ICommandSink`，接入官方 topic、QoS 和字段。
4. 实现 `IVideoReceiver`，先是抓包与分片统计，再接 FFmpeg。
5. 最后接 Qt 6 UI。UI 不直接持有 socket 或解码器。

核心 `rmt_core` 不包含官方私有字段，因此升级赛季时不需要重写状态机和日志层。

## 正式协议文件

```text
proto/official/2027/robomaster_2027.proto
```

该文件根据官方 V1.0.0 PDF 第 53 至 75 页整理，包含 33 个消息，已通过
`protoc 35.1` 语法解析和 `protoc 36.2` 的 Python/C++ 代码生成验证。

验证：

```powershell
python -m pip install grpcio-tools
powershell -ExecutionPolicy Bypass -File .\tools\verify_proto.ps1
```

## 视频重组

`VideoReassembler` 按 2027 正式 8 字节大端头重组 UDP 分片。单元测试覆盖：

- 乱序完成；
- 重复分片；
- 同序号冲突分片；
- 分片超时；
- 帧字节数超限；
- 在途帧数量限制。

## Topic 闸门与路由器

- `TopicCatalog` 保存 33 个正式消息的方向、最高频率和最大业务载荷；
- `TopicPublishGate` 拒绝状态 topic 误发、超长 `CustomControl` 和超频命令；
- `TopicRouter` 只接受官方 topic，禁止 nested 类型作为 MQTT topic；
- MQTT adapter 应把原始 payload 交给 Router，再进入 Protobuf 解码器。

## 联调工具

```powershell
# 本机地址、端口和协议哈希检查
powershell -ExecutionPolicy Bypass -File .\tools\terminal_doctor.ps1

# 创建 Python 探测环境
powershell -ExecutionPolicy Bypass -File .\tools\setup_probe_env.ps1

# 无网络自检
.\.venv\Scripts\python.exe .\tools\udp_video_probe.py --self-test

# 读取并保存真实图传
.\.venv\Scripts\python.exe .\tools\udp_video_probe.py `
  --duration 30 --save-h265 .\logs\capture.h265

# 读取正式 MQTT topic
.\.venv\Scripts\python.exe .\tools\mqtt_probe.py `
  --client-id 3 --topic GameStatus --duration 30
```
