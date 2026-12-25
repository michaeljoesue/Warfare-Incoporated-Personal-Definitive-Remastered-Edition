# 历代试玩与回归索引

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/legacy-trials.md)　·　[档案索引](../README.md)　·　[现行总表](../../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

[回到首页](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/README.md) · [中期报告](T06.5-interim.md) · [阶段总表](README.md)

以下说明按各次交付时的版本记录，历史构建链接可能过期。当前六个早期试场程序、外部地图、截图和样本在独立的 **WI-T06.5-Regression-Windows-x64** 中。当前游戏入口和两个规则配置都在 **WI-T06.5-Sandbox-Windows-x64** 的 wi_front.exe 中。

## T06 · 铜河渡口（历史版本）

[下载 Windows x64 试玩包与云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/35) · [中文操作](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T06-play.txt) · [设计及复验](T06.md)

完整解压 **WI-T06-Windows-x64**，运行 **wi_front.exe**。选 **PLAY → SKIRMISH**。默认八方向，点击一次 **ROUTES** 可体验 **CONTINUOUS** 连续驾驶，然后选 **START**。我方在西侧，电脑在东侧。占领河上的两座油井能增加收入，摧毁敌方基地即可获胜。

1. 暂停时按 C 开启自动生产，分别选上、下两辆车，右键点对应的油井。
2. 空格开始。约 9 秒后按 A、F 发起进攻，新车出厂后可再次全选和进攻。
3. F6 快存、F9 快读。Esc 打开局内菜单，选择三个存档位置或查看上一份备份。F5 重播指令。
4. 主菜单通过 PLAY → STORY MISSION → STORY 进入 T05 四个任务。任务档和遭遇战档分开。
5. Shift 加右键追加路点。OPTIONS 可改键、设置音量、预览窗口尺寸和全屏。T06.1 的有效存档仍可读取。

[铜河渡口的连续驾驶和追加路点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T06-drive.png)

## T05 已验收 · 山脊哨站

[Windows x64 构建记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft05-1-relay-defense) · [试玩包与复验记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/34) · [中文按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T05-play.txt) · [验收报告](T05.md)

下载 **WI-T05-Windows-x64**，完整解压并运行 **wi_watch.exe**。开局暂停。

| 场景 | 快速开始 | 观察重点 |
|---|---|---|
| F3 双山口（默认） | D 布防，空格开始 | 电脑采矿、生产、集结后兵分两路。三波共 12 人。M 切换雷达和战报 |
| F4 前哨争夺 | D 布防，B 派侦察兵，空格开始 | 在 18 秒内接通前哨，获得额外视野并守住中继站 |
| F1 交货触发 | D 布防，空格开始 | T04 的首笔入账触发两波进攻 |
| F2 手动开关 | 空格开始，G 切换 | 比较开关前后存读档，核对出兵时刻和数量 |

左键点选或拖框，右键移动或集火。F5 重看本局，F6 保存，F9 读取。Tab 切换倍速，R 重开，N 更换种子。

[前哨接通后的雷达与视野](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T05-uplink.png)

## T04 已验收 · 矿车交货与基地生产

Windows 试玩包 **WI-T04-Windows-x64** 完整解压后打开 **wi_depot.exe**。在 F3 按 D、W 依次放置发电机和仓库，按 B 在下方琥珀色地块放工厂。完工后右键点蓝色集结区，Shift + T 下五辆侦察车。F1、F2 保留两车单厂和双厂改派场景。

[中文操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T04-play.txt) · [验证条件](T04.md) · [构建记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft04-1-ore-delivery)

## T03 已验收 · Atlas 通用地面移动

2026-12-17，作者确认以 T03.34 结束本阶段。[开发日志](T03-devlog.md)记录验收基线和 8 项后续课题，涵盖慢查询、车队等待、连续驾驶与集成复验。

[Windows x64 试玩包入口](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-31-modern-navigation) · [验收标准与对照结果](T03-modern.md) · [中文按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.34-play.txt)

在最新成功运行中下载 **WI-T03.34-Windows-x64**，完整解压后打开 **wi_atlas.exe**。按 F1 看单车路线，F3 看 500 人车，F4 看 1,000 人车。右键更换目的地。F5 按 G 开门，F6 看两车退让，F7 载入 atlas.map。其余三个程序与旧操作说明继续随包提供。

[500 人车通过多道障碍](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/atlas-500.png)

## T03.30 移动与指令基线

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-28-movement-acceptance) 的最新成功运行下载 **WI-T03.30-Windows-x64**，完整解压。新包内保留了这版的 T03.30.txt。以下三项可单独试玩。

