# 四栋建筑的转换和回归工具

[开发目录](README.md) · [R1-D 复验条件](t07-r1d-residuals.md) · [工作顺序](../quality/PROJECT-RULES.md) · [回归清单](../quality/REGRESSION-CHECKLIST.md) · [错误档案](../quality/ERROR-REGISTER.md)

本仓库提供版本检查、转换、独立读回、合成测试和实机评审脚本。新检出可以直接用合成输入核对算法。制作真实样件还需要相应版本的本机母版和测量数据。只玩公开游戏无需安装这些工具。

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
| 转换建造厂 | [convert.py](../tools/r1a/convert.py) 支持 T69、T71 和定稿 T01 的正向完好样件。用 [verify.py](../tools/r1a/verify.py) 独立读回，使用 [test_bundle.py](../tools/r1a/test_bundle.py) 检查缺层、损坏及错版。 |
| 转换发电厂、兵营和车厂 | [sites.py](../tools/r1a/sites.py) 读取与 R1-D 匹配的四栋版本和门位。输出三份独立样件及清单，保留实际运行库。 |
| 重现原检查 | [R0](../tools/Review-R0.ps1)、[建造厂](../tools/r1a/Review-R1B.ps1)、[四栋](../tools/r1a/Review-Sites.ps1) 需要 PowerShell 7.2 以上、云端生成的 Windows 程序和对应本机运行库。风扇图像复查另需 Node、Playwright、Edge 和校准区域。 |

在实际执行解码的 Python 环境中安装 `OpenEXR==3.3.5` 或使用已有兼容的 3.3 版本。已有独立依赖目录时，可在当前进程的 `PYTHONPATH` 中显式指定。素材根目录由调用者传入。按当前综合检视页锁定版本，不遍历备份目录。先把锁文件写到独立的本机目录，所有输出放在母版目录之外。

以下示例对应 #84。复查定稿时，两条版本命令都改用 `T01 T01 T01 T01`，先核对综合检视页，再单独保存新的输入锁与校准表。旧 T07.18 的双楼 T01 不适用。变量 `ACME_STRUCTURES` 指向指定素材根目录，`R0_LOCK` 指向已校验的 R0 JSON 文件，`RELIGHT_OUT` 指向独立且已存在的本机工作目录。输出子目录必须是新的。

```powershell
python -B quality/audit_masters.py "$env:ACME_STRUCTURES" T71 T69 T65 T34 --sha
python -B quality/lock_r0.py "$env:ACME_STRUCTURES" T71 T69 T65 T34 --compare "$env:R0_LOCK"
python -B tools/r1a/convert.py "$env:ACME_STRUCTURES" "$env:R0_LOCK" "$env:RELIGHT_OUT/yard"
python -B tools/r1a/verify.py "$env:RELIGHT_OUT/yard" --lock "$env:R0_LOCK"
python -B tools/r1a/sites.py "$env:ACME_STRUCTURES" "$env:R0_LOCK" "$env:RELIGHT_OUT/sites"
```

第一次建立锁时省略 `--compare`，先确认命令成功，再将完整 JSON 标准输出保存为 UTF-8。以后比较时不要覆盖旧锁。建造厂只读主包时可用 `--core-only`。独立读回只需 `verify.py`、`bank.py` 和 NumPy。公开仓库没有相关图片、真实模型、标定文件或录像。

## 本机校准表

默认读取仓库下的 `quality/relight.local.json`。环境变量 `WI_RELIGHT_PROFILE` 可指定另一份受信任的 JSON 文件。两者均按数据读取。更换电脑时从自己的备份恢复该文件，或依据对应版本重新测量。不要用待验文件的即时摘要替代事先核准的基准。缺少配置时，依赖该项的工具会报错，普通读回和合成测试仍可运行。

