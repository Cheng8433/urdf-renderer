# URDF 模型测试库

用于 `urdfc` 校验与 `urdfr` 渲染验证的公开样例模型。全部模型来自开源项目，
许可证与来源见下文；除标注的路径适配外，模型内容保持原样。

## 目录

```
assets/models/
├── urdf_tutorial/         # ROS 官方教学模型（BSD-3-Clause）
│   ├── urdf/              # 01~07，图元、origin、材质、mesh、传动与关节
│   └── meshes/            # 05/06/07 引用的 DAE 与贴图
├── r2d2/                  # 星战 R2D2：16 link / 15 joint，基本为图元
├── two_joint_robot/       # 二连杆机器人，含带/不带 fixed 关节两个版本
├── kuka_iiwa/             # KUKA LBR iiwa 7 轴机械臂（OBJ + STL）
└── husky/                 # Clearpath Husky 差速底盘（STL）
```

## 模型清单

| 模型 | 规模 | 几何体 | 适合验证 |
|---|---|---|---|
| `urdf_tutorial/urdf/01-myfirst` | 1 link | cylinder | 最小可渲染模型 |
| `02-multipleshapes` | 2 link / 1 joint | box + cylinder | 多几何体与 origin |
| `03-origins` | 2 link / 1 joint | box + cylinder | rpy 旋转与平移 |
| `04-materials` | 3 link / 2 joint | box + cylinder | 材质定义与引用 |
| `05-visual` | 16 link / 15 joint | 图元 + mesh | 复杂层级、mesh 解析 |
| `06-flexible` | 16 link / 15 joint | 图元 + mesh | 柔性关节参数 |
| `07-physics` | 16 link / 15 joint | 图元 + mesh | 惯量、传动、碰撞 |
| `r2d2/r2d2.urdf` | 16 link / 15 joint | box/cylinder/sphere + STL | 多分支结构、continuous 关节 |
| `two_joint_robot/TwoJointRobot_w_fixedJoints` | 7 link / 6 joint | box + cylinder | fixed 关节折叠、单轴多 link |
| `two_joint_robot/TwoJointRobot_wo_fixedJoints` | 4 link / 3 joint | box + cylinder | 无 fixed 关节的对照版本 |
| `kuka_iiwa/model.urdf` | 8 link / 7 joint | 16 个 mesh | 工业机械臂、OBJ/STL 路径解析 |
| `husky/husky.urdf` | 11 link / 14 joint | 图元 + 9 个 mesh | 移动平台、多分支、碰撞几何 |

当前渲染器绘制 box / sphere / cylinder，以及 `<mesh>`（STL/OBJ/DAE，经 Assimp 加载），
`visual` 有贴图时采样贴图、否则使用材质颜色；所有模型均可在 `urdfr` 中直接打开。
`urdf_tutorial` 的 `01`~`06` 附有上游官方截图作为外观参照，见 `assets/reference/`。

## 本地适配

- `urdf_tutorial` 的 `05`、`06`、`07`：`package://urdf_tutorial/meshes/...`
  改为相对路径 `../meshes/...`。解析器支持 `package://` + `--package-root`，
  但 GUI 加载未提供包根，改相对路径后可双击式直接打开。
- `husky/husky.urdf`：xacro 的 `$(optenv HUSKY_IMU_RPY/XYZ ...)` 替换为其默认值
  （`0 -1.5708 3.1416` 与 `0.19 0 0.149`），语义不变。
- `r2d2/r2d2.urdf`：模型在 link 内联定义材质（`white`/`black` 等）。当前解析器
  只注册 robot 级材质，加载时会产生 `URDF1902` 警告并使用默认颜色；校验本身通过，
  保留该文件用于暴露这一兼容性差异。

## 使用

```bash
# 校验
build/mingw-debug/src/cli/urdfc.exe --validate assets/models/kuka_iiwa/model.urdf

# 查看结构
build/mingw-debug/src/cli/urdfc.exe --dump-tree assets/models/r2d2/r2d2.urdf
```

`urdfr` 中通过“打开 URDF...”选择任意 `.urdf` 即可。

## 来源与许可证

| 内容 | 来源 | 许可证 |
|---|---|---|
| `urdf_tutorial/` | https://github.com/ros/urdf_tutorial （`ros2` 分支） | BSD-3-Clause，见 `urdf_tutorial/LICENSE` |
| `r2d2/`、`two_joint_robot/` | https://github.com/bulletphysics/bullet3 （`data/`） | zlib（Bullet 数据目录），见 `bullet3-LICENSE.txt` |
| `kuka_iiwa/` | 同上（`data/kuka_iiwa`） | BSD，Copyright (c) 2015 Robert Krug & Todor Stoyanov，见 `kuka_iiwa/license.txt` |
| `husky/` | 同上（`data/husky`） | BSD，Copyright (c) 2015 Clearpath Robotics，见 `husky/license.txt` |
