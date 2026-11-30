# 项目计划：URDF 数据解析与三维渲染系统

| 项 | 内容 |
|----|------|
| 文档版本 | v0.1（立项稿） |
| 日期 | 2026-11-02 |
| 对应任务书 | `docs/4-任务书 -URDF（统一机器人描述格式）数据的解析与渲染系统设计与实现 (1).doc` |
| 项目周期 | 2026-11-09 — 2027-05-21 |
| 权威性 | 本文件是项目唯一的计划与设计基线；README 中的里程碑摘要以本文件为准 |

变更记录：

| 版本 | 日期 | 变更 |
|------|------|------|
| v0.1 | 2026-11-02 | 立项：范围、架构、数据模型、里程碑、风险 |
| v0.2 | 2026-11-10 | 同步实现：core 拆分为 model/parser/validate/diagnostic/kinematics，补齐 mimic、robot 级 material、路径解析与结构化诊断；更正 ADR-003 与依赖管理描述 |

---

## 1. 背景与目标

### 1.1 任务书原文要点

> URDF（Unified Robot Description Format）是一种 XML 格式的文本文件，用来描述机器人本体的结构、几何外形、关节连接方式、惯性参数、关节限位等信息……本毕设的目标是：分析 URDF 文件格式，设计解析程序完成文件解析，针对 URDF 的可视化部分数据部分，使用三维图形接口完成三维渲染。

核心任务（编号沿用任务书）：

1. 查阅资料，总结分析机器人描述格式，对比特点与优劣；
2. 分析 URDF 文件格式：文件组织、连杆刚体、关节，以及 visual / collision / inertial 几何信息，**重点是可视化信息与位姿矩阵**；
3. 设计程序解析 URDF，得到可用的数据结构；
4. 研究位姿矩阵与矩阵变换算法，使用 **OpenGL 或 open3d** 实现三维渲染；
5. 实现旋转、光照、缩放等常用交互；
6. 搜集从简单到复杂的样例进行全面测试；
7. 完成论文撰写。

### 1.2 项目目标（可验收表述）

交付一个 Windows 桌面程序，能够：

1. 在 **3 秒内**解析并显示中等规模 URDF（≤ 200 个 link、≤ 200 个 joint、≤ 50 万三角面）；
2. 正确计算并渲染任意关节构型下各连杆的世界位姿，**渲染结果与理论位姿误差 < 1e-6 m**（数值层面），视觉上与参考图一致；
3. 支持旋转 / 平移 / 缩放 / 关节驱动 / 光照调节 / 显示开关；
4. 对 8 个以上从简单到复杂的样例稳定运行，非法输入给出带行号的错误提示且不崩溃；
5. 形成论文可用的设计文档、测试报告与截图素材。

### 1.3 成功标准

- 任务书 7 条全部有对应产出与证据（代码、报告、截图、测试记录）；
- 核心模块（`core`、`kinematics`）有单元测试，覆盖率目标 ≥ 80%；
- 答辩现场 5 分钟演示脚本可复现，不依赖网络。

---

## 2. 范围

### 2.1 In Scope

- URDF 1.0 规范内元素：`robot`、`link`、`joint`、`visual`、`collision`、`inertial`、`material`、`origin`、`geometry`、`limit`、`axis`、`mimic`；
- 关节类型：`revolute`、`continuous`、`prismatic`、`fixed`；
- 正向运动学（FK）、世界位姿计算；
- mesh 加载（STL/OBJ/DAE，统一用 Assimp）、颜色材质与纹理（纹理为可选增强）；
- OpenGL 实时渲染、轨道相机、Blinn-Phong 光照、关节滑块；
- CLI：结构导出、校验、离屏截图（支撑自动化测试）；
- 样例库与测试报告。

### 2.2 Out of Scope（明确不做，写进论文"局限"）

- 物理仿真、碰撞检测求解（只解析 collision 几何并线框显示，不做碰撞算法）；
- 逆运动学、轨迹规划、控制器；
- SDF / MJCF / USD 等其它格式的运行时支持（仅调研对比）；
- xacro 展开（样例在离线阶段展开为纯 URDF 后入库）；
- 多机器人场景、场景图编辑器、动画时间轴、导出 glTF；
- 移动端 / Web / Linux 发行版（代码保持可移植，但只验收 Windows）。

> 范围外需求一律进 `Agent/backlog.md`，不占用里程碑。

---

## 3. 需求规格

### 3.1 功能需求

