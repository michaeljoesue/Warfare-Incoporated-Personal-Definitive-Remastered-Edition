# 开发日志 · 遭遇战、操作与回放

## 2027-01-01 · [#96](devlog.md#r5-t10) · T10 与电脑规则 11

- 新局沿用同一套施工、生产、并网和战斗逻辑。电脑将正在建起的功耗计入计划，实际电表仍等到完工才变。停机期不放行，已付清待出门的矿车和加工厂赠车都计入供应。缺钱时先处理可取消的生产投入。
- 工厂选择合法朝向，集合点避开门口和卸矿区。已付清的订单受阻时电脑会调动自己的驻守单位，行走、占格和让位仍由 T03 与原出入口负责。
- 使用可见情报选取突袭兵目标，优先拦截接近基地的占领兵。资金和兵力允许时生产占领兵，基地受威胁或富余发展时准备移动总部，空地不足时重新选址。没有免费单位、额外电力或瞬移。
- 回归包含旧策略、同盟、视野、接管、部署、补电、生产和放行。正式地图覆盖三档资金、矿石重生、变更出生位、单挑、自由混战及组队。[对局汇总及限制](t07-r1d-residuals.md#r5-96)记录全局与同机窗口样本。
- Glacier Pass 四人种子 2 的步兵推进受阻，简单对困难种子 1 的占领兵直接接近目标也会长时间停滞。规则 11 允许符合条件的单位先转向开阔侧翼。等待计数保留到真正移动，原指令排在侧翼位置之后。反例检查占领兵绕行后能完成占领。保留原有 T03、命令队列、战争迷雾和严格小于 500 刻的检查。

> [#64 的六组零余额、十五组出售与三图连续训练](barracks-dispatch.md) · [四向堵口与让位的变化](t07-0-2-acceptance.md)
> 旧 T04 的车厂提示、读档放行和 500 车模拟见[#91](t07-r3-review.md#pr91)。四栋 T06 后续验证见[#95 工程复测](t07-r1d-residuals.md#r5-95)和[规则 9](t07-r1d-residuals.md#d25)。长局拥堵仍在[跟踪](t07-r1d-residuals.md#open)。

2026-12-22 至 23 日的大厅、战场、出兵、录像与交通复查。拥堵和帧时记录按各自提交解读。

[返回开发日志](devlog.md) · [阶段总表](roadmap.md) · [现行操作](player-guide.md)

## 2026-12-23 · main [a697134](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/a697134bc7bb8aae9b3a7461b750a40af31d1d86) 与历次 PR 复核

**该次主线已合入 [#70](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/70) 和 [#71](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/71)。** [该版主线检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51191777997)全部通过，覆盖规则与内存安全、车队对照及 Windows 构建。Windows 沙盒、对战、窗口测试通过 3/3。本节记录主线结果，下方各次试玩包、性能测量和已知问题按当时的版本保留。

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

**两组绘制数据的测试条件不同。** 当时的主线用合成 CY02 素材对照局部与整帧重算，192 帧像素全部一致，平均耗时分别为 7.4 和 11.4 毫秒。下表来自 [原实测记录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/22c4592a3202d8f0cb9317044b9f6cf01728e7fd)与 #69 随附日志，使用真实素材、1440×900、单线程软件渲染，计量每次画面变化的绘制耗时。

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