| 入口 | 操作 | 观察重点 |
|---|---|---|
| **wi_p3.exe** | **Y** 预览 68 辆车的车位，**Enter** 确认，**空格**继续。也可右键主地图或小地图 | 空框表示候选位置。紫旗出现后指令生效。车位不足时保留原令 |
| **wi_client.exe** | **Z** 试验断路，按住 **Ctrl** 右键移除右边的路障 | 车队绕开剩余障碍，沿原目标前进。可用 F6 保存、F9 读取 |
| **wi_p3.exe** | **E** 进入 24 车驾驶试验，**T** 切换参数，**G** 控制放行，再按 **E** 返回 | 加速、过弯、停车和跟车距离。两套参数同时运行，原 500 车试场暂时冻结 |

| 预览集合点 | 清障后绕行 | 驾驶试验 |
|---|---|---|
| [第 1 组的车位预览](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.28.png) | [四辆车绕过剩下的一处路障](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.29-route.png) | [两队交替通过单车道](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.30.png) |

[整阶段验收记录与范围](T03-acceptance.md) · [按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.30-play.txt) · [实现与约束](A04.md) · [原有 500 车单向试场](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.18-play.txt)

## 试玩 T03.27 · 指挥编队到集合点停车

在 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-27-rally-orders) 中打开最新成功运行，下载 **WI-T03.27-Windows-x64**。完整解压后运行 **wi_p3.exe**。

按 **D** 载入暂停的示例。第 1 组的 68 辆东行车接到指令，目标在右上方紫旗附近。按**空格**看它们依次穿过山口，驶向预留车位。**Shift + D** 会重开这个示例并直接显示最终结果。

| D · 下令后 | Shift + D · 到齐后 |
|---|---|
| [紫旗周围的预留车位](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27.png) | [第 1 组在新集合点停车](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27-end.png) |

- 自己下令时，按 **M** 进入编队练习，点击底部的 **1** 或 **2** 号格。在主地图或小地图上**右键点空地**。东行选右上方，西行选左下方。
- **SENT** 是接令车数，**SKIPPED** 是跳过的车数。已进山口的车辆保留原目标。空地不够时会显示 **NO ROOM**，整次改令取消。
- **I** 清空选择，车辆继续行驶。**R** 重开并清除指令。**Tab** 调速。

[中文试玩说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.27-play.txt) · [途中画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.27-run.png) · [逐车核对](A02.md) · [试玩清单](A05.md)

## 试玩 T03.26 · 同一组车什么时候到齐

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-26-group-transit) 的最新成功运行下载 **WI-T03.26-Windows-x64**。完整解压后运行 **wi_p3.exe**。

按 **P** 暂停在第 144.00 游戏秒。两行显示同一批 105 辆车的平均等待、最长停车、通过山口和停到车位的进度。箭头指向地图正在展示的一行。按 **T** 交换地图上的通行规则，表格顺序保持不变。

| P · 途中 | Shift + P · 完赛 |
|---|---|
| [同刻对照两套规则下的通行进度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26.png) | [核对同一编队最后过山口和到齐的时刻](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26-end.png) |

- 点底部的 **1、2、3 号格**，分别看 68 辆东行车、37 辆西行车或全部 105 辆。也可以重新框选，表格会按新车号计算两行。
- **Shift + P** 重开同一示例并跑到结束。**ALL OUT** 是该组最后一辆车驶出山口的时刻，**ALL IN** 是全部停到目标车位的时刻。未发生的事件显示横线。
- **U** 显示或隐藏统计。**F9 至 F12** 选车后按 **T** 可做同刻对照。空格继续播放后，表格只保留当前进度。按 **T** 可重新对照。

[按键与读表](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.26-play.txt) · [实时画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.26-live.png) · [逐车核对](A02.md) · [试玩清单](A05.md)

## 试玩 T03.25 · 在 500 辆车中框选和召回编队

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-25-control-groups) 的最新成功运行下载 **WI-T03.25-Windows-x64**。完整解压，运行 **wi_p3.exe**。

按 **M** 暂停在山口两侧都有车辆的时刻。点击底部的 **2** 号格，再按住 **Shift** 点击 **1** 号格，把 68 辆东行车与 37 辆西行车合成一组。确认面板显示 **SELECTED 105**，按 **Ctrl + 3** 保存，按 **I** 清空当前选择，再双击 **3** 号格找回刚才那批车。

| 左键反向拖框 | 两组合并后保存到 3 号格 |
|---|---|
| [松手前的选框及命中数量](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25-box.png) | [组合后的车数、行驶方向和当前观察车](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25-union.png) |

- **左键拖框**选取框内车辆。**Shift + 单击**逐辆增减，**Shift + 拖框**追加，**A** 选中全场 500 辆。
- **Ctrl + 数字**保存，**Alt + 数字**召回，**Shift + 数字**合并。按住 Alt 快速连按两次数字可定位。单按 **1 至 4** 和 **0** 仍控制路障。
- **N** 切换白框车，**C** 跟随，**L** 查看轨迹。在 F9 至 F12 选车后按 **T** 切换规则，保留车号、编队和观察时刻。重开会清空编队。选择操作不会改变车队行驶计划。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.25-play.txt) · [M 预设画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.25.png) · [测试记录](A02.md) · [试玩清单](A05.md)

