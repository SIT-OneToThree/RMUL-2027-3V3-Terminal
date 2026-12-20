# Build and Validation

## 当前结论

Windows Release 构建和 CTest 已通过：

```text
Toolchain: MSYS2 UCRT64 GCC 16.2.0
Preset: windows-ucrt64
Targets: all client, test and serial-probe targets built
CTest: 37/37, 47.44 s
Executable: build/windows-ucrt64/RoboMasterClient2025.exe
Serial probe: build/windows-ucrt64/rm_serial_probe.exe
Probe self-test: PASS (`--self-test`)
Live 2027 transport boundaries: 3/3
UDP HEVC: 902/902 frames assembled, 901 decoded
Video stale overlay: PASS
UI render smoke: devtools build 183/183
```

当前仍不能作为最终交付包，原因是 `resources.qrc` 引用的 299 项中只有
本地占位资源。代码、链接、协议和测试链已验证，真实 UI 素材未验证。

## 重新构建

在项目根目录执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\build.ps1 -Test
```

脚本会：

1. 加载 `.deps/msys64` 中的 UCRT64 工具链；
2. 配置 `windows-ucrt64` Release 构建；
3. 并行编译客户端和测试；
4. 将正确版本的 `onnxruntime.dll` 复制到客户端与测试目录；
5. 执行 CTest。

不要在未加载项目工具链的终端里直接跑裸 `ctest`。Windows 自带的
`C:\Windows\System32\bash.exe` 可能是未安装发行版的 WSL 启动器，会让
`TestLinuxSimDependencyHint` 误报失败。`build.ps1` 会把工程自带 MSYS2
`usr/bin` 放到 PATH，Linux shell 测试因此可复现。

## 资源门

仅检查 QRC 路径：

```powershell
python .\team\scripts\fetch_resources.py --dry-run
```

当前预期输出包含：

```text
mode=qrc files=299 size=unknown qrc_refs=299 absent=0 untrusted=299
```

网络恢复后覆盖占位资源：

```powershell
python .\team\scripts\fetch_resources.py
python .\team\scripts\fetch_resources.py --dry-run
```

成功下载后，脚本在 `.deps/resources-qrc-sha256.json` 记录本地哈希；
后续 dry-run 才不会把文件标为 `untrusted`。

## 验证证据

```text
.deps/ctest-20261209.log
.deps/ctest-final-20261209.log
.deps/ctest-serial-20261210.log
.deps/ctest-hil-ready-20261210.log
.deps/ctest-minimap-20261210.log
.deps/ctest-3v3-defaults-20261216.log
team/integration/02-build/VALIDATION.md
team/integration/03-local-link/VALIDATION.md
team/integration/04-team-ui/VALIDATION.md
team/integration/05-rmul-3v3/VALIDATION.md
team/integration/06-serial/VALIDATION.md
team/integration/07-hil/PLAN.md
team/integration/08-rmul3v3-minimap/VALIDATION.md
team/integration/09-rmul3v3-defaults/VALIDATION.md
```

## 下一步

1. 网络可用时覆盖全部 QRC 占位资源；
2. 使用真实资源启动客户端并截图；
3. 验证真实显示器、最终素材和人工高频输入；
4. 用 USB-TTL 或确认过的图传调试 UART 做物理环回；
5. 验证机器人固件接收 `0x0311` 并回传 `0x0310`；
6. 再做赛事网络 UDP 3334 和实车 HIL。
