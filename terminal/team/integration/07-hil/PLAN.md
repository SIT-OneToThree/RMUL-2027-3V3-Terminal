# Serial HIL Readiness Plan

日期：2026-12-10

状态：`PLAN / NOT RUN`

## 1. 目标

用分层的硬件在环步骤证明以下闭环：

```text
PC 软件
  -> 已确认电平的 UART
  -> 机器人 0x0311 接收
  -> 机器人控制队列
  -> 机器人 0x0310 状态回传
  -> PC 软件 CRC/长度/流解析
```

在此之前，不允许把“单元测试通过”或“串口探针能打开端口”写成“实车收发通过”。

## 2. 两条链路不能混淆

正式 3V3 链路：

```text
Terminal PC
  -> Ethernet/MQTT CustomControl
  -> image-transmission firmware
  -> UART 0x0311
  -> robot

robot
  -> UART 0x0310
  -> image-transmission firmware
  -> MQTT CustomByteBlock
  -> Terminal PC
```

队内调试链路：

```text
Terminal PC
  -> USB-TTL
  -> confirmed image-transmission debug UART
  -> robot
```

调试 USB-TTL 不进入正式比赛拓扑。正式比赛电脑不应自行增加无线模块，也不应把未知排针
直接当 UART。

## 3. 进入 HIL 前必须满足

- [ ] 已确认 UART 电平是 `3.3 V`，不是凭外观猜测的 5 V。
- [ ] 已确认 TX/RX/GND 引脚定义；TX、RX 交叉，GND 共地。
- [ ] 使用隔离或带保护的 USB-TTL，不热插拔未知接线。
- [ ] 机器人架空，驱动轮离地，急停可由第二人操作。
- [ ] 控制载荷使用中立/低速测试值，不直接测试高功率动作。
- [ ] 已确认 `921600, 8N1, no parity, no hardware flow control`。
- [ ] 机器人固件已预留 `0x0311` handler 和 `0x0310` 状态发布入口。

## 4. Gate A：部署后自检

不接串口，先证明当前构建的探针本身正确：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --self-test
```

通过标志：

```text
SELF-TEST PASS
```

覆盖：

- `0x0310/0x0311` 官方 golden frame；
- CRC8/CRC16；
- 60/61 字节发送边界；
- 300/301 字节接收边界；
- 半包流重组；
- 噪声后重新同步。

## 5. Gate B：单口物理回环

把 USB-TTL 的 `TX` 与 `RX` 短接，GND 不接错。用独立供电或确认接口允许回环。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --send-hex 010203 --repeat 10 --hz 50 `
  --listen-ms 1500 --require-cmd 0311
```

通过条件：

- 退出码为 `0`；
- `tx_frames=10`；
- `rx_0311=10`；
- `transport_errors=0`；
- 每帧 `cmd=0x0311`。

这一关证明 USB-TTL、驱动、Qt 串口和线序中的 TX/RX 回环成立，不证明机器人固件。

## 6. Gate C：只监听机器人

先只接机器人 TX 到 USB-TTL RX，保持 PC TX 不接或明确禁用发送：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --listen-ms 10000 --require-cmd 0310
```

通过条件：

- 收到连续 `cmd=0x0310`；
- `transport_errors=0`；
- `rx_0310_hz` 不大于官方 50 Hz；
- 序列号没有异常重复或大量跳变。

如果只有噪声或 CRC 错误，先查波特率、电平、TX/RX、GND 和固件端帧头，不要继续接控制输出。

## 7. Gate D：机器人接收闭环

机器人架空并进入安全测试模式，发送短小的中立测试载荷：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --send-hex 00000000000000000000 --repeat 20 --hz 20 `
  --listen-ms 3000 --require-cmd 0310
```

机器人侧应记录：

- 收到 `0x0311` 的帧数；
- CRC 错误数；
- 长度错误数；
- 最近一次控制帧时间；
- 队列覆盖/丢弃次数；
- 是否把控制载荷应用到执行器。

PC 侧 `rx_0310>0` 只证明状态回传存在；机器人日志才能证明控制帧被消费。

## 8. Gate E：压力与断链

建议按以下顺序递增：

1. `10 Hz`，30 秒；
2. `50 Hz`，60 秒；
3. `75 Hz`，60 秒；
4. 运行中拔掉 UART，确认机器人 100 ms 内进入中立；
5. 恢复 UART，确认不重放旧动作；
6. 注入 1% 随机噪声，确认 CRC 丢弃后能重新同步；
7. 连续运行 2 小时，记录内存、队列溢出和异常复位。

通过条件：

- PC 侧无崩溃、无无限重试、无阻塞 UI；
- 机器人侧控制超时安全；
- `transport_errors` 可解释；
- 无旧帧重放；
- 无未定义长度/越界访问。

## 9. 机器人固件接口契约

机器人侧建议使用 DMA + IDLE 或等价方式收字节，在任务上下文做增量解析，不要在中断里执行
控制逻辑。解析状态机必须支持：

```text
wait SOF 0xA5
  -> read data_length little-endian
  -> read seq, CRC8
  -> read cmd_id little-endian
  -> collect data
  -> verify CRC16 little-endian over the full frame
  -> dispatch only 0x0311
```

`0x0311` 到达后：

1. 校验 `data_length <= 60`；
2. 校验 CRC8 和 CRC16；
3. 把载荷复制到“最新控制帧”槽；
4. 记录 seq、到达时间、长度；
5. 合并重复帧，不阻塞串口任务；
6. 超过 100 ms 没有新控制帧时使用中立动作。

`0x0310` 回传：

1. 只发送不超过 300 字节的状态；
2. 最大 50 Hz；
3. 使用同一个机器人到终端帧格式；
4. sequence 自增并允许 8 位回绕；
5. 不把“状态已发送”写成“控制已执行”。

## 10. MQTT 映射验收

| MQTT | UART | 方向 | 最大长度 | 最大频率 |
|---|---|---:|---:|---:|
| `CustomControl.data` | `0x0311` | 终端 -> 机器人 | 60 B | 75 Hz |
| `CustomByteBlock.data` | `0x0310` | 机器人 -> 终端 | 300 B | 50 Hz |

桥接层应把 UART payload 原样映射到对应 MQTT `data`，不要在中间重复添加帧头、CRC 或
第二套长度字段。

## 11. 现场记录模板

| 项目 | 实测 |
|---|---|
| 日期、操作人 |  |
| 机器人 ID、固件提交 |  |
| USB-TTL 型号、电平 |  |
| 图传调试口定义 |  |
| 波特率/串口参数 |  |
| Gate A self-test |  |
| Gate B loopback |  |
| Gate C listen |  |
| Gate D control consume |  |
| Gate E stress |  |
| 异常日志路径 |  |

## 12. 当前结论

```text
Probe executable self-test: PASS
Software golden frames and stream parsing: PASS
Physical loopback: NOT RUN
Robot firmware 0x0311 consume: NOT RUN
Robot 0x0310 status receive: NOT RUN
MQTT/UART bridge on real image transmission: NOT RUN
```