## 试玩 T03.24 · 跟着一辆车过山口

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-24-unit-tracking) 的最新成功运行下载 **WI-T03.24-Windows-x64**，完整解压后运行 **wi_p3.exe**。

先按 **H** 看 209 号车，再按 **T** 切换通行规则。两边都停在第 229.12 游戏秒。车号相同，走过的路和停过的位置可以不同。再按一次 **T** 回到原画面。

| T03.23 起步规则 · H | T03.22 起步规则 · H 后按 T |
|---|---|
| [选中 209 号车，显示 T03.23 行驶轨迹和停车点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24.png) | [同一时刻 209 号车在 T03.22 的位置和行驶轨迹](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24-before.png) |

- **左键**点车，**双击**放大并跟随。**空格**暂停或继续，**C** 开关跟随，**F** 回到全景。
- **L** 显示或隐藏已走过的路线。橙红色方块标出停车点，金色方框标出最长一次停车的位置。按 **I** 或点空地取消选中。
- 在 **F9 至 F12** 中任选一辆车，按 **T** 保留车号和观察时刻，重放手动封路、切换山口和调整批量的操作。未选车时 **T** 仍从头切换。选中车辆不会给它下达指令。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.24-play.txt) · [全景与停车点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.24-map.png) · [回放测试](A02.md) · [试玩清单](A05.md)

## 试玩 T03.23 · 车队能少停几次

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-23-stop-and-go) 的最新成功运行下载 **WI-T03.23-Windows-x64**，完整解压后运行 **wi_p3.exe**。

按 **Ctrl + H** 看 T03.22，再按 **H** 看 T03.23。两次都暂停在第 2864 步（229.12 游戏秒），白框选中 209 号车。左下色带从左到右记录最近 8 游戏秒。青色表示行驶，金色表示主动等候空间，橙色表示其他停车。按空格以 1 倍速继续。

| Ctrl + H · T03.22 | H · T03.23 |
| --- | --- |
| [原有起步顺序](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.23-before.png) | [等候前方出现更多空间后起步](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.23.png) |

- **F9 至 F12** 跑完整试场。按 **K** 切换起停统计与路障计划。按 **T** 从头切换 T03.22 和 T03.23。
- **I** 解除标记，按方向读数。无标记时再按 I，选择本轮连续停车最久的车辆。
- **Q** 和 **Ctrl + Q** 仍可重看 349 号车在 T03.22 与 T03.21 中的同一时刻。F1 至 F8 保留原有规则。

四组默认试场合计，重新起步减少 11.54%，只走一格又停的次数减少 17.41%。两队完成时间和同向最大通过间隔保持不变。平均每车累计等待增加约 0.10 游戏秒。F12 全开且每批 32 或 64 辆时，最长停车增加 8.72 秒。

[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.23-play.txt) · [逐车对照](A02.md) · [起步规则](A04.md) · [试玩清单](A05.md)

## 试玩 T03.22 · 长队中的一辆车能等多久

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-22-queue-fairness) 的最新成功运行下载 **WI-T03.22-Windows-x64**，完整解压后运行 **wi_p3.exe**。

先按 **Ctrl + Q**，找到 F9 中连续停了 146.88 游戏秒的 349 号车。再按 **Q**，用新的汇流顺序重开。两次都暂停在第 1870 步，镜头指向同一辆车。对照左上角的最长停车、发生位置和累计等待，按空格继续。

349 号车全程最长一次停车降至 **25.52 游戏秒**。F9 全队最长一次停车降至 **55.44 游戏秒**，超过 60 秒的车从 75 辆减到 0 辆。150 辆西行车仍在 188.56 秒时全部到齐，500 辆车仍在 271.60 秒时全部停稳。

- **I** 解除标记。未标记时按 I，镜头会移到本轮截至当前连续停得最久的车辆。选中后保持同一编号。
- **F9 至 F12** 使用新顺序。**Ctrl** 加相同功能键使用 T03.21 的顺序。再按住 **Shift** 可以保持四个入口全开。
- **F1 至 F8** 沿用原来的规则。单向改令和小队试场仍分别使用 wi_p2.exe 与 wi_client.exe。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.22-play.txt) · [逐车对照](A02.md) · [汇流规则](A04.md) · [试玩清单](A05.md)

| Ctrl + Q · T03.21 | Q · T03.22 |
| --- | --- |
| [349 号车仍在 X 45、Y 23 等待](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.22-before.png) | [349 号车在同一时刻已经继续行驶](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.22.png) |

