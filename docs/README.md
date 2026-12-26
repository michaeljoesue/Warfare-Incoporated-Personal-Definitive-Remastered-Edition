# 开发与试玩文档

**T07.18 已合入主线**　[当前进度及 12 项 PC 体验计划](roadmap.md) · [开发日志](devlog.md) · [#75 合并后检查](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51720643258)

公开程序可用内置造型试玩。双楼实测使用独立的 T01 运行库。报告中的私人素材、整包、截图和原始录像不随仓库发布。

## 进入游戏

| 需要做什么 | 从这里开始 |
| --- | --- |
| 开第一局、选图、编队、存读档和回放 | [操作手册](player-guide.md) · [可随包阅读的遭遇战说明](skirmish.txt) |
| 试建造、训练、采矿、断电或堵门 | [沙盒操作](sandbox.txt) · [参数与复查步骤](sandbox.md) |
| 核对规则与车队表现 | [66 项规则的历史对照](rules.md) · [Atlas 与 OpenD2K Modern](modern.md) |

## 追踪一次改动

按照下表从上往下读，可看到同一问题从提出到复测的过程。早期报告中的性能数据只适用于注明的程序与素材组合。

| 阶段 | 证据 | 重点 |
| --- | --- | --- |
| 立项至 T06.5 | [早期文档索引](archive/README.md) | 设计、移动验收、经济、指令和早期沙盒 |
| T06.8 | [中期总结](midterm-T06.8.md) | 整合后的范围、问题与当时的后续设想 |
| T07–T07.2 | [开发日志](devlog.md) · [沙盒验证](sandbox.md) | 四向、独立部件、预留出口与让路 |
| T07.3–T07.6 | [引擎验证](t07-3-6-acceptance.md) | 合成测试、净空工具、缓存边界 |
| 首次接入 T01 | [双楼初评](t07-t01-in-game-review.md) | 高倍开销、灯位和投影缺口 |
| T07.14 | [第一次完整双楼回归](t07-14-in-game-review.md) | 灯光时序、地坪居中与静态遮挡 |
| T07.18 | [双楼实机报告](t07-18-in-game-review.md) | 刚体运动、材质过渡、焊接和错峰帧时 |
| 光效倒退 | [建筑光效与粒子开发课题](t07-lighting-topics.md) | T06 光效为何消失、保留效果为何变差、L01–L10 课题 |
| OpenD2K 对比 | [与 OpenD2K 的整体对比](opend2k-comparison.md) | 已超越、尚未赶上、已列课题、不在范围 |
| 写实画面 | [对照 Generals 2 的评估与建议](t07-realism-roadmap.md) | 能做到哪些、素材与引擎的优先顺序、范围控制 |
| 后续方案 | [发电机与环境](t07-generator-and-environment.md) · [美术交接](t07-next-rendering-and-art.md) | 首次装配样件、累计验收和素材边界 |

## 维护记录

[文档排查及处理结果](documentation-audit-pr75.md) · [同步与发布检查](maintenance.md) · [项目首页](../README.md)
