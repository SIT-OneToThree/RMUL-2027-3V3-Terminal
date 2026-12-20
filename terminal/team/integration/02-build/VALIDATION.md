# Build Validation

验证日期：2026-12-09

## 1. 目标与范围

本阶段只回答三个问题：

1. 固定上游快照能否在当前 Windows 工具链上生成 Release 客户端；
2. 上游 C++ 测试、协议测试和视频单元测试能否全部运行；
3. 当前构建结果能否冒充最终交付版本。

第 1、2 项通过；第 3 项明确不通过，因为 QRC 资源仍是本地占位文件。

## 2. 工具链

```text
OS: Windows
Shell: PowerShell
Compiler: GCC 16.2.0
CMake: 4.5.1
Qt: 6.12.1
Protobuf: 36.2
Paho MQTT C: 1.3.15
FFmpeg: 9.1
Mosquitto: 2.1.4
ONNX Runtime: 1.31.1
Python: 3.13.5
CMake preset: windows-ucrt64
Build type: Release
```

依赖安装在项目内：

```text
.deps/msys64
.deps/onnxruntime-win-x64-1.31.1
sim/.venv
```

## 3. 构建操作

```powershell
. .\tools\windows\environment.ps1
cmake --preset windows-ucrt64
cmake --build --preset windows-ucrt64 --parallel 4
ctest --preset windows-ucrt64
```

等价的团队入口：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\build.ps1 -Test
```

结果：

```text
180/180 targets built
RoboMasterClient2025.exe linked
100% tests passed, 0 tests failed out of 34
Total Test time (real) = 39.55 sec
```

提交前复跑结果一致，总耗时 `40.06 sec`。

构建产物：

```text
build/windows-ucrt64/RoboMasterClient2025.exe
```

CTest 证据：

```text
.deps/ctest-20261209.log
.deps/ctest-final-20261209.log
```

## 4. ONNX Runtime 加载修复

首次 CTest 有 21 项以 `0xc000007b` 失败。原因是 Windows 先加载了
`System32` 中的同名 ONNX 占位 DLL，不是业务代码或测试断言失败。

团队构建脚本现在会把官方 SDK 的 `onnxruntime.dll` 强制复制到：

```text
build/windows-ucrt64/onnxruntime.dll
build/windows-ucrt64/tests/onnxruntime.dll
```

复制后全部 34 项测试通过。该修复只影响本地构建目录，不修改上游业务代码。

## 5. 模拟器与客户端冒烟

离线检查：

```text
Source snapshot: checked=426 missing=0 mismatched=0 approved_overrides=1
Simulator Python: 56 passed, 6 skipped
Map geometry Node: 3 passed, 0 failed
```

Python 的 6 项跳过仍是因为部分上游测试直接执行 POSIX `.sh`，原生 Windows
不能提供该入口。Windows 模拟器服务已由后续 HTTP/MQTT 实测覆盖基本启动链。

模拟器实测：

```text
HTTP GET http://127.0.0.1:8000/ -> 200
title=RoboMaster Simulation Server
MQTT endpoint=127.0.0.1:3333
GameStatus received
payload decoded as protobuf
current_round=1
total_rounds=3
current_stage=0
stage_countdown_sec=300
```

客户端无界面冒烟：

```text
QT_QPA_PLATFORM=offscreen
进程运行 8 秒且保持响应
Broker 未启动时按预期输出 MQTT 连接失败和 5 秒重连计划
```

随后同时启动模拟器和客户端，实测：

```text
MqttManager: Connected successfully
MqttManager: Subscribed to "GameStatus"
MqttManager: Subscribed to "RobotDynamicStatus"
MqttManager: Subscribed to "RobotModuleStatus"
MqttManager: Subscribed to "CustomByteBlock"
onMqttBootstrapCompleted success= true
GameStatus parsed: current_stage=0 countdown=300 paused=0
Simulator received CustomControl: protobuf envelope 12 bytes, payload 10 bytes
```

证据：

```text
build/windows-ucrt64/tmp/runtime_20261209-012522/runtime.log
build/windows-ucrt64/tmp/log/20261209-012525_mqtt_rx.log
build/windows-ucrt64/tmp/log/mqtt_full_20261209_012524.jsonl
```

这证明客户端能连接本地模拟器、订阅比赛状态、解析 GameStatus，并把
CustomControl 发布回 Broker。它仍不能替代真实显示器、QML、字体、视频、
75 Hz 限频、断链归零和机器人执行结果检查。

## 6. 资源边界

`resources.qrc` 当前引用 299 个唯一路径。完整上游 `resources/` 约：

```text
716 files
568 MiB
```

由于 GitHub Raw/API 持续超时，当前 299 个路径由占位图片、SVG、QSS、
静音 WAV 和结果动画组成。它们只用于链接和运行测试。

资源脚本现在区分：

```text
absent    -> 文件不存在
untrusted -> 文件存在，但没有可信下载哈希
```

当前 dry-run：

```text
mode=qrc files=299 size=unknown qrc_refs=299 absent=0 untrusted=299
```

网络恢复后执行：

```powershell
python .\team\scripts\fetch_resources.py
python .\team\scripts\fetch_resources.py --dry-run
cmake --preset windows-ucrt64 -DRM_VALIDATE_ASSETS=ON
cmake --build --preset windows-ucrt64 --parallel 4
ctest --preset windows-ucrt64
```

成功后 dry-run 应为：

```text
absent=0 untrusted=0
```

## 7. 当前判定

```text
Gate A 源码来源：PASS
Gate B Release 构建：PASS
Gate C CTest：PASS
Gate D 模拟器基本运行：PASS
Gate E 真实 QRC 素材：BLOCKED BY NETWORK
Gate F 客户端与模拟器 MQTT/控制收发：PASS
Gate G 真实赛事 MQTT：NOT RUN
Gate H 真实 UDP 图传：NOT RUN
Gate I HIL/实车：NOT RUN
```

## 8. 回滚

代码回滚到阶段标签：

```powershell
git switch --detach team-step-01h-baseline-done-20261208
```

本地依赖、构建目录、模拟器环境和占位资源均在 Git 排除范围，不会被阶段
提交包含。清理时也只删除这些生成目录，不碰 `04_Custom_Terminal_KB`。

## 9. 下一步

1. 换用可访问 GitHub 的网络或镜像补齐真实 QRC 资源；
2. 启动真实资源客户端，逐页截图检查文字、图片、字体和缩放；
3. 验证状态页显示、75 Hz 限频、60/300 字节边界、断链归零和重连；
4. 进入第三阶段 `03-local-link`，补 UDP 视频和故障注入。
