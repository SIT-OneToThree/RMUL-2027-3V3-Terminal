# 图像解析与 FFmpeg 实现手册

本文只回答一件事：从网口收到第一个 UDP 包，到操作手看到最新图传画面，中间每一步怎么写、怎么测、怎么排错。

![自定义终端数据流](diagrams/terminal_dataflow.png)

## 1. 先看完整链路

```text
机器人相机图传发送端
        |
        | 无线图传
        v
图传接收端 / 赛事引擎链路
        |
        | 操作间有线网络
        v
自定义终端网口
        |
        | UDP :3334
        v
8 字节协议头解析
        |
        v
按帧重组 HEVC 分片
        |
        v
FFmpeg HEVC parser + decoder
        |
        v
最新帧邮箱 LatestFrameMailbox
        |
        v
Qt GPU 纹理 / 画面控件
        |
        v
操作手屏幕
```

官方协议只保证终端收到 UDP 图传码流。它不会替你完成：

- 分片重组；
- H.265 起始码判断；
- 解码；
- 帧格式转换；
- GPU 显示；
- 丢包和延迟统计；
- 画面冻结告警。

这些都要在终端程序里实现。

## 2. 官方协议参数

来自 2027 通信协议 V1.0.0：

| 项目 | 值 |
|---|---|
| UDP 监听端口 | `3334` |
| 分辨率 | 1920 x 1080 |
| 帧率 | 60 Hz |
| 编码 | HEVC/H.265 |
| 重传 | 无 |
| 每包最大长度 | 1400 bytes |
| 协议头长度 | 8 bytes |
| 最大净载荷 | 1392 bytes |

8 字节头全部为大端：

```text
byte 0..1   uint16  frame_id
byte 2..3   uint16  fragment_index
byte 4..7   uint32  frame_bytes
byte 8..N   HEVC payload
```

示例：

```text
包内容：00 2A 00 03 00 01 E0 00 [后面为码流]

frame_id       = 0x002A = 42
fragment_index = 0x0003 = 3
frame_bytes    = 0x0001E000 = 122880
```

`fragment_index` 不应该假设从 0 或 1 开始。重组器应记录任意分片序号，按序号从小到大拼接。是否连续、最后一包是否较小，要在真实抓包中确认。

当前重组器把 `frame_bytes` 解释为“去掉 8 字节头之后的净载荷总字节数”。正式协议正文没有在字段名中再次强调这一点，第一次真实抓包时要核对：如果 `sum(净载荷) != frame_bytes`，而 `sum(净载荷) + 8 * fragment_count == frame_bytes`，说明字段可能包含头部，适配层必须改，不能硬改底层重组器。

## 3. 第一步：先不要写解码器

先确认确实收到数据。解码器会把链路问题伪装成“黑屏”，提前接 FFmpeg 不利于排错。

### 3.1 设置终端网卡

官方协议中的地址：

```text
赛事服务器：192.168.12.1
自定义终端：192.168.12.2
子网掩码通常使用：255.255.255.0
```

Windows 查看网卡：

```powershell
Get-NetIPConfiguration
Get-NetIPAddress -AddressFamily IPv4
```

先用系统网络设置把接赛事网络的网卡设为终端地址。不要同时把同一网段配置到 Wi-Fi 和有线网卡，否则路由可能走错接口。

检查：

```powershell
ping 192.168.12.1
Test-NetConnection 192.168.12.1 -Port 3333
```

注意：

- `ping` 不通不一定代表 MQTT 不通，现场可能禁 ICMP；
- 3333 是 MQTT TCP 端口，不是视频端口；
- 视频是终端监听 UDP 3334，不做 TCP connect。

### 3.2 查看 UDP 3334 是否在监听

在程序还没有监听时，先抓包。

Windows 安装 Wireshark/Npcap 后：

```text
过滤条件：udp.port == 3334
```

如果抓不到包，不要继续改 FFmpeg。先检查：

1. 网卡是否选对；
2. VLAN/IP 是否按现场分配；
3. 视频链路是否已启动；
4. Windows 防火墙是否拦截；
5. 是否正确接入赛事网络；
6. 是否有第二块网卡抢占同网段路由。

