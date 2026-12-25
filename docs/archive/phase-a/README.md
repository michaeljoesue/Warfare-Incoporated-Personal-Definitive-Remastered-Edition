# Phase A　项目开发总表

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/README.md)　·　[档案索引](../README.md)　·　[现行总表](../../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

**项目定位**　个人自用的传统 2D RTS。开发目标是让作者在 Windows 上独立游玩和制作任务。实时 3D、公开发行和商业化均不在计划内。

**当前阶段**　2026-12-18，[T06.5 自由沙盒](T06.5-Sandbox.md)把 Atlas、矿车交货、科技生产、视野和交战接入同一个 64 × 64 的无 AI 对局。旧项目的规则、动画、高清素材和音效已移植，等待实机验收。[沙盒操作](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T06.5-Sandbox-play.txt) · [中期报告与待办](T06.5-interim.md) · [历代试玩入口](legacy-trials.md)。

**规则基线**　2026-12-18，[T06.5 规则对照](T06.5.md)从 T06 分出，跳过 T06.4。Classic 寻路已删除，只保留由 Atlas 驱动的 Modern 与本机轻坦和总部画面。[试玩操作](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T06.5-play.txt)。

**上一阶段**　2026-12-17，作者确认 [T04 联合试场](T04.md)验收通过。[T05 山脊哨站](T05.md)已验收。T06.1 已验收。[T06 铜河渡口](T06.md)待验收，包含三套移动规则、单图遭遇战、存读档及回放、编队、改键与音视频设置。[中文操作](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T06-play.txt)。保留 [T03 验收报告](T03-modern.md)与[后续课题](T03-devlog.md)。

**早期记录**　已核对源码和参考实现，旧版在 Windows 测试机上经过构建适配后跑通隔离续局。[A05 流畅度与 PC 操作体验](A05.md) 已纳入开发顺序。T02.2 单车试玩已由作者验收。T02.3 四车操作试验已由作者验收。T03.1 四车通行已验收。T03.2 已收到作者确认。T03.3 收到作者确认。T03.4 行进中局部改令已由作者验收。T03.5 途中存档与恢复已由作者确认。T03.6 步兵移动已由作者确认。T03.7 的 24 人会车已由作者确认。T03.8 作为四方向基线保留，已按作者指示进入下一阶段。T03.9 已收到作者确认。T03.10 已收到作者确认。T03.14 和 T03.15 已完成云端构建。T03.16 东侧停车与发车已由作者验收。T03.17 已完成连续改令的云端测试。T03.18 寻路与停车范围已由作者验收。T03.19 双向通行、T03.20 四入口清障、T03.21 车数不均与连续封路已完成云端验证。T03.22 长队等待已由作者验收。T03.23 反复起停已由作者验收。T03.24 单车跟踪与同刻回放已由作者验收。T03.25 框选与编队召回已由作者验收。T03.26 和 T03.27 加入编队通行统计与集合点指令。T03.28 至 T03.30 形成[移动与指令基线](T03-acceptance.md)。

| 工作项 | 完成的证据 | 未覆盖范围 |
|---|---|---|
| [A01 获取并分析现有代码](A01.md) | 两分支差异、关键函数、打包清单、用户测试包数据均已复核 | 静态分析不替代逐关游戏测试 |
| [A02 确认现有游戏编译及运行环境](A02.md) | [校正后 Windows 构建及隔离重启通过](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49219147877)。本机缺项已定位 | 旧仓库原样编译有两类链接问题。旧版窗口与 M 编辑器仍需验证 |
| [A03 对照分析 OpenD2K 与现有引擎](A03.md) | 固定 0.0.6 源码，逐模块分析并设计 D01–D04 差异实验 | T03.31 开始隔离运行其原版寻路核心，未运行第三方战役 |
| [A04 新引擎技术设计书](A04.md) | v1.2 设计基线，含依赖图、数据模型、指令时序、手册界面追踪、存档、性能预算和 T01–T08 验收条件 | 性能数字为目标。设计中标为候选的规则需试玩评审 |
| [A05 游戏流畅度与 PC 操作体验](A05.md) | 12 项任务、对应批次、UX01 操作场景与实机采样方法已写入计划 | 单车插值和镜头操作已接入。四车操作已验收。硬件性能与后续通行规则需单独验证 |

## T02.1 已实现的范围

[视口模块](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/viewport.hpp)使用独立的横纵 DPI 倍率和输出像素矩形。坐标计算保留小数，地图较小时逐轴居中。小地图和战场分别换算。[测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/viewport_test.cpp)覆盖 A04 第 10 节的坐标用例。[T02.1 Windows #9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49229166534) 的三项原生测试均已通过，T01 的 7,582 条命令与独立参考结果逐条一致。

## T02.2 原生试玩 · 已验收

2026-12-14，作者确认通过本轮试玩验收。保留 [7ee733a 的完整源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ee733ab202280c594099923fd183ab0ed58beff)、[Windows 构建与测试记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49232540519)和下方截图，作为后续操作体验的对照。验收范围为 T02.2 单车场景。未提供的硬件、帧率、输入延迟数据仍记为未测。

[试玩说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T02.2-play.txt) · [窗口截图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T02.2.jpg) · [验收方法](A02.md)

1. `wi_session` 使用固定步时钟和相邻位置插值，暂停、失焦及调整窗口不追补停顿时间。两档速度与五组合成刷新时序都在第 30 个移动步到达 A。
2. `wi_client` 使用 SDL3 事件和 2D 绘制。已接入右键改令、中键拖图、缩放、小地图、停止、重置、帧日志和三张可复用纹理。
3. 虚拟视频驱动测试检查实际输出像素。硬件帧时间、高 DPI 显示和鼠标实操另行验收。

## T02.3 多车试玩 · 已验收

2026-12-14，作者确认 T02.3 通过试玩验收。保留 [62828d8 源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/62828d826bfc8659370f9cf1296d225540920453) 与 [Windows 测试记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49234613365)。该场景允许车辆重叠，后续的无重叠通行、性能数字和手感变化需要单独验收。

[UX01](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/scenarios/UX01.map) 具有四辆可选探测车、直角拐弯和一道单格窄门。左键点选、双击、Shift 增减、框选、数字编队、追加路点、平滑滚屏和小地图共用同一视口。按 F2 可切换到 T01 严格模式。[试玩说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T02.3-play.txt) · [信标可见时的画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T02.3.jpg) · [运行记录](A02.md)

## T03.1 四车通行 · 已验收

2026-12-14，作者确认 T03.1 通过。保留 [672ce62 源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/672ce627ae3370b992e2bf6de58704fee47ce7e3)和[最终 Windows 记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49237638924)。验收范围为四车试玩。第 143 和 781 步的新指令均耗尽 32,000 个节点的预算，留给 T03.2 独立回归。

沿用 UX01 地形，四辆车在单格窄门安排通行次序。D 发起对向交换，R 后按 A 让四车向东。途中 G 控制路障，V 比较视觉过弯，F4 返回 T02.3。详见[按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.1-play.txt)与[程序截图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.1.jpg)。

[Windows 自动验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49237230878)中，四车同向 69 步、对向 76 步到达，逐步模拟急停通过。封路后保留目标，开门继续通行。840 步连续改令中有 2 次新路线未排出，详见[测试结果与限制](A02.md)。

## T03.2 十二车通行 · 已确认

2026-12-14，作者回复「OK」。保留 [5cca387 版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/5cca387511620df0ce37a7934421bec0dd672992)和[Windows 最终构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49239734300)作为同步寻路对照。未提供硬件帧时间或逐项手感反馈。

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.2-play.txt) · [会车画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.2.jpg) · [Windows 自动验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49239317863) · [测量方法和结果](A02.md)

- 两次超限都使用 T03.1 出错前的车辆状态重新下令。现在第 143 步扩展 457 个节点，第 781 步扩展 12,458 个节点，均保留有效路点并最终到达。840 步完整回放不再出现未排出的路线。
- 默认十二车。D 让两侧各六辆车交换位置，R 后按 A 或 B 测整队通行，F5 在十二车和四车间切换。切换时会重置地图和编队。T03.1 原构建独立保留。

## T03.3 分步寻路与取消 · 已确认

2026-12-14，作者回复「OK」。保留[当次源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/a58bc44b23ee304d3462434aa5dc13014ea3f564)和[最终 Windows 构建记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49243984651)。该版本需要跨步规划时整队等待，作为后续通行对照。

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.3-play.txt) · [改令时的程序画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.3.jpg) · [Windows 窗口检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49243373466) · [测试方法](A02.md)