| ID | 需求 | 验收方式 |
|----|------|----------|
| FR-01 | 从命令行 / 文件对话框打开 `.urdf`，支持配置 `package://` 搜索根 | 打开 3 个含 `package://` 的样例成功 |
| FR-02 | 解析 `robot@name`，记录源文件路径与包根 | 单测 |
| FR-03 | 解析 link 的 visual / collision（可多个）与 inertial；几何支持 box/sphere/cylinder/mesh，mesh 支持 `scale` | 单测 + 样例对比 |
| FR-04 | 解析 joint 类型、parent/child、origin、axis、limit、mimic | 单测 |
| FR-05 | 构建连杆树并校验：唯一根、每 link 至多一个父关节、无环、parent≠child | 非法样例全部被拦截并给出原因 |
| FR-06 | `rpy → R`、`T = T_parent · T_origin · M(q)` 的正向运动学 | 与解析解对照，误差 < 1e-9 |
| FR-07 | 统一用 Assimp 读取 STL（binary/ascii）/ OBJ / DAE 等 mesh 文件（仅启用所需 importer），io 侧归一化为 `MeshData`；同一 mesh 按路径去重上传 | STL/OBJ/DAE 样例均能渲染，无缺失 |
| FR-08 | 材质：`<color rgba>` 与 robot 级 `<material>` 引用；纹理可选 | 颜色正确，缺少纹理时降级为颜色 |
| FR-09 | 渲染 visual 几何；collision 可切换为半透明/线框；坐标轴、地面网格 | 目视 + 截图 |
| FR-10 | 轨道相机：旋转（左键）、平移（右键/中键）、缩放（滚轮）、双击聚焦、视角重置 | 交互验收清单 |
| FR-11 | 关节滑块驱动 revolute/prismatic，实时更新 FK 与画面；mimic 联动；一键回零 | 与关节值读数一致的画面 |
| FR-12 | 显示开关：visual / collision / 坐标轴 / 网格 / 线框 / 背景色 | 开关逐项生效 |
| FR-13 | 诊断：XML 语法错误带行列号；未知元素/属性告警；缺失 mesh 告警并渲染占位盒 | 非法样例提示可定位 |
| FR-14 | 无界面模式：`--dump-tree`、`--validate`、`--screenshot` | CI 脚本可跑通 |

### 3.2 非功能需求

| ID | 需求 | 目标 |
|----|------|------|
| NFR-01 | 帧率 | Panda 级（≈10 万三角面）≥ 60 fps；PR2 级（≈100 万）≥ 30 fps（目标笔记本独显） |
| NFR-02 | 加载时间 | 中等模型 < 3 s（不含首次纹理上传） |
| NFR-03 | 健壮性 | 任意非法输入不崩溃；语法错误可定位到行，结构错误可定位到元素路径 |
| NFR-04 | 可测试性 | `core` / `kinematics` 不依赖 OpenGL，可 headless 跑单测 |
| NFR-05 | 内存 | 打开 PR2 级模型峰值 < 1 GB |
| NFR-06 | 可维护性 | 模块单向依赖；单文件 ≤ 600 行；公共头文件不泄漏第三方类型 |
| NFR-07 | 可移植性 | 仅依赖跨平台库（GLFW/GLAD/GLM），代码不写死 Win32 API（文件对话框除外） |

---

## 4. 技术选型

### 4.1 候选对比

| 方案 | 优势 | 劣势 | 结论 |
|------|------|------|------|
| **C++20 + OpenGL 3.3 Core** | 任务书直指 OpenGL；变换链、光照、相机全部可控；答辩深度足；性能好 | 样板代码多、构建环境是主要风险；无现成 UI | **主路线** |
| Python + PySide6 + ModernGL | 开发快；UI 现成 | 仍要写 OpenGL 样板；部署需打包 Python；性能一般 | 备选（环境受阻时） |
| Python + open3d | 一天出效果；自带交互 | 光照/材质/拾取定制受限；位姿算法体现弱；只能做"对照实现" | 论文对照实验，可选用 |

### 4.2 决策记录（ADR）

| 编号 | 决策 | 理由 | 状态 |
|------|------|------|------|
| ADR-001 | 主技术栈 C++20 + OpenGL 3.3 Core + GLFW + GLAD + GLM + Dear ImGui | 贴合任务书第 4 条；核心算法与管线可控；性能满足 NFR-01 | **待 M1 门禁确认** |
| ADR-002 | 数学用 GLM，但自研 Origin/Transform 组合、法线矩阵、相机、着色器 | 不重复实现矩阵乘法，同时保留"位姿矩阵与变换"的设计内容 | 已定 |
| ADR-003 | XML 解析用 tinyxml2 11 | 单文件、API 简单；XML 语法错误自带行列号，元素节点也记录 `GetLineNum()`（无需 `TINYXML2_DEBUG`），诊断可同时给出元素路径与行号 | 已定 |
| ADR-004 | mesh 解析统一用 Assimp（裁剪为仅启用 STL/OBJ/DAE importer，关闭导出、工具、测试与样例） | DAE 是样例覆盖的硬需求；单依赖统一覆盖多种格式，避免 STL/OBJ/DAE 三套解析与 tinyobjloader+Assimp 双依赖；归一化（三角化、补法线/UV、单位与坐标轴转换）仍由 io 适配层实现 | 已定（2026-11-30） |
| ADR-005 | UI 用 Dear ImGui + 原生文件对话框 | 集成成本远低于 Qt；毕设不需要复杂界面 | 已定 |
| ADR-006 | 测试用 GoogleTest（gtest + gtest_main）+ 自研截图脚本 | 生态与资料最广、`gtest_discover_tests` 与 ctest 集成成熟；截图脚本复用 `--screenshot` | 已定（2026-11-05 由 Catch2 改定） |

