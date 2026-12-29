# 从立项到 T07.18 的文档排查

> 本页保留当时的盘点口径。[#90 全库复查](markdown-inventory.md)扩大到项目规则、忽略目录和本地分支，并补入后续四栋记录。

核查日期为 2026-12-25。基准为 [#75](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/75) 合并后的 [main 6b2ebe5](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456)。**以下数字是整理前的快照**。原始排查发生在 #75 合并后、公开文档整理前。下文的本机差异和行号均指当时的文件。处理结果见文末。

> 此页保留 #75 时的排查结果。表内行号指向原提交。现在按[维护流程](maintenance.md)核对[主线目录](README.md)与[历史档案](archive/README.md)。

## 排查时的结论

开发历史有三段断点。最初的设计和计划曾经提交到仓库，后来随旧试场淡出主线。新日志与原计划缺少逐条对应关系。近期的代码和文档分开交付，包含本机实测内容的版本没有同步到公开仓库。新版本的验收报告和旧提案又各自保留了撰写时的状态，读者因此会看到同一任务同时显示“待开发”和“已经完成”。

| 核查项 | 结果 |
| --- | --- |
| 主线与本机 | 合并前的 [c7f9f322](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/c7f9f322d412f83c9eeecc725b9185927595e37d) 与合并后的文件树相同。本机 main、origin/main 均指向 6b2ebe5。[合并后云端回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51720643258)的 Windows、规则、Modern 对照全部通过 |
| 主线 docs | 6 份 Markdown、2 份随包文字说明、5 张操作手册截图，共 13 个文件。目录名是 `docs/`，没有并行使用的 `doc/` |
| 本机 docs | 12 份 Markdown、2 份文字说明、5 张截图，共 19 个文件。合并前后逐一核对 SHA-256，19 个都没有改变 |
| 差异 | 6 份仅本机的 T07 文档，另有 2 份主线文件在本机有未提交的新增或修改。没有待提交到暂存区的文件 |
| 目录和忽略规则 | 项目已在新版游戏目录。Markdown 没有被忽略。私人素材、构建产物、截图证据和本机数据单独保管。未发现本次切换分支或合并丢失文档的证据 |

## 一、立项计划去了哪里

**最初的 Word 需求稿。** 在项目外的工作目录找到原始 Word 需求稿，内容包括菜单、界面、项目参考、游戏逻辑、素材和任务编辑器。已检查的本地分支、远端跟踪分支和暂存历史没有这个 Word 路径的提交记录。不能据此断定它从未通过其他渠道传过，也不能把它当成仓库里的 A04 或 A05。

**已经进入主线的计划。** [PR #38 后的原文目录](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/tree/e08c173cae71d22dfd041906fdc8a353f0409e17/docs/phase-a)保留了 A01–A05、开发总表和分阶段报告。2026-12-18，[#39](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/39) 的 [460fc58](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/460fc58bd16931b8481abab5ef74db29809f736d) 精简旧试场，删除 14 份 Markdown、38 份试玩文字、58 张图片和 1 份 CSV。[fea5537](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/fea5537b87a672533bdb2aa049e08c15b0e5fd0d) 随后删除 T03 的开发日志与 Modern 评审，另将 T06.5 沙盒说明移为 `docs/sandbox.md` 并改写。按逐提交的改名记录算，合计删除 16 份 Markdown，另有 1 份改名。直接比较两次合并的目录会看到 17 条旧路径消失。

当时保留了可用游戏的实现，并新增了开发日志、规则比较等文档，当时没有把原始方案和验收跟踪表单独归档。当时的[中期总结](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/midterm-T06.8.md#L297)有历史链接。恢复开发决策时可以先读以下原文，无需回滚当前代码。

### 清理前的 17 个原始文档入口

下表指向删除前最后一版 `475507a`。它在 #39 的提交历史里，和 #38 合并时的文字有少量差异。

| 内容 | 原文 | 当前状态 |
| --- | --- | --- |
| 计划和迁移 | [项目开发总表](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/README.md) · [双版本开发与验收](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/migration.md) | 总表停止续写。后续阶段改由多份日志和报告说明 |
| 前期基线 | [A01 旧版基线](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/A01.md) · [A02 编译与运行核验](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/A02.md) · [A03 两套代码对照](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/A03.md) | 可追溯原始参考条件 |
| 设计与执行计划 | [A04 引擎技术设计书](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/A04.md) · [A05 PC 体验与流畅度计划](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/A05.md) | A05 的 12 项缺少持续更新的统一状态表 |
| T03 | [验收标准](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-acceptance.md) · [开发日志](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-devlog.md) · [T03.34 评审](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-modern.md) | 现行 [Modern 对照](modern.md)只承担部分指标。原来的残留课题要结合后续回归看 |
| T04–T06 | [经济与建造](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T04.md) · [单位与任务](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T05.md) · [菜单与对局](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T06.md) | 旧阶段的设计证据，现行规则需要与当前代码核对 |
| T06.5 | [规则对照](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T06.5.md) · [中期报告](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T06.5-interim.md) · [沙盒](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T06.5-Sandbox.md) | 沙盒说明有[现行版](sandbox.md)，其他两份保留在历史里 |
| 历代试玩 | [试玩与回归索引](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/legacy-trials.md) | 旧构建、附件和下载地址不保证继续有效 |

**支线和其他工作目录。** [#36](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/36) 的 [T06.4A](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/0cf029fc27a83d7e22654178f2b6b55a7354bf6b/docs/phase-a/T06.4A.md) 因阶段跳过，PR 已关闭且未合并。[#63](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/63) 在排查时是未合并的兵营诊断，修复由 [#64](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/64) 等后续版本承接。[#56](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/56) 的提交可从 main 追溯。不能只按主线合并标题判断遗漏，早期 #2–#32 也有先合入其他分支再进入主线的情况。

另有一份 2026-12-22 的 GitHub Desktop 本机暂存记录，含旧 README、美术规范、相机、警示灯资产和母版工具。只读核对了文件清单，未恢复或发布。母版工作目录另有五份 Markdown 制作与导入规范。这些资料按用途独立维护，不能将包含私人模型的旧暂存记录直接推到公开仓库。

## 二、从 T07 起为什么只更新了部分说明

| 变更 | 合并时的 docs 差异 | 后续同步 |
| --- | --- | --- |
| [#73](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/73) | 0 个文件 | [82e059d](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/82e059de18e55683fecfc5809902d1d803748ee9) 单独更新开发日志 |
| [#74](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/74) | 0 个文件 | [1bec533](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/commit/1bec5339afb6358124348e6e66da4f5400c492cc) 单独更新主线现有的 6 份 Markdown，未包括本机完整报告 |
| [#75](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/75) | 14 个引擎、工具和测试文件，0 个 docs 文件 | 公开范围限于代码、工具与合成测试。主线日志最新条目仍为 #74。本机保存了 #75 报告和日志增量 |

代码提交和文档提交一直分开。为了不公开本机素材和测评资料，公开 PR 只带了约定的文件。实际遗漏在于没有同步准备剥离私人附件的公共版本，也没有把“本机已写”“已提交”“已合入”“公开链接可用”分别核对。GitHub 的 [core.yml](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/.github/workflows/core.yml) 在当时只做引擎回归，没有检查日志覆盖、未跟踪文档或文档链接。

### 当时本机比主线多出的内容

| 本机文件 | 差异与处理建议 |
| --- | --- |
| [devlog.md](devlog.md) | 相对主线增加 45 行，含 #75 的 11 行及前期实测和交接的 34 行。第 5 行仍是合并前状态，合并结果见本报告开头 |
| [player-guide.md](player-guide.md) | 修改 3 行并调整顺序，主要为 Shift + F8 与灯光说明。公开手册已有基础说明，不能算整份缺失 |
| [Generator 与环境方案](t07-generator-and-environment.md) | 未跟踪。第 260、263 行仍把机械采样及 T07.15–18 列为未来工作，已与 #75 有出入 |
| [T07.3–7.6 验收记录](t07-3-6-acceptance.md) | 未跟踪。需保留原始版本号，处理本机附件链接 |
| [第一轮双楼评审](t07-t01-in-game-review.md) | 未跟踪。阶段快照，不能用来替代最新结论 |
| [T07.14 验收报告](t07-14-in-game-review.md) | 未跟踪。实测数据应保留，历史 ZIP 链接已失效 |
| [T07.14 后的渲染与美术交接](t07-next-rendering-and-art.md) | 未跟踪。含本机母版目录。T07.15–18 的执行结果要与新报告互链 |
| [T07.18 实机报告](t07-18-in-game-review.md) | 未跟踪。开头的草稿与未合并表述已被 #75 合并取代。游戏仍用 T01，未接入 T02 |

## 三、哪些要更新，哪些应当保留

| 优先级 | 文件和证据 | 建议处理 |
| --- | --- | --- |
| 高 | [主线开发日志第 3–13 行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/devlog.md#L3-L13) 最新是 #74，仍把活动部件独立投影列为待开发。前文列出的本机版则把 #75 记为草稿 | 公共版增加合并记录、实测范围、四厂负载、百车长帧及待办。本机记录和报告用版本注记说明已合并。保留原始测量值 |
| 高 | [根目录 README 第 24 行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/README.md#L24) 的试玩入口还以 T06.8 为例。[沙盒回归](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/sandbox.md#L86)停在 T07.14 | 让入口说明当前主线的光照与素材条件，补上本阶段的操作验证和验收记录 |
| 高 | [随包脚本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/.github/scripts/stage-windows.ps1#L10) 分发的是 [sandbox.txt](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/sandbox.txt#L50) 与 [skirmish.txt](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/skirmish.txt)，这两份文本最后一次进入主线是在 #66 | [当前手册第 77 行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/player-guide.md#L77)解释选址时滚轮旋转，而沙盒 TXT 第 50 行只写缩放。两份 TXT 都没有 Shift + F8 的投影说明。更新 Markdown 并不会改动已生成的 ZIP |
| 中 | [实测对照表](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/modern.md#L3) 指向 #74。核对 [#75 主线车队结果](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/runs/51720643258/job/159886237589)，固定 84/84、3,046/3,046 到达，随机 60/60、1,802/1,802 到达，汇总值相同 | 补最近复验版本即可。不要只因为标题版本旧就更改数据 |
| 保留 | [中期报告第 5–7 行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/midterm-T06.8.md#L5-L7) 明确以 #58 为基准并有后续说明。第 286 行的 T07 任务编辑器是当时的候选方向。[规则说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/6b2ebe5c33bf8365b4e63aee33dd2be1b5620456/docs/rules.md#L3)也标出了历史基线 | 保留当时的计划和已验收证据。另列实际执行结果。现行 T07 为建筑光照和渲染，T07.19 装配、正式高清地形和长局累计验收仍属后续事项 |

## 四、链接检查

检查了根 README 和 docs 下 Markdown 的内联本地路径，并对本仓库有固定提交号的文件链接核对 Git 对象。未逐一验证外部网站、页面锚点、旧 Actions 下载是否过期。

- 主线现有页面的相对文件路径没有发现缺失。指向本仓库历史文件的 32 处链接均能在对应 Git 版本找到对象。排查时入口分散，尤其是已经从目录消失的计划书。
- 本机开发日志和 4 份实机报告中，58 处链接指向本机发行或证据目录。这些链接属于本机文件，上传原文后其他读者无法凭仓库取得对应附件。
- 其中 6 处链接对应的 5 个目标在本机原路径也已不存在。下表只断定路径失效，未把文件失踪归因于某次清理。

| 文件位置 | 失效目标 |
| --- | --- |
| `t07-3-6-acceptance.md` 第 60 行 | `WI-T07.6-c3110cd5-T01.zip` 和对应目录下的 `wi_front.exe` |
| `t07-t01-in-game-review.md` 第 75 行 | `WI-T07.6-c5169c79-T01.zip` 和对应目录下的 `wi_front.exe` |
| 本机 `devlog.md` 第 34 行及 `t07-14-in-game-review.md` 第 9 行 | 同一份 `WI-T07.14-c4b63e44-T01.zip`。对应解压目录仍在 |

## 五、处理结果

- [历史档案](archive/README.md)恢复 17 个清理前的文档入口和正文。原始程序和旧图保留提交链接。已有历史链接继续可用。
- [进度总表](roadmap.md)逐项对照 A05.01 至 A05.12。区分已经实装、测试覆盖、用户验收、延期和已取消的内容。
- T07 的 4 份实测报告与 2 份设计和交接文档提供公开文本。保留历史测试条件和限制，去除指向私人附件的下载入口。未把旧包标成当前交付。
- 项目首页、开发日志、手册和两份随包说明更新到 T07.18。手册的 F3 素材选择、Shift + F8 投影开关及迷雾模式分别说明。
- [文档检查](../tools/check_docs.py)在 Windows 打包时运行，核对已进入 Git 的文件、文档内部链接与随包内容。测试成功不等于每一句玩法描述都正确，仍需人工复核。