每个逻辑步默认最多扩展 3,072 个节点。D 触发十二车会车，P 切换到 256 可放慢计算。在 PLANNING 期间测试 B 改令、S 取消、开关门、暂停与重置。F3 帧日志附带请求序号、门版本和扩展数。

## T03.4 行进中局部改令 · 已验收

2026-12-14，作者确认通过。保留[验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/73d4f6923b1c7245bef3fc2e577a12d049954304)及[最终 Windows 验证记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49250586530)。

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.4-play.txt) · [改令时的窗口画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.4.jpg) · [测试方法](A02.md) · [调度设计](A04.md)

按 D 看普通会车，按 C 看相同起点的分队演示。10 至 12 号车中途改往 B 点。在低预算下，新路线用了 12 个等待步，其间每步都有其他车辆在移动。其余九辆车的通行顺序和到达时间与 D 相同。整队改令、关门和需要协调让行的情况仍可能一起等待。

## T03.5 途中存档与恢复 · 已确认

2026-12-14，作者回复「OK」。保留[确认版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ebd7eb693e64fe77f827488f353ed2ea7a24a8f)和[最终 Windows 验证记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49253512830)。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.5-play.txt) · [读档后的程序截图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.5.jpg) · [测试记录](A02.md) · [存档设计](A04.md)

