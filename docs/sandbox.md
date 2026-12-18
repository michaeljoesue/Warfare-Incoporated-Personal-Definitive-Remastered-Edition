# Basin 自由沙盒：规则、参数与验收

[操作说明](sandbox.txt) · [车队与 OpenD2K Modern 的对照](modern.md)

运行 **wi_front.exe → PLAY → SANDBOX / FREE PLAY**。两个阵营都由你指挥，共用一个时钟，没有战略 AI。默认有预置基地和中立用途的复制器。TOOLS 页可改为双方各一座总部的开局或空白地图。

## 代码分工

| 部分 | 位置 |
| --- | --- |
| 规则、数值、经济、战斗 | [basin.hpp](../include/wi/basin.hpp) · [basin.cpp](../src/basin.cpp) |
| 移动接入、视野、胜负 | [basin_route.cpp](../src/basin_route.cpp) |
| 车队调度、地形净空 | [fleet.cpp](../src/fleet.cpp) · [atlas.cpp](../src/atlas.cpp) |
| 存档 | [basin_save.cpp](../src/basin_save.cpp) |
| 遭遇战、任务、地图 | [match.cpp](../src/match.cpp) |
| 电脑对手 | [commander.cpp](../src/commander.cpp) |
| 沙盒输入、画面、素材 | [basin_input.cpp](../src/client/basin_input.cpp) · [basin_draw.cpp](../src/client/basin_draw.cpp) · [basin_art.cpp](../src/client/basin_art.cpp) |
| 菜单、设置、混音 | [front.cpp](../src/client/front.cpp) · [front_options.cpp](../src/client/front_options.cpp) · [front_audio.cpp](../src/client/front_audio.cpp) |

双方都建立过基地后才判胜负，同一轮全失为平局。弹丸、采矿、生产、改令和接管随世界存档。F5 用开局或读档时的副本按输入时间重演，结束后比较整个世界。

## 指挥和经济

- G 点地面后守卫该区域，点友军后跟随护卫，按 P 指定往返巡逻终点。随行距离为两格，警戒半径五格，脱离八格后返回。护卫对象死亡或易主会解除命令。S 停止后原地警戒，H 切换停火。Ctrl 右键持续射击指定格，可造成友伤，友伤不增加击杀数。
- 在移动、攻击移动或攻击期间 Shift 右键追加最多十六项后续命令。队列保存目的地、命令类型及敌方对象编号，攻击目标丢失后执行下一项。复制与采矿是作业命令。指定矿区后优先返回该区域，M 恢复自动采矿。
- 复制器可直接点击建筑或上方入口。入口等待期间不扣款。己方空闲单位可经 Atlas 让出出口。不能强制推动其他阵营或中断已有命令。复制后尝试分流，矿车无法复制货物。
- F7 暂停并查看本方收支、仓容、电力、训练、施工、复制、占领及战损。训练只统计工厂交付，附送矿车和免费放置单独处理。击杀统计含建筑。出售、占领与擦除不计为战斗损失。

## 原版规则移植

下列规则直接按旧项目代码重写，用固定场景核对，见[逻辑检查](../tests/basin_test.cpp)里的 originalRules、fleetIncome 与 mining。

