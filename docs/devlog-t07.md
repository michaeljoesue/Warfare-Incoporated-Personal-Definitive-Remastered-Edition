# 首轮 T07 开发日志 · 2026-12-24 至 26

[返回总日志](devlog.md) · [重启以后的路线](t07-restart-roadmap.md) · [原始逐轮记录与构建编号](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/fcbf63dfeb7e6dd7451b7782ead0e0179245b533/docs/devlog-t07.md)

> [#95 建起和售卖](devlog.md#r5-d25) · [#92 四栋 T06 接入](devlog.md#r3-92) · [#91 T04 历史对照](devlog.md#r3-91) · [尚未完成的工作](t07-r1d-residuals.md#open)

本页解释历史代码与试验编号。首轮的 T01 是建造厂和发电厂双楼。后来的四栋 T01 使用不同输入、运行格式和证据。旧数据可以复现当时的问题，本轮四栋的四向三态另有[实测证据](t07-r3-review.md#pr92)。

## 第一轮实际做了什么

| 当时的阶段 | 交付与边界 |
| --- | --- |
| [#73](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/73) · T07 | 将战场与 Replay 的昼夜、地面细节、受光、交火和轨迹接入现有游戏。首轮曾保留固定与动态光照切换 |
| T07.1 | 四向加载、可配置灯具、机械独立运动、前景和门口层、无损压缩和重复帧引用。旧格式 8 个内置组外可再声明 24 个回路 |
| T07.2 | 选址时滚轮旋转，取消 R 和 Shift+R 旋转，保留维修与旧回放解释。兵营双出口与车厂通道支持让位、堵口等候和已付款放行 |
| [#74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) · T07.3–6 | 接地与太阳投影、局部深度遮挡、挂点粒子与受光、离线净空测量。[引擎记录](t07-3-6-acceptance.md)区分合成反例与实际双楼 |
| 双楼入场 | [玩家视角复查](t07-t01-in-game-review.md)暴露灯效、占地、夜色、影子、材质与焊光问题。取消 Classic 固定光照，保留缺素材回退 |
| T07.7–10 | 重校灯组、WI7C 索引及跨帧复用、地坪与挂点位移、带高度的投影列 |
| T07.11–14 | 调整昼夜材质、预滤、焊弧和烟，回到三地表验证接地。见[双楼实测](t07-14-in-game-review.md) |
| [#75](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/75) · T07.15–18 | 增加地面细节、固定与运动层分开投影、三档过渡、焊点与烟流和紧凑上传。见[同版实测](t07-18-in-game-review.md) |
| [#76](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/76)、[#77](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/77) | 先补[缺失的历史记录与检查](documentation-audit-pr75.md)，再将旧焊灯推算和实测挂点分开计数。要求每个工作焊嘴仅发一束，停工无残光 |
| [#78](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/78) 至 [#82](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/82) | 回查原有 21 项观感、光影与材质差距，讨论离线响应与实时计算的分工，补充 [OpenD2K 对照](opend2k-comparison.md)。这组提交以分析与方案为主 |

## 后续如何处理旧版要求

- **保留**　Atlas、四向玩法、门口放行、机械分时钟、材质与几何输入、光照开关、软件回退、存档及回放。仍要在当前累计游戏验证。
- **重做**　输入改按实际母版检视和清单锁定。原先用固定灯位、颜色阈值或单一截图判定的项目改成同姿态开关对照、运动片段与游戏事件核查。
- **撤回**　旧版母版打包规则和五份交稿文件不作为当前必交物。WI7 兼容代码、旧资源、临时造型和新四栋样件的用途分开说明。
- **延期**　原 T07.19 装配及破坏并入 R5，T07.20 整局对照转入 R6 提案。没有把工作循环记成真实施工。

## 能复查的历史证据

下面是 #73 当时的验收条件，数值只对应初代包。

| 项目 | 结果 |
| --- | --- |
| 云端验证 | 规则与内存安全、T03 车队对照、Windows 构建均通过。Windows 规则、对战、窗口测试 3/3 通过，独立目录重跑的 22 张截图一致 |
| 生产和出入口 | 两类建筑四向测试通过，覆盖侧通道、无处让位、敌方堵门、已付清后资金归零、存读档和恢复。两组满队列均出兵 50/50，旧兵营重复生产通过 |
| 操作和录像 | 正反滚轮、系统反向滚动、小数步进、旧键禁用、维修键及旧录像按键解释通过。含两次旋转的录像保存到磁盘后重新加载，回放终局一致 |
| 寻路和负荷 | T03 完成 84/84 个固定及 60/60 个随机场景。1,000 单位负荷测试运行 80 刻，碰撞和存档检查通过 |
| 地图和长局 | Glacier Pass 36 单位 1,072 刻到达，最长等待 226 刻。Delta Reach 17 单位 466 刻到达，最长等待 81 刻。Glacier Pass 追加 14 局全部结束，其中 8 局四人对战，14 局最长等待 266 刻 |
| 本机验证 | 离线 ZIP 逐项校验 2,015 个文件，含 2,005 个运行素材。硬件和软件渲染、素材扫描、窗口及回放检查通过。导入工具 7/7 通过，通用规范示例用合成数据验证 |

首轮曾出现 12 人只送出 11 人、旧兵营重复生产延迟，Glacier Pass 四人种子 3 也曾达到 75,000 刻上限。修复扩大了空位选择范围，并调整默认集结位置。原测试时限不变，最终该局在 30,948 刻结束。

后续回归重点见[错误档案](../quality/ERROR-REGISTER.md)和[当前残题](t07-r1d-residuals.md#open)。
