# Folder Policy

## Upstream Ownership

以下目录默认由上游维护：

```text
src/
tests/
sim/
docs/
resources/
cmake/
tools/
scripts/
docker/
.github/
```

本队修改上游目录时必须满足：

- 先有 `team/` 中的变更说明；
- 修改范围可单独 review；
- 保留原测试；
- 新增针对性测试；
- 提交说明写出原因、验证和剩余风险。

## Team Ownership

```text
team/
  README.md
  PROJECT_MANIFEST.json
  UPSTREAM.md
  FOLDER_POLICY.md
  config/
  integration/
  scripts/
  LOGS.md
```

### `team/config/`

示例配置和字段说明。真实 `config.json` 不提交。

### `team/integration/`

每个适配阶段的计划、差异、测试和回滚说明。

### `team/scripts/`

上游资源补全、快照校验、团队构建入口和诊断脚本。

### `team/LOGS.md`

只保留可公开的阶段摘要。完整每日日志继续放在：

```text
D:\Users\Desktop\rm\04_Custom_Terminal_KB\logs\
```

## Prohibited

不要提交：

- `config.json`；
- 真实队伍账号、密钥和令牌；
- 现场抓包；
- 运行日志；
- 官方 PDF；
- 未登记的图片、音频和视频；
- 编译输出；
- `.venv`；
- SDK 和平台二进制。