按 C 启动车队，在 REROUTING 时按空格暂停，用 F6 保存。退出再启动后按 F9，核对 TICK、NODES、位置和编队。暂停时保存的对局需要按空格继续。Shift + F9 可读上一份有效存档。

本轮覆盖四车与十二车、整队寻路和局部改令。只支持本版试验存档。

## T03.6 八方向步兵移动 · 已确认

2026-12-14，作者回复「OK了」。保留[确认版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/02e3fbb52a4f69000ae6cf171a4de9e6b432d968)和[最终 Windows 检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49257940179)。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.6-play.txt) · [行走画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.6.jpg) · [自动对照](A02.md) · [步态设计](A04.md)

开场为四名试验步兵的八向路线。W 重播，S 停止，F5 切换人数，F7 切换单位类型。先看转向时两脚是否连续交替，再看堵停和恢复。暂停、缩放和读档应保持脚步。手绘兵种尚未替换试验图集。

## T03.7　24 人窄门会车 · 已确认

2026-12-14，作者确认通过。保留[确认版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/6cff0a0daf7e035dd8f638626f07d77e76f0e6ab)和[最终 Windows 检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49265607945)。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.7-play.txt) · [会车画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.7.jpg) · [基线与测试结果](A02.md) · [寻路设计](A04.md)

同一张 30 × 17 试验地图上，先测 24 人双向会车、向北或向南拐弯、出发前排入两个路点、行进中追加路点，以及途中仅改令 3 人。X 重开会车，C 重开分流，R 后依次按 A 和 Shift+B 测路点。查看门前等待与出门后的转向。按 W 返回 [T03.6 的已确认场景](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/02e3fbb52a4f69000ae6cf171a4de9e6b432d968)。

## T03.8　500 人窄门压力试场 · 四方向基线

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.8-play.txt) · [试场画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.8.jpg) · [测量报告](A02.md) · [调度设计](A04.md)

A04 的 P2 单向基线已接通。`wi_p2.exe` 将行进中的 500 辆车一次改令，在 128 × 128 地图通过一格宽入口。M 比较连续直行、等待优先和按车流量加权三种规则，P 比较整次与分步搜索。`wi_client.exe` 继续用于手动编组、双向会车、步态和存档。

## T03.9　八方向跟车和过弯 · 已确认

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.9-play.txt) · [试场画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.9.jpg) · [测量报告](A02.md) · [调度设计](A04.md)

P2 使用同一地图、同一批车辆和同一组停车点。新路径允许斜行，直行和斜行分别需要 3 步和 4 步。按 D 切回四方向基线。按 J 观察近景，按 V 对照车头转动与位置平滑。切换画面不会重置队列。

