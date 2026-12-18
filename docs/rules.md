# 规则对照：HostileTakeover、OpenD2K Modern、C&C Remastered

更新于 2026-12-18，共 59 条。你的选择填在[规则取舍表](https://claude.ai/artifact/R8ANbx67qzm4pUkaciD5VW)，目前全部是“待定”。没有填之前，游戏保持“本项目现在”一栏的规则。

| 对照对象 | 版本 |
| --- | --- |
| HostileTakeover（旧版） | [cc5a995](https://github.com/michaeljoesue/hostile-takeover-remake-ver./tree/cc5a9952d9c0f41738d921b34b1ab94aaa70210f)，另核对了 40888f8 的追加命令和推进攻击 |
| OpenD2K Modern | [0.0.6 · b2c0208](https://github.com/OpenD2K/opend2k/tree/b2c0208c63bb4ca3ebdc7d461674f93601dad513) |
| C&C Remastered | [f1f0d42](https://github.com/electronicarts/CnC_Remastered_Collection/tree/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae)，含红色警戒（RA）和泰伯利亚黎明（TD） |

**C&C 这一栏的限制**　EA 公开的是两款游戏的规则代码和地图编辑器，不含 rules.ini 和重制版的界面程序。红警的兵种、地形、仓容和难度数值都在 rules.ini，表里写“代码默认”的数字可能被它改掉。界面上的操作是否有别的做法，也无法从公开代码确认。C&C 代码按每秒 15 步换算时间。

两个参考项目都是 GPL 许可，这里只参考行为和数值，不复制代码。

## 三款的共同点

下面几条 Modern 和 C&C 一致，而旧版不同，最值得考虑：发电厂受损后少供电、开火暴露位置、断电关小地图、先暂停再取消生产、维修站、碾压步兵、溅射、建筑幸存者、地形速度。

下面几条旧版不比它们差，建议保留：自动选目标、友军支援、每厂独立队列、原地施工、追加 16 项命令、矿区恢复上限。

建议的分布：保留旧版 33 条，用 Modern 9 条，待定 7 条，做成开关 7 条，两者结合 2 条，用 C&C 1 条。

## 移动

| 规则 | 本项目现在 | HostileTakeover | OpenD2K Modern | C&C Remastered | 建议 |
| --- | --- | --- | --- | --- | --- |
| **斜向速度** | 同旧版。斜走和直走的地面速度相同。 | 斜走和直走的地面速度相同，斜走一格多花 41% 的时间。 | 斜走一格和直走一格用时相同，所以斜向最多快 41%。 | 斜走一格走 32 小步，直走走 24 步，多花 33% 的时间。地面速度只比直走快约 6%，接近旧版。 | **保留旧版**　采用 Modern 会让总用时更短，但斜向车辆看起来更快，射程和追击的平衡也会变。三款里有两款接近等速，不必改。 |
| **任意角度行驶** | 已实现。所有单位沿拉直的路线以任意角度行驶，改令立即换段。 | 只沿八个方向逐格走。 | 车辆沿拉直的路线以任意角度行驶。步兵仍按原来的方式走。 | 只沿八个方向逐格走。寻路是先直走，撞墙后沿边绕行，再修剪路线。 | **用 Modern**　已完成，确认即可。若要改回八方向，需要重做编队和避让。 |
| **转弯和加减速** | 已实现起步、刹车缓冲和小弯不减速。大角度掉头仍在原地转向。 | 先转向再前进，没有加速过程。 | 边走边转，按车型加速和刹车，矿车和基地车起步更慢。 | 按预先画好的曲线过弯，车头跟着曲线转。掉头要先原地转。没有加速过程。 | **用 Modern**　还差一项：按车型区分加速快慢。现在所有车用同一套手感。 |
| **车身重叠** | 车身不重叠，测试中为零。 | 每辆车预留前方车位，车身不重叠。 | 不预留车位，只占车身中心那一格，拥挤时车会互相穿叠。 | 出发前先占住下一格，一格只容一辆车，车身不重叠。 | **保留旧版**　C&C 和旧版一致，支持现在的做法。 |
| **编队落点** | 全队共用一个终点，从最里面开始停，自动补位。 | 没有编队。各自走向终点，到不了就停在附近。 | 每辆车分到各自的格子，尽量保持出发时的队形。 | 红警可以手动开启编队：保持相对位置，全队按最慢的车走。泰伯利亚黎明没有。 | **两者结合**　可以做成按键开关：平时用现在的停法，按下编队键后保持队形并统一速度。 |
| **围攻站位** | 每辆车自己走到射程边缘。 | 每辆车自己走到射程边缘。 | 多辆车攻击同一目标时，沿弧线散开，间隔约 1.5 格。 | 每辆车从自己的方向找射程边缘的空格。没有空位就向左右最多各偏 90 度，再往里缩一格。 | **用 Modern**　围攻时前排不再挡住后排，火力展开更快。 |
| **地形速度** | 所有可通行地面速度相同。 | 所有可通行地面速度相同。 | 每种地形、每类底盘速度不同，混凝土上快 10%。 | 每种地形、每类底盘速度不同。泰伯利亚黎明里履带车在路上快 43%，步兵快 71%，轮式不变。红警的数值在 rules.ini。 | **待定**　两款参考游戏都有，地图会有快路和慢路。寻路要按速度算代价，也需要先有地形类型，而高清地形已搁置。 |
| **受损减速** | 残血不减速。 | 残血不减速。 | 车辆半血以下降到 66%，三分之一血以下反而是 85%，这是原版的怪癖。 | 车辆半血以下降到 75%，只有一档。 | **保留旧版**　残血更难撤退。如果想要，C&C 的一档规则最简单。 |
| **碾压步兵** | 不能碾压。 | 不能碾压。 | 能碾压的车辆开上去，敌方步兵直接死亡。 | 能碾压的车辆开上去，敌方步兵直接死亡。车辆靠近时步兵会先躲开。 | **做成开关**　两款参考游戏都有。步兵对坦克变弱，造价和伤害要重新平衡。C&C 的躲避让它没那么残酷。 |
| **步兵占格** | 一格一个步兵。 | 一格一个步兵。 | 一格最多五个步兵。 | 一格最多五个步兵。 | **保留旧版**　步兵密度和火力密度大增，射程、溅射、选取和画面都要改。 |

## 战斗

| 规则 | 本项目现在 | HostileTakeover | OpenD2K Modern | C&C Remastered | 建议 |
| --- | --- | --- | --- | --- | --- |
| **自动选目标** | 同旧版。炮塔不会轻易换掉已锁定的目标。 | 按对目标的伤害效率、目标残血、对方威胁和距离综合打分。 | 打最近的敌方单位，没有单位再打炮塔。当前目标仍在射程内就继续打。 | 按目标价值除以距离打分，价值随目标击杀数增加。不考虑克制和残血。 | **保留旧版**　旧版规则在三款里最聪明。 |
| **待命时的反应** | 射程内开火，被打会还击，四格内友军支援。守卫（G）半径五格，离岗超过八格就回来。 | 射程内有敌人就开火。被打会还击，四格内的空闲友军一起支援。 | 待命单位只打射程内的。警戒单位会追击离岗位 6 格内的敌人，然后回到岗位。 | 待命只打射程内的，玩家单位默认不还击射程外的敌人。区域警戒按两倍射程搜索，最多 10 格，离岗超过一倍射程就回来。 | **保留旧版**　守卫和归位已经有了，三款里旧版的反应最主动。 |
| **推进攻击** | 推进途中只自动攻击单位和炮塔，不打普通建筑。 | 推进途中只自动攻击单位和炮塔，不打普通建筑。 | 依次找射程内的单位、刚打它的敌人、炮塔、其他建筑。追击最多离开交战点 8 格，打完继续走。 | 公开的代码里没有推进攻击命令。 | **用 Modern**　推进更彻底，不会从敌方基地穿过去而不开火，也不会被诱走太远。 |
| **伤害类型** | 同旧版。 | 伤害分步兵、车辆、建筑三档，写在兵种表里。 | 弹头对护甲查表，每种弹头对每种护甲有不同百分比。 | 弹头对护甲查表。没有护甲、木、铝、钢、混凝土共五类。 | **保留旧版**　克制关系更细，但所有兵种数值要重做。旧版三档已经能表达现有兵种的克制。 |
| **溅射和误伤** | 没有溅射。Ctrl 右键强制开火可以误伤。 | 只伤害被瞄准的目标，没有溅射，自动开火不误伤友军。 | 按弹头半径溅射，越远伤害越低，友军也会受伤。 | 命中点周围 1.5 格内都受伤，越远越低，友军也会受伤，只有开火者自己除外。 | **做成开关**　两款参考游戏都有。火炮对人群更强，密集编队有风险，近身混战更混乱。 |
| **命中精度** | 同旧版。 | 开火必中原目标，目标跑动也能命中。 | 落点有随机偏差，每远一格左右各多约 4 像素。部分导弹会追踪。 | 多数武器瞄得准。行进中开火、火箭和穿甲弹打步兵或地面时会偏，越远越偏，最多 1 到 2 格。 | **保留旧版**　移动可以躲炮弹。要配合溅射才有意义，单独采用只会降低伤害。 |
| **行进间开火** | 不能。停下来才开火，炮塔可以边走边转。 | 不能。主动性高的兵种会停下来交战。 | 原版只在等路时开火。 | 可以。带炮塔的车边走边打，但命中会偏。个别车型必须停车。 | **待定**　坦克追击和撤退更有力，是 C&C 手感的重要来源。车队调度不受影响，但射程、伤害和步兵强度要重新平衡。 |
| **副武器** | 每个单位一种武器。 | 每个单位一种武器。 | 可有主副两种武器，按射程和对目标护甲的效果自动选。 | 可有主副两种武器，按对目标护甲的效果选，在射程内的优先。 | **保留旧版**　旧版兵种没有副武器数据，需要新设计。 |
| **开火暴露位置** | 开火不影响视野。 | 开火不影响视野。 | 单位攻击玩家时，它所在的格子会对被攻击方显示。 | 同样会对被攻击的玩家显示开火者所在位置。 | **用 Modern**　两款参考游戏一致。被迷雾里的火炮攻击时，能知道炮在哪里。 |
| **步兵卧倒** | 没有。 | 没有。 | 战斗代码里没有找到。 | 步兵受惊后趴下，受到的伤害减半，行动变慢。 | **待定**　步兵更耐打，战斗更有画面感。需要卧倒和匍匐动画，旧版素材没有。 |
| **特殊兵种** | 同旧版，25 种对象。 | 掠夺者占领建筑，特工远程狙击并缓慢自愈，复制器可按三分之一造价复制单位。 | 隐形单位、策反坦克、自爆坦克、破坏者、工程师、弗瑞曼人。 | 红警有间谍、盗贼、医生、军犬、谭雅。泰伯利亚黎明有隐形坦克和突击队员。两款都有工程师。 | **待定**　这些是各自的特色。挑一两种加入时，要做新美术和音效。 |
| **空中单位** | 没有空军。 | 没有空军。 | 有运输机、扑翼机空袭，防空武器单独标记。 | 有直升机，红警还有固定翼飞机，要回机场补弹。防空武器单独标记。 | **保留旧版**　需要空中层、防空规则和全套美术。 |
| **超级武器** | 没有。 | 没有。 | 宫殿提供死亡之手导弹、弗瑞曼人、破坏者等，自动充能。 | 红警有核弹、铁幕、超时空传送、伞兵等 8 种。泰伯利亚黎明有离子炮、核弹、空袭。核弹和铁幕代码默认充能 14 分钟，其中 4 种断电就停。 | **保留旧版**　需要新建筑、倒计时界面和平衡。 |
| **沙虫** | 没有。 | 没有。 | 沙虫在沙地游荡并吞掉车辆。新增选项可让它吃掉沙锤兵。 | 没有沙虫。 | **保留旧版**　和旧版世界观不合。 |
| **占领建筑** | 同旧版。 | 掠夺者进入即占领并消失。城墙、炮塔、复制器不能占领。带走对应份额的资金。 | 工程师同样进入即占领并消失，精炼厂和筒仓带走部分香料。破坏者则直接炸毁。 | 泰伯利亚黎明进入即占领。红警要先把建筑打到四分之一血以下，否则只造成三分之一伤害。工程师都会消失。 | **保留旧版**　红警的规则能防止开局偷家。旧版掠夺者要先研究高级人力中心，问题不大。 |
| **抢修建筑** | 没有。建筑靠花钱慢慢修。 | 没有。 | 没有找到。 | 红警的工程师进入己方建筑会立即修满，然后消失。泰伯利亚黎明没有。 | **待定**　给掠夺者多一种防守用途，画面不用新做。 |
| **建筑被毁的幸存者** | 只有爆炸和焦痕。 | 建筑被毁后只有爆炸和焦痕。 | 被毁或出售的建筑按造价跑出最多 4 个步兵。 | 被毁时按造价跑出 1 到 5 个步兵，会反击凶手。出售时也有。 | **做成开关**　两款参考游戏都有。攻入基地后还要清理残兵。 |
| **车辆乘员逃生** | 没有。 | 没有。 | 没有找到。 | 车辆被毁时有一半机会跑出一名步兵。 | **待定**　让损失不那么彻底，还能配合修理和占领。可以和上一条放进同一个开关。 |

## 经济

| 规则 | 本项目现在 | HostileTakeover | OpenD2K Modern | C&C Remastered | 建议 |
| --- | --- | --- | --- | --- | --- |
| **采矿量和速度** | 同旧版。 | 一车 1,000 资金，卸货 4 秒，进厂和出厂各 2 秒。 | 一车 7 份共 700 香料，每份装载 3 秒、卸载 3 秒（默认速度）。 | 泰伯利亚黎明一车 700。红警代码默认一车 28 份，金矿 980，宝石更贵，实际单价以 rules.ini 为准。红警每份约 1.2 秒，卸货约 3 秒，一次到账。 | **保留旧版**　收入节奏决定所有造价，不建议动。宝石这种高价矿可以以后作为地图玩法加入。 |
| **处理厂分配** | 矿车自己挑处理厂，不会全挤在一座。 | 按原版打分挑处理厂。 | 选名下矿车最少的处理厂，不看距离。 | 选最近的、正好能接车的处理厂。玩家指定过的优先。 | **保留旧版**　多厂分散时，Modern 的矿车可能绕远路。 |
| **矿车空运** | 没有。矿车全程自己开。 | 没有。矿车全程自己开。 | 离目的地超过 8 格时可呼叫运输机吊运。 | 没有。矿车全程自己开。 | **保留旧版**　远矿收益大增，但需要空中单位。 |
| **矿区再生** | 同旧版。遭遇战为慢速恢复。 | 可选关闭、慢、正常。从相邻矿格蔓延，最多恢复到原来的 60%。 | 挖完就没有。孢子隆起会定时长大并爆出新的香料区。 | 矿会长厚，长到一半以上就向旁边蔓延。红警约每 2 分钟一轮，只有金矿会长。泰伯利亚黎明的树会不断产矿。 | **保留旧版**　旧版的上限防止矿区无限扩大。三款都鼓励抢点。 |
| **仓储上限** | 同旧版。满仓后矿车停在厂里等。 | 处理厂 3,000，仓库 5,000。满仓后矿车停在厂里等。 | 精炼厂 2,000，筒仓 1,500。超出的香料直接损失。现金和香料分开算，现金没有上限。 | 超出的矿直接损失，现金没有上限。泰伯利亚黎明为精炼厂 1,000、筒仓 1,500。红警的数值在 rules.ini。 | **保留旧版**　两款参考游戏的惩罚更重，更逼玩家建仓库。 |
| **补发矿车** | 建成处理厂送一辆，之后要自己造。 | 建成处理厂送一辆矿车，之后要自己造。 | 建成精炼厂也送一辆。新增选项：有精炼厂却一辆矿车都没有时，约 20 秒后免费补一辆。 | 建成精炼厂送一辆，之后要自己造。没有补发。 | **做成开关**　矿车被灭后不会彻底断收入，新手更友好。 |
| **缺电对生产** | 工厂统一半速，总部施工不受影响。 | 缺电时工厂统一半速，总部施工不受影响。 | 电力低于 100% 降到一半，低于 50% 降到四分之一，低于 10% 降到八分之一，施工也受影响。 | 低于 100% 用时 1.5 倍，低于 50% 为 2.5 倍，完全没电为 4 倍。施工也受影响。 | **做成开关**　C&C 的三档比 Modern 温和，开关打开时建议用这一套。 |
| **缺电对研究** | 缺电时研究暂停。这和旧版不一致，是移植时的偏差。 | 缺电时研究照常进行，只有动画停住。 | 建筑升级速度不随电力变化。 | 没有研究，不适用。 | **保留旧版**　选“保留旧版”就修正这处偏差，研究不再受断电影响。另外两款也没有停研究的做法。 |
| **缺电时的防御塔** | 同旧版。 | 缺电或没有监控中心时不会自动开火。没有监控中心但有电时可手动指定目标。 | 电力低于 100% 时炮塔停火。 | 只有标记为耗电的防御建筑停火，例如特斯拉线圈、方尖碑。机枪碉堡这类不受影响。 | **保留旧版**　三款都让断电削弱防御。可以考虑留一种不耗电的低级防御。 |
| **缺电时建筑掉血** | 没有。 | 没有。 | 没有找到。 | 红警：耗电的建筑每分钟掉 1 点血，掉到一半为止。泰伯利亚黎明没有找到。 | **保留旧版**　影响很小，只是提醒补电。不必加。 |
| **发电厂受损** | 残血仍满额供电。 | 发电厂残血仍满额供电，直到被摧毁。 | 供电量按剩余生命比例下降。 | 供电量按剩余生命比例下降。 | **用 Modern**　两款参考游戏一致。打残发电厂就有效果，也让维修更重要。 |
| **维修建筑** | 同旧版。 | 每次更新修 1 点生命、花 1 资金，约每秒 12 点。 | 修满一座建筑约花一半造价，贵的建筑每点更贵。 | 红警约每秒修 5 点，修满约花四分之一造价。泰伯利亚黎明约五分之一。 | **保留旧版**　便宜建筑修得更省，贵重建筑更费钱。旧版修得最快。 |
| **出售建筑** | 退一半造价，立即完成。 | 退一半造价，立即完成。 | 退一半造价，有拆除过程，期间会跑出步兵。精炼厂先扣掉矿车价再算一半。 | 和 Modern 基本相同：退一半，有拆除过程，跑出步兵，精炼厂先扣矿车价。 | **保留旧版**　多了几个免费步兵，拆除期间仍可能被打掉。 |
| **进口港采购** | 没有。 | 没有。 | 按浮动价格订货，最多便宜 25%，每单默认 6 个，定时由飞船送达。 | 没有浮动价格的采购。泰伯利亚黎明的 Nod 用机场代替车厂，由飞机送车。 | **保留旧版**　多一条快速补兵渠道，需要新建筑和送货动画。 |
| **补给箱** | 没有。 | 没有。 | 地图随机出现箱子：一半是现金 1,000，其余是爆炸、揭图、重新遮图、送单位、隐身。 | 多人局可选。红警有 18 种，代码默认现金约占三分之一，另有单位、小队、装甲、速度、火力等加成。 | **做成开关**　鼓励侦察，但有运气成分，对战不够公平。 |

## 生产

| 规则 | 本项目现在 | HostileTakeover | OpenD2K Modern | C&C Remastered | 建议 |
| --- | --- | --- | --- | --- | --- |
| **取消生产** | 直接撤单，退回已付的钱。 | 直接撤单，退回已付的钱。 | 第一次点是暂停，第二次点才取消并退款。没钱时也会挂起。 | 同样先暂停、再取消并全额退回已付的钱。没钱时等待。 | **用 Modern**　两款参考游戏一致。可以先暂停省钱，不丢进度。 |
| **多工厂加成** | 同旧版。 | 每座工厂有自己的队列，各自同时生产。 | 同类工厂共用一条队列，两座 150% 速度，三座以上 200%。 | 红警同类工厂共用一条线，两座 2 倍速，三座 3 倍速，资料片规则限制为 2 倍。泰伯利亚黎明多座没有加成。 | **保留旧版**　操作更省事，但总产能低于或等于现在的并行生产。 |
| **生产队列长度** | 每座工厂最多 50 个，可设一种单位循环。 | 每座工厂可排队，可设一种单位循环。 | 扩展队列每种最多 99 个，可设无限。左键加 1，Shift 加 10，右键设无限。 | 核心代码里每类一次只造一个。重制版界面预留了连续建造的请求，具体做法不在公开代码里。 | **用 Modern**　主要是操作更快。可以只学 Modern 的点击方式，保留每厂独立队列。 |
| **科技升级** | 同旧版。 | 研发中心升级人力中心（750）和车辆站（1,000），各一级，升级时对应工厂停产。 | 每类建筑各自升级，最多三级，逐级解锁兵种，受关卡科技等级限制。 | 没有升级。造出前置建筑就解锁，另受关卡科技等级限制。 | **保留旧版**　旧版兵种数量不够分三级。C&C 的做法更简单，但研发中心会失去作用。 |
| **施工方式** | 同旧版。 | 选好位置后在原地慢慢建起来，施工中会被打。 | 先在侧栏造好，再一次放到地图上。 | 先在侧栏造好，再一次放到地图上。 | **保留旧版**　两款参考游戏一致，但塔防推进更容易，还会改变整个建造界面。旧版在这里有自己的特色。 |
| **建造范围** | 同旧版。 | 离己方建筑三格内，炮塔四格内。炮塔不能延伸基地。 | 离己方建筑或混凝土两格内，任何建筑和城墙都能延伸。 | 中间最多隔一格。泰伯利亚黎明必须紧贴。算作基地的建筑都能延伸。 | **保留旧版**　旧版不让炮塔延伸，能防止炮塔一路爬到敌方门口。 |
| **混凝土地基** | 没有地基要求。 | 没有地基要求。 | 没铺满混凝土的建筑会慢慢掉血，直到剩一半。混凝土还能扩大建造范围。 | 没有地基要求，建筑自带一圈地面。 | **保留旧版**　多一道花费和操作。三款里只有沙丘有。 |
| **修理单位** | 普通单位不能修理，只有特工会自愈。 | 普通单位不能修理，只有特工会自愈。 | 维修站每次修 8 点生命，修满约花一半造价。 | 维修站一次修一辆。红警修满约花四分之一造价。 | **用 C&C**　两款参考游戏都有。C&C 更便宜，才值得把贵重坦克撤回来。可以让车辆站兼任，不做新建筑。 |
| **集结点** | 同旧版。 | 工厂右键设集结点。 | 同样支持，矿车只会去有香料的集结点。 | 公开的代码里没有玩家集结点。 | **保留旧版**　旧版已经够用。可以补上矿车那条例外。 |

## 界面

| 规则 | 本项目现在 | HostileTakeover | OpenD2K Modern | C&C Remastered | 建议 |
| --- | --- | --- | --- | --- | --- |
| **战争迷雾** | 探索过的地方一直可见，敌人也一直显示。F4 或开局选项可改成离开视野就变暗。 | 探索过的地方一直可见，敌人也一直显示。 | 和旧版一样，探索过就一直可见。 | 同样探索过就一直可见。红警另有选项，黑幕每 4 分钟重新长回来一圈。 | **保留旧版**　三款默认一致。会重新变暗的迷雾是本项目自己加的。 |
| **小地图与雷达** | 小地图一直可用。监控中心通电时视野更大。 | 小地图一直可用。代码会计算雷达是否通电，但没有用它隐藏敌人。 | 需要雷达且电力充足。没有时小地图变黑，只能用来移动镜头。 | 同样需要雷达建筑和充足电力。红警的卫星可以替代雷达。 | **用 Modern**　两款参考游戏一致。监控中心更有价值，断电会失去情报。 |
| **单位上限** | 双方合计 1,100 个对象。1,000 辆车持续改令时每步约 3.7 毫秒。 | 人类玩家 500 个单位、300 座建筑。 | 原版有对象上限，新增选项可放开到一万。 | 全场共用：车辆 500、步兵 500、建筑 500。泰伯利亚黎明每方默认各 125。 | **待定**　现在的上限已高于旧版实际会用到的数量。等实机帧率测过再定数字。 |
| **胜负条件** | 沙盒和遭遇战：失去所有总部就输。任务按目标判定。 | 战役由任务脚本决定。 | 建筑和地面单位全灭才算输。新增选项可以忽略最后剩下的矿车。 | 多人局里建筑和单位全灭才算输。战役由触发器决定。 | **做成开关**　对局会更完整，但收尾更长。可以在开局时选择。 |
| **难度** | 三档只改变电脑的反应、兵力、进攻频率和建筑数量，双方收支和伤害相同。 | 简单和普通：玩家建造快 20%、受伤少 10%。简单另加火力 20%、采矿 20%。 | 简单造价 75%、速度 125%。困难造价 125%、速度 75%。 | 三档各有一组倍率：火力、装甲、速度、射速、造价、建造时间。数值在 rules.ini。 | **保留旧版**　这里的“保留旧版”指保留本项目现在的公平做法。想更容易上手，可以只在简单难度加旧版的玩家加成。 |
| **追加命令** | Shift 追加最多 16 项移动或攻击。 | Shift 追加最多 16 项移动或攻击。 | 说明文档里没有找到连续路点命令。 | 红警可排最多 10 个移动目的地，可循环。泰伯利亚黎明的代码里没有。 | **保留旧版**　旧版更强，不建议改。 |
| **电脑玩家进攻** | 已实现。会采矿、建造、研究和侦察，集结后推进，打不过撤退，受迷雾限制，付的钱和玩家相同。 | 按任务脚本的行动组进攻。 | 先在基地外集结，凑够 15、30 或 50 个再一起推进，打不过会撤退重组。 | 按预设小队模板出兵，代码默认每 2.5 到 10 分钟派一批。选最近、对自己威胁最大的玩家作主要敌人。会修理，缺钱时出售。 | **两者结合**　已完成，等你实际对战后再调强弱。C&C 的“记住谁打过我”等有三方以上时才有用。 |

## 代码依据

行号对应上面写明的版本。

| 规则 | 旧版和 Modern | C&C |
| --- | --- | --- |
| 斜向速度 | HT gawcDiagonalDist；D2K modern_move.cpp | [RA DRIVE.CPP:1720](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L1720)、[RA DRIVE.CPP:1747](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L1747) |
| 任意角度行驶 | D2K modern_move.cpp modernPlan | [RA FINDPATH.CPP:432](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FINDPATH.CPP#L432) |
| 转弯和加减速 | D2K modern_move.cpp 985 行起 | [RA DRIVE.CPP:646](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L646) |
| 车身重叠 | D2K modern_move.cpp 10 至 16 行 | [RA DRIVE.CPP:891](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L891) |
| 编队落点 | D2K applyModernFormations | [RA CONQUER.CPP:956](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/CONQUER.CPP#L956)、[RA DRIVE.CPP:646](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L646) |
| 围攻站位 | D2K modernAttackApproach | [RA FOOT.CPP:870](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FOOT.CPP#L870) |
| 地形速度 | D2K World::getSpeed | [TD CONST.CPP:261](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/CONST.CPP#L261)、[RA DRIVE.CPP:1138](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L1138) |
| 受损减速 | D2K World::stepSpeed | [RA DRIVE.CPP:1158](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DRIVE.CPP#L1158)、[TD DRIVE.CPP:1145](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/DRIVE.CPP#L1145) |
| 碾压步兵 | D2K crushCheck、crushInfantry | [RA UNIT.CPP:4575](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L4575) |
| 步兵占格 | D2K cellspotFrom、cellspotTo | [RA CONST.CPP:353](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/CONST.CPP#L353) |
| 自动选目标 | HT ScoreTarget；D2K unitAutoTarget | [RA TECHNO.CPP:1515](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L1515) |
| 待命时的反应 | HT kmidNearbyAllyHit；D2K updateGuarding | [RA FOOT.CPP:985](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FOOT.CPP#L985)、[RA TECHNO.CPP:4924](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L4924)、[RA TECHNO.CPP:5357](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L5357) |
| 推进攻击 | HT FindEnemyWhenMoving；D2K attackMoveAcquire（新增功能） | — |
| 伤害类型 | HT GetDamageTo；D2K warheadVersus | [RA COMBAT.CPP:69](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/COMBAT.CPP#L69) |
| 溅射和误伤 | D2K damageTiles | [RA COMBAT.CPP:159](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/COMBAT.CPP#L159) |
| 命中精度 | D2K fireAt | [RA BULLET.CPP:691](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BULLET.CPP#L691)、[RA TECHNO.CPP:3172](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L3172) |
| 行进间开火 | HT MobileUnit.cpp kstMove；D2K docs/STATUS.md | [RA UNIT.CPP:4297](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L4297)、[RA TECHNO.CPP:3172](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L3172) |
| 副武器 | D2K newBestBullet | [RA TECHNO.CPP:339](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L339) |
| 开火暴露位置 | D2K fireAt 中的 shroud 处理 | [RA TECHNO.CPP:3172](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L3172) |
| 步兵卧倒 | — | [RA INFANTRY.CPP:323](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/INFANTRY.CPP#L323) |
| 特殊兵种 | HT Replicator.cpp；D2K updateStealth 等 | [RA IDATA.CPP](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/IDATA.CPP)、[TD IDATA.CPP](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/IDATA.CPP) |
| 空中单位 | D2K flyUnit、launchOrnithopters | [RA AIRCRAFT.CPP](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/AIRCRAFT.CPP) |
| 超级武器 | D2K specialWeapon | [RA DEFINES.H:806](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DEFINES.H#L806)、[RA HOUSE.CPP:657](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L657)、[TD DEFINES.H:309](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/DEFINES.H#L309) |
| 沙虫 | D2K updateWormWandering | — |
| 占领建筑 | HT SpInfantry.cpp；D2K captureBuilding | [RA INFANTRY.CPP:609](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/INFANTRY.CPP#L609)、[TD INFANTRY.CPP:678](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/INFANTRY.CPP#L678) |
| 抢修建筑 | — | [RA TECHNO.CPP:3900](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L3900) |
| 建筑被毁的幸存者 | D2K releaseSurvivors | [RA BUILDING.CPP:5920](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L5920)、[RA BUILDING.CPP:1699](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L1699) |
| 车辆乘员逃生 | — | [RA UNIT.CPP:1035](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L1035)、[TD UNIT.CPP:953](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/UNIT.CPP#L953) |
| 采矿量和速度 | HT Processor.cpp；D2K updateUnloadingSpice | [RA RULES.CPP:95](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/RULES.CPP#L95)、[TD TYPE.H:862](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/TYPE.H#L862)、[RA UNIT.CPP:2505](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L2505) |
| 处理厂分配 | HT Miner.cpp；D2K getRefineryIndex | [RA TECHNO.CPP:6028](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6028)、[RA UNIT.CPP:4444](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L4444) |
| 矿车空运 | D2K harvesterAirliftCheck | [RA UNIT.CPP:2886](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/UNIT.CPP#L2886) |
| 矿区再生 | HT fogmap.cpp；D2K updateCrates | [RA CELL.CPP:3022](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/CELL.CPP#L3022)、[RA MAP.CPP:999](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/MAP.CPP#L999)、[TD MAP.CPP:904](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/MAP.CPP#L904) |
| 仓储上限 | D2K updateStorage | [RA HOUSE.CPP:1868](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L1868)、[TD BDATA.CPP:671](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/BDATA.CPP#L671) |
| 补发矿车 | D2K freeHarvesterCheck（新增功能） | [RA BUILDING.CPP:2544](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L2544) |
| 缺电对生产 | HT Builder.cpp；D2K powerScale | [RA TECHNO.CPP:6479](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6479)、[TD TECHNO.CPP:291](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/TECHNO.CPP#L291) |
| 缺电对研究 | HT Research.cpp 287 行、D2K production.cpp 879 行；本项目 basin.cpp powered | — |
| 缺电时的防御塔 | HT Tower.cpp；D2K buildings.cpp 46 行 | [RA BUILDING.CPP:3053](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L3053)、[TD BUILDING.CPP:1062](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/BUILDING.CPP#L1062) |
| 缺电时建筑掉血 | — | [RA HOUSE.CPP:1044](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L1044) |
| 发电厂受损 | D2K updatePower | [RA BUILDING.CPP:4934](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L4934)、[TD BUILDING.CPP:5180](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/BUILDING.CPP#L5180) |
| 维修建筑 | HT Struct.cpp；D2K updateBuildingRepair | [RA BUILDING.CPP:5761](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L5761)、[RA TECHNO.CPP:6620](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6620)、[TD BDATA.CPP:4766](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/BDATA.CPP#L4766) |
| 出售建筑 | D2K sellBuilding、freeBuilding | [RA TECHNO.CPP:6115](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6115)、[RA BUILDING.CPP:3649](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L3649)、[RA BDATA.CPP:3670](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BDATA.CPP#L3670) |
| 进口港采购 | D2K updateStarport | [TD BUILDING.CPP](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/BUILDING.CPP) |
| 补给箱 | D2K spawnRandomCrate、pickupCrate | [RA CONST.CPP:406](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/CONST.CPP#L406)、[TD CELL.CPP:1941](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/CELL.CPP#L1941) |
| 取消生产 | D2K unitCancel | [RA HOUSE.CPP:2538](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L2538)、[RA FACTORY.CPP:481](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FACTORY.CPP#L481) |
| 多工厂加成 | D2K countBonus | [RA TECHNO.CPP:6479](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6479)、[TD TECHNO.CPP:291](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/TECHNO.CPP#L291) |
| 生产队列长度 | D2K autoAdd、autoInfinite（新增功能） | [RA HOUSE.CPP:2460](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L2460)、[RA DLLInterface.h:387](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DLLInterface.h#L387) |
| 科技升级 | HT Research.cpp；D2K canSideUpgradeGroup | [RA HOUSE.CPP:843](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L843) |
| 施工方式 | HT BuildMgr.cpp；D2K placeBuilding | [RA HOUSE.CPP:2460](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L2460) |
| 建造范围 | D2K canPlaceBuilding | [RA DISPLAY.CPP:683](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DISPLAY.CPP#L683)、[TD DISPLAY.CPP:882](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/DISPLAY.CPP#L882) |
| 混凝土地基 | D2K kDecays、addConcrete | [RA DISPLAY.CPP:683](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/DISPLAY.CPP#L683) |
| 修理单位 | D2K updateRepairing | [RA BUILDING.CPP:4129](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/BUILDING.CPP#L4129)、[RA TECHNO.CPP:6620](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/TECHNO.CPP#L6620) |
| 集结点 | D2K rally.cpp（新增功能） | — |
| 战争迷雾 | HT fogmap.cpp；D2K shroud.cpp | [RA LOGIC.CPP:280](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/LOGIC.CPP#L280) |
| 小地图与雷达 | HT SimUI.cpp 1949 行；D2K radarActive | [RA HOUSE.CPP:1274](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L1274) |
| 单位上限 | HT game.cpp 399 行；D2K kMaxObjectsUnlimited | [RA RULES.CPP:95](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/RULES.CPP#L95)、[TD DEFINES.H:1950](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/TIBERIANDAWN/DEFINES.H#L1950) |
| 胜负条件 | D2K evaluateExists | [RA HOUSE.CPP:1225](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L1225) |
| 难度 | HT ht.h 72 行起；D2K difficultyCostPercent | [RA HOUSE.CPP:280](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L280)、[RA RULES.CPP:311](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/RULES.CPP#L311) |
| 追加命令 | HT kcmsgQueuedMax；D2K docs/STATUS.md | [RA FOOT.H:191](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FOOT.H#L191)、[RA FOOT.CPP:2314](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/FOOT.CPP#L2314) |
| 电脑玩家进攻 | D2K ai_modern.cpp（新增功能） | [RA HOUSE.CPP:4823](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L4823)、[RA HOUSE.CPP:979](https://github.com/electronicarts/CnC_Remastered_Collection/blob/f1f0d42bc2dcd06d5d1df943c6150ab34bf307ae/REDALERT/HOUSE.CPP#L979) |