## 试玩 T03.21 · 连续封路时，小车队多久能通过

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-21-rolling-closures) 的最新成功运行下载 **WI-T03.21-Windows-x64**，完整解压后运行 **wi_p3.exe**。按 **F12** 看 350 辆东行、150 辆西行的组合试验。橙色车队晚出发 28.80 游戏秒。画面会自动暂停在它出发前 4.80 秒。

按空格继续，观察下方四条入口时间线。白线表示当前时刻，红色带深线的区间表示封路。两队的 FIRST、MAX GAP 和 DONE 分别记录首车通过用时、同向车辆通过山口的最大间隔和全队停稳时刻。

- **Shift + F12** 用相同起点和出发时刻重开，四路保持开放。对照两次西行车队的间隔与到齐时刻。
- **F9、F10** 交换两边数量，**F11** 让等量车队错时出发。各组都可以按住 Shift 打开无路障对照。
- **1 至 4** 切换路障，**0** 全部清障。手动操作会取消后续计划，按 **R** 从第 0 步重播原场景。
- **F6** 回到默认四入口试场。上一版 F1 至 F8、单向试场 wi_p2.exe 和小队试场 wi_client.exe 均保留。

[按键与读数](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.21-play.txt) · [回放结果](A02.md) · [时间表](A04.md) · [试玩清单](A05.md)

[四条入口的封路时间线与双向通行数据](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.21.png)

## 试玩 T03.20 · 四入口与临时封路

在 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-20-approaches) 的最新成功运行中下载 **WI-T03.20-Windows-x64**，完整解压后运行 **wi_p3.exe**。默认 500 辆车从四条进路汇入同一条山口。

- **F7** 暂停在 1 号路封闭后的近景。按空格继续，看 2 号路接走等待的车。倒计时结束后，观察 1 号路的 RESTART。
- **F8** 暂停在四路全封、车辆全部停下的时刻。按空格继续，4.80 游戏秒后自动清障。
- **F6** 重开四路试场。按 **1–4** 或点击右侧路名开关路障，**0** 清除所有路障。手动操作会取消自动清障。**G** 单独控制中央山口。
- **F1** 回到 T03.19 开局。上一版预设 F2 至 F5 仍然可用。单向改令和步兵小队试场分别保留在 **wi_p2.exe** 与 **wi_client.exe**。

[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.20-play.txt) · [实测对照](A02.md) · [通行规则](A04.md) · [试玩清单](A05.md)

[1 号入口临时封闭，另一条进路仍在通车](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.20.png)

## 试玩 T03.19 · 500 辆车双向过山口

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-19-two-way) 的最新成功运行下载 **WI-T03.19-Windows-x64**，完整解压后运行 **wi_p3.exe**。包内另有已验收的单向试场 **wi_p2.exe** 和小队试场 **wi_client.exe**。

按 **F2** 看第一批进山口的车和对面等候的车。按空格继续，按 **G** 关闭入口，观察已进入的车辆全部驶出。再按 **G** 放行。按 **B** 改变每批数量，比较两边的队首等待和全队停稳用时。**R** 重开，**F3 / F4** 改变两边车数，**F5** 让西行车队晚出发。

[按键与读数](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.19-play.txt) · [通行和等待对照](A02.md) · [调度规则](A04.md) · [试玩清单](A05.md)

[山口会车试场中的两支车队与放行状态](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.19.png)

## 试玩 T03.18 · 寻路重试与停车范围

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-18-bounded-reroutes) 的最新成功运行下载 **WI-T03.18-Windows-x64**，完整解压后运行 **wi_p2.exe**。

1. 按 **F10** 重开，250 辆车在关口仍有车流时开始北行，90 步后暂停，选中其中 125 辆。按 **N** 改派南面，再按空格。预设会替换原编组。
2. 按 **L** 看寻路开销和已停稳车辆离各自目标最远的距离，按 **U** 查看起步和到齐时间。等 ARRIVED 显示 500 后再比较最终车位。
3. **F9** 和 **F11** 都从东侧停车区出发，分别在北行命令后 90 步和 12 步暂停。按住 **Shift** 再按 F9、F10 或 F11 可在同一程序中切到 T03.17。松开 Shift 再下令。T03.16 的对照改用 **Ctrl + F9**。

[完整按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.18-play.txt) · [对照记录](A02.md) · [调度规则](A04.md)

[F10 试场完成后的寻路开销和停车距离](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.18.png)

## 试玩 T03.17 · 行进中再次改令

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-17-repeat-orders) 的最新成功运行下载 **WI-T03.17-Windows-x64**，完整解压后运行 **wi_p2.exe**。

1. 按 **F9** 重开并替换编组。250 辆车从停车区向北出发，经过 7.20 游戏秒后暂停，预选其中 125 辆。
2. 按 **N** 派这 125 辆向南，再按空格。观察另外 125 辆北行车能否继续前进。按 **U** 显示本次命令保留了多少预约、最后一辆车何时起步、最长连续停车和累计寻路节点。
3. 按 **Shift + F9** 重开同一场景，松开 Shift 后重复下令，对照 T03.16。也可在下令前按 **1** 调出原来北行的全部 250 辆，按 **2** 选 125 辆，按 **3** 选择目标原本分属两处的 167 辆。

