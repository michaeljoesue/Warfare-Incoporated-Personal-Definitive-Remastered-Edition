# 游戏与开发文档

**T07 重启 R1-D**　[项目首页与下载](../README.md) · [开发进度与 PC 体验清单](roadmap.md) · [开发日志](devlog.md)

四栋建筑已做同场评审，画面待玩家确认。公开构建使用内置画面。要复查 0° 完好态的专用样件，请从[四栋评审与残课题](t07-r1d-residuals.md)开始。

## 试玩与排查

| 想做什么 | 阅读入口 |
| --- | --- |
| 复查 T07 新增功能、设置提案和测试入口 | [临时设置评审清单](t07-feature-switches.md) |
| 开第一局、编队、回放、查按键 | [玩家手册](player-guide.md) · [随包遭遇战速查](skirmish.txt) |
| 查建造、采矿、断电与堵门 | [随包沙盒速查](sandbox.txt) · [单位参数与验证步骤](sandbox.md) |
| 核对规则和寻路 | [66 项历史规则对照](rules.md) · [Atlas 车队测试](modern.md) · [OpenD2K 对比边界](opend2k-comparison.md) |

## 重启后的版本和证据

以[路线图与交稿审查](t07-restart-roadmap.md#stages)确定工作范围。#83 的 R1-C 文件名和命令沿用实验编号，下表按实际验证对象归类。

| 阶段 | 记录 | 核对重点 |
| --- | --- | --- |
| R0 | [初次盘点](t07-r0-baseline.md) · [第二次基准](t07-r0-refresh.md) | 21 项效果、版本锁、可启动回退 |
| R1 预研 | [建造厂小样](t07-r1-study.md) · [临时地表](t07-r1-terrain.md) | 光照对照与地表测试方式 |
| R1-A | [建造厂转换](t07-r1a-converter.md) · [转换与回归工具](relight-tools.md) | 独立读回、校准和合成反例 |
| R1-B | [T69 沙盒](t07-r1b-sandbox.md) · [混合光照](t07-r1c-hybrid.md) · [回路与投影](t07-r1c-lighting.md) · [T71 复验](t07-r1c-acceptance.md) | 单栋实验，旧问题见 [#83 记录](t07-r1c-residuals.md) |
| R1-C、R1-D | [三栋专项与四栋同场](t07-r1d-residuals.md) | 版本、录像、帧时、包体和关闭条件 |

## 维护与交付

- [工作入口](../AGENTS.md) · [已确认决定](../quality/DECISIONS.md) · [历史错误](../quality/ERROR-REGISTER.md) · [回归清单](../quality/REGRESSION-CHECKLIST.md)
- [游戏标准](../quality/GAME-STANDARDS.md) · [美术标准](../quality/ART-STANDARDS.md) · [交付检查](../quality/DELIVERY-CHECKLIST.md) · [文档发布检查](maintenance.md)

## 历史资料

以下材料按当时版本保留。旧提案中的下一阶段、素材目录和测试数值仅适用于原记录。

| 时期 | 原始记录 |
| --- | --- |
| 立项至 T06.8 | [档案索引](archive/README.md) · [中期总结](midterm-T06.8.md) · [早期开发日志](devlog-early.md) |
| 遭遇战与回放 | [地图、生产、交通与旧版回归日志](devlog-skirmish.md) |
| 首轮 T07 | [开发日志](devlog-t07.md) · [T07.3–6 引擎验证](t07-3-6-acceptance.md) · [T01 双楼初评](t07-t01-in-game-review.md) · [T07.14](t07-14-in-game-review.md) · [T07.18](t07-18-in-game-review.md) |
| 视觉方案 | [光效与粒子缺口](t07-lighting-topics.md) · [写实画面评估](t07-realism-roadmap.md) · [发电机与环境](t07-generator-and-environment.md) · [美术交接提案](t07-next-rendering-and-art.md) |
| 文档追溯 | [#75 后排查](documentation-audit-pr75.md) |
