# urdf-renderer

**URDF（统一机器人描述格式）数据的解析与三维渲染系统设计与实现**

> 西安电子科技大学 · 计算机科学与技术学院 · 本科毕业设计
> 指导教师：李广鑫 副教授
> 项目周期：2026-11-09 — 2027-05-21
> 当前阶段：**M2 解析器与数据模型**（提前于计划），模型、解析、校验与 CLI 已落地，详见第 3 节

---

## 1. 项目简介

本项目实现一个桌面端 URDF 可视化工具：读取 URDF（XML）文件，解析机器人本体结构（连杆、关节、几何形状、材质、惯性参数、关节限位），计算各连杆在世界坐标系下的位姿（正向运动学），并通过 OpenGL 将机器人三维模型渲染到屏幕上，支持视角旋转、平移、缩放、关节运动、光照与显示开关等交互。

一句话：**把一份 URDF 文本，变成一个能在屏幕上转着看的机器人。**

## 2. 任务书要求 ↔ 本项目落点

任务书见 [docs/4-任务书 -URDF（统一机器人描述格式）数据的解析与渲染系统设计与实现 (1).doc](<docs/4-任务书 -URDF（统一机器人描述格式）数据的解析与渲染系统设计与实现 (1).doc>)。

| # | 任务书条目 | 本项目落点 | 里程碑 | 状态 |
|---|-----------|-----------|--------|------|
| 1 | 总结对比机器人描述格式 | 格式调研报告（URDF / SDF / MJCF / USD） | M1 | 初稿完成（`Agent/2026-11-02-task1-survey`） |
| 2 | 分析 URDF 格式，重点分析 visual 与位姿矩阵 | 数据模型 + 位姿约定文档 | M1–M2 | 初稿完成（`Agent/2026-11-02-task2-analysis` + PLAN 6.3） |
| 3 | 设计解析程序，得到可用数据结构 | `src/core`（model / parser / validate）+ `src/cli` | M2 | 基本完成：模型、解析、校验、CLI 与单元/集成测试已落地 |
| 4 | 位姿矩阵 / 矩阵变换 + OpenGL 渲染 | 正向运动学 + `src/render` | M3 | 未开始 |
| 5 | 旋转、光照、缩放等交互 | 轨道相机 + Blinn-Phong 光照 + ImGui 面板 | M4 | 未开始 |
| 6 | 从简单到复杂的样例全面测试 | `test/` + `assets/samples/` + 测试报告 | M5 | 提前起步：good/bad 样例库与 CLI 集成测试已建立 |
| 7 | 论文撰写 | 第 2–6 章素材随里程碑产出 | M6 | 未开始 |

## 3. 功能清单（规划）

- [x] 解析 `robot / link / joint / visual / collision / inertial / material`
- [x] 支持关节类型 `revolute / continuous / prismatic / fixed`（`floating / planar` 解析但降级处理并告警）
- [x] 父子关系建树、循环引用与悬空引用检测、带行号的错误诊断
- [ ] 位姿链计算：`origin(xyz, rpy)` 组合与正向运动学（FK）
- [ ] mesh 加载：STL（binary/ascii）、OBJ；DAE 由 Assimp 兜底（M1 决策）
- [x] `package://` / `file://` 路径解析与模型搜索根目录配置（解析器侧 + CLI `--package-root`）
- [ ] Blinn-Phong 光照：环境光 + 方向光 + 点光源，参数可调
- [ ] 轨道相机：左键旋转、右键/中键平移、滚轮缩放、双击聚焦
- [ ] 关节滑块实时驱动模型（revolute / prismatic）
- [ ] 显示开关：visual / collision 线框 / 坐标轴 / 地面网格 / 线框模式
- [ ] 缺 mesh、材质缺失、几何非法等情况的降级渲染与提示
- [x] 无界面模式：`--validate` 校验、`--dump-tree` 打印结构、`--package-root` 搜索根目录
- [ ] 截图导出：`--screenshot` 批量截图（测试用，待渲染接入）

## 4. 技术栈（计划，M1 门禁确认）

