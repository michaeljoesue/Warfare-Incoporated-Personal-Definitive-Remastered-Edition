# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》（Red Alert）和《沙丘 2000》（Dune 2000）为传统 2D RTS 风格参考，采用固定俯视角、手绘方向精灵和鼠标键盘操作。优先做好移动、滚屏与点选的手感。

旧版保留为操作、任务和资源表现的对照版本。新引擎独立实现，运行时不依赖旧版或参考游戏的数据。

## Phase A · 源码、构建与技术设计

[开发总表与下一步](docs/phase-a/README.md)　新旧两版单独构建，依靠固定场景验证行为。当前实现包含 T01 移动模拟与 T02.1 视口变换，采用无窗口的原生测试。

| 编号 | 交付物 | 2026-12-14 结果 |
|---|---|---|
| A01 | [旧版源码与数据](docs/phase-a/A01.md) | 已核对两个分支、41 个关卡和 23 个高清包 |
| A02 | [Windows 编译与运行](docs/phase-a/A02.md) | [旧版隔离验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49219147877)及[T02.1 Windows #9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49229166534)通过。新版在 GitHub Actions 编译，画面和操作待窗口阶段验收 |
| A03 | [OpenD2K 0.0.6 代码对照](docs/phase-a/A03.md) | 已分析两套更新顺序、寻路、经济、AI、画面、音频和存档 |
| A04 | [独立引擎技术设计书 v1.2](docs/phase-a/A04.md) | 已形成设计基线和逐批验收条件。下一项 T02.2 接入 SDL3 窗口与事件 |
| A05 | [游戏流畅度与 PC 操作体验](docs/phase-a/A05.md) | 12 项任务已排入 T02–T08。已接入基础坐标变换，过弯时拖图与点选仍待实机验证 |

## 当前进度

- **T01 峡谷通行**　[原生程序](src/scenario.cpp)读取[自制地图](scenarios/T01.map)和逐行命令。到达 A 点 (24,5) 需要 30 步。改令至封闭的 B 点 (23,11) 会保留原路径。
- **T02.1 视口**　[接口](include/wi/viewport.hpp)和[实现](src/viewport.cpp)负责窗口与世界坐标双向转换、小地图定位和以鼠标为锚点的缩放。模块只依赖通用坐标类型和 C++20 标准库，既不读取也不推进模拟。
- **T02.2 待开发**　原生窗口、事件、时钟、插值与帧时间记录。当前没有可交互的游戏窗口。

## 云端构建和测试

打开 [Engine checks](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml) 查看 Windows Release 构建结果。提交到 main 或发起拉取请求时，工作流使用 [CMake 预设](CMakePresets.json) 编译，随后执行三项 CTest。审阅代码无需在个人电脑上安装编译器。

| 检查 | 验收内容 |
|---|---|
| [movement](tests/world_test.cpp) | 移动、停止、改令、越界、障碍、同长度路线和错误地图 |
| [reference](tests/reference.cpp) | 独立地从目标反向求距，再按北、东、南、西选路。[对照脚本](tests/replay.cmake)逐行比较真实命令行程序的步数、位置、剩余路径和结果。覆盖 510 个目标格及 7,582 条操作 |
| [viewport](tests/viewport_test.cpp) | DPI、黑边、地图居中、相机限制、分数偏移、往返变换、小地图、锚定缩放和无效输入 |

命令行支持 `move X Y`、`step`、`stop` 和 `reset`。地图左上角为 (0,0)。只有 `step` 推进时间，每步最多移动一格。每条有效命令输出一行，依次为模拟步、横坐标、纵坐标、剩余步数和结果。

## 双版本开发

- [旧版主线](https://github.com/michaeljoesue/hostile-takeover-remake-ver.) 继续维护已有版本及工具。
- [首次高清参考快照](https://github.com/michaeljoesue/hostile-takeover-remake-ver./commit/cc5a9952d9c0f41738d921b34b1ab94aaa70210f) 固定用于行为对照。
- [迁移清单](docs/migration.md) 记录已检查的旧版入口、模块顺序和验收方法。
