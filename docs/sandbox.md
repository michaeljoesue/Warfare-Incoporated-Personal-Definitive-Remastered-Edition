# Basin 自由沙盒 · 规则、参数与验收

[操作说明](sandbox.txt) · [车队与 OpenD2K Modern 的对照](modern.md) · [T07 现行规则与实测范围](t07-r1d-residuals.md)

普通入口保留原操作。使用[四栋 T10 评审包](t07-feature-switches.md)时，先核对标题和 FOUR 来源。战场上沿显示 `R5  T10`。Y、G、B、W 分别显示新建造厂、发电厂、兵营和战车工厂的绘制数量。四向、完好、受损与废墟均需本批完整视图库。旧车厂沿用其原始占格。

运行 **wi_front.exe → PLAY → SANDBOX / FREE PLAY**。两个阵营都由你指挥，共用一个时钟，没有战略 AI。默认有两座预置基地。TOOLS 页可改为双方各一座建造厂的开局或空白地图。

## 代码分工

| 部分 | 位置 |
| --- | --- |
| 规则、数值、经济、战斗 | [basin.hpp](../include/wi/basin.hpp) · [basin.cpp](../src/basin.cpp) |
| 移动接入、视野、胜负 | [basin_route.cpp](../src/basin_route.cpp) |
| 车队调度、地形净空 | [fleet.cpp](../src/fleet.cpp) · [atlas.cpp](../src/atlas.cpp) |
| 存档 | [basin_save.cpp](../src/basin_save.cpp) |
| 遭遇战、地图 | [match.cpp](../src/match.cpp) |
| 电脑对手 | [commander.cpp](../src/commander.cpp) |
| 沙盒输入、画面、素材 | [basin_input.cpp](../src/client/basin_input.cpp) · [basin_draw.cpp](../src/client/basin_draw.cpp) · [basin_art.cpp](../src/client/basin_art.cpp) |
| 菜单、设置、混音 | [front.cpp](../src/client/front.cpp) · [front_options.cpp](../src/client/front_options.cpp) · [front_audio.cpp](../src/client/front_audio.cpp) |

双方都建立过基地后才判胜负，同一轮全失为平局。弹丸、采矿、生产、改令和接管随世界存档。F5 用开局或读档时的副本按输入时间重演，结束后比较整个世界。

## 指挥和经济

兵营占地 3×3。带朝向的兵营依次检查近门、远门两个落点，任一可出且有后续通路即可放行。四向车厂占地 4×4，车辆落点及两格通道均须可用。出口受阻可请求己方空闲单位让位。无法让位时保留已付款订单，通路恢复后只交付一次。旧无朝向工厂沿用原出口布局。

