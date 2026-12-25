# T03 开发日志 · 地面移动与指令

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-devlog.md)　·　[档案索引](../README.md)　·　[现行总表](../../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

**2026-12-17　作者确认验收，T03 收尾。** 以 [T03.34 · 17c0050](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/17c0050256dd3b631ae6b853a9166248979b10dc) 为代码基线。验收覆盖当前试场的寻路、混合通行、改令、动态路障及离屏负载。下列 8 项留给后续集成和优化，均保持开放。批次沿用[开发计划](../migration.md)，表示适合复验的时点。

[验收报告](T03-modern.md) · [中文操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.34-play.txt) · [原有试场](T03-acceptance.md) · [构建与测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49998660843) · [持续负载记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717) · [PR #32](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/32)

## 收尾记录

- **T03.31–32　单车寻路。** 固定 OpenD2K Modern 0.0.6 的[原始规划器](https://github.com/OpenD2K/opend2k/blob/b2c0208c63bb4ca3ebdc7d461674f93601dad513/src/game/modern_move.cpp)与地图输入。100 张地图、400 条同起终点路线全部到达。Atlas 有 378 条更短，22 条同长，总长缩短 2.19%。双方都满足本项目连续净空检查的 278 条路线，总长缩短 1.98%。该结果仅适用于单车规划。
- **T03.33–34　车队调度。** 首次千人改令测试在第 4,303 轮只停好 855 个单位。改为提前传递空位后，1,054 轮全部到达。允许互不冲突的队列同时腾位后，缩短至 560 轮。保留了 102 组混合通行回放及默认试场作为回归。
- **T03.34　验收验证。** Windows 通过 22 项逻辑和 4 项窗口测试。原有 678 条 P2、P3 记录一致。离屏 1080p 采样共 489,043 帧，其中 8 帧超过 16.67 毫秒。三档使用不同云端机器，不能据此推算玩家电脑上的帧率。

## 已观察到的改进项

### 01　队尾等待和放行公平性 · T04–T05

先复跑[默认地形和改令试验](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/fleet_test.cpp)。计时按每秒 60 个逻辑步换算，每轮 24 步。下表的等待时间取单个单位最长的一次连续等待。

| 输入 | 全员停稳 | 最长等待 |
|---|---:|---:|
| 默认 500 单位，不改令 | 531 轮 | 50.4 游戏秒 |
| 默认 1,000 单位，不改令 | 744 轮 | 222.4 游戏秒 |
| 种子 101，500 单位改令 | 438 轮 | 62.8 游戏秒 |
| 种子 102，1,000 单位改令 | 560 轮 | 137.6 游戏秒 |

种子 101 的全队完成时间从 521 轮降至 438 轮，但最长等待从 60.0 秒升至 62.8 秒。接入矿车回厂、生产出口排队时，记录等待最久的单位编号、位置、阻挡原因和让路次数。复验时同时比较全队完成时间、等待 P95 和最大值。已知有解的样本应全部到达，保持间距与回放一致。缩短队尾等待的同时若降低通行效率，需把代价单独列出。

### 02　复杂地形的慢查询 · T05、T07

同一套 400 条单车路线测了两次。下表为单次查询耗时，单位为微秒。比较同一行的两种方案，避免混用不同运行环境的数字。

| 运行 | Atlas 中位数 | Modern 中位数 | Atlas P95 | Modern P95 |
|---|---:|---:|---:|---:|
| [报告采样](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49997803717) | 31.8 | 58.4 | 807.7 | 156.7 |
| [验收版本复跑](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49998660843) | 36.2 | 63.4 | 952.1 | 169.5 |

从[固定输入](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/corpus.py)中定位最慢的查询，分别测建图、搜索、障碍检查和缓存复用，另测密集转角下的备用算法。保留完整路线与[独立净空复核](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tools/modern/score.py)。用同机复跑确认 P95 改善，同时满足原有到达、净空和路线长度门槛。当前证据不支持认定整体计算速度领先。

### 03　转弯、跟车与连续驾驶 · T05–T06

Atlas 折点共 2,807 个，Modern 为 2,785 个。车队按路段转向、加速、制动，连续高速过弯仍待验证。用 F1 连续改令、F5 关闸重开、F6 迎面退让，补测贴墙急转和前车急停。记录每车起停次数、最小间距、转向速度和到达时刻。纯画面调整应保持逻辑摘要一致，影响通行的规则需单独标版本并复跑。

## 仍需集成或补测

| 编号及建议批次 | 未覆盖范围 | 复验方式与应保留的证据 |
|---|---|---|
| 04 · T04–T05　作业与战斗 | 矿车目前仅验证移动参数。采集、交货、生产、AI 追击和撤退尚未联测 | 先测两车同厂、满仓恢复、出口堵塞和临时改令。再测射程停车、目标消失和撤退。核对资金流水、目标归属、取消的旧指令和最终停位 |
| 05 · T05、T07　多队互堵 | F6 覆盖两车避让。500 车双向通行另有专用试场。任意地图的多队对冲仍有风险 | 用 F7 加载含死胡同、单格桥和避车处的地图，在测试中安排多队交叉、封路、清障。区分确实无路的 HOLD 和有路却持续不动。保留地图、种子及首个停滞步。清障后应恢复原令或执行新令 |
| 06 · T06　存档与回放 | 10,000 步、120 次恢复来自[四车旧试场](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/t03_acceptance.cpp)。Atlas 目前核对重复执行，尚无对应的完整磁盘续局验证 | 在转向、跟车、退让、等待和待执行改令期间分别保存，跨进程读取。逐步比对位置、车位、放行、命令和摘要，记录首个差异。核对规则版本与旧档隔离 |
| 07 · T07–T08　高清与实机负载 | 当前使用占位图和离屏软件绘制。1440p、4K 各档仅采集 120 帧 | 在相同硬件上接入正式图集、AI、迷雾、战斗和音效。沿用[帧时间方案](A05.md)，每档预热 10 秒、采样 60 秒、重复 3 次。核对 1080p 普通负载帧 P95 ≤ 16.7 毫秒、模拟步 P95 ≤ 8 毫秒。另记 4K 长测、十次重载、显存与内存峰值、真实输入反馈及高刷新率体验 |
| 08 · T08　跨游戏动态对照 | 目前只直接比较单车规划结果。开路与封路各算一次，未比较两套系统中行进的车队 | 统一尺寸、速度、转向、起终点、放行条件、重试和到达容差。对照完成比例、总用时、最长等待、绕行和停车次数。标明无法对齐的条件。数据齐备后再评估车队表现 |

## 后续记录

先从 T04 两辆矿车共用处理厂的场景复查 01、04。每项复验后，在此追加日期、编号、提交、输入、前后数据、结论和证据链接，保留未通过和未测项目。原始 Actions 附件有保留期限，可长期查阅[实测摘要](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-load.csv)、[技术设计](A04.md)及[复测工作流](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/atlas-load.yml)。

### 2026-12-17　01、04 初次集成复查

[T04.1 开发分支](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/33)从两车单厂开始，加入有两辆车在近厂排队的 D02。以 [首个经济实现](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/5daf7cde10c83a77f10e6d838fc85b1291ebde6d) 为起点，修正满仓计时多计一步。内存模型中 D02 自动与手动改派的累计等待分别为 432 和 156 步，收入均为 24。输入、局限与复验命令见 [T04.1 记录](T04.md)。原生检查及大车队、公平性、生产与战斗联测仍待完成，01、04 保持开放。

### 2026-12-18　01、02、04、05、08 在沙盒中复查

**复现。** 在合并版本 e08c173 上，两队各 12、24、36 辆车从缺口两侧对冲。缺口宽 1 至 6 格，每种 6 个起始位置，共 90 局，其中 39 局永久锁死。单向通行 6 局全部正常。8 辆矿车共用一座处理厂时，多出的车堵住厂门，12 辆的收入反而低于 8 辆。

**原因和改法。**

1. 让路只发生在相邻两车之间，队列中间的车无处可退。现在先到的一队把通行权沿队列传下去，挡路的车依次挪进最近的空位，路权保留到对方通过。
2. 矿车在厂门外四格排队，只有排头靠近。厂内的车开始离开，它才进入。
3. 距离场原来把斜走和直走算成同价，整队都在同一个拐点变道，每辆车多等 0.4 格。现在按 7 比 5 计价，并让车在起步时并排变道。
4. 编队原来先停在近处，再一格一格往里挪。现在从最里面开始停。

**结果。** 90 局全部到达。1,000 辆持续改令的 P95 为 1.5 毫秒。24 车过六格闸口的停稳用时由 45 格时降到 40，48 车过三格闸口由 69 降到 48。一座处理厂配 4、8、12 辆矿车，3,750 次更新收入 17,000、22,000、22,000，超过 6 辆后受原版卸货时间限制。同样输入在旧版为 8 辆 27,500、12 辆 22,000。8 辆的收入变低，是因为改用了原版更慢的进出厂时间。两座处理厂 12 辆车由 26,000 升到 42,580。T03、T04、T05 的固定摘要没有变化。

**编号状态。** 08 已有对照，见[行进车队对照](T03-modern.md#行进车队对照)。01、04、05 的已知样本全部通过，任意地图仍可能有未覆盖的情况。02 有改善，P95 仍高于 Modern。03 和 07 没有变化，仍需实机。

### 2026-12-18　补齐与 OpenD2K Modern 的差距

**原因。** 车一次预约到某个格心，预约期间不能改。改令要等这段走完，方向也只能是八个。

**改法。**

1. 车可以停在任意位置，路段按任意角度走，途中可以换成新的一段。新路段确认安全之前，旧路段一直保留，所以任何时候都停得下来。
2. 刹车前几次更新就续上下一段，直行时速度不变。改令立即触发换段。
3. 进入空旷处后，每辆车按自己所在的纵列选最里面的空位，不再一起挤向同一个位置。
4. 行进中多留 3 像素间距，快要刹停时才允许贴近。
5. 只给需要做决定的编队计算距离场，算到最后一辆车就停。
6. 挡路的己方车更早被叫开。
7. 单车规划用分桶队列代替堆，先把可行路线拉紧再搜索，候选墙角四个一组筛选。

**途中修掉的问题。** 去处理厂附近排队的车会占掉门口的车位，让排头进不了厂。改好后一座处理厂配 4、8、12 辆矿车，收入为 17,180、23,280、24,000，原来是 17,000、22,000、22,000。

**结果。** 见[行进车队对照](T03-modern.md#行进车队对照)。另用 80 局随机命令测试，混合 12 类单位、追加路点、巡逻、护卫、强攻、途中放障碍和存读档，每局 2,500 次更新，没有重叠、锁死或续局不一致。T03、T04、T05 的固定摘要没有变化。

**编号状态。** 02 的 P95 与 Modern 持平。03 和 07 仍需实机。