### 4.3 依赖与体积

依赖通过 CMake FetchContent 按固定 tag 拉取，统一缓存在仓库根 `.deps/`（已被忽略，mingw/msvc 预设共用）；GLM、tinyxml2、spdlog、GoogleTest 均走此机制。**依赖缓存与 build 目录放 E: 盘**（系统盘剩余空间紧张）。预估：GLFW/GLM/ImGui/tinyxml2/stb/GoogleTest < 100 MB；Assimp 构建产物 ≈ 300–500 MB。M1 结束时把实际体积写回本节。

---

## 5. 总体架构

### 5.1 分层

```text
┌──────────────────────────────────────────────┐
│ app    应用生命周期 · 参数解析 · 主循环        │
├──────────────────────────────────────────────┤
│ ui     ImGui 面板（关节滑块/光照/显示开关）     │
├──────────────────────────────────────────────┤
│ render OpenGL：Shader/Mesh/Texture/Camera/Light│
├──────────────────────────────────────────────┤
│ core   领域模型 · 解析 · 校验 · 运动学          │
├──────────────────────────────────────────────┤
│ io     mesh 加载 · 纹理 · package:// 解析       │
└──────────────────────────────────────────────┘
        依赖方向：app → ui/render → core ← io
```

`core` 不 include 任何 GL / ImGui 头文件；`render` 只读取 `core` 数据，不反向依赖。

### 5.2 模块职责

| 模块 | 职责 | 关键类型 | 任务书条目 |
|------|------|----------|-----------|
| `core/model` | 领域数据结构 | `RobotModel`、`Link`、`Joint`、`Geometry`、`Material` | 2、3 |
| `core/parser` | XML → 模型 + 诊断；`package://` 路径解析 | `UrdfParser`、`ParseOptions`、`ParseResult` | 3 |
| `core/diagnostic` | 结构化诊断记录 | `Diagnostic`、`Severity` | 2、3 |
| `core/validate` | 树结构、引用、重名等结构合法性检查 | `validate(const RobotModel&, std::vector<Diagnostic>&)` | 2、3 |
| `core/kinematics` | rpy、变换组合、FK、世界矩阵 | `rpy_to_R`、`axis_angle`、`make_T`；FK 待实现 | 2、4 |
| `io` | 三角网格与贴图读取、归一化、按路径缓存 | `ResourceLoader`、`MeshLoader`、`ImageLoader`、`MeshData`、`ImageData` | 4 |
| `render/*` | 着色器、VAO/VBO、相机、光照 | `Renderer`、`Camera`、`Shader` | 4、5 |
| `app/*` | 启动、命令行、场景状态、主循环 | `App`、`Options` | 4、5 |
| `ui/*` | 面板与交互状态 | `UiState`、`drawPanels` | 5 |

### 5.3 渲染数据流

```text
.urdf ──parser──▶ RobotModel ──validate──▶ 树 ──FK(q)──▶ 每 link 世界矩阵
                                                   │
         mesh 文件 ──loader──▶ MeshData ──GPU 上传──▶ VAO（按路径去重）
                                                   ▼
                                 每 visual 一次 draw：uModel × 材质 × 光照
```

关节值改变时只重算 FK（O(n)）并更新 uniform，不重建 GPU 资源。

---

## 6. 数据模型与格式细节

### 6.1 核心结构（与实现一致）

```cpp
namespace urdf_renderer::core {

struct Origin { glm::dvec3 xyz{0.0}; glm::dvec3 rpy{0.0}; };   // 米、弧度
struct Color  { glm::dvec4 rgba{0.2, 0.4, 0.9, 1.0}; };

struct BoxGeometry      { glm::dvec3 size{1.0}; };
struct SphereGeometry   { double radius = 1.0; };
struct CylinderGeometry { double radius = 1.0, length = 1.0; };
struct MeshGeometry {
  std::string filename;                 // 原始写法（package://、file:// 或相对路径）
  std::filesystem::path resolved;       // 解析后的路径；找不到时为空
  glm::dvec3 scale{1.0};
};
struct Geometry {
  std::variant<BoxGeometry, SphereGeometry, CylinderGeometry, MeshGeometry> shape;
};

struct Material  { std::string name; Color color; };
struct Visual    { std::string name; Origin origin; Geometry geometry; Material material; };
struct Collision { std::string name; Origin origin; Geometry geometry; };

struct Inertial { Origin origin; double mass = 0.0; glm::dmat3 inertia{1.0}; };

enum class JointType { Revolute, Continuous, Prismatic, Fixed, Floating, Planar };
struct JointLimits { double lower = 0.0, upper = 0.0, effort = 0.0, velocity = 0.0; };
struct Mimic { std::string joint; double multiplier = 1.0, offset = 0.0; };

struct Joint {
  std::string name;
  JointType type = JointType::Fixed;
  std::string parent_link, child_link;
  Origin origin;
  glm::dvec3 axis{1.0, 0.0, 0.0};       // 解析时已归一化
  std::optional<JointLimits> limit;      // continuous/fixed 可缺省
  std::optional<Mimic> mimic;
};

struct Link {
  std::string name;
  std::optional<Inertial> inertial;
  std::vector<Visual> visuals;
  std::vector<Collision> collisions;
};

struct RobotModel {
  std::string name;
  std::map<std::string, Link> links;
  std::map<std::string, Joint> joints;
  std::map<std::string, Material> materials;    // robot 级 <material> 定义
  std::map<std::string, std::vector<std::string>> child_joint_names;
  std::string root_link;
};

} // namespace urdf_renderer::core
```

