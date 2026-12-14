# Warfare Incoporated Personal Definitive Remastered Edition

独立的 2D 即时战略引擎。旧版保留为操作、任务和资源表现的对照版本。新工程不依赖旧版代码、原版资源包或 Dune 2000 数据。

## Phase A · 源码、构建与技术设计

[开发总表与下一步](docs/phase-a/README.md)　新旧两版单独构建，依靠固定场景验证行为。当前实现是 T01 单位移动原型。

| 编号 | 交付物 | 2026-12-14 结果 |
|---|---|---|
| A01 | [旧版源码与数据](docs/phase-a/A01.md) | 已核对两个分支、41 个关卡和 23 个高清包 |
| A02 | [Windows 编译与运行](docs/phase-a/A02.md) | [旧版隔离验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49219147877)及[新版预设](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49218905416)通过。本机工具缺项与可视化验收另列 |
| A03 | [OpenD2K 0.0.6 代码对照](docs/phase-a/A03.md) | 已分析两套更新顺序、寻路、经济、AI、画面、音频和存档 |
| A04 | [独立引擎技术设计书 v1.1](docs/phase-a/A04.md) | 已形成设计基线和逐批验收条件。下一项 T02.1 为视口与输入坐标转换 |
| A05 | [游戏流畅度与 PC 操作体验](docs/phase-a/A05.md) | 12 项任务已排入 T02–T08。先测过弯时拖图与点选，功能开发与实机验收待完成 |

## T01 · 峡谷通行测试

下载仓库后双击根目录的 [T01.html](T01.html)，即可离线运行参考预览。地图为自制的 30 × 17 网格。青色探测车初始已选中。

1. 点击 **A 前往中继站**。探测车通过山脊下方的缺口，在 30 步后抵达 (24, 5)。
2. 途中点击 **B 测试封闭区**。目标不可达，当前有效路线继续执行。
3. 右击其他空地更改目的地。左键点击空地取消选择，点击探测车重新选择。触屏可直接点地移动。
4. 用空格暂停或继续，用 S 停止已选中的车，用 R 重置场景。可单独切换网格和迷雾。

当前预览由 JavaScript 参考模型驱动，画面中的迷雾仅用于演示。原生 C++ 核心使用独立的寻路实现，以命令行方式运行。两者共享同一张地图，测试逐步比较命令结果、位置、剩余路径长度与模拟步数。

## 原生版本

VS Code 用户可先运行 `A02 | Check Windows prerequisites` 检查环境。工具齐备后按 `Ctrl+Shift+B` 依次配置、编译和运行 CTest。详情见 [Windows 开发说明](docs/phase-a/A02.md)。

依赖 CMake 3.21 以上及支持 C++20 的编译器。下面的命令在项目根目录的 PowerShell 中执行。先安装 Node.js 20 以上可同时运行参考对照测试。核心本身无外部库依赖。

```powershell
cmake --preset win-x64
cmake --build --preset win-release --parallel
ctest --preset win-release --verbose
"move 24 5", "step", "move 23 11", "stop", "reset" | .\build\win-x64\Release\wi_t01.exe .\scenarios\T01.map
```

每一条非空命令输出一行，依次为模拟步、横坐标、纵坐标、剩余步数和结果。坐标原点位于左上角，从 0 开始。每条 `step` 推进一个模拟步，移动中的单位每步走一格。`move` 改令本身不推进时间。

## 复现检查

```powershell
node tests/reference.test.cjs
node tests/preview.test.cjs
node tools/build-preview.cjs --check
```

修改 `tools/preview`、`tools/reference.cjs` 或地图后，运行 `node tools/build-preview.cjs` 重新生成离线页面。参考测试覆盖所有 510 个目标格，包含 351 个可达格、146 个阻挡格、12 个不可达格和一个起点。传入原生程序路径可比较完整的 7,582 条操作记录。

[Windows 自动化检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)按提交运行。单独通过参考测试不代表原生构建成功。

## 双版本开发

- [旧版主线](https://github.com/michaeljoesue/hostile-takeover-remake-ver.) 继续维护已有版本及工具。
- [首次高清参考快照](https://github.com/michaeljoesue/hostile-takeover-remake-ver./commit/cc5a9952d9c0f41738d921b34b1ab94aaa70210f) 固定用于行为对照。
- [迁移清单](docs/migration.md) 记录已检查的旧版入口、模块顺序和验收方法。

下一阶段计划把选择、地图坐标、视野与小地图接入原生模拟。当前版本只验证单个单位的移动。