| 用途 | 选型 | 说明 |
|------|------|------|
| 语言 / 标准 | C++20 | MSVC 2022 (v17.4+) |
| 构建 | CMake ≥ 3.25 + Ninja + CMake Presets | 依赖优先 `find_package`，缺失时 `FetchContent` 拉源码 |
| 图形接口 | OpenGL 3.3 Core Profile | 任务书指定 OpenGL 或 open3d |
| 窗口 / 输入 | GLFW 3.4 | |
| OpenGL 加载 | GLAD | 生成 3.3 core 加载器 |
| 数学 | GLM | 提供矩阵/向量**运算**；变换链、坐标约定、法线矩阵、相机由本项目实现 |
| 纹理 | stb_image | |
| 模型加载 | 自研 STL/OBJ 加载器；Assimp（可选） | DAE/纹理材质兜底 |
| GUI | Dear ImGui（docking 分支） | 比 Qt 集成成本低 |
| 测试 | GoogleTest（gtest + gtest_main） | 单元测试 + CLI 集成测试（ctest） |
| 平台 | Windows 10/11 x64 | 用户主力环境 |

> **刻意自研的部分**（任务书第 4 条的核心）：`rpy → R` 的约定与实现、`T_world = T_parent · T_origin · M(q)` 变换链、法线矩阵、轨道相机矩阵、Blinn-Phong 着色器。
> **不重复造轮子**：4×4 矩阵乘法、向量运算使用 GLM，论文中讲清原理即可，不手搓数值库。
>
> **依赖获取（2026-11-06 起）**：GLM 1.0.3、tinyxml2 11.0.0、spdlog 1.17.0、GoogleTest 1.15.2、GLFW 3.4 全部由 CMake `FetchContent` 在首次配置时自动下载并编译，统一缓存于仓库根 `.deps/`（mingw/msvc 预设共用），无需手动装包；若系统里已有对应 CMake 包（如 `glm::glm`）则优先使用。GLAD 2 没有可链接的发布物，只有 Python 生成器，因此按固定参数（`gl:core=3.3`、`--reproducible`）生成的加载器源码直接入库 `third_party/glad/`，构建不依赖 Python 与网络，重新生成方法见该目录 README。首次配置需要网络，之后可离线增量构建。

## 5. 目录结构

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
│  │  └─ kinematics/           # Transform.h（rpy、齐次变换；FK 待实现）
│  ├─ io/                      # 规划：mesh、纹理加载
│  ├─ render/                  # urdf_render：GLFW/GLAD、Window；Renderer 待实现
│  ├─ ui/                      # 规划：Dear ImGui 面板（当前为占位接口库）
│  └─ app/                     # urdfr：应用入口、主循环与场景状态（实施中）
├─ third_party/
│  └─ glad/                    # GLAD 2 生成的 3.3 Core 加载器（随仓库提交）
├─ test/
│  ├─ unit/                    # 单元测试（GoogleTest / ctest）
│  └─ integration/             # CLI 集成测试（启动 urdfc 跑样例库）
├─ assets/samples/             # 样例库（good / bad，CLI 集成测试使用）
├─ docs/                       # 任务书（本地）+ PLAN.md
└─ Agent/                      # Agent 过程性产出（本地目录）
```

## 6. 构建与运行

前置说明：VS 2026 被"金山毒霸 C 盘搬家"移到了 `E:\IDE Sources\Microsoft Visual Studio 2026`，VS Installer 的实例元数据 junction 断链，`vswhere` / CMake Tools **探测不到 VS 实例**。本仓库不依赖实例发现，而是直接调用 `cl` + Ninja。

### 6.1 首次配置（每台机器一次，或 VS 升级后重跑）

两套工具链各有一个配置脚本，都会把本机路径合并写入 `CMakeUserPresets.json`（本机专属，已被 gitignore），按需运行其一或都运行：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\setup-msvc.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\setup-mingw.ps1
```

脚本只负责生成构建预设，**不改变当前终端的环境变量**。每个脚本做三件事：

1. 找到工具链安装位置（可用 `-VsPath` / `-MingwBin` 指定）；
2. 记录编译器路径与所需环境（MSVC 通过 `vcvars64.bat` 抓取 `INCLUDE` / `LIB` / `PATH`，MinGW 只记录 `mingw64\bin`）；
3. 合并写入 `CMakeUserPresets.json`，保留另一套工具链的预设。

