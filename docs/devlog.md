# 开发日志

<a id="r5-t10"></a>

## 2027-01-01 · [#96](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/96) · T10 四栋与规则 11

- [本版复验](t07-r1d-residuals.md#r5-96)包含四向三态、装配与回收、三图回放、500 车同场和 45 场电脑对抗。[未结问题](t07-r1d-residuals.md#open)按帧时、通行、实物和观感区分。[文档核对](markdown-inventory.md)扩大到所有跟踪 Markdown 和两份随包说明。
- 修复战场统计和切换建筑组的标题仍写 R3。启动与切换共用标题。FOUR 的战场上沿按实载版本显示，四栋同版时仅列一次，混合批次保留四个值。Y、G、B、W 仍为绘制数。

- [遭遇战电脑](devlog-skirmish.md)沿用 T03 和本局的资金、出入口、科技及战争迷雾。规则 11 更新决策，普通存档按新版续玩，录像 10 及更早维持原行为。
- [四栋入口](t07-feature-switches.md)读取同批的四向三态和四份装配库。母版锁定后单独生成几何、材质与 241 个姿态，按模拟刻和刻内时间选样。起建和回收共享正常结构，灯、工作机构和排烟在过渡期停用。公开版沿用内置画面。
- [规则 10](t07-generator-and-environment.md)使建筑在建起完成前和开始售卖后退出电网，停止生产和放行。加工厂赠车等到完工。规则 9 录像仍按原并网时点重演。第 49 刻受击、完工按 HP 分态、售卖成功才结算和击毁不退款继续适用。
- 首轮检查发现原测试在兵营未完工时训练、加工厂落地时就查找矿车。改为分别检查停机和完工两侧，电脑也会等待在建加工厂的赠车。对照[验收与残题](t07-r1d-residuals.md#open)区分母版校验、转换读回和实机结果。
- 四方 Glacier Pass 种子 4 出现步兵在炮塔和矿车旁等候 542 刻的反例。试改找矿让位后仍是 542 刻，已撤回。该格西、北是岩壁，南侧炮塔封路，东侧是友军矿车。规则 10 改由电脑在建塔前检查邻格，避免把路口压到只剩一个出口。保留原 T03、玩家摆放、旧录像选址及 500 刻门槛。规则 10 复跑最长等待 283 刻，规则 11 同种子为 365 刻。
- 规则 11 的电脑在推进或接近目标受阻 30 秒后，若未交火、没有后续路点且可找到合适侧翼，会经现有寻路系统重选集结点，保留进攻目标和实际等待计数。旧规则保持原行为。
- 第二轮为 T10 增加可选的装配投影缓存。按原相机与 241 个姿态离线计算材质、法线和地面高度列，保留实时环境、光照与队色。正反向应用同一份差分，显卡合并上传变化范围和遮挡蒙版，缺缓存仍能实时计算。见[复验步骤](relight-tools.md)。
- 本机 T10 检查发现灯已熄灭时诊断仍显示停机前的原始数值，已隔离这部分读数。新增单栋、三栋同建和四栋同售的连续动作检查。

**2026-12-30 · T07 R5 · [#95](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/95) · 规则 9**　[当前残题](t07-r1d-residuals.md#open) · [实测](t07-r1d-residuals.md#d25) · [项目进度](roadmap.md) · [路线与要求](t07-restart-roadmap.md#stages) · [素材交接](t07-next-rendering-and-art.md)

按日期与合并次序倒排。后续改变规则时，旧记录保留当时适用的版本。

<a id="r5-d25"></a>

## 2026-12-30 · #95 合入建起与售卖受击规则 D25

- 两段仍各 50 刻。攻击、强制开火和沙盒 DAMAGE 均可扣血。血条与面板显示真实 HP，正常受袭会报警。建起期间不能出售，售卖中继续保留占地和出口。
- [建起和售卖](t07-generator-and-environment.md)只读取正常姿态，包含受损建筑发起的售卖。中途不换损毁材质，不延续战损烟火。完工时低于一半生命显示损毁，恰好一半显示正常。缺动作时使用同方向正常成品渐显、渐隐。
- 致命伤立即中止动作并按普通战斗击毁处理。售卖失败不退建筑、队列或待出门单位款。成功出售的金额与时点不变。正常存档沿用 BASIN-16 时间字段。新录像规则为 9，规则 8 的旧录像保留保护判定。
- [ae8bbba6 云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52710201912)通过。四栋 T06 同版实机覆盖两个渲染后端、四向与 32 张阶段对照图。三张地图共运行 9,600 刻，存读、跳转与回放终点一致。[实测边界](t07-r1d-residuals.md#d25) · [复验方法](relight-tools.md#r5-controls)。
- [本轮文档核对](markdown-inventory.md)同步了 BASIN-16、录像输入上限、已付款单位和出口说明。现行规则、已修问题和待复验清单分开维护。最后的文档整理不改变程序逻辑。

<a id="r5-95"></a>

## 2026-12-30 · [#95](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/95) 既有素材修复与回归（D25 前）

- 桌面窗口自检从当前显示器独立取得工作区、缩放与像素密度，同时断言能放下和必须回绕的两种情形。原断言写死了虚拟小屏的结果。清理材质、地图、调度与测试中的重名和类型转换警告。
- 载入四栋时并行准备既有单位、材质索引与地形。跨局只复用检查通过的资源，重置动态投影、灯光、烟尘和单位编号相关状态。换地图、重新开局和设备重置分别核对。
- 软件渲染按行并行合成投影、地面灯光、车灯、材质和天空。仅在支持的窗口表面直写，保留原缩放和遮挡路径。原尺寸车辆复用静态缩放结果，按当前遮挡与透明轮廓合成补光。斜车辙恢复 SDL 覆盖规则，小地图按相同亚像素覆盖和单位顺序绘制。成组车辆按行合成，每次绘制保留独立灯光及可见范围。
- 向后出车且靠近视野顶边时，READY 在有空间的一侧避开厂房，放行框不动。四栋调试计数移出地图。纯文字信号不再触发整屏前景混合。
- [分项结果和仍需复核的边界](t07-r1d-residuals.md#r5-95) · [复现入口](relight-tools.md#r5-controls) · [车队对照](modern.md)。此轮以 90c3dca1 为测量基准。Atlas 调度、光向、焊弧供电和 50 刻时序保持不变。受击规则见[后续 D25](#r5-d25)。

<a id="r5-94"></a>

## 2026-12-30 · R5 建起和售卖规则合入主线（规则 8，受击已由 D25 更新）

[#94](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/94) 接续 #93，按[决定 D21–D23](../quality/DECISIONS.md)统一沙盒、遭遇战与电脑行为。游戏实测对应 [64fe5300](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/64fe530076ade7b2b70b4e36f89349db61e0ad2a)，其后的合并整理只改 Markdown。[规则、车队与 Windows 检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52687182180)通过。

- 首次加入独立 50 刻计时、建起禁售、延迟结算和出口释放，阶段快照使用 BASIN-16。旧规则 8 保护两段中的建筑。D25 已替换该条款，旧录像继续按规则 8 重演。
- 当时使用合成动作和 T06 成品材质检查窗口、存读、售卖及回放。[原始测量](t07-r1d-residuals.md#r5-94)保留失败案例与负载条件。

<a id="r3-92"></a>

## 2026-12-30 · #92 四栋 T06 接入与 #93 文档同步

玩家指定接入最新母版并以母版场景的世界方向为准。基于 #91 的主线，四栋清单共 3,239 项，通过两次输入锁复核。四份正向完好库和 44 份追加视图已分别转换读回，每份三档。保留原有占地、生产、门位、停焊条件与回放时钟。按玩家后续指示，[#92](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/92) 已合入 main，合并点 [decabbee](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/decabbeee928b1d18aa57dae64586f1d4fb4afd8)。

- [建造厂专项](../tools/r1a/Review-R1B.ps1)和[四栋专项](../tools/r1a/Review-Sites.ps1)均按 T06 识别实际载入版本。留存的 T04 仍按旧批次检查。
- [转换入口](relight-tools.md)按综合页对应的校验记录和四份独立摆放数据选版，拒绝混批。正式游戏按建造厂摘要一次性选择其余三栋、视图目录、灯路及光照路径。
- 地形场景上北下南，黎明从东侧、正午从西偏南、黄昏从西侧入射。建造厂晨昏金属反射跟随场景。发电厂损毁态按独立脱落门板的材质表更新粗糙度与金属度。完好门与密封条不变。
- [实测程序和结果](t07-r3-review.md#pr92)覆盖四向、三态、三档、八色、两段施焊、过门存读、画面复用与 500 车。首次入镜和软件高倍率仍有慢帧，两小时模拟只抽查渲染。[残课题与关闭条件](t07-r1d-residuals.md#open)按下一轮验证顺序排列。
- [#93](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/93) 在 `206347d` 合并，更新了操作手册、实景光向、转换文件名和质量检查。历史开发阶段 T06 与本批四栋母版 T06 分开记载。原始实测和私人素材仅存本机。

<a id="r3-91"></a>

## 2026-12-29 · R3 四栋渲染、出车与持续负荷

[#91](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/91) 从 #90 主线继续，按玩家指示合入 main。实机程序 [db5e38a1](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/db5e38a161b70dc7d576967ea030ab5ab615573c) 使用 #89 同批四栋 T04，后续提交只整理文档。[四栋批次](ACME-T07-AUDIT.md) · [程序云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52520677097) · [逐项实测](t07-r3-review.md#pr91)

- 活动部件、发光面和轮廓分开更新。同帧合并已准备好的材质上传，软件渲染按变化区域维护副本。雾区和建筑遮挡变化时重查地面光路。人车深度只查与建筑相交的区域。
- 逐帧检查发现车辆刚出门时血条盖住 READY。提示改按车辆实际过门高度避让。放行方框仍标记出口，生产、扣款、Atlas 寻路、存档和回放规则没有改变。
- 四栋交互、整图重绘、异常输入、普通游戏与持续模拟已复查。建造厂有资金时断电保留一束焊弧，缺资立即熄弧。合并不代表整局画质或所有负载已验收。

**#91 当时的跟进**　100% 车流、四厂错峰与软件放大的慢帧需继续复现。新批次测量见[#92](t07-r3-review.md#load92)。低负载复测与首轮数据同时保留。动作、光影、设备与实战的待办和关闭条件统一见[残课题](t07-r1d-residuals.md#open)。本机原始报告按程序提交和四栋批次索引，公开仓库只收录复验结论。

## 2026-12-29 · #90 全库 Markdown 回查

[#90](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/90) 补入[兵营交付](barracks-dispatch.md)、[T07 初次接口和出口](t07-0-2-acceptance.md)、[三栋专项](t07-r1c-specialists.md)、[同场及定稿复查](t07-r1d-review.md)、[环境与车队](t07-r2-review.md)和[T04 帧时](t07-r3-review.md)。修正存档版本、转换示例和本机交接停在 #84 的问题。旧路线图保留查阅入口。

仅文档变更，合并点为 [01c29ff9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/01c29ff94506cfed9ba3dd80a2a1ce9166e116d1)。复查依据为 G03、G18–19、G33–35 和主线 #89。保留旧版数据、当前未通过的样本及玩家待评项。原始附件与公开结论的去向见[文档核对表](markdown-inventory.md)。

## 2026-12-29 · R3 四栋 T04 与建造厂负荷复查

PR #89 接入同批四栋的四向、完好、受损和废墟视图。建造厂施工时焊弧有备用电源，停电关闭常规入口灯，缺资停工立即熄弧。两段焊接都增加了四向、两种在役状态下的断电和同时缺资检查。复验脚本从装载记录和数据校验值识别实际版本。

软件绘制按建筑分别保存最近的着色结果，核对材质、受光、灯具与局部遮蔽后复用。地基只复用未变的土层，太阳、运动投影和可见性仍逐帧更新。机械部件复用更新范围，保留深度判定。仅限渲染与复验，不改生产、经济、寻路和回放规则。实机表现须在同一解压包核查，公开构建不附私人素材。

**同版复查**　[429265fe](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/429265fe19ab8b4b80700759a08a361b19e0200f) 修正暂停编辑导致的旧损伤挂点残留。原来在同一模拟刻先受损后复原，会将已撤销的烟气和火花带到后续画面。独立场景与完整矩阵从 5 张年龄帧不同变为共同 97 张相同。正向检查另证实真实跨刻的短尾迹不会被暂停抹掉。四栋 T04 的出入口、方向、色彩、焊弧与余下负荷问题见[实测表](t07-r1d-residuals.md#views)。

**2026-12-29 合并**　[#89](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/89) 已合入 [main 的 c486cf17](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/c486cf1777bac4d150af218c1c95b5bf3486e39f)。合并树与通过[三项云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52501612716)的 429265fe 一致。原写实路线的重复页面已归入[现行路线](t07-restart-roadmap.md)和[建设方案](t07-generator-and-environment.md)。正式地表、连续建设损毁仍待后续。四厂、混合车流、软件放大与视觉评审继续跟踪。私人运行素材不随仓库发布。

### #89 期间的文档整理

按游戏开发和母版制作两条记录交叉核对，保留各版实测边界。原写实评估中的环境目标、灯效编号和建设方案分别归入[路线图](t07-restart-roadmap.md)、[问题对照](t07-lighting-topics.md)和[发电厂小样](t07-generator-and-environment.md)。母版检视与游戏实际加载分别登记。已交付的程序和素材保持原样。

## 2026-12-28 · R2 合并与 R3 四栋接入

**R2**　[#88](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/88) 已合入 [main 的 d53d2fe1](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/d53d2fe1a28845b666b211bc207e91e857de05d8)。统一临时地表、建筑与环境受光，加入六页画面对照。根据真实接收对象、关门重载和连续录像暴露的问题，修复遮挡身份、暗部、生产重载、四厂错峰、上传与车队绘制。游戏端按三态重建建造厂遮挡映射，保留源文件引用问题。[合入前的分版证据](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/fcbf63dfeb7e6dd7451b7782ead0e0179245b533/docs/t07-r1d-residuals.md)

**R3 首轮**　[#89](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/89) 开发初期。初版对照发现游戏晨光、夕照与四栋检视方位相反。旧检查也默认了错误方向。统一时钟、光向、曝光与分时饱和度，局部发光单独叠加。修正雪面重复暖染、斜射照度不足和日落回升，给正向完好态摆放预览接上四栋材质。新增两个施工姿态的晨昏实测。

[本轮验证版本 fcbf63df](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/fcbf63dfeb7e6dd7451b7782ead0e0179245b533) · [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52231685708) · [同版实测与限制](t07-r1d-residuals.md#checks)。

### #89 · 四向与损伤状态联调

扩展定稿四栋的转换、读回和场景选择。可选完整视图目录按建筑、方向、状态绑定，整组核对后再启用。保留四份正向样件和旧档回退。校正夜间雪地、金属反射及软件自动档。加入预览、受损、废墟与方向反例。程序的复验范围与玩家画面验收分别记录。

### R3 · 方向与出入口复验

兵营和车厂按各自受损挂点发烟、按供电控制破损电火花。增加按实际材质尺寸、阵营色、爆炸消散后的废墟及四向出入口进行检查的选项。完好与受损两组均在真实付款、堵口、放行、跨门、关门时复核存读。

### R3 · 确认实际加载范围

启动和从选项切换 FOUR 时都按实际加载结果显示视图范围。正向样件与四向三态完整包分开标识。四栋预览按四个方向转回原位，复查取消、投影、局部灯和施工计数。

### R3 · 出入口、地表投影与软件渲染复查

训练进度与血量按门向布置。投影按地面子格记录覆盖，避免将细杆的一个采样放大到整个阴影格。软件地表与材质复用均保留直接绘制对照。补充独立遮挡映射重发工具、两段焊缝、多方向工况、移动雾边和长时模拟检查。模拟时长与实际连续渲染时间单独报告。

**本轮复验**　[c373f9b8](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/c373f9b8b289a6e95d1fa9725a45554b8215af98) · [云端检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/52247367841)。结果按[T01 历史实测](t07-r1d-residuals.md#t01-历史对照)记录。只使用四份 T01。原始遮挡表保留，[独立修订副本](t07-next-rendering-and-art.md)通过严格核验。本节数据限定在上述程序。后续 [T04 接入提交](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/976af999252949690a4df588c22790ef9c2ab52c) 的单独复验见下文。

## 2026-12-27 至 28 · 四栋同场及定稿复验

| 合并 | 范围与变化 |
| --- | --- |
| [#84](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/84) · `249932a` | R1-C 接入发电厂、兵营和战车工厂各自的机械、供电、灯具及门口状态。R1-D 将四栋放在同一场景，比较画面、连续运动、帧时与包体。首批仅 0° 完好态 |
| [#85](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/85) · `30b431e` | 纳入[通用工具、读回与复验说明](relight-tools.md)。私有输入、校准值和实测附件独立保管 |
| [#86](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/86) · `a792e92` | 整理文档和两份随包说明，明确旧实验命令与正式分期各自的含义 |
| [#87](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/87) · `17499de` | 四栋以新 T01 独立发布。R0 重新锁定，R1-A 两次转换核对，R1-B/C/D 回到同一游戏复查。首次评审用的四个制作号不再代表当前输入 |

## 2026-12-26 至 27 · R0 与 R1-A/B

| 过程 | 交付和决定 |
| --- | --- |
| R0 初次盘点 | [还原旧效果](t07-r0-baseline.md)，分清回滚母版、原游戏资源和历史运行包。列出 21 项需要保留或解释去向的效果 |
| R1 预研 | [T55 建造厂小样](t07-r1-study.md)比较两条路线。先[升级临时地表](t07-r1-terrain.md)，提供能看出材质与遮挡差异的场景 |
| R0 补齐 | 新母版替代试制输入。[重建四栋基准](t07-r0-refresh.md)，记录检视引用、清单、三份可启动回退和性能样本 |
| R1-A | [离线转换和独立读回](t07-r1a-converter.md)。校准锚点、姿态和三档缩小，保留错版拒绝和微小焊芯反例 |
| R1-B | [T69 同局对比](t07-r1b-sandbox.md)后选用混合光照。分别修复[焊点移动跳变](t07-r1c-hybrid.md)、[缺资残光和投影](t07-r1c-lighting.md)，再用 [T71 实机复查](t07-r1c-acceptance.md) |

[#83](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/83) 合入 `b2d1f88`。当时的 `R1-C` 命令和文件名指建造厂混合试验，后按玩家确定的分期归入 **R1-B**。正式 R1-C 要做另三栋，R1-D 要验证画质、动态录像、性能和包体。曾把建造厂性能收尾当成 R1-D，已纠正，见 [D14–D15](../quality/DECISIONS.md)。

## 2026-12-24 至 25 · 从参考录像到双楼试验

起点是玩家看过 [EU Faction](https://www.youtube.com/watch?v=4I4YMB_Oyyw) 后提出的三个问题。三维母版导出的二维精灵如何获得实时光影，精灵要增加哪些数据，游戏规则是否需要改动。由此确定固定视角 2.5D 路线，保留现有模拟、Atlas 寻路、生产和回放。母版提供材质、几何、动作与角色信息，游戏按状态计算光照、遮挡和特效。

[首轮里程碑](devlog-t07.md)覆盖 [#73](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/73) 至 [#82](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/82)。[#73](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/73) 加入动态受光、可配置灯具、四向选址和出入口。[#74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) 将投影、粒子、地坪和双楼实物接入战场，撤掉 Classic 固定光照。[#75](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/75) 继续做机械投影、材质缩放和烟焊，[#77](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/77) 修正实测焊点检查。

**重启的原因**　在双楼评审中，玩家发现原有灯光节奏、占地利用、夜间可读性、投影、边缘和焊接观感退步。接口存在、单项自检通过和玩家在游戏中实际看到的结果曾被混为一谈。旧素材标准随后撤回。选择保留引擎基础，重新建立动态基准与累计验收。

## 更早的开发记录

[立项至 T06.8](devlog-early.md) · [遭遇战、回放和车队](devlog-skirmish.md) · [早期计划索引](archive/README.md) · [首轮 T07](devlog-t07.md) · [本次整理前的逐轮日志](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/fcbf63dfeb7e6dd7451b7782ead0e0179245b533/docs/devlog.md)
