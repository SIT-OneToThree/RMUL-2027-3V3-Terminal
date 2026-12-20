# 界面说明与操作 SOP

本文说明自定义终端界面到底怎么看、每个数字从哪里来、什么时候会变红、断链后怎么处理。

可直接打开原型：

```text
D:\Users\Desktop\rm\04_Custom_Terminal_KB\operator_ui_demo\index.html
```

## 1. 正常界面

![正常状态界面](operator_ui_demo/operator_ui_mockup.png)

界面优先按“比赛状态 -> 视频 -> 机器人战斗状态 -> 链路与安全”排序，不把所有信息做成同等权重。

### 1.1 顶部比赛条

| 区域 | 看什么 | 数据来源 |
|---|---|---|
| 红点 + 比赛阶段 | 当前是准备、倒计时、比赛中还是结算 | `GameStatus.current_stage` |
| `03:57` | 当前阶段剩余时间 | `GameStatus.stage_countdown_sec` |
| `红方 1:0 蓝方` | 局分或比赛得分 | `GameStatus.red_score/blue_score` |
| `协议 2027 V1.0.0` | 当前协议基线 | 配置与启动自检 |
| `系统正常` | 关键链路是否满足操作条件 | StateStore 汇总 |

### 1.2 视频主区域

视频是操作手最主要的注意力区域。不要把高频按钮和密集说明堆在准星中心。

| 标识 | 含义 |
|---|---|
| `FPV · INFANTRY 3` | 当前视频对应的机器人 |
| `模拟画面` | 当前截图使用仿真画面，不是实车图传 |
| `1080P / 60 FPS / 21 ms` | 输入规格、显示帧率和本机帧龄参考 |
| 中央准星 | 云台方向参考 |
| `TRACK 03` | 演示目标框；真实终端是否显示识别框由视觉模块决定 |
| `11.0 Mbit/s` | 视频码率 |
| `17 ms` | 最新帧在本机链路中的年龄，不是完整 camera-to-eye 延迟 |
| `丢包 0.21%` | 统计窗口内 UDP 或分片丢包率 |

注意：

- `60 FPS` 表示视频输入/显示状态，不代表控制命令能发 60 次。
- 键鼠和 `CustomControl` 的最高频率是 75 Hz。
- 官方 8 字节头没有绝对时间戳，因此本地测不到真正的相机曝光时间到人眼显示的全链路延迟。

### 1.3 右侧机器人状态

#### 装甲血量

```text
287 / 300
```

来源优先级：

1. `RobotDynamicStatus.current_health`
2. `RobotStaticStatus.max_health`
3. `GlobalUnitStatus.robot_health` 作为团队总览

血条本身只能说明剩余血量，不能单独证明装甲面方向。

#### 枪口热量

```text
38 / 230
```

来源：

```text
RobotDynamicStatus.current_heat
RobotStaticStatus.max_heat
RobotStaticStatus.heat_cooldown_rate
```

读法：

- 低于 60%：正常；
- 60% 至 85%：黄色提醒；
- 高于 85%：红色提醒，计算连续射击窗口；
- 超限：机器人可能锁定发射，操作手不能继续假设可以开火。

#### 允许发弹量

```text
168 发
```

来源：

```text
RobotDynamicStatus.remaining_ammo
```

低于队伍配置阈值时显示黄色。发弹量为 0 时不能把“服务器收到开火命令”解释为成功射击。

#### 底盘功率和缓冲能量

来源：

```text
RobotDynamicStatus.current_buffer_energy
RobotStaticStatus.max_buffer_energy
RobotStaticStatus.max_power
```

这些数据用于判断是否还能持续高速运动，不替代电源实测和机器人保护。

#### 模块状态

关注：

- 电源管理；
- RFID；
- 灯条；
- 17mm / 42mm 测速；
- 定位；
- 装甲；
- 图传；
- 电容；
- 主控。

模块值：

```text
0 = 离线
1 = 在线
2 = 因安装不规范被视为离线
```

`2` 不应该显示成普通离线，它通常意味着安装、接插件或检录问题。

### 1.4 底部状态条

底部不是装饰，它是操作许可面板。