> 数值统一用 `double`（满足 FR-06 的 1e-9 量级校验）；只在 GPU 上传边界转 `float`。字段命名 snake_case 以贴合 XML 元素，函数与类型遵循 11.2 节约定。

解析结果：

```cpp
enum class Severity { Info, Warning, Error };

struct Diagnostic {
  Severity severity;
  std::string code;      // 如 "URDF2309"
  std::string element;   // 出错元素路径，如 "robot/link[@name=panda_link0]/visual"
  int line = 0;          // tinyxml2 行号；0 表示无具体位置
  std::string message;   // 中文可读描述
};

struct ParseResult {
  std::optional<RobotModel> robot;   // 有 Error 时为空
  std::vector<Diagnostic> diagnostics;
  bool ok() const;
};
```

> 设计原则：**解析与校验分离**，解析只做"格式正确→对象"，树结构、单位合理性、mesh 存在性归 `validate`；这样单测可分别覆盖，也便于论文分章描述。

### 6.2 URDF 元素覆盖表

| 元素 | 处理 | 备注 |
|------|------|------|
| `robot@name` | 读取 | 空名告警 |
| `link` | 读取 name、visual、collision、inertial | link 名全局唯一 |
| `joint@type` | revolute/continuous/prismatic/fixed | floating/planar：告警并视为 fixed（不驱动） |
| `joint/parent@link`、`child@link` | 引用解析 | 不存在 → Error |
| `origin@xyz/@rpy` | 位姿 | 单位米 / 弧度；缺省为零 |
| `axis@xyz` | 关节轴 | 已归一化；长度 0 → Warning 并回退 (1,0,0) |
| `limit@lower/@upper/@effort/@velocity` | 限位 | continuous/fixed 可缺省；滑块范围用 limit，缺省 ±π（UI 阶段） |
| `mimic@joint/@multiplier/@offset` | 联动 | 已实现；目标关节不存在或成环 → Warning 并断开联动 |
| `geometry/box@size`、`sphere@radius`、`cylinder@radius/@length` | 基本体 | 参数 > 0 校验 |
| `geometry/mesh@filename/@scale` | mesh | 已解析 `package://` / `file://` / 相对路径；文件缺失 → Warning（占位渲染待 M3） |
| `material@name`、`color@rgba`、`texture@filename` | 材质 | robot 级定义 + visual 内联/按名引用；texture 暂不支持（Info） |
| `collision` | 同 geometry | 只显示，不做碰撞计算 |
| `inertial` | 质量、6 个惯量分量 | 仅存储备查，渲染不用 |
| `transmission`、`gazebo` 等扩展 | 跳过 + Info | 论文中说明 |

### 6.3 位姿与变换约定（重点）

- 坐标系：右手系，Z 向上，单位米、弧度；
- URDF `rpy` 是**固定轴 X→Y→Z** 旋转，即 `R = Rz(yaw) · Ry(pitch) · Rx(roll)`（注意不是 ZYX 内旋）；
- 齐次变换：

  ```text
  T = [ R  t ]      T_parent_child = T_origin · M(q)
      [ 0  1 ]
  ```

- 关节运动矩阵：

  ```text
  revolute / continuous : M(q) = Rot(axis, q)
  prismatic             : M(q) = Translate(axis · q)
  fixed                 : M(q) = I
  ```

- 世界位姿（沿树自根向下）：

  ```text
  T_world(root) = I（或用户指定的基座位姿）
  T_world(child) = T_world(parent) · T_joint.origin · M(q)
  ```

- 可视化相对连杆：`T_world(visual) = T_world(link) · T_visual.origin`；
- 法线变换：`N = normalize( (M⁻¹)ᵀ )` 的 3×3 部分（非等比缩放时必须用逆转置）；
- 验证不变量：刚体变换保距——任意两连杆原点距离在关节旋转下不变（用于单测断言）。

### 6.4 路径解析

- `package://<pkg>/<rel>` → 在配置的包根列表中查找含 `package.xml` 的 `<pkg>` 目录，拼成绝对路径；
- `file://` → 去前缀；裸相对路径 → 相对于 URDF 文件所在目录；
- 找不到时：Warning + 渲染 0.1 m 占位立方体，并把期望路径写进 UI 诊断面板；
- 实现位置：`core/parser/XmlUtil.cpp::resolveMeshPath`，包根通过 `ParseOptions::package_roots` 传入。

