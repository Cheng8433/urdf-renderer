# urdf-renderer

**URDF（统一机器人描述格式）数据的解析与三维渲染系统设计与实现**

---

## 1. 项目简介

本项目实现一个桌面端 URDF 可视化工具：读取 URDF（XML）文件，解析机器人本体结构（连杆、关节、几何形状、材质、惯性参数、关节限位），计算各连杆在世界坐标系下的位姿（正向运动学），并通过 OpenGL 将机器人三维模型渲染到屏幕上，支持视角旋转、平移、缩放、关节运动、光照与显示开关等交互。

一句话：**把一份 URDF 文本，变成一个能在屏幕上转着看的机器人。**

## 2. 技术栈

| 用途        | 选型                                  | 说明                                                                      |
| ----------- | ------------------------------------- | ------------------------------------------------------------------------- |
| 语言 / 标准 | C++20                                 | MSVC 2022 (v17.4+)                                                        |
| 构建        | CMake ≥ 3.25 + Ninja + CMake Presets | 依赖优先 `find_package`，缺失时 `FetchContent` 拉源码                 |
| 图形接口    | OpenGL 3.3 Core Profile               | 任务书指定 OpenGL 或 open3d                                               |
| 窗口 / 输入 | GLFW 3.4                              |                                                                           |
| OpenGL 加载 | GLAD                                  | 生成 3.3 core 加载器                                                      |
| 数学        | GLM                                   | 提供矩阵/向量**运算**；变换链、坐标约定、法线矩阵、相机由本项目实现 |
| 纹理        | stb_image                             |                                                                           |
| 模型加载    | Assimp 6.0.6                          | 统一解析 STL / OBJ / DAE；仅启用这三个 importer                           |
| GUI         | Dear ImGui（docking 分支）            | 比 Qt 集成成本低，目前先用着                                              |
| 测试        | GoogleTest（gtest + gtest_main）      | 单元测试 + CLI 集成测试（ctest）                                          |
| 平台        | Windows 10/11 x64                     | 开发主力环境                                                              |

注释：
 （1）**不重复造轮子**：4×4 矩阵乘法、向量运算使用 GLM，论文中讲清原理即可，不手搓数值库。

 （2）**依赖获取**：GLM 1.0.3、tinyxml2 11.0.0、spdlog 1.17.0、Assimp 6.0.6、GLFW 3.4、Dear ImGui（docking）、nativefiledialog-extended、GoogleTest 1.15.2 均由 CMake `FetchContent` 首次配置时自动下载并编译；若系统里已有对应 CMake 包（如 `glm::glm`）则优先使用。下载与编译产物默认放在各自的 build 目录（`<build>/_deps/`），因为 MSVC 与 MinGW 的 `.obj/.lib` 互不兼容；若仓库根 `.deps/*-src` 存在，则复用其中的已解压源码、避免重复下载。GLAD 2 没有可链接的发布物，只有 Python 生成器，因此按固定参数（`gl:core=3.3`、`--reproducible`）生成的加载器源码直接入库 `third_party/glad/`；stb_image 单头文件同样入库 `third_party/stb/`。首次配置需要网络，之后可离线增量构建。

## 3. 目录结构

```text
urdf-renderer/
├─ CMakeLists.txt              # 顶层构建脚本
├─ CMakePresets.json           # debug / release 与 mingw-* / msvc-* 预设
├─ README.md                   # 本文件（进版本库）
├─ .gitignore
├─ scripts/                    # 工具链配置脚本（setup-msvc / setup-mingw）
├─ src/
│  ├─ cli/                     # urdfc：无界面校验 / 结构导出入口
│  ├─ log/                     # urdf_log：spdlog 封装
│  ├─ core/                    # URDF 领域模型与解析（不含 GL / ImGui）
│  │  ├─ diagnostic/           # Diagnostic、Severity
│  │  ├─ model/                # RobotModel / Link / Joint / Geometry / Material
│  │  ├─ parser/               # UrdfParser、XML 工具、元素解析
│  │  ├─ validate/             # 树结构、引用、重名校验
│  │  └─ kinematics/           # Transform.h：rpy、齐次变换与正向运动学
│  ├─ io/                      # urdf_io：MeshLoader（Assimp）、ImageLoader（stb）、资源缓存
│  ├─ render/                  # urdf_render：Window、Renderer、着色器与程序化网格
│  ├─ scene/                   # urdf_scene：相机/光照/显示状态、地面高度计算
│  ├─ ui/                      # urdf_ui：Dear ImGui 控制面板与文件对话框
│  ├─ utils/                   # urdf_utils：路径转 UTF-8 等小工具
│  └─ app/                     # urdfr：应用入口、主循环、调试模型
├─ third_party/
│  ├─ CMakeLists.txt           # stb_image 接口目标 + GLFW FetchContent
│  ├─ glad/                    # GLAD 2 生成的 3.3 Core 加载器（随仓库提交）
│  └─ stb/                     # stb_image / stb_image_write 单头文件（随仓库提交）
├─ test/
│  ├─ unit/                    # 单元测试（GoogleTest / ctest）
│  └─ integration/             # CLI 集成测试（启动 urdfc 跑样例库）
├─ assets/
│  ├─ samples/                 # 样例库（good / bad，CLI 集成测试使用）
│  ├─ models/                  # 带纹理/网格的可视化样例（验证渲染用）
│  └─ reference/               # 上游官方截图，作为渲染外观参照
├─ docs/                       # 任务书（本地）+ PLAN.md + 本地归档 _archive/
└─ Agent/                      # 开发规范 / 开发约束（进版本库）
```

## 4. 构建与运行

### 4.1 首次配置（每台机器一次，或 VS 升级后重跑）

