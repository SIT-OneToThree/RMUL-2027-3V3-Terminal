# 2027 官方 Proto

`robomaster_2027.proto` 根据以下官方文件第 53 至 75 页的消息定义整理：

```text
RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0
发布日期：2026-10-29
官方附件长度：3435583 bytes
官方附件 MD5：1ce2ec4322d6eb989122f6b651ef96a1
```

整理规则：

- 保留官方消息名、字段名和字段编号；
- 保留官方 `optional`、`repeated` 和 `[packed = true]`；
- 增加包名 `robomaster.v2027`，不改变 wire format；
- MQTT topic 使用不带包名的消息名，例如 `GameStatus`；
- 不从 2026 协议补入 2027 已删除字段。

官方 PDF 位于：

```text
D:\Users\Desktop\rm\01_赛事规则与资料\RoboMaster_2027_Communication_Protocol_V1.0.0_20261029.pdf
```
