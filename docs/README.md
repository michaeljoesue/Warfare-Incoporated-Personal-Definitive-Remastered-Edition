# 游戏与开发文档

**T07 当前进度**　[#88](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/88) 已合并 R2。[#89](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/89) 已合入主线，新增昼夜、四向预览和四栋三态运行库。[#91](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/91) 更新材质上传、光路遮挡和车辆出门提示。高负载帧时与整局画质仍待评审。[项目首页与下载](../README.md) · [累计进度与 PC 体验](roadmap.md) · [全库文档核对表](markdown-inventory.md)

## T07 从哪里读

| 想知道什么 | 只需先读这一页 |
| --- | --- |
| 从第一次录像提问到今天，为什么重启、每轮交付了什么 | [开发日志](devlog.md) |
| 怎样实现目标、R0–R6 各做什么、怎样累计验收 | [路线图与验收要求](t07-restart-roadmap.md#stages) |
| 已有哪些功能、测到了哪一步、还剩哪些问题 | [当前实测和残课题](t07-r1d-residuals.md) |
| 哪些母版已有、游戏读到了哪些、下一批谁来补 | [四栋素材核查与交接](t07-next-rendering-and-art.md) · [分版审查](ACME-T07-AUDIT.md) |
| 如何打开、关闭和复现画面差异 | [实机设置与测试](t07-feature-switches.md) |
| 旧灯光问题是否解决，真实建造怎样做 | [L 与 O 编号对照](t07-lighting-topics.md) · [R5 发电厂小样提案](t07-generator-and-environment.md) |

四栋定稿与早期双楼都用过 T01 这个版本名。请按建筑、制作号、输入清单和实际命中核对。旧报告里的待办只表示该轮情况，后续进展统一查[当前残题](t07-r1d-residuals.md#open)。

## 试玩与排查

| 想做什么 | 阅读入口 |
| --- | --- |
| 开第一局、编队、回放、查按键 | [玩家手册](player-guide.md) · [随包遭遇战速查](skirmish.txt) |
| 查建造、采矿、断电与堵门 | [随包沙盒速查](sandbox.txt) · [单位参数与验证步骤](sandbox.md) · [兵营生产与退款](barracks-dispatch.md) |
| 核对规则和寻路 | [66 项历史规则对照](rules.md) · [Atlas 车队测试](modern.md) · [OpenD2K 对比边界](opend2k-comparison.md) |

## 维护与交付

- [工作入口](../AGENTS.md) · [已确认决定](../quality/DECISIONS.md) · [历史错误](../quality/ERROR-REGISTER.md) · [回归清单](../quality/REGRESSION-CHECKLIST.md)
- [游戏标准](../quality/GAME-STANDARDS.md) · [美术标准](../quality/ART-STANDARDS.md) · [交付检查](../quality/DELIVERY-CHECKLIST.md)
- [转换与复测](relight-tools.md) · [文档更新流程](maintenance.md)

## 版本证据与历史存档

| 时期 | 原始记录 |
| --- | --- |
| 立项至 T06.8 | [档案索引](archive/README.md) · [中期总结](midterm-T06.8.md) · [早期开发日志](devlog-early.md) |
| 遭遇战与回放 | [地图、生产、交通与旧版回归日志](devlog-skirmish.md) |
| 首轮 T07 | [开发日志](devlog-t07.md) · [T07–7.2 接口与出口](t07-0-2-acceptance.md) · [T07.3–6 引擎验证](t07-3-6-acceptance.md) · [T01 双楼初评](t07-t01-in-game-review.md) · [T07.14](t07-14-in-game-review.md) · [T07.18](t07-18-in-game-review.md) |
| 文档追溯 | [#75 后排查](documentation-audit-pr75.md) |

以[路线图与交稿审查](t07-restart-roadmap.md#stages)确定工作范围。#83 的 R1-C 文件名和命令沿用实验编号，下表按实际验证对象归类。

| 阶段 | 记录 | 核对重点 |
| --- | --- | --- |
| R0 | [初次盘点](t07-r0-baseline.md) · [第二次基准](t07-r0-refresh.md) | 21 项效果、版本锁、可启动回退 |
| R1 预研 | [建造厂小样](t07-r1-study.md) · [临时地表](t07-r1-terrain.md) | 光照对照与地表测试方式 |
| R1-A | [建造厂转换](t07-r1a-converter.md) · [转换与回归工具](relight-tools.md) | 独立读回、校准和合成反例 |
| R1-B | [T69 沙盒](t07-r1b-sandbox.md) · [混合光照](t07-r1c-hybrid.md) · [回路与投影](t07-r1c-lighting.md) · [T71 复验](t07-r1c-acceptance.md) | 单栋实验，旧问题见 [#83 记录](t07-r1c-residuals.md) |
| R1-C | [发电厂、兵营和车厂专项](t07-r1c-specialists.md) | 逐栋分清母版检视和真实出兵、出车 |
| R1-D | [四栋同场与换版复查](t07-r1d-review.md) | 画质、录像、性能、包体，含 #87 新四栋 T01 |
| R2 | [统一受光与车队](t07-r2-review.md) | 三种地表、人车、邻楼与百车第 116 帧 |
| R3 | [出车提示与两轮负荷](t07-r3-review.md#pr91) · [现行验收表](t07-r1d-residuals.md#views) | T04 四向三态、焊弧、粒子与慢帧 |