[完整按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.17-play.txt) · [对照结果](A02.md) · [改令规则](A04.md)

[第二次下令后 48 步的车辆与预约统计](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.17.png)

## T03.16 · 从停车区调出 250 辆车 · 已验收

从 [Windows 构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-16-parking) 的最新成功运行下载 **WI-T03.16-Windows-x64**，完整解压后运行 **wi_p2.exe**。使用默认 8 WAY。**wi_client.exe** 仍保留 24 人会车、步兵和存档。

1. 按 **F8** 重开并清空编组。500 辆车在东侧全部停稳后会自动暂停，预选其中 250 辆。
2. 按 **C** 向北或 **N** 向南，再按**空格**。初始为 1 倍速，按 **Tab** 加速。观察哪些车辆原地等待，哪些车辆为了让路重新出发。
3. 按 **E** 开关停车区面板。红色横条表示等待分配车位，黄色横条表示已有预约、尚未发车。浅蓝色方块标记正在让行的车辆。按 **T** 查看起步时间。按 **Q** 查看全队到齐时间。
4. 按 **Shift + F8** 重开同一场景，左上角显示 **T03.15 / REF**。松开 Shift，用同一方向下令以比较上一版停车规则。单独按 **F8** 回到新规则。**F6**、**F7** 同样支持按住 Shift 重开对照场景。

[完整按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.16-play.txt) · [逐车对照](A02.md) · [车位与路线规则](A04.md)

[北向调车 90 步时，停车面板与让行标记](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.16.png)

## T03.15 · 山口拥堵与混合分队

1. **F6** 重开试场并在第 900 步暂停。**F7** 重开并在第 1,400 步暂停。两者都会清空编组，预选同样的 100 辆车，其余 400 辆继续去中央 B 点。
2. 按 **C** 把选中的车调往北面，再按**空格**恢复。观察山口和停车区车辆的动向。按 **Tab** 调整速度。
3. 按 **Q** 开关队列面板。**GATE MAX** 是单辆车在入口最久的累计停车时间，**EAST AVG** 是所有车辆在东侧的平均等待时间。**ARRIVED** 达到 500 时，**ELAPSED** 显示下令至到齐的游戏时间。
4. 按 **R** 自由试玩。[完整按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.15-play.txt) · [逐车测试](A02.md) · [路线与车位选择](A04.md)

[第 1,400 步分队后 170 步，Q 面板显示全队的等待时间](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.15.png)

## T03.14 · 首次分队时保留路线

1. 等 **PASSED** 接近 150，按**空格**暂停。框选山口附近的一部分车，包含刚过门的车辆，按 **Ctrl+1** 保存，按 **C** 调往北面。按 **I** 打开统计，再按空格继续。
2. **ROUTES KEPT** 记录首次交接时保留的未选车辆路线数，**GATE REUSE** 记录后来过门时沿用原路线的车辆数。如果只改派远处还没过门的车，交接会等到它们接近入口时才发生。再按 **I** 返回。
3. 按空格暂停，在左下方框选另一批车，按 **Ctrl+2** 保存，再按 **N** 调往南面。恢复后，没选中的车辆继续去中央 B 点。
4. 按 **1** 或 **2** 召回移动中的分队。右键点击主地图或小地图的东侧空地，观察 **AT RALLY** 统计当前选中车辆的到达数。
5. 等部分车辆过门，在东侧选几辆正在行驶的车，按 **T** 再到其他旗帜下令。选中不超过 24 辆时，黄色点标出等待更换的旧路线，青色点标出当前预约。再按 **T** 返回。
6. **KEPT** 是保留原预约的其他在途车数。**REROUTED** 是这次改令已经换好路线的行驶车辆数。按 **A** 全选，再按 **B** 调回中央。**R** 重开试场并清除已存编组。
7. **F2** 在 **CARRY** 和 **REBUILD** 间切换，重开试场并清空编组。重复第 1 步可比较两种调度。

初始全选。左键单击选车，Shift 加点击切换单辆，Shift 加框选追加。**中键拖动地图**，滚轮缩放，**H** 查看目标，**I** 切换统计面板。见[完整按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.14-play.txt)、[测试记录](A02.md)和[调度设计](A04.md)。

[P2 首次分队后的路线交接与搜索统计](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.14.jpg)

## 已确认的 T03.10 · 整队改令

按 A 全选后，仍可用 B、C、N 或右键重设全队集合点。参见[当时的试场说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.10-play.txt)。

[部分车队过门后改到北面集合点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.10.jpg)

