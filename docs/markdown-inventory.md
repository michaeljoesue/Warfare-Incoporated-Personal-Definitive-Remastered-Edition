# 项目 Markdown 核对表

2026-12-29 · [文档总目录](README.md) · [更新流程](maintenance.md) · [上次排查](documentation-audit-pr75.md)

**#91 更新**　沿用 #90 整理后的 71 份 Markdown。四栋 T04 的公开结论归入[R3 复验](t07-r3-review.md#pr91)，关闭条件归入[残题表](t07-r1d-residuals.md#open)，车厂 READY 反例记为 [G36](../quality/ERROR-REGISTER.md)。实机报告、逐帧页、截图、校验明细、试玩包与工作记录按程序提交留在本机。下方数量以 #90 盘点时为准。

## 为什么主线会缺文字

最初的 #90 只比对待提交的 23 个路径。被忽略的报告不会出现在普通变更列表，现有[文档检查](../tools/check_docs.py)默认读取根 README 和 docs 下的 Markdown、TXT。它不能识别哪些附件包含独有结论，也不判断当前版本应该用 T01 还是 T04。另有若干阶段沿用同一实验名称，单看标题会把建造厂单栋测量当成三栋专项。

以 #89 合并点 c486cf17 为基线，主线有 63 份 Markdown。扩大复查时，#90 分支 bd258ea 有 62 份，旧写实计划已拆分，另有 210 份本机文件，合计 272 份。没有另待提交的非忽略 Markdown。其余本地分支均已并入主线。这里统计游戏项目内的文件，排除 Git 内部目录、外部链接、母版备份与本轮新建的清单。

## 主线文档去向

- 63 个原有路径全部保留。旧版档案补上对应现行入口，历史数值按原版本保存。[旧写实计划](t07-realism-roadmap.md)保留原文链接和主题去向。
- 增加八页，包括本页、[四栋审查](ACME-T07-AUDIT.md)、[兵营](barracks-dispatch.md)、[T07–7.2](t07-0-2-acceptance.md)、[R1-C](t07-r1c-specialists.md)、[R1-D](t07-r1d-review.md)、[R2](t07-r2-review.md)、[R3](t07-r3-review.md)。整理后共 71 份项目 Markdown。
- [项目工作规则](../AGENTS.md)、[工作顺序](../quality/PROJECT-RULES.md)、[错误档案](../quality/ERROR-REGISTER.md)和[交付检查](../quality/DELIVERY-CHECKLIST.md)与 docs 一起核对。随包两份 TXT 另行校验，不计入 Markdown 数量。

## 210 份本机记录的去向

| 文件组 | 份数 | 处理与查阅 |
| --- | ---: | --- |
| 早期文档整理 | 59 | 原稿 14、整理稿 35、证据 9、后续工作记录 1。按[历史排查](documentation-audit-pr75.md)、[早期档案](archive/README.md)和同名现行页追溯 |
| 工具维护与检出快照 | 70 | 完整检出 59、规则备份 9、说明和工作记录 2。以[工具说明](relight-tools.md)和现行质量页为准 |
| 光照复验、转换与交接 | 66 | 含早期原文 13、母版及检视副本说明 10、第三方许可 1、各阶段测试和工作记录 42。按[四栋版本表](ACME-T07-AUDIT.md)追溯 |
| 旧开发日志备份 | 3 | [地图、交通和回放日志](devlog-skirmish.md)保留当时背景 |
| 兵营排查与修复 | 2 | [连续出兵、余额与退款](barracks-dispatch.md) |
| 首轮 T07 云端包复查、发电厂早期说明 | 4 | [接口、方向和出口](t07-0-2-acceptance.md)、[发电厂方案](t07-generator-and-environment.md) |
| 本机四栋审查 | 1 | [交接与分版复核](ACME-T07-AUDIT.md)提供公开结论 |
| 字体说明及历史包内副本 | 5 | 随原资源保留，版本说明和许可不作工程日志修改 |

原始报告、路径、附件、校准、母版文件和备份留在本机。按内容整理独有的工程结论。同名报告、相同文件和不同运行入口分别登记。此表记录本次盘点，后续工作按[维护说明](maintenance.md)重新计数。
