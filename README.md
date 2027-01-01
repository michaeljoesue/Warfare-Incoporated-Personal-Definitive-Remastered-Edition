# Warfare Incoporated Personal Definitive Remastered Edition

Windows 单人 2D 即时战略游戏，供个人使用。引擎独立实现，以 HostileTakeover 的玩法为基础。公开程序可用内置画面运行。私人素材版从程序旁读取本机资源。

**T07 R5 · [规则 11 · #96](docs/devlog.md#r5-t10) · 四栋 T10**　[文档目录](docs/README.md) · [开发进度](docs/roadmap.md) · [开发日志](docs/devlog.md) · [当前残题](docs/t07-r1d-residuals.md#open) · [分版测试记录](docs/ACME-T07-AUDIT.md)

## 开始游戏

1. 在[云端构建](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/actions/workflows/core.yml)中选择 main 上检查成功的版本，下载 **WI-Windows-x64**。
2. 完整解压，运行 `wi_front.exe`。公开版自带基础画面。使用本机素材包时，移动游戏请连同程序旁的 `assets` 一起移动。
3. 从 **PLAY** 进入模式。开局暂停，按 **空格** 运行。第一次试玩可照着[第一局](docs/player-guide.md#start)操作。

| 模式 | 入口 | 现状 |
| --- | --- | --- |
| 遭遇战 | PLAY → SKIRMISH | 三张 64×64 富矿地图。一名玩家可与 1 至 3 名电脑对战，支持三档难度、组队和自由混战。[设置遭遇战](docs/player-guide.md#skirmish) |
| 故事任务 | PLAY → STORY MISSIONS | 只有入口，任务以后再加 |
| 自定义任务 | PLAY → CUSTOM MISSIONS | 只有入口，还不能导入任务 |
| 自由沙盒 | PLAY → SANDBOX | 同时指挥两个阵营。[操作](docs/sandbox.txt) · [规则与参数](docs/sandbox.md) |

遭遇战和沙盒共用同一套规则、19 种单位和建筑、迷雾、素材和[车队调度](docs/modern.md)。[地图文件](maps)由 [match.cpp](src/match.cpp) 读取，电脑对手在 [commander.cpp](src/commander.cpp)。

常用操作见[训练与出兵](docs/player-guide.md#training)、[存档与回放](docs/player-guide.md#saves)和[快捷键](docs/player-guide.md#keys)。选址时滚轮旋转支持四向的建筑，退出选址后滚轮缩放。F10 切换地表外观，地图通行与矿区不变。

## 普通游戏与评审版本

[R2 基线](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/88) 已有统一受光与六页画面设置。公开程序使用内置画面。配齐本机运行库后可从 **OPTIONS → DISPLAY → T07** 选择 FOUR，进入四栋建筑模式。仅有初期四份样件的旧包使用 0° 完好态，其他方向、受损和废墟回退。

[R3](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/89) 加入昼夜与四向预览。[#92](https://github.com/michaeljoesue/Warfare-Incoporated-Personal-Definitive-Remastered-Edition/pull/92) 已将四栋 T06 的读取与实景光照合入主线。使用配齐 T10 运行库的本机包，双击 `wi_front.exe`，确认战场上沿有 `R5  T10`，窗口标题含 `T10 T10 T10 T10` 和 `4 directions / 3 states`。局内按 **Ctrl+F8** 对照。[实测步骤](docs/t07-feature-switches.md) · [T06 复验](docs/t07-r3-review.md#pr92) · [本版验证与边界](docs/t07-r1d-residuals.md#r5-96) · [素材清单](docs/t07-next-rendering-and-art.md)

[R5 建起与售卖](docs/devlog.md#r5-d25)各持续 4 秒，均能受击。两段只用正常动画。建起时禁售，完工按剩余 HP 显示。售卖成功才退款，中途击毁立即坍塌。四栋 T10 使用结构装配和反向回收，建成才并网，售卖开始就离网。缺少独立序列的普通建筑保留渐变。见[装配与遭遇战复验](docs/t07-r1d-residuals.md#r5-96)。

## 开发和打包

游戏只在云端编译。构建配置见 [Windows 预设](CMakePresets.json) 和[工作流](.github/workflows/core.yml)。开始开发前阅读[项目规则](AGENTS.md)和[转换工具说明](docs/relight-tools.md)。

本机项目中的 `assets` 是独立副本。普通打包只取该副本，不会自动转换母版或带入另一目录的四栋库。更新程序后，可在本机用 PowerShell 7.2 或更高版本执行 `./tools/Pack-Portable.ps1 -GameDirectory <云端程序解压目录> -Name WI-Portable`。脚本核对 `assets/SHA256SUMS` 并在 dist 生成新目录和压缩包，拒绝覆盖已有版本。无需访问旧项目。详见[打包脚本](tools/Pack-Portable.ps1)。