### 6.5 校验规则

| 规则 | 级别 | 处理 |
|------|------|------|
| 恰好一个根 link | Error | 拒绝加载 |
| 每个非根 link 恰好一个父 joint | Error | 拒绝加载 |
| 无环（DFS 着色） | Error | 拒绝加载 |
| joint parent ≠ child | Error | 拒绝加载 |
| link/joint 重名 | Error | 拒绝加载 |
| 几何参数 ≤ 0、NaN/Inf | Error | 拒绝加载（严格模式，先保证数据可信） |
| mesh 文件不存在 | Warning | 占位立方体（M3 渲染阶段实现） |
| 未知元素/属性 | Info | 忽略（robot/link/joint/visual/collision/inertial/material 层级已实现） |
| mimic 目标不存在或成环 | Warning | 断开联动 |

---

## 7. 渲染与交互设计

### 7.1 渲染管线

1. GLFW 创建 3.3 Core 上下文，4× MSAA，sRGB 帧缓冲（可选）；
2. 每帧：清屏（可配背景色）→ 地面网格/坐标轴 → 按材质分组绘制 visual → collision 线框（可选）→ ImGui；
3. 深度测试开启、背面剔除（mesh 法线方向不可靠时可关闭剔除）；
4. 透明材质：`a < 1` 的物体最后绘制，开启混合、关闭深度写入；
5. 线框模式：`glPolygonMode(GL_LINE)` 或独立线框着色器（网格线框用后者更可控）。

### 7.2 光照

- Blinn-Phong：环境光 + 漫反射 + 半程向量高光；
- 默认一盏方向光（方向可拖拽/滑杆）+ 最多 4 盏点光源（位置、颜色、强度）；
- 世界空间计算光照，`uViewPos`、`uLightDir`、`uAmbient` 等 uniform 由 UI 控制；
- 论文需要：光照模型公式、法线矩阵推导、参数截图对比。

### 7.3 相机

- 轨道相机参数：`target`、`yaw`、`pitch`、`distance`；`pitch ∈ (-89°, 89°)` 防翻转；
- 世界 Z 向上，`lookAt(eye, target, up=(0,0,1))`；
- 左键拖动改 yaw/pitch；右键/中键平移 target（按屏幕像素→世界位移，随 distance 缩放）；滚轮按指数缩放 distance（1.1 倍/格）；
- 双击：对选中 link 的包围盒中心聚焦（射线拾取 AABB，避免逐三角求交）；
- 近远平面随 distance 自适应，避免大模型 Z-fighting。

### 7.4 UI（Dear ImGui）

- 顶部：打开文件、重载、视角预设（前/上/等轴）、截图；
- 左侧：Link 树（点击选中/聚焦）、显示开关；
- 右侧：关节滑块（含限位与单位显示）、mimic 只读、回零；
- 底部：诊断列表（级别/行号/消息，点击定位）；
- 状态栏：FPS、三角面数、draw call、加载耗时。

### 7.5 命令行

```text
urdf-renderer [options] <model.urdf>
  --package-root <dir>        可重复，package:// 搜索根
  --dump-tree                 打印树结构后退出
  --validate                  只校验，退出码 0/1
  --screenshot <out.png>      离屏渲染一帧后退出
  --camera <yaw,pitch,dist>   截图相机
  --size <WxH>                截图分辨率，默认 1280x720
  --no-ui                     隐藏 ImGui
```

---

## 8. 测试与验证

### 8.1 单元测试（GoogleTest）

测试目标通过 `include(GoogleTest)` + `gtest_discover_tests()` 注册进 ctest；测试用例用 `TEST(组, 名)` 组织，浮点比较用 `EXPECT_NEAR`/`EXPECT_DOUBLE_EQ`。

| 用例组 | 覆盖 | 断言示例 |
|--------|------|----------|
| `parser_basic` | 最小 URDF、缺省值、命名空间 | link/joint 数量、字段值 |
| `parser_errors` | 坏 XML、缺 parent、循环、重名 | 返回 Error 且行号正确 |
| `rpy` | 0/90/45°、组合角 | 与手算矩阵逐元素误差 < 1e-12 |
| `fk` | 单关节、两连杆平面臂、prismatic | 末端位置与解析解误差 < 1e-9 |
| `invariant` | 随机 q 下刚体保距 | 距离变化 < 1e-9 |
| `mesh_io` | STL binary/ascii、OBJ、DAE、坏文件 | 顶点/索引数、AABB |
| `package_path` | package://、file://、相对路径 | 解析出的绝对路径存在 |
| `validate` | 各类非法结构 | 诊断代码与级别 |

### 8.2 集成与视觉测试

- `--validate` 跑全部样例，退出码与诊断数量入库；
- 每个样例固定 4 个视角导出 PNG，人工基线比对；关键样例做像素差（容差 2%）作为回归；
- 交互验收清单（M4 结束时逐项打勾）：旋转手感、平移跟随鼠标、缩放范围、双击聚焦、关节滑块、mimic、回零、显示开关 6 项、诊断跳转、窗口缩放不拉伸。