## 已确认的 T03.9 · 500 辆车的八方向汇流

按 **J** 查看 1 倍速近景，**V** 切换视觉平滑。参见[当时的试场说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.9-play.txt)。

[八方向车队在山口西侧汇流](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.9.jpg)

## T03.8 · 四方向对照

新版按 **D** 回到四方向路线。另见[当时的试场说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.8-play.txt)。

[P2 的窄门通行与实时等待统计](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.8.jpg)

## 已确认的 T03.7 · 24 人窄门会车

打开 `wi_client.exe`，默认东西两侧各 12 辆车同时出发。[保留的验收版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/6cff0a0daf7e035dd8f638626f07d77e76f0e6ab)可单独查看。

1. **会车**　按 X 重播。看门前是否让行，出门后是否自然散开。到达时应显示 `PASSED 24/24`、`WAIT 0`、`ARRIVED`。
2. **途中改令**　按 C 重开。第 18 个移动步后，22 至 24 号留在东侧前往 B。其余单位按原计划通过，最后应显示 `21/24`。
3. **多路点**　按 R 重置到西侧，按 A，等车队开始移动时按 Shift+B。观察队伍是否继续前进，出门后先向北转，再向南绕过障碍物。先到的单位可在 A 等候，后队仍应前进。F7 切换步兵或车辆并重置，按 X 再试。

F6 保存，F9 读取。T03.7 用独立目录 `%LOCALAPPDATA%\WIEngine\T03.7`。详见[按键与计数口径](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.7-play.txt)和[对照数据](A02.md)。

[24 人会车时的实际测试帧，左上为过门进度、等待人数与最长等待](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.7.jpg)

## 已确认的 T03.6 · 八方向步兵移动

按 **W** 回到四人步兵近景。保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/02e3fbb52a4f69000ae6cf171a4de9e6b432d968)、[当时的按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.6-play.txt)和[八方向关键姿势表](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.6-keys.jpg)。当前是程序生成的试验精灵，手绘兵种单独验收。

[T03.6 侦察步兵转向东北时的程序画面](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.6.jpg)

## 已确认的 T03.5 · 途中存档与恢复

保留[确认版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ebd7eb693e64fe77f827488f353ed2ea7a24a8f)和[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.5-play.txt)。该版本仍使用独立的 T03.5 存档目录。

[T03.5 读取第 25 步存档后，10 至 12 号车仍在改令中](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.5.jpg)

## 已验收的 T03.4 · 行进中给部分车辆改令

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/73d4f6923b1c7245bef3fc2e577a12d049954304)和[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.4-play.txt)。按 D 看普通会车，按 C 观察 10 至 12 号车改令时其他车辆的通行。

[T03.4 会车途中，10 至 12 号车改往 B 点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.4.jpg)

## 已确认的 T03.3 · 分步寻路与取消

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/a58bc44b23ee304d3462434aa5dc13014ea3f564)和[按键说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.3-play.txt)。该版跨步搜索时整队暂时停在前一步的末端。

[T03.3 在十二车会车途中改令，显示规划状态和节点计数](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.3.jpg)

## 已确认的 T03.2 · 十二车过窄门

保留[同步规划器版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/5cca387511620df0ce37a7934421bec0dd672992)和[原版操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.2-play.txt)。

[T03.2 软件渲染画面，十二辆车在单格窄门会车](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.2.jpg)

## 已验收的 T03.1 · 四车通行

保留[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/672ce627ae3370b992e2bf6de58704fee47ce7e3)与[原按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.1-play.txt)，可单独比较更换规划器之前的通行行为。

[T03.1 对向会车第 32 步，窄门中的探测车和东侧的另外三辆车](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.1.jpg)

## 已验收的 T02.3 · Relay Pass

从 T03.7 按 **F4** 进入多车操作对照模式。[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/62828d826bfc8659370f9cf1296d225540920453)已保留。

1. 拖框选中上方两辆车，按 **Ctrl + 1** 编队。按 **A** 前往东侧，经过拐角时左键点选一辆车。按 **1** 召回两辆，双按 **1** 定位。
2. 按 **Shift** 点击或框选可以增减选择，双击可选画面内同类。右键改令，**Shift + 右键** 追加路点。**S** 停止当前选择。
3. 看粉色 X 信标何时出现在战场与小地图上。离开五格探测范围后，地形保持已探索状态，信标应当消失。
4. 放大地图后用方向键或屏幕边缘滚屏，中键拖图。点击小地图定位。**F** 恢复全图。完整按键见[操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T02.3-play.txt)。

T02.3 给每辆车分配独立落点，途中允许重叠，可用来对比 T03.1 的车距和过门顺序。

[UX01 软件渲染截图，两辆已编队的探测车驶过窄门，信标进入可见范围](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T02.3.jpg)

## 已验收的 T02.2 · Canyon Pass