## T03.10　500 人途中改令 · 已确认

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.10-play.txt) · [改令画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.10.jpg) · [测量报告](A02.md) · [调度设计](A04.md)

P2 的八方向模式支持在搜索中、过门中、部分停稳和全队停稳后改令。右键点击主地图或小地图上与出口连通的东侧空地。新命令保留当前路段和累计过门人数，清除旧停车安排。四向基线和原 T03.7 手动场景保持独立。

## T03.11　框选、编组与局部改令

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.11-play.txt) · [分队画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.11.jpg) · [测试记录](A02.md) · [调度设计](A04.md)

P2 的八方向模式支持单选、框选、追加与九组快捷键。局部命令只修改选中车辆的目标。未选中的车仍朝自己的集合点行进，遇到共用路口或停车区堵塞时可能等待或让位。按 A 全选可恢复整队指挥。

## T03.12　分队起步与局部改令

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.12-play.txt) · [起步计时画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.12.jpg) · [逐车对照结果](A02.md) · [预约复用条件](A04.md) · [试玩清单](A05.md)

按 T 查看最近一次有效改令后首车、半数与末车的起步时间。固定场景中，250 辆从密集停车区向北出发，末车起步从 49.84 秒缩短到 44.72 秒，向南从 57.44 秒缩短到 45.76 秒。已分队时，符合条件的入口前车辆和已停稳小队可以更新自己的目标，保留其他车的通行预约。测试分别记录前 48 步受影响人数、等待、改道、换位和让行。

## T03.13　行驶中改道与队尾等待

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.13-play.txt) · [路线点截图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.13.jpg) · [成对回放](A02.md) · [实现细节](A04.md) · [试玩清单](A05.md)

已分队且驶出山口的车辆可以继续沿原预约行驶，同时寻找新路线。按 T 查看 KEPT、REROUTED 和当前选择的预约路线。密集出发时可比较第二条路线。新增三个时点的改令对照、重复回放和极小预算下连续下令的试验。

## T03.14　首次分队的路线交接

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.14-play.txt) · [统计画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.14.jpg) · [逐车对照](A02.md) · [调度设计](A04.md) · [试玩清单](A05.md)

首次分队时，新引擎会检查并接手可以安全保留的旧路线。只改派山口前的车时，先保持原车流，等改派车辆接近入口再切换。按 I 查看交接和过门复用计数。F2 会重开试场并清空编组，可切换到原来的首次分队策略做对照。

## T03.15　混合分队与入口排队

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.15-play.txt) · [Q 面板](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.15.png) · [逐车计时](A02.md) · [调度规则](A04.md) · [试玩清单](A05.md)

P2 增加 F6 和 F7 两个固定的分队场景，分别从第 900、1,400 步开始。按 C，再按空格，观察山口放行和东侧停车。按 Q 可查看本次改令以来的入口累计停车、最长单车停车、西侧和东侧平均等待、让行车数。入口车辆遇到长时间等待时，可以试算另一条路线与另一个车位。原方案保留到第二条路线经过完整安全检查为止。

七组独立混合分队回放中，六组的平均过门延误和全车队到齐时间都缩短，第 640 步下令的一组保持原样。第 900 步分队后全队到齐为 104.96 游戏秒，第 1,400 步为 60.64 游戏秒。两组搜索节点分别增加约 13.5% 和 53.1%，东侧发车等待未降低。

## T03.16　东侧停车与发车 · 已验收

2026-12-15，作者确认本轮试玩通过。保留 [844c2bb 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/844c2bb7337dad20c1235abd26594fa307aa5008) 和 [Windows 测试记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49531462336)。本次验收范围是单入口停车区的让行与发车。实机帧时间未测。

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.16-play.txt) · [E 面板](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.16.png) · [时间与开销](A02.md) · [调度规则](A04.md) · [试玩清单](A05.md)

按 F8 可直接从 500 辆车停稳的场景开始，已选中其中 250 辆。按 C 向北或 N 向南，再按空格。E 面板分别标记等车位、等发车和正在让行的车。按住 Shift 再按 F6、F7 或 F8 可对照 T03.15 的停车规则。

