# 第三方组件与许可

Proto 本身以 MIT 许可证发布（见 [LICENSE](LICENSE)）。本项目在构建和发布时使用或分发以下第三方组件，各组件的版权归其各自作者所有。

## 运行时依赖（随 Windows 发布包分发）

| 组件 | 版本 | 许可证 | 说明 |
| --- | --- | --- | --- |
| Qt | 6.12（Windows）/ 5.15（Debian） | LGPL-3.0；Qt 同时提供 GPL-3.0 与商业许可 | 动态链接使用 Qt DLL。许可证全文见 `licenses/LGPL-3.0.txt`、`licenses/GPL-3.0.txt`。 |
| VTK | 9.5.2 | BSD-3-Clause | 见 `licenses/VTK-Copyright.txt`；VTK 内含第三方组件的许可见 `licenses/vtk-third-party/`。 |
| tinyxml2 | 10.0.0 | zlib | 见 `licenses/tinyxml2-LICENSE.txt`。 |
| MinGW-w64 运行时（libgcc、libstdc++） | GCC 15.1 | GPL-3.0-or-later，附 GCC Runtime Library Exception 3.1 | 见 `licenses/GPL-3.0.txt`、`licenses/GCC-Runtime-Library-Exception-3.1.txt`。 |
| MinGW-w64 运行时（libwinpthread） | — | MIT | 见 `licenses/mingw-w64-winpthread-MIT.txt`。 |

## 示例模型

`examples/unitree_go2/` 中的 Unitree Go2（visual-only）模型来自 MuJoCo Menagerie，采用 BSD-3-Clause 许可证：

- 再分发条款见 `licenses/Unitree-Go2-LICENSE.txt` 与 `licenses/Unitree-Go2-NOTICE.md`；
- “Unitree”“Go2”是其权利人的商标，本项目与宇树科技无关联，该模型仅用于演示软件功能。

## Qt LGPL 合规说明

Proto 以**动态链接**方式使用 Qt，发布包中附带未修改的 Qt DLL 与插件。LGPL-3.0 的相关要求及本项目的处理方式：

1. **告知与许可证文本**：本文件说明使用了 Qt，并在仓库和发布包中附上 LGPL-3.0 与 GPL-3.0 全文。
2. **可替换库**：发布包中的 Qt DLL 与程序位于同一目录，用户可直接用修改后的兼容版本替换，无需重新编译 Proto。
3. **源码获取**：Qt 对应版本源码可从 <https://download.qt.io/> 获取（6.12.x / 5.15.x）。

Qt 官方合规说明：<https://www.qt.io/licensing/open-source-lgpl-obligations>。

Qt 官方二进制本身还包含若干第三方组件（如 PCRE2、zlib、libpng、FreeType、HarfBuzz 等），它们以各自许可证随 Qt 分发。Qt 安装目录的 `Licenses/` 目录以及 <https://doc.qt.io/qt-6/licensing.html> 提供了完整列表与许可文本；发布包中的 Qt DLL 为未修改的官方二进制。

## 其他说明

- 在 Debian 上构建时，Qt 5.15 与 VTK 9.3 来自系统软件包，按对应发行版的许可证分发。
- 发布包中包含的 VTK DLL 可能静态链接 VTK 自带的第三方库（zlib、libpng、libjpeg、expat、freetype、HDF5 等），其许可证文本统一收录在 `licenses/vtk-third-party/`。
- 如果你再分发本项目的二进制包，请保留 `LICENSE`、本文件及 `licenses/` 目录。