### 3.3 用 PowerShell 做最小接收测试

在还没有 C++ 接收程序时，可先打印前几个 datagram：

```powershell
$udp = [System.Net.Sockets.UdpClient]::new(3334)
$remote = [System.Net.IPEndPoint]::new([System.Net.IPAddress]::Any, 0)

for ($i = 0; $i -lt 20; $i++) {
    $data = $udp.Receive([ref]$remote)
    $hex = ($data[0..([Math]::Min(15, $data.Length - 1))] |
        ForEach-Object { $_.ToString("X2") }) -join " "
    "len=$($data.Length) from=$remote head=$hex"
}

$udp.Dispose()
```

期望前 8 字节有意义，后续载荷以 H.265 NAL 数据为主。

如果只收到大量 8 字节左右的小包，检查是否把别的 UDP 服务误认为图传。

更推荐直接使用仓库自带探测器：

```powershell
cd D:\Users\Desktop\rm\04_Custom_Terminal_KB\terminal_skeleton
powershell -ExecutionPolicy Bypass -File .\tools\setup_probe_env.ps1
.\.venv\Scripts\python.exe .\tools\udp_video_probe.py --self-test
.\.venv\Scripts\python.exe .\tools\udp_video_probe.py `
  --duration 30 `
  --save-h265 .\logs\capture.h265
```

输出会给出每秒包数、完整帧数、超时帧、帧号跳变和首帧起始码判断。没有实车网络时先跑 `--self-test`。

## 4. 第二步：把 UDP 包重组成完整帧

仓库已经有：

```text
terminal_skeleton/include/rmt/video_reassembler.hpp
terminal_skeleton/src/video_reassembler.cpp
```

正确调用方式：

```cpp
rmt::VideoReassembler reassembler;

while (running) {
    const auto received_at = std::chrono::steady_clock::now();
    std::array<std::byte, 2048> buffer{};
    const auto packet_size = socket.receive(buffer);

    auto result = reassembler.ingest(
        std::span<const std::byte>(buffer.data(), packet_size),
        received_at);

    if (result.status == rmt::ReassemblyStatus::kFrameComplete &&
        result.frame.has_value()) {
        latest_frame_mailbox.push(std::move(*result.frame));
    }
}
```

### 4.1 为什么要用“帧邮箱”而不是普通队列

比赛画面只关心最新帧。如果解码或 UI 慢了，旧帧继续排队只会让延迟越来越大。

推荐：

```text
reassembly -> size 4 bounded queue -> decoder
decoder -> LatestFrameMailbox capacity 1 -> UI
```

- 解码输入可以保留少量参考帧；
- UI 端只保留最新解码帧；
- UI 来不及显示时丢旧显示帧，不反压 UDP 接收；
- 不得因为 UI 卡顿让网络线程阻塞。

### 4.2 不要做的事

- 不要收到一包就喂 FFmpeg；
- 不要假定一个 UDP 包对应一个完整 H.265 帧；
- 不要只按“最后一包”判断完整；
- 不要无限保存所有不完整帧；
- 不要在丢片后把两个无关帧拼在一起。

## 5. 第三步：判断 H.265 码流封装

把一帧重组后的 payload 保存成：

```text
captured_frame.h265
```

检查开头：

```powershell
Format-Hex -Path .\captured_frame.h265 | Select-Object -First 4
```

常见情况：

| 开头 | 可能含义 |
|---|---|
| `00 00 00 01` | Annex-B 四字节起始码 |
| `00 00 01` | Annex-B 三字节起始码 |
| 其他 | length-prefixed、裸 slice 或需要结合前后帧 |

官方只写“标准 H.265 格式”，没有在协议正文中替你指定每个 UDP payload 的 Annex-B 细节。必须实测。

尝试探测：

```powershell
ffprobe -hide_banner -f hevc .\captured_frame.h265
```

如果一帧单独探测失败，把连续多帧按接收顺序保存为文件再探测。H.265 可能依赖 VPS/SPS/PPS 和参考帧。

