# Integration Stages

每个阶段在这里建立独立目录：

```text
team/integration/01-baseline/
team/integration/02-build/
team/integration/03-local-link/
team/integration/04-team-ui/
team/integration/05-rmul-3v3/
team/integration/06-serial/
team/integration/07-hil/
team/integration/08-rmul3v3-minimap/
team/integration/09-rmul3v3-defaults/
```

| 阶段 | 当前状态 | 记录 |
|---|---|---|
| `01-baseline` | PASS | 源码、配置、Python 与 Node 基线 |
| `02-build` | PASS（真实 QRC 素材除外） | Release、37 项 CTest、模拟器与客户端 MQTT 冒烟 |
| `03-local-link` | PASS（核心链路） | MQTT 边界、控制释放、UDP 分片和 HEVC 解码已通；窗口渲染与现场故障注入待做 |
| `04-team-ui` | PASS（渲染与断流安全） | 战术页、指挥页、操作页和视频 STALE 已抓图；最终素材仍待补 |
| `05-rmul-3v3` | PASS（代码与文档） | 活动阵容只保留每方 1/3/7；4/104 仅作协议保留槽 |
| `06-serial` | PASS（软件）/ 待实机 | 0x0310/0x0311 编解码、CRC、流重组、部署后自检和 Qt 串口传输已通过；当前无 COM 口 |
| `07-hil` | PLAN READY / 未执行 | 已有回环、机器人接收、0x0310 回传、超时和压力验收步骤 |
| `08-rmul3v3-minimap` | PASS | 小地图改为 12 m × 8 m，仅保留六个活动机器人 |
| `09-rmul3v3-defaults` | PASS | 主界面默认统计与操作面板只使用 1/3/7 |

阶段文档至少包含：

1. 目标和范围；
2. 上游基线；
3. 实际操作；
4. 修改文件；
5. 测试命令；
6. 实测结果；
7. 未验证边界；
8. 回滚方式。