| 项 | 正常值 | 异常时怎么做 |
|---|---|---|
| MQTT | 10 至 30 ms 或显示在线 | 检查 IP、端口、client ID、防火墙 |
| 视频 | LIVE | 检查 UDP 3334、丢包和解码队列 |
| 输入源 | 键鼠或自研控制器 | 确认只启用一个来源 |
| 控制频率 | 不超过 75 Hz | 超出时命令必须被本地闸门拒绝 |
| 动作许可 | 允许操作 | 任何红色禁止原因优先于操作手想操作 |

## 2. 断流状态

![视频断流状态](operator_ui_demo/operator_ui_stale.png)

断流时界面必须同时做到：

1. 冻结或压暗最后画面；
2. 用高对比文字显示“视频断流”；
3. 显示最后有效帧年龄；
4. 清零键鼠和控制器输入；
5. 底部动作许可变成“禁止动作”；
6. 记录断流原因和恢复时间。

不正确但常见的实现：

- 黑屏后继续显示旧目标框；
- 视频断了但 MQTT 在线，所以底部仍显示“允许操作”；
- 继续重发最后鼠标移动量；
- 自动把官方选手端输入和自定义输入同时打开。

推荐联锁：

```text
video_age > 250 ms
  -> 禁止依赖视频的动作
  -> 键鼠、扳机、轴值归零
  -> 显示故障原因
```

视频是否必须阻断所有动作，要结合机器人控制模式。不能只用一个布尔值“在线”，要把视频、MQTT、赛事状态和输入源分别判断。

## 3. 演示不同状态

原型支持 URL 参数：

```text
index.html
index.html?state=warning
index.html?state=stale
index.html?state=fault
```

| 状态 | 演示内容 |
|---|---|
| 默认 | 正常比赛 |
| `warning` | 低弹药、高热量 |
| `stale` | 视频断流、输入清零 |
| `fault` | MQTT 与视频同时故障 |

## 4. 启动操作步骤

### 步骤 1：先看底部链路

不是先看视频，也不是先点按钮。

顺序：

```text
MQTT -> 视频 -> 输入源 -> 控制频率 -> 动作许可
```

### 步骤 2：确认身份

检查：

- 终端编号；
- 阵营；
- 当前连接的机器人 ID；
- MQTT Client ID；
- 视频对应机器人。

如果视频是 3 号步兵，而终端身份仍指向重装，先停止操作。

### 步骤 3：确认比赛阶段

准备阶段、自检、倒计时、比赛中和结算阶段允许的操作不同。不要在 `GameStatus` 尚未新鲜时发送动作。

### 步骤 4：确认输入源

键鼠和自研控制器只允许一个来源产生机器人输入。切换来源时：

1. 停止旧来源；
2. 所有轴和按键归零；
3. 确认新来源在线；
4. 等待服务器或状态同步；
5. 看到 Accepted/Applied 后才恢复动作。

### 步骤 5：确认视觉和安全状态

- 视频是否 LIVE；
- 目标框和准星是否来自同一帧；
- 热量是否允许射击；
- 弹药是否足够；
- 是否处于禁止动作状态。

### 步骤 6：开始操作

只操作已经确认的机器人。动作命令经过：

```text
Input -> Policy -> RateLimiter -> MQTT -> Accepted/Applied
```

## 5. 比赛中怎么读

### 每 1 至 2 秒扫一次

```text
顶部剩余时间
底部动作许可
右下视频年龄和丢包
右侧热量与弹药
```

### 开火前

```text
目标有效
视频新鲜
云台/准星一致
热量允许
弹药允许
动作许可为允许
```

### 受击后

- 血量变化不等于通信中断；
- 装甲面需要结合方向和伤害事件；
- 模块离线扣血必须单独提示；
- 战亡或复活同步具有更高优先级。

## 6. 断链和恢复

### MQTT 断线

界面动作：

1. MQTT 变红；
2. 输入源暂停；
3. 动作许可变禁止；
4. 显示重连次数；
5. 不自动重放触发式赛事指令。

恢复后：

