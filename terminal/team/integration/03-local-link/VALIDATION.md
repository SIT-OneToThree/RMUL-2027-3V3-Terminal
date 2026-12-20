# Local Link Validation

验证日期：2026-12-09

## 1. 目标与范围

本阶段验证生产客户端在没有真实赛事服务器时，能否完成以下本地闭环：

1. MQTT 连接、状态主题订阅和 protobuf 解析；
2. CustomControl 60 字节边界和 CustomByteBlock 300 字节边界；
3. 断链时发送中立控制帧并丢弃旧动作；
4. UDP 3334 的 8 字节分片头、组帧和 HEVC 解码；
5. 区分“解码成功”和“真实窗口已经绘制”两个结论。

本阶段不修改上游业务代码，只增加团队验收脚本和记录。

## 2. 本地环境

```text
Broker: Mosquitto 2.1.4, 127.0.0.1:3333
Client: build/windows-ucrt64/RoboMasterClient2025.exe
Simulator: sim/.venv Python 3.13.5
Robot id: 1
Video: UDP 127.0.0.1:3334
Client display mode: offscreen
```

测试视频使用 FFmpeg 生成，不依赖外部素材：

```text
H.264 source fixture: 1280x720, 60 fps, 4 seconds
Sender conversion: libx265 ultrafast, zerolatency, Annex-B
UDP payload MTU: 1400 bytes
Protocol header: FrameID(2) + SliceID(2) + TotalBytes(4), big endian
```

## 3. MQTT 实时边界

执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run_live_transport_checks.ps1
```

脚本会启动仅供本测试使用的临时 Mosquitto，执行
`liveMqttBoundariesAndRouting`，结束后只停止自己启动的 Broker。

结果：

```text
Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted
Total test time: 2400 ms
```

证据：

```text
.deps/transport-live-20261209-031324.txt
build/windows-ucrt64/tmp/log/mqtt_full_20261209_031241.jsonl
```

覆盖事实：

- QoS 1 发布和订阅成功；
- `CustomControl.data` 为 60 字节时接受；
- 61 字节输入不产生第二条 CustomControl；
- `CustomByteBlock.data` 为 28 字节时正常路由；
- 301 字节 CustomByteBlock 被拒绝；
- 稀疏 `RobotDynamicStatus` 更新不会清空已知血量等状态；
- 停止 MQTT 时发送键盘鼠标中立帧；
- 停止前排队的非中立动作不会重放；
- 重连后可继续接收状态，但旧动作许可仍保持关闭。

控制频率策略由 CTest 中的 `latestStateRespectsBudgetAndCancel` 覆盖。发送
预算为 `13,333,334 ns`，即 75 Hz；连续提交只保留最新状态。

本次无输入运行的实际空闲控制周期约为 `1001.73 ms`，这是客户端空闲发送
行为，不是 75 Hz 压力结果。真实人工高频输入仍需在窗口模式复测。

## 4. UDP 视频与 HEVC

实测发送端输出：

```text
Frames sent: 902
UDP bytes sent: 11.36 MB
Approximate bitrate: 6.2 Mbps
Slices per frame: about 9 to 28
```

客户端原始运行日志：

```text
build/windows-ucrt64/tmp/runtime_20261209-031103/runtime.log
```

统计命令：

```powershell
python .\team\scripts\summarize_video_runtime.py `
  --log .\build\windows-ucrt64\tmp\runtime_20261209-031103\runtime.log
```

结果：

```text
frames=902 complete=902 incomplete=0 timeout=0
missing_slices=0 frame_gaps=0 payload_mib=11.292
decoded=901 rendered=0 stalls=0
decode_ms median=2 p95=3.0 max=156
```

解释：

- 902 帧全部重组完整，没有缺片、重复片、超时或帧 ID 跳跃；
- 901 帧解码成功；
- 第 0 帧是带 VPS/SPS/PPS 的关键帧，解码器预热约 156 ms；
- 稳定期单帧解码中位数 2 ms，P95 为 3 ms；
- `rendered=0` 是 offscreen 测试的正常结果，证明不能把解码成功冒充窗口绘制；
- 发送停止后 `stalls=0`，说明本轮的逐帧显示 STALL 状态没有在 offscreen
  路径形成可采信证据，真实窗口 STALE 行为仍需测试。

## 5. 当前判定

```text
Gate A MQTT 状态数据：PASS
Gate B CustomControl 60 字节边界：PASS
Gate C CustomByteBlock 300 字节边界：PASS
Gate D 断链中立帧和旧动作丢弃：PASS
Gate E UDP 8 字节头与分片重组：PASS
Gate F HEVC 解码：PASS
Gate G 真实窗口绘制：NOT RUN（offscreen 不计入）
Gate H 图传 STALE UI：NOT RUN
Gate I 真实赛事网络：NOT RUN
Gate J HIL/实车：NOT RUN
```

## 6. 可复现视频步骤

先生成测试视频：

```powershell
$fixture = ".\.deps\video-fixtures\rm27-test-720p60.mp4"
ffmpeg -y -f lavfi -i "testsrc2=size=1280x720:rate=60" `
  -t 4 -c:v libx264 -preset ultrafast -pix_fmt yuv420p `
  -movflags +faststart $fixture
```

启动 Broker 和模拟器：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\start-simulator.ps1
```

另开终端启动客户端：

```powershell
. .\tools\windows\environment.ps1
$env:QT_QPA_PLATFORM = "offscreen"
$env:RM_QT_QUICK_BACKEND = "software"
.\build\windows-ucrt64\RoboMasterClient2025.exe
```

再开终端发送视频：

```powershell
. .\tools\windows\environment.ps1
python .\tools\video_sender.py `
  .\.deps\video-fixtures\rm27-test-720p60.mp4 127.0.0.1 3334
```

发送端按 `Ctrl+C` 后执行视频日志统计脚本。

## 7. 修改文件

```text
team/scripts/run_live_transport_checks.ps1
team/scripts/summarize_video_runtime.py
team/integration/03-local-link/VALIDATION.md
team/PROJECT_MANIFEST.json
team/README.md
team/BUILD.md
team/integration/README.md
```

没有修改 `src/`、`tests/`、`sim/` 或协议 schema。

## 8. 未验证边界

- 真实显示器上的 QWidget/QML 绘制和缩放；
- 图传断开后的画面冻结、压暗和“STALE”提示；
- 窗口失焦、Alt+Tab、拔键鼠后的控制归零；
- 人工 75 Hz 高频输入和网络拥塞；
- 真实赛事服务器 `192.168.12.1:3333`；
- 真实 1080p60 HEVC 图传；
- 实车执行、发射安全隔离和 2 小时压力。

## 9. 回滚

代码回滚到第二阶段：

```powershell
git switch --detach team-step-02-build-20261209
```

测试视频、运行日志和临时 Broker 配置位于 Git 排除目录，删除这些生成物
不会影响源码或知识库。
