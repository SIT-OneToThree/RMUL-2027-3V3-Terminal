# Upstream Provenance

## Source

```text
Repository: https://github.com/Yang9008-max/27RM_Terminal
Commit: 9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1
Commit date: 2026-11-26T19:11:19+08:00
License: MIT
```

上游贡献者记录包含 `ClearWei`，README、素材清单、测试和目录结构与
`ClearWei/RM26_Client` 存在直接血缘。本队保留 MIT 和上游声明。

## Snapshot Mode

固定并校验的上游非 `resources/` 文件：

```text
426 files
16492533 bytes
```

`resources/` 的完整上游目录包含：

```text
716 files
about 568 MiB
```

当前网络无法稳定访问 GitHub Raw/API，所以本地只为 `resources.qrc` 的
299 个编译引用生成了占位文件。网络恢复后运行：

```powershell
python .\team\scripts\fetch_resources.py
python .\team\scripts\fetch_resources.py --dry-run
```

脚本会覆盖没有可信下载哈希的现有文件。真实素材补齐前，构建通过只说明
代码和测试链通过，不说明界面素材已经正确。

## Git Baseline

```text
Branch: rmul2027/develop
Commit: 2ff9aa0
Tag: team-upstream-9c7aca8-20261208
Remote upstream:
https://github.com/Yang9008-max/27RM_Terminal.git
```

## Modification Rule

1. 本队改动不隐藏上游来源。
2. 上游 `.gitignore` 会忽略 `AGENTS.md`，本生产快照使用
   `git add -f AGENTS.md` 保留工作路径和开发约定。
   该文件的本队覆盖记录在 `team/upstream-overrides.json`。
3. 生产修复以独立提交保存在 `rmul2027/develop`。
4. 重大阶段完成后添加标签，例如 `team-step-01-*`。
5. 不在分享包中重新授权官方 PDF、RoboMaster 商标或未确认现场素材。
6. 上游升级时先拉取并比较 `docs/development/rmul2027-transport.md` 和 schema。