两套工具链各有一个配置脚本，都会把本机路径合并写入 `CMakeUserPresets.json`（本机专属，已被 gitignore），按需运行其一或都运行：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\setup-msvc.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\setup-mingw.ps1
```

脚本只负责生成构建预设，**不改变当前终端的环境变量**。每个脚本做三件事：

1. 找到工具链安装位置（可用 `-VsPath` / `-MingwBin` 指定）；
2. 记录编译器路径与所需环境（MSVC 通过 `vcvars64.bat` 抓取 `INCLUDE` / `LIB` / `PATH`，MinGW 只记录 `mingw64\bin`）；
3. 合并写入 `CMakeUserPresets.json`，保留另一套工具链的预设。

### 4.2 选择工具链

两套工具链各有两个预设（生成在 `CMakeUserPresets.json`）：

| 预设                                | 编译器                | 适用                            |
| ----------------------------------- | --------------------- | ------------------------------- |
| `msvc-debug` / `msvc-release`   | VS 2026 的 `cl.exe` | 调试器、PIX、Windows SDK 齐全   |
| `mingw-debug` / `mingw-release` | MSYS2 的 `g++` 15.2 | 开源库多、编译快、不想碰 vcvars |

```powershell
cmake --preset msvc-debug
cmake --build --preset msvc-debug
ctest --test-dir build\msvc-debug --output-on-failure

cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --test-dir build\mingw-debug --output-on-failure
```

预设已把编译器路径与环境变量写进 `CMakeUserPresets.json`，`cmake --preset ...` 直接可用。若想在**当前终端**里直接敲 `cl` / `g++`，请使用工具链自带的方式，本项目不代管终端环境：

- MSVC：运行 `vcvars64.bat`，或从「x64 Native Tools Command Prompt」启动终端；
- MinGW：使用 MSYS2 的 MinGW 终端，或手动把 `mingw64\bin` 加入 `PATH`。

MinGW 不需要 `INCLUDE`/`LIB`（头文件按安装目录相对查找）；MSVC 缺了它们会报 `C1034: iostream: 不包括路径集`，这是两套环境最容易混淆的地方。

运行程序（两个可执行文件共用 `urdf_core` / `urdf_log`；`urdfr` 另依赖 `urdf_render` / `urdf_ui`）：

```powershell
.\build\msvc-debug\src\app\urdfr.exe           # 桌面 GUI（渲染待接入）
.\build\msvc-debug\src\cli\urdfc.exe           # 无界面 CLI（--validate / --dump-tree / --help / --version）
```

### 4.3 VS Code

安装 CMake Tools 与 C/C++ 插件，选择 `msvc-debug` preset 后即可构建、调试，并在 Testing 面板运行单测。

### 4.4 约定

- `CMakePresets.json` 只放可移植配置（Ninja、Debug/Release、`build/<preset>`），可提交、可分享。
- 部署机的编译器路径与 `INCLUDE`/`LIB`/`PATH` 在 `CMakeUserPresets.json`，不提交；换机器或升级工具链后重跑对应脚本即可。
- 想用 PATH 里的其它编译器（如 MinGW），直接用 `debug` / `release` 预设。
- `setup-msvc.ps1` / `setup-mingw.ps1` 找不到工具链时会明确报错并提示 `-VsPath` / `-MingwBin` 用法。

## 5. 文档

| 文档                     | 位置                        | 说明                       |
| ------------------------ | --------------------------- | -------------------------- |
| 项目计划（设计与里程碑） | [docs/PLAN.md](docs/PLAN.md) | 唯一权威计划，随里程碑更新 |
| Agent 过程产出           | `Agent/`                  | Agent项目约束和开发规范    |

## 6. 开发约定

- **分支**：`master` 保持可构建；功能开发走 `feature/<主题>`，合并前通过单测。
- **提交信息**：【项目】【模块】【改动】【原因】【影响】五个层次
- **代码风格**：`clang-format`（LLVM 基础，4 空格缩进）；类型 `PascalCase`、函数与变量 `camelCase`、私有成员尾缀 `_`、常量 `kPascalCase`；代码标识符用英文，注释与文档用中文。
- **单位与坐标系**：长度米、角度弧度、右手系、Z 轴向上；`rpy` 采用 URDF 约定的固定轴 X→Y→Z 旋转（`R = Rz(yaw)·Ry(pitch)·Rx(roll)`）。
- **文档同步**：每个里程碑结束时更新README与 [docs/PLAN.md](docs/PLAN.md) 的里程碑表。

## 7. 里程碑一览

| 里程碑 | 时间                     | 主题                               |
| ------ | ------------------------ | ---------------------------------- |
| M0     | 2026-11-02 — 11-08      | 立项：README、PLAN、仓库与构建规范 |
| M1     | 2026-11-09 — 11-29      | 格式调研、URDF 精读、技术验证 demo |
| M2     | 2026-11-30 — 2027-01-03 | 解析器与数据模型                   |
| M3     | 2027-01-04 — 02-07      | 渲染核心：mesh、光照、FK           |
| —     | 2027-02-08 — 02-21      | 寒假/春节缓冲，论文第 2–3 章初稿  |
| M4     | 2027-02-22 — 03-21      | 交互、UI、错误处理与工程化         |
| M5     | 2027-03-22 — 04-18      | 样例全覆盖、性能优化、缺陷清零     |
| M6     | 2027-04-19 — 05-21      | 论文定稿、答辩准备                 |

## 8. 许可与致谢

- URDF 规范与样例模型来自 ROS / ros-industrial / franka_description 等开源项目，使用时保留各自 LICENSE 与出处。
- 渲染管线参考 [LearnOpenGL](https://learnopengl.com/)；矩阵运算依赖 [GLM](https://github.com/g-truc/glm)。
- 本项目代码许可：MIT。
