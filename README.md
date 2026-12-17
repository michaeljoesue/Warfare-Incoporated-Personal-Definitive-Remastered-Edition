# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》（Red Alert）和《沙丘 2000》（Dune 2000）为传统 2D RTS 风格参考，采用固定俯视角、手绘方向精灵和鼠标键盘操作。优先做好移动、滚屏与点选的手感。

旧版保留为操作、任务和资源表现的对照版本。新引擎独立实现，运行时不依赖旧版或参考游戏的数据。

[中期报告与待办](docs/phase-a/T06.5-interim.md) · [开发总表](docs/phase-a/README.md) · [历代试玩和回归索引](docs/phase-a/legacy-trials.md)

## T06.5 · 64 × 64 自由沙盒

[Windows x64 试玩包与构建记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/38) · [中文按键与试玩路线](docs/T06.5-Sandbox-play.txt) · [玩法清单、参数与复验](docs/phase-a/T06.5-Sandbox.md)

下载 **WI-T06.5-Sandbox-Windows-x64** 并完整解压。打开 **wi_front.exe → PLAY → SANDBOX**，初始为暂停的双基地。**F1** 看操作，**空格** 运行，**F2** 换阵营。点击小地图移动视角，右键小地图下令。**F4** 切换视野，**F5** 重演本局操作。TOOLS → HQ START → Enter 从总部开局。两边都由玩家控制。

沙盒通过 [Basin 与 Atlas 的调度接口](src/basin_route.cpp)把移动、攻击、采矿与集结送入同一套地面调度。矿车和工厂共用收支逻辑，战斗与视野在同一现场更新。射程、选敌、连发、卸矿、供电和施工等规则已按旧项目代码移植。详见[本轮集成和仍待核验的内容](docs/phase-a/T06.5-Sandbox.md)。

- **BUILD、TRAIN、TECH** 受科技、供电、施工位置、队列与资金约束。矿车采集 Galaxite，处理厂逐次入账。
- **SPAWN、TOOLS** 用来搭建试验。可放置 25 个单位与建筑类型，增减资金、放矿、加障碍，切换到总部起步、双基地或空地图。
- 选武装单位后按 **G** 指定警戒点或友军，**P** 指定巡逻终点。Shift 右键追加移动和攻击。**F7** 打开本方战报。
- **F3** 在高清素材、原版素材和内置画面之间切换，**F8** 显示动画读取情况。关联旧项目后，25 类对象、全部特效和 174 个音效都来自原作。个人图片和声音保留在本机。沙盒独立使用 V5 存档，支持 V1 至 V4 迁移及备份恢复。

## T06.5 · 铜河渡口规则对照

[Windows x64 试玩包与云测](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/37) · [中文操作](docs/T06.5-play.txt) · [规则与复验](docs/phase-a/T06.5.md)

运行 **wi_front.exe**，进入 **PLAY → SKIRMISH**。默认 **CLASSIC**，点一次 **RULES** 切为 **MODERN**。同一种子、同一地图、同一辆 T-29，可以比较转向、绕行、移动射击与生产队列。

**CLASSIC ART** 单独切换本机画面。显示 **73 FRAMES** 时可预览原版轻坦及总部。程序只读本机指定的 PNG 与动画说明，公开包使用内置图形兜底。T06.4 已搁置，本分支从 T06 直接开始。

## 历史验收与云端检查

| 阶段 | 记录 |
| --- | --- |
| T03 寻路 | [Atlas 与 Modern 对照](docs/phase-a/T03-modern.md) · [开发日志](docs/phase-a/T03-devlog.md) |
| T04 经济与建造 | [交货、生产与集结](docs/phase-a/T04.md) |
| T05 任务与作战 | [山脊哨站](docs/phase-a/T05.md) |
| T06 单图遭遇战 | [铜河渡口、存档与回放](docs/phase-a/T06.md) |

[云端检查](.github/workflows/core.yml)在 Linux 和 Windows 运行。[打包复验](.github/scripts/stage-windows.ps1)从独立目录启动游戏和六个早期程序。仅在重跑历史试场或查看截图、样本时才需要 **WI-T06.5-Regression-Windows-x64**。早期程序的入口和按键见[历代试玩](docs/phase-a/legacy-trials.md)。

## 双版本开发

- [旧版主线](https://github.com/michaeljoesue/hostile-takeover-remake-ver.) 继续维护已有版本及工具。
- [首次高清参考快照](https://github.com/michaeljoesue/hostile-takeover-remake-ver./commit/cc5a9952d9c0f41738d921b34b1ab94aaa70210f) 固定用于行为对照。
- [迁移清单](docs/migration.md) 记录已检查的旧版入口、模块顺序和验收方法。