## 6. 第四步：建立 FFmpeg 解码器

推荐使用 FFmpeg C API，而不是每帧启动一次 `ffmpeg.exe`。外部进程会带来进程创建、管道缓冲和退出管理问题。

### 6.1 初始化

```cpp
const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_HEVC);
if (!codec) {
    throw std::runtime_error("HEVC decoder not found");
}

AVCodecContext* context = avcodec_alloc_context3(codec);
context->flags |= AV_CODEC_FLAG_LOW_DELAY;
context->flags2 |= AV_CODEC_FLAG2_FAST;
context->thread_count = 1;  // 先确保低延迟，再按实测调整

if (avcodec_open2(context, codec, nullptr) < 0) {
    throw std::runtime_error("failed to open HEVC decoder");
}
```

不同 FFmpeg 版本的硬件解码初始化方式不同。先做软解通链路，再接 D3D11VA/VAAPI/NVDEC。

### 6.2 使用 parser

UDP 帧边界不一定等于 NAL 或 access-unit 边界。稳妥顺序：

```text
完整重组帧 -> AVCodecParserContext -> AVCodecContext
```

示意：

```cpp
AVCodecParserContext* parser = av_parser_init(AV_CODEC_ID_HEVC);

AVPacket* packet = av_packet_alloc();
AVFrame* frame = av_frame_alloc();

std::uint8_t* parse_ptr = frame_bytes.data();
std::size_t remaining = frame_bytes.size();

while (remaining > 0) {
    std::uint8_t* parsed_data = nullptr;
    int parsed_size = av_parser_parse2(
        parser,
        context,
        &parsed_data,
        &parsed_size,
        parse_ptr,
        static_cast<int>(remaining),
        AV_NOPTS_VALUE,
        AV_NOPTS_VALUE,
        0);

    parse_ptr += parsed_size;
    remaining -= static_cast<std::size_t>(parsed_size);

    if (parsed_size > 0) {
        av_new_packet(packet, parsed_size);
        std::memcpy(packet->data, parsed_data, parsed_size);
        avcodec_send_packet(context, packet);
        av_packet_unref(packet);

        while (avcodec_receive_frame(context, frame) == 0) {
            publishLatestFrame(frame);
            av_frame_unref(frame);
        }
    }
}
```

首版使用 `av_new_packet + memcpy` 最不容易踩内存所有权问题。性能稳定后可再做零拷贝，但必须确认 parser 返回缓冲区的生命周期。

### 6.3 发送和接收返回值

```text
send_packet:
  0          成功
  EAGAIN     输出未取完，先 receive
  其他负值   解码错误

receive_frame:
  0          得到一帧
  EAGAIN     需要更多输入
  AVERROR_EOF 已 flush 完
  其他负值   解码错误
```

不要在 `EAGAIN` 时立即重建解码器。先清空输出，再继续送包。

### 6.4 PTS

现有 8 字节头没有绝对时间戳。最小实现：

```text
pts = frame_id 或其他单调递增计数
time_base = 1 / 60
```

这只用于解码和统计，不可当作官方 UTC 时间。日志同时记录本机 `steady_clock` 接收时间。

## 7. 第五步：显示解码帧

### 7.1 先查看像素格式

CPU 软解常见：

```text
NV12
YUV420P
YUV420P10LE
P010LE
```

硬件解码可能返回 GPU 表面，不能直接当普通 CPU 数组访问。

先打印：

```cpp
av_get_pix_fmt_name(static_cast<AVPixelFormat>(frame->format))
```

### 7.2 Qt 显示路径

推荐两条路径：

| 路径 | 适用 |
|---|---|
| CPU YUV/NV12 -> QSGTexture -> GPU | 首版软解、调试方便 |
| D3D11/VAAPI/NVDEC surface -> 平台互操作纹理 | 目标机器硬解压测通过后 |

首版不要同时做“硬解 + 零拷贝 + 多平台”。先把软解画面跑通，再用目标机器测硬解。

### 7.3 UI 只取最新帧

```text
frame_mailbox.store(std::move(frame))
UI timer 16 ms:
  frame = frame_mailbox.takeLatest()
  if frame:
      updateTexture(frame)
```

