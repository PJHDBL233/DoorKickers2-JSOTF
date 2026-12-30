# JSOTF — Joint Operation

[English](README.md) | **简体中文**

![JSOTF 封面](mod_image.jpg)

JSOTF 是 **Door Kickers 2: Task Force North** 的原生代码模组，允许在一次任务中部署多个现有小队的成员。你可以自由选择参与的小队、切换小队名单，并保留已经放置好的每一名队员。

[Steam 创意工坊](https://steamcommunity.com/sharedfiles/filedetails/?id=3862783839) · [提交问题](../../issues) · [参与贡献](CONTRIBUTING.md)

> [!IMPORTANT]
> **当前状态：可发布成品快照。** 本仓库包含创意工坊所需的成品文件——已编译的原生插件、界面 XML、模组清单和封面——以及文档与发布脚本。提供的文件夹中没有原始 C++ 工程，因此目前还不能仅凭本仓库重新编译 DLL。详见[开发状态](docs/DEVELOPMENT.md)。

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
| `mod.xml` | 创意工坊元数据与游戏内说明 |
| `gui/jsotf.xml` | 选队、名单控制和提示框的界面布局 |
| `native/dk2_coalition.dll` | 供 DK2ML 加载的已编译 x64 原生插件 |
| `mod_image.jpg` | 创意工坊封面 |
| `VERSION` | 成品插件对应的版本号 |
| `SHA256SUMS` | 模组发布文件的校验值 |
| `scripts/validate.ps1` | 检查元数据、XML、文件完整性与校验值 |
| `scripts/package.ps1` | 用现有成品生成干净的创意工坊式 ZIP |
| `docs/DEVELOPMENT.md` | 源码现状、重新编译前提和更新流程 |
| `.github/workflows/validate.yml` | GitHub Actions 自动校验与打包 |

## 校验与打包

使用 PowerShell 7 运行检查：

```powershell
pwsh ./scripts/validate.ps1
```

本次快照中已编译插件的 SHA-256 应为：

```text
12605A63D9921F79C9F7636ACD1A0F81D5C708FADE67F4CFF19A529F2A8CB1BD  native/dk2_coalition.dll
```

不重新编译代码，只生成发布压缩包：

```powershell
pwsh ./scripts/package.ps1
```

输出为 `dist/JSOTF-0.8.8.zip` 及对应的 `.sha256` 校验文件。此脚本只复制现有 DLL，不会编译它。

## 开发状态

原始文件夹中没有 `CMakeLists.txt`、`src/`、`dk2ml/` 头文件或调试符号。该 DLL 是使用 MSVC 14.52 工具集构建的 PE32+ x64 原生程序，导出 `DK2ML_PluginInit` 和 `DK2ML_PluginManifest`，但这些信息不能替代源码。

若要形成可完整重新编译的发布版本，需要补入作者的原始原生工程及固定版本的加载器头文件。[开发说明](docs/DEVELOPMENT.md)列出了所需材料、构建约束和更新清单。请勿上传游戏可执行文件、加载器二进制、调试符号或无权再分发的代码。

## 参与贡献

欢迎提出功能建议、报告问题、改进文档，以及提交干净的源码工程。发起 Pull Request 前请阅读 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 致谢与许可

作者：**SuperMaxLightningBall**。除非文件另有说明，本仓库的文档、脚本及原创模组内容采用 [MIT License](LICENSE)。Door Kickers 2 的名称、标志和游戏画面归其权利人所有，具体例外见 [NOTICE.md](NOTICE.md)。
