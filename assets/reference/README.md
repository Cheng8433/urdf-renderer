# 渲染参照图

用于人工比对渲染外观的公开参考图。这些是**上游项目官方截图**，仅作「期望效果」的
视觉参照，不是本渲染器的自动化像素基线（不同相机/光照/驱动的画面本就不同）。

## 内容

`urdf_tutorial/` 来自 `ros/urdf_tutorial`（`ros2` 分支）官方仓库的 `images/` 目录：

| 参照图 | 对应模型 |
|---|---|
| `myfirst.png` | `urdf_tutorial/urdf/01-myfirst.urdf` |
| `multipleshapes.png` | `02-multipleshapes.urdf` |
| `origins.png` | `03-origins.urdf` |
| `materials.png` | `04-materials.urdf` |
| `visual.png` | `05-visual.urdf` |
| `flexible.png` | `06-flexible.urdf` |

上游未提供 `07-physics` 的截图，因此不在此列。

## 用法

对照可见：几何体形状与数量、关节位置与朝向、材质颜色、mesh 与贴图的大致外观。
注意官方图由 RViz 渲染，光照与视角与本项目 `urdfr` 不同，属正常差异。

## 来源与许可证

- 来源：<https://github.com/ros/urdf_tutorial>（`ros2` 分支 `images/`）
- 许可证：随仓库 BSD-3-Clause，见 `assets/models/urdf_tutorial/LICENSE`。
- 模型自身的来源与许可证见 `assets/models/README.md`。