如果 UI 每秒只刷新 30 次，而输入是 60 帧，就主动丢弃一半显示帧。不要为了“显示所有帧”堆积两秒延迟。

## 8. 第六步：用 FFmpeg 命令行验证文件

保存一段完整 H.265 后：

```powershell
ffprobe -hide_banner -f hevc .\capture.h265
```

低延迟播放：

```powershell
ffplay -hide_banner -fflags nobuffer -flags low_delay `
  -probesize 32 -analyzeduration 0 `
  -f hevc .\capture.h265
```

注意：

- 命令行参数用于判断码流是否正常，不等于最终 Qt C API 参数；
- 文件播放会出现“先探测后播放”，UDP 实时链路应尽量预置 parser；
- 不能因为 `ffplay` 能播就认为 UI 纹理路径正确。

## 9. 第七步：构造本地测试流

没有实车图传时，可以先录一段标准 H.265：

```powershell
ffmpeg -hide_banner -f lavfi `
  -i testsrc2=size=1920x1080:rate=60 `
  -t 10 -c:v libx265 `
  -x265-params "keyint=60:min-keyint=60:scenecut=0:repeat-headers=1:aud=1" `
  -b:v 6M -an -f hevc .\test_pattern.h265
```

本地联调时，发送端需要：

1. 按 access unit 或真实图传帧边界切分；
2. 每帧编号递增；
3. 每片最大 1392 字节；
4. 写 8 字节大端头；
5. 发往 `127.0.0.1:3334`。

不要简单按固定 1392 字节切整个文件后冒充“帧”。这样即使画面能显示，也无法验证缺片和帧边界逻辑。

## 10. 第八步：接入真实图传

联调顺序：

1. 先抓包，确认 UDP 3334 有数据；
2. 统计每帧分片数和总字节；
3. 只做重组，不接解码；
4. 保存连续 60 帧，检查开头；
5. 用 ffprobe 验证码流；
6. 接 FFmpeg 软解；
7. 统计解码耗时；
8. 接 Qt 显示；
9. 测 30 分钟；
10. 再接硬解；
11. 最后做拔网线、弱网和 2 小时测试。

## 11. 必须记录的指标

```text
packets_received
packets_rejected
duplicate_fragments
conflicting_fragments
frames_completed
frames_dropped_timeout
frames_decode_failed
frames_displayed
frames_dropped_late
last_video_age_ms
assembly_ms_p50/p95/p99
decode_ms_p50/p95/p99
ui_present_ms_p50/p95/p99
mailbox_overwrite_count
```

官方 8 字节头没有来源时间戳，因此这些指标只能证明本机从收包到显示的时间，不能直接称为完整 camera-to-eye 延迟。

## 12. 常见画面问题

| 现象 | 优先检查 |
|---|---|
| 完全黑屏 | UDP 是否收到、端口是否监听、防火墙 |
| 有包但无完整帧 | 分片丢失、索引重复、总字节不一致 |
| 有完整帧但 decode fail | 起始码、SPS/PPS、parser 边界 |
| 画面绿屏/花屏 | 缺参考帧、错误拼接、硬解格式 |
| 首帧后卡住 | decode 队列满、UI 主线程阻塞 |
| 越看越延迟 | 使用了无界队列，旧帧未丢 |
| 画面速度异常 | PTS/time_base 错误 |
| 一断网就崩溃 | socket 错误和恢复状态未处理 |
| CPU 100% | 软解 1080p60、忙轮询、每帧颜色转换 |
| 硬解初始化后无画面 | GPU 纹理互操作或格式不支持 |

## 13. 验收标准

首版通过条件：

- 能显示第一个真实解码帧；
- 连续 30 分钟无持续内存增长；
- 1080p60 下显示队列深度保持小常数；
- 丢一个分片只丢对应帧，不阻塞后续帧；
- 断流 300 ms 内 UI 出现警告；
- 恢复后 1 秒内出现新画面；
- 解码失败时有明确错误码；
- 日志能回答问题卡在收包、重组、解码还是显示。
