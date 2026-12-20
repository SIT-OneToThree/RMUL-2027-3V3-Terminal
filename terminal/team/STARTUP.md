# 启动窗口与连接方式

更新日期：2026-12-10

## 1. 首次构建

在工作区打开 PowerShell：

```powershell
cd D:\Users\Desktop\rm\05_RM27_Terminal
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\build.ps1 -Test
```

成功标志：

```text
RoboMasterClient2025.exe
37/37 tests passed
rm_serial_probe.exe
```

## 2. 本地 3V3 仿真

### 窗口 1：仿真控制台

双击：

```text
D:\Users\Desktop\rm\05_RM27_Terminal\start-simulator.cmd
```

会打开一个 PowerShell 控制台并保持运行。看到：

```text
Simulator: http://127.0.0.1:8000 ; local MQTT: 127.0.0.1:3333
```

说明：

- Mosquitto 由脚本隐藏启动，监听 `127.0.0.1:3333`；
- Python 模拟器前台运行；
- 关闭这个控制台会停止模拟器和它启动的 Broker。

浏览器打开：

[http://127.0.0.1:8000/](http://127.0.0.1:8000/)

### 窗口 2：客户端

另开一个窗口并双击：

```text
D:\Users\Desktop\rm\05_RM27_Terminal\start-client.cmd
```

客户端以全屏窗口启动。默认：

```text
MQTT: 127.0.0.1:3333
Robot ID: 1
Video: UDP 3334
```

3V3 身份：

```text
红方：1 / 3 / 7
蓝方：101 / 103 / 107
```

模拟器网页右上角 `OPERATOR` 与客户端 `client_robot_id` 应一致。

## 3. 修改身份

配置文件：

```text
build\windows-ucrt64\config.json
```

字段：

```json
"client_robot_id": 3
```

也可以只在当前 PowerShell 覆盖：

```powershell
$env:RM_CLIENT_ROBOT_ID = "3"
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\windows\start-client.ps1
```

## 4. 真实赛事网络

编辑构建目录的 `config.json`：

```json
"network": {
  "server_ip": "192.168.12.1",
  "server_port": 3333,
  "mqtt_broker": "192.168.12.1",
  "mqtt_port": 3333,
  "client_robot_id": 1,
  "video_port": 3334
},
"video": {
  "stream_url": "udp://0.0.0.0:3334"
}
```

比赛电脑有线网卡：

```text
IP: 192.168.12.2
Mask: 255.255.255.0
```

检查：

```powershell
Test-NetConnection 192.168.12.1 -Port 3333
Get-NetUDPEndpoint -LocalPort 3334
```

## 5. 开发观测版

只在需要本地截图或按键注入时使用：

```powershell
. .\tools\windows\environment.ps1
$env:RM_DEVTOOLS = "1"
$env:RM_DEVTOOLS_PORT = "17711"
.\build\windows-devtools\RoboMasterClient2025.exe
```

也可以使用已经加载工程运行库的脚本：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\start-devtools.ps1
```

观测接口默认监听 `127.0.0.1:17711`，仅限本机调试，正式 Release 不启用。

正式 Release 包不启用这个接口。

## 6. 串口探针

先做部署后自检：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --self-test
```

列出 COM 口：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --list
```

Windows 下建议统一用加载了运行库路径的入口：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 --list
```

监听官方 `0x0310`：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 --listen-ms 30000
```

发送 `0x0311`：

```powershell
$hex = ('55' * 60)
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 `
  --send-hex $hex --repeat 10 --hz 75 --listen-ms 5000
```

要求收到指定命令才返回成功：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\team\scripts\run-serial-probe.ps1 `
  --port COM5 --baud 921600 --listen-ms 10000 --require-cmd 0310
```

完整实车联调步骤见
[07-hil/PLAN.md](integration/07-hil/PLAN.md)。

当前 USB-TTL 必须接在已经确认过的图传调试 UART 上，电平、TX/RX 交叉和 GND 共地要先用
万用表和机器人硬件负责人确认。不要直接接未知排针。

## 7. 正常停止

1. 关闭客户端全屏窗口；
2. 在仿真控制台按 `Ctrl+C`；
3. 等 Python 和 Broker 退出；
4. 确认端口释放：

```powershell
Get-NetTCPConnection -LocalPort 3333,8000 -State Listen
```

## 8. 常见问题

| 现象 | 原因 | 处理 |
|---|---|---|
| `Port 3333 is occupied` | 已有 Broker/模拟器 | 找到占用进程并正常关闭 |
| 客户端全屏进入 | 程序固定全屏启动 | `Alt+F4` 退出 |
| 客户端一直未连接 | Broker 未启动或端口不一致 | 先启动仿真控制台 |
| 网页没有自动打开 | 脚本只启动服务 | 手动打开 `http://127.0.0.1:8000/` |
| `No serial ports found` | 没插 USB-TTL 或驱动缺失 | 检查设备管理器和 COM 驱动 |
| 串口乱码/CRC 错误 | 波特率、线序、电平或协议错误 | 核对 921600、8N1、GND、TX/RX |
