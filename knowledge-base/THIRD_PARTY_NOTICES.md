# Third-Party Notices

审计日期：2026-12-08

本文件记录 `04_Custom_Terminal_KB` 的来源边界。详细分析见
[17_来源授权与复用边界.md](17_来源授权与复用边界.md)。

本文件不替代任何许可证原文，也不构成法律意见。

## RoboMaster Official Materials

### RoboMaster 2027 University Series Communication Protocol V1.0.0

```text
Publisher: RoboMaster / DJI
Release date: 2026-10-29
Local file:
01_赛事规则与资料/RoboMaster_2027_Communication_Protocol_V1.0.0_20261029.pdf
SHA-256:
109a5e2a82afd3f253a5ac15aef7bb5e0aa354c6b41e3a6ceca7fed889e619e1
```

用途：

- 作为 2027 MQTT、Protobuf、UDP 和比赛数据的正式技术依据；
- 用于核对本地 proto 转写和测试 golden。

边界：

- 官方 PDF 未由本项目重新授权；
- 项目许可证不覆盖官方 PDF；
- 官方名称和商标仍归其权利人。

### Derived schema transcription

```text
terminal_skeleton/proto/official/2027/robomaster_2027.proto
```

该文件根据官方 PDF 的消息定义整理。保留官方消息名、字段名和字段编号，增加本地
package。公开分发时不得删除官方来源说明，也不应把它标成完全独立的原创协议。

## Reference Projects

### TongjiSuperPower/sp_vision_25

```text
Repository: https://github.com/TongjiSuperPower/sp_vision_25
Local commit: bd9f5e798fa3c6dd3b483ae6627796afb41c608d
License: MIT
Copyright (c) 2025 TongjiSuperPower
```

使用边界：

- 本项目参考其工程组织和实时链路思想；
- 没有把视觉算法或源码复制进自定义终端核心；
- 未来复制源码时必须保留 MIT 许可和版权声明。

### TongjiSuperPower/sp_middleware

```text
Repository URL recorded locally:
https://github.com/TongjiSuperPower/sp_middleware
Local commit: 5a8915a7c70c580744f4118bc7b13e1f9e75b9a8
```

审计结果：

- 本地快照未找到顶层许可证；
- 部分子目录包含 Apache-2.0 的第三方 SDK 文件；
- GitHub API 审计时返回 404；
- 整体仓库许可证状态未确认。

使用边界：

- 本项目只参考 VT03、裁判系统 UI 和消息结构概念；
- 未直接复制其 packed struct 或 UI 代码；
- 在许可证明确前，不应把其代码并入公开终端项目。

### bismarckkk/RM-UI-Designer

```text
Repository: https://github.com/bismarckkk/RM-UI-Designer
GitHub SPDX at audit time: GPL-3.0
```

使用边界：

- 仅作为机器人端裁判系统 UI 绘制的参考入口；
- 本项目没有复制其源码；
- 如未来复制并分发，需要评估 GPL-3.0 合规。

## Simulation Image Derivation

```text
Source:
auto_aim_sim_2026-11-06/outputs/main_snapshot_04.png

Derived file:
04_Custom_Terminal_KB/operator_ui_demo/mock_camera.png

Operation:
crop of the simulated battlefield region
```

Hashes:

```text
source sha256:
0530c069e49261d24919558fda810f30d13e712d921acba092fa75f631cf4599

derived sha256:
7048ecadb0018a306b9004cfd0a05439d5f9d641ce8ae04a0420ca57dd6d7e1c
```

该素材在界面中明确标注“模拟画面”。发布前必须确认团队对仿真截图的权利，或者替换为权利清晰的测试画面。

## Probe Dependencies

These packages are optional development dependencies and are not vendored into the
C++ core:

| Package | Version | License metadata |
|---|---:|---|
| paho-mqtt | 2.2.0 | EPL-2.0 OR BSD-3-Clause |
| grpcio-tools | 1.86.0 | Apache-2.0 |
| grpcio | 1.86.0 | Apache-2.0 |
| protobuf | 7.36.2 | BSD-3-Clause |
| typing_extensions | 4.16.0 | PSF-2.0 |

`protoc 36.2` is used only as a build/verification tool and is not distributed inside
the knowledge base.

## Trademarks

RoboMaster and related names and marks belong to their respective owners. This
project is an independent engineering implementation and is not endorsed,
certified, or sponsored by RoboMaster or DJI.

## Project Licensing Status

No root project `LICENSE` file currently grants MIT, Apache-2.0, GPL, or any other
outbound license. Do not describe the entire repository as open source until the
rights holder adds explicit license terms and excludes or separately marks the
third-party and official materials above.
