# 串口实车联调与 HIL

更新日期：2026-12-10

这篇只解决一个问题：从“软件里串口帧测试通过”走到“机器人真的收到并能安全回传”。
没有接硬件之前，任何结论都只能写成 `NOT RUN`。

## 1. 先认清两种连接

正式比赛：

```text
终端电脑
  -> 以太网 MQTT CustomControl
  -> 图传发送端固件
  -> UART 0x0311
  -> 机器人

机器人
  -> UART 0x0310
  -> 图传发送端固件
  -> MQTT CustomByteBlock
  -> 终端电脑
```

队内调试：

```text
终端电脑 -> USB-TTL -> 已确认的图传调试 UART -> 机器人
```

比赛时不要给终端自行加无线模块，也不要把未知排针直接接 USB-TTL。

接线总览先看：

![终端接线与网络总览](diagrams/terminal_wiring.png)

## 2. 你需要准备的硬件

- 1 只 `3.3 V` USB-TTL，最好带过流/ESD 保护；
- 杜邦线，至少 `TX/RX/GND`；
- 万用表；
- 可选逻辑分析仪或示波器；
- 架空机器人和可立即操作的急停；
- 已确认的图传调试口定义。

第一次不要直接接机器人控制口。先做单口回环，再做只监听，最后才发控制。

## 3. 电气检查

上电前：

1. 万用表确认 USB-TTL 空闲电平是 `3.3 V`；
2. 确认机器人调试 UART 的 TX 是“机器人发”，RX 是“机器人收”；
3. PC 的 TX 接机器人 RX，PC 的 RX 接机器人 TX；
4. GND 必须共地；
5. 不确定时先只接 GND 和 RX 做监听，不要接 PC TX。

串口参数：

```text
921600 baud
8 data bits
1 stop bit
No parity
No hardware flow control
```

`115200` 是电源管理模块链路，不是这里默认的自定义命令链路。

## 4. 第一步：部署后自检

不接硬件：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --self-test
```

看到：

```text
SELF-TEST PASS
```

否则不要接机器人。先确认跑的是最新 `rm_serial_probe.exe`。

## 5. 第二步：单口回环

把 USB-TTL 的 TX 和 RX 短接，GND 不动。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --send-hex 010203 --repeat 10 --hz 50 `
  --listen-ms 1500 --require-cmd 0311
```

正常输出应类似：

```text
TX cmd=0x0311 bytes=3 data=01 02 03
RX ... cmd=0x0311 seq=0 bytes=3 data=01 02 03
SUMMARY ... tx_frames=10 ... rx_0311=10 ... transport_errors=0
```

退出码为 `0` 才继续。

## 6. 第三步：只监听机器人

只接机器人 TX、GND 到 USB-TTL RX、GND，不接 PC TX：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --listen-ms 10000 --require-cmd 0310
```

你要看到 `cmd=0x0310`。如果全是 CRC 错误：

1. 先确认 921600；
2. 确认不是 5 V 电平；
3. 确认 TX/RX 没有接反；
4. 确认 GND 共地；
5. 确认机器人固件发送的是 `0x0310`，不是旧 `0x0302`。

## 7. 第四步：发送控制并看机器人日志

机器人架空，控制载荷先使用短小的中立值：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --send-hex 00000000000000000000 --repeat 20 --hz 20 `
  --listen-ms 3000 --require-cmd 0310
```

PC 收到 `0x0310` 不等于控制被执行。机器人侧必须同时记录：

- `0x0311` 帧计数；
- CRC/长度错误；
- 最后控制帧时间；
- 控制队列是否溢出；
- 100 ms 超时后是否进入中立；
- 恢复后是否重放旧动作。

## 8. 机器人固件必须做什么

建议用 DMA + IDLE 收字节，在任务里解析。伪代码：

```c
while (uart_read_byte(&b)) {
    frame_parser_push(&parser, b);
    if (parser_frame_ready(&parser)) {
        if (parser.command_id == 0x0311 &&
            parser.data_length <= 60) {
            control_store_latest(parser.data,
                                 parser.data_length,
                                 now_ms());
        }
    }
}
```

控制任务每周期检查：

```c
if (now_ms() - latest_control_ms > 100) {
    apply_neutral_control();
} else {
    apply_latest_control_once();
}
```

解析器必须覆盖：

- SOF `0xA5`；
- `data_length` 小端；
- `seq`；
- CRC8 覆盖前 5 字节；
- `cmd_id` 小端；
- CRC16 覆盖 CRC 前整帧；
- 非法长度后重新找 SOF；
- 半包、粘包和噪声。

## 9. 压力顺序

不要一上来跑 75 Hz。按这个顺序：

1. `10 Hz / 30 s`
2. `50 Hz / 60 s`
3. `75 Hz / 60 s`
4. 运行中拔 UART，100 ms 内必须中立
5. 恢复 UART，不重放旧动作
6. 注入噪声，CRC 丢弃后能恢复
7. 架空连续 2 小时

每一档保存：

- 探针 `SUMMARY`；
- 机器人固件日志；
- 串口/逻辑分析仪抓包；
- 异常时的视频或照片。

## 10. 现场判定

```text
Gate A  self-test: PASS
Gate B  TX/RX loopback: 未执行
Gate C  0x0310 listen: 未执行
Gate D  0x0311 consume: 未执行
Gate E  stress/timeout: 未执行
```

只有 B、C、D、E 都有证据，才能说“能发能收”闭环成立。

完整 HIL 清单：

```text
D:\Users\Desktop\rm\05_RM27_Terminal\team\integration\07-hil\PLAN.md
```