| 字段 | 含义 |
|---|---|
| `format` | 整数 1。仅提供实际需要的分组。 |
| `yardBundles` | 建造厂版本名到已确认运行库 SHA-256 的映射。历史焊光和投影检查要求唯一对应版本。 |
| `yardProxy` | 仅供旧 T71 完好态的已校验重绑。字段为 `version`、`table`、`previous`、`mesh`、`count`，分别对应版本、映射文件摘要、原引用摘要、最终遮挡网格摘要和节点数。仍逐一检查节点、轨道、层级与变换。原映射正确时跳过例外。 |
| `yardProxyT01` | 历史完好态复核记录。定稿 T01 现在还要按最终遮挡文件和清单复核三种状态，见下文。 |
| `openings` | 以完整版本名为键。每项含清单摘要 `inventory` 及三维点列表 `thresholds`。兵营另含 `dorm`，按近、远两翼给出 Y 向上的两组点。车厂按源世界坐标给出一个门槛点。版本、摘要、数量和坐标都必须匹配。 |
| `fanRegions` | 按楼型配置 `pivot`、`span`、`centers`、`radial` 和 `wall`。以原始锚点及世界跨度检查构图，以 1024 检视图测量转子中心、内外半径和墙面矩形。只重用已确认相同构图。 |

### R2 合并前的复查入口

- 建造厂定稿 T01 转换先检查输入清单，再由 [proxy_table.py](../tools/r1a/proxy_table.py) 核对 Normal、Damaged、Ruin。源网格编号和遮挡网格编号分开记录，检查父子关系、轨道、动画目标和变换。新映射写入转换目录的 `game-node-map.json`，母版保持原样。映射有效不表示游戏已接入受损态或废墟。
- 使用同一整包运行 `wi_front.exe --r1c-sites-gpu`。先清空 `WI_R2_TRAFFIC`，检查两厂各五个出门存读点、三档四栋帧时和第一张图的绘制、读回、编码。再分别设置为 240 和 4500，通过同一入口复测四栋与 500 车。每档前 24 帧只预热。记录实际可见数量、移动次数、绘制与包含模拟的耗时。测完清除环境变量。
- Windows GPU 默认按已呈现的帧复用材质上传缓冲。同一提交、同一场景，将 `WI_R2_STANDARD_UPLOAD` 设为 1 重跑四栋及 `--r1c-gpu`，比较同名 PNG 解码像素。清除变量恢复默认。软件、无法获取对应纹理或仍在同批绘制的资源走 SDL 更新路径。计时不含抓图和保存。
- 使用 [compare_uploads.py](../tools/r1a/compare_uploads.py) 对照两轮 Film 和两轮建造厂 GPU 输出。四个参数依次为常规 Film、标准上传 Film、常规建造厂、标准上传建造厂的单轮目录。四份记录须来自同一可执行文件，包含完整变焦与工作臂序列。

## 实机复查

将 `WI_GAME` 指到已配齐本机资源的独立游戏目录。按[验收报告](t07-r1d-residuals.md)选择时段、朝向与状态。计时轮和录像轮分开运行。下列两次调用使用不同的新目录。

```powershell
./tools/r1a/Review-Sites.ps1 -GameDirectory "$env:WI_GAME" -OutputDirectory "$env:RELIGHT_OUT/check" -Cases Reject,GPU -Repeat 3
./tools/r1a/Review-Sites.ps1 -GameDirectory "$env:WI_GAME" -OutputDirectory "$env:RELIGHT_OUT/film" -Cases Film -MeasureMemory
```

`Review-R1B.ps1 -R1C` 是建造厂专项入口。定稿测试的 `audit_r1c_load.py` 需要指定 `--specimen T01`。独立游戏的 `assets/r1b` 中放置 `yard.r1a`、`Generator-T01.r1a`、`Barracks-T01.r1a` 和 `WarFactory-T01.r1a`。普通车队、建造厂错峰、四种建筑同场要分别记录。提交前核对暂存列表，仅发布通用代码、合成反例和公开结论。本机配置、完整检查记录、原始文件、转换包、截图、存档与录像需独立保管。
