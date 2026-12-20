# RMUL 3V3 Scope

验证日期：2026-12-09

## 1. 范围

本项目面向 RoboMaster 2027 RMUL **3V3**，不是 7V7。

```text
红方活动机器人：1 重装 / 3 步兵 / 7 哨兵
蓝方活动机器人：101 重装 / 103 步兵 / 107 哨兵
每方活动数量：3
比赛时间：300 秒
```

协议 `GlobalUnitStatus.robot_health` 仍保持每方四槽、双方共八槽：

```text
1 / 3 / 4 / 7
101 / 103 / 104 / 107
```

RMUL 3V3 的 `4 / 104` 是保留槽，应保持 0。解析器保留协议兼容，但界面、
身份、战术名单和模拟器操作只使用每方三台活动机器人。

## 2. 开源来源

```text
Upstream: Yang9008-max/27RM_Terminal
Commit: 9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1
License: MIT
Lineage: ClearWei/RM26_Client，复旦大学星云 EGA
```

本工程是上游的团队派生分支，不是从零另写。完整说明：

```text
team/TECH_STACK_AND_SCOPE.md
```

## 3. 技术栈

```text
C++17
CMake 4.5.1 + Ninja
Qt 6.12.1 Widgets/QML/Quick
Paho MQTT C 1.3.15
Protobuf 36.2
FFmpeg 9.1
ONNX Runtime 1.31.1
Mosquitto 2.1.4
MSYS2 UCRT64 GCC 16.2.0
Python 3.13 + FastAPI/Socket.IO 模拟器
```

## 4. 代码收口

本阶段完成的 3V3 收口：

- `GameData` 每方只创建活动机器人 `1/3/7`；
- 配置身份只接受 `1/3/7/101/103/107`；
- 战术分析实时名单和模拟数据只保留三台；
- devhooks 状态只返回三台活动机器人；
- 模拟器 Web 端只显示三台，但后端仍发送八槽协议数据；
- 模拟器地图绘制和拖拽命中也过滤保留槽，不显示 4/104；
- 模拟器 `activeRobotIds` 与 `robotIds` 分离；
- 默认比赛时间和 3V3 模拟为 300 秒；
- 重装术语替换旧“英雄”界面说明；
- 8 槽血量/弹量协议解析保持兼容。

## 5. 验证

```text
TestGameData：PASS
TestRmul2027Data：PASS
TestTacticalAnalyzer：PASS
TestTacticalCommandPage：PASS
TestInputHotkeyPolicy：PASS
TestRmul2027Hud：PASS
TestLocalSettings：PASS
Simulator Python：56 passed, 6 skipped
Map geometry Node：3 passed, 0 failed
Full CTest：34/34 passed, 38.69 sec
```

验证重点：

- `getAllRobots()` 为 6，即双方各三台；
- 2/4/6/102/104/106 不再创建为活动机器人；
- GlobalUnitStatus 八槽仍可解析，保留槽被忽略；
- 战术页每方只显示三台；
- 设置快捷键仍映射到六个 3V3 活动 ID。

## 6. 定时收工

```text
Automation id: robomaster-2
Name: RoboMaster 下午两点收工
Timezone: Asia/Shanghai
Schedule: daily 14:00
Behavior: stop new builds/tests/downloads and finish with saved evidence
```

该任务只阻止新工作和做安全收尾，不强制中断正在写入的构建/文件操作，也不会
自动关机，除非用户在当前线程明确要求。

## 7. 未完成

- 真实 QRC 素材；
- 真实赛事网络和机器人；
- 1366x768/1920x1080/2560x1440 实机验收；
- HIL、架空机器人和 2 小时压力。

## 8. 回滚

```powershell
git switch --detach team-step-04-ui-safety-20261209
```

## 9. 2026-12-10 UI 收口复核

- `TabStatsPanel.qml` 已移除飞镖命中数，改为显示重装、步兵、哨兵阵容。
- `MiniMap.qml` 不再绘制能量机关事件层；协议字段仍保留用于兼容。
- 空中支援事件和状态仍被忽略，`sendAirSupportCommand()` 固定拒绝。
- 工程、空中、飞镖等旧 QML 组件保留为不可达的上游兼容代码；活动身份只有
  `1/3/7/101/103/107`。
- 最终完整 CTest：`37/37 passed`，耗时 `41.26 s`。
- 本地 3V3 仿真实际运行 12 秒：红蓝六台机器人持续移动，血量与朝向更新，
  页面只显示六台活动机器人。
