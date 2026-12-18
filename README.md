# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》和《沙丘 2000》为传统 2D RTS 风格参考，规则移植自 HostileTakeover（Warfare Incorporated）。引擎独立实现，运行时不依赖旧版或参考游戏的数据。

| 模式 | 入口 | 现状 |
| --- | --- | --- |
| 遭遇战 | PLAY → SKIRMISH | 四张图，三档电脑对手，会采矿、建造和进攻。可以用沙盒的全部工具。[操作](docs/skirmish.txt) |
| 故事任务 | PLAY → STORY MISSIONS | 山脊哨站四关。[操作](docs/missions.txt) |
| 自定义任务 | PLAY → CUSTOM MISSIONS | 只有入口，还不能导入任务 |
| 自由沙盒 | PLAY → SANDBOX | 同时指挥两个阵营。[操作](docs/sandbox.txt) · [规则与参数](docs/sandbox.md) |

所有模式用同一套规则、25 种单位和建筑、迷雾、素材和[车队调度](docs/modern.md)。地图、任务目标和触发条件在 [match.cpp](src/match.cpp)，电脑对手在 [commander.cpp](src/commander.cpp)。

[开发日志](docs/devlog.md)记录哪些已交付、未完成和待测试。[规则对照](docs/rules.md)比较 HostileTakeover、OpenD2K Modern、C&C Remastered 和 OpenRA 的 61 条规则。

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
