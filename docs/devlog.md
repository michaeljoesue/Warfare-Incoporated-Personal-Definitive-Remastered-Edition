# 开发日志

## 2026-12-28 · R1-D 工具和回归规范入库

[使用与恢复](relight-tools.md) · [开发规则](../AGENTS.md) · [回归清单](../quality/REGRESSION-CHECKLIST.md) · [四栋残课题](t07-r1d-residuals.md)

- 公布 R0 输入检查、建造厂与三栋转换、独立读回、光影片段检查和实机复测工具。保留旧试验编号与报告复现步骤。
- 将样件摘要、旧遮挡映射例外、出入口坐标和风扇实测区域拆到本机校准表。缺失或错版时拒绝依赖它们的操作。新检出可单独做合成测试。
- 本机用现有四份运行库复查了数据读回，重新计算的建造厂负载统计与原报告一致。本次未重新导出母版，未改游戏、存档格式或上次试玩包。私人材料和原始证据留在本机。


## 2026-12-28 · T07 重启 R1-D 合并与交接

[#84](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/84) 已合并到 main。[试玩候选 b57b42ef](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/b57b42efa138029e0a94f5082acc85ba1e42a51a) 与 [合并提交 249932a2](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/249932a28e29b2cae52bc234cb242095a0bab924) 文件树一致。[云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52140651437) · [四项评审与残课题](t07-r1d-residuals.md) · [后续分期](t07-restart-roadmap.md)

- **R1-C 专项**　发电厂 T69、兵营 T65、车厂 T34 与建造厂 T71 已在累计游戏内同场验证。保留独立风扇、缺资停工、低供电例外、双出口和付清后放行。四栋正向完好样件仅在配齐本机运行库后用 `--r1c-sites` 查看。公开程序保留普通入口。
- **R1-D 评审**　实机录像 240 帧。四种建筑在 1440×900 下，100%、150%、200% 各测三轮，P95 中位数为 10.548、13.556、10.272 ms，九轮均达到常规分位目标。私人累计包 590.49 MiB，四份运行库共 50.02 MiB。
- **已修待守**　门与风扇分开复用，三档 1,548 组与串行结果一致。夜间单位单独受光，车厂门楣去除重复亮斑。变焦 96 帧的血条横坐标从 28 个增至 96 个。普通入口百车第 116 帧三轮约 3.89–4.07 ms，同程序切回旧合成路径为 71.784 ms。
- **未关闭**　四座建造厂错峰 P95 为 24.659 ms，较上一候选增加 0.825 ms。继续记录冷入镜、长局显存、软件路径、夜间可读性、受损遮挡映射、关门时存读及动态雾边。画面待玩家确认，R2 尚未启动。

## T07 重启 R1-D · 四栋评审修订

本轮 #84 沿用四栋专项入口。独立复用门件与风扇姿态，保留深度、投影和供电的逐帧计算。四栋入口使用细分地图坐标，输入记录携带实际坐标精度，旧命令按原有精度还原。近门出兵单独接受夜色，工作灯强化局部受光。两帧在途的试验仍有百车停顿，已恢复原呈现队列。硬件空遮罩场景直接合成两层常量环境光，工厂门灯改由材质反射及实物发光层表现。

四栋循环保留每帧绘制、呈现、各楼合成与上传用时。设置 `WI_VERIFY_SITES=1` 另查三档活动件与串行合成。`WI_MASK_PASS=1` 可对照原环境光路径。普通夜战保留第 114–118 帧明细。`WI_CONVOY_TRACE=1` 用于独立的两段连续百车诊断，另行运行整个普通回归。既有全分辨率、画面与游戏回归继续执行。实测结论和母版留在本机。

## T07 重启 R1-C · 三栋专项接入

[重启分期](t07-restart-roadmap.md) · [#84](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/84)

新增独立评审入口 `--r1c-sites`。沿用建造厂的材质、光照、遮挡与游戏时钟，增加 Generator T69 转子、Barracks T65 双门以及 War Factory T34 门板和风扇。只选正向完好样件，其他方向、损伤、废墟和摆放预览保留原有路径。游戏窗口左上角 Y、G、B、W 为各栋当帧绘制数量。旧 `--r1c-hybrid` 仍用于建造厂对照。

专项复查用 `--r1c-sites-gpu` 和 `--r1c-sites-software`。同一游戏中核对两类工厂的排队、停资、断电、堵口、付清后放行和方向回退。`WI_SITES_FILM=1` 用于单独采集画面。公开检查覆盖通道选择与原有玩法，真实样件需本机单独验证。私人转换输入、样件和实测记录不随仓库发布。

## #83 合并后的分期更正与建造厂评审

[玩家确认的分期表](t07-restart-roadmap.md) 将建造厂 T69 与 T71 实验划入 R1-B。原 R1-C 命令仍可复现建造厂。发电厂、兵营和车厂另作 R1-C 专项。普通入口沿用原有运行库。

R1-D 覆盖实机画质、连续录像、性能和包体。先对建造厂按连续几何范围复用静止部件和独立风扇的结果，每帧更新光照与遮挡。实测分开记录投影、光栅化、局部受光和纹理更新。串行对照覆盖复用区间边界、切换太阳投影和第 455–457 刻。可用环境变量 `WI_YARD_FILM=1` 单独运行 `--r1c-gpu` 采集双厂两段连续画面，录像轮不计性能。样件和原始画面仅在本机留存。

## 2026-12-27 · #83 的 R0 至 R1-C 交接

[重启路线](t07-restart-roadmap.md) · [R1-C 实测](t07-r1c-acceptance.md) · [残课题和关闭条件](t07-r1c-residuals.md) · [PR #83](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/83)

混合光照样板限定在正向完好建造厂。无 Blender 的双厂复测中，100%、150%、300% 三档各三轮的 P95 与 P99 达标。四厂错峰、300% 孤立慢帧、后台高负荷和冷入镜仍有压力。继续复核第二段焊缝遮挡、镜头与雾边、母版遮挡表过期。此次补齐各阶段公开文档，私人资源、原始截图与实测附件留在本机。

## 2026-12-27 · R1-C 建造厂复核

混合光照入口按整包校验值区分两版建造厂，仍限完好态和正向。动态表面分区计算，保留原三角面顺序，雾边缩小时同步减弱镜头光晕。增加串行与复用后的逐像素对照、两段焊接受光、视野边界、三种地表、八种队色和连续缩放检查。游戏模拟、存档与回放格式不变。

[T71 建造厂验收与实测](t07-r1c-acceptance.md) · [残课题](t07-r1c-residuals.md)　394279de，正向 Normal 建造厂。三档共 45 个串行对照一致，缺资熄弧与雾边隔离通过。主程序仍用云端构建，私人素材仅装入本地独立包。无 Blender 的三轮复测中，双厂三档 P95 为 7.68、9.85、15.99 毫秒。后台高负载超时、四厂错峰、300% 单帧峰值、冷入镜和遮挡表更新继续跟踪。未合入 main。

## 2026-12-27 · R1-C 回路边缘与建造厂投影

在混合光照评审入口，硬件逐纹素应用灯光回路并在线性空间过滤。建造厂的日照接收面由 16×16 细化到 32×32，活动件补充面投影。保留原模式，增加三档缺资与不写焊光、逐回路和早晚光向的同场景对照。累计玩法与母版不变。

[第二轮实测](t07-r1c-lighting.md) · [残课题](t07-r1c-residuals.md)　G16 在 T69 三档无写入对照中归零。300% 帧耗仍超标。同期综合页更新为 T70、T68、T65、T34。已核查新版输入，未替换本轮运行素材。

## 2026-12-27 · T07 重启 R1-C 混合光照

建造厂评审以混合光照为主。新增 `--r1c-hybrid`，独立评审包可用程序旁的 `r1c-hybrid.flag` 指定无参数入口。焊接受光按实测位置在像素之间分配，第一段在两个测点间过渡，第二段单独取样。保留 R1-B 两条对照和普通游戏入口。加入小数位移、跨像素及停焊边界检查。云端不含私人素材。

[R0 至 R1-C 残课题总表](t07-r1c-residuals.md) · [R1-C 混合光照实测](t07-r1c-hybrid.md)　玩家已选混合光照。范围限 T69 正向完好建造厂，未冻结母版和通用导出规则。百车夜战的呈现等待、错峰多厂与双厂高倍合成分开追踪。

## 2026-12-27 · T07 重启 R1-B 建造厂沙盒对照

新增独立的 `--r1b-realtime` 和 `--r1b-hybrid` 入口，仅在正向完好的建造厂上读取锁定的 T69 主包。工作机构跟随游戏工序，三台风扇和排气独立运行，焊接取实测轨道。缺包或错版停止评审。窗口显示版本，战场标明模式和当帧绘制数。保留普通游戏、旧对照、存档和回放。云端只检验无素材路径，含素材的实机测试另做记录。

[R1-B 本机实测与边界](t07-r1b-sandbox.md)　首轮发现 300% 下重复更新整个材质图，第二版按活动范围更新并减轻焊点亮斑。第三版缩小斜向三角形的扫描范围，并修正局部雾边的测试视野。实测记录与公开说明分开保存。最终程序 `fdc9abc5`，混合光照 100% 与 150% 的三轮帧耗达标，300% 未达标。实时 150% 有一轮慢帧。原场景、建筑、地表和 T55 共 836 张图与各自基准一致。

## 2026-12-27 · T07 重启 R1-A 建造厂自动转换

[转换与读回报告](t07-r1a-converter.md)　以 R0 第二次基准锁定的 T69 正向完好建造厂生成三档主包和单独的参考包。静态材质、活动件、施工和风扇时钟分开保存。关灯基底只作校准。核对 96 个实测焊接时刻，每刻只保留一个发射源。两次转换的包内容逐字节相同。

正午与夜间三姿态、三档共 18 组，最近邻反例丢失 10 组焊芯，面积平均保留全部 18 组。焊芯通道总量最大相对误差 0.0258%。8 项合成测试、8 项实包反例及原版运行库加载复核通过。未切换正式游戏素材。后续 R1-B 验证实际读取、显示、状态切换与性能。

## 2026-12-27 · T07-R0 四建筑基准更新

[第二次基准、回退清单与性能表](t07-r0-refresh.md)　锁定 T69、T67、T64、T33。核验 2,678 份文件，解码 768 张预览与 148 份线性 EXR。两厂四时段风扇检查保留井内运动，指定外板无扫影。三份解压游戏均已验证默认启动、素材和菜单。对照页配对 677 组，另有 63 张地表专项图。游戏核心、正式素材、存档和回放格式保持原样。

三轮硬件复测记录了地表首次出图约 2.6 秒、四厂错峰首轮 P99 25.99 ms，以及 1440×900 百车夜战第 116 帧稳定复现的呈现等待。下一步由 R1 用建造厂 0° 完好态验证新输入，保留旧路径作对照。本轮没有导入四栋或合并分支。

## 2026-12-26 · T07-R1 临时地表材质

草地、雪地与沙漠共用原有地图和视野。用地形起伏生成法线和局部遮蔽，按地表区分粗糙度与水面覆盖。硬件渲染共用建筑的太阳方向和材质光照函数，软件渲染保留基础纹理和环境色。F10 切换地表。自由模式下 Shift+F10 开关跟随鼠标的地表检查灯，Ctrl+F10 依次查看底色、法线、粗糙度、环境遮蔽、正常光照。检查通道建议固定正午查看。增加同场景地形测试与地图编辑回归。保留原地图、经济、存档和回放协议。

[地表实机复查](t07-r1-terrain.md)　复查 222 张地形截图。修正重复水面反光和双排道路之间的露底，首次生成地形有停顿。保留建筑光照试验和原来的地图规则。

## 2026-12-26 · T07-R1 建造厂光照小样

增加独立启动的建造厂完好态 0° 实时与混合光照对照。两路共用素材、相机、供电、生产进度和游戏时钟。混合路径用灯组的局部受光数据替代同一盏灯对本楼的点光计算。独立光晕受可见范围限制，入口冷灯只作用于建筑。新增合成回归和可选的本机实机对照。默认启动保持原渲染路径，未更改存档、回放、经济、寻路或建筑占地。小样资料留在本机，视觉方案尚未定稿。

[本机评审记录](t07-r1-study.md)　#83 云端三项检查通过。补边校准后，三轮硬件和一轮软件共复核 744 张实机画面。双厂 18 组硬件测试中 6 组达到两项帧时门槛。混合模式 300% 三轮均合格。低倍率、首次出图、常亮灯台面受光和单档体积继续优化。未合入 main，未冻结交稿标准。

## 2026-12-26 · T07-R0 基准已建立

[实机基准、资产盘点和交稿范围](t07-r0-baseline.md)已记录。分别运行 a697134 历史包和 4ed2b4f 主线 T01 包，封存四栋待用母版。538 组同场景对照显示夜间发电机转子和建造厂屋顶明显变暗。三轮硬件测试均在 1440×900 百车第 116 帧出现提交停顿，四厂错峰 P95 为 21.79–26.74 ms。保留 21 项效果清单并标注缺证项。旧母版路径按历史依赖处理，无需恢复。未安装新素材，未变更玩法或光照架构，R1 样件尚未启动。

## 2026-12-26 · T07 重启方案评审稿

新增[重启路线图与交稿审查规范](t07-restart-roadmap.md)。建议先对照 T06 已验收效果，复核回滚后的四栋母版，用建造厂单向样件验证混合光照，再按完整战场评审。文中 R0–R6、性能门槛与视觉权重均为提案。本次只归档方案，现行游戏规则和素材接口保持不变。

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

## 2026-12-23 · main [a697134](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/a697134bc7bb8aae9b3a7461b750a40af31d1d86) 与历次 PR 复核

**当前主线已合入 [#70](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/70) 和 [#71](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/71)。** [最新主线检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51191777997)全部通过，覆盖规则与内存安全、车队对照及 Windows 构建。Windows 沙盒、对战、窗口测试通过 3/3。本节记录主线结果，下方各次试玩包、性能测量和已知问题按当时的版本保留。

### 本轮变更与实测

- [#70](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/70) 合并为 [5306ac2](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/5306ac251ee16034749d74ab7e848f0b81319bc1)，已包含 Atlas 调度、读档提示、回放规则版本与建造厂渲染优化。[#71](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/71) 的[最终差异](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/compare/5306ac2...a697134)只涉及 [GlacierPass.map](../maps/GlacierPass.map)、[对战回归](../tests/match_test.cpp)和开发日志。建造厂夜间反射范围收窄属于 #70，#71 补充了 300% 缩放实测。
- 核对地图前 64 行，四角镜像开放 24 格，侧山口最窄处从 2 格变为 4 格，较宽处从 3 格变为 5 格。中央山口仍为 6 格，后续地图数据未变。新增检查覆盖两侧各 6 条横截面，每处至少 4 格可通行。
- 已有本机离线包 `WI-Fixes-91e455335e.zip` 对应 #70，仍含旧山口。复测 #71 应使用当前主线的地图，不能用旧包的地图代替。

| 同一测试条件 | [#70 合并后](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51186518513) | [#71 合并后](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51191777997) |
| --- | ---: | ---: |
| Glacier Pass 固定 36 单位整队到达 | 1,539 刻 | 1,072 刻（缩短 30.3%） |
| 同组单车最长连续等待 | 249 刻 | 226 刻 |
| Glacier Pass 困难对普通，种子 2 | 348 刻 | 204 刻 |
| Delta Reach 西侧死角 17 单位到达 / 最长等待 | 466 / 81 刻 | 466 / 81 刻 |
| 41 局对战中最长连续等待 | 366 刻（29.28 秒） | 343 刻（27.44 秒） |
| 24 局跨难度对战中较高难度获胜 | 23 局 | 24 局 |

两版均跑完 24 局跨难度、3 局历史回归和 14 局扩展对战，所有实战等待都低于 500 刻（40 秒）。当前最高值出现在 Glacier Pass 四人困难种子 4，第 13,316 刻，单位 299 位于 (21, 25)，目标 (16, 22)。胜负统计只覆盖固定对局，不能据此认定四人平衡已通过。

<details>
<summary>Glacier Pass 全困难对战逐局对照（每刻 80 毫秒）</summary>

数值为各局单个单位最长连续等待，左为 #70，右为 #71。16 局中 8 局缩短，4 局相同，4 局变长。新旧地图的接战进程可能不同。下方 #71 原始记录的 32 局和 16 局统计来自另行测试，按超时数量统计，不与本表相加。

| 种子 | 双人（刻） | 四人（刻） |
| ---: | ---: | ---: |
| 1 | 133 → 196 | 360 → 260 |
| 2 | 219 → 219 | 284 → 193 |
| 3 | 171 → 171 | 307 → 221 |
| 4 | 210 → 210 | 295 → 343 |
| 5 | 216 → 216 | 311 → 299 |
| 6 | 240 → 238 | 226 → 231 |
| 7 | 150 → 283 | 366 → 201 |
| 8 | 221 → 183 | 250 → 236 |

</details>

### 已验证与待跟进

- **已验证**　[Windows 回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51191777997/job/158112405485)通过兵营出兵、暂停退款、主档与备份提示、旧回放终局与跳转校验、错误版本拒绝。建造厂 288 帧合成画面与完整重绘一致。真实素材的分辨率、渲染方式与耗时见对应版本记录。
- **路口拥堵**　优先复测双人种子 7（150 → 283 刻）及四人种子 4（295 → 343 刻），区分矿车、军队和新兵汇流。35 组混编会车全部到达，最慢仍为 2,586 刻。72 单位对穿单格通道时单车最长等待 1,303 刻（104.24 秒），这项极限压力测试单独跟踪。
- **车队效率**　[对照测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51191777997/job/158112405875)固定 84 组、随机 60 组共 4,848 个单位全部到达，未观察到重叠。相对单车耗时仍有 `open-12-0`、`plug-2-0`、`random-9`、`random-19`、`random-45` 五组落后于 OpenD2K Modern。
- **其他复测**　300% 缩放四厂夜间施工的单线程开销仍高，需与同档硬件加速分开记录。旧版回放已通过短样本，跨版本长局及四人轮换出生点与难度仍需验证。旧版实测、编译警告和限制见 #70 记录。

<details>
<summary>历史 PR 索引 · 已逐项核对 #1 至 #71</summary>

GitHub 记录 69 项已合并，69 个对应提交均能从当前主线追溯。表按编号分组。早期 #2 至 #32 先合入前一阶段分支，再经 #1 进入主线。[#56](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/56) 的素材校验提交随 [#58](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/58) 进入主线。[#62](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/62) 在 [#66](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/66) 之后合并。

| 阶段 | 已合并 PR | 当时交付的主要内容 |
| --- | --- | --- |
| T02 | [#1](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/1) [#2](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/2) [#3](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/3) | 原生视口、SDL3 画面与固定步时钟，接入选择、编队和视野。 |
| T03 寻路基础 | [#4](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/4) [#5](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/5) [#6](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/6) [#7](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/7) [#8](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/8) [#9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/9) | 八向寻路、动态阻挡、分步规划、局部改令、行进存读档与步兵动作。 |
| T03 大编队 | [#10](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/10) [#11](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/11) [#12](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/12) [#13](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/13) [#14](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/14) [#15](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/15) [#16](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/16) [#17](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/17) | 从窄门会车扩展至 500 单位，处理停车位、分队起步和路线交接。 |
| T03 通行 | [#18](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/18) [#19](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/19) [#20](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/20) [#21](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/21) [#22](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/22) [#23](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/23) [#24](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/24) [#25](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/25) [#26](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/26) | 停车区让行、双向轮流通过、动态封路、等待公平性和反复起停。 |
| T03 操作与验收 | [#27](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/27) [#28](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/28) [#29](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/29) [#30](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/30) [#31](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/31) [#32](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/32) | 镜头跟随、十组编队、集合点、确定性回放及 OpenD2K Modern 对照。 |
| T04 至 T06 | [#33](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/33) [#34](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/34) [#35](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/35) | 矿车交付、建造训练、任务与电脑对手、铜河渡口、设置及整局存读档。 |
| T06.5 | [#37](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/37) [#38](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/38) [#39](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/39) [#40](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/40) [#41](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/41) [#42](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/42) | 规则对照、64×64 沙盒、遭遇战、电脑、调试工具与离线素材打包。 |
| T06.6 | [#43](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/43) [#44](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/44) | 接入 .map 地形、桥梁、编辑工具、小地图平滑移动和缩放下限。 |
| T06.7 地表与光照 | [#45](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/45) [#46](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/46) [#47](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/47) [#48](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/48) | 临时草地、雪地和沙漠，昼夜、建筑灯光、烟雾、光晕及血条设置。 |
| T06.7 建筑与对战 | [#49](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/49) [#50](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/50) [#51](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/51) [#52](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/52) [#53](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/53) | 四方混战、三座建筑定型、52° 精灵、动画原速和建筑音效。 |
| T06.8 规则整理 | [#54](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/54) [#55](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/55) [#56](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/56) [#57](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/57) [#58](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/58) [#59](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/59) | 故事任务移出对局，精简科技和单位，整合建造、训练暂停退款及整局回归。 |
| 遭遇战与电脑 | [#60](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/60) [#61](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/61) [#62](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/62) | 建造厂 T48、大厅与三张正式地图、电脑恢复生产和集结调整。 |
| 出兵、操作和录像 | [#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64) [#65](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/65) [#66](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/66) [#67](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/67) | 兵营堵门与结算、情境命令、战后查看、回放库与时间轴、66 条规则对照。 |
| 当前修复 | [#68](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/68) [#69](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/69) [#70](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/70) [#71](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/71) | 山口与基地路口调度、视野与施工绘制、快捷读档、跨版本回放和侧山口加宽。 |

另两项未合并。[#36](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/36) 的 T06.4A 地形实验已关闭。[#63](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/63) 仍是仅供诊断的兵营草稿，正式修复由 [#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64) 交付。

</details>

## 2026-12-23 · GLACIER PASS 山口加宽、建造厂 1024 档测速

- **GLACIER PASS 山口**：四个角的侧山口从 2～3 格加宽到 4～5 格，四角对称。查堵车现场发现，侧山口后面有一大片矿，矿车整局在山口里来回，军队出击、撤回和集结点的新兵也走这里，两格宽的口子两头一顶就堵住。中间 6 格宽的大山口几乎不堵。同一批 32 局电脑对战（困难/普通/简单交叉，种子 5～12），修改前后：

  | 等待时间 | 修改前 | 修改后 |
  | --- | --- | --- |
  | 超过 10 秒的单位 | 1563 | 821 |
  | 超过 20 秒 | 65 | 10 |
  | 超过 50 秒 | 1 | 0 |
  | 其中卡在侧山口（超过 10 秒） | 851 | 247 |

  另试过把集结点挪到更空旷的地方，反而更堵，已放弃。
- **建造厂 1024 档**：300% 缩放实测（本机真实素材，云端软件渲染，单线程）：4 座施工夜间每次画面变化约 170 毫秒，整帧重算 262 毫秒；白天 4 座约 87 毫秒。夜间重算范围收窄（反光横竖各扩 8 块）已随 #70 进入 main，本次不再重复修改。剩下的耗时主要是逐像素着色和反光取样。
- **复测**：#70 合入后的 main 上重跑 16 局，侧山口加宽前后：超过 10 秒的等待 814 → 409，超过 20 秒 45 → 4，超过 50 秒 1 → 0。
- **测试**：对局测试新增 GLACIER PASS 侧山口宽度检查。
- **验证**：Release 构建与三项测试通过。

## 2026-12-23 · 五项修复与离线包复测 [已合并 PR #70](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/70)

分支 `codex/skirmish-replay-render-fixes`，提交 [91e4553](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/91e455335e1337f711f4ff99282f98de18064448)。该版本在 `8707cdd` 上完成复测，随后合入 [main 5306ac2](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/5306ac251ee16034749d74ab7e848f0b81319bc1)。公开分支只包含代码和测试。沿用 T03 Atlas、原地图、单位速度、存档格式和原碰撞预约。游戏只在 GitHub Actions 编译。

### 改动

- 在 T03 Atlas 内判断混合速度编队是否必须经过单格瓶颈，减少反复换向。等速队列仍按等待时间争取通行。久等单位可向友军队列借侧方空位，保留原命令、地形限制、碰撞和预约检查。
- 遭遇战和 Sandbox 的菜单、F9、Shift+F9 分别显示空槽、文件损坏、版本不兼容。读取失败时保留当前对局。
- 建造厂在全白天且警示灯关闭时跳过夜间素材解码。按横向和纵向各自的反射范围更新夜间画面，保留断电、焊接、门灯、队色和遮罩逻辑。
- 新录像用 WI-REPLAY-2 记录模拟规则版本。WI-REPLAY-1 打开时先分段试演，按视野、队列、电脑决策的历史版本逐一核对。只有执行全部输入并重现完整终局才能进入播放。支持取消和回退跳转，保留损坏、未知版本和不一致终局的拒绝路径。常规存档格式不变。

### 复现与口径

[对照运行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51136603104) 使用主线 8707cdd 的游戏代码，只增加测量。Glacier Pass 四人全困难，默认出生点、种子 1，在第 24,794 刻记录到坐标 (16, 22) 连续等待 2,044 刻。每刻 80 毫秒。调度会改变后续战局，比较的是每局峰值。另用固定命令检查实际到达、碰撞与中途存读档一致性。

### 云端验证

[修复版 Windows、规则与车队检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51143789309) 全部通过，Windows 测试 3/3。完整对战共 41 局，包含 24 局跨难度、3 局历史回归和 14 局扩展赛。扩展赛与历史回归合计覆盖 Glacier Pass 种子 1–8 的双人及四人全困难对战。

| 场景 | 对照 | 修复版 |
| --- | --- | --- |
| Glacier Pass 四人困难种子 1，连续等待峰值 | 2,044 刻，163.52 秒 | 360 刻，28.80 秒 |
| Glacier Pass 四人困难种子 7，连续等待峰值 | 399 刻，31.92 秒 | 366 刻，29.28 秒 |
| Glacier Pass 困难对普通种子 2 | 348 刻 | 348 刻 |
| Delta Reach 双人困难种子 2 | 154 刻 | 154 刻 |
| 35 组会车最慢整队耗时 | 2,804 刻 | 2,586 刻 |

- 41 局均结束，最长单次等待 366 刻，低于 500 刻。跨难度 24 局中高难度获胜 23 局。
- 固定命令的 Glacier Pass 36 单位和 Delta Reach 17 单位分别在 1,539、466 刻完成，最长等待分别为 249、81 刻。中途读档后演算一致。
- 35 组会车全部到达。84 个固定及 60 个随机对照场景全部完成，4,848 个单位全部到达，未观察到重叠。等速固定和随机组的最长停顿维持在 24 和 12 个对照节拍。
- F9、Shift+F9、主档与备份的错误提示及当前对局保护通过。旧录像试演、回退、错误终局拒绝、未知版本拒绝与新版保存回放通过。
- 建造厂在两档缩放、三档光照的 288 帧合成测试中与整帧重绘逐像素一致。

### Construction Yard 本机实测

使用解压版的 `--review-software` 与 `--review-gpu` 各跑 3 轮，每轮交替启用对照路径和修复路径。绘制同一组 4 座不同队色的施工中建造厂，包含焊接和停工姿势。每档每条路径白天 144 帧、夜间 72 帧。两条路径各测 2,592 帧，抽样 432 对画面全部逐像素一致。

表中为同一个程序两条路径各自的三轮平均毫秒数。对照保留旧版昼夜混合和反射更新范围。计时从四厂绘制开始，到 SDL 提交绘制命令为止，排除截图、读回和其余场景。不能直接与旧日志的整帧时间或其他显卡比较。最后一列列出单轮修复路径减对照路径的最小、最大差值。

| 渲染 | 缩放 | 时段 | 对照 ms | 修复 ms | 耗时变化 | 单轮差值 ms |
| --- | --- | --- | --- | --- | --- | --- |
| Direct3D 11 | 100% | 白天 | 5.518 | 3.323 | -39.8% | -2.389 至 -2.068 |
| Direct3D 11 | 100% | 夜间 | 8.690 | 8.739 | +0.6% | -0.071 至 0.175 |
| Direct3D 11 | 200% | 白天 | 3.855 | 2.290 | -40.6% | -1.602 至 -1.526 |
| Direct3D 11 | 200% | 夜间 | 7.196 | 7.338 | +2.0% | -0.080 至 0.381 |
| 软件 | 100% | 白天 | 5.320 | 3.163 | -40.5% | -2.272 至 -2.069 |
| 软件 | 100% | 夜间 | 8.855 | 8.503 | -4.0% | -0.873 至 0.012 |
| 软件 | 200% | 白天 | 4.859 | 3.212 | -33.9% | -1.703 至 -1.592 |
| 软件 | 200% | 夜间 | 8.860 | 8.695 | -1.9% | -0.318 至 0.029 |

白天的四组配对均稳定改善。夜间变化方向不一致，Direct3D 11 的 200% 夜间三轮平均增加约 0.14 毫秒，保留为后续性能观察项。不同缩放会切换素材分辨率和并行策略，应在同一缩放内比较。

作为独立整帧参考，首轮 1440×900 夜间 500 辆车的 120 帧测试，软件渲染的中位数和 P95 分别为 16.184 和 17.546 毫秒，Direct3D 11 分别为 3.779 和 5.511 毫秒。这是画面绘制及呈现时间，未计入模拟步进。

### 离线包与历史录像

- Windows x64 程序来自本轮 GitHub Actions。校验下载文件摘要后在本机组装完整离线包 `WI-Fixes-91e455335e.zip`，重新解压，逐项核对 2,005 份素材及 9 份云端文件。压缩包共 754,379,809 字节，SHA-256 为 `79737B1C76EA68E185E7269B8D068EF9CEA94852BD45A092376138B5205210B2`。
- 解压版 `--smoke` 和 `--check-library` 均通过。资源检查覆盖 19 类、16 个高清包、151 个音效名，缺失、拒绝、解码失败均为零。Generator、Construction Yard 与 Barracks 均已加载。
- 旧版云端程序 `ee47605446`（#66）、`6e717a5902`（#62 合并）、`4dcb923a08`（#68）、`8707cddd2f`（#69 合并）各自生成一段 500 刻、11 条输入的 Sandbox 录像，以及一段从第 170 刻存档起步的四人 Glacier Pass 录像，长度 260 刻、3 条输入。
- 新版 `--verify-replay` 对每份录像跳到结束前一刻，再回到约三分之一处，重演至结束。8/8 终局一致，文件摘要全部不变。前三个版本的两组短样本内容相同，实际覆盖 4 份不同录像。另以含暂停生产的电脑队列区别历史规则，确认较早规则能被选中。全部使用独立测试文件，没有读取玩家自己的存档或录像。

### 残留与复测范围

- 极限会车仍有排队代价。72 个混编单位对穿一格通道时，整队已恢复到原先的 2,586 刻，单车最长等待仍为 1,303 刻（104.24 秒）。40 秒门槛适用于实战对局。进一步改善时应同时观察整队通过时间和个体最长等待。
- 相对单车的通行时间仍有 5 个场景落后于 OpenD2K Modern，分别为 `open-12-0`、`plug-2-0`、`random-9`、`random-19`、`random-45`。固定种子覆盖有限，不能排除其他布局、玩家命令或长局仍出现排队。
- V1 没有构建版本，首次打开需要额外试演。不同规则若在短录像中得到同样的完整终局，选用首个通过的历史规则。未验证的其他版本和超长玩家录像仍需独立复测。
- Windows 编译仍有类型转换警告，新增的诊断测试还有两个变量遮蔽警告及三处 SDL 修饰键转换警告，测试均已运行通过。四人对战平衡独立跟踪，本次长局覆盖通行与结束条件。

## 2026-12-23 · #69 合并时的历史快照与当时的残留课题

截至 `main` [8707cdd](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/8707cddd2f43b589b5cad89018b5a005353524f3)，[#62](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/62)、[#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64) 至 [#69](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/69) 均已合并。[合并后的云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51115054675)中，规则与内存安全检查、车队对照和 Windows 构建全部通过。Windows 的沙盒、对战、窗口测试通过 3/3。

[#63](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/63) 仍是**仅供诊断的草稿**，没有进入主线。兵营的正式修复来自 [#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64)。本次回归确认连续训练 50 人全部出兵，零资金出兵、出售退款、混合编队命令、战后查看和同版本回放均通过。

### 残留课题与复测方法

| 事项 | 已有证据 | 下一步与验收方法 |
| --- | --- | --- |
| 读档提示不一致 | 遭遇战菜单已区分损坏和缺失。[对局内快速读档](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/8707cddd2f43b589b5cad89018b5a005353524f3/src/client/front.cpp#L229-L230)仍会把非版本错误统一显示成空槽。[沙盒菜单](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/8707cddd2f43b589b5cad89018b5a005353524f3/src/client/front.cpp#L115)与[快捷键](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/8707cddd2f43b589b5cad89018b5a005353524f3/src/client/basin_input.cpp#L468-L472)也未分别提示损坏与缺失。 | 对主档、备份分别构造缺失、损坏、旧版本。核对菜单、F9、Shift+F9 的提示，并确认失败后当前对局不变。 |
| Glacier Pass 长局拥堵 | #68 的固定场景持续通过。#69 的额外对战仍报告山口堵车，未提供对应种子和最长等待。Delta Reach 原死角在最新固定对局中未再出现同等长等待。 | 优先补录种子、出生点、难度、堵点坐标、单位命令和前后存档。复现后加入固定回归，同时核对实际到达、碰撞和最长等待。现有对战仍要求单次等待少于 40 秒。 |
| 大编队通过时间 | 35 组会车都能完成，最慢一组比 #68 前慢 8.4%。相对单车耗时仍落后于 Modern 的场景有 `open-12-0`、`plug-2-0`、`random-9`、`random-19`、`random-45`。 | 分别记录整队到达时间和单车最长等待，检查预约、绕行与让位开销。优化后重跑 35 组会车及 144 个对照场景。 |
| 建造厂施工性能 | 四厂待机明显改善，但原实测中 100% 白天施工从 6.3 增至 7.1 毫秒，200% 夜间施工仍需 46 毫秒。 | 用同一存档在 Windows 软件渲染和 Direct3D 11 下复测，分开记录整帧与建造厂重算耗时，覆盖缩放、昼夜过渡、断电和多队色。 |
| 跨版本回放 | #66 的同版本回放已通过。后续电脑决策、通行和开局视野变化都可能改变重演结果。 | 分别用 #66、#68 的旧录像在当前版播放到结尾，检查终局校验、跳转和原局保护，记录不一致的版本组合。 |
| 四人对战平衡 | 已验证电脑之间会交战，三张图各自的默认出生点可见格数相等。跨难度的 24 局测试只比较双人对战。 | 在两张四人图上轮换出生点与难度，比较首笔收入、首次进攻、淘汰顺序和胜率。 |

## 2026-12-23 · 视野、界面、素材检查与建造厂绘制 [#69](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/69)

- **夜间提示**中的 CAPTURED、DEPLOYED、SOLD 文字与外框在光照之后绘制，烟雾、弹道和爆炸仍随夜色变暗。窗口测试的占领提示在白天和夜间都检测到 493 个队色像素。
- **建筑视野**沿偶数边长的方向以两个中间格对称计算，遭遇战初始揭图以 4×4 建造厂正中为圆心。默认席位检查中，Delta Reach 由原来的 569／594 格变为每方 588 格，Glacier Pass 每方 514 格，Ember Basin 每方 588 格。OUTPOSTS 和 YARD START 的道路从建造厂东侧起，OUTPOSTS 处理厂上移一格，两排装卸位均不再被建造厂占用。
- **遭遇战读档菜单**已区分三类错误。当前版本存档损坏时列表显示 `DAMAGED`，读取提示 `SAVE FILE DAMAGED`。文件缺失和版本不兼容分别提示 `NO SAVED GAME THERE` 与 `INCOMPATIBLE SAVE VERSION`。快捷读档的差异见上表。
- **本机素材复核**使用这次主线的 Windows 程序与独立素材副本运行 `--check-library`。2,005 个文件通过校验，三座建筑均加载，16 个高清包可读，151 项声音全部解码，矿车交货 1,000，返回码为 0。分别移开发电站、建造厂或兵营素材，再单独模拟错误的兵营版本标记，四种情况均报告 `ASSET ERROR` 并返回 2。正常游戏仍保留内置替代造型。
- **建造厂绘制**支持局部重算。状态、队色、夜色、尺寸、电力及焊光开关匹配时，复用缓存，只重算吊车、风扇、信标、门灯等变化区域。夜间把反光影响范围计入，再局部上传纹理。Windows 测试结束时先关闭合成素材包，再清理临时文件。

**两组绘制数据的测试条件不同。** 最新主线用合成 CY02 素材对照局部与整帧重算，192 帧像素全部一致，平均耗时分别为 7.4 和 11.4 毫秒。下表来自 [原实测记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/22c4592a3202d8f0cb9317044b9f6cf01728e7fd)与 #69 随附日志，使用真实素材、1440×900、单线程软件渲染，计量每次画面变化的绘制耗时。

| 场景 | 修改前 | 修改后 |
| --- | --- | --- |
| 4 座待机（只有风扇在转），100% | 8.6 毫秒 | 2.0 毫秒 |
| 4 座施工，100% 白天 / 夜间 | 6.3 / 14.4 毫秒 | 7.1 / 11.2 毫秒 |
| 4 座施工，200% 白天 / 夜间 | 39 / 60 毫秒 | 25 / 46 毫秒 |

原实测逐帧核对 840 帧，局部与整帧像素一致。100% 缩放使用 256 像素图，四厂施工场景未观察到白色噪点。施工时吊车每秒换 30 次姿势，运动范围较大，局部重算能省下的工作有限。Windows 在 512 像素及以上可并行计算，实际收益待复测。

#69 随附日志另记载 Delta Reach 36 局、Glacier Pass 和 Ember Basin 各 4 局均分出胜负。这组 44 局与主线自动检查中的 24 局跨难度对战分开统计。能分出胜负的对局中仍可能出现长时间拥堵。

## 2026-12-23 · Glacier Pass 山口和 Delta Reach 基地通行修复 [#68](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/68)

- [分支验证](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51109066508)对应 `4dcb923`，已合并为 `4413fca`。沿用 T03 八方向寻路，未修改地图、移动速度、电脑命令或存档格式。原先编队容易沿同一条拥堵路线继续排队，其他车流也可能在途中反复穿过等待单位的下一格。
- Atlas 会在持续堵塞时提高拥挤位置的通行成本，考虑其他队伍已预约的位置。久等单位争取下一格时，后到车辆须为它留空。友军可以依次让位，原路仍忙时可以先移到有出口的侧边空地。原指令保留，继续按原有地形和碰撞规则移动。
- [修复前基线](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51098898980)、[#68 合并后](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51110884507)与[#69 合并后](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51115054675)使用相同的地图、难度和种子。表中记录每局单个单位的最长一次等待，每个模拟周期为 80 毫秒。对局进程和出现峰值的单位可能随版本变化。

| 地图 | 难度 | 种子 | 修复前 | #68 合并后 | #69 合并后 |
| --- | --- | --- | --- | --- | --- |
| Delta Reach | 困难对困难 | 2 | 92.00 秒 | 10.88 秒 | 12.32 秒 |
| Glacier Pass | 困难对困难 | 1 | 55.84 秒 | 10.64 秒 | 10.64 秒 |
| Glacier Pass | 困难对普通 | 2 | 58.56 秒 | 27.84 秒 | 27.84 秒 |
| Glacier Pass | 困难对困难 | 7 | 14.32 秒 | 12.00 秒 | 12.00 秒 |

- #69 在正式地图上复跑 #68 的固定通行测试。Glacier Pass 两队共 36 个单位全部到达，单个单位最长等待 19.92 秒。Delta Reach 的 17 个单位全部离开基地死角并到达目标附近，最长等待 6.48 秒。两处都验证了排队中途存读档后连续 60 个周期的状态一致性。
- 24 局跨难度对战全部结束，较高难度胜 23 局。固定的 3 局困难对战和这 24 局均要求最长等待少于 500 个周期（40 秒）。84 个固定车队场景、60 个随机场景和 35 组会车通过。**待优化**的项目是大规模会车时的整队通行时间，35 组里最慢一组从 2,586 增至 2,804 个周期，增加 8.4%。
- #68 的本机完整试玩包为 `WI-Traffic-4dcb923a08.zip`，未包含后续 #69 的改动。2,005 个素材文件解压校验通过。压缩包 SHA-256 为 `1DA3BC214B06BEC4B20E42E8795438AC7026A178A724E5A8DEF8B693C7DE4A69`。

## 2026-12-23 · 规则对照更新到 66 条 [#67](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/67)

合并提交 `2039129` 只更新[规则对照](rules.md)和开发日志。新增五项的取舍仍待决定。其中 4×4 建造厂的视野和预设道路对齐已在 #69 处理。

- “本项目现在”一栏按当前代码更新：处理厂分配（交货前确认开得到，堵塞时换厂）、战争迷雾（盟友共享视野）、胜负条件（按队伍判定）、电脑玩家进攻（集结点、屡败不撤、兵力上限）。
- 新增 5 条，四款都核对了源码：建起和拆除动画、建造厂占地、基地车展开与收回、同盟、生产进度显示。代码依据表同步补上出处。
- [规则取舍表](https://claude.ai/artifact/R8ANbx67qzm4pUkaciD5VW)同步：已有 61 条按文档更新各列，“你的决定”一栏未动；新增 5 条，决定一栏为待定。

## 2026-12-23 · main 6e717a5 离线包与回归检查

- 本机与 GitHub 的 `main` 已同步至 [6e717a5](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/6e717a5902deee8ec2c77188383f018b2b9709aa)。本次离线包包含兵营、操作界面、回放库和电脑生产与进攻调整。Windows 程序取自该提交的[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51086756645)，素材在本机打包。
- 云端三项检查全部通过。Windows 构建通过了沙盒、对战和窗口测试。电脑恢复了两项暂停的生产任务。24 局跨难度对战全部结束，较高难度获胜 23 局，单个单位最长等待 57 秒。
- 寻路对照中，本项目完成 84/84 个固定场景和 60/60 个随机场景，OpenD2K Modern 分别完成 65/84 和 60/60。按车队相对单车的耗时比较，本项目仍有 5 个场景落后。实战中还需复查 Glacier Pass 的狭窄山口和 Delta Reach 的基地死角。
- 从 ZIP 解压到空目录，逐项核对 9 个云端文件和 2,005 个素材文件，另附 1 份校验清单。三座定稿建筑均加载成功，16 个高清包可读，151 项声音全部解码。资源检查未发现缺件、拒载或绘制失败，矿车交矿测试到账 1,000。
- 解压后的程序通过界面、存读档、回放和 Direct3D 11 检查。夜间 3840×2160、500 辆车、关闭垂直同步时，120 帧的绘制与提交耗时中位数为 3.81 毫秒，P95 为 5.51 毫秒。计时不含模拟更新。
- 完整离线包保存在本机 `WI-main-6e717a5902.zip`，共 754,351,515 字节。解压后运行 `wi_front.exe`。压缩包 SHA-256 为 `6817514EC7C65CECF40B407D2776DA8FB3C240CDFF8D2738366A22D3DDDA33FC`。

## 2026-12-22 · 电脑恢复生产、进攻集结与僵局处理 [#62](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/62)

- **电脑会在下一次决策时恢复建造厂或工厂中被暂停的任务**。测试直接暂停电脑的生产任务。正常遭遇战中，玩家不能按 F2 接管电脑。
- **暂停中的单位可以继续**：矿车暂停后处理厂被毁，以前左键会提示缺少处理厂而无法继续。现在左键先恢复暂停，和没暂停时的表现一致。
- **集结点不再挤进窄口**：电脑进攻前的集结点以前取路程的 55% 处，可能正好落在两块岩石之间的一格缺口里，二十多个单位堵在口外。现在在路程 40% 到 65% 之间挑周围空地最多的位置。
- **集结点上的新兵算作可出击**：工厂源源不断出兵时，开往同一集结点的单位要等全部到齐才会停下，已经到达的也一直显示为“行进中”。电脑因此只派得出 2 到 6 个，困难电脑手握 60 个兵也可能打 100 分钟不分胜负。现在集结点 4 格内的新兵都算可出击。
- **僵局逐步打破**：同级电脑互相击退时，每次进攻失败后，下一次更不容易撤退；失败满 4 次后全军出击，不再留四分之一守家。兵力上限也随存款和对局时长提高，最多多一个进攻编队的人数。
- **代码清理**：`fleet.cpp` 等处的重名变量改名，行为不变。沙盒说明已在 #59 补充旧地图的兼容规则，载入时会跳过已删除的指挥中心和复制器。
- **验证**：Release 构建与三项测试通过，新增检查覆盖电脑恢复被暂停的生产、处理厂被毁后继续暂停的矿车。用新旧两版跑同一批电脑对战（DELTA REACH 36 局，GLACIER PASS 和 EMBER BASIN 各 8 局）：没分出胜负的从 7 局降到 0 局。难度阶梯 24 局全部结束，高难度胜 23 局。
- **#62 当时的拥堵记录**已在 #68 和 #69 复查。GLACIER PASS 的山口当时仍会严重堵车，新旧两版都有单位等待超过 50 秒，个别超过 5 分钟。DELTA REACH 有一局困难对困难里，十几个单位被困在自家建筑和岩壁之间的角落，最长等了 91 秒。这些需要改寻路本身，另外处理。

## 2026-12-22 · 回放库、时间轴与独立观察视角 [#66](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/66)

- 主菜单新增 REPLAYS。遭遇战结束时自动保存，沙盒手动保存。默认按 Shift + F5 保存、F5 回看当前对局。读档后从读档时刻开始记录，录像与存档分开管理。
- 播放时可拖动时间轴、单步、切换 1、2、4、8 倍速度。Shift + 左右键跳转 10 秒，0 回到开头。F2 切换观察方，F4 切换原局视野和全图。退出回放后，原对局保持暂停。
- `.wir` 记录起始状态和操作，播放到结尾时与保存的终局核对。已验证沙盒、四人读档后回放、跳转、观察视角和损坏文件拒载。电脑决策规则随后有改动，跨版本旧录像能否重现相同终局仍待验证。

## 2026-12-22 · 单位命令与战后查看 [#65](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/65)

- 移除主菜单阶段号、战场 TICK 和开发提示行。操作按钮与快捷键共用选择条件。混合编队里，F 只让武装移动单位推进，M 只让矿车恢复采矿，H 只切换可开火单位与炮塔的开火模式。
- 单选 Dominion 可用 D 展开。单选受损建筑才可用 R 维修，出售也要求单选可出售建筑。F1 按当前模式提供帮助。
- 结算后可以只读查看战场，按 F7 查看战报，Esc 回到结算页。单步、1 倍速和 8 倍速下的胜、负、平局均已验证。

## 2026-12-22 · 兵营连续出兵、出口与退款 [#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64)

- 已付清的士兵在资金归零后仍会出门。面板分开显示当前士兵的出门状态和下一单的资金状态。看到 EXIT BLOCKED 时需要腾出门前位置，下一单显示 NO FUNDS 不影响已付款的士兵。
- 未指定兵营时优先选择能生产且出口畅通的兵营。新兵停靠时避开生产出口与矿车卸货位。三张遭遇战地图的出口、集合点和自动选厂测试通过，连续训练 50 人全部出兵。
- 主动出售兵营会退回已付清但尚未生成的士兵费用，已经出门的士兵留在战场。取消未扣款的队尾不退款，撤销生产中的订单只退实付金额。已验证零资金出兵和出售退款。

## 2026-12-22 · 遭遇战大厅和 64×64 富矿战场

- 在 T48 建造厂版本上接入单机遭遇战大厅。各席可选玩家、电脑或关闭，支持独立难度、八种配色、自由混战和四个队号。点击真实地图预览分配起点。颜色和起点冲突时交换。
- Delta Reach、Glacier Pass、Ember Basin 三张地图分别有 694、640、668 格满矿。每方一座建造厂起步。旧遭遇战测试图已撤下，沙盒编辑器保留 TwinFords 示例。默认矿石每 100 秒生长，也可选 200 秒或关闭。
- 阵营归属和配色分开记录。盟友共享视野，不互攻、不占领，经济独立。各台电脑只指挥自己，选择敌对席位侦察，最后存活的队伍获胜。战场继续用现有寻路、建造和采矿系统。
- 新遭遇战存档 MATCH-5 保存全部席位和开局设置，可以读取 MATCH-4 旧对局。重开旧对局使用同人数的新图。详细操作见 [遭遇战说明](skirmish.txt)。
- [大厅与对局云端回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51055542331)覆盖 2、3、4 人配置和三张图的三档难度。24 场跨难度对战全部结束。Glacier Pass 四人混战前 3500 个更新周期中，三台电脑之间记录到 169 发射击。

## 2026-12-22 · ACME Construction Yard T48 Lite

- 重新导入三档 CY02 素材，20 个运行文件与 T47 逐项相同。导入器校验 T48 的分段帧表和 120 条收枪路径。游戏不执行素材包里的脚本，也不读取美术目录。
- 4×4 占地、生产耗时和灯光节奏不变。1× 下取件 5 秒，之后只循环 4 秒的施焊段。完工即停焊，按当前姿势收枪，播放 3 秒回收。先放下建筑、缺钱或断电都不打断回收。连续下单时照常生产，吊臂回位后再取件。
- 缺钱和手动暂停冻结工位并熄灭焊光，复工从原姿势继续。取消未完工订单沿用直接待机。每座建造厂独立记录动画，沿用 BASIN-13 的生产字段，旧存档的默认值对应无回收动作。
- 验证场景包括短工单跳过施焊、跨轮施焊、完工后立即放置和接单、收枪中存读、四队色昼夜光效及临时素材。私有材质与检视页不随代码提交。

## 2026-12-22 · T06.8 中期报告 B1–B5 后续修复

- 以合入 TRAIN 队列操作的 a3ef833 为基线。[修复前云端复现](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51038940779)显示，保有 VTS 的电脑剩 1,500 时没有启动处理厂，单步结算漏开战报，换边及读取旧现场后警报定位串入其他记录。
- B1 失去唯一处理厂时，重建无需另留 400 资金。扩建第二座仍保留原预算。覆盖 1,499、1,500、1,600、1,899、1,900 五档余额以及有无 VTS，检查卖塔、逐步扣款、存读和首次恢复交货。
- B2 单步、正常播放与加速共用胜负触发，观察现场不重复打开战报。比较胜、负、平局的提示音。沙盒仍能继续。B3 每方独立记录遇袭位置和间隔，读取对局时清除上一时间线的记录。
- B4 单挑菜单和开局共用胜利提示，覆盖敌方建造厂和移动总部。B5 随包说明按 151 个音效事件更新，规则对照标注已取消的研究和监控中心相关旧建议。保持存档格式与私人美术不变。

## 2026-12-22 · TRAIN 列表进度条与右键暂停

- **进度条**：正在造的单位按钮从左往右填满，底部有进度线，并显示排队数量（如 X2）。建造中为蓝色，暂停时变灰。
- **右键暂停与取消**：同 OpenD2K。右键第一次暂停所有正在造这种单位的工厂，之后每次右键取消一个：先取消还没付钱的排队，最后取消正在造的并退款。左键点暂停中的单位继续生产，不会多排一个。选中工厂按取消键仍直接撤掉最后一单。
- 工厂面板显示 ON HOLD，兵营动画同时停住。暂停状态会存进存档，存档格式不变。
- **验证**：Release 构建与三项测试通过。新增规则检查覆盖暂停、继续、先撤排队、退款和存档，窗口检查覆盖列表进度、排队数量、右键暂停、右键取消和左键继续。电脑对战 72 局全部分出胜负，没有重叠。

## 2026-12-22 · T06.8 整合与验收修复

- 以 T47 Lite 三座建筑为基础，纳入 #57 的源码和规则，排除测试存档。19 种可用对象共用已有 Atlas 调度。占地保持发电站 2×2、建造厂 4×4、兵营 3×3。
- 每单位矿石兑换 10 资金，余量不足时保留货物。交货前检查连通性，持续堵塞时重选处理厂。断粮电脑可释放在建资金，恢复处理厂和矿车。现代迷雾下，隐藏的敌人不再改变移动命令。
- 30、60、120 帧输入下按相同的模拟时间推进 1、2、4、8 倍速。改键保护固定命令，旧绑定冲突自动迁移。菜单打开帮助与键盘一致地记入回放。HIT 按逐发取整结算，F7 标明总损失。撤单音与实际成功的操作一致，平局不播放失败播报。
- 修复软件渲染下缩放后换图再次写入地形贴图时的崩溃。地形改用流式贴图，锁定变化区域并按实际行距写入。新增三种地表的基地、空图和局部编辑往返回归。画面仅提交视野和边缘一圈地形，保留整图小地图及原高清档位。新建筑本体、遮罩、门灯和警示灯同步渐显。F8 会报告缺失的状态图、动画、建筑与高清包。离线打包按运行所需筛选，保留共用音效，重算两份清单的校验值，不改本地导入源。
- 沙盒 BASIN-13 和遭遇战 MATCH-4 只读新规则存档。显示旧版本提示，首次覆盖前将原主档与备份分别保留到 .previous 文件。.map 沿用。完整的云端检查和含私人美术的本机画面检查分开记录，公开分支不含私人素材。

## 2026-12-22 · 去掉建造进度条和 READY 框，放下的建筑渐变显现；删除指挥中心和复制器

- **进度条和 READY 框**：地图上建造厂下方的进度条、建造厂的通用进度条和右下面板的建造进度条都已删除。建筑建好后地图上不再弹出 READY 框。BUILD 列表里的百分比和 READY / PLACE 文字、完工提示音保留，否则看不出造到哪了。兵营和 VTS 的训练进度不变。
- **BUILD 列表进度条**：正在造的建筑按钮从左往右填满，底部有一条进度线。建造中为蓝色，暂停时变灰，造好变金色。
- **右键暂停**：同 OpenD2K，右键点 BUILD 列表里正在造的建筑，第一次暂停，第二次取消并退还已付款项。右键点其他建筑不起作用。选中建造厂按 X 仍然可用。
- **放置特效**：建筑放下后约 2 秒（25 个更新）从透明渐变到不透明，夜间灯光同步渐亮，夜间遮罩跟随建筑透明度同步渐变。这是临时效果，以后换成类似 OpenD2K 的建起动画时，只需替换客户端绘制，规则层已经有“放下”事件（`placed`，持续 `buildUp` 个更新）可以用。
- **删除指挥中心（COMMAND POST）和复制器（REPLICATOR）**：规则、复制逻辑、复制费用统计、开关、出入口、画面、灯光、声音、小地图颜色和测试都已删除。OUTPOSTS 开局中间不再有复制器。对象从 21 种减为 19 种，SPAWN 从三页变为两页。战报的“复制”一行去掉，改为“击杀 / 损失”和“占领”。
- **本机素材**：游戏不再读取 replicator、research、activator 序列，`CommandCenter`、`Replicator` 图标和 `hd/ccenter.hdp`。这些文件在你电脑上，我没有删除权限，需要你自己删，删后重新生成 `assets/SHA256SUMS`。
- **存档和地图**：存档格式改为 BASIN-13 和 MATCH-4，更早的存档拒绝读取。旧地图里的指挥中心和复制器会被略过。
- **验证**：Release 构建与三项测试通过。新增窗口检查：BUILD 列表进度、右键暂停和右键退款，放下发电机后没有 READY 事件，透明度从 0 开始，25 个更新后为 1。电脑对战 72 局全部分出胜负，没有重叠，结果与上一版相同，包括那辆等了 778 秒的矿车（尚未修复）。

## 2026-12-22 · 删除 Andy、Fox、研发中心与监控中心，建造改用 OpenD2K 方式

- **删除的对象**：特工 Andy（SCOUT）、反派 Fox（MARKSMAN）、研发中心（R&D）和监控中心（SURVEILLANCE），以及它们的规则、画面、声音和测试。对象从 25 种减为 21 种。
- **取消升级**：没有研究和升级，所有步兵和车辆一开始就能生产，只需要对应的兵营或 VTS。建筑之间的前置条件保留：除发电机外都要先有发电机，仓库和矿车要先有处理厂。BUILD、TRAIN、SPAWN、TOOLS 四个标签，TECH 标签已删除。
- **炮塔**：不再需要监控中心，有电就自动开火，缺电时停火。建造条件改为只需发电机。
- **建造方式与 OpenD2K 相同**：
  - 在 BUILD 点建筑，建造厂开始建造并逐步扣款，钱不够时停下。每方同时只造一座。
  - 建好后显示 READY，再点一次进入放置。放置范围沿用旧版：己方建筑三格内，炮塔四格内，炮塔本身不能用来延伸基地。
  - 选中建造厂按 X，第一次暂停，第二次退还已付款项。暂停中再点同一建筑就继续。
  - 只采用 OpenD2K 的建造流程，其他规则沿用旧版：建造速度不随建造厂数量和电力变化，建造厂不需要电，建造厂被毁或被占领时已付款项不退。
  - 建造中不再有工地，没造好的建筑不会挨打。
  - 电脑对手按同样方式建造：造好后自己找位置放下，没有位置时退款。
- **存档和地图**：存档格式改为 BASIN-12 和 MATCH-3，更早的存档一律拒绝读取，不再尝试转换。地图里的单位改为按名称记录（`unit 0 ConstructionYard 3 9`）。旧地图里按编号记录的单位会自动换算，Andy、Fox、研发中心和监控中心被略过。随包的 TwinFords 和 FourRivers 已转换，TwinFords 两边各少了一座监控中心。
- **验证**：Release 构建与三项测试通过。新增的检查包括一次只造一座、暂停和退款、沿用旧版的放置范围、建造速度不受建造厂数量和缺电影响、炮塔脱离监控中心、建造厂被毁不退款、旧存档拒读和旧地图换算。电脑对战 72 局全部分出胜负，没有重叠。其中 TWIN BASINS、双方 HARD、种子 7 的一局里，一辆满载矿车在 VTS 旁和另一辆空矿车互相堵住，等了 778 秒。拿掉任一辆矿车或那座 VTS 就能走开，属于寻路和排队的问题，尚未修复。
- `docs/rules.md` 的“本项目现在”一栏已同步。规则取舍表（Claude Sheets）还没有同步。

## 2026-12-22 · 移除故事任务逻辑，保留菜单入口

- 保留 `PLAY → STORY MISSIONS` 和 `CUSTOM MISSIONS` 两个入口，进入后都只显示“暂无内容”和 BACK，等以后追加。
- 删除山脊哨站四关的任务表、规则和目标、敌军波次、信标、信号键 B、目标面板、任务结算的“下一关”，以及只供任务脚本调用的电脑整队进攻接口。对局模式只剩沙盒和遭遇战。遭遇战里的沙盒工具不再需要区分任务模式。
- 存档改为 MATCH-2，不再保存任务进度。旧的 MATCH-1 遭遇战存档仍可读取；故事任务的存档会被拒绝读取。
- 删除 `docs/missions.txt`，离线打包和 Windows 构建不再附带它。故事任务的测试换成两个入口的菜单检查，并新增旧存档读取检查。
- 本机 `assets` 里从旧版复制来的 `levels`（46 个 `.ld` 关卡）和 `sequences/cutscenebitmaps`（过场图）游戏本来就没有读取。它们只在本机，仓库里没有，这次没有改动。

## 2026-12-22 · 建筑音效按旧版逐座接入

- 每座建筑的选中、受损、摧毁、开始维修和停止维修，改用旧版声音表里各自的名字，例如 `RadarSelect`、`GalaxiteWarehouseDamaged`、`MachineGunTowerDestroyed`。指挥中心沿用研发中心的声音，与旧版相同。旧版这几类声音共用 5 个录音文件，所以默认素材下大多数情况听起来不变。以后替换某一座建筑的声音时，只会影响这一座。
- 按旧版改正 4 处：城墙被毁由车辆爆炸声改为建筑摧毁声；选中城墙和复制器不再出声；城墙和复制器受损不出声；复制器被毁不出声。旧版的复制器只有开、关和复制完成三种声音。
- 人力中心取消训练时改用 `HumanResourceCenterAbortRecruiting`。录音与原来相同。
- 炮塔的开火声原本就已接入。旧版 `MachineGunTowerAttack` 和 `RocketTowerAttack` 没有对应的录音，游戏中也从未播放，因此不接。
- 窗口测试新增建筑音效名称和静音情况的检查。所有新名称都能在本机 `assets/all.sfx` 找到对应的录音。

## 2026-12-22 · T06.7 三座建筑的 T47 素材、原速动画与兵营夜间照明

[PR #52](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/52) 将发电厂风扇和建造厂施工动画恢复到素材原速，并调整兵营的局部照明。离线试玩包 `WI-T47-f7c43cbc79.zip` 对应游戏提交 [`f7c43cbc79`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/f7c43cbc79f1c034e38c95bfa7c7ea4a3738e015)。后续补记只更新本日志。

### 素材与动画

- 在本机导入 ACME 的 T47 素材，按清单核对了 245 个建筑文件。发电厂和建造厂各有 18 个文件更新，兵营的 20 个文件与上一版一致。个人素材、试玩包和实机截图均未提交到公开仓库。
- **Generator（2×2）** 在 1× 游戏速度下，风扇从每分钟 60 转恢复为 30 转。60 帧按每秒 30 帧播放，每两秒一圈。高清和内置画面使用同一时钟，断电后风扇继续转。入口冷灯和夜间警示灯的闪烁节奏不变。
- **Construction Yard（4×4）** 在 1× 游戏速度下，360 帧施工动画从每 6 秒一轮恢复为每 12 秒一轮。排风扇独立计时，每秒一圈。建造耗时和扣款不变。两段焊接均保留原色，断电施工时仍可见。缺钱时机械臂停帧，焊光熄灭，复工后从原进度继续。

### 兵营照明

- **Barracks（3×3）** 采用与建造厂相近的墙面反光范围。两侧门灯的暖光延伸到坡道，左门开启时该侧暖光减弱，室内冷光露出。训练时宿舍窗照亮附近墙面，缺钱时门卡脉动停帧。
- 木椅侧灯和三面塔窗各自按完好或受损素材定位，亮度不随训练和出兵变化。木椅侧灯照亮椅面和脚边走道，塔窗光晕沿窗框衰减。断电时只保留门卡灯及其光晕。

### 回归结果

- [试玩版本云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50980152860)通过 Windows 构建与窗口测试、规则与存档测试、Atlas 与 OpenD2K Modern 车队对照。离线包解压后核对了 2,685 个素材文件，25 类单位和建筑全部加载成功。
- 软件渲染检查了发电厂风扇的 240 个画面样本及 1×、2×、4×、8× 变速。建造兵营时逐帧核对建造厂的 360 帧工作循环，12 秒后顺利回到首帧。四个阵营均通过昼夜、断电、停工与复工的焊光检查。采矿卸货、小地图移动、存读档与回放回归通过。
- Direct3D 11 对比了兵营待机、训练、出兵、缺钱、受损、断电和白天七组画面。最后一次木椅与塔窗调整前后，白天及断电截图逐像素一致，门卡和两侧坡道的采样亮度不变。建筑后方与战争迷雾遮挡区域未检测到漏光。

## 2026-12-22 · T06.7 三座建筑的 52° 精灵、施工动画与局部光晕

[PR #51](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/51) 接入发电厂、建造厂和兵营的 52° 精灵。离线试玩包 `WI-Lighting-cc417d37a4.zip` 对应游戏提交 [`cc417d37a4`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/cc417d37a46fb9027f44c73733aa1ce4ba92efee)。后续补记只更新本日志。个人素材、试玩包和实机截图留在本机。

### 美术与玩法

- **Generator（2×2）** 按新轮廓校准灯位和地面采样。不同分辨率下光晕覆盖的地图范围保持一致。入口冷灯在 1× 游戏速度下亮灭一次用时 0.2 秒，随后熄灭约 1.07 秒。
- **Construction Yard（4×4）** 厂房门前的两盏冷灯沿用发电厂的闪烁节奏和光晕衰减曲线，冷光只照亮门框附近的结构。受损后仍可闪烁，断电时关闭。
- **建造厂施工** 在 1× 游戏速度下，360 帧工作动画由 12 秒缩短到 6 秒，建造耗时、扣款和风扇转速不变。焊接火光保持原色，断电施工时仍可见。资金不足时机械臂停帧，焊接火光和光晕一起熄灭，资金恢复后从原进度继续。
- **Barracks（3×3）** 暖色门灯、左侧宿舍窗和门卡分别按当前动画帧的发光位置和亮度产生光晕。连续训练时宿舍保持亮灯，末单出兵后熄灭，门卡回到待机弱光。缺钱时门卡脉动停帧，断电时仅保留门卡灯及其光晕。
- **临时图标** 三座建筑和兵营升级改用内置阵营色图标，升级用双箭头区分。缺少本机精灵时仍可使用。正式图标待后续美术定稿后替换。

### 回归结果

- [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50913784001)通过规则与存档测试、Windows 构建及窗口测试、Atlas 与 OpenD2K Modern 车队对照。重新解压离线包后核对了 2,685 个素材文件。25 类单位和建筑均通过加载检查，缺失和解码失败数均为 0。
- 软件渲染逐帧检查建造厂完好及受损状态。四个阵营在昼夜、通电和断电条件下均通过焊接火光测试，缺钱时熄灭，复工时画面与相同施工进度一致。采矿卸货、小地图移动、存读档和回放回归通过。
- Direct3D 11 实测覆盖兵营待机、训练、缺钱、取消、连续出兵、末单收尾、受损和断电。缺钱提示下方的灯光区域与暂停前逐像素一致。断电后仅门卡保留光晕，战争迷雾遮挡区域未检测到漏光。

## 2026-12-22 · T06.7 三座建筑定型与旧素材清理

[PR #50](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/50) 将发电机、建造厂和兵营统一到定稿素材与内置画面两条显示路径。离线试玩包 `WI-Structures-37d12c178f.zip` 对应 [`37d12c178f`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/37d12c178f8a59d0bf7f9a56c0802022321506f8)。后续补记只更新本日志。个人素材、离线包和实机截图留在本机。

### 建筑规则

| 建筑 | 占地 | 定稿行为 |
|---|---|---|
| Generator · R21 | 2×2 | 1× 游戏速度下风扇每秒一圈，夜间红灯每两秒闪一次。白天红灯关闭，断电时仅保留夜间警示灯。 |
| Construction Yard · T24 | 4×4 | 吊臂按施工进度播放 360 帧、12 秒的工作循环。待机时吊臂静止，资金不足时停帧，排风扇独立转动。断电时保留夜间警示灯和焊接火光。 |
| Barracks · T40 | 3×3 | 待机时门卡保持弱光。训练时左侧宿舍亮灯，门卡每 36 帧脉动一次。缺钱时停帧，断电时仅门卡灯工作，训练速度减半。 |

兵营南侧预留三格出口。士兵从左门走出，优先使用中间格，其次为左、右两格。三格全堵时门保持打开，恢复通行后只出兵一次，再由 T03 Atlas 接管集合点移动。续队和末单各有 63 帧出兵动画。续队从上一名士兵开始出门时计时，关门后宿舍保持亮灯。取消全部后续订单时，动画从当前帧转入末单收尾，已付清的士兵照常出门。

### 素材清理与兼容性

- 移除旧格式读取分支，清理本机游戏素材库中的 83 个旧文件和 13 条高清映射。同步更新建造及科技图标、放置预览、DOMINION 展开、废墟、导入和打包工具。保留移动基地车、车辆工厂及矿车升级图和在用语音。
- 高清与经典画面均使用定稿建筑。单座素材读取失败时，只有该建筑切换到内置画面。两种画面共用模拟时钟、供电和生产队列。内置灯具的发光区域免受夜色重复压暗。按 F3 切换画面，按 F8 检查完整素材库，预期显示 `DOCS 35`、`BAD 0`。
- 地图格式和单位编号保持不变。旧 2×2 兵营扩为 3×3 后，若与相邻单位或建筑重叠，旧存档可能无法载入。本次没有自动迁移拥挤布局。

### 回归结果

- [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50828854513)通过规则与存档测试、Windows 构建和窗口试玩、Atlas 与 OpenD2K Modern 车队对照。另复测了四方遭遇战、采矿卸货、小地图平滑移动和回放。
- 隔离重导的 271 个建筑文件与定稿逐一相同。离线包重新解压后核对了 2,711 个素材文件，25 类单位和建筑均可加载。分别移走三座建筑的关键文件，确认其余两座仍加载定稿素材。
- Direct3D 11 实测中，22 张正式画面与清理前的同场景截图逐份相同。另检查 22 张内置画面，覆盖昼夜、断电、缺钱停帧、取消、受损及两种出兵收尾。

## 2026-12-21 · 四河富矿区四人遭遇战合并记录

[PR #49](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/49) 新增 [FourRivers.map](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/1a7b826bc9875e85bea5bb73106906ad86274c05/maps/FourRivers.map)。在 `PLAY → SKIRMISH → MAP` 选择 `FOUR RIVERS / 4P`，点 `START` 后按空格开始。离线试玩包 `WI-FourRivers-eda64bc574.zip` 对应 [`eda64bc574`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/eda64bc5747e6f2f56a0f94cbf36034c8450c254)。本次补记仅更新开发日志。

### 四方混战规则

- 玩家在西北角（青），三台电脑分别在东北角（红）、东南角（金）和西南角（紫）。四方互为敌人，资金、供电、视野和侦察情报各自独立。电脑自行采矿、扩建、训练和进攻。所有单位与采矿车沿用 T03 八方向寻路。
- 64×64 地图共有 684 格满矿，四个象限各 171 格，矿脉会恢复。各方开局都有建造厂、发电站、加工厂、仓库、采矿车、一辆 EAGLE 和两名 GUARD。加工厂卸矿口统一朝南，因此调整了南侧两座加工厂的位置。按开局静态地形与建筑计算，四个卸矿口到最近矿格均为 3 步，12 步内各有 93 格矿。
- 失去全部建造厂和 DOMINION 的一方出局。玩家存活时，淘汰前两家电脑后对局继续，淘汰最后一家即获胜。四方同时失去基地则平局。右上角和小地图使用四种阵营色。此图禁用 F2 接管电脑，F4 切换全图时所有阵营都能看到全图。
- 四人存档保留三台电脑的指挥状态、各方视野和出局记录。双人地图、任务和旧存档沿用原有格式。Windows 发行包随程序提供 `FourRivers.map`。

### 验证结果与范围

- [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50680327839)通过了对局规则、Windows 构建与窗口测试、OpenD2K Modern 车队对照。普通难度、现代迷雾、起始资金 5,000、随机种子 37 的无人操作对局中，三台电脑均完成采矿交付、建造和训练。第 1,267 个模拟步（约 101 秒）出现首次电脑间射击，到第 3,434 步共记录 707 次，三家均开过火。另测三对电脑的六个攻击方向，全部能互相锁定。射击次数来自这一局，未统计多局胜率。
- 存读档后继续模拟、回放、击杀归属、DOMINION 保留阵营、逐家淘汰和胜负判定均通过。重新解压离线包并逐项核对 2,777 个文件，其中 2,768 项为本机素材。Direct3D 11 实机检查覆盖四方基地与小地图。建造厂 360 帧施工循环、发电站断电灯光、卸矿入账与小地图平滑移动回归通过。个人素材和实机截图仅保存在本机。

## 2026-12-21 · T06.7 建筑光晕、血条与夜间渲染合并记录

[PR #48](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/48) 合并了夜间烟雾修复、建造厂绘制优化、建筑光晕修复和血条显示设置。对应的离线试玩包为 `WI-T06.7-Offline-cfa4e8f433.zip`，游戏代码对应 [`cfa4e8f433`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/cfa4e8f43303c5eed96755caef3a42482f13d54a)。本次补记仅修改开发日志。

### 玩家可见的变化

- 原先用来避免夜间建筑重复压暗的轮廓遮罩也裁掉了**灯光光晕**。现在先绘制建筑表面反射和地面照明，再叠加灯源光晕，最后由前景烟雾和战争迷雾遮挡。发电站两侧和建造厂吊臂上的红灯能在轮廓两侧连续衰减。入口暖灯减弱了地面光斑，发电站中央冷光仍限制在金属表面。断电时主灯熄灭，夜间警示灯与施工焊光保留。
- **血条常显**默认开启，可在 `OPTIONS → DISPLAY → ALWAYS SHOW HP BARS` 中关闭。关闭后仅显示选中、鼠标指向或受损对象的血条，建造、训练和装矿进度独立显示。对局和回放中默认按 `V` 切换，偏好保存在本机，不写入回放指令。旧配置已占用 `V` 时保留原绑定，可在 `KEY BINDINGS → MORE KEYS` 查看和修改新分配的键。

### 验证结果与限制

- [试玩版本云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50676321079)通过了 Windows 构建与窗口测试、对局规则和 OpenD2K Modern 车队对照。本机重新解压并核对 2,776 个文件，其中包含 2,768 个素材。建造厂 360 帧施工循环、断电焊接、采矿卸载、小地图平滑移动和回放回归通过。个人素材与截图仅保存在本机。
- 在 Direct3D 11 和软件渲染下，以 100%、150%、200%、300% 缩放检查两座建筑。警示灯光晕在有无建筑遮罩时的红色通道差不超过 1 级，视野外没有光晕。烟雾跨废墟边界的最大单通道差为 0。草地、雪地和沙漠上，发电站冷色反光改变的轮廓外像素均为 0。血条测试覆盖菜单、快捷键、重启读取、选中、悬停、受损、修复与回放。
- RTX 4070 SUPER 夜间绘制耗时 P95 如下。每组预热 24 帧，再采集 120 帧。关闭垂直同步，只测绘制至提交画面，不含模拟、寻路和显示刷新。两组场景分别测量。

| 场景 | 1440 × 900 | 3840 × 2160 |
| --- | ---: | ---: |
| 建造厂施工近景，300% 缩放 | 14.73 毫秒 | 13.12 毫秒 |
| 500 辆车夜间行驶 | 5.28 毫秒 | 4.53 毫秒 |

软件渲染在高倍缩放施工近景下仍较慢。硬件加速结果仅覆盖本次测试的显卡与 Direct3D 11，其他显卡和驱动尚未复测。

## 2026-12-21 · T06.7 夜间烟雾与硬件渲染

- 旧绘制顺序先把烟雾画在废墟上，再用建筑轮廓抵消全局暗化，导致同一团烟雾只在废墟上突然变亮。现复用屏幕纹理，将前景特效画到透明层，以未扣除建筑轮廓的环境光和局部光照亮，再按预乘透明度叠加。迷雾依然最后遮挡地图，白天沿用直接绘制。
- 在包含 R21 和 T24 的离线目录运行 `wi_front.exe --review-gpu`，另用 `--review-software` 对照。测试在当前工作目录下的独立文件夹输出原图。固定烟雾和光照，比较有、无两种废墟轮廓时的烟雾颜色。首轮修复在 RTX 4070 SUPER 的 Direct3D 11 下将最大单通道差从 115 降至 0，软件渲染从 116 降至 0。四档缩放均覆盖轮廓内、半透明边缘和地面。
- 检查 240 帧夜间及晨昏材质的半透明边缘，并在四个吊车姿态从 100% 放大至 300% 再返回，逐像素核对地图。性能测试在隐藏窗口关闭垂直同步，每组预热 24 帧、采集 120 帧。计时范围是绘制到提交画面，不含模拟、寻路或屏幕刷新。
- 首轮 1440×900 硬件测试中，夜间 500 辆车的绘制耗时 P95 为 4.57 毫秒，300% 施工近景达 30.19 毫秒。针对大图集，按上次变化的区域还原底图，分段处理风扇差分，并在 Windows 构建中并行合成互不重叠的行。保持原生分辨率、施工速率和灯光计算，纹理仍由渲染线程提交。

## 2026-12-21 · T06.7 发电站 R21 与建造厂 T24 合并记录

[PR #47](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/47) 将两座建筑的新版素材支持、局部照明、导入工具和回归测试一并合入 `main`。本次试玩对应 [`cefdc74063`](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/cefdc74063e709eed7267d56f60b56b2ed4d144f)。建造厂工作动画恢复素材原速，取代 R13 的 1.5 倍速。建筑工期、占地、寻路和科技依赖保持不变。

### 合并前验证

- [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50670821475)通过了对局规则、OpenD2K Modern 车队对照、Windows 构建与窗口测试。离线包 `WI-T06.7-Offline-cefdc74063.zip` 含 2,768 个素材文件。重新解压并核对全部 2,776 个文件后，运行 `wi_front.exe --review-library` 通过。同一程序加载上一版 R21 与 R13 组合也通过。美术素材、试玩包和回放仅保留在本机。
- **建造 HRC 的首轮回放**在 1× 下共采集到 360 个不同画面，吊运、焊接与装配、回位依次占 150、120、90 帧。第 12 秒工作动画回到起始姿态，风扇已转 12 圈，入口灯延续原有节奏。缺钱停工、补款恢复、撤销、断电焊接和受损状态均通过检查。
- 两座建筑的**入口冷灯**均按 6 帧亮灭、32 帧熄灭运行，断电时关闭。受损建造厂保留双灯，受损发电站关闭双灯。发电站白天与夜晚各 38 帧的入口画面均与上一版 `5a72bf0278` 一致。
- **昼夜光照对照**采用 Windows 1440×900 软件渲染，覆盖两座建筑在清晨、黄昏、午夜的 240 帧画面。扣除预期色调后，不透明建筑和完全透明区域的地面最大单通道误差均为 0。草地、雪地、沙漠上，发电站冷色反光在轮廓外均未改变像素。两种迷雾模式通过边缘检查。

### 合并时待验证的项目（已在 PR #48 复查）

夜间烟雾跨越废墟边界时的明暗变化、半透明边缘、缩放细线、移动吊车和大规模夜战帧时间已纳入上方的专项检查。30 FPS 指工作动画在 1× 下的采样速率。

## T06.7 建造厂 T24

- 在发电站 R21 的累计版本上接入建造厂 T24。游戏速度 1× 时使用原素材 30 FPS，360 帧每 12 秒循环。前 5 秒吊运、随后 4 秒焊接与装配、最后 3 秒回位。工作姿态按当前工程实际进度取样。缺钱暂停，资金恢复后继续，完成或撤销后立即待机。建造工期保持原值，10 秒建成的发电站会在回位阶段结束施工。
- 三台排风扇待机和断电时仍每秒逆时针一圈。红灯沿用发电站的两秒周期，白天熄灭。通电时正常与受损状态都有入口双冷灯，亮灭 6 帧再熄灭 32 帧，保留吊车遮挡。供电不足时主灯、入口灯和作业照明熄灭，保留施工、焊接火花和夜间警示灯。废墟静止无灯。
- 通过 `node tools/Import-ConstructionYard.cjs "<T24 素材根目录>"` 读取三档 Sheets 和独立 Icons，按清单校验并转换为项目内可按帧读取的材质。1024、512、256 三档按实际显示尺寸切换，共用 4×4 占地、中心及灯位。按需读取，保留 R13 兼容性。使用已有的昼夜曲线、轮廓遮罩与局部反光。
- 回归检查切换倍速、停工和恢复、完整建造循环、断电焊光、受损双冷灯、三档缩放和两座建筑的昼夜画面。原有建造规则、寻路和 Dominion 展开不变。

## T06.7 发电站 R21

- 新版使用 T20 母版导出的 R21 素材和独立建造图标。用 `./tools/Import-Generator.ps1 -Source <三档素材根目录> -IconSource <独立图标目录>` 导入。独立图标由明确传入的目录提供，按尺寸、格式和复制前后的校验值核对。其余素材仍按各分辨率的原清单核对。游戏只访问项目里的图集和数值轨道。
- 按屏幕上的绘制尺寸切换 128、256、512 三档素材，保持中心与 2×2 占地不变。灯位和反光使用同一套 512 基准坐标。保留原造价 750、生命 200、供电 40、125 个更新的建造时长。生命低于一半显示受损外观。灰色工地无灯，废墟静止。
- 1× 时两盏入口冷灯以每秒 30 个采样同步运行。保留原有 6 帧亮灭曲线（200 毫秒），将熄灭段由 8 帧延长至 32 帧（约 1,067 毫秒）。一轮 38 帧，约 1.267 秒。白天与夜间分别读取 Cool 和 CoolMask。仅完好且通电时显示，发光与机身反光同步，不投射到地面。
- 风扇仍顺时针每秒一圈，红灯仍每两秒闪一次。断电时风扇继续转，夜间仅红灯可见。各轨道独立按模拟时间取样，切换缩放、时段、供电及受损状态不重置。保留全局晨昏曲线、局部受光和两个脚灯的地面光斑。
- 回归覆盖两盏入口灯的亮灭与间隔、三档缩放、四档游戏速度、停电、受损、施工和废墟。保留昼夜、迷雾、光照越界、建造厂和原有对局检查。

## T06.7 发电站局部照明

- 在 `fed430f484` 的午夜草地对照中，距外沿 2～6 个世界像素、通电后亮度增加至少 10 级的地面样本占发电站周围的 100%，建造厂周围的 22.1%。原因是发电站额外使用半径 58 的中心暖光，午夜还将 60% 的日间底图混入整片机身。
- 取消这两处统一补光。发电站 R11 和建造厂 R13 共用 [建筑表面受光计算](../src/client/structure_art.hpp)。按夜间 Power 图层计算每个像素的受光量，邻近金属只接收短距离反光。发电站风扇的直接照明逐帧取样，柔和反光按一圈平均值缓存。保留风扇井、灯带和指示灯原有的冷色反光限制。
- 完好和受损发电站都由左右两盏脚灯分别向前、略向外照亮地面。光斑位置依据灯位，照射半径依据发光遮罩，亮度随昼夜变化。侧灯和门楣灯只照机身。警示灯保持独立回路，断电后夜间仍按两秒周期闪烁。原有的占地、供电、寻路和建造规则不变。
- 本机美术包回归分别测量红蓝双方的风扇井、格栅、门楣灯、侧板、左右脚灯、灯间暗部和背面地面。受损状态需保留双脚灯且门楣位置变暗。三种地形均保存同一镜头的通电与断电画面，继续检查冷光越界、重复压暗、建造厂照明和焊接。

## T06.7 早期合并验证 · 发电站 R11 与建造厂 R13

T06.7 在 [#45](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/45) 的昼夜系统上继续开发。[#46](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/46) 将发电站 R11、建造厂 R13 和夜间光照修复合入 `main`。对应的离线试玩版本为 `fed430f484`。

- [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50643478703)通过了规则、OpenD2K Modern 车队对照和 Windows 构建及窗口测试。将云端程序与 2,598 个本机素材文件打包，重新解压后运行 `wi_front.exe --review-library` 通过。私人素材和离线包保留在本机。
- 在 Windows 1440×900 软件渲染下，对照同一帧直接绘制与叠加全局光照的结果。计入预期晨昏色调后，240 帧中 5,008,806 个不透明像素和 7,509,834 个完全透明处的地面像素，最大单通道误差均为 0。半透明过渡像素未计入。
- 另将实景与原始夜间素材对齐。在 300% 缩放、断电且警示灯熄灭时，蓝方完好发电站外沿 3,370 个样本的平均亮度从 26.00 恢复到 46.20，素材参考值为 46.69。亮度按 `(R + 2G + B) / 4` 计算，范围为 0 至 255，重采样取整会影响结果。
- 草地、雪地和沙漠分别开关发电站冷色反光，轮廓外变化均为 0 像素。两种迷雾的边界与未探索区检查通过。与 `87fcdd037b` 对比，建造厂通电、断电、工作和废墟的取样区域保持一致。

### 当时的残留课题（已在 PR #48 复查）

- 夜间摧毁发电站后，烟雾跨过废墟与地面的交界时曾有明暗突变。PR #48 调整了前景特效与建筑轮廓的合成顺序，并通过了两种渲染方式的像素检查。
- 早期统计仅覆盖软件渲染。PR #48 补测了硬件加速下的半透明边缘、缩放往返、移动吊车和大规模夜间场景帧时间，结果见本页上方的合并记录。

## T06.7 夜间材质复查

- 发电站旧版的低分辨率遮罩向内收缩，导致夜间边缘发蓝，晨昏机身额外变暗。正常、受损和废墟现与建造厂共用按实际绘制位置及透明度覆盖的光照图，叠加时只保留清晨与傍晚的色调偏移。发电站按状态缓存轮廓，建造厂跟随吊车姿态更新。两种建筑的灯位、警示灯、焊接和断电规则不变。
- 只有已采用夜间材质的实体进入遮罩。发电站施工用灰色日间材质，仍接收一次环境光。放置预览在光照之后绘制，受击闪光不重复登记轮廓。无独立夜间材质的单位、建筑和地形仍走全局昼夜光照。
- 本机美术包回归新增清晨、黄昏、午夜的逐像素对照，覆盖两方、通电、断电、受损、废墟和 100%、150%、200%、300% 缩放。分别检查不透明像素与透明空隙，保留半透明轮廓的混合。建造厂、发电站的地面溢光和各自灯光继续单独检查。

## T06.7 建造厂 R13 初版

- 夜间补光按实际灯位分布。撤掉全机身提亮和基座中央的圆形光晕。每帧从原始 Power 层读取受光面、光色与遮挡，在邻近金属表面保留柔和反光。未照到的屋顶、背光墙和吊车骨架使用原夜间材质。导入固定灯和移动探照灯的地面投射位置，区分检修灯、侧门灯和工作区灯的照明范围。保留全分辨率轮廓遮罩、独立焊接与警示灯。三档缩放分别对比通断电时的屋顶、仓库灯和工作台亮度。
- 修正建造厂夜间轮廓重复着色。旧光照图每四个世界像素采样一次，内缩的遮罩使边缘和吊车再次受到全局夜色影响。现在先把光照图放大到显示分辨率，再按当前帧透明度处理机身和废墟，保留原有的晨昏色调。实机回归在三档缩放下比较场景与直接绘制的轮廓亮度及色差。
- Construction Yard 替换 HQ 外观，保留原单位编号、建造队列、科技依赖、造价、生命和胜负规则。实体占地、寻路障碍、预览和 Dominion 展开统一为 4×4。调整预设基地和 TwinFords 两侧开局位置，留出战车工厂出口。地图仍使用 `.map`。旧图或存档若在新增占地上已有障碍、单位或建筑，可能无法加载，导入不会改写原件。
- 用 `node tools/Import-ConstructionYard.cjs "<R13目录>"` 导入私人素材。按源校验表读取图集和轨道，原尺寸处理吊车遮挡、擦除、风扇差分，再缩到 512×512 保存各材质层。游戏从本地 `assets/structures/yard` 按帧取样，无需美术目录或 Node。图标使用 128 版本和阵营色遮罩。公开仓库只包含程序和导入工具。
- 工作进度来自本厂承接的工地。1× 速度每秒播放 45 帧，360 帧循环 8 秒。停工缺钱时保持进度，取消和完工回到待机姿态。三台排风扇按原素材每秒 30 帧、每分钟 60 转独立运行。红色警示灯复用发电站的两秒周期及晨昏渐变，白天关闭。断电关闭主照明和对应光晕，保留夜间红灯、风扇与焊接火光。受损时沿用当前相位，废墟静止无灯。

## T06.7 临时地形

- 移除 Hostile Takeover 的地形包读取、树木、植物、装饰岩石和独立矿石图。离线打包和本机资源复制均排除旧环境图及矿石贴图。
- 矿点暂用程序绘制的蓝色标记，按照剩余矿量分三档，采空后消失。保留地图 ore 记录、再生、矿车吸矿、处理厂卸矿和资金结算。回归检查旧贴图跳过、矿量变化、采空和迷雾遮挡。
- F10 或底栏按钮循环选择草地、雪地、沙漠。主地图与小地图一起更新，F3 和回放也支持切换。三套临时地表由 [terrain.cpp](../src/client/terrain.cpp) 绘制。依据相邻格连接道路、河岸、桥和山崖，编辑后刷新受影响的区域。
- 沿用现有 .map、视野、昼夜、存档和 T03 寻路。地表选择属于显示设置，既不进入对局状态，也不写入地图。后续接入自制素材时保留 Terrain 的绘制和小地图颜色接口。
- 回归覆盖无美术包的三种地形、画面差异、桥面通行、编辑和还原、地图切换、回放，以及三种分辨率下坦克和矿车的小地图移动。

## T06.7 发电站与昼夜光照

- 以正午和深夜为光照基准，清晨与黄昏经过两者的中点。晨光略偏粉，夕阳偏暖，过渡时不再停在固定的晨昏亮度。建筑灯随环境变暗逐渐增强。发电站的工作灯、灯带、冷色反光、机身补光和警示灯共用同一条亮度曲线。供电、警示灯周期和昼夜时长维持原设定。
- 从清晨起每隔八分之一个周期采样一次。白天光照在昼夜混合中的占比依次约为 50%、84%、100%、84%、50%、16%、0%、16%，常规灯光强度依次约为 50%、7%、0%、7%、50%、93%、100%、93%。测试比较三种地表的实际亮度，并在相同镜头和风扇相位下测量发电站通电与断电时的光照差。

- 加强风扇井和中部灯带在机身上的冷色反光。按完好与受损两套发光遮罩预计算近处亮带和外围柔光，按金属明暗调整强度。反光只落在不透明的机身内，边缘和破损孔洞留出过滤余量。外部暖白工作灯和红灯仍独立控制。离线复验分别在草地、雪地和沙漠切换反光，逐像素核对红蓝双方建筑轮廓外的地面。
- 降低深夜环境亮度和散射光，减弱晨昏的泛白和偏红。沿用原有昼夜周期、白天亮度、灯光开关和视野判定。回归检查三种地面的昼夜对比、时段过渡、迷雾边界和回放。

- 修正发电站顶部和周围地面的蓝光。风扇井与内嵌灯的冷色照明限制在机身内，外部工作灯采用暖白色。保留机身纹理、阵营色、红灯与原有照明范围。
- 修正战争迷雾亮边。经典和现代迷雾边界都沿用当前时段的环境光，未探索区域在光照合成后遮盖。回归比较三档缩放下的黎明、黄昏、夜晚边缘与全视野地面，并分别检查红蓝两方风扇上方的地面颜色。


- 暂停绘制地面投影。Generator 的正常、受损、施工和残骸状态均不再生成投影。旧素材的投影色键在载入时转为透明，主图和叠加动画均适用。保留原始美术文件、物体表面明暗、昼夜色调、车灯、建筑光晕、警示灯与战斗光效。

- Generator 已从 [#45 引入的 R10 v4](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/45) 升级到 R11。维持 2×2 占格、750 造价、200 生命和 40 供电。地图、存档、建造判定和寻路规则不变。建造预览、施工、阵营色、损坏和残骸仍在同一场对局中显示。
- 高清模式下风扇按游戏时间顺时针旋转，60 帧每秒一圈，是素材默认 30 RPM 的两倍。两侧红灯每两秒闪一次（0.5 Hz），沿用 30 点曲线，在熄灭时多停一秒，保持单次闪光的亮度与时长。白天只显示灯罩，晨昏随夜色渐变。断电关闭常规灯和环境光晕，风扇继续转，夜间红灯独立工作。正常有 9 盏常规灯，受损有 5 盏。坍塌静止且无灯光。暂停、变速、回放、切换时段和损伤状态沿用同一个游戏时钟。
- 在 PowerShell 7.2 运行 `./tools/Import-Generator.ps1 -Source <R11目录>` 后再运行离线打包脚本。导入工具核对原始校验表，从 Manifest、Lights、LampWeights 及四条 Rotor 轨道生成数值索引 rig.txt。只使用图集，不重复导入 720 张单帧或带灯预览图。运行时读取程序旁的 `assets/structures/generator`，不会执行美术包脚本。F3 可切换经典和内置绘制。
- 新沙盒、遭遇战和 TwinFords 每 9000 个游戏更新循环一次。F12 可定格四种时段，Shift+F12 改周期，F11 存地图。格网之后、首个 start 之前可写一行 `light 1 12`。首值 0 至 3 依次为黎明、白天、黄昏、夜晚，次值为 1 至 120 分钟，0 表示固定。旧地图省略此行和故事任务默认固定白天。地图记录初始配置，含光照的 BASIN-8 存档保留当前进度，仍可读 BASIN-6 和 BASIN-7。建议保留旧版存档备份，新存档不能交给旧程序读取。
- 画面按游戏时间混合四种环境色。基地灯、车灯、枪口和爆炸会随战场变化。光照不影响索敌、视野、经济或调度。小地图和状态条在光照之后绘制。战场灯光为二维效果，没有实时几何投影。试玩重点是夜间辨识、镜头缩放、停电、加速和实际显卡帧时间。
- 云端沿用规则、车队和窗口测试。完整素材包的 `--review-library` 另测 100、200、500 辆同屏车辆白天和夜间绘制耗时，使用 1440×900 软件渲染，预热 4 帧后记录 20 帧。该项目单独计绘制和呈现，未计入寻路或 GPU 帧率。

状态分三种：**已交付**是代码写完、自动检查通过、试玩包里能用。**待详细测试**是已交付，但自动检查看不出好坏，要在你的电脑上试。**未完成**是还没做，或等你决定。

## T06.6 地图编辑和小地图移动

- 沙盒 F11 可打开随包的 [TwinFords.map](../maps/TwinFords.map)，也可以拖入地图，编辑后另存。原有开局仍可选。道路按相邻格转向，崖壁连接处共用石纹，河岸取自两套地形集。桥面按相邻陆地和道路决定朝向，只允许单位通行。移动仍由 Atlas 处理。
- 地图延续文本格网，先写 64 行，每行 64 个字符。点号为平地，`#` 为岩石，`+` 为道路，`~` 为河水，`=` 为桥面。后续可选 `setup 迷雾 再生 西方资金 西方科技 东方资金 东方科技`、`ore x y 现有量 储量`、`start 阵营 兵种编号 x y`。坐标从零开始，兵种编号见 [Kind](../include/wi/basin.hpp)。先读矿区再放置单位。早期 30×17 和 40×18 图可读地形，空余区域封闭。128×128 压测图不截断导入。
- 自定义地形层随对局写入 BASIN-7。原有布局仍使用 BASIN-6。载入地图前在临时对局校验行宽、矿量、单位、建筑和通行安全。保存先回读再替换，保留上一份地图。
- 小地图移动单位改用主画面的帧内位置，按像素覆盖率绘制，建筑继续显示占地。回归包含像素读回、暂停、回放、步兵坦克矿车过桥、地图读写与错误恢复。

## T06.6 第一轮地形接入

接续 [#42](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/42) 的离线素材包。先做地形显示，保留 `.map` 约定。当前版本仍由代码生成 64 × 64 布局，没有改写地图或存档，也没有导入 `.ld` 关卡。

- [地形读取和绘制](../src/client/terrain.cpp)直接使用程序旁的 `assets/terrain/grassy.tc` 与 `desert.tc`，分别含 85 和 98 个模板。按已有阻挡格匹配山崖，未覆盖的障碍用单格模板。铺设仅使用匹配当前布局的部分模板，河流、桥梁和任务物件没有自动生成。
- F10 或底栏按钮切换本次运行的地形。小地图取自同一批图块。可见性、矿石数量、建筑占地和 Atlas 通行判定仍由原有对局决定。地形集缺失或损坏时保留原有绘制路径。
- [回归检查](../tests/front_smoke.cpp)在云端用合成的集合验证读取和损坏数据处理。完整离线包的 `--check-library` 检查两套模板数量与绘制，`--review-library` 另查地形切换、阻挡编辑与回放，保存两种缩放下的对照画面。

## 早期版本记录

> 下列交付清单和待测项记录当时的版本。当前地图、存档与操作见[游戏操作手册](player-guide.md)。

### 已交付

以下各项在 f0a2cbc 的[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/50255136363)中通过，试玩包为其中的 WI-Windows-x64。

| 内容 | 现状 | 检查 |
| --- | --- | --- |
| 统一规则 | 沙盒、遭遇战、故事任务用同一套规则、25 种对象、素材和迷雾 | [basin_test](../tests/basin_test.cpp) |
| 旧版规则移植 | 射程、选目标、还击、采矿、矿脉、电力、施工等，逐条核对旧代码 | [规则表](sandbox.md) |
| 旧版素材 | 38 份动画映射、174 个音效事件，高清包由随附清单决定 | 逐帧试绘和逐条解码 |
| 寻路 | 任意角度行驶，全队统一调度，车身不重叠 | [与 Modern 对照](modern.md) |
| 遭遇战 | 四张图，三档电脑对手，公平收支，受迷雾限制。可用沙盒的放置、改图、换边和迷雾开关 | [match_test](../tests/match_test.cpp)，24 局全部分出胜负 |
| 故事任务 | 山脊哨站四关，每档难度都能赢也能输 | match_test |
| 迷雾 | 旧版迷雾和会重新变暗的现代迷雾，开局可选 | match_test |
| 存档和回放 | 遭遇战和任务四个档位，各带一份备份。沙盒一个档位。F5 回放 | 中途存读档后逐步核对 |
| 画面 | 铺满任何比例，跟随 Windows 缩放，滚轮缩放地图 100% 到 300% | 8 种窗口、4 档界面大小，384 次点击全部准确 |
| 显示设置 | 全屏、9 档窗口大小（最高 3840×2160）、界面大小合并到一页，点击即生效 | 窗口测试 |
| 清理 | 删除 Classic 寻路、四向、八向、连续驾驶、早期试场和旧存档导入 | 本机的旧存档文件没有动 |

寻路和 OpenD2K Modern 的实测对比，144 个场景：

| 指标 | 本项目 | Modern |
| --- | ---: | ---: |
| 84 个手工场景，全员到达 | 84 | 65 |
| 拥堵损失（1 为没有损失） | 1.226 | 1.696 |
| 60 张随机地图的拥堵损失 | 1.113 | 1.327 |
| 召回 24 辆车的平均反应，单位为走一格的时间 | 0.31 | 1.08 |
| 普通场景每步计算时间 | 0.55 毫秒 | 0.08 毫秒 |

### 待详细测试

这些项目需要你在自己的电脑上试。发现问题时按 F6 保存，把存档和发生的时间告诉我就能重现。

| 项目 | 怎么试 | 重点看 |
| --- | --- | --- |
| 帧率 | 1080p 和 4K 全屏各打一局大规模交战 | 是否掉帧 |
| 指挥手感 | 改令、追加命令、守卫、巡逻、推进 | 车辆反应是否及时，停车位置是否合理 |
| 窄口拥堵 | 让 20 辆以上的车同时通过一格宽的缺口 | 有没有车一直不动。测试中最长等待 22 秒，但没有卡死 |
| 基地拥挤 | 把大部队停在处理厂旁，让矿车继续工作 | 矿车能否进出，部队是否让路 |
| 电脑难度 | 三档各打一局 | 简单是否够松，困难是否有压力。目前只让电脑互相打过 |
| 高清素材 | 按 F8，应显示 DOCS 38、BAD 0 | 有没有缺图、错位，F3 切换是否正常 |
| 声音 | 开火、命中、警报、单位应答 | 音量是否平衡，大量单位交火时是否嘈杂 |
| Windows 缩放 | 125%、150%、200% 各看一次 | 文字是否清晰，按钮大小是否合适 |
| 全屏切换 | 在 DISPLAY 页来回切换，再切到其他程序 | 窗口位置和大小是否正确 |
| 长时间运行 | 连续玩一小时以上，多次存读档 | 内存是否持续上涨，读档后是否一致 |

自动检查的覆盖范围也有限：

- 另外 144 局没用于调试的电脑对战全部分出胜负，没有重叠。其中一局有 5 辆车等了 20 到 22 秒，当时约 35 辆车挤一个单格缺口。
- 和 Modern 只比过同一种车的编队通行和改令。混合兵种、交战、采矿和基地拥挤没有直接比过。
- 144 个对照场景里有 5 个不如 Modern，差 3% 到 8%。

### 未完成

| 内容 | 状态 |
| --- | --- |
| 61 条规则取舍 | 等你在[规则取舍表](https://claude.ai/artifact/R8ANbx67qzm4pUkaciD5VW)里选，目前全部待定。对比见[规则对照](rules.md) |
| 缺电对研究的影响 | 移植偏差。旧版断电时研究照常，本项目会暂停。在表里选“保留旧版”就改回来 |
| 自定义任务 | 只有入口页面。任务文件格式和导入还没做，内部的目标与触发条件已经是数据表 |
| 原版战役关卡 | 没有导入。旧项目的 .ld 关卡文件在，需要写转换工具，也需要补齐原版触发器 |
| 按车型区分加减速 | 没做。现在所有车共用一套加速手感 |
| T06.4 高清地形 | 搁置，草稿在 [PR #36](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/36) |
| T07、T08 | 按你的决定搁置 |

### 规则取舍表

完整的 61 条对比在 [rules.md](rules.md)。需要先决定的是下面这些，另外三款大多做法接近，而旧版不同：

| 规则 | 本项目现在 | Modern | C&C | OpenRA | 建议 |
| --- | --- | --- | --- | --- | --- |
| 发电厂受损 | 残血仍满额供电。 | 供电量按剩余生命比例下降。 | 供电量按剩余生命比例下降。 | 供电量按剩余生命比例下降。 | 用 Modern |
| 小地图与雷达 | 小地图一直可用。监控中心通电时视野更大。 | 需要雷达且电力充足。没有时小地图变黑，只能用来移动镜头。 | 同样需要雷达建筑和充足电力。红警的卫星可以替代雷达。 | 需要雷达建筑和充足电力，没有时看不到小地图。 | 用 Modern |
| 取消生产 | 直接撤单，退回已付的钱。 | 第一次点是暂停，第二次点才取消并退款。没钱时也会挂起。 | 同样先暂停、再取消并全额退回已付的钱。没钱时等待。 | 右键第一次暂停，第二次取消并全额退回已付的钱。 | 用 Modern |
| 修理单位 | 普通单位不能修理，只有特工会自愈。 | 维修站每次修 8 点生命，修满约花一半造价。 | 维修站一次修一辆。红警修满约花四分之一造价。 | 维修站一次修一辆，修满约花五分之一造价。 | 用 C&C |
| 碾压步兵 | 不能碾压。 | 能碾压的车辆开上去，敌方步兵直接死亡。 | 能碾压的车辆开上去，敌方步兵直接死亡。车辆靠近时步兵会先躲开。 | 履带车和矿车可以碾压敌方步兵。步兵有约四分之三机会提前躲开。 | 做成开关 |
| 溅射和误伤 | 没有溅射。Ctrl 右键强制开火可以误伤。 | 按弹头半径溅射，越远伤害越低，友军也会受伤。 | 命中点周围 1.5 格内都受伤，越远越低，友军也会受伤，只有开火者自己除外。 | 几乎所有弹头都有范围，越远越低，友军也会受伤。坦克炮的范围很小。 | 做成开关 |
| 行进间开火 | 不能。停下来才开火，炮塔可以边走边转。 | 原版只在等路时开火。 | 可以。带炮塔的车边走边打，但命中会偏。个别车型必须停车。 | 可以。带炮塔的车边走边打，而且命中不受影响。 | 待定 |
| 地形速度 | 所有可通行地面速度相同。 | 每种地形、每类底盘速度不同，混凝土上快 10%。 | 每种地形、每类底盘速度不同。泰伯利亚黎明里履带车在路上快 43%，步兵快 71%，轮式不变。红警的数值在 rules.ini。 | 每种地形、每类底盘速度不同。公路快 25%，粗糙地上轮式只有一半，履带 88%，矿地 88%。 | 待定 |
| 开火暴露位置 | 开火不影响视野。 | 单位攻击玩家时，它所在的格子会对被攻击方显示。 | 同样会对被攻击的玩家显示开火者所在位置。 | 引擎支持，但红警规则没有启用。 | 用 Modern |
| 建筑被毁的幸存者 | 只有爆炸和焦痕。 | 被毁或出售的建筑按造价跑出最多 4 个步兵。 | 被毁时按造价跑出 1 到 5 个步兵，会反击凶手。出售时也有。 | 只有出售时跑出步兵，数量随造价和剩余血量变化。被打掉时没有。 | 做成开关 |
| 缺电对生产 | 工厂统一半速，总部施工不受影响。 | 电力低于 100% 降到一半，低于 50% 降到四分之一，低于 10% 降到八分之一，施工也受影响。 | 低于 100% 用时 1.5 倍，低于 50% 为 2.5 倍，完全没电为 4 倍。施工也受影响。 | 只要缺电，所有生产和施工用时变成 3 倍，没有分档。 | 做成开关 |
| 开火姿态 | 只有停火和自由开火两档，按 H 切换。 | 没有找到。待命和警戒是两种命令。 | 没有。只有待命、区域警戒等命令。 | 每个单位四档：停火、只还击、防守、主动出击。只有主动出击会追敌人，也会打普通建筑。 | 用 OpenRA |
| 升级老兵 | 没有。只记录击杀数。 | 没有找到。 | 没有升级。击杀数只会让它更容易被敌人选中。 | 按击杀价值升级，达到自身造价的 2、4、8、16 倍各升一级。火力最多加 30%，受伤最多减 25%，速度最多加 40%，满级还会自愈。 | 做成开关 |

## 记录

**2026-12-18　滚轮缩放范围改为 100% 到 300%。** 所有窗口大小都一样，不能再缩到比原始大小更小。

**2026-12-18　素材随游戏携带。** 所有模式共用程序旁的 assets。取消旧项目路径配置，存档、设置和玩法不变。项目本机素材用单独清单核对，[打包脚本](../tools/Pack-Portable.ps1)可以把新程序和素材组合为离线包。美术源文件留在本机制作目录。导入地形和关卡原文件不代表已经支持其格式。公开云测用合成素材，完整资源还需运行本机 --check-library 检查。

**2026-12-18　规则对照加入 OpenRA。** 以它的红警规则为主，沙丘规则不同处另外写明。对照表从 59 条增加到 61 条，新增开火姿态和升级老兵。游戏规则没有改动。

**2026-12-18　PR #39 按你的要求合并到 main。** 实机验收仍在进行，待测项目见上。

**2026-12-18　遭遇战加入沙盒功能。** SPAWN、TOOLS、F2 换边、F4 迷雾都能用，电脑照常指挥东方。地图增加 OUTPOSTS 和 EMPTY MAP。故事任务不开放这些功能。
**2026-12-18　规则对照加入 C&C Remastered。** 读了 EA 公开的红色警戒和泰伯利亚黎明源码，对照表从 52 条增加到 59 条，新增行进间开火、步兵卧倒、抢修、乘员逃生，以及缺电对研究、防御塔和建筑的影响。核对时发现本项目断电会暂停研究，和旧版不一致，旧文档也写错了，文档已改，代码等你决定。

**2026-12-18　显示设置。** 去掉显示测试，界面大小并入 DISPLAY 页。窗口大小增加到 4K，只列出屏幕放得下的档位。

**2026-12-18　寻路修正。** 电脑互打暴露出五个问题：人多的集合点有车进不去，闲置的车占住装卸口，排队的矿车来回摇摆，目的地被封住时停在远处，部队停在门口和单格缺口里。修完后最长等待从 74 秒降到 22 秒。此前我说“最长等待不超过 18 秒”，只对当时的 24 局成立。

**2026-12-18　统一模式。** 一度按“只保留沙盒”删掉了遭遇战和故事任务，随后按你的要求恢复，并改用沙盒的规则、单位、素材和迷雾。新增电脑对手。

**2026-12-18　寻路超过 Modern。** 改为任意角度行驶，行驶途中可以随时换路线。Classic 和三种早期走法删除。

**2026-12-18　移植旧版。** 规则、动画、高清图和音效接入沙盒。

**2026-12-17 及之前。** T03、T04、T05 已由你验收，T06.1 完成。逐项记录在 Git 历史里：[阶段总表](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a/docs/phase-a/README.md)、[T03 日志](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a/docs/phase-a/T03-devlog.md)、[T06.5 中期报告](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a/docs/phase-a/T06.5-interim.md)。

T03 留下的 8 个问题：队尾等待、转弯、作业与战斗、多队互堵、存档回放、跨游戏对照这 6 项已处理，高清与实机负载归入上面的待测试，复杂地形的慢查询随单车规划器一起删除。
