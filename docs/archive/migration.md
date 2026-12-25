# 双版本开发与验收

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/migration.md)　·　[档案索引](./README.md)　·　[现行总表](../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

旧版修复继续留在旧仓库。新工程只接收经过验证的行为要求和独立实现。新模块未经测试前不替换旧版功能。两版使用不同的构建目录、资源目录和存档空间。

## 初始对照

| 旧版入口 | 首次检查结果 | 新工程验收 |
| --- | --- | --- |
| `game/Shell.cpp` 和 `data/forms.ini.pp` | PLAY 直接进入任务，现有 Story、Challenge、Custom 三类 | 先通过新 PLAY 层区分 STORY MISSION 和 SKIRMISH，再显示 Story 与 Custom |
| `game/missionlist.cpp` | 旧版的 21 张 M 系列地图被单人列表过滤 | 候选地图逐张验证出生点、经济、电脑和胜负，保留现有任务数据 |
| `game/terrainmap.cpp` 和 `game/Simulation.cpp` | 已有寻路和按步推进的模拟 | 新模块先单独验证可达性、改令和确定性，再比较玩家手感 |
| `game/sdl/hdsprites.cpp` | 参考版本清单引用 23 个 HDP 包，已核对 1,476 张图片的名称 | 用占位图先确定坐标、锚点和绘制层，再验证已提供的素材 |
| `game/sdl/host.cpp` 和 M 编辑器 | 已有自制任务挂载与 F5 试玩路径 | 保留兼容样本，新版以后单独实现导入、校验和试玩 |

这些是对参考快照的静态检查，实机基准待记录。旧版源文件、声音、地图、编译产物及个人设置不纳入新仓库。

## 模块顺序

以 [A04 技术设计书](phase-a/A04.md) 为完整实施顺序。[A05 流畅度与 PC 操作体验](phase-a/A05.md) 的 12 项任务随下表分批落实，各项分别记录实现与实机验收进度。

| 批次 | 验收目标 |
|---|---|
| T01 | 单车移动与指令回放。原生和参考实现已对照，旧版手感待验 |
| T02 | T02.1 视口已接入。作者于 2026-12-14 验收 [T02.2 单车试玩](phase-a/README.md)。插值、拖图、缩放和小地图已做自动验证。T02.3 通过 UX01 提供移动点选、框选、迷雾和编队，作者于 2026-12-14 验收[四车操作](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T02.3-play.txt) |
| T03 | **2026-12-17 已验收，T03.34 收尾。** 地面移动、混合车队、改令和离屏负载见[验收报告](phase-a/T03-modern.md)。[开发日志](phase-a/T03-devlog.md)中保留后续集成、优化和实机验证事项 |
| T04 | **2026-12-17 已验收。** [单厂、双厂和生产联合试场](phase-a/T04.md)完成采集交货、建造、供电、生产、集合与试场续局验证 |
| T05 | [山脊哨站 · 已验收](phase-a/T05.md)。四个场景覆盖 D03、状态机、步态、指令、可见性、经济与生产 AI、两路小队、任务胜负与续局。各种子记录和跨进程复验见报告 |
| T06 | [铜河渡口 · 待验收](phase-a/T06.md)。T06.1 已验收。三套移动规则、遭遇战全流程、编队与改键、显示和声音、存读档及回放。保留 T05 独立任务档。三套旧移动规则及其存档已于 2026-12-18 停用 |
| T06.4 | 暂停。保留独立的 [地形试场分支](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/36)，不加入本轮试玩 |
| T06.5 | [铜河渡口](phase-a/T06.5.md)。曾对照 Classic 与 Modern，现只保留由 Atlas 驱动的 Modern。支持本机旧项目画面、规则版本检查与存档回放 |
| T06.5 Sandbox | [自由沙盒](phase-a/T06.5-Sandbox.md)。64 × 64 双方手动控制。全兵种由 Atlas 调度，经济、视野、科技、作战与重演在同一局内运行。规则、动画、高清素材和音效按旧项目移植。使用 V6 存档，不读取更早的版本。无战略 AI |
| T07 | 自制任务导入、编辑器试玩和分批高清素材验收。对比首次入镜和缓存预热后的帧时间及脚底锚点 |
| T08 | 个人版验收。在干净的 Windows 环境中独立启动、完成一局、存读档、载入自制任务。记录同机操作对照、性能和回退方法 |

<details>
<summary>T03 各版本的实现与验收记录</summary>

- 作者于 2026-12-14 验收 [T03.1 四车通行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.1-play.txt)。已接入八方向路径、目标回退、指令队列、窄门预约和视觉过弯。
- [T03.2](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.2-play.txt)加入十二车会车与连续改令回归，作者已确认本轮版本。
- [T03.3](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.3-play.txt)接入单线程分步规划和取消，收到作者确认。
- [T03.4](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.4-play.txt)加入行进中局部改令，保留无关车辆的路线与通过时间，已由作者验收。
- [T03.5](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.5-play.txt)支持试验地图中途存档与恢复，已由作者确认。
- [T03.6](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.6-play.txt)加入八方向步兵、待机和脚步恢复，已由作者确认。
- [T03.7](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.7-play.txt) 提供 24 人会车、分流和等待统计，作者已确认。
- [T03.8](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.8-play.txt) 独立验证 500 人同时改令和单向窄门汇流，保留为四方向基线。
- [T03.9](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.9-play.txt) 提供八方向通行、跟车与视觉平滑对照，作者已确认。
- [T03.10](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.10-play.txt) 支持途中或停稳后重设东侧整队集合点，作者已确认。
- [T03.11](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.11-play.txt) 加入单选、框选、九组快捷键和分队改令。
- [T03.12](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.12-play.txt) 增加起步计时、密集停车区调度和小队预约复用。
- [T03.13](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.13-play.txt) 接入行进中局部改令、预约路线显示和密集出发备选路线。
- [T03.14](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.14-play.txt) 支持首次分队路线交接、入口前延迟切换、策略对照和寻路优化。
- [T03.15](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.15-play.txt) 增加长时间堵门时的备选路线、固定分队场景和逐车排队统计。
- [T03.16](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.16-play.txt) 加入就近让行、停车区分批发车、E 面板和新旧停车规则对照，作者已验收。
- [T03.17](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.17-play.txt) 支持已预约车辆连续改令、分队折返及 U 面板对照。
- [T03.18](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.18-play.txt) 增加连续改令的重试控制、停车距离和寻路开销对照，作者已验收。
- [T03.19](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.19-play.txt) 在独立 P3 试场验证 500 辆车共用一条狭道的双向通行、关闸和恢复。
- [T03.20](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.20-play.txt) 加入两侧各两条进路，验证入口临时封闭、改道、全停和清障后的恢复。
- [T03.21](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.21-play.txt) 加入四组车数与出发时间对照、连续封路和同向过门间隔。
- [T03.22](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.22-play.txt) 调整四组试场的汇流顺序，支持同一车辆的旧版与新版回放对照，作者已验收。
- [T03.23](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.23-play.txt) 调整拥堵时重新起步的时机，增加逐车起停统计和最近 8 秒的行驶记录，作者已验收。
- [T03.24](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.24-play.txt) 支持点车、跟随和对照同一时刻的行驶轨迹，作者已验收。
- [T03.25](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.25-play.txt) 加入 P3 框选、追加、十组编队与组内跟随，作者已验收。
- [T03.26](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.26-play.txt) 加入编队等待、过山口与到达时间对照。
- [T03.27](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.27-play.txt) 允许选中尚未进山口的车，右键指定出口一侧的集合点。
- [T03.28 至 T03.30](phase-a/T03-acceptance.md) 补充预览、动态路障、带路障的续局、10,000 步回放与独立驾驶试验。
- [T03.31 至 T03.34](phase-a/T03-modern.md) 提高要求，加入对照规划器实测、通用障碍地图、混合车队与 1,000 单位负载。

</details>

## 每项验收要记录的内容

记录参考提交、新版提交、地图版本、输入序列、预期结果、实际结果和允许的差异。寻路可比较可达性及合法步数，无需强制两种算法选择同一路径。涉及 A05 的改动还要分别保留已解析命令回放和屏幕操作记录。前者验证逻辑一致性，后者检查选择结果和反馈时延。只有独立测试和实际操作都通过，才能将该项标记为已迁移。