新的调度优先让挡路车辆就近腾出通道，计算候选路线经过各格的时间并避开已预约的路段。北行和南行的全队到齐时间分别从 61.20 和 58.48 游戏秒缩短至 51.44 和 47.44 游戏秒，最远停车距离增加约一格。七组混合分队有六组更早到齐，另一组保持原样。单车最长等待与半数起步用时在个别场景仍有小幅增加。

## T03.17　大分队行进中再次改令

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.17-play.txt) · [U 面板](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.17.png) · [时间与轨迹](A02.md) · [调度规则](A04.md) · [试玩清单](A05.md)

按 F9 重开，250 辆车出发 90 步后暂停，已选中其中 125 辆。按 N 再按空格，观察前往其他目标的车辆是否需要重新排队。Shift + F9 用上一版规则对照。按 1 切换到全部 250 辆，按 3 选择部分重叠的 167 辆。U 面板记录起步、最长连续停车、已有预约和累计寻路开销。

默认 125 辆改派时，其他车辆中额外停车的数量从 120 辆降至 0，全部到齐用时从 63.92 游戏秒降至 59.76 游戏秒。最远停车距离由 17.89 格增至 24.02 格。过门中再次改令的累计搜索节点增加。

## T03.18　寻路重试与停车范围 · 已验收

2026-12-15，作者确认本轮试玩通过。保留 [1b37192 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/1b371923332e8656d037280b251bdf1838b0d852) 和 [Windows 构建及逐车测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49543553461)，作为后续单向通行回归基准。

[试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.18-play.txt) · [L 面板](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.18.png) · [对照结果](A02.md) · [规则](A04.md) · [试玩清单](A05.md)

F10 从过门中的队列开始，F9 和 F11 分别在停车区发车后 90 和 12 步暂停。按 N 和空格改派 125 辆向南。Shift 加对应功能键对照 T03.17。Ctrl 加 F9 保留 T03.16，Shift 加 F6、F7、F8 保留 T03.15。

F9 的改道重试次数从 929 降至 241，最远车位由 24.02 格缩到 21.10 格。F10 累计寻路节点从 301,681 降至 157,228，尚未预约的车在前 48 步内有更多车辆改变了行驶时序。首次发车就使用极低预算时，北行到齐变慢。

## T03.19　两边车队共用一条山口 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-19-two-way) · [试玩按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.19-play.txt) · [P3 近景](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.19.png) · [对照记录](A02.md) · [通行规则](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**，默认青色东行、橙色西行各 250 辆。F2 定位到双方争用入口的时刻。空格继续，G 可以先关闭再恢复放行。B 切换批量，F3、F4 改变双方比例，F5 让西行车队延迟出发。P2 单向试场和原有按键继续保留。

默认每批 16 辆。双方入口都在排队时，上一批完全驶离才换向。支路按等候时间和排队车数决定先后，重点观察长队中是否仍有个别车辆长时间停住。默认回放中，500 辆车在 291.68 游戏秒内全部停稳，队首最长等待为 11.36 秒，单车最长连续停车为 88.56 秒。试场采用固定出发区和停车区，暂不支持手动改令或存档。

## T03.20　四入口、临时封路与恢复 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-20-approaches) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.20-play.txt) · [F7 近景](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.20.png) · [实测对照](A02.md) · [通行规则](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**。F6 使用四入口试场，按 1 至 4 控制各入口，0 同时清障。F7 暂停在 1 号路封闭期间，F8 暂停在四路全封后。按空格继续即可看到自动恢复。G 单独控制中央山口。F1 至 F5 保留 T03.19 试场。

两边各 250 辆。F7 有 16 辆车换了入口，其中 11 辆在封闭期间走了 2 号路，最终到齐用时与无障碍时相同。F8 中 500 辆同时静止 11.28 游戏秒，清障后四路首车均在 0.08 游戏秒内重新进入。路障位置仍限四处，重开计时只计算首车。

## T03.21　车数不均、延迟出发与连续封路 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-21-rolling-closures) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.21-play.txt) · [试场画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.21.png) · [数据对照](A02.md) · [时间表](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**，按 F9 至 F12 选择数量不均、错时出发或两者叠加的四入口试场。按住 Shift 再按同一功能键，使用完全相同的车队与出发时刻，保持四路畅通。F12 和 Shift + F12 都暂停在西行出发前 4.80 游戏秒，空格继续。

