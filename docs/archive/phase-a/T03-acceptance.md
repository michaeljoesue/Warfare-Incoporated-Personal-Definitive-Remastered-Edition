# T03 移动与指令验收

> **历史档案 · 2026-12-18**　[原始版本](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03-acceptance.md)　·　[档案索引](../README.md)　·　[现行总表](../../roadmap.md)
>
> 以下阶段、数值与验收状态沿用当时记录。旧代码及插图指向相同提交，早期构建下载可能已过期。

**T03 已于 2026-12-17 以 T03.34 验收收尾。** 见[最终标准与测量结果](T03-modern.md)及[开发日志](T03-devlog.md)。下文保留 T03.30 回归步骤。

**基线 T03.30**　2026-12-17，Windows x64 Release。自动验证覆盖三个独立试场，保留原有的移动规则。历史测量范围保持不变。

[下载构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml?query=branch%3Acodex%2Ft03-28-movement-acceptance) · [随包操作说明](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.30-play.txt) · [实测数据](A02.md) · [技术设计](A04.md) · [操作验收表](A05.md)

## 先试三处

完整解压 **WI-T03.30-Windows-x64**。三个程序可独立启动，使用同一包内的地图和 SDL3.dll。

### 1　下令前看能不能停得下

运行 **wi_p3.exe**，按 **Y**。示例停在第 36.80 游戏秒。右上方有 68 个青色空框。下方的 READY 表示还可以接令的车数，FREE 表示附近独立车位的总数。直接按 **Enter** 确认，或把鼠标移到主地图、小地图后右键确认。紫旗代表已接受的命令。空格继续，Tab 调速。

| 可接令 | 车位不够 |
|---|---|
| [68 辆车在空地上的预览](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.28.png) | [原停车区附近只有 20 格可用](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.28-full.png) |

用 **M** 自选组。东行车去右上方，西行车去左下方。进入山口前可再次改令。选择包含两个方向时，另一方向维持原目标。空间不足时整次改令取消。按 **T** 可在对照试场重放同一批车的指令。**D** 和 **Shift + D** 会重开原有示例，不保留刚才手动指定的位置。

### 2　路断了，保存后还能不能继续

运行 **wi_client.exe**，按 **Z**。四辆车要去 A，门前有两道路障。

1. 等到 HOLD，按 **F6** 保存。按住 **Ctrl** 右键点击靠近门的那一道。车辆应绕过剩下的一道，继续去 A。
2. 按 **F9**，应重新出现两处路障。按 **Backspace** 清障，观察车队能否再次完成任务。**G** 控制门，独立于临时路障。
3. 在已勘察的空地用 **Ctrl + 右键** 增减路障。挡在车辆当前行驶段上或切断正在通过的斜角时，应显示拒绝提示。尝试在开门时提前改令，检查旧请求是否意外生效。

| 断路等待 | 移去右侧路障 |
|---|---|
| [封路时保持原目标](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.29.png) | [四辆车重新绕行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.29-route.png) |

快速存档写到 `%LOCALAPPDATA%\WIEngine\T03.30`。本版对应槽位不存在时才尝试读取 T03.7 的旧槽。**Shift + F9** 读取备份。新程序不会向旧目录写入。

### 3　两种驾驶参数的区别

在 **wi_p3.exe** 按 **E**。两边各 12 辆车，每批最多 4 辆。两套参数在同一时刻接收开关闸操作。**T** 在 BRISK 与 STEADY 之间切换，表格同时显示两者。左键点车或按 **N** 查看速度、停车次数和当前等候时间。**G** 暂停后续放行，已得到许可的车先驶离。

| 行驶中 | 全部停好 |
|---|---|
| [车辆在单车道前减速和转弯](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.30.png) | [两套参数的到齐时刻](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/phase-a/T03.30-end.png) |

试验中的 **F6 / F9** 是内存书签，退出程序后清空。按 **E** 回原场景时，500 辆车仍在进入前的位置。驾驶试验只使用固定车道，暂不推广到常规车队。

## 整阶段核对表

| 范围 | 可复现的操作或证据 | 通过条件 |
|---|---|---|
| D01 目标处理 | [行驶中改令](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/t03_acceptance.cpp) | 隔绝的目标（23，11）回退到（20，11）。相邻墙体和越界操作不打断已有路线 |
| 多单位指令与取消 | wi_client.exe 的 P、D、C、S，或 [分步规划](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/dispatch_test.cpp) | 追加与替换分开，取消请求不会回写。已有运动段走完，保持安全间距 |
| 步态和视觉过弯 | wi_client.exe 的 W、X、F7、V，或 [步态](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/gait_test.cpp)与[车辆测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/traffic_test.cpp) | 步兵停住后不原地踏步，曲线开关不改变逻辑预约 |
| 大群单向改令 | wi_p2.exe 的 F10、N、空格，或 [P2 数据](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/docs/T03.18-play.txt) | 125 辆车再次改派后全场 500 辆到齐 |
| 交替放行与连续封路 | wi_p3.exe 的 F8、F9 至 F12，或 [500 辆双向通行](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/counterflow_test.cpp) | 全封时队伍等待，开路后恢复。同一道山口没有对向抢入 |
| 编队、集合、回放 | wi_p3.exe 的 M、P、Y、T，或 [改令逐步对照](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/rally_test.cpp) | 以原车号为准，未接令车辆沿用原目标。预览本身不改变模拟 |
| 动态障碍与读档 | Z、Ctrl 加右键、F6、F9，或 [重启测试](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/column_smoke.cpp) | 存读档、独立进程重启、清障后绕行一致。10,000 步双路回放无差异 |
| 独立驾驶规则 | E、T、G，或 [两组参数与两种闸门输入](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/blob/475507a4e41d9093a253e2a4e57834bd5a03d3da/tests/drive_test.cpp) | 制动、转向速度和车距符合参数。各组全部到达，完成后状态不再变化 |

## 证据与限制

- 云端以 1280 × 720 软件渲染复查输入、截图及从其他目录启动。下载构建的 **WI-P2-P3-traces** 可查看原有逐步回放、`t03-checkpoints.csv` 和 `t03-drive.csv`。包内 samples 保存两种 500 车试场的帧记录。
- 实机可在 wi_p2.exe、wi_p3.exe 按 **O** 开始和结束计时，在 wi_client.exe 使用 **F3**。标注机器、分辨率、显示缩放、刷新率及试场。输入计时截止到提交画面返回，未测显示器实际发光延迟。
- 本次验收限现有试场。未覆盖旧版与新版同机手感对比、正式手绘素材、任意任务地图、千人高清场景和完整战役存档。新版维持独立开发，旧工程保留。