1. MQTT 重新在线；
2. 重新订阅全部 topic；
3. 等待一份新鲜状态；
4. 清除旧输入；
5. 动作许可恢复；
6. 记录断线时长。

### 视频断流

恢复后：

1. 收到完整关键帧；
2. 解码成功；
3. 首帧显示；
4. 视频年龄回到阈值内；
5. 再解除动作禁止。

只看到 UDP 有包不能立即解除禁止，要看到可解码的新帧。

## 7. 界面数据绑定

| UI 元素 | 正式 topic | 关键字段 |
|---|---|---|
| 比赛阶段 | `GameStatus` | `current_stage`, `stage_countdown_sec` |
| 红蓝得分 | `GameStatus` | `red_score`, `blue_score` |
| 当前血量 | `RobotDynamicStatus` | `current_health` |
| 最大血量 | `RobotStaticStatus` | `max_health` |
| 热量 | `RobotDynamicStatus` | `current_heat` |
| 最大热量/冷却 | `RobotStaticStatus` | `max_heat`, `heat_cooldown_rate` |
| 弹药 | `RobotDynamicStatus` | `remaining_ammo` |
| 缓冲能量 | `RobotDynamicStatus` | `current_buffer_energy` |
| 模块状态 | `RobotModuleStatus` | 各模块状态字段 |
| 关键事件 | `Event` | `event_id`, `param` |
| 复活状态 | `RobotRespawnStatus` | 进度、金币和可用性 |
| 性能选择反馈 | `RobotPerformanceSelectionSync` | `shooter`, `chassis`, `sentry_control` |
| 视频指标 | 本机 UDP/FFmpeg/Qt | 包率、帧龄、解码耗时 |
| MQTT 状态 | 本机 MQTT adapter | 连接、订阅、消息年龄 |

## 8. 实现结构

```text
MQTT raw -> TopicRouter -> Protobuf -> DomainMapper -> StateStore
UDP raw -> VideoReassembler -> FFmpeg -> FrameMailbox
StateStore + FrameMailbox -> UiSnapshot -> Qt QML / Widgets
Input events -> SafetyPolicy -> CommandSink
```

UI 不直接订阅 MQTT，也不直接操作 FFmpeg。UI 只读取不可变快照。

推荐刷新率：

| 数据 | UI 刷新 |
|---|---:|
| 视频 | 30 或 60 Hz，按显示能力 |
| 机器人动态状态 | 10 至 20 Hz |
| 比赛计时 | 1 至 5 Hz |
| 模块状态 | 1 至 5 Hz |
| MQTT/视频链路状态 | 5 至 10 Hz |

不要每收到一个网络包就重绘整个界面。

## 9. 颜色和告警阈值

默认阈值：

| 状态 | 绿色 | 黄色 | 红色 |
|---|---|---|---|
| MQTT 年龄 | 小于 150 ms | 150 至 300 ms | 大于 300 ms |
| 视频年龄 | 小于 150 ms | 150 至 250 ms | 大于 250 ms |
| 热量 | 小于 60% | 60% 至 85% | 大于 85% |
| 弹药 | 大于 20% | 5% 至 20% | 小于 5% |

阈值必须进入配置，按机器人兵种和比赛策略调整。

## 10. 界面验收

### 功能验收

- 每个数字能指向正式 topic；
- 数据超时后灰显或报警，不永久显示旧值；
- 视频断流后输入清零；
- MQTT 重连后重新订阅；
- 低弹药和高热量有明确颜色；
- 动作禁止原因可读；
- 发布成功与执行成功区分显示。

### 可读性验收

- 1600x900 下关键文字不重叠；
- 1000x760 较小窗口仍能读到状态；
- 强光下主状态不是仅靠细线或暗色区分；
- 视频中心不被高频信息遮挡；
- 操作手能在 5 秒内找到断链原因。

较小窗口布局：

![较小窗口界面](operator_ui_demo/operator_ui_small.png)

窄屏会改为上下布局，视频在上、机器人状态在下，避免主界面横向文字互相挤压。

### 当前原型说明

原型验证布局和信息层级，不连接真实机器人。真实实现必须把示例数据替换为正式 Protobuf 状态、视频指标和输入策略结果。
