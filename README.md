# Warfare Incoporated Personal Definitive Remastered Edition

个人自用的 Windows 单人 2D 即时战略游戏，无公开发布或商业化计划。以《红色警戒》（Red Alert）和《沙丘 2000》（Dune 2000）为传统 2D RTS 风格参考，采用固定俯视角、手绘方向精灵和鼠标键盘操作。优先做好移动、滚屏与点选的手感。

旧版保留为操作、任务和资源表现的对照版本。新引擎独立实现，运行时不依赖旧版或参考游戏的数据。

## 试玩 T03.6 · 八方向步兵移动

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-6-infantry-gait) 的最新成功运行下载 **WI-T03.6-Windows-x64**。完整解压后启动 `wi_client.exe`。当前使用原创侦察步兵试验精灵，手绘兵种的方向与触地帧另行验收。

1. **看转向。** 开场四人依次走过八个方向。按 W 重播。看从向东到东北的衔接，注意脚底和选中圈。右侧 L / R 表示支撑脚，亮格表示当前步行关键帧。
2. **看停步。** 途中按 S，已开始的路段走完后回到站姿。静置 4 至 8 秒观察待机。按 R 重置，G 关门，再按 A。受阻时应保持站立，按 G 重新开门后继续行进。
3. **自己操作。** 左键单选或框选，右键移动，Shift + 右键追加路点。空格暂停，Ctrl + 滚轮缩放。F5 切换 4 人和 12 人，F7 切换车辆和步兵。D 会车，C 分队，详见[按键说明](docs/T03.6-play.txt)。

F6 保存，F9 读取，Shift + F9 读上一份有效档。本版单独使用 `%LOCALAPPDATA%\WIEngine\T03.6`。可查看[八方向关键姿势表](docs/phase-a/T03.6-keys.jpg)，试玩包内另附原始 `infantry-keys.png`。

![T03.6 侦察步兵转向东北时的程序画面](docs/phase-a/T03.6.jpg)

## 已确认的 T03.5 · 途中存档与恢复

保留[确认版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ebd7eb693e64fe77f827488f353ed2ea7a24a8f)和[按键说明](docs/T03.5-play.txt)。该版本仍使用独立的 T03.5 存档目录。

![T03.5 读取第 25 步存档后，10 至 12 号车仍在改令中](docs/phase-a/T03.5.jpg)

## 已验收的 T03.4 · 行进中给部分车辆改令

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/73d4f6923b1c7245bef3fc2e577a12d049954304)和[操作说明](docs/T03.4-play.txt)。按 D 看普通会车，按 C 观察 10 至 12 号车改令时其他车辆的通行。

![T03.4 会车途中，10 至 12 号车改往 B 点](docs/phase-a/T03.4.jpg)

## 已确认的 T03.3 · 分步寻路与取消

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/a58bc44b23ee304d3462434aa5dc13014ea3f564)和[按键说明](docs/T03.3-play.txt)。该版跨步搜索时整队暂时停在前一步的末端。

![T03.3 在十二车会车途中改令，显示规划状态和节点计数](docs/phase-a/T03.3.jpg)

## 已确认的 T03.2 · 十二车过窄门

保留[同步规划器版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/5cca387511620df0ce37a7934421bec0dd672992)和[原版操作说明](docs/T03.2-play.txt)。

![T03.2 软件渲染画面，十二辆车在单格窄门会车](docs/phase-a/T03.2.jpg)

## 已验收的 T03.1 · 四车通行

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/672ce627ae3370b992e2bf6de58704fee47ce7e3)与[原按键](docs/T03.1-play.txt)，可单独比较更换规划器之前的通行行为。

![T03.1 对向会车第 32 步，窄门中的探测车和东侧的另外三辆车](docs/phase-a/T03.1.jpg)

## 已验收的 T02.3 · Relay Pass

从 T03.6 按 **F4** 进入多车操作对照模式。[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/62828d826bfc8659370f9cf1296d225540920453)已保留。

1. 拖框选中上方两辆车，按 **Ctrl + 1** 编队。按 **A** 前往东侧，经过拐角时左键点选一辆车。按 **1** 召回两辆，双按 **1** 定位。
2. 按 **Shift** 点击或框选可以增减选择，双击可选画面内同类。右键改令，**Shift + 右键** 追加路点。**S** 停止当前选择。
3. 看粉色 X 信标何时出现在战场与小地图上。离开五格探测范围后，地形保持已探索状态，信标应当消失。
4. 放大地图后用方向键或屏幕边缘滚屏，中键拖图。点击小地图定位。**F** 恢复全图。完整按键见[操作说明](docs/T02.3-play.txt)。

