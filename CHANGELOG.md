# 更新日志

本项目的重要变更记录在此文件中。

## v0.1.0 — 2026-12-10

首个公开版本。

### 功能

- 基于 Qt + VTK 的桌面窗口，带图标工具栏与内嵌 3D 视图（旋转 / 缩放 / 平移）。
- 打开 URDF：解析 `<visual>`（mesh / box / cylinder / sphere）、材质颜色，并按关节树在零位姿装配。
- 打开 MJCF：解析 `worldbody` / `body` / `joint` / `geom` / `asset` / `default`，支持 mesh、box、cylinder、capsule、sphere、ellipsoid，按零位姿装配。
- 打开 OBJ / STL：作为独立网格显示，支持拖拽文件打开。
- 路径解析：支持 `package://`、`file://` 和相对路径。
- 视图控制：适配视图，前 / 后 / 左 / 右 / 顶 / 底 / 等轴测视角，网格与坐标轴开关。
- 快捷键：`R` 适配视图，`G` 网格，`A` 坐标轴，`Ctrl+1`…`Ctrl+7` 切换视角。
- 命令行：`--screenshot`、`--screenshot-window`、`--view`，便于无界面验证与截图。

### Windows

- 新增 Windows 构建与打包脚本（`scripts/build_vtk_windows.ps1`、`build_windows.ps1`、`run_windows.ps1`、`package_windows.ps1`）。
- 程序图标、无控制台 GUI 可执行文件、中文路径与 UTF-8 支持。
- 内置 tinyxml2，Windows 上无需单独安装依赖。

### 平台

- Linux：Debian 13，Qt 5.15 + VTK 9.3（系统包）。
- Windows：Windows 11，Qt 6.12（MinGW 15.1）+ VTK 9.5。

### 已知限制

- 尚未包含 CSV 回放、动画、关节交互、STEP / DAE 与实时数据流。