### 6.2 选择工具链

两套工具链各有两个预设（生成在 `CMakeUserPresets.json`）：

| 预设 | 编译器 | 适用 |
|------|--------|------|
| `msvc-debug` / `msvc-release` | VS 2026 的 `cl.exe` | 调试器、PIX、Windows SDK 齐全 |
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

### 6.3 VS Code

安装 CMake Tools 与 C/C++ 插件，选择 `msvc-debug` preset 后即可构建、调试，并在 Testing 面板运行单测。

### 6.4 约定

- `CMakePresets.json` 只放可移植配置（Ninja、Debug/Release、`build/<preset>`），可提交、可分享。
- 本机专属的编译器路径与 `INCLUDE`/`LIB`/`PATH` 在 `CMakeUserPresets.json`，不提交；换机器或升级工具链后重跑对应脚本即可。
- 想用 PATH 里的其它编译器（如 MinGW），直接用 `debug` / `release` 预设。
- `setup-msvc.ps1` / `setup-mingw.ps1` 找不到工具链时会明确报错并提示 `-VsPath` / `-MingwBin` 用法。

## 7. 文档

| 文档 | 位置 | 说明 |
|------|------|------|
| 项目计划（设计与里程碑） | [docs/PLAN.md](docs/PLAN.md) | 唯一权威计划，随里程碑更新 |
| 毕业设计任务书 | `docs/4-任务书 -URDF…….doc` | 学院下发，只读 |
| Agent 过程产出 | `Agent/` | 调研笔记、草稿、日志、临时脚本 |

## 8. 开发约定

- **分支**：`master` 保持可构建；功能开发走 `feature/<主题>`，合并前通过单测。
- **提交信息**：`feat: / fix: / docs: / test: / refactor: / chore:` + 中文简述。
- **代码风格**：`clang-format`（LLVM 基础，4 空格缩进）；类型 `PascalCase`、函数与变量 `camelCase`、私有成员尾缀 `_`、常量 `kPascalCase`；代码标识符用英文，注释与文档用中文。
- **单位与坐标系**：长度米、角度弧度、右手系、Z 轴向上；`rpy` 采用 URDF 约定的固定轴 X→Y→Z 旋转（`R = Rz(yaw)·Ry(pitch)·Rx(roll)`）。
- **文档同步**：每个里程碑结束时更新本文档第 2、3 节的勾选状态与 [docs/PLAN.md](docs/PLAN.md) 的里程碑表。

## 9. 版本库范围说明

`.gitignore` 当前排除了 `/docs` 与 `/Agent`：任务书等学院材料与 Agent 过程产物不进版本库。**`docs/PLAN.md` 作为项目计划被单独放行**（`.gitignore` 使用 `/docs/*` + `!/docs/PLAN.md` 的组合），其余 `docs/` 内容仍保持本地。

## 10. 里程碑一览

| 里程碑 | 时间 | 主题 |
|--------|------|------|
| M0 | 2026-11-02 — 11-08 | 立项：README、PLAN、仓库与构建规范 |
| M1 | 2026-11-09 — 11-29 | 格式调研、URDF 精读、技术验证 demo |
| M2 | 2026-11-30 — 2027-01-03 | 解析器与数据模型 |
| M3 | 2027-01-04 — 02-07 | 渲染核心：mesh、光照、FK |
| — | 2027-02-08 — 02-21 | 寒假/春节缓冲，论文第 2–3 章初稿 |
| M4 | 2027-02-22 — 03-21 | 交互、UI、错误处理与工程化 |
| M5 | 2027-03-22 — 04-18 | 样例全覆盖、性能优化、缺陷清零 |
| M6 | 2027-04-19 — 05-21 | 论文定稿、答辩准备 |

详细任务拆分、验收标准与风险对策见 [docs/PLAN.md](docs/PLAN.md)。

## 11. 许可与致谢

- URDF 规范与样例模型来自 ROS / ros-industrial / franka_description 等开源项目，使用时保留各自 LICENSE 与出处。
- 渲染管线参考 [LearnOpenGL](https://learnopengl.com/)；矩阵运算依赖 [GLM](https://github.com/g-truc/glm)。
- 本项目代码许可：待定（毕业设计归档后确认）。
