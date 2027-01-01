# 四栋建筑的转换和回归工具

[开发目录](README.md) · [四栋复验条件](t07-r1d-residuals.md) · [工作顺序](../quality/PROJECT-RULES.md) · [回归清单](../quality/REGRESSION-CHECKLIST.md) · [错误档案](../quality/ERROR-REGISTER.md)

本仓库提供版本检查、转换、独立读回、合成测试和实机评审脚本。新检出可以直接用合成输入核对算法。制作真实样件还需要相应版本的本机母版和测量数据。只玩公开游戏无需安装这些工具。

## T10 四栋

T10 使用 ACME-T10-Review.html 与 structure-docs/data/review-T10.json。锁定四份对应清单，分别核对各门位和本机标定表，再按下文流程转换。将四个版本指定为 T10，单独保存本轮锁，生成四栋在役库与 44 份附加视图。T10 在四时段使用同批 Cycles 反射数据。

使用同一份锁执行 `python -B tools/r1a/assembly.py ROOT LOCK OUTPUT`。输入为母版根目录和锁文件，输出为未占用的新目录。按建造厂、发电厂、兵营、车厂顺序，把 assembly-0 到 assembly-3 下的 yard.r1a 以各自的 `建筑名-T10-assembly.r1a` 放到本机 assets/r1b，保留原在役库。导出器核对每个装配组、正反时序和材料，生成供光照器使用的几何与矩阵。检查四份摘要和游戏启动时的 `R5 T10 verified assembly rigs=4 samples=241`。旧 T06 套件独立使用。

单独设置 `WI_R5_SEQUENCE=1` 后用 `--r1c-sites-gpu` 或 `--r1c-sites-software` 运行，分别测单栋、三栋同建和四栋同售。每段在 240 个采样点检查动作和电路，第 241 次核对交接。截图读回单独进行。复查完清除该变量，再运行正常的四向和生产检查。

在单次检查进程中设置 `WI_R5_LABELS=1`，配合 `--r1c-sites-gpu` 或 `--r1c-sites-software`。先核对冷启动标题，再通过真实选项依次经过 YARD C、YARD B、REAL、BASE、FOUR，读取五次系统标题并确认回到初始值。四栋同批时，战场统计只显示一次批次，窗口标题列出四个值。异版组合保持原顺序。

