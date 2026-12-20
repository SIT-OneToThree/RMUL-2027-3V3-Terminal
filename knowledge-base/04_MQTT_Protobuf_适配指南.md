# MQTT 与 Protobuf 适配指南

## 1. 适配目标

MQTT adapter 只做四件事：

1. 连接、重连和订阅；
2. 保留 topic 与二进制 payload；
3. 按官方 schema 解码；
4. 把结果转换成领域事件或交给命令发布队列。

它不负责更新 UI，不负责计算战术，不负责把 Protobuf 类型泄漏给其他模块。

## 2. schema 管理

推荐目录：

```text
proto/official/2027/
  common.proto
  game_status.proto
  robot_status.proto
  commands.proto
proto/generated/2027/
```

规则：

- 官方文件原样保存，保留来源、版本、日期和 SHA-256。
- 不在官方 schema 内直接改字段。
- 需要兼容补丁时，新建项目自己的 `compat/*.proto`。
- 生成代码不手改，不提交到核心业务目录。
- 编译时固定 `protoc` 与运行时 Protobuf 版本。
- 为每个正式 schema 保存至少一组 golden binary。

## 3. 生成代码

典型生成命令：

```powershell
protoc `
  --proto_path=proto/official/2027 `
  --cpp_out=proto/generated/2027 `
  proto/official/2027/*.proto
```

在 CMake 中应把生成目录设置为 build 产物。若团队使用多语言工具，建议统一由 CMake `protobuf_generate` 或仓库脚本生成，避免每个人本地版本不同。

## 4. Topic Router

Topic 来自正式协议，不在代码中做模糊包含判断。建议显式注册：

```text
TopicRouter
  registerExact("GameStatus", decodeGameStatus)
  registerExact("RobotDynamicStatus", decodeRobotDynamic)
  registerExact("Event", decodeEvent)
```

不要使用以下方式：

- `topic.find("Status")` 分派；
- 根据 payload 长度猜消息类型；
- 解码失败后尝试所有 Protobuf 类型；
- 把未知 topic 当比赛状态处理。

未知 topic 只记元数据，原始 payload 是否保存由日志策略决定。

## 5. QoS 与重连

2027 指令概览给出的最高 QoS 是 1。

建议默认：

| 数据 | QoS | 理由 |
|---|---:|---|
| 高频键鼠/自定义控制 | 协议允许的最低值 | 重发旧输入比丢一帧更危险 |
| 赛事状态同步 | 1 | 需要尽量送达，但仍需状态新鲜度检查 |
| 触发式赛事指令 | 协议规定值 | 必须避免重复执行 |
| 104 字节以上的大包 | 不自行拆分 | 是否分片由 MQTT 和协议决定 |

重连策略：

```text
200 ms -> 400 ms -> 800 ms -> 1.6 s -> 3.2 s -> 5 s
每次乘 0.8 至 1.2 的抖动
连接成功后立即重置
```

重连时要：

- 停止动作命令；
- 重新订阅；
- 请求或等待全量状态；
- 清除旧输入；
- 记录断开时长和原因；
- 不自动重放未确认的触发式赛事指令。

## 6. 解码边界

每次解码检查：

- topic 是否已注册；
- payload 是否非空；
- 是否超过该 topic 的合理最大字节数；
- Protobuf parse 是否成功；
- 必填语义是否满足；
- 枚举和数值范围是否合理；
- 时间戳和序号是否倒退。

Protobuf 的未知字段应保留或忽略，但不能导致崩溃。未知枚举必须进入 `Unknown`，不要默认成“存活”或“比赛中”。

## 7. 领域映射

示例：

```cpp
rmt::GameStatus mapGameStatus(const official::GameStatus& source) {
  rmt::GameStatus target;
  target.round = source.round();
  target.total_rounds = source.total_rounds();
  target.phase = rmt::gamePhaseFromProtocol(source.phase_code());
  target.remaining_seconds = source.remaining_seconds();
  target.paused = source.paused();
  return target;
}
```

示例中的函数名只是架构示意。真实名称必须以正式 schema 为准。

映射层负责：

- 单位统一；
- 红蓝阵营归一；
- 机器人 ID 映射；
- unknown 枚举保护；
- 协议时间与本地时间分离。

## 8. 命令发布

发布命令必须经过策略层：

```text
UserIntent
  -> validate range
  -> check terminal state
  -> check game phase
  -> check source freshness
  -> rate limit
  -> serialize
  -> enqueue
  -> publish
  -> audit result
```

发布队列要有背压策略：

| 情况 | 处理 |
|---|---|
| 高频输入队列满 | 保留最新输入，丢旧输入 |
| 触发式赛事指令队列满 | 拒绝新命令并提示，不合并不同语义 |
| 断线 | 清空未发送动作，触发式命令标记为未发出 |
| 重连 | 不自动重发旧动作 |
| 序列化失败 | 停止该命令，记录完整原因 |

## 9. 控制状态确认

至少区分四种结果：

| 结果 | 含义 |
|---|---|
| Queued | 已进入本地队列 |
| Published | 已交给 MQTT 客户端 |
| Accepted | 服务器或链路已接受 |
| Applied | 机器人状态或同步消息证明生效 |

UI 只能把 `Applied` 显示为成功。没有对应反馈的命令要明确写“不确定”，不能让操作手以为已经执行。

## 10. 测试矩阵

| 测试 | 输入 | 期望 |
|---|---|---|
| 正常解码 | 官方 golden binary | 领域字段完全一致 |
| 空 payload | 0 字节 | 拒绝且不崩溃 |
| 截断 payload | 少 1 字节 | decode 失败并记录 |
| 未知 topic | 未注册字符串 | 忽略或仅记元数据 |
| 未知枚举 | 新枚举值 | 映射为 Unknown |
| 高频重复 | 1000 条/秒 | 限频且 UI 不卡顿 |
| 断线重连 | 拔网线 10 秒 | 状态可见、输入清零、恢复订阅 |
| 乱序消息 | 序号 10 后到 9 | 不覆盖更新状态 |
| schema 升级 | 新增未知字段 | 旧二进制可继续运行 |
| 错误 schema | 不兼容字段 | 启动自检或 decode 测试失败 |
