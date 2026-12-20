# Baseline Validation

验证日期：2026-12-08

## 通过

```text
Source snapshot:
checked=426 missing=0 mismatched=0 approved_overrides=1

Approved override:
AGENTS.md (local checkout path only)

Example config:
PASS

Simulator Python tests:
56 passed, 6 skipped

Map geometry Node tests:
3 passed, 0 failed
```

Simulator 的 6 项跳过原因：

```text
run_sim.sh 需要 POSIX 进程环境，当前为 Windows
```

## 未运行或未通过

### C++/Qt 构建

未运行。

原因：

- `resources/` 约 568 MB 尚未拉取；
- 当前未确认 Qt 6、Paho、Protobuf、Abseil、FFmpeg SDK 是否完整安装。

### 发布工具测试

尝试运行：

```powershell
python -m unittest discover -s tools\release\tests -p "test_*.py" -v
```

结果：

```text
118 tests
3 failures
10 errors
```

已识别的主要环境原因：

- fake `ffprobe` 测试使用 POSIX shell 脚本，Windows 不能直接执行；
- 当前找不到 `protoc`；
- 全局 Python Protobuf 为 7.36.2，上游运行时契约期望 6.x；
- 个别 Git index / 中文编码测试在 Windows 环境与 Ubuntu CI 行为不同。

这些问题暂不判定为上游逻辑失败，但也不能算通过。下一阶段应在项目专用 Python 环境或 Ubuntu/Docker 中重跑。

## 当前判定

```text
Gate A 源码来源：PASS
Gate B 干净构建：BLOCKED
Gate C 全量测试：PARTIAL
Gate D 本地链路：NOT RUN
```

下一步必须拉取资源并建立 Qt 构建环境。

## 后续状态（2026-12-09）

本页记录的 C++/Qt “未运行”状态已被第二阶段取代：

```text
Release build: PASS, 180/180 targets
CTest: PASS, 34/34
Resource status: QRC placeholder only
```

构建环境、ONNX DLL 修复和当前素材边界见
[02-build/VALIDATION.md](../02-build/VALIDATION.md)。
