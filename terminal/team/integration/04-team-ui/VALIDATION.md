# Team UI and Video Safety

验证日期：2026-12-09

## 1. 目标

本阶段检查真实窗口渲染，而不是只依赖 offscreen 进程存活：

- 战术大地图；
- 战术指挥页；
- 普通操作页；
- 实时测试视频覆盖；
- 视频停流后的可见安全状态。

## 2. 开发观测版

正式 Release 构建不启用 HttpServer。为避免改变比赛包体，单独配置：

```text
Build directory: build/windows-devtools
Configuration: RelWithDebInfo
RM26_ENABLE_DEVTOOLS: ON
Targets: 183/183
```

devhooks 只监听 `127.0.0.1:17711`，截图使用
`QWidget::grab()`，避免 Windows 250% DPI 下系统截屏只得到部分窗口。

```text
GET  /health
POST /actions/key-press
POST /actions/key-release
POST /actions/screenshot
```

## 3. 实测页面

截图保存在知识库：

```text
04_Custom_Terminal_KB/operator_ui_demo/
  actual_client_tactical_20261209.png
  actual_client_dashboard_20261209.png
  actual_client_operation_20261209.png
  actual_client_video_live_20261209.png
  actual_client_video_stale_fixed_20261209.png
```

观察结果：

- 战术大地图、指挥页和操作页均能完整导出；
- 中文没有方框缺字；
- 面板之间没有发现明显相互遮挡；
- 800x800 offscreen 画布产生上下留黑，但完整 UI 内容都在抓图内；
- 测试彩条视频能真正绘制到操作页背景，不是只有解码计数；
- 高亮彩条上部分白色文字对比度不足，真实赛事画面仍需逐场景检查；
- QRC 仍为占位素材，因此不能作为最终美术验收。

## 4. 视频断流修复

初始实测在发送端停止 3 秒后，画面冻结但操作页没有明显 STALE 提示。
原实现只更新设置面板的 `isVideoConnected` 属性，不满足主画面安全可见性。

本次在上游 `VideoBackgroundWidget` 做最小范围修改：

```text
1. 视频开始后启动 250 ms 看门狗；
2. 距最后一帧达到 1500 ms 时显示 STALE；
3. 覆盖层显示帧龄；
4. 新帧到达后自动清除；
5. stopVideo 时清除旧帧龄；
6. 日志输出 RM26_VIDEO_STALE / RM26_VIDEO_STALE_CLEARED。
```

修复后抓图显示：

```text
VIDEO STALE
视频断流 · 帧龄 3719 ms
```

对应单元测试：

```text
TestVideoBackgroundWidget::testVideoStaleOverlayTracksFrameAge
1/1 passed
Full CTest: 34/34 passed, 39.62 sec
```

## 5. 当前判定

```text
UI QWidget/QML 完整抓取：PASS
战术大地图渲染：PASS（占位素材）
战术指挥页渲染：PASS（占位素材）
普通操作页渲染：PASS（占位素材）
测试视频窗口绘制：PASS
视频停流可见提示：PASS
最终美术与字体验收：BLOCKED（真实 QRC 资源）
真实显示器与输入设备：NOT RUN
```

## 6. 修改文件

```text
src/widgets/VideoBackgroundWidget.h
src/widgets/VideoBackgroundWidget.cpp
tests/unit/test_video_background_widget.cpp
team/integration/04-team-ui/VALIDATION.md
team/PROJECT_MANIFEST.json
team/README.md
team/BUILD.md
team/integration/README.md
```

## 7. 剩余风险

- 占位图、QSS、动画和字体不能代表最后交付；
- 测试彩条上的文字对比度不能代表真实图传，但暴露了需要背景压暗的场景；
- 尚未测试 1366x768、1920x1080、2560x1440 和多显示器；
- 尚未人工验证失焦、Alt+Tab、拔键鼠和动作禁止；
- 尚未在真实显示器上确认 250% DPI 的系统截屏和 Qt 实际布局一致。

## 8. 回滚

回滚到本地链路阶段：

```powershell
git switch --detach team-step-03-local-link-20261209
```