T02.3 给每辆车分配独立落点，途中允许重叠，可用来对比 T03.1 的车距和过门顺序。

![UX01 软件渲染截图，两辆已编队的探测车驶过窄门，信标进入可见范围](docs/phase-a/T02.3.jpg)

## 已验收的 T02.2 · Canyon Pass

按 **F2** 进入单车场景。[T02.2 按键](docs/T02.2-play.txt)与[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ee733ab202280c594099923fd183ab0ed58beff)已保留。

1. 按 **A** 让探测车绕过峡谷，途中按 **B**。封闭区域应显示 NO ROUTE，原有路线保留。到达 A 后显示 30 STEPS。
2. 按 **R** 重置，再按 **I** 切换平滑插值与逐步显示。按 **Tab** 在 1 倍与 2 倍速间切换。
3. 右键指定目标，**S** 停止。**Ctrl + 滚轮** 缩放，中键拖动地图。点击小地图定位，**F** 返回全图。暂停期间仍可移动视角。
4. **F3** 开关帧日志，CSV 写在程序旁边。**Esc** 退出。

单车场景只有一辆默认选中的占位探测车。所有试玩模式均使用程序生成的二维地形与精灵。

![T02.2 软件渲染实测画面，车辆正在绕过峡谷前往 A 点](docs/phase-a/T02.2.jpg)

## Phase A · 源码、构建与技术设计

[开发总表与下一步](docs/phase-a/README.md)　新旧两版单独构建，依靠固定场景验证行为。当前实现包含 T01 移动模拟、T02.1 视口变换、T02.2 单车试玩、T02.3 四车操作、T03.1 窄门通行、T03.2 十二车试验、T03.3 分步寻路、T03.4 行进中局部改令、T03.5 快速存读档和 T03.6 八方向步兵。