F12 中 350 辆东行、150 辆西行。按计划连续切换 12 次路况后，西行车队最大通过间隔从 11.76 增至 17.84 游戏秒。把每批 16 辆调至 8 辆能将该间隔缩至 8.56 秒，但全场停稳推迟 33.28 秒。原有 P3 场景仍可通过 F1 至 F8 运行。

## T03.22　长队里的连续停车 · 已验收

2026-12-15，作者确认本轮试玩通过。保留 [2e12be2 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/2e12be2db59bb91ca0ea7cd811b1833b5e2b395d) 和 [Windows 构建及逐车测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49561648463)，作为后续双向通行与逐车等待的回归基准。

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-22-queue-fairness) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.22-play.txt) · [旧规则画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.22-before.png) · [新规则画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.22.png) · [逐车数据](A02.md) · [汇流规则](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**，先按 **Ctrl + Q**，再按 **Q**。两次都在第 1870 步标记 349 号东行车。按空格继续，按 I 解除标记，再按 I 定位到当前纪录保持者。F9 至 F12 默认使用新顺序，按住 Ctrl 再按功能键可以复查 T03.21。

F9 中，349 号车全程最长一次停车从 146.88 游戏秒降至 25.52 秒。500 辆车中最长一次停车为 55.44 秒，超过 60 秒的车辆从 75 辆减至 0 辆。F9 至 F12 每组 16 次重开均有车进入，两队的停稳时间和同向最大通过间隔保持不变。全队平均累计等待变化很小。入口重开后等首车进入的最长时间，F9 增加 0.48 秒，F10 增加 1.20 秒。额外测试中，F12 每批 8 或 64 辆分别晚 0.40 和 0.80 秒完成，每批 32 辆早 0.40 秒完成。

## T03.23　减少反复起停 · 已验收

2026-12-16，作者确认本轮试玩通过。保留 [c813031 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/c81303180d921f44aaba2c2a0e212b17a7c52cc1) 和 [Windows 构建及逐车测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49576776347)，作为后续起停、等待和同车回放的回归基准。

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-23-stop-and-go) · [按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.23-play.txt) · [旧规则](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.23-before.png) · [新规则](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.23.png) · [逐车数据](A02.md) · [起步规则](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**。按 Ctrl + H 和 H，对照 209 号车在第 2864 步之前的 8 游戏秒。K 切换记录与封路计划，T 重开当前试场并切换起步规则。

F9 至 F12 四组默认试场合计，重新起步由 67,523 次减至 59,734 次，重新起步后只走一格又停车由 62,165 次减至 51,345 次。最长连续停车与 P95 都下降。每组 16 次重开都有车进入。两队停稳时间与最长通过间隔保持不变，平均每车累计等待增加约 0.10 游戏秒。

## T03.24　单车跟踪与同刻回放 · 已验收

2026-12-16，作者确认本轮试玩通过。保留 [a3e2520 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/a3e25206c9f80b554e8c83a41ca1ccf1472f6824) 和 [Windows 构建与回放测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49583056015)，供后续点选、跟随和编队操作回归。

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-24-unit-tracking) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.24-play.txt) · [T03.23 路线](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24.png) · [T03.22 路线](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24-before.png) · [全景](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24-map.png) · [回放核对](A02.md) · [记录方式](A04.md) · [试玩清单](A05.md)

在 **wi_p3.exe** 里按 H 选中 209 号车，按 T 来回对照第 229.12 秒。也可以在 F9 至 F12 点选任意车辆，双击跟随，按 F 看全景。地图标出经过的路线和停车点。切换规则保留观察时刻及之前的手动操作，回放后暂停。F1 至 F8 也支持点选和跟随。

## T03.25　框选、多选与编队召回 · 已验收

2026-12-16，作者确认本轮试玩通过。保留 [f7cda30 验收源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/f7cda30a815607a1a5703a5c7304a57747a16bf9) 和 [Windows 构建与编队测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49588858408)，供后续选择、编队和通行数据回归。

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-25-control-groups) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.25-play.txt) · [两组车示例](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25.png) · [拖框预览](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25-box.png) · [合并选择](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25-union.png) · [回归记录](A02.md) · [设计](A04.md) · [试玩清单](A05.md)