| 项目 | 现在的规则 | 依据 |
| --- | --- | --- |
| 射程 | 使用原版的格距表，斜向不再按直线距离缩水 | [Unit.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Unit.cpp) |
| 选择目标 | 按威胁、距离和克制打分。炮塔已锁定的目标不会轻易更换。推进和待命的单位不主动打建筑 | [MobileUnit.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/MobileUnit.cpp)、[Tower.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Tower.cpp) |
| 还击 | 被打后还击，四格内的友军一起支援 | 同上 |
| 开火 | 炮塔先转向再开火。炮弹按飞行时间命中。Eagle、Gatling 连发三次，Liberator 两次 | [Tank.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Tank.cpp) |
| 采矿 | 按原版方式选矿区和处理厂。进厂 25、卸货 50、出厂 25 次更新。仓库装到全满 | [Miner.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Miner.cpp) |
| 矿脉 | 从相邻矿格蔓延，恢复到 60% 为止 | 同上 |
| 电力 | 缺电时工厂半速。研究会暂停，这和旧版不同，旧版照常进行，见[规则对照](rules.md) | [Player.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Player.cpp) |
| 施工 | 建筑三格内、炮塔四格内。炮塔不延伸基地 | [game 目录](https://github.com/michaeljoesue/hostile-takeover-remake-ver./tree/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game) |
| 其他 | 特工每秒恢复六十分之一生命。Dominion 先开到指定地点再展开。出售和被占领计入损失。复制器会清空出口。命令最多排十六项 | 各单位源文件 |

**有意保留的差异**　移动由 Atlas 统一调度，没有照搬原版的单车寻路。F4 的现代迷雾、F5 回放、战报、护卫、巡逻和自由放置是本工程新增。

**沙盒里没有的内容**　电脑对手和任务触发条件在遭遇战和故事任务里，见 [match.cpp](../src/match.cpp)。旧版的难度系数、原版战役关卡和联网没有移植。

## 对照表

依据旧项目[单人模板](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/data/GobTemplates.ini.pp)整理，[沙盒参数表](../include/wi/basin.hpp)使用独立的规则定义。建造入口为 SPAWN 的对象只能直接放置或通过特殊能力得到。价格列对这类对象仅列参考值。移动列为每次更新的移动量，建筑列为占地。伤害顺序为步兵、载具、建筑。

| 对象 | 入口 | 额外条件 | 价格 | 生命 | 移动或占地 | 电力 | 射程 | 伤害 |
| --- | --- | --- | ---: | ---: | --- | ---: | ---: | --- |
| Guard | HRC | — | 150 | 39 | 18 | 0 | 2 | 9/3/3 |
| Trooper | HRC | 高级 HRC | 300 | 50 | 11 | 0 | 3 | 6/17/6 |
| Raider | HRC | 高级 HRC | 550 | 50 | 10 | 0 | 1 | 占领 |
| Scout | SPAWN | — | 550 | 100 | 22 | 0 | 4 | 56/24/8 |
| Marksman | SPAWN | — | 550 | 80 | 18 | 0 | 4 | 56/24/8 |
| Eagle | VTS | — | 300 | 75 | 24 | 0 | 3 | 8/4/4 |
| Broadsword | VTS | — | 450 | 125 | 16 | 0 | 3 | 6/9/15 |
| Hydra | VTS | 高级 VTS | 450 | 100 | 14 | 0 | 3 | 5/20/8 |
| Liberator | VTS | 高级 VTS | 600 | 150 | 15 | 0 | 3 | 16/6/4 |
| Cyclops | VTS | 高级 VTS | 500 | 50 | 10 | 0 | 4 | 7/24/48 |
| Bullpup | VTS | 处理厂 | 600 | 200 | 14 | 0 | 0 | — |
| Dominion | VTS | 高级 VTS | 1200 | 200 | 12 | 0 | 0 | — |
| H.R.C. | HQ | 发电机 | 1000 | 250 | 3×2 | -10 | 0 | — |
| Processor | HQ | 发电机 | 1500 | 350 | 3×2 | -10 | 0 | — |
| Generator | HQ | — | 750 | 200 | 2×2 | 40 | 0 | — |
| H.Q. | SPAWN | — | 750 | 500 | 3×2 | 0 | 0 | — |
| S.C. | HQ | 发电机 | 750 | 250 | 2×2 | -15 | 0 | — |
| R&D Center | HQ | 发电机 | 750 | 250 | 2×2 | -15 | 0 | — |
| V.T.S. | HQ | 发电机 | 1250 | 300 | 3×2 | -10 | 0 | — |
| Warehouse | HQ | 发电机及处理厂 | 750 | 200 | 2×2 | -7 | 0 | — |
| Wall | SPAWN | — | 100 | 300 | 1×1 | 0 | 0 | — |
| Command Ctr. | SPAWN | — | 750 | 250 | 2×2 | 0 | 0 | — |
| Replicator | SPAWN | — | 1000 | 300 | 5×4 | 0 | 0 | — |
| Gatling | HQ | 发电机及监控中心 | 750 | 150 | 1×1 | -10 | 3 | 16/5/6 |
| Rocket Twr | HQ | 发电机及监控中心 | 850 | 150 | 1×1 | -10 | 3 | 6/18/6 |

## 验收路线

1. 在 TOOLS 选 HQ START，建发电机和处理厂。第一次从总部建完处理厂，检查免费矿车。如果出口堵塞，腾空后才能交付。新矿车自动找矿。也可右键矿脉或处理厂。100 单位装满，按每 2 单位 20 资金入账。处理厂和仓库分别贡献 3,000、5,000 库容。仓满时暂停卸货，扩容或消费后继续。满车通常值 1,000，按整单位卸货，剩余空间不足 10 资金时保留车内余矿。参见[采矿](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Miner.cpp)、[处理厂](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Processor.cpp)和[常量](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/ht.h)。
2. 用 OUTPOSTS 开局，先在 HRC 生产警卫，再从 TECH 执行高级 HRC。观察步兵生产暂停，另一条生产线仍可工作。高级 HRC 花费 750，高级 VTS 花费 1,000，依据[运行时按建筑常量扣费](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Research.cpp)。每次更新最多扣 3，研发完成对整个阵营生效。点 X 撤销检查实付退款。自由放置不扣款，也不自动附送采矿车。
3. 切换 EAST 在空地放置目标。WEST 分别用不同火力攻击步兵、载具与建筑。墙只接受明确攻击。试着移除监控中心或发电机，比较[塔的手动和自动开火](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Tower.cpp)。Raider 近身接管后消耗自身，墙和防御塔不可接管。处理厂被接管时结转储蓄份额及正在交货的一台矿车。
4. 让受损的 Dominion 在空地按 D，检查展开后总部的生命比例。再试对复制器下令、堵塞一个出口、断开复制器开关、清空资金和重新付款。费用按单价的三分之一取整。参考[移动总部](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/MobileHQ.cpp)和[复制器](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Replicator.cpp)。
5. 生产中途 F6，继续运行再次 F6。按 Shift+F9 返回上次备份，F9 读取最新现场。模型存储地形、矿量、时钟、资金、科技、施工、队列、移动进度、攻击目标与计时。读档后暂停。选区、编组、界面倍率和面板属于临时控制状态，单独处理。

## 本机画面与验证边界

- [图像读取器](../src/client/basin_art.cpp)读取旧项目全部 38 份动画文档，共 1,425 帧、1,189 张图，覆盖 25 类对象和全部特效。[高清读取器](../src/client/hd_library.cpp)读取 22 个高清包、1,349 张图，按同一条动画时间轴播放。阴影、五档队伍色、炮塔安装点、炮口位置、损伤、施工灰色、待机动作、仓库存量、处理厂舱门与倒车、残骸和弹坑都按原版绘制。F3 切换高清、原版和内置画面。
- [音效库](../src/client/sound_bank.cpp)按 all.sfx 的 174 个名称读取文件夹或 zip，含开火、命中、爆炸、受攻击警报、施工和生产播报、单位应答。
- 旧的编辑器图库仍可作为兜底。它先读关联目录里的 19 份动画表和 730 张 PNG，再读编辑器图库与可选的 [AMX 时间轴](../src/client/sequence.hpp)。按名称和编号解析帧、分层定位和停留时间，只接受对应子目录下的 PNG。单份文件缺图时回退，不执行序列化对象。F3 切换，F8 查看类别数、动画文件数、帧数及错误数。缺少某个动画包时文件数会降低，未找到的可选包不计作损坏。
- 本机已关联的 15 份补充时间轴共 104 条动作、463 帧、472 次图层绘制，引用 413 张不同图片。步兵有待机、行进、开火或近身接管、死亡等状态，复制器分层显示开关和灯光。激活图用作入口状态。交火使用机枪、榴弹、火箭、炮弹、弹痕、飞行拖尾和爆炸。仓库按库存选帧。地图增加矿脉变体、树、灌木和岩石。23/23 LOCAL 是素材类别数，不能用作逐帧一致性的证明。
- [混音](../src/client/front_audio.cpp)按相机、视野、声道和声像选择本机音效。15 个 WAV 文件为 8 kHz 单声道 8 位 PCM。缺失、关闭或格式不符时仍可使用内置提示音。
- 本工程自绘地形，可选自备的 terrain/ground.png、road.png、ridge.png。高清地形已搁置。原版没有单独的指挥所和 Fox 图，分别使用研发中心和 Andy 的动画。个人图库和声音不随包分发。
- 64 × 64，显示区域 32 × 22，共 1,100 个对象槽，模拟每 80 毫秒更新一次。沙盒没有电脑对手，也没有联网。
- 画面在模拟更新之间按预约路段和当前速度插值。点选、框选和悬停共用画面坐标，暂停时冻结，回放记录输入时的显示进度。
- 存档使用 V6 格式，不再读取 V5 及更早的沙盒存档。保存行驶路段与进度、避让、视野、战斗、生产、队列、指定矿区、护卫对象、巡逻端点与双方战报。主档和备份分别查找，文件损坏时提示错误并保留当前对局。读档清空临时选区、编组和本局输入记录。F5 最多记 65,536 条输入，退出后不保留。

## 自动测试

12 类单位各走 20 格横线和 20 格斜线。逐更新检查持续前进、跨段位置、巡航速度、到达时间和斜线偏移。另测错时出发、途经点、途中立即掉头、交叉碰撞。窗口内检查连续 210 次位置变化，抽取 17 帧读取实际血条像素，并在暂停时点选、改令和回放。

对向车队共 35 种布局在测试中全部到达，另有单向过闸的用时上限。

窗口回归直接从菜单开场，通过键鼠建成六座建筑、训练两种单位、升级、采矿并跨图作战。无放置、加钱或开图，胜利后重演整局并读回战报。运行 wi_front.exe --check-library 可在本机逐帧试绘并检查交货和战斗。带检查功能的试玩构建还支持 --review-library，在当前目录创建独立的 Field-review 文件夹，以本机素材重跑窗口回归。两项操作都不会使用正式存档写入路径。

[逻辑检查](../tests/basin_test.cpp)覆盖各兵种、双向窄道、24 单位恢复、经济、双车交货、生产、科技、同轮摧毁、中途存档和总部开局到胜利。[对局检查](../tests/match_test.cpp)让电脑互相打完 24 局并通关四个任务，核对存档接续、迷雾公平、收支平衡和最长等待。[窗口检查](../tests/front_smoke.cpp)在八种屏幕形状和四档界面大小下核对铺满与点击位置，再从菜单进入并使用鼠标键盘操作，检查小地图、视野、回放、研究、编组、倒矿和备份。沙盒 500 与 1,000 单位各执行 80 次更新并检查行驶间距和保存恢复，不能据此推断整局帧率。
