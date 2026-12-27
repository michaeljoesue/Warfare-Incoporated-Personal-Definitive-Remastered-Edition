# Warfare Incoporated Personal Definitive Remastered Edition

Windows 单人 2D 即时战略游戏，供个人使用。引擎独立实现，以 HostileTakeover 的玩法为基础。公开程序可用内置画面运行。私人素材版从程序旁读取本机资源。

**当前进度 · T07 重启 R1-D**　[四栋同场评审与残课题](docs/t07-r1d-residuals.md) · [文档目录](docs/README.md) · [立项至今的进度和待办](docs/roadmap.md) · [T07.18 测试报告](docs/t07-18-in-game-review.md) · [早期计划与验收档案](docs/archive/README.md)

[#84](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/84) 已合并。四栋新样件限本机评审入口的 0° 完好态，公开程序保留普通入口。其他朝向、损伤和废墟沿用已有画面。

| 模式 | 入口 | 现状 |
| --- | --- | --- |
| 遭遇战 | PLAY → SKIRMISH | 三张 64×64 富矿地图。一名玩家可与 1 至 3 名电脑对战，支持三档难度、组队和自由混战。[设置遭遇战](docs/player-guide.md#skirmish) |
| 故事任务 | PLAY → STORY MISSIONS | 只有入口，任务以后再加 |
| 自定义任务 | PLAY → CUSTOM MISSIONS | 只有入口，还不能导入任务 |
| 自由沙盒 | PLAY → SANDBOX | 同时指挥两个阵营。[操作](docs/sandbox.txt) · [规则与参数](docs/sandbox.md) |

遭遇战和沙盒共用同一套规则、19 种单位和建筑、迷雾、素材和[车队调度](docs/modern.md)。[地图文件](maps)由 [match.cpp](src/match.cpp) 读取，电脑对手在 [commander.cpp](src/commander.cpp)。

[游戏操作手册](docs/player-guide.md)从[第一局](docs/player-guide.md#start)讲起，也可直接查看[兵营出兵](docs/player-guide.md#training)、[存档与回放](docs/player-guide.md#saves)和[快捷键](docs/player-guide.md#keys)。

[立项至 T06.8 的中期开发总结](docs/midterm-T06.8.md)汇总各阶段进度、实测结果、残留问题、待检证清单与后续方向。

[开发日志](docs/devlog.md)记录哪些已交付、未完成和待测试。[规则对照](docs/rules.md)比较 HostileTakeover、OpenD2K Modern、C&C Remastered 和 OpenRA 的 66 条规则。

## 试玩

临时地形由游戏生成，草地、雪地和沙漠用 **F10** 切换。切换外观会保留当前地图的道路、矿区和通行规则，无需导入原游戏地形或植物。

**普通入口试玩**　进入 PLAY → SANDBOX，按空格运行。选中支持四向的待放建筑后，用滚轮转动方向，退出选址再滚动即可缩放。兵营 3×3，车厂 4×4，发电机 2×2，建造厂 4×4。出口受阻时会请求空闲友军让路，已付清的单位可等待出口恢复。

按 **Shift + F8** 切换 DYNAMIC 与 DYNAMIC + SHADOWS。日照循环中比较上午与下午。按 **F12** 切换时段，**Shift + F12** 改循环长度。F3 选择画面素材，F8 检查素材库。T01 双楼的独立机械投影、焊接和烟流测试使用配有运动库的本机包。首次装配尚未接入。

在[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)里下载 **WI-Windows-x64**，完整解压，运行 **wi_front.exe**。各模式开局都是暂停，按 **空格** 运行。

**带素材的本机版本**完整解压后启动即可。游戏只从 wi_front.exe 旁的 `assets` 读取图片、动画和音效。移动游戏时一起移动该目录。存档和设置仍在原位置。公开构建使用内置画面，不包含个人素材包。

项目中的 `assets` 是独立副本。更新程序后，可在本机用 PowerShell 7.2 或更高版本执行 `./tools/Pack-Portable.ps1 -GameDirectory <云端程序解压目录> -Name WI-Portable`。脚本核对 `assets/SHA256SUMS` 并在 dist 生成新目录和压缩包，拒绝覆盖已有版本。无需访问旧项目。详见[素材说明](docs/sandbox.txt)。

## 本机构建

需要 Visual Studio 2022、CMake 和 SDL 3.4.22。

```
cmake --preset win-x64 -DWI_BUILD_CLIENT=ON -DSDL3_DIR=<SDL 的 cmake 目录>
cmake --build --preset win-release
ctest --preset win-release
```

[历史档案](docs/archive/README.md)保留最初的设计、计划与各试场记录。旧试场的程序和图片仍在原提交中。旧版游戏继续在[原仓库](https://github.com/michaeljoesue/hostile-takeover-remake-ver.)维护。