### 8.3 性能基准

记录：加载耗时、首帧时间、三角面数、draw call、平均 FPS（Panda、PR2、100 万面压力模型）；对比优化前后（合批、纹理延迟加载、视锥剔除）。测试机配置与驱动版本一并记录。

### 8.4 样例库

| 级别 | 样例 | 用途 |
|------|------|------|
| S1 | 单 link 三种基本体 | 解析/渲染最小闭环 |
| S2 | 2–6 连杆平面臂、球关节臂 | FK 正确性 |
| S3 | UR5 / Panda（含 mesh、材质） | 真实模型、package:// |
| S4 | PR2 或同等规模（≥100 万面） | 性能压力 |
| S5 | 自造非法/边界：坏 XML、环、缺 mesh、scale 0、NaN | 健壮性 |

> **xacro 注意**：很多公开模型（ur_description、franka_description）只提供 `.xacro`。本项目**不引入 xacro 运行时**，样例在离线阶段展开为纯 `.urdf` 后连同 mesh、LICENSE、来源说明一起入库；无法展开的模型不纳入样例库。

---

## 9. 里程碑计划

### 9.1 时间表

| 里程碑 | 起止 | 主题 | 主要产出 | 验收标准 |
|--------|------|------|----------|----------|
| M0 | 11-02 — 11-08 | 立项 | README、本计划、仓库规范、环境清单 | 文档评审通过；目录与 .gitignore 定稿 |
| M1 | 11-09 — 11-29 | 调研与选型 | 格式对比报告（URDF/SDF/MJCF/USD）、URDF 精读笔记、技术验证 demo（窗口 + 相机 + 三角面 + ImGui）、依赖体积记录 | demo 在目标机稳定 60 fps；依赖一次配置通过；ADR-001/004 转为"已定" |
| M2 | 11-30 — 2027-01-03 | 解析器与数据模型 | `core` 全部、CLI `--dump-tree/--validate`、单测 ≥ 30 例 | 3 个样例结构与预期一致；非法样例全部拦截；覆盖率 ≥ 80% |
| M3 | 01-04 — 02-07 | 渲染核心 | `io/mesh`、`render`、Blinn-Phong、FK 驱动渲染、截图模式 | Panda 正确显示；FK 与解析解一致；截图可复现 |
| — | 02-08 — 02-21 | 寒假缓冲 | 论文第 2–3 章初稿、backlog 清理 | 不引入新功能 |
| M4 | 02-22 — 03-21 | 交互与工程化 | 轨道相机、关节滑块、显示开关、诊断面板、文件对话框 | 交互验收清单 10 项全过 |
| M5 | 03-22 — 04-18 | 测试与优化 | 全部样例、视觉回归、性能剖析与优化、测试报告 | NFR-01/02 达标；无 P0/P1 缺陷 |
| M6 | 04-19 — 05-21 | 论文与答辩 | 论文定稿、答辩 PPT、演示脚本、代码归档 | 查重通过；演示 5 分钟不翻车 |

### 9.2 甘特图

```mermaid
gantt
    dateFormat  YYYY-MM-DD
    axisFormat  %m-%d
    title 毕业设计里程碑（2026-11-02 — 2027-05-21）
    section 立项与调研
    M0 立项              :m0, 2026-11-02, 2026-11-09
    M1 调研与选型        :m1, 2026-11-09, 2026-11-30
    section 解析与渲染
    M2 解析器与数据模型  :m2, 2026-11-30, 2027-01-04
    M3 渲染核心          :m3, 2027-01-04, 2027-02-08
    寒假缓冲             :crit, m3b, 2027-02-08, 2027-02-22
    M4 交互与工程化      :m4, 2027-02-22, 2027-03-22
    section 测试与论文
    M5 测试与优化        :m5, 2027-03-22, 2027-04-19
    M6 论文与答辩        :m6, 2027-04-19, 2027-05-21
```

### 9.3 里程碑任务拆分

**M0（本周）**

- [x] 读取任务书，提炼范围与验收口径；
- [x] 生成 README.md 与 docs/PLAN.md；
- [x] 确认技术路线（ADR-001）与是否支持 DAE（已定：支持，统一用 Assimp，见 ADR-004）；
- [ ] 目录骨架、CMakePresets 草案、`.clang-format`；
- [x] 在 E: 盘准备依赖缓存（`.deps/`）与样例目录。

**M1（11-09 — 11-29）**

- W1：格式调研报告框架；配置 VS2022/CMake/Ninja 与 FetchContent 依赖；跑通 GLFW + GLAD + ImGui 窗口；
- W2：相机 + 光照 + 三角面 demo；STL/OBJ/DAE 加载 spike；确定 ADR-001/004（均已定）；
- W3：URDF 规范精读（元素、rpy、joint 语义），写"位姿约定"草稿；demo 迭代为可旋转机器人占位盒；
- 门禁：demo 在目标机 60 fps、依赖体积记录在案，否则启动备选方案评估（见风险 R1）。

