# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》和《沙丘 2000》为传统 2D RTS 风格参考，规则移植自 HostileTakeover（Warfare Incorporated）。引擎独立实现，运行时不依赖旧版或参考游戏的数据。

| 模式 | 入口 | 现状 |
| --- | --- | --- |
| 遭遇战 | PLAY → SKIRMISH | 铜河渡口一张图，对战电脑。[操作](docs/skirmish.txt) |
| 故事任务 | PLAY → STORY MISSION → STORY | 山脊哨站四关。[操作](docs/missions.txt) |
| 自定义任务 | PLAY → STORY MISSION → CUSTOM | 只有入口，还不能导入任务 |
| 自由沙盒 | PLAY → SANDBOX | 64 × 64，同时指挥两个阵营，25 种单位和建筑。[操作](docs/sandbox.txt) · [规则与参数](docs/sandbox.md) |

遭遇战和故事任务各有一套较早的简化规则，还没有用上沙盒的单位、建筑和高清素材。遭遇战与沙盒共用[车队调度](docs/modern.md)。

## 试玩

在[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)里下载 **WI-Windows-x64**，完整解压，运行 **wi_front.exe**。各模式开局都是暂停，按 **空格** 运行。

在 `%APPDATA%\WI\CopperCrossing\classic-path.txt` 里写上旧项目 `tools\hd\classic` 的路径，就会使用原作的动画、高清图和音效。这些素材只在本机读取，仓库和安装包都不含。

## 本机构建

需要 Visual Studio 2022、CMake 和 SDL 3.4.22。

```
cmake --preset win-x64 -DWI_BUILD_CLIENT=ON -DSDL3_DIR=<SDL 的 cmake 目录>
cmake --build --preset win-release
ctest --preset win-release
```

早期的寻路试场和对应文档已在 2026-12-18 删除，需要时从 Git 历史中查看。旧版游戏继续在[原仓库](https://github.com/michaeljoesue/hostile-takeover-remake-ver.)维护。