放行和下一笔扣款分开处理。已付清的士兵不会因余额清零、低供电或取消后续订单而消失。若完全堵口，后续订单暂停扣款。清障后只放行一次。可按[出兵提示表](player-guide.md#training)区分缺资和堵口。旧版 T40 的 36 帧脉动与两套 63 帧动画只适用于[原素材路径](../src/client/barracks.cpp)。

- 守卫与巡逻的按键见[单位指令](player-guide.md#orders)。护卫距离两格，警戒半径五格，脱离八格后返回，目标死亡或易主则解除。强制射击可伤及己方单位，不伤同队的其他阵营，误伤己方不增加击杀数。
- 在移动、攻击移动或攻击期间 Shift 右键追加最多十六项后续命令。队列保存目的地、命令类型及敌方对象编号，攻击目标丢失后执行下一项。指定矿区后优先返回该区域，M 恢复自动采矿。
- F7 暂停并查看本方收支、仓容、电力、训练、施工、占领及战损。训练只统计工厂交付，附送矿车和免费放置单独处理。击杀含建筑与接管。接管另计占领次数，原主计入损失。总损失含出售，编辑擦除不计。

## 原版规则移植

本表列出移植后的战斗与经济行为，其中建造和回收按本作规则调整。对照[逻辑检查](../tests/basin_test.cpp)里的 originalRules、fleetIncome、mining 与 structureClock。

| 项目 | 现在的规则 | 依据 |
| --- | --- | --- |
| 射程 | 以格距表计算斜向射程 | [Unit.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Unit.cpp) |
| 选择目标 | 按威胁、距离与克制关系排序，炮塔倾向维持锁定。推进或待命时可自动攻击炮塔，其他建筑需指定目标 | [MobileUnit.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/MobileUnit.cpp)、[Tower.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Tower.cpp) |
| 还击 | 被打后还击，四格内的友军一起支援 | 同上 |
| 开火 | 炮塔转向后射击，命中有飞行延迟。Eagle 和 Gatling 三连发，Liberator 两连发 | [Tank.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Tank.cpp) |
| 采矿 | 优先选择可达处理厂，堵塞后检查备选。进厂 25、卸货 50、出厂 25 次更新。仓容不足 10 时保留车内余矿 | [Miner.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Miner.cpp) |
| 矿脉 | 从相邻矿格蔓延，恢复到 60% 为止 | 同上 |
| 电力 | 缺电时工厂半速，炮塔停火。建造厂不需要电 | [Player.cpp](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Player.cpp) |
| 建造 | 建造厂先完成生产订单再选址，每方同时只造一座。放置范围为建筑三格内、炮塔四格内，炮塔不延伸基地。建造速度不随建造厂数量和电力变化。第一次取消暂停，第二次退还已付款项。建造厂被毁时已付款项不退 | [OpenD2K production.cpp](https://github.com/OpenD2K/opend2k) |
| 建起与售卖 | BUILD 放置后 50 刻内禁售。SELL 需另等 50 刻，存活到结算才退款。两段都停机并退出电网，能受击，只播正常动画，完工按剩余生命显示。中途击毁立即坍塌并释放占地和出口 | [受击与并网](t07-generator-and-environment.md) |
| 其他 | Dominion 到达指定位置再展开。初始基地、SPAWN 和总部展开沿用各自行为 | [模拟](../src/basin.cpp) |

移动统一使用 [Atlas](modern.md)，包含矿车。原版机制与本项目扩展的逐项差异见[历史对照](rules.md)。

**沙盒里没有的内容**　电脑对手在遭遇战里，见 [match.cpp](../src/match.cpp)。旧版的难度系数、原版战役关卡和联网没有移植。

## 对照表

依据旧项目[单人模板](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/data/GobTemplates.ini.pp)整理，[沙盒参数表](../include/wi/basin.hpp)使用独立的规则定义。建造入口为 SPAWN 的对象只能直接放置或通过特殊能力得到。价格列对这类对象仅列参考值。移动列为每次更新的移动量，建筑列为占地。伤害按步兵、载具、建筑排列，表示每发取整后整轮全中的合计。

| 对象 | 入口 | 额外条件 | 价格 | 生命 | 移动或占地 | 电力 | 射程 | 伤害 |
| --- | --- | --- | ---: | ---: | --- | ---: | ---: | --- |
| Guard | Barracks | — | 150 | 39 | 18 | 0 | 2 | 9/3/3 |
| Trooper | Barracks | — | 300 | 50 | 11 | 0 | 3 | 6/17/6 |
| Raider | Barracks | — | 550 | 50 | 10 | 0 | 1 | 占领 |
| Eagle | War Factory | — | 300 | 75 | 24 | 0 | 3 | 6/3/3 |
| Broadsword | War Factory | — | 450 | 125 | 16 | 0 | 3 | 6/9/15 |
| Hydra | War Factory | — | 450 | 100 | 14 | 0 | 3 | 5/20/8 |
| Liberator | War Factory | — | 600 | 150 | 15 | 0 | 3 | 16/6/4 |
| Cyclops | War Factory | — | 500 | 50 | 10 | 0 | 4 | 7/24/48 |
| Bullpup | War Factory | 处理厂 | 600 | 200 | 14 | 0 | 0 | — |
| Dominion | War Factory | — | 1200 | 200 | 12 | 0 | 0 | — |
| Barracks | Construction Yard | 发电机 | 1000 | 250 | 3×3 | -10 | 0 | — |
| Processor | Construction Yard | 发电机 | 1500 | 350 | 3×2 | -10 | 0 | — |
| Generator | Construction Yard | — | 750 | 200 | 2×2 | 40 | 0 | — |
| Construction Yard | SPAWN 或 Dominion 展开 | — | 750 | 500 | 4×4 | 0 | 0 | — |
| War Factory（旧 VTS） | Construction Yard | 发电机 | 1250 | 300 | 4×4（旧无朝向 3×2） | -10 | 0 | — |
| Warehouse | Construction Yard | 发电机及处理厂 | 750 | 200 | 2×2 | -7 | 0 | — |
| Wall | SPAWN | — | 100 | 300 | 1×1 | 0 | 0 | — |
| Gatling | Construction Yard | 发电机 | 750 | 150 | 1×1 | -10 | 3 | 15/3/6 |
| Rocket Tower | Construction Yard | 发电机 | 850 | 150 | 1×1 | -10 | 3 | 6/18/6 |

## 验收路线

1. 在 TOOLS 选 YARD START，建发电机和处理厂。第一次从总部建完处理厂，检查免费矿车。如果出口堵塞，腾空后才能交付。新矿车自动找矿。也可右键矿脉或处理厂。100 单位装满，按每 2 单位 20 资金入账。处理厂和仓库分别贡献 3,000、5,000 库容。仓满时暂停卸货，扩容或消费后继续。满车通常值 1,000，按整单位卸货，剩余空间不足 10 资金时保留车内余矿。参见[采矿](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Miner.cpp)、[处理厂](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/Processor.cpp)和[常量](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/ht.h)。
2. 用 OUTPOSTS 开局，在 BUILD 点 WAR FACTORY（旧 VTS）。建造厂开始建造并逐步扣款，BUILD 列表的按钮从左往右填满显示进度，地图上不显示进度条。右键点该按钮暂停，再右键退还已付款项，选中建造厂按 X 效果相同。完成后再点一次车厂，在己方建筑三格内左键放下，建筑约 2 秒内渐变显现，不再出现 READY 框。建造期间不能再开第二座建筑。
3. 切换 EAST 在空地放置目标。WEST 分别用不同火力攻击步兵、载具与建筑。墙只接受明确攻击。试着移除发电机，确认炮塔断电后停火。炮塔有电就自动开火，不再需要监控中心。Raider 近身接管后消耗自身，墙和防御塔不可接管。处理厂被接管时结转储蓄份额及正在交货的一台矿车。
4. 让受损的 Dominion 在空地按 D，检查展开后总部的生命比例。参考[移动总部](https://github.com/michaeljoesue/hostile-takeover-remake-ver./blob/cc5a9952d9c0f41738d921b34b1ab94aaa70210f/game/MobileHQ.cpp)。
5. 生产中途 F6，继续运行再次 F6。按 Shift+F9 返回上次备份，F9 读取最新现场。模型存储地形、矿量、时钟、资金、建造进度、队列、移动进度、攻击目标与计时。读档后暂停。选区、编组、界面倍率和面板属于临时控制状态，单独处理。

## 建起与回收回归

用 BUILD 放置建筑并在第 49 刻确认禁售。受击时验证血条、倒计时和正常外观。完工后按 HP 分态。测试售卖成功和中途击毁两条路径，核对余额、战损、预留格及[待出门单位](barracks-dispatch.md)。沙盒 DAMAGE 适合检查生命和废墟，击杀统计用真实交火复查。

## 光照回归按入口分开

- **普通游戏**　摆放时用滚轮转动发电机、建造厂、兵营和车厂，退出摆放后滚轮恢复缩放。发电机 2×2，建造厂 4×4。地坪中心、悬空结构、接触暗部和太阳投影只影响画面。按 Shift + F8 切换两档动态光照，新配置默认显示太阳投影。用 F12 回到循环，Shift + F12 切换时长，待游戏运行后比较上午与下午。
- **四栋同场**　按[操作步骤](t07-feature-switches.md)检查独立风扇、缺资再降供电、门卡、启闭和清障。R3 完整包另查滚轮旋转、取消、受损、修复和废墟。核对两座生产楼四向放行。另测四座建造厂错峰、冷入镜和动态雾边。
- **历史双楼**　[T07.18](t07-18-in-game-review.md) 的 T01 双楼用 `--t07-gpu` 或 `--t07-software` 复现。重点是四向损坏、135% 与 225% 过渡、机械投影与平移复位。早期百车第 116 帧在 #84 同机复测中已改善，跨设备复测仍开放。

## 本机画面与验证边界

- 所有模式共用 wi_front.exe 旁的 assets，和存档目录、当前工作目录分离。游戏不再读取其他项目的文件或找寻材料路径配置。公开仓库只包含读取和打包程序。本机包包含所用素材，换电脑时整个解压即可。
- [图像读取器](../src/client/basin_art.cpp)使用 classic 与 icons，再加载 26 份 AMX 动画。F8 显示动画和缺件情况。缺失单个文件时保留该对象可用的画面。
- [高清读取器](../src/client/hd_library.cpp)使用 hd/manifest.txt 和同目录的 HDP 文件，原版与高清共用时间轴。F3 切换高清、原版和内置画面，F8 查看加载情况。资源总数以当次 --check-library 的输出为准。
- [音效库](../src/client/sound_bank.cpp)在离线包中根据 all.sfx 从 sounds 读取 151 个音效事件，忽略带目录的文件名。缺失或关闭时可用内置提示音。
- 草地、雪地和沙漠由游戏生成，F10 切换。旧地形 .tc 和关卡 .ld 原文件已在本机归档，游戏暂时不能直接使用这些格式。
- 64 × 64，显示区域 32 × 22，共 1,100 个对象槽，模拟每 80 毫秒更新一次。沙盒没有电脑对手，也没有联网。
- 点选、框选和悬停都应命中两次模拟更新间的插值位置。暂停时位置冻结，回放以输入时的画面进度为准。
- 沙盒读取 BASIN-13 至 BASIN-16，遭遇战读取 MATCH-4 和 MATCH-5。格式选择和回放规则见[存档与录像](player-guide.md#replays)。有效旧档轮换到 .bak，不兼容格式另存 .previous。保存行驶路段与进度、避让、视野、战斗、生产、队列、指定矿区、护卫对象、巡逻端点与双方战报。主档和备份分别查找，文件损坏时提示错误并保留当前对局。读档清空临时选区、编组和本局输入记录。F5 播放即时回放，Shift + F5 可将回放保存到列表。

## 自动测试

10 类移动单位各走 20 格横线和 20 格斜线。逐更新检查持续前进、跨段位置、巡航速度、到达时间和斜线偏移。另测错时出发、途经点、途中立即掉头、交叉碰撞。窗口内检查连续 210 次位置变化，抽取 17 帧读取实际血条像素，并在暂停时点选、改令和回放。

对向车队共 35 种布局在测试中全部到达，另有单向过闸的用时上限。

窗口回归直接从菜单开场，通过键鼠建成五座建筑、训练两种单位、采矿并跨图作战。无放置、加钱或开图，胜利后重演整局并读回战报。运行 wi_front.exe --check-library 可在本机逐帧试绘并检查交货和战斗，发电站、建造厂或兵营素材缺失或过期时报 ASSET ERROR 并返回失败。带检查功能的试玩构建还支持 --review-library，在当前目录创建独立的 Field-review 文件夹，以本机素材重跑窗口回归。两项操作都不会使用正式存档写入路径。

[逻辑检查](../tests/basin_test.cpp)覆盖各兵种、双向窄道、24 单位恢复、经济、双车交货、生产、建造与放置、同轮摧毁、中途存档和总部开局到胜利。[对局检查](../tests/match_test.cpp)让电脑互相打完 24 局，核对存档接续、拒读不兼容存档、迷雾公平、收支平衡和最长等待。[窗口检查](../tests/front_smoke.cpp)在八种屏幕形状和四档界面大小下核对铺满与点击位置，再从菜单进入并使用鼠标键盘操作，检查小地图、视野、回放、建造与放置、编组、倒矿和备份。沙盒 500 与 1,000 单位各执行 80 次更新并检查行驶间距和保存恢复，不能据此推断整局帧率。
