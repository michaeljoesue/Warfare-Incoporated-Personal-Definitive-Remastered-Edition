# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》和《沙丘 2000》为传统 2D RTS 风格参考，规则移植自 HostileTakeover（Warfare Incorporated）。引擎独立实现，运行时不依赖旧版或参考游戏的数据。

现在只有一个模式：**64 × 64 自由沙盒**。你同时指挥两个阵营，采矿、建造、研究、作战都在同一局里运行。

[操作说明](docs/play.txt) · [规则、参数与验收](docs/sandbox.md) · [车队与 OpenD2K Modern 的对照](docs/modern.md)

## 试玩

在[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)里下载 **WI-Sandbox-Windows-x64**，完整解压，运行 **wi_front.exe → SANDBOX**。开局暂停，**F1** 看操作，**空格** 运行，**F2** 换阵营。

在 `%APPDATA%\WI\CopperCrossing\classic-path.txt` 里写上旧项目 `tools\hd\classic` 的路径，就会使用原作的动画、高清图和音效。这些素材只在本机读取，仓库和安装包都不含。

## 本机构建

需要 Visual Studio 2022、CMake 和 SDL 3.4.22。

```
cmake --preset win-x64 -DWI_BUILD_CLIENT=ON -DSDL3_DIR=<SDL 的 cmake 目录>
cmake --build --preset win-release
ctest --preset win-release
```

旧的试场、任务、遭遇战和对应文档已在 2026-12-18 删除，需要时从 Git 历史中查看。旧版游戏继续在[原仓库](https://github.com/michaeljoesue/hostile-takeover-remake-ver.)维护。
