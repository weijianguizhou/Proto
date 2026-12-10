<p align="center">
  <img src="resources/icons/proto.png" alt="Proto logo" width="150">
</p>

<h1 align="center">Proto 项目简介</h1>

本项目旨在构建一个面向多体系统动力学求解器的实时模型显示与后处理平台。

## 名称寓意

**Proto** 取自 *prototype*（原型、雏形），也带有“最初的、基础的”之意。

它想表达的是：把模型装配、渲染、回放这些重复的工程工作收进一个轻量平台里，让科研人员和学生不必从零搭建可视化工具，而是把时间留给真正重要的事——**动力学算法的开发、验证，以及论文和学位论文的撰写**。Proto 不追求成为完整的商业仿真软件，而是做一个能快速把想法跑起来、把结果清楚展示出来的“原型底座”。

## 具体功能

- 读取 URDF、MJCF 等主流的多体系统描述文件，以及 STEP（.stp/.step）、OBJ 等几何模型文件，渲染出逼真的多体模型；
- 读取求解器生成的结果（CSV 格式）并进行后处理，展示多体模型的运动；
- 与多体系统动力学求解器或纯运动学求解器协同运行，实时呈现模型的运动。

## 当前进度（v0.1）

![Unitree Go2](docs/screenshot.png)

- 基于 Qt + VTK 的桌面窗口，带图标工具栏：打开 URDF / MJCF / 网格、适配视图、前/后/左/右/顶/底/等轴测视角、网格与坐标轴开关；
- 内嵌 3D 视图（旋转 / 缩放 / 平移），支持拖拽文件打开；
- 快捷键：`R` 适配视图，`G` 网格，`A` 坐标轴，`Ctrl+1`…`Ctrl+7` 切换视角；
- 打开 URDF：解析 `<visual>`（mesh / box / cylinder / sphere）、材质颜色，并按关节树在零位姿装配；
- 打开 MJCF：解析 `worldbody` / `body` / `joint` / `geom` / `asset` / `default`，支持 mesh、box、cylinder、capsule、sphere、ellipsoid，按零位姿装配；
- 打开 OBJ / STL：作为独立网格显示；
- 支持 `package://`、`file://` 和相对路径的网格解析；
- 提供 `--screenshot`、`--screenshot-window`、`--view` 参数，便于无界面验证与截图。

尚未包含：CSV 回放、动画、关节交互、STEP、DAE、实时数据流。

## 构建（Debian 13）

依赖：

```bash
sudo apt install build-essential cmake ninja-build \
    qtbase5-dev libqt5opengl5-dev libvtk9-dev libvtk9-qt-dev libtinyxml2-dev
```

中文界面需要系统里有 CJK 字体。Debian 默认最小安装可能没有，表现为菜单/状态栏显示方块：

```bash
sudo apt install fonts-wqy-microhei   # 或 fonts-noto-cjk
```

程序启动时会自动从已安装字体中选择一个中文字体。

> 说明：Debian 13 的 `libvtk9-qt-dev` 是基于 **Qt5** 构建的，因此 v0.1 使用
> Qt5 + QVTK。应用代码刻意避免 Qt5 专有 API，后续将 VTK 用 Qt6 重新构建后
> 可以较容易地迁移到 Qt6。

构建与运行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
./build/proto examples/unitree_go2/go2.xml     # MJCF
./build/proto examples/unitree_go2/go2.urdf    # 同一模型的 URDF 版本
```

无界面环境下可先验证解析与零位姿装配：

```bash
./build/proto_model_check examples/unitree_go2/go2.xml
./build/proto_model_check examples/unitree_go2/go2.urdf
```

## 示例模型

`examples/unitree_go2/` 是宇树 Go2 的 visual-only 示例，同时提供 MJCF
（`go2.xml`，直接来自 MuJoCo Menagerie）和 URDF（`go2.urdf`）两种描述，网格为
OBJ，便于对比验证两条导入路径。来源与许可见该目录下的 `NOTICE.md` 和
`LICENSE`（BSD-3-Clause，Unitree Robotics / MuJoCo Menagerie）。

## 开发环境

- **Linux 平台**：Debian 13，CMake 3.31.6，VTK 9.3，Ninja 1.12.1，Qt 5.15
- **Windows 平台**：Windows 11，CMake 4.3.2，VTK 9，Ninja 1.13

## 目录结构

```
src/
  app/      Qt 主窗口
  core/     不依赖 Qt/VTK 的模型、变换与零位姿装配
  io/       URDF / MJCF 解析、网格加载、路径解析
  render/   VTK 场景与 actor 管理
examples/   示例模型
scripts/    示例 URDF 生成脚本
tests/      无界面解析/装配检查
```
