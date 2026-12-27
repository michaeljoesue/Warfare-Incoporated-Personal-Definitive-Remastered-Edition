# 开发日志 · 首轮 T07 光照与双楼试验

2026-12-25 至 26 日的原版 T07.1–18 与视觉方案讨论。旧素材要求仅供复现当时的版本。

[返回开发日志](devlog.md) · [阶段总表](roadmap.md) · [现行操作](player-guide.md)

## 2026-12-26 · 与 OpenD2K 的整体对比

不含 3D。车队寻路、改令反应、2D 建筑材质、太阳运动、灯光回路、建筑朝向与出入口、单人回放已领先。画面后期与特效、写实地形与素材后台读取、任务与地图编辑器、画质设置尚未赶上。清单与对应课题见[与 OpenD2K 的整体对比](opend2k-comparison.md)。

## 2026-12-26 · 参考 OpenD2K 的光效做法

阅读 OpenD2K 的 2D 图形说明与相关代码（未运行，3D 不在范围）。建筑表面材质本引擎更进一步；OpenD2K 观感来自离线渲染素材加泛光、保色压缩、灯光叠加、发光层规则、锚点投影和起火、摧毁、建造特效。时段光照本引擎已有四时段、天空色、移动太阳和灯光强度，缺按时段饱和度和泛光参数。新增课题 L11–L14，详见[建筑光效与粒子开发课题](t07-lighting-topics.md#七可参考-opend2k-的部分)。

## 2026-12-25 · 灯光烘焙与代码分工

建议建筑自身的灯光效果（警示灯、冷光、焊弧照在建筑上）在素材中烘焙，闪烁节奏、游戏状态、粒子、照到地面和单位的光以及光晕交给代码。此分工决定写实上限，需在制作下一栋建筑前定下，先用建造厂做对照试验。详见[建筑光效与粒子开发课题](t07-lighting-topics.md#五灯光由素材烘焙还是由代码计算)。

## 2026-12-25 · 写实画面评估

以 C&C Generals 2 复活版录像为参考，评估现有引擎与素材。引擎框架能做到七八成观感，差距主要在地表、树木植被和单位。建议先补地表与植被，单位改用 3D 模型离线渲染，剩余着色移到 GPU，并控制建筑精修范围。详见[写实画面评估与建议](t07-realism-roadmap.md)。

## 2026-12-25 · 建筑光效倒退整理

对照 T06（`a697134`）与当前 main，确认 T07 删除了 T06 的整套建筑光效（提交 `09a1949`，约 2,600 行代码与测试），新系统只接回烟、焊弧、警示灯和冷光双闪。保留的四项因改用实时点光源、光晕被裁在轮廓内、没有泛光而变差，不是引擎限制。原因、T06 效果清单和 L01–L10 课题见[建筑光效与粒子开发课题](t07-lighting-topics.md)。

## 2026-12-25 · T07.18 建造厂焊弧自检

旧自检把焊灯推算次数当成焊弧总数。带实测挂点的素材优先使用挂点，正常发射一束时推算次数为零，导致双楼检视提前停止。

- 分开记录实际发射数、显式挂点发射数和焊灯结合喷嘴方向的推算发射数。移动机构在施焊、断电施焊和恢复资金时应只有一束有方向的焊弧，缺资停工时应为零。保持原有发射顺序、光照与生产时钟。
- 窗口自检用合成运动帧覆盖挂点与灯并存、旧版方向回退、无方向、漏发和重复发射。使用双楼素材复查时，可在四个方向的 PAIR 与 DETAIL 行对照 arcs、explicitArcs 和 steered。合成测试与私人素材实测分别记录。

## 2026-12-25 · T07.15–T07.18 已合入 main

[PR #75](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/75) 合并为 [6b2ebe5](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456)。验收程序 `c7f9f322` 与合并提交的文件树一致。[分支检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51718366377)和[主线回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51720643258)的三组任务均通过。T01 数据已完成实测，玩家验收单独记录。T02 未接入。

- T07.15 三地表的磨损、积雪和沙脊跟随地坪与地图坐标，接触暗部和太阳长影避免叠黑。
- T07.16 在本机生成分层刚体遮挡区间，工作机构、风扇、转子分别跟随原有时钟。T07.17 三档材质相邻过渡，保留裁剪矩形到显卡上传，按实际分配计入缓存，恢复 1024 三层零重读。
- T07.18 焊点方向、反弹火星、烟流和近光响应接入生产状态。四向、损坏、残骸、缺资、断电、复工、旧包和重放均有记录。
- 300% 夜间双楼硬件 P95 为 5.13 毫秒，四厂错峰两轮为 15.39、14.00。保留百车第 116 帧提交偏慢、软件建造厂近一像素差异、细桁架软影偏厚和高倍软件性能。不以短测承诺全程 60 帧。

[T07.18 实机报告](t07-18-in-game-review.md) · [进度总表](roadmap.md) · [早期设计档案](archive/README.md) · [文档排查](documentation-audit-pr75.md)

**文档整理**　恢复 17 份早期设计与阶段记录。整理六份 T07 公开版，更新操作手册、随包说明和 A05 跟踪表。加入文档检查和随包文件核对。原始实机附件留在本机。T07.19 拟验证单向六姿态装配。

## 2026-12-25 · T07.3–T07.14 合入 main

[PR #74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) 合并为 [d6e43d8](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/d6e43d876bf640effdd77792574f4a17f9b22d08)。与[验收提交 c4b63e44](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/c4b63e44284390b59fd9c3972bd7696a9fce3ba0) 的文件树相同。[合并前检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51708144357)通过，合并后另跑[主线回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51710122333)。此前 T07.2 的三档显示说明止于 #73。

### 引擎变化

- **T07.3–T07.6**　四向地坪、接触暗部、可见面高度、局部遮挡、日照投影和环境挂点接入原有战场。净空工具只做几何检查。T03 八方向寻路、矩形封格、出口预留与让位规则沿用原实现。
- **T07.7–T07.10**　修复红灯一次周期内的二次闪动。入口冷灯与机械时钟分离。支持本地生成的 WI7C 运行库、重复帧共享、局部裁切、预取、地坪居中及遮挡模型投影。旧 WI7A、WI7B 与 WI7R 仍可读取。
- **T07.11–T07.14**　按材质与方向计算天空、地表反射及夜间间接光，三档预过滤并按灯位显示小光源。焊点按工作进度和灯强驱动，停工不再发射新火星。显示设置保留两档动态光照，新建配置默认开启太阳投影。F3 素材选择和迷雾选项独立。
- **回归**　窗口测试覆盖 1,140 个灯光采样、索引和别名、截断记录拒载、太阳换向、停资、迷雾与回放。主线车队固定 84/84、随机 60/60 全员到达，仍有五个场景的相对独行损失高于 Modern。数据见[同场对照](modern.md)。
- **当时的后续计划，机械投影已在 #75 接入**　先用现有三种程序地表验证接地、动态遮挡、材质稳定性和烟火。Generator 落地仍是 25 刻过渡。分段装配、移动构件的独立投影和正式地形材质均待开发。继续定位偶发长帧和软件高倍率开销。新阶段不更改既有计费、供电、占格、存档与回放规则。

[操作手册](player-guide.md) · [沙盒验收](sandbox.md) · [历史总结](midterm-T06.8.md) · [规则对照](rules.md) · [导入](../tools/Pack-Relight.py) · [运行库转换](../tools/Prepare-Relight.py) · [实机检查入口](../tests/front_light.inc)

### #74 实测与交接记录

[T07.14 实测](t07-14-in-game-review.md) · [下一阶段与五份规范修订清单](t07-next-rendering-and-art.md) · [Generator 装配方案](t07-generator-and-environment.md) · [主线文档更新 1bec5339](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/1bec5339afb6358124348e6e66da4f5400c492cc) · [文档提交回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51710806871)

- 引擎合并与文档更新后的两轮 `main` 检查均通过。当时的提交 `1bec5339` 的 Windows、Modern、规则三项为绿色，Windows 内部 sandbox、match、window 全部通过，灯光采样 1,140 项，运行库和投影检查均正常。
- 复核两栋 T01 的遮挡模型。完好与受损建造厂已有五段机械动画，发电机有转子轨道，残骸静态。转换端当时只读基准姿态。撤回整套重做吊臂低模的建议，先对齐已有动画与精灵。
- T07.14 夜间双楼 300% 硬件 P95 为 8.21 毫秒。原包的实测条件与历史数据见 [T07.14 报告](t07-14-in-game-review.md)。
- 后续的接地、投影、材质与烟流已在 #75 接入。高清地表仍暂缓。以下为各次试验的历史读数。

## 2026-12-25 · T07.7–T07.14 双建筑验收候选 c4b63e44

[完整报告](t07-14-in-game-review.md) · [云端回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51708144357) · [PR #74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74)。对应代码已随 #74 合入 main。

- 修正警示灯二次闪动与入口冷光丢失。发电机保留 2×2，建造厂保留 4×4，建造厂四向地坪重新居中。两栋 T01 共用新材质、太阳遮挡、地表接触与环境反射，焊点和受光烟尘按工序变化。收弧按实际灯强停止新火星。
- 本地新增 WI7C 运行数据，由原 WI7B、别名和母版 GLB 生成，包含三档预过滤材质。新建配置默认开启太阳投影，已保存选择保持原值。寻路、碰撞和生产规则未改动。
- 云端三项通过。硬件与软件共 140 张主测试实机截图。双楼夜间硬件 100%、200%、300% 的 P95 分别为 4.07、5.91、8.21 毫秒。四个施工姿态的缩放往返一致。后续重点为正式地表、移动吊臂背面投影、软件高倍显示及烟流细节。

## 2026-12-25 · T07 双楼实机评审 c5169c79

[实测报告](t07-t01-in-game-review.md) · [PR #74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) · [云端任务](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51701232978)。本次结果属于合并前的历史版本。

- 撤下 Classic 固定光照、旧灯光合成与旧版建筑绘制。Shift + F8 切换动态光照和动态光照加太阳投影。旧设置自动迁移，迷雾和 F3 画面选项保留。修复 Sandbox 残骸朝向，缓存软件车灯。
- 本轮离线包 包含完整两套 T01。硬件与软件两条渲染路径共 100 张画面记录，四向、停工、复工、断电、复电、损坏与坍塌已抽测。云端三项通过。
- 双楼硬件 100%、200%、300% 缩放的 P95 依次为 8.26、21.44、65.14 毫秒。优先解决高档动画素材取帧时的长帧，再优化地坪接触、夜间反射、局部遮挡与烟尘受光。分阶段真实装配仍待开发。

## 2026-12-25 · T07.3–7.6 引擎候选版 c3110cd5

[PR #74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) · [验收记录、轮廓评估与装包顺序](t07-3-6-acceptance.md) · [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51644364001)。本次结果属于合并前的历史版本。

- T07.3–7.5 已接入地坪提取、三地表接触效果、可选太阳投影、邻楼受光、普通单位局部遮挡和七类粒子挂点。缺资时停焊，已产生的火花短暂保留。读档和新时间线清除旧效果。原门区前后景、生产与放行逻辑继续使用。
- T07.6 已检查 1,728 组相邻摆放和 576 组对角贴角。贴建地坪最多交叠约 5.61 游戏像素。隔一格时，低于重车直径的 6 组均涉及发电机坍塌残骸。保留 T03 矩形阻挡和 4×4、2×2 本体，暂不开放局部格通行。
- 云端三项通过。T03 固定 84/84、随机 60/60，千单位 80 刻通过。导入工具 10/10。两栋 T01 的四向材质和全部 2,688 个 EXR 已只读检查，机身三档与部分动画完成内存转换。已更新母版目录的五份通用规则。正式全动画装包与画面验收待做。
- 修复高档三层材质缓存循环淘汰，同一姿态暖缓存重复解码为 0。GPU 四厂合成场景动态档 P95 从 316.04 降至 2.08 ms。旧运行包实测四厂为 24.07 ms，500 辆车为 8.41 ms。旧四厂帧时、全动画解码与显存、残骸视觉越界仍需复核。T07.7 的分阶段装配尚未实施。

## 2026-12-25 · T07 至 T07.2 合入 main

[PR #73](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/73) 合并为 [276c49c](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/276c49c202e653a4d9936099b14829f8d15ba3d1)，合并后的文件树与[验收版本 9d375db4](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/9d375db4b99f2e02a55739ee80b9f14c6243fb75)一致。此前 [#72](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/72) 合并为 [ec82bb7](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/ec82bb79f111b56bca22816e979000078112fa2e)，更新了 README、开发日志、[中期总结](midterm-T06.8.md)及[操作手册](player-guide.md)和配图。手册中关于滚轮的说明应结合下文的摆放模式阅读。

### 游戏与素材接口

- **T07 实时光照。** 战场和 Replay 共用昼夜、地形起伏、水面、战斗闪光和车辙。显示设置或 `Shift + F8` 可切换经典、动态光照、动态光照加投影。默认动态光照，地面投影可选。Windows 支持硬件渲染和软件回退，缺少新材质时保留已有精灵或临时图形。
- **T07.1 四向建筑。** Generator 2×2、Construction Yard 4×4、Barracks 3×3、War Factory 4×4。按 0°、90°、180°、270° 分向加载，摆放预览、展开基地车、电脑选址、地图、存档和回放共用朝向。兵营按朝向预留两个候选落点，车厂预留一个落点和两格通道。预留格允许通行，禁止叠建和矿石重生。
- **T07.1 分层材质。** [导入工具](../tools/Pack-Relight.py)默认输出无损压缩的 `WI7B`，相同帧可使用 `WI7R` 引用，继续读取 `WI7A`。8 个内置灯组之外可声明 24 个回路。持续运动部件与生产机构分开计时，缺资时工作机构停帧，风扇可继续转动。前景可遮挡出门单位，视觉门槛不改变模拟落点。
- **T07.2 摆放操作。** 建筑预览和 Dominion 展开选址时，滚轮向上顺时针转 90°，向下逆时针转 90°，镜头倍率不变。R 与 Shift+R 不再旋转。退出摆放后滚轮恢复缩放，R 用于维修。同步更新 F1 帮助和小地图旁提示。
- **T07.2 出兵与出车。** 兵营优先近门，受阻时尝试远门。车厂要求落点和两侧通道均可用。放行前还需有离开门区的下一步。仅请求同一玩家的空闲单位通过 T03 让位，保留在途动作与明确指令。没有安全空位时保留已付款单位并暂停后单扣款，解堵后仅放行一次。下一单资金不足不妨碍已付清的单位出门。自动集结尽量留出门外第一步。
- **兼容性。** 旧地图无朝向记录仍保留原占地和出口，旧 VTS 为 3×2。存档兼容 `BASIN-13` 和 `BASIN-14`。Replay 规则 7 记录实际旋转步数，普通镜头缩放不入录像。规则 6 的旧录像保留原按键解释和放行行为。

### 验证与回归

以下数据取自 [#73 最终检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51615754183)和同版本离线包。[合并后主线检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51617823992)单独记录。

| 项目 | 结果 |
| --- | --- |
| 云端验证 | 规则与内存安全、T03 车队对照、Windows 构建均通过。Windows 规则、对战、窗口测试 3/3 通过，独立目录重跑的 22 张截图一致 |
| 生产和出入口 | 两类建筑四向测试通过，覆盖侧通道、无处让位、敌方堵门、已付清后资金归零、存读档和恢复。两组满队列均出兵 50/50，旧兵营重复生产通过 |
| 操作和录像 | 正反滚轮、系统反向滚动、小数步进、旧键禁用、维修键及旧录像按键解释通过。含两次旋转的录像保存到磁盘后重新加载，回放终局一致 |
| 寻路和负荷 | T03 完成 84/84 个固定及 60/60 个随机场景。1,000 单位负荷测试运行 80 刻，碰撞和存档检查通过 |
| 地图和长局 | Glacier Pass 36 单位 1,072 刻到达，最长等待 226 刻。Delta Reach 17 单位 466 刻到达，最长等待 81 刻。Glacier Pass 追加 14 局全部结束，其中 8 局四人对战，14 局最长等待 266 刻 |
| 本机验证 | 离线 ZIP 逐项校验 2,015 个文件，含 2,005 个运行素材。硬件和软件渲染、素材扫描、窗口及回放检查通过。导入工具 7/7 通过，通用规范示例用合成数据验证 |

首轮曾出现 12 人只送出 11 人、旧兵营重复生产延迟，Glacier Pass 四人种子 3 也曾达到 75,000 刻上限。修复扩大了空位选择范围，并调整默认集结位置。原测试时限不变，最终该局在 30,948 刻结束。

### 残留课题

1. 四向正式材质仍待接入。旧图可能不会随朝向变化，暂以预览角度、预留格和实际落点核对。实物验收还需检查灯位、门框前后关系、连续出兵、损坏和坍塌，以及完整动画包体积、加载延迟和显存占用。通用制作与导入规范 v1.0 已与单座建筑的版本数据分离，母版、私人素材、存档和录像未随 PR 上传。
2. 动态光照每场景采样 120 帧，四座建造厂同时显示时硬件帧时中位数 1.55 毫秒，P95 为 26.02 毫秒，高于 60 帧每秒对应的 16.67 毫秒预算。500 辆车场景为 6.07 / 8.95 毫秒。继续排查建造厂帧时波动。
3. 随机车队场景中最慢场景的单步 P95 为 0.31 毫秒，Modern 对照为 0.06 毫秒。继续关注大编队调度开销和实战长局的多出口拥堵。门区检查只保证能离开预留格，远端集结路径仍由 T03 处理。