按 **F2** 进入单车场景。[T02.2 按键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T02.2-play.txt)与[验收提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/7ee733ab202280c594099923fd183ab0ed58beff)已保留。

1. 按 **A** 让探测车绕过峡谷，途中按 **B**。封闭区域应显示 NO ROUTE，原有路线保留。到达 A 后显示 30 STEPS。
2. 按 **R** 重置，再按 **I** 切换平滑插值与逐步显示。按 **Tab** 在 1 倍与 2 倍速间切换。
3. 右键指定目标，**S** 停止。**Ctrl + 滚轮** 缩放，中键拖动地图。点击小地图定位，**F** 返回全图。暂停期间仍可移动视角。
4. **F3** 开关帧日志，CSV 写在程序旁边。**Esc** 退出。

单车场景只有一辆默认选中的占位探测车。所有试玩模式均使用程序生成的二维地形与精灵。

[T02.2 软件渲染实测画面，车辆正在绕过峡谷前往 A 点](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T02.2.jpg)

## Phase A · 源码、构建与技术设计

[开发总表与阶段记录](README.md)　新旧两版单独构建。T03.34 完成当前试场验收，T04 已验收，T05.1 开始验证单位交互和任务 AI。

| 编号 | 交付物 | 2026-12-14 结果 |
|---|---|---|
| A01 | [旧版源码与数据](A01.md) | 已核对两个分支、41 个关卡和 23 个高清包 |
| A02 | [Windows 编译与运行](A02.md) | [旧版隔离验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49219147877)及[T02.1 Windows #9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/49229166534)通过。新版在 GitHub Actions 编译，T02.2 至 T03.1 已验收 |
| A03 | [OpenD2K 0.0.6 代码对照](A03.md) | 已分析两套更新顺序、寻路、经济、AI、画面、音频和存档 |
| A04 | [独立引擎技术设计书 v1.2](A04.md) | 已形成设计基线和逐批验收条件。已接入 SDL3 窗口与事件。T03.16 加入就近让行和预约时刻对照 |
| A05 | [游戏流畅度与 PC 操作体验](A05.md) | 12 项任务已排入 T02–T08。T03.16 增加停车区场景及同程序对照 |

## 早期开发进度

- **T03 已收尾**　[Atlas 单车规划](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/atlas.cpp)和[混合车队调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/fleet.cpp)已纳入 T03.34。后续复验按[开发日志](T03-devlog.md)跟踪。下方保留早期模块记录。

- **T01 峡谷通行**　[原生程序](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/scenario.cpp)读取[自制地图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/scenarios/T01.map)和逐行命令。到达 A 点 (24,5) 需要 30 步。改令至封闭的 B 点 (23,11) 会保留原路径。
- **T02.1 视口**　[接口](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/viewport.hpp)和[实现](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/viewport.cpp)负责窗口与世界坐标双向转换、小地图定位和以鼠标为锚点的缩放。模块只依赖通用坐标类型和 C++20 标准库，既不读取也不推进模拟。
- **T02.2 原生试玩**　[时钟与插值](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/session.cpp)使用整数纳秒，固定逻辑步为 80 ms。窗口通过 [SDL3 事件](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/client/scene.cpp)控制演示，按需记录帧时间。
- **T02.3 多车试玩**　[UX01 地图](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/scenarios/UX01.map)和[小队逻辑](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/squad.cpp)测试多车指令。窗口根据[上一帧可见位置](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/client/interaction.cpp)做拾取。
- **T03.1 四车通行**　[八方向寻路判定](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/navigation.cpp)和[通行时间安排](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/traffic.cpp)处理不同落点、斜向穿角、让行和动态路障。保留四车通行用例。
- **T03.2 十二车通行**　[车队布局](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/relay.hpp)和[回归测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/convoy_test.cpp)覆盖 A、B 两条路线、六对六会车、途中改令和临时封路。地图仍为 30×17。
- **T03.3 分步寻路**　[任务调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/traffic.cpp)按逻辑步继续搜索，支持在计算途中停止、替换、追加和改变门状态。F3 记录搜索序号和每帧扩展数。
- **T03.4 行进中改令**　保留无关车辆的通行安排，按预计接手时刻给改令车辆计算新路线。C 和 D 共用同一个会车场景。
- **T03.5 快速存读档**　[存档模块](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/quicksave.cpp)保存路点、通行与搜索进度。只重建当前搜索，核对无误后替换场景。
- **T03.16 停车区**　[车队调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_groups.cpp)标记让行车。[预约器](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_bookings.cpp)优先安排短距离让行，按预计经过时刻比较预约冲突。按 E 观察等候和让行。
- **T03.15 混合分队**　[预约器](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_bookings.cpp)在山口长时间等待时试算另一条路线。[逐车统计](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/queue_times.hpp)记录入口占用、停车、让行与东西两侧等待。
- **T03.14 首次分队**　[入口调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_groups.cpp)推迟不必要的东侧重排。[对照回放](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/response_test.cpp)核对已有路线、过门时刻和寻路开销。
- **T03.13 行驶中改道**　[预约调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_bookings.cpp)按车辆编号管理占用时段。车辆继续走原路线，待新路线能连续通行后接入。[窗口回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/p2_smoke.cpp)覆盖改令读数和路线点。
- **T03.12 分队起步**　[起步计时](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/response.hpp)按命令接收者记录新的移动路段。[对照回放](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/response_test.cpp)把每辆车的等待、实际路径和最终车位分开比较。
- **T03.11 分组操作**　[选择和编组](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/client/p2_view.hpp)保留车辆编号。[分队调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_groups.cpp)与[通行预约](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_bookings.cpp)处理不同目标的车辆共用出口、停车区和交叉路线。
- **T03.10 整队改令**　[新集合点规划](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_retarget.cpp)复用西侧队列，按已承诺路段的终点重算东侧车流。[改令回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/retarget_test.cpp)核对每步移动和最终停车区。
- **T03.9 八方向试验**　[汇流与车距检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_octile.cpp)负责每步通行。[画面平滑](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow_pose.cpp)负责显示位置与车头方向，不参与占格判断。
- **T03.8 规模试验**　[汇流调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/flow.cpp)使用共享路径树与动态占用表。[试验条件](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/include/wi/p2.hpp)固定初始位置和改令时机。每步测量 CSV 可从同一构建的 **WI-P2-traces** 获取。
- **T03.7 车队与步兵拥堵**　[预约调度](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/traffic.cpp)按连续安全等待时段搜索。[无窗口测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/column_test.cpp)逐步核对到达与碰撞，[窗口测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/column_smoke.cpp)核对操作、图像和重启。
- **T03.6 步兵移动**　[步态](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/gait.cpp)由实际路程推进。[试验精灵](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/src/client/scout.cpp)启动时生成一次。停步、等待和读档由不同场景覆盖。

## 早期云端检查

以下为早期检查范围，现行用例和执行条件见 [CMake 配置](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/CMakeLists.txt)、[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/workflows/core.yml)和[打包复验](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/.github/scripts/stage-windows.ps1)。

| 检查 | 验收内容 |
|---|---|
| [movement](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/world_test.cpp) | 移动、停止、改令、越界、障碍、同长度路线和错误地图 |
| [reference](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/reference.cpp) | 独立地从目标反向求距，再按北、东、南、西选路。[对照脚本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/replay.cmake)逐行比较真实命令行程序的步数、位置、剩余路径和结果。覆盖 510 个目标格及 7,582 条操作 |
| [viewport](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/viewport_test.cpp) | DPI、黑边、地图居中、相机限制、分数偏移、往返变换、小地图、锚定缩放和无效输入 |
| [session](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/session_test.cpp) | 30、60、120、144、165 Hz 合成时序，两档速度、插值端点、暂停、焦点、积欠和重置 |
| [squad](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/squad_test.cpp) | 画面命中、遮挡顺序、编队、追加路点、探测范围和重置失效 |
| [traffic](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/traffic_test.cpp) | 同向、对向、急停、开关门、改令、不可达回退和 840 步重复模拟 |
| [convoy](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/convoy_test.cpp) | 第 143、781 步改令回归、十二车到达和急停、改令、最小间距、重复路线与寻路计时 |
| [gait](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/gait_test.cpp) 与 [步兵窗口](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/infantry_smoke.cpp) | 距离与支撑脚、八方向、停步待机、刷新率、选中位置和途中读档 |
| [quicksave](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/quicksave_test.cpp) | 整队和局部搜索、暂停倍速、路点与开关门、校验与备份、10,000 步对照 |
| [independent](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/independent_test.cpp) | 12 组局部改令与原会车逐步对照、路径间距、改令替换、追加和路障中断 |
| [dispatch](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/dispatch_test.cpp) | 分步预算、同步结果对照、取消、追加、关门、失败回退与多刷新率时序 |
| [passage_500](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/flow_test.cpp) 和 [passage_window](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/p2_smoke.cpp) | 500 人同时改令、分步规划、单格过门、暂缓放行、队尾到达、可视化与打包对照 |
| [canyon_window](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/client_smoke.cpp) 与 [UX01](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/squad_smoke.cpp) | SDL 虚拟视频驱动与软件渲染，验证事件、像素、定位、改令、T01 第 30 步到达、路障、十二车选择、F4 和 F5 切换、C 演示与 D 对照、存读档及新进程恢复 |

命令行支持 `move X Y`、`step`、`stop` 和 `reset`。地图左上角为 (0,0)。只有 `step` 推进时间，每步最多移动一格。每条有效命令输出一行，依次为模拟步、横坐标、纵坐标、剩余步数和结果。
