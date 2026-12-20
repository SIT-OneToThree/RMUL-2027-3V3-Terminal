# Team Terminal Layer

这是本队基于成熟开源 RoboMaster 2027 客户端建立的 **RMUL 3V3** 终端工程。

```text
Competition: RoboMaster 2027 RMUL 3V3
Active roster: red 1/3/7, blue 101/103/107
Protocol health slots: 4 per team, 4/104 reserved at zero
```

## 上游

```text
Repository: https://github.com/Yang9008-max/27RM_Terminal
Commit: 9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1
License: MIT
Source lineage: ClearWei/RM26_Client (Fudan University EGA)
```

本仓库当前是上游源码快照，不是从零重写的客户端。

完整来源、技术栈和 3V3 边界见
[TECH_STACK_AND_SCOPE.md](TECH_STACK_AND_SCOPE.md)。

## 分支与基线

```text
Branch: rmul2027/develop
Baseline commit: 2ff9aa0
Baseline tag: team-upstream-9c7aca8-20261208
Current stage tag: team-step-09-rmul3v3-defaults-20261216
```

## 当前目录

| 路径 | 所有权 | 用途 |
|---|---|---|
| `src/`、`tests/`、`sim/`、`docs/`、`tools/` | 上游 | 保持上游结构和 Git 历史 |
| `team/` | 本队 | 团队配置、说明、脚本、迁移记录和验收 |
| `resources/` | 上游素材 | 当前只有 QRC 占位资源，不能作为最终 UI/交付素材 |
| `../04_Custom_Terminal_KB/` | 本队知识库 | 接线、图像、UI、许可证和日志，不复制进上游 |

## 已确定的原则

1. 生产客户端以上游为主，不继续把自研骨架扩成主状态机。
2. 所有团队改动先在 `team/` 记录，再以独立提交修改上游模块。
3. 每次重大修改前检查 branch、status、diff，并保存标签。
4. 不覆盖 `LICENSE`、`ASSET_LICENSES.md`、`THIRD_PARTY_NOTICES.md`。
5. 不提交现场 IP、用户配置、日志、抓包、官方 PDF 和未授权素材。
6. 构建前必须确保 `resources/` 存在；正式交付前必须用真实 QRC 素材替换占位资源。
7. 上游与本队修改能分开审阅，避免把大段改动混在一个提交。

日志归属和公开边界见 [LOGS.md](LOGS.md)。

## 当前构建状态

便携 MSYS2 UCRT64 工具链已安装在 `.deps/msys64`，Release 构建和
CTest 已完成：

```text
Build completed
CTest 37/37 passed
Client <-> simulator MQTT: PASS
2027 live transport boundaries: PASS
UDP HEVC: 902/902 frames assembled, 901 decoded, 0 missing slices
Video stale overlay: PASS at 1.5 s without new frames
UI render smoke: tactical map, dashboard and operation page captured
RM 2027 serial 0x0310/0x0311 codec: PASS
QSerialPort 921600 8N1/no-flow transport: PASS (build and probe)
Deployed probe self-test: PASS
Local 3V3 simulator live run: PASS, six active robots updated for 12 s
RMUL 3V3 minimap: PASS, 12 m x 8 m and six active robots only
RMUL 3V3 active defaults: PASS, no engineer/aerial fallback entries
Physical serial loopback and robot acknowledgement: NOT RUN
```

重新构建和测试：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\build.ps1 -Test
```

默认资源脚本只补 `resources.qrc` 的 299 个编译引用，不下载全部 716 个
演示素材：

```powershell
python .\team\scripts\fetch_resources.py --dry-run
python .\team\scripts\fetch_resources.py
```

当前 299 个 QRC 路径都有文件，但它们是本地占位资源。脚本会把没有可信
下载哈希的现有文件标为 `untrusted`；网络恢复后重新执行即可覆盖。只有
明确需要完整演示视频、音乐和音效包时才执行：

```powershell
python .\team\scripts\fetch_resources.py --all
```

离线源码检查不再依赖 GitHub API：

```powershell
powershell -ExecutionPolicy Bypass -File .\team\scripts\run_offline_checks.ps1
```

阶段结果：

- [Baseline Validation](integration/01-baseline/VALIDATION.md)
- [Build Validation](integration/02-build/VALIDATION.md)
- [Local Link Validation](integration/03-local-link/VALIDATION.md)
- [Team UI and Video Safety](integration/04-team-ui/VALIDATION.md)
- [RMUL 3V3 Scope](integration/05-rmul-3v3/VALIDATION.md)
- [Serial 0x0310/0x0311](integration/06-serial/VALIDATION.md)
- [Serial HIL Readiness Plan](integration/07-hil/PLAN.md)
- [RMUL 3V3 Minimap](integration/08-rmul3v3-minimap/VALIDATION.md)
- [RMUL 3V3 Defaults](integration/09-rmul3v3-defaults/VALIDATION.md)

## 知识库

```text
D:\Users\Desktop\rm\04_Custom_Terminal_KB\README.md
D:\Users\Desktop\rm\04_Custom_Terminal_KB\16_从零上手总指南.md
D:\Users\Desktop\rm\04_Custom_Terminal_KB\18_成熟开源底座选型.md
D:\Users\Desktop\rm\04_Custom_Terminal_KB\23_串口实车联调与HIL.md
```
