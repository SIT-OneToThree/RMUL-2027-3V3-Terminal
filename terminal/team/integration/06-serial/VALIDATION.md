# UART 0x0310 / 0x0311 Validation

验证日期：2026-12-10

## 1. 官方依据

资料：

```text
RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0（20261029）.pdf
MD5: 1ce2ec4322d6eb989122f6b651ef96a1
SHA-256: 109a5e2a82afd3f253a5ac15aef7bb5e0aa354c6b41e3a6ceca7fed889e619e1
```

## 2. 物理串口口径

PDF 第 4 页（印刷第 3 页）明确：

```text
8 data bits, 1 stop bit, no parity, no hardware flow control
Power management module <-> robot: 115200
Image transmission transmitter <-> robot: 921600
0x0310 / 0x0311: image-transmission link
```

因此 `0x0310/0x0311` 应走图传链路 UART，默认核对值为：

```text
921600, 8N1, no flow control
```

`115200` 是电源管理模块链路，不是这两个自定义命令的默认速率。

## 3. 帧格式

```text
frame_header(5)
  SOF          1 byte   = 0xA5
  data_length  2 bytes  = little endian, data only
  seq          1 byte
  CRC8         1 byte
cmd_id         2 bytes  = little endian
data           n bytes
frame_tail     2 bytes  = CRC16 over full frame, little endian
```

总长度：

```text
5 + 2 + n + 2 = 9 + n
```

CRC:

- CRC8 polynomial `0x31`, initial `0xFF`, covers first 5 header bytes;
- CRC16 polynomial `0x1021`, initial `0xFFFF`, covers everything before the 2-byte tail;
- both transmitted low byte first.

Golden examples generated and asserted by tests:

```text
0x0311, seq=0, data=01 02 03:
a5 03 00 00 54 11 03 01 02 03 8b 49

0x0310, seq=5, data=10 20:
a5 02 00 05 2a 10 03 10 20 69 a4
```

## 4. 方向、长度和频率

| 方向 | UART cmd | data 上限 | 频率上限 | MQTT 映射 |
|---|---:|---:|---:|---|
| 机器人 -> 终端 | `0x0310` | 300 B | 50 Hz | `CustomByteBlock.data` |
| 终端 -> 机器人 | `0x0311` | 60 B | 75 Hz | `CustomControl.data` |

关键边界：

- `data_length` 不包含 7 字节 frame header/cmd_id，也不包含 2 字节 CRC16；
- MQTT 的 `CustomControl.data` 最大 60 B；
- MQTT 的 `CustomByteBlock.data` 最大 300 B；
- 链路无重传，不能把 MQTT QoS 1 当成机器人已执行；
- 断链必须发送中立控制帧，不能重放旧动作。

## 5. PC 端连接边界

官方 3V3 链路不是“比赛电脑直接打开一个 COM 口”：

```text
PC
  -> Ethernet/MQTT CustomControl
  -> 图传链路
  -> UART 0x0311
  -> robot

robot
  -> UART 0x0310
  -> 图传链路
  -> MQTT CustomByteBlock
  -> PC
```

若比赛电脑直接接 USB-TTL，那属于队内调试链路，必须先确认电气电平、引脚和机器人端调试口，
不能直接照着 921600 去接裁判系统或未知排针。

## 6. 代码实现

新增：

```text
src/network/RmSerialFrame.h/.cpp
src/network/RmSerialTransport.h/.cpp
tools/serial/rm_serial_probe.cpp
tests/unit/test_rm_serial_frame.cpp
```

`RmSerialFrame`：

- little-endian 编解码；
- 0x0310/0x0311 长度限制；
- CRC8/CRC16；
- 官方 golden frame。

`RmSerialStreamDecoder`：

- 处理串口半包和粘包；
- 自动搜索 `0xA5`；
- 丢弃噪声后重新同步；
- 非法长度、CRC8、CRC16 拒绝。

`RmSerialTransport`：

- `QSerialPort` 8N1/no-flow；
- 默认 921600；
- readyRead 流式收帧；
- sequence 仅在帧成功进入 Qt 串口缓冲后自增；
- 串口错误信号。

## 7. 测试结果

```text
TestRmSerialFrame:
  60-byte 0x0311 accepted
  61-byte 0x0311 rejected
  300-byte 0x0310 accepted
  301-byte 0x0310 rejected
  byte-by-byte split frame reassembled
  sticky/noisy frames resynchronized
  CRC8 and CRC16 corruption rejected
  official golden bytes matched

TestRmSerialProbeSelfTest:
  deployed executable golden frames matched
  60/61 and 300/301 byte boundaries matched
  byte-by-byte stream reassembly passed
  noise resynchronization passed
```

## 8. 现场探针

列出串口：

```powershell
.\build\windows-ucrt64\rm_serial_probe.exe --list
```

部署后自检：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --self-test
```

只监听 0x0310：

```powershell
.\build\windows-ucrt64\rm_serial_probe.exe `
  --port COM5 --baud 921600 --listen-ms 30000
```

发送 60-byte 0x0311 并监听：

```powershell
$hex = ('55' * 60)
.\build\windows-ucrt64\rm_serial_probe.exe `
  --port COM5 --baud 921600 `
  --send-hex $hex --repeat 10 --hz 75 --listen-ms 5000
```

自动要求收到指定命令：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 --listen-ms 10000 --require-cmd 0310
```

探针结束会打印 `SUMMARY`，包含 TX/RX 帧数、字节数、实测频率、sequence gap、
重复 sequence 和 transport error。PC 回环可要求 `0311`，机器人回传可要求 `0310`。

## 9. 当前判定

```text
Official frame definition: PASS
CRC implementation: PASS
0x0310/0x0311 codec: PASS
partial/sticky stream handling: PASS
QSerialPort transport implementation: PASS (build)
Deployed probe self-test: PASS
Full CTest with serial codec and probe: PASS (37/37, 41.26 s)
physical COM discovery: NO PORT PRESENT
physical loopback: NOT RUN
real robot receive/ack: NOT RUN
```

软件层已经具备收发能力；物理层是否“保证能发能收”仍必须在真实图传链路、机器人固件和串口
设备上闭环验证。没有实机证据时不能提前写成已通过。
