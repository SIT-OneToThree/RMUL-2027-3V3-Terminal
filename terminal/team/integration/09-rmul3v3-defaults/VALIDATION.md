# RMUL 3V3 Active Defaults Validation

日期：2026-12-16

## 1. 问题

小地图已改为 3V3，但主界面默认统计模型仍包含英雄/工程，操作面板仍保留工程和空中资源分支。
在没有实时数据或默认状态下，这些 7V7 内容可能重新出现。

## 2. 修改

- `RobotStatsTable.qml` 默认数据只保留重装 1、步兵 3、哨兵 7。
- `RobotStatsRow.qml` 默认名称改为重装。
- `LeftBottomPanel.qml` 只映射重装、步兵、哨兵，空中布局固定关闭。
- `TabStatsPanel.qml` 清除残留飞镖文案。
- 三个空闲自动任务暂停，避免空闲日继续产生 token 消耗。

## 3. 验证

```text
CTest: 37/37 passed
Total Test time: 47.44 s
```

证据：

```text
.deps/ctest-3v3-defaults-20261216.log
```

## 4. 当前边界

- 真实串口和机器人 HIL 仍未执行。
- 旧 QML 文件作为上游历史代码保留，但活动身份与默认界面不再触达工程、空中、飞镖内容。
