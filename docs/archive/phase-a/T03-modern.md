# T03.34 评审报告 · 通用地面寻路与同屏负载

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-modern.md)　·　[档案索引](../README.md)　·　[现行总表](../../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

**2026-12-17，作者确认 T03.34 通过阶段验收，T03 已收尾。** [开发日志](T03-devlog.md)记录 8 项遗留课题和复验条件。

本次验收覆盖 Atlas 的移动功能、单车路线与离屏负载。 同一批静态输入上，Atlas 的折线路程短于 OpenD2K Modern。路线总长缩短 2.19%，中位查询更快。P95 查询在 2026-12-18 的后续修改后与 Modern 持平。行进车队的同条件对照已在 T06.5 阶段补上，见[行进车队对照](#行进车队对照)。实机性能和完整对局的结论留待集成复验。

[Windows x64 构建入口](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-31-modern-navigation) · [中文操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.34-play.txt) · [既有场景](T03-acceptance.md) · [算法与边界](A04.md) · [样本摘要](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-load.csv)

下载最新成功构建的 **WI-T03.34-Windows-x64**，完整解压并启动 **wi_atlas.exe**。T03.31 冻结标准和对照输入，T03.32 加入通用单车规划，T03.33 加入混合车队，T03.34 集成试玩与高负载复测。

### 建议先做的五个操作

| 入口 | 操作 | 核对 |
|---|---|---|
| F1 | 右键更换终点，L 切换路线 | 直路直接驶入，绕开墙角。命令在当前路段结束时生效 |
| F3、F4 | 右键改令，Tab 加速，左键点队尾 | 500 或 1,000 人车经过多个缺口，分配独立位置。注意等待是否能接受 |
| F5 | 断路后按 G，稍后按 H | 全封保留目的地，开放后重新通行。当前路段被占时关门应拒绝 |
| F6 | R 重开会车 | 观察一辆车退让，另一辆车驶过，再确认两辆抵达对侧 |
| F7 | 载入 atlas.map，Ctrl 加右键改墙 | 空地可增减障碍，车辆及当前路段受保护。再按 F7 重读原图 |

2026-12-17 起沿用 [T03.30 的全部回归](T03-acceptance.md)，并以超越 [OpenD2K Modern 0.0.6](https://github.com/OpenD2K/opend2k/blob/b2c0208c63bb4ca3ebdc7d461674f93601dad513/src/game/modern_move.cpp) 为目标。先固定输入、判据与版本。每项单独判定。缺少可比数据时保留为未测，禁止用单项胜出代替综合结论。

## 1　同图实测的首项门槛

- 比较地面车辆的静态路线。100 张 48×36 地图，每张四个方向各一条路线。种子 1–80 用于开发，81–100 单列，复验保持不变。矩形障碍、交替缺口、散障、院落四类等量。所有起终点连通。逐格校验地图输入。全量输出，保留失利和无效样本。
- 在隔离的无界面进程内编译上游指定提交的原版 d2k_core，用其测试接口调用 modernPlan。上游每段 16 个路点的上限按实际终点续算，禁止截短。两边使用同一份空置地形、32 像素格子、相同格心起终点。无游戏素材、单位占用、转向耗时或提前停车。上游代码和二进制不随包分发。
- 比较从起点到目标的折线总长度，单位为格。双方每段另按半宽 10 像素的轴对齐方形做连续扫掠检查。与墙相切可接受。独立检查比离散采样严格，不能据此推断原游戏发生实际穿墙。记录路径折点、无效和未完成。双方都合格的样本单独比对，不能因排除样本而只报有利口径。
- 本版必须 400/400 到达且扫掠合格。两边必须全部到达。全量及共同合格集的总长度均须至少缩短 1%，共同合格集不少于 200，胜数多于负数。最后 20 张共同合格路线总长也应更短。独立程序复算。此门槛只允许宣称指定样本下路线更短。

## 2　移动与同屏门槛

- 通用地面路线支持不同宽高、任意障碍布置、孤岛、窄路、障碍增删和重新下令。动态路障与车辆重叠时拒绝。完整断路保留命令，恢复后继续。空地、斜角和窄门检查全程间距。验证双向会车、让路、跟车、制动、转向与重规划。
- 同一场景混合步兵、轻车、重车和矿车的移动参数。100 张地图测试混合通行，100、500、1,000 单位均测改令和到达。已知有解的样本必须全员到达，零穿墙、零重叠，重复输入结果一致。额外记录等待与运行开销。10,000 步读档对照继续保留。未证实通用无死锁，必须标出能力边界。
- 1080p 全景实际绘制 100、500 个单位，目标 60 Hz，帧间隔 P95 ≤ 16.7 ms，模拟步 P95 ≤ 8 ms。1,000 单位另测上限。每档预热 10 秒，连续记录 60 秒，重复三次。分别记录静止、半数移动、全员移动及改令。报告实际可见数、运行平台、帧分布、最慢帧和超预算比例。软件绘制和实机结果分开。1440p 与 4K 记录压力样本。
- 真实硬件、正式高清素材、作战与经济联动、原游戏操作手感按 A05 集成验收。同机动态车队对照必须匹配车速、车宽、放行条件与完成口径。无对照时不可宣布全面领先。实机数据及尚未覆盖的场景继续单列。

## 3　与 OpenD2K Modern 的实际对照

[完整构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717) · [双方路点与逐条 CSV](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717/artifacts/17089613137) · [混合车队及原有回放](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717/artifacts/17088789822) · [预先固定的判据](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/92dd15f88aa7adc1aff1ae30a67a01063f7f8fca/docs/phase-a/T03-modern.md)

### 单车路线

使用上游提交 `b2c0208` 的原始车辆规划代码。每组比较相同地图、起终点下的折线长度。长度越短越好，误差不超过百万分之一格记为平局。下表单位为格，胜负相对于 Atlas。

| 样本 | 数量 | Modern 总长 | Atlas 总长 | 缩短 | 胜 / 平 / 负 |
|---|---:|---:|---:|---:|---:|
| 全部 | 400 | 25,377.92 | 24,821.81 | 2.19% | 378 / 22 / 0 |
| 两边均满足连续净空 | 278 | 18,075.72 | 17,718.08 | 1.98% | 256 / 22 / 0 |
| 后 20 张中共同合格 | 53 | 3,633.60 | 3,560.85 | 2.00% | 48 / 5 / 0 |
| 矩形障碍 | 100 | 5,156.37 | 5,076.58 | 1.55% | 100 / 0 / 0 |
| 交替缺口 | 100 | 10,053.79 | 9,824.64 | 2.28% | 78 / 22 / 0 |
| 散障 | 100 | 4,937.75 | 4,769.70 | 3.40% | 100 / 0 / 0 |
| 院落 | 100 | 5,230.02 | 5,150.88 | 1.51% | 100 / 0 / 0 |

**路线门槛通过。** 两套规划器都到达 400 个目标。Atlas 的 400 条返回折线全部通过连续净空复核，Modern 有 278 条符合本项目复核口径。上游的规划器采用离散采样、返回格心路点，Atlas 允许在格内选择转角。两者有相同起终点和地形，允许的路点位置有差异。这是两个完整规划方案的比较，无法把收益单独归因于 A*。折点数 Atlas 为 2,807，Modern 为 2,785。路线缩短并未减少转弯次数。

### 改道与耗时

另取 100 张有两处缺口的地图。开放直路时总长均为 3,857 格。关闭近处缺口后，从相同起点再次规划。100 条绕行路线均到达，Atlas 总长 6,029.53 格，Modern 为 6,146.34 格，缩短 1.90%。共同合格的 40 条缩短 1.77%。这是地形改变前后的重复规划，没有模拟参考游戏中车辆在途刹车或集体让路。

下面是同一 Linux 作业、两个独立进程中一次测量的单次查询耗时，单位为微秒。双方均不计地图和规划器构造、进程启动及文件读写。主样本每张地图连查四次，允许保留地图缓存。机器负载会变化，绝对时长不作跨机承诺。

| 方案 | 输入 | 中位数 | P95 | 最慢 |
|---|---|---:|---:|---:|
| Modern | 固定地图 400 条 | 58.4 | 156.7 | 193.0 |
| Modern | 开路与封路 200 条 | 44.3 | 103.7 | 119.1 |
| Atlas | 固定地图 400 条 | 31.8 | 807.7 | 1756.9 |
| Atlas | 开路与封路 200 条 | 37.2 | 254.1 | 297.3 |

**较慢的查询仍有差距。** [第一轮计时](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49996583722)中，Atlas 主样本的 P95 为 6,759.1 微秒。用已有可行路线限制搜索范围，改用整数裁剪连续检查障碍后，路点总长保持不变。另对 40,000 段随机线段逐条正反验证，与独立的分离轴判定一致。复杂地形下的 P95 仍高于 Modern，因此不判为计算速度全面领先。群体调度使用共享距离场，不能把单车查询时间直接乘以人数预测一帧耗时。

### 行进车队对照

2026-12-18 补测，T06.5 阶段。两边收到同一张 64 × 64 地图、同样的车和终点，速度都是 16 次更新走一格。[计分程序](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/convoy.hpp)只读车的位置，两边共用一份。[场景](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/convoy.py)分两组，一组是 84 个手工设计的空地、闸口、对冲、交叉、堵口、蛇形和废墟，另一组是 60 张随机地图，没有用来调参。每次云端构建都会重跑。

Modern 的车斜向行驶最多快 41%，这是沙丘 2000 的规则。本工程按旧项目保持地面速度。因此除了总用时，还列出“总用时 ÷ 同一辆车独自行驶的用时”，数值越接近 1，拥堵损失越小。用时只统计双方都全员到达的场景，单位为直行一格的时间。

| 场景 | 全员到达 Atlas / Modern | 到达车辆 | 总用时 | 相对独行 | 最长等待 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 空地 8 | 8 / 8 | 170 / 170 | 391 / 440 | 1.026 / 1.196 | 3 / 21 |
| 单向闸口 24 | 24 / 24 | 672 / 672 | 1087 / 1484 | 1.358 / 1.870 | 37 / 56 |
| 对冲 30 | **30 / 11** | 1440 / 449 | 532 / 1371 | 1.602 / 4.143 | 102 / 421 |
| 交叉 6 | 6 / 6 | 288 / 288 | 356 / 553 | 1.240 / 1.903 | 9 / 48 |
| 堵口 4 | 4 / 4 | 72 / 72 | 185 / 205 | 1.511 / 1.683 | 11 / 13 |
| 蛇形 4 | 4 / 4 | 84 / 84 | 1461 / 1487 | 1.068 / 1.107 | 7 / 55 |
| 废墟 8 | 8 / 8 | 320 / 320 | 569 / 720 | 1.278 / 1.622 | 9 / 29 |
| 合计 84 | **84 / 65** | 3046 / 2055 | 4582 / 6260 | 1.226 / 1.696 | 102 / 421 |
| 随机地图 60 | 60 / 60 | 1802 / 1802 | 3516 / 3768 | 1.113 / 1.327 | 14 / 36 |

Modern 的车会互相穿叠，近距离样本里有 0.43%（随机图 0.14%）中心距不足 0.6 格。Atlas 为零。

**结论　车队通行和改令响应超过 OpenD2K Modern，七类场景和随机地图的总用时全部更短。** 上一轮列出的六项落后处理如下。

| 上一轮落后的地方 | 现在 |
| --- | --- |
| 行进中改令 | 车在原地转向，不再走完已承诺的路段。半路召回 1、12、24 辆，平均 0.29、0.30、0.31 格时后开始往回走，Modern 为 0.81、0.85、1.08。最慢的一辆为 1.0，Modern 为 8.0 |
| 车队只走八个方向 | 沙盒里所有移动单位都以任意角度行驶 |
| 转弯和加减速 | 边走边转，小弯不减速，大弯减速，掉头重新起步。步兵和轻车起步快，重车和矿车较慢 |
| 单车慢查询 | 同机 P95 由约 410 微秒降到 170 至 173，Modern 为 173。中位数 13 对 61。400 条路线逐点不变。最慢的一条约 390，仍高于 Modern 的 212 |
| 拥堵损失偏大的场景 | 144 个场景里由 16 个减到 5 个，见下 |
| 每步计算量 | 最忙场景的 P95 由 0.77 降到约 0.55 毫秒。Modern 普通场景约 0.08，拥堵时 1.94 |

**上一版这里把改令响应的两列写反了。** 当时 Atlas 是 0.84，Modern 是 1.08，Atlas 原本就不落后。本轮用两边的程序分别重跑后更正。

仍不如 Modern 的地方：

1. 相对独行的损失有 5 个场景更大。空地 12 车 1.01 对 0.97，两格闸口被己方停车堵住 1.55 对 1.44，随机图 9、19、45 号差 3% 至 5%。阈值附近的几张图会随机器和小改动进出名单。
2. 普通场景每步计算量约为 Modern 的六倍。每 80 毫秒更新一次，占用不到百分之一。
3. 单车查询最慢的一条。只影响单独规划，沙盒里的车队不走这条路径。
4. 1,000 辆车持续改令时，Atlas 每步 P95 由 1.5 升到约 3.7 毫秒，这是边走边重新选路的代价。预算为 8 毫秒。

**适用范围。** 以上针对自由沙盒。铜口遭遇战（SKIRMISH）仍按整格路段行驶，对局摘要不变。

## 4　混合地面交通

[500 人车行进与排队](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-500.png)

[混合试验代码](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/fleet_test.cpp)每轮从实际起点、目标和半径独立计算任意两车之间的最近距离，复核路段净空及不同单位的落点。轮内所有单位使用相同的单调进度曲线，可检查连续运动而不漏掉两帧之间的穿越。100 个种子各带 100 人车，另外两个种子各带 500 和 1,000 人车。每组 50 步后连续两次改令，再发一次越界指令。每组从头复跑比对逐轮累计摘要。Windows Release 和 Linux AddressSanitizer、UndefinedBehaviorSanitizer 分别运行。

| 地图与指令 | 结果 |
|---|---|
| 100 个随机种子，步兵、轻车、重车、矿车各占四分之一 | 100 组全部停齐，重复结果一致 |
| 种子 101，500 单位 | 438 轮停齐，最长连续等待 3,768 步，即 62.8 游戏秒 |
| 种子 102，1,000 单位 | 560 轮停齐，最长连续等待 8,256 步，即 137.6 游戏秒 |
| 默认地形，100 / 500 / 1,000 单位，不改令 | 94 / 531 / 744 轮全部到达，最长连续等待分别为 4.8 / 50.4 / 222.4 游戏秒 |
| 两辆重车迎面进入单格通道 | 一方退至避车处，双方抵达对侧 |
| 混合 24 单位，双门封路、只清一门 | 保留目标，重新通过，全部到达 |
| 上一版四车模拟 | 10,000 步、120 次恢复一致。该存档回归只覆盖原有试场 |

**实际修正**　首轮 1,000 单位测试在第 4,303 轮只停好 855 个单位。队首被已停车队挡住，远处车辆仍在移动，导致车队迟迟没有开始腾位。改成在远处来车的同时让前排传递空位，同一输入在第 1,054 轮完成。再让不共用车辆和空位的队列在同一轮腾位，从 [1,054 轮](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997285503)减到 560 轮，用时减少 46.9%。每轮 24 步，即 0.4 游戏秒。未延长测试截止时间。500 单位改令组也从 521 轮减少到 438 轮，但最长单次等候从 60.0 增至 62.8 游戏秒。

**仍需关注**　最长等候尚长。满足可达性与间距判据，不代表车队已经足够流畅。遇到没有回避空间的互堵局面允许报告 HOLD。测试以一个共同目的地为主，迎面会车和以往 500 车双向调度有独立场景。不能从这些结果推断所有自制地图、任意多队对冲或敌我混战均无永久堵塞。

| 单车折线 | 双门恢复 | 1,000 单位全景 |
|---|---|---|
| [单车绕障](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-route.png) | [打开上门](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-gate.png) | [压力试场](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-1000.png) |

## 5　同屏绘制与模拟时间

[Windows 原始运行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717) · [51 行完整摘要](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-load.csv) · [采样程序](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/atlas_load.cpp) · [复测工作流](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/atlas-load.yml)

在 Windows x64 Release 上使用 SDL 3.4.22 离屏软件绘制。三台虚拟机各见两个逻辑处理器，100、500、1,000 人车分别使用 Intel Xeon Platinum 8573C、AMD EPYC 9V74、Intel Xeon Platinum 8370C。各档机器不同，不能从表中推断单位越多越快。每帧检查所有单位中心都在画面内并逐个绘制。缓存地形，绘制占位单位、车头标记、当前路径、旗帜和界面。采样提交为 [40e1c2b](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/40e1c2bb451306a84a2e5423b9ce067cef9221e0)。可下载同一提交的逐帧 CSV，或用独立工作流重新采样。

### 1080p 持续负载

每档预热 10 秒，连续记录 60 秒，独立重复 3 次。每次完整样本含静止、半数平移、全体平移、拥堵改令各 15 秒。前两种移动负载让队形整体来回平移，每步执行地形和车距检查。最后 15 秒用混合参数过障碍，每秒改令，全员可见，部分车辆排队。样本含场景切换。逻辑每秒推进 60 步，绘制不限速。

按档累计帧数和超预算次数，分位数取三次中最差的一次。单位为毫秒。帧间隔为连续两次完成软件绘制的间隔，超预算指超过 16.67 毫秒。模拟步含大量轻量的插值推进，重规划集中在每 24 步一次的轮次交界处，请同时看最慢一步。

| 人车数与逐帧 CSV | 总帧数 | 帧 P95 | 帧 P99 | 最慢帧 | 超预算帧 | 模拟 P95 | 最慢模拟步 |
|---|---:|---:|---:|---:|---:|---:|---:|
| [100](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717/artifacts/17090116171) | 191,642 | 1.547 | 1.665 | 32.064 | 5 | 0.002 | 0.447 |
| [500](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717/artifacts/17089349133) | 214,557 | 1.056 | 1.620 | 8.066 | 0 | 0.004 | 1.976 |
| [1000](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717/artifacts/17089931771) | 82,844 | 3.363 | 3.964 | 36.935 | 3 | 0.011 | 6.159 |

各场景单独取最差一轮 P95。

| 人车数 | 静止 | 半数移动 | 全员移动 | 拥堵改令 |
|---|---:|---:|---:|---:|
| 100 | 1.532 | 1.589 | 1.567 | 1.602 |
| 500 | 1.113 | 1.070 | 1.057 | 1.063 |
| 1000 | 3.314 | 3.490 | 3.534 | 3.216 |

**判定**　100 和 500 人车均满足离屏 P95 预算。1080p 共记录 489,043 帧。100 人车有 5 帧、1,000 人车有 3 帧超预算。500 人车本轮没有超预算帧。没有足够证据把长帧归因于模拟或宿主调度。1,000 人车通过容量试验。实际 GPU、显示同步、手绘图集上传、战斗特效及输入到屏幕发光的延迟均未测。不要将毫秒数换算为玩家实际帧率。

### 高分辨率短测

每档另预热 1 秒后记录 120 帧。车辆和画面渲染与 1080p 共用代码。以下只说明全尺寸输出能完成，未测 4K 长期内存和纹理峰值。

| 人车数 | 1440p P95 | 最慢 | 超预算帧 | 4K P95 | 最慢 | 超预算帧 |
|---|---:|---:|---:|---:|---:|---:|
| 100 | 2.431 | 19.882 | 1 | 8.327 | 37.419 | 1 |
| 500 | 1.370 | 12.785 | 0 | 6.100 | 39.318 | 1 |
| 1000 | 5.046 | 13.241 | 0 | 9.837 | 37.334 | 1 |

**复测**　解压后在可写目录运行 `wi_atlas.exe --load 500`，可替换为 100 或 1000。保留每次生成的 atlas-frames.csv 和 atlas-steps.csv，下一次会覆盖。汇总 CSV 的 phase 为 −1 时是整段，0–3 对应上述四阶段。peak 为获准移动的最大数量。order95 计至发令帧绘制完成，不含车辆等到下个路段的时间。它还可能包含切换地图和创建缓存的成本。

## 6　复核与边界

- 源码中保留[地图生成器](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/corpus.py)、[原版适配](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/reference.cpp)、[本版适配](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/atlas_routes.cpp)、[独立裁剪与计分](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/score.py)、[改道对照](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/diversions.py)与[自动工作流](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/core.yml)。主对照先锁定脚本，再实现算法。构建检查固定输入和上游路点文件的 SHA-256，发现变化时停止。测试进程编译指定版本的上游游戏逻辑，未读取原游戏文件。
- 路线包中 maps.txt 是输入，modern.txt 与 atlas.txt 逐行保存地图编号、查询编号和路点像素坐标。routes.csv 是长度和净空判定。另有 changed-maps.txt 和 diversions.csv 对应封路。modern.csv 与 atlas.csv 记录每次查询的地图编号、查询编号和纳秒，带 changes 的文件对应第二批地形。
- 轨迹包中的 t03-fleet.csv 保存各图的轮数、跟车和让位次数、非轴向移动数、最长等待与摘要。与 t03-checkpoints.csv 的 10,000 步存档实验分开解读。帧日志只采集测试数据，无用户输入内容。
- 结论仅适用于这些输入和本试场的移动规则。跨游戏车队对照仍需统一车辆尺寸、转速与最高速度、出发条件、终点容差和重试规则。正式手绘资产、战斗、采矿、4K 长测、真实鼠标与 GPU 在集成阶段另验。
