# JSOTF — Joint Operation

[English](README.md) | **简体中文**

![JSOTF 封面](mod_image.jpg)

JSOTF 是 **Door Kickers 2: Task Force North** 的原生代码模组，允许在一次任务中部署多个现有小队的成员。你可以自由选择参与的小队、切换小队名单，并保留已经放置好的每一名队员。

[Steam 创意工坊](https://steamcommunity.com/sharedfiles/filedetails/?id=3862783839) · [提交问题](../../issues) · [参与贡献](CONTRIBUTING.md)

> [!NOTE]
> **源码已补齐。** 仓库包含完整的原生 C++ 插件源码 `src/Plugin.cpp`、`CMakeLists.txt`，以及采用 MIT 许可的 DK2ML 接口头文件 `dk2ml/`。版本 0.8.8 可使用 MSVC x64 编译，详见[从源码构建](#从源码构建)和[开发状态](docs/DEVELOPMENT.md)。

## 功能

- 在标准单人任务中加入多个已有小队。
- 用小队横幅上的箭头切换名单，不移动已部署的队员。
- 保留游戏原有的装备编辑、部署限制和补给限制。
- 在受支持的任务之间保留已加入的小队，重启游戏后仍然有效。
- 返回同一张地图时，恢复仍符合条件的部署位置。
- 点击已加入小队横幅上的红色 **X** 将其撤出，并让它不再加入以后的任务。

## 环境要求

- **Door Kickers 2** 游戏版本 **116**。
- [DK2ML v2.1.0](https://github.com/gabrweu/doorkickers-modloader/releases/tag/v2.1.0) 或兼容的加载器。加载器是独立项目，**不包含**在本仓库或模组压缩包中。

安装加载器时，请关闭游戏，把 `dk2ml-loader-v2.1.0.zip` 中的 `dk2ml.dll` 和 `dbghelp.dll` 复制到包含 `DoorKickers2.exe` 的游戏根目录。如果旧版加载器留下了 `dk2ml-symbols-*.dk2sym` 文件，请按该版本加载器的发布说明处理。

## 安装

### 使用发布压缩包

1. 关闭 Door Kickers 2，按上面的说明安装加载器。
2. 从本仓库的 Releases 页面下载 `JSOTF-0.8.8.zip`，并用对应的 `.sha256` 文件校验。
3. 解压后，确保模组清单位于：

   ```text
   %LOCALAPPDATA%\KillHouseGames\DoorKickers2\mods_upload\JSOTF\mod.xml
   ```

4. 启动游戏，在模组菜单中启用 **JSOTF-Joint Operation**，并确认原生插件提示。

### 直接使用本仓库

把 `mod.xml`、`gui/`、`native/` 和 `mod_image.jpg` 复制到 `%LOCALAPPDATA%\KillHouseGames\DoorKickers2\mods_upload\JSOTF\`。不要把 `.github/`、`docs/` 或 `scripts/` 放进游戏目录。

通过 [Steam 创意工坊页面](https://steamcommunity.com/sharedfiles/filedetails/?id=3862783839)订阅时，模组文件由 Steam 提供，但仍然需要安装加载器。

## 使用方法

1. 在部署界面点击 **+ Add Squad**，选择一个小队，然后点击 **Join Mission**。
2. 使用小队横幅上的箭头切换名单。部署规则与补给限制和原版小队一致。
3. 打开 **Added Squads** 可以选择或移除已加入的小队。
4. 点击红色 **X** 撤出已加入的小队，并阻止它加入以后的任务。
5. 在选队窗口点击 **Clear Saved** 可清除当前地图保存的小队列表；当前部署和其他地图不受影响。

## 支持范围与已知限制

- 仅支持标准单人任务。
- 不支持战役、合作模式和回放。
- 插件依赖游戏版本 116 的内部布局，游戏更新后可能需要重新适配。
- 本仓库不分发加载器、Door Kickers 2 游戏文件或游戏美术资源。
- 本仓库已通过文件完整性和元数据自动检查，但自动检查不会启动游戏进行实机测试。

## 仓库结构

| 路径 | 用途 |
| --- | --- |
| `CMakeLists.txt` | 原生插件的 x64 CMake 工程 |
| `src/Plugin.cpp` | 完整的 JSOTF 原生 C++ 实现 |
| `dk2ml/` | 固定版本的 DK2ML 接口头文件及其 MIT 许可 |
| `mod.xml` | 创意工坊元数据与游戏内说明 |
| `gui/jsotf.xml` | 选队、名单控制和提示框的界面布局 |
| `native/dk2_coalition.dll` | 供 DK2ML 加载的已编译 x64 原生插件 |
| `mod_image.jpg` | 创意工坊封面 |
| `VERSION` | 成品插件对应的版本号 |
| `SHA256SUMS` | 模组发布文件的校验值 |
| `scripts/build.ps1` | 配置并编译原生 Release DLL |
| `scripts/validate.ps1` | 检查元数据、XML、文件完整性与校验值 |
| `scripts/package.ps1` | 用现有成品生成干净的创意工坊式 ZIP |
| `docs/DEVELOPMENT.md` | 工程结构、编译约束和更新流程 |
| `.github/workflows/validate.yml` | GitHub Actions 自动编译、校验与打包 |

## 从源码构建

环境要求：

- Windows x64
- Visual Studio 2022 或 Visual Studio Build Tools，并安装 **使用 C++ 的桌面开发**工作负载
- Visual Studio 工作负载自带的 CMake 与 Ninja，或单独安装的兼容版本
- PowerShell 7

在仓库根目录运行：

```powershell
pwsh ./scripts/build.ps1 -Configuration Release
```

脚本会通过 Visual Studio Installer 定位 MSVC，使用 Ninja 配置 CMake，并输出 `build/dk2_coalition.dll`。工程保留内部 DLL 名称 `dk2_coalition`，以兼容 DK2ML 设置和存档状态，并使用静态 MSVC 运行库。实际游玩应使用 Release；项目中的 CMake 注释说明了 Debug 构建不适合创意工坊分发的原因。

构建脚本不会自动覆盖仓库中的成品。修改源码后，请先在游戏内测试编译出的 DLL，再更新 `VERSION`、用经过验证的 Release 产物替换 `native/dk2_coalition.dll`，并按[开发说明](docs/DEVELOPMENT.md)刷新校验值。

## 校验与打包

使用 PowerShell 7 运行检查：

```powershell
pwsh ./scripts/validate.ps1
```

本次快照中已编译插件的 SHA-256 应为：

```text
12605A63D9921F79C9F7636ACD1A0F81D5C708FADE67F4CFF19A529F2A8CB1BD  native/dk2_coalition.dll
```

用仓库中的成品生成发布压缩包：

```powershell
pwsh ./scripts/package.ps1
```

输出为 `dist/JSOTF-0.8.8.zip` 及对应的 `.sha256` 校验文件。打包脚本复制 `native/` 中已经验证的 DLL；源码编译验证请单独运行 `scripts/build.ps1`。

## 开发状态

已恢复并核对 0.8.8 源码：工程使用 MSVC x64 可以成功编译，生成的 PE32+ 原生 DLL 导出 `DK2ML_PluginInit` 和 `DK2ML_PluginManifest`，包含版本 `0.8.8` 及游戏 build 116 校验，与已发布成品一致。仓库中的 `native/dk2_coalition.dll` 保留为已发布产物，其哈希固定在 `SHA256SUMS` 中。

CI 会编译原生插件，校验清单、XML、成品和校验值，并打包仓库中的成品。自动流程不会启动 Door Kickers 2，因此游戏内验证仍是发布前的手动步骤。[开发说明](docs/DEVELOPMENT.md)包含工程结构、编译约束和更新流程。

## 参与贡献

欢迎提出功能建议、报告问题、改进文档，以及提交干净的源码工程。发起 Pull Request 前请阅读 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 致谢与许可

作者：**SuperMaxLightningBall**。除非文件另有说明，本仓库的文档、脚本、源码及原创模组内容采用 [MIT License](LICENSE)。DK2ML 接口头文件保留其原有 MIT 声明，见 `dk2ml/LICENSE`。Door Kickers 2 的名称、标志和游戏画面归其权利人所有，具体例外见 [NOTICE.md](NOTICE.md)。
