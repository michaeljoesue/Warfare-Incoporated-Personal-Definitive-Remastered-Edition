# 项目开发总表

2026-12-29　·　**T07 · R3 四栋已接入，高负载与视觉评审继续**　·　[返回目录](README.md)　·　[开发日志](devlog.md)

[路线与验收](t07-restart-roadmap.md#stages)说明各阶段任务。[实测与残题](t07-r1d-residuals.md)区分已合并、分支可测和待评审。[素材交接](t07-next-rendering-and-art.md)按母版、转换和游戏实际覆盖分别记录。

## 立项至今

按 [A04](archive/phase-a/A04.md) 的系统分工追踪实现。曾在独立试场通过的功能，还要看现行累计版本是否仍保留。当前操作以[玩家手册](player-guide.md)为准。

| 阶段 | 留在累计版本里的成果 | 范围与证据 |
| --- | --- | --- |
| 立项、T01 | 独立的固定步长模拟、网格移动与可重复验证 | [旧版基线](archive/phase-a/A01.md) · [迁移顺序](archive/migration.md)。不再单独交付旧试场 |
| T02 | PC 窗口、镜头、框选、移动单位点选与可见性 | [原阶段表](archive/phase-a/README.md) · [当前窗口测试](../tests/front_smoke.cpp) |
| T03 | 八方向 Atlas、编队通行、跟随、改令和拥堵处理。兵种与矿车共用 | [原始验收](archive/phase-a/T03-modern.md) · [主线同场复验](modern.md)。固定 84/84、随机 60/60 完成，仍需长局观察 |
| T04 | 采矿、存储、交货、计费、建造和生产 | [早期经济验证](archive/phase-a/T04.md) · [现行生产规则](sandbox.md)。堵口与付款分别验证 |
| T05 | 单位命令、战斗、巡逻、护卫和视野 | [原始场景](archive/phase-a/T05.md) · [当前规则测试](../tests/basin_test.cpp)。历史任务没有全部保留 |
| T06–T06.5 | 菜单、存读、Replay，采矿、科技、战斗与建造接入同一沙盒 | [原计划](archive/phase-a/T06.md) · [T06.5 交付](archive/phase-a/T06.5-interim.md)。T06.4A 跳过，故事与自定义任务仍仅有菜单入口 |
| T06.6–T06.8 | .map、三地表、昼夜、三建筑、出兵及整合修复 | [中期总结](midterm-T06.8.md)。地形仍由程序生成，旧兵种和内置回退沿用原逻辑 |
| T06.8 后至 #72 | 三张 64×64 遭遇战图、电脑对手、颜色与组队、完整回放、交通和交互修复 | [手册](player-guide.md) · [对局回归](../tests/match_test.cpp)。旧战役没有因此恢复 |
| T07 首轮 · #73–82 | 四向规则、机械分层、灯光、出入口、太阳投影与双楼实测 | [首轮成果与撤回的提案](devlog-t07.md)。保留累计玩法，重查视觉退步 |
| R0–R1 · #83–87 | 回退包、临时地表、混合光照、四栋专项和定稿 T01 复验 | [阶段证据](README.md) · [转换工具](relight-tools.md)。四栋新材质限 0° 完好态 |
| R2 · [#88](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/88) | 统一地表、建筑与人车局部受光，六页设置、错峰施工和上传优化 | 已合入 main。[实机操作](t07-feature-switches.md)需区分普通画面和带四栋素材的入口 |
| R3 · [#89](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/89)、[#91](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/91) | 四栋 T04 四向三态、摆放预览、备用焊接、尾迹、材质与光路复用、出车提示避让 | 已合并。参见[同包复验](t07-r3-review.md#pr91)及[性能、动作和设备待办](t07-r1d-residuals.md#open) |

<a id="pc"></a>

## A05 的 12 项 PC 体验任务

原始目标见 [A05](archive/phase-a/A05.md)。以下表格把已验证的部分与缺少证据的部分分开。只有能追溯到当前实现或测试的内容列入现况。

| 编号 | 原始目标 | 已具备或已测 | 待验证与限制 |
| --- | --- | --- | --- |
| A05.01 | 固定步长、插值 | 模拟每 80 ms 更新。暂停、回放逐步与跳转有[测试](../tests/front_smoke.cpp) | 不同刷新率下的持续输入与到达步对照 |
| A05.02 | 视口和选择 | 多窗口布局、点选、框选、可见性已接入[输入层](../src/client/basin_input.cpp) | 150% 系统 DPI、多屏边界和高速移动误选率 |
| A05.03 | 帧同步与慢帧定位 | [窗口启动](../src/client/front_main.cpp)请求垂直同步。分开计时模拟、读取、上传、投影、粒子及提交 | 早期百车第 116 帧提交 42.813 ms。[修复后的同机复测](t07-r1d-residuals.md)另列。尚未验证逐次输入到显示延时 |
| A05.04 | 平移、拖图、缩放、小地图 | 小地图子像素移动。T01 固定帧横移 8 像素并复位，两路径各自零差异 | 低速斜移、地图边缘和多 DPI 连续操作 |
| A05.05 | 解码、缓存与上传 | [材质层](../src/client/surface_light.cpp)保留裁剪矩形，缓存 192 MiB。三张 1024 图第二帧零重读 | 预取仍在渲染线程。未完成后台解码、严格上传限时与物理冷盘对照 |
| A05.06 | 步兵步态与换向 | 已有[动画读取](../src/client/basin_art.cpp)、出门和移动时序 | 逐兵种复核八向六帧、支撑脚、堵停和转向衔接 |
| A05.07 | 车辆转弯和起停 | [车辆与移动](../src/fleet.cpp)及画面插值可用，转向与跟车有历史对照 | 视觉缓动开关的逐刻对照及贴墙穿角仍需专项验收 |
| A05.08 | 指令预览与反馈 | 选址预览、订单可用性、混选和修理有回归 | 动态光标每个状态、拒绝原因和预览一致性 |
| A05.09 | 编队和按键 | [现行快捷键](player-guide.md#keys)、数字编队和设置持久化 | 全键冲突、槽位复用及所有选择偏好的组合 |
| A05.10 | 现代移动和群体避让 | [Atlas](../src/atlas.cpp) 与[对局路径](../src/basin_route.cpp)已集成，固定与随机队列均通过 | 山口、基地死角和反复改令的长局互锁风险仍跟踪 |
| A05.11 | 同屏压力 | 1,000 单位模拟 80 刻，另测[四栋与 500 车、四厂错峰](t07-r1d-residuals.md#views) | 千单位模拟不代表千单位渲染。持续改令、长时间新素材入镜及多机待测 |
| A05.12 | 旧版实机与选项评审 | 已做 [OpenD2K 车队对照](modern.md)、双楼历史测量和[四栋逐项对照](t07-feature-switches.md) | 仍需旧游戏与当前游戏同机实测，区分纯视觉选项和影响玩法的选项 |

## 仍需跟进

- 实机画面与性能按[四栋问题清单](t07-r1d-residuals.md)逐项复测。四座建造厂错峰和四种建筑同场是两种负载。
- Glacier Pass 与 Delta Reach 的长局通行保留种子、指令、最长等待和录像，按[车队对照](modern.md)区分固定测试和实战。
- 正式高清地形、任务、编辑器和 T08 发行验证待另行安排。早期 T02 移植计划只作历史参考。