运行 **wi_p3.exe**，按 M 进入暂停的 F9 示例。两组车已按位置选好。按 Shift + 2 合并，Ctrl + 3 保存，I 取消选择，再双击底部 3 号格定位。N 切换白框车，C 跟随，T 在两套规则间保留整组车号和观察时刻。也可在 F1 至 F12 自行框选、追加和保存十组车。选择和编队只用于观察。

## T03.26　同一编队的等待和到达时间 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-26-group-transit) · [读表说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.26-play.txt) · [途中](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26.png) · [完赛](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26-end.png) · [继续播放](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26-live.png) · [逐车数据](A02.md) · [统计方式](A04.md) · [试玩清单](A05.md)

在 **wi_p3.exe** 按 P，查看两套通行规则下同一批车在第 1800 步的进度。按 Shift + P 直接看完赛。点第 1、2、3 格或自己框选另一批车，可随时改看同一刻的其他成员。按 T 切换地图所用的规则。按 U 显示或隐藏统计。

## T03.27　给选中的车辆下达集合指令 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-27-rally-orders) · [操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.27-play.txt) · [预留车位](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27.png) · [途中](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27-run.png) · [到齐](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27-end.png) · [逐车数据](A02.md) · [车位分配](A04.md) · [试玩清单](A05.md)

在 **wi_p3.exe** 中按 D，观察第 1 组的 68 辆车如何从原车流中分出，停到紫旗周围。按空格继续，Shift + D 重开示例看最终结果。按 M 自己选组，右键点击主地图或小地图。只改变同向且尚未进山口的车辆。已进入山口的车辆沿用已分配的车位。

## T03.28 至 T03.30　移动与指令 · 阶段记录

[Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-28-movement-acceptance) · [中文说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.30-play.txt) · [整阶段验收记录](T03-acceptance.md) · [实测数据](A02.md) · [操作清单](A05.md)

- **T03.28**　在 wi_p3.exe 按 Y 预览，移动鼠标可查看[候选车位](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.28.png)或[车位不足](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.28-full.png)。Enter 或右键确认。
- **T03.29**　在 wi_client.exe 按 Z 查看[断路等待](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.29.png)。Ctrl 加右键可在已勘察的空地设置或移除路障。[局部清障](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.29-route.png)后车队保留原目标。存档同时保留路障与未完成的搜索。
- **T03.30**　在 wi_p3.exe 按 E 进入[驾驶试验](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.30.png)，两组参数分别控制车速变化和车距，按 T 切换当前画面。[收队结果](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.30-end.png)同时显示在下方。再次按 E 返回，原试场保持进入前的进度。

## T03.31 至 T03.34　通用地面寻路 · 已验收

- 2026-12-17，作者确认本阶段完成。保留 [T03.34 源码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/17c0050256dd3b631ae6b853a9166248979b10dc)和[验收构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49998660843)为后续回归基线。
- 现有试场的路线对照、混合车队和离屏负载测试已完成。[开发日志](T03-devlog.md)记录后续集成及复验条件。单车路线长度的结论限于固定样本。

## 操作体验如何分批验收

| 开发批次 | 计划里程碑 |
|---|---|
| T02 | A05.01–05、08、09 先接坐标、固定步、帧日志、镜头、缓存、点选和编队。用 UX01 的预录轨迹验证过弯时拖图与点选 |
| T03–T04 | A05.06、07、10、11 接入真实移动。先比较两种画面，再单独试验新通行规则。A05.08、12 复核生产、集合点与操作次数 |
| T05–T06 | 复核手绘步态、设置、编队、规则版本及读档前后的一致性 |
| T07–T08 | 对照已审高清资源、负载与帧时间，完成 A05.12 的两版同机验收。差异和未测条件随结果保留 |

## 维护方式

- 旧版与新版保持独立工作树和用户数据。旧版基准固定到 Git 提交，任何临时构建适配都要随证据记录。
- [迁移清单](../migration.md) 只在独立测试和实际操作比对通过后更新为已迁移。
- [新版检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/core.yml) 负责每次提交至主分支和 PR 的引擎回归。[旧版检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/legacy.yml) 在基准工具发生变化时运行，也可从 GitHub Actions 手动启动。两个程序不相互链接。