逐帧复核时同时设置 `WI_R5_SEQUENCE=1`、`WI_R5_PIXELS=1`，分别强制缓存和实时几何。三段各检查 241 个样本。读回包含统计栏，跨显示版本先核对文字区域，再比对战场内容。正式帧时测试关闭读回。示例与边界见[本版复验](t07-r1d-residuals.md#r5-96)。

### T10 可选装配缓存

在独立空工作目录给四栋程序设置 `WI_R5_BAKE=1`，运行 `--r1c-sites-software`。程序按已通过校验的四个模型、四个方向、三档精度输出 48 份文件，并在每份中用原几何对照正放、逆放和跳转。全部成功后将该次 poses 目录放入私人包 assets/r1b 下。只在此次进程设置变量。光照、队色和投影方向仍在游戏实时计算。保留原模型。可分别用 `WI_R5_REQUIRE=1` 强制走缓存、用 `WI_R5_REFERENCE=1` 强制走原几何对照。普通入口遇到缺失或损坏的缓存会回到原几何。

## 新检出先做什么

从仓库根目录运行。下列三个测试使用 Python 3.10 以上、NumPy 和 Pillow，本次使用 Python 3.12。测试只生成临时数据，无需游戏、母版、显卡、OpenEXR 或本机校准表。

```powershell
python -m pip install numpy Pillow
python -B quality/test_r0.py
python -B tools/r1a/test_r1a.py
python -B tools/r1a/test_calibration.py
```

它们分别覆盖版本与落点、贴图采样与包体损坏、遮挡例外与门位绑定。还原项目时先运行这三组，再恢复本机资料。失败时先核对文件版本、依赖和校准来源。

## 恢复本机工作环境

| 需要做的事 | 工具与额外输入 |
|---|---|
| 核对四栋来源和清单 | [audit_masters.py](../quality/audit_masters.py) 只检查 EXR 头。用 [lock_r0.py](../quality/lock_r0.py) 建立 R0 锁时还需实际解码。 |
| 转换建造厂 | [convert.py](../tools/r1a/convert.py) 支持 T69、T71、T01、T04、T06 和 T10 的正向完好样件。用 [verify.py](../tools/r1a/verify.py) 独立读回，使用 [test_bundle.py](../tools/r1a/test_bundle.py) 检查缺层、损坏及错版。 |
| 转换发电厂、兵营和车厂 | [sites.py](../tools/r1a/sites.py) 读取与当前输入锁匹配的四栋版本和门位。输出三份独立样件及清单，保留实际运行库。 |
| 重现原检查 | [R0](../tools/Review-R0.ps1)、[建造厂](../tools/r1a/Review-R1B.ps1)、[四栋](../tools/r1a/Review-Sites.ps1) 需要 PowerShell 7.2 以上、云端生成的 Windows 程序和对应本机运行库。风扇图像复查另需 Node、Playwright、Edge 和校准区域。 |

在实际执行解码的 Python 环境中安装 `OpenEXR==3.3.5` 或使用已有兼容的 3.3 版本。已有独立依赖目录时，可在当前进程的 `PYTHONPATH` 中显式指定。素材根目录由调用者传入。按当前综合检视页锁定版本，不遍历备份目录。先把锁文件写到独立的本机目录，所有输出放在母版目录之外。

以下示例对应四栋 T10。复查 #92–95 时改用四个 T06。复查 #89 或 #91 时改用四个 T04。复查 #87 时改用四个 T01 和对应的输入锁。先核对综合检视页，单独保存该批次的输入锁与校准表。只有复查 #84 的历史包才按当时的 `T71 T69 T65 T34` 顺序指定版本。旧 T07.18 的双楼 T01 不适用。变量 `ACME_STRUCTURES` 指向指定素材根目录，`R0_LOCK` 指向已校验的 R0 JSON 文件，`RELIGHT_OUT` 指向独立且已存在的本机工作目录。输出子目录必须是新的。

```powershell
python -B quality/audit_masters.py "$env:ACME_STRUCTURES" T10 T10 T10 T10 --sha
python -B quality/lock_r0.py "$env:ACME_STRUCTURES" T10 T10 T10 T10 --compare "$env:R0_LOCK"
python -B tools/r1a/convert.py "$env:ACME_STRUCTURES" "$env:R0_LOCK" "$env:RELIGHT_OUT/yard"
python -B tools/r1a/verify.py "$env:RELIGHT_OUT/yard" --lock "$env:R0_LOCK"
python -B tools/r1a/sites.py "$env:ACME_STRUCTURES" "$env:R0_LOCK" "$env:RELIGHT_OUT/sites"
```

第一次建立锁时省略 `--compare`，先确认命令成功，再将完整 JSON 标准输出保存为 UTF-8。以后比较时不要覆盖旧锁。建造厂只读主包时可用 `--core-only`。独立读回只需 `verify.py`、`bank.py` 和 NumPy。公开仓库没有相关图片、真实模型、标定文件或录像。

## 本机校准表

先核对校准表的来源、生产号、输入摘要和锚点。默认位置可能还留着旧实验数据。工具默认读取仓库下的 `quality/relight.local.json`。环境变量 `WI_RELIGHT_PROFILE` 可指定另一份受信任的 JSON 文件。两者均按数据读取。更换电脑时从自己的备份恢复该文件，或依据对应版本重新测量。不要用待验文件的即时摘要替代事先核准的基准。缺少配置时，依赖该项的工具会报错，普通读回和合成测试仍可运行。

| 字段 | 含义 |
|---|---|
| `format` | 整数 1。仅提供实际需要的分组。 |
| `yardBundles` | 建造厂版本名到已确认运行库 SHA-256 的映射。历史焊光和投影检查要求唯一对应版本。 |
| `yardProxy` | 仅供旧 T71 完好态的已校验重绑。字段为 `version`、`table`、`previous`、`mesh`、`count`，分别对应版本、映射文件摘要、原引用摘要、最终遮挡网格摘要和节点数。仍逐一检查节点、轨道、层级与变换。原映射正确时跳过例外。 |
| `yardProxyT01` | 历史完好态复核记录。定稿 T01 现在还要按最终遮挡文件和清单复核三种状态，见下文。 |
| `openings` | 以完整版本名为键。每项含清单摘要 `inventory` 及三维点列表 `thresholds`。兵营另含 `dorm`，按近、远两翼给出 Y 向上的两组点。车厂按源世界坐标给出一个门槛点。版本、摘要、数量和坐标都必须匹配。 |
| `fanRegions` | 按楼型配置 `pivot`、`span`、`centers`、`radial` 和 `wall`。以原始锚点及世界跨度检查构图，以 1024 检视图测量转子中心、内外半径和墙面矩形。只重用已确认相同构图。 |

## R2 与 R3 的复查入口

- 建造厂定稿 T01 转换先检查输入清单，再由 [proxy_table.py](../tools/r1a/proxy_table.py) 核对 Normal、Damaged、Ruin。源网格编号和遮挡网格编号分开记录，检查父子关系、轨道、动画目标和变换。新映射写入转换目录的 `game-node-map.json`，母版保持原样。游戏路径核对与[源文件严格检查](t07-next-rendering-and-art.md)必须分别记录。源引用不一致时不得把三态映射重建记成母版已修或三态已经入场。
- 使用同一整包运行 `wi_front.exe --r1c-sites-gpu`。先清空 `WI_R2_TRAFFIC`，检查两厂各五个出门存读点、三档四栋帧时和第一张图的绘制、读回、编码。再分别设置为 240 和 4500，通过同一入口复测四栋与 500 车。每档前 24 帧只预热。记录实际可见数量、移动次数、绘制与包含模拟的耗时。测完清除环境变量。
- Windows GPU 默认按已呈现的帧复用材质上传缓冲。同一提交、同一场景，将 `WI_R2_STANDARD_UPLOAD` 设为 1 重跑四栋及 `--r1c-gpu`，比较同名 PNG 解码像素。清除变量恢复默认。软件、无法获取对应纹理或仍在同批绘制的资源走 SDL 更新路径。计时不含抓图和保存。
- 使用 [compare_uploads.py](../tools/r1a/compare_uploads.py) 对照两轮 Film 和两轮建造厂 GPU 输出。四个参数依次为常规 Film、标准上传 Film、常规建造厂、标准上传建造厂的单轮目录。四份记录须来自同一可执行文件，包含完整变焦与工作臂序列。R2 合并前的参考值为 285 + 276 张，R3 首轮为 285 + 288 张，多出的 12 张覆盖施工时段。张数只用来排查漏项，同名像素仍要逐一比较。

## 四向三态追加视图

T10 按本页开头的检视页与输入锁执行。保持同一批次的四份装配库、在役库与视图清单配套。以下两段为 R3 历史输入，后面的转换命令按指定的输入锁选择版本。

四栋 T06 读取 `ACME-T06-Review.html` 与配套的 `structure-docs/data/preview-T06.json`。先逐项检查综合页摘要、建筑顺序、独立清单、地形太阳方向，再锁定摆放数据。兵营与车厂门槛按各自坐标系复核并绑定本批清单，保留原校准表。晨昏使用 Site 的建造厂反射，正午与夜间用 Cycles。T06 的原始遮挡绑定必须直接匹配。游戏整包要求四栋同版并包含完整视图目录。

四栋 T04 使用锁定时的 `ACME-4-Review.html`。复查 T01 时才指定 `ACME-4-Review-T01.html` 和旧锁。页面缺失、摘要变化或版本混用时先核对原批次，保留旧锁。

```powershell
python -B tools/r1a/variants.py "$env:ACME_STRUCTURES" "$env:R0_LOCK" "$env:RELIGHT_OUT/views" --review ACME-T06-Review.html
```

复查对应的清单摘要与加载器登记，复制运行库和 `catalog.txt` 至独立包的 `assets/r1b/views`，重建游戏素材清单。转换器额外输出的映射留在交接目录。完整视图库使用四栋正向样件外的 44 份真实视角。缺组兼容与部分文件损坏必须分开测。附加视角的建造厂按各自实测灯位和动态表面计算局部光，不复用 0° 的单灯贴片。

运行四栋实测脚本时，`WI_R3_MATRIX=1` 启用三态四向和三档，附加 `WI_R3_PALETTE=1` 展开八色。`WI_R3_DOORS=1` 复查两厂四向完好与受损状态的堵口、放行、跨门与关门。测试结束清除变量。

### T01 引用修订与复查

[重发工具](../tools/r1a/reissue.py)依次接收建造厂 T01 原目录、已核准的原清单摘要和未占用的新目录。只向外部新目录写入经核验的文件。复查母版源摘要、三态导出映射和 12 组游戏运行数据时分开记录，保留未修改原件作为反例。新副本有自己的清单，不能覆盖原始校准表。

<a id="r3-controls"></a>

<a id="r5-controls"></a>

## R5 既有素材复验

[D25](devlog.md#r5-d25) 的模拟测试为 `structureClock`。用 `--smoke` 查规则 8 与 9 的同一发炮弹，分别跳至命中前、命中刻与结尾。用 `--t07-software` 和 `--t07-gpu` 确认只装损毁售卖序列时不读取，装齐两套时只取正常序列。四栋完整库运行 `--r1c-sites-software` 和 `--r1c-sites-gpu`，对照四向的 `r5-rise`、`r5-complete`、`r5-sale`、`r5-wreck`。此项测试直接放置在役建造厂，作为损毁对照。建起检查覆盖另外三栋，售卖与废墟覆盖四栋。

只对本次启动设置环境变量。每次换一个空工作目录，运行库仍从程序目录读取。正式计时关掉分段诊断和录制，硬件、倍率、显示缩放和负载一起记。核对 [#95 记录](t07-r1d-residuals.md#r5-95)。

| 入口 | 操作与判读 |
| --- | --- |
| `--smoke` | Windows 桌面和 `SDL_VIDEO_DRIVER=dummy` 各一次。读 `DISPLAY` 的模式、缩放、请求、窗口与像素尺寸。确认能继续跑到售卖、回放和游戏窗口检查。可见窗口的交互另测 |
| `--r1c-sites-gpu` / `--r1c-sites-software` | 使用既有四栋运行库。比较 `PREPARE`、`STARTUP`、`COLD` 和 `STATIONS`。预读和显卡初始化的时间有重叠，不相加。设置 `WI_LAZY_FIELD=1` 可对照首次入局时才准备资源的路径 |
| `WI_SITES_TIMING=1` | 为软件路径打开与硬件相同的 24 帧预热和 120 帧测量。四栋入口看 100%、150%、200%。双厂与四厂用 `--r1c-software`，另与 `--r1c-gpu` 比较 |
| `WI_PROFILE_PASSES=1` | 单独诊断地形、地面光影、建筑和车辆、天空合成、特效与界面。分段会强制提交和输出日志，禁止拿这一轮验收性能 |
| `WI_R5_BATTLE=12000` | 搭配四栋入口。每张正式地图从菜单进入，固定种子 7，允许 3000–90000 刻或提前分胜负。每刻模拟、绘制、呈现，750 刻及每 3000 刻另起实例读档，跳至末刻前及三分之一处再回放至结尾。每个单位跨门或堵门的每一刻各计一次，`blockedTicks` 不是最长等待。帧时不含旁路存读和录像校验 |
| `--review-software` / `--t07-software` | 前者检查实际运行包的空场和车流，后者检查合成材质、动作与独立压力组。同一轮保持程序、目录和负载一致。逐像素比较时单独核对含新时间戳的录像列表 |

## R3 实机复验

下表是测试启动变量，在本次程序的相应检查入口使用，结束后移除。不要将这些变量写入系统全局设置。

| 变量 | 入口与目的 |
| --- | --- |
| `WI_R3_AUDIT=1` | 四栋实机检查。四向完好和受损的两段焊弧、停资、时段、修理和移动雾界 |
| `WI_R3_REFERENCE_CPU=1` | 软件路径关闭地表、材质复用和直接写屏优化。搭配 `WI_MASK_PASS=1` 走原始遮罩合成。使用同一运行库和机位核对颜色、轮廓、帧时 |
| `WI_R3_ADAPTER=1`、`WI_R3_LOW_POWER=1` | 前者记录硬件实际设备，后者额外请求低功耗。必须用设备名称确认是否切换成功 |
| `WI_R2_TRAFFIC=4500` | 四栋生产和 500 车，100% 和 150% 各 4,500 帧，每档去除 24 帧预热后计时 |
| 再加 `WI_R3_LONG=1` | 改为 100% 推进 90,000 个模拟刻，每 75 刻抽一帧。只验持续状态、缓存和内存，帧时用上一行单独测量 |
| `WI_R3_SWEEP=1` | 四栋硬件入口，单独运行。连续 180 帧跨两个施焊区间、移镜与切档，另有 6 张雾区、转向等状态图。可加 `WI_R3_EXPECT_GROUPS=1` 检查是否真正合并提交 |
| `WI_SITES_FILM=1` | 四栋入口另跑 240 帧并行生产。保留原始帧号，检查车辆过门时 READY 和血条，重点查看 110–143 |
| `WI_R3_FULL_UPLOAD=1`、`WI_R3_REFERENCE_CAST=1` | 同机位完整上传并重算地灯、地基与单位遮挡。硬件对照再加 `WI_R2_STANDARD_UPLOAD=1`，软件对照再加 `WI_R3_REFERENCE_CPU=1`。不要在直接重绘时要求命中合并上传 |
| `WI_R3_SINGLE_UPLOAD=1` | 仅禁用同帧合并，仍保留分区更新。与默认路径分别跑同样的车流或厂房场景 |
| `WI_R2_TRAFFIC=1200`、可加 `WI_R3_PROFILE=1` | #91 与 #92 车流窗口。每档取 1,176 个计时帧，后者另记模拟、绘制、姿态、更新和呈现分项。对照时两边保持相同日志选项 |

## 实机复查

将 `WI_GAME` 指到已配齐本机资源的独立游戏目录。按[验收报告](t07-r1d-residuals.md)选择时段、朝向与状态。计时轮和录像轮分开运行。下列两次调用使用不同的新目录。

```powershell
./tools/r1a/Review-Sites.ps1 -GameDirectory "$env:WI_GAME" -OutputDirectory "$env:RELIGHT_OUT/check" -Cases Reject,GPU -Repeat 3
./tools/r1a/Review-Sites.ps1 -GameDirectory "$env:WI_GAME" -OutputDirectory "$env:RELIGHT_OUT/film" -Cases Film -MeasureMemory
```

[建造厂专项](../tools/r1a/Review-R1B.ps1)使用 `-R1C`，[四栋检查](../tools/r1a/Review-Sites.ps1)按建造厂摘要选择同批三个文件。两者均识别 T06。历史工具 `audit_r1c_load.py` 的 `--specimen` 只接受 T71 和 T01。

**T06 整包核对**　独立游戏的 `assets/r1b` 下应有 `yard.r1a`、`Generator-T06.r1a`、`Barracks-T06.r1a`、`WarFactory-T06.r1a` 及 `views/catalog.txt` 和 44 个视图。保留游戏根目录的 `r1c-sites.flag`。使用 `--r1c-sites-gpu` 和 `--r1c-sites-software` 时核对四个实际版本与 `48 views ready`。单独检查缺目录、旧目录清单、改名旧库及最后一份损坏。复查 T04 时使用整套旧库与旧清单。

普通车队、建造厂错峰、四种建筑同场分别记录。提交前核对暂存列表，仅发布通用代码、合成反例和公开结论。本机配置、完整检查记录、原始文件、转换包、截图、存档与录像需独立保管。