| 编号 | 交付物 | 2026-12-14 结果 |
|---|---|---|
| A01 | [旧版源码与数据](docs/phase-a/A01.md) | 已核对两个分支、41 个关卡和 23 个高清包 |
| A02 | [Windows 编译与运行](docs/phase-a/A02.md) | [旧版隔离验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49219147877)及[T02.1 Windows #9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49229166534)通过。新版在 GitHub Actions 编译，T02.2 至 T03.1 已验收 |
| A03 | [OpenD2K 0.0.6 代码对照](docs/phase-a/A03.md) | 已分析两套更新顺序、寻路、经济、AI、画面、音频和存档 |
| A04 | [独立引擎技术设计书 v1.2](docs/phase-a/A04.md) | 已形成设计基线和逐批验收条件。已接入 SDL3 窗口与事件。T03.6 已接入按距离推进的步兵动作 |
| A05 | [游戏流畅度与 PC 操作体验](docs/phase-a/A05.md) | 12 项任务已排入 T02–T08。T03.5 途中存档已确认，T03.6 步兵移动待试玩验收 |

## 当前进度

- **T01 峡谷通行**　[原生程序](src/scenario.cpp)读取[自制地图](scenarios/T01.map)和逐行命令。到达 A 点 (24,5) 需要 30 步。改令至封闭的 B 点 (23,11) 会保留原路径。
- **T02.1 视口**　[接口](include/wi/viewport.hpp)和[实现](src/viewport.cpp)负责窗口与世界坐标双向转换、小地图定位和以鼠标为锚点的缩放。模块只依赖通用坐标类型和 C++20 标准库，既不读取也不推进模拟。
- **T02.2 原生试玩**　[时钟与插值](src/session.cpp)使用整数纳秒，固定逻辑步为 80 ms。窗口通过 [SDL3 事件](src/client/scene.cpp)控制演示，按需记录帧时间。
- **T02.3 多车试玩**　[UX01 地图](scenarios/UX01.map)和[小队逻辑](src/squad.cpp)测试多车指令。窗口根据[上一帧可见位置](src/client/interaction.cpp)做拾取。
- **T03.1 四车通行**　[八方向寻路判定](src/navigation.cpp)和[通行时间安排](src/traffic.cpp)处理不同落点、斜向穿角、让行和动态路障。保留四车通行用例。
- **T03.2 十二车通行**　[车队布局](include/wi/relay.hpp)和[回归测试](tests/convoy_test.cpp)覆盖 A、B 两条路线、六对六会车、途中改令和临时封路。地图仍为 30×17。
- **T03.3 分步寻路**　[任务调度](src/traffic.cpp)按逻辑步继续搜索，支持在计算途中停止、替换、追加和改变门状态。F3 记录搜索序号和每帧扩展数。
- **T03.4 行进中改令**　保留无关车辆的通行安排，按预计接手时刻给改令车辆计算新路线。C 和 D 共用同一个会车场景。
- **T03.5 快速存读档**　[存档模块](src/quicksave.cpp)保存路点、通行与搜索进度。只重建当前搜索，核对无误后替换场景。
- **T03.6 步兵移动**　[步态](src/gait.cpp)由实际路程推进。[试验精灵](src/client/scout.cpp)启动时生成一次。停步、等待和读档由不同场景覆盖。

## 云端构建和测试

打开 [Engine checks](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml) 查看 Windows Release 构建结果。提交到 main 或发起拉取请求时，工作流使用 [CMake 预设](CMakePresets.json) 编译，分别执行十一项无窗口 CTest 和一项 SDL3 测试。审阅代码无需在个人电脑上安装编译器。

| 检查 | 验收内容 |
|---|---|
| [movement](tests/world_test.cpp) | 移动、停止、改令、越界、障碍、同长度路线和错误地图 |
| [reference](tests/reference.cpp) | 独立地从目标反向求距，再按北、东、南、西选路。[对照脚本](tests/replay.cmake)逐行比较真实命令行程序的步数、位置、剩余路径和结果。覆盖 510 个目标格及 7,582 条操作 |
| [viewport](tests/viewport_test.cpp) | DPI、黑边、地图居中、相机限制、分数偏移、往返变换、小地图、锚定缩放和无效输入 |
| [session](tests/session_test.cpp) | 30、60、120、144、165 Hz 合成时序，两档速度、插值端点、暂停、焦点、积欠和重置 |
| [squad](tests/squad_test.cpp) | 画面命中、遮挡顺序、编队、追加路点、探测范围和重置失效 |
| [traffic](tests/traffic_test.cpp) | 同向、对向、急停、开关门、改令、不可达回退和 840 步重复模拟 |
| [convoy](tests/convoy_test.cpp) | 第 143、781 步改令回归、十二车到达和急停、改令、最小间距、重复路线与寻路计时 |
| [gait](tests/gait_test.cpp) 与 [步兵窗口](tests/infantry_smoke.cpp) | 距离与支撑脚、八方向、停步待机、刷新率、选中位置和途中读档 |
| [quicksave](tests/quicksave_test.cpp) | 整队和局部搜索、暂停倍速、路点与开关门、校验与备份、10,000 步对照 |
| [independent](tests/independent_test.cpp) | 12 组局部改令与原会车逐步对照、路径间距、改令替换、追加和路障中断 |
| [dispatch](tests/dispatch_test.cpp) | 分步预算、同步结果对照、取消、追加、关门、失败回退与多刷新率时序 |
| [canyon_window](tests/client_smoke.cpp) 与 [UX01](tests/squad_smoke.cpp) | SDL 虚拟视频驱动与软件渲染，验证事件、像素、定位、改令、T01 第 30 步到达、路障、十二车选择、F4 和 F5 切换、C 演示与 D 对照、存读档及新进程恢复 |

命令行支持 `move X Y`、`step`、`stop` 和 `reset`。地图左上角为 (0,0)。只有 `step` 推进时间，每步最多移动一格。每条有效命令输出一行，依次为模拟步、横坐标、纵坐标、剩余步数和结果。

## 双版本开发

- [旧版主线](https://github.com/michaeljoesue/hostile-takeover-remake-ver.) 继续维护已有版本及工具。
- [首次高清参考快照](https://github.com/michaeljoesue/hostile-takeover-remake-ver./commit/cc5a9952d9c0f41738d921b34b1ab94aaa70210f) 固定用于行为对照。
- [迁移清单](docs/migration.md) 记录已检查的旧版入口、模块顺序和验收方法。
