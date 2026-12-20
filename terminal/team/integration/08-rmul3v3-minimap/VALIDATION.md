# RMUL 3V3 Minimap Validation

日期：2026-12-10

## 1. 问题

顶部阵容已经是 3V3，但操作页右下小地图仍加载旧 7V7 底图、基地、前哨站和完整机器人槽位。
这会误导操作手，不能继续保留。

## 2. 修改

- `MiniMap.qml` 整体替换为 RMUL 3V3 场地示意。
- 场地比例改为 `12 m × 8 m`。
- 只显示红方 `1/3/7`、蓝方 `101/103/107` 六个标记。
- 移除旧基地、前哨站、飞镖、能量机关、空中单位和 4/5 号步兵内容。
- 保留地图点击、命令标记和大地图缩放接口。
- `GameData::getMiniMapMarkers()` 坐标归一化从 `28 × 15` 改为 `12 × 8`。

## 3. 3V3 场地层

```text
红方补给区
红方高地控制区
中央控制区
蓝方高地控制区
蓝方补给区
```

## 4. 回归

- `TestRmul2027Data`：六台活动机器人坐标归一化到 12 × 8 场地。
- `TestMiniMap3v3`：组件实际渲染，仅存在六个活动机器人标记。
- 完整 CTest：`37/37 passed`，`41.26 s`。

实拍：

```text
D:\Users\Desktop\rm\04_Custom_Terminal_KB\operator_ui_demo\actual_client_3v3_minimap_20261210.png
```

![RMUL 3V3 minimap](D:/Users/Desktop/rm/04_Custom_Terminal_KB/operator_ui_demo/actual_client_3v3_minimap_20261210.png)

## 5. 当前边界

小地图位置数据仍取决于赛事协议是否实际提供机器人坐标。没有实时定位时，地图只显示结构和
已知标记，不伪造机器人位置。
