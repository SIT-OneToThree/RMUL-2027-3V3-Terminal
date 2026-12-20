# Stage 01: Upstream Baseline

## 目标

固定成熟开源上游，建立可回退的 Git 基线。

## 基线

```text
Yang9008-max/27RM_Terminal
commit 9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1
license MIT
```

## 已导入

- `src/`
- `tests/`
- `sim/`
- `docs/`
- `tools/`
- `scripts/`
- `cmake/`
- `docker/`
- 根构建和配置文件

## 未导入

- `resources/`，大小约 568 MB。

## 当前状态

- 分支：`rmul2027/develop`
- 基线提交：`2ff9aa0`
- 标签：`team-upstream-9c7aca8-20261208`
- 根 `AGENTS.md` 的工作路径已从原作者目录修正为本工作区生产目录；
  该文件被上游 `.gitignore` 排除，本项目使用显式 `git add -f` 纳入版本管理
- 尚未构建；
- 尚未跑 CTest；
- 尚未连接真实 MQTT；
- 尚未接收真实图传。
