# Warfare Incoporated Personal Definitive Remastered Edition

独立的 2D 即时战略引擎。新工程单独维护，旧版保留为操作、任务和资源表现的对照版本。

## 两个版本如何协作

- [旧版主线](https://github.com/michaeljoesue/hostile-takeover-remake-ver.) 继续维护可玩的版本和现有工具。
- [步兵高清参考版本](https://github.com/michaeljoesue/hostile-takeover-remake-ver./commit/cc5a9952d9c0f41738d921b34b1ab94aaa70210f) 用作首次核对的固定快照。需要调整参考版本时，记录新提交和行为差异。
- 新引擎独立构建，不引用旧版源码、原版资源包或 Dune 2000 数据。通过同一场景的输入记录核对行为，每次只迁移一个模块。

第一项开发目标为 **T01 移动测试**。让一个测试单位绕过障碍，拒绝不可达目标，能在途中改令，并在重开后复现相同结果。

详见[双版本开发与验收](docs/migration.md)。