**M2（11-30 — 2027-01-03）**

- W1：`core/model` + `core/parser` 骨架（robot/link/joint）；
- W2：geometry/material/inertial/limit/mimic；诊断系统；
- W3：validate（树、环、重名、数值）；`package://` 解析；
- W4：CLI `--dump-tree` / `--validate`；单测补齐；样例 S1/S2/S5 入库；
- W5：缓冲 + 复盘，更新本文件。

**M3（01-04 — 02-07）**

- W1：mesh 加载与 GPU 资源管理（去重、包围盒）；
- W2：shader 体系、Blinn-Phong、材质与纹理；
- W3：FK 驱动渲染、坐标轴/网格、截图模式；
- W4：collision 线框、选中高亮；Panda 跑通；
- W5：缓冲与性能初测。

**M4（02-22 — 03-21）**

- W1：轨道相机完善（平移/缩放/聚焦）；
- W2：ImGui 面板（树、关节、光照、显示开关、诊断）；
- W3：文件对话框、重载、配置持久化（可选）；
- W4：交互验收清单逐项过；缺陷修复。

**M5（03-22 — 04-18）**

- W1：样例 S3/S4 全覆盖；视觉基线；
- W2：性能剖析（draw call、纹理、剔除），优化；
- W3：健壮性 fuzz（随机破坏 URDF）；内存检查；
- W4：测试报告、截图素材、演示脚本初稿。

**M6（04-19 — 05-21）**

- W1–W2：论文整合（设计/实现/测试章节）；
- W3：查重、修改、格式审查；
- W4：PPT、演示排练、代码归档与 README 收尾。

### 9.4 每周节奏

- 每周日 30 分钟：更新本文件里程碑状态与风险表，记录偏差原因；
- 每两周一次可运行 demo，避免"最后一周集成"；
- 每完成一个 FR，在 README 第 3 节打勾并附证据位置（测试名/截图）。

---

## 10. 风险与对策

| ID | 风险 | 概率 | 影响 | 对策 | 触发条件 |
|----|------|------|------|------|----------|
| R1 | 构建环境（依赖拉取/Assimp/驱动）拖垮进度 | 中 | 高 | 依赖锁版本、装 E: 盘、M1 第 1 周即跑通最小 demo；备选 Python+ModernGL 仅用于验证算法，不换主栈 | M1 W1 结束仍无法出窗口 |
| R2 | DAE/纹理/材质兼容性差 | 高 | 中 | 统一走 Assimp；解析失败时该 mesh 降级为纯色占位并告警；样例先跑通 STL/OBJ | Assimp 解析 DAE 样例失败 |
| R3 | rpy/坐标约定错误导致模型姿势诡异 | 中 | 中 | 单测对照解析解；画坐标轴；用已知对称模型目视校验；论文写清推导 | FK 单测失败 |
| R4 | 性能不达标（大模型掉帧） | 中 | 中 | mesh 去重、合批、纹理延迟加载、视锥剔除、LOD（可选）；先测后优 | M5 W1 基准低于目标 50% |
| R5 | 时间冲突（课程/考研/实习/春节） | 高 | 高 | 里程碑留缓冲；MVP 优先级：解析 → FK → 基础渲染 → 旋转缩放 → 其余 | 连续两周进度 < 50% |
| R6 | 样例版权/获取困难 | 中 | 低 | 只用 BSD/Apache 许可模型；记录来源与 LICENSE；自造最小样例兜底 | 样例下载失败 |
| R7 | 范围蔓延（物理、动画、格式扩展） | 中 | 中 | Out of Scope 清单；新需求进 backlog，M6 前不排期 | 出现"顺便做个…" |
| R8 | 论文与实现脱节 | 中 | 高 | 每章素材随里程碑产出（设计图、公式、截图、测试数据） | M5 时第 4–5 章无素材 |

---

## 11. 工程规范与协作

### 11.1 仓库

- `master` 始终可构建；`feature/<主题>` 开发，完成后合并；
- 提交粒度：一个逻辑改动一次提交；信息格式按五段式【项目 / 模块 / 改动 / 原因 / 影响】书写（见 `Agent/01-开发规范.md`）；
- 大文件（>5 MB 的 mesh/纹理）按样例库规范存放，必要时用 Git LFS（M2 决定）。

### 11.2 代码

- `clang-format`（LLVM 基础，4 空格）；`clang-tidy` 基本检查；
- 命名：类型 `PascalCase`，函数 `camelCase`，数据字段与局部变量 `snake_case`（贴合 XML），私有成员 `_` 尾缀，常量 `kPascalCase`；
- 头文件 `#pragma once`；`model` / `parser` / `validate` 的公开头不暴露 tinyxml2；GLM 作为 core 的数学类型保留在模型层；
- 错误处理：解析用 `Diagnostic` 而非异常；不可恢复错误返回 `ParseResult{nullopt}`；
- 日志：统一 `spdlog` 或自研轻量宏（M1 决定），级别可配。

