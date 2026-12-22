# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》和《沙丘 2000》为传统 2D RTS 风格参考，规则移植自 HostileTakeover（Warfare Incorporated）。引擎独立实现，运行时不依赖旧版或参考游戏的数据。

| 模式 | 入口 | 现状 |
| --- | --- | --- |
| 遭遇战 | PLAY → SKIRMISH | 五张图，含 FOUR RIVERS 四方混战。三档电脑对手，会采矿、建造和进攻。可以用沙盒的全部工具。[操作](docs/skirmish.txt) |
| 故事任务 | PLAY → STORY MISSIONS | 只有入口，任务以后再加 |
| 自定义任务 | PLAY → CUSTOM MISSIONS | 只有入口，还不能导入任务 |
| 自由沙盒 | PLAY → SANDBOX | 同时指挥两个阵营。[操作](docs/sandbox.txt) · [规则与参数](docs/sandbox.md) |

所有模式用同一套规则、19 种单位和建筑、迷雾、素材和[车队调度](docs/modern.md)。遭遇战地图在 [match.cpp](src/match.cpp)，电脑对手在 [commander.cpp](src/commander.cpp)。

[开发日志](docs/devlog.md)记录哪些已交付、未完成和待测试。[规则对照](docs/rules.md)比较 HostileTakeover、OpenD2K Modern、C&C Remastered 和 OpenRA 的 61 条规则。

## 试玩

临时地形由游戏生成，草地、雪地和沙漠用 **F10** 切换。三个环境共用同一份 `.map`，均不需要导入原游戏地形或植物。

**T06.8** 进入 PLAY → SANDBOX。按两次 F12 查看夜景，空格运行，Shift+F12 选择快速昼夜循环。离线素材版包含精简版 Generator（2×2）和 Construction Yard（4×4），以及 Barracks（3×3）。在 TRAIN 中连续训练两名 GUARD 可以查看左侧宿舍、门卡脉冲与出兵动画。在 BUILD 选择建筑即可查看建造厂的工作动画，完成后再选址放下。建筑会在 1 倍速下用约两秒渐显。这三座建筑在经典画面中也使用定稿素材。单座素材缺失或格式错误时，内置画面沿用同一套建造和训练规则。地图仍用 `.map`，光照设置和旧地图兼容方式见[开发日志](docs/devlog.md)。

在[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)里下载 **WI-Windows-x64**，完整解压，运行 **wi_front.exe**。各模式开局都是暂停，按 **空格** 运行。

**带素材的本机版本**完整解压后启动即可。游戏只从 wi_front.exe 旁的 `assets` 读取图片、动画和音效。移动游戏时一起移动该目录。存档和设置仍在原位置。公开构建使用内置画面，不上传个人素材。

项目中的 `assets` 是独立副本。更新程序后，可在本机用 PowerShell 7.2 或更高版本执行 `./tools/Pack-Portable.ps1 -GameDirectory <云端程序解压目录> -Name WI-Portable`。脚本核对 `assets/SHA256SUMS` 并在 dist 生成新目录和压缩包，拒绝覆盖已有版本。无需访问旧项目。详见[素材说明](docs/sandbox.txt)。

## 本机构建

需要 Visual Studio 2022、CMake 和 SDL 3.4.22。

```
cmake --preset win-x64 -DWI_BUILD_CLIENT=ON -DSDL3_DIR=<SDL 的 cmake 目录>
cmake --build --preset win-release
ctest --preset win-release
```

早期的寻路试场和对应文档已在 2026-12-18 删除，需要时从 Git 历史中查看。旧版游戏继续在[原仓库](https://github.com/michaeljoesue/hostile-takeover-remake-ver.)维护。