### 11.3 文档

- 本文件随里程碑更新（版本号 + 变更记录）；
- README 只保留稳定的摘要，细节进本文件；
- 设计决策记入 ADR 表，不删除历史结论。

### 11.4 Agent 协作约定

- `Agent/` 进版本库，存放工程规范：`README.md`（索引）、`01-开发规范.md`、`02-开发约束.md`；
- Agent 的过程性产出（调研笔记、草稿、日志、临时脚本、失败实验记录）放本地归档 `docs/_archive/agent/YYYY-MM-DD-<主题>/`，该目录被 `.gitignore` 忽略，不进版本库；
- Agent 不修改任务书；对 README / PLAN / Agent 规范的改动需人工确认后提交；
- 提交信息按 `Agent/01-开发规范.md` 的五段式（项目 / 模块 / 改动 / 原因 / 影响）书写。

---

## 12. 交付物清单

| 类别 | 内容 | 时间 |
|------|------|------|
| 代码 | 可构建的 C++ 工程 + 依赖清单 | M6 |
| 程序 | Windows x64 可执行文件（含样例） | M6 |
| 样例 | S1–S5 样例库 + LICENSE/来源说明 | M2–M5 |
| 测试 | 单元测试、集成/视觉基线、性能报告 | M5 |
| 文档 | README、本计划、使用说明、设计说明 | 持续 |
| 论文 | 正文、图表、查重报告 | M6 |
| 答辩 | PPT、演示脚本、备用录屏 | M6 |

---

## 13. 论文写作映射

| 章节 | 内容 | 素材来源 | 初稿时间 |
|------|------|----------|----------|
| 第 1 章 绪论 | 背景、意义、国内外现状、本文工作 | M1 调研报告 | 寒假 |
| 第 2 章 相关技术 | 机器人描述格式对比、URDF 规范、OpenGL 管线、变换理论 | M1 笔记 + 本文件第 6 节 | 寒假 |
| 第 3 章 需求分析 | 功能/非功能需求、用例 | 本文件第 3 节 | 寒假 |
| 第 4 章 系统设计 | 架构、模块、数据结构、位姿算法、渲染设计 | 本文件第 5–7 节 | M4 |
| 第 5 章 系统实现 | 关键代码、着色器、交互、异常处理 | 代码 + 截图 | M5 |
| 第 6 章 测试与评估 | 单测、样例、性能、对比实验 | M5 测试报告 | M5 |
| 第 7 章 总结与展望 | 成果、局限（Out of Scope）、后续工作 | 本文件第 2.2 节 | M6 |

---

## 14. 参考资源

- URDF 规范：<https://wiki.ros.org/urdf/XML>（robot/link/joint/geometry/material）
- ROS `urdf_tutorial`：<https://wiki.ros.org/urdf/Tutorials>
- LearnOpenGL：<https://learnopengl.com/>（相机、光照、模型加载）
- GLM：<https://github.com/g-truc/glm>；GLFW：<https://www.glfw.org/>；GLAD：<https://glad.dav1d.de/>
- tinyxml2：<https://github.com/leethomason/tinyxml2>；Assimp：<https://github.com/assimp/assimp>
- Dear ImGui：<https://github.com/ocornut/imgui>；GoogleTest：<https://github.com/google/googletest>
- 样例模型：ros-industrial/universal_robot、franka_description、bullet3/data、drake examples（使用时核对许可证）

---

## 15. 待确认事项

| # | 问题 | 影响 | 决策截止 |
|---|------|------|----------|
| Q1 | ~~是否支持 DAE（Assimp）与纹理~~ 已定：支持，mesh 统一用 Assimp（见 ADR-004） | — | 已定（2026-11-30） |
| Q2 | 是否需要关节动画播放（时间轴） | UI 复杂度、论文加分项 | M4 前 |
| Q3 | 是否实现 open3d 对照版本用于论文对比 | 额外 1–2 周 | M5 前 |
| Q4 | 是否需要导出图片/录屏功能 | 演示与论文素材 | M4 |
| Q5 | 目标机器 GPU 型号与验收帧率口径 | 性能目标 | M1 W1 |

---

## 附录 A 术语

| 术语 | 含义 |
|------|------|
| URDF | Unified Robot Description Format，基于 XML 的机器人描述格式 |
| link | 连杆/刚体，机器人结构的基本单元 |
| joint | 关节，连接父子 link，定义运动方式 |
| visual | 连杆的可见几何与材质 |
| collision | 连杆的碰撞几何（本项目只显示） |
| inertial | 质量与惯性张量 |
| rpy | roll-pitch-yaw，URDF 中固定轴 X→Y→Z 的欧拉角 |
| FK | Forward Kinematics，已知关节值求各连杆位姿 |
| Blinn-Phong | 环境光 + 漫反射 + 半程向量高光的经典光照模型 |
| MVP | Minimum Viable Product，最小可用版本 |
