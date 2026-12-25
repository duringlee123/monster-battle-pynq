# 会思考的怪兽对战（AI 制作的 demo）

> **这是一个 demo，代码由 AI（Claude）编写**，用来验证题目可行，给同学参考。
> 它不是课程作业的正式提交。正式版另外实现，会注明参考了本 demo。

2 对 2 的回合制怪兽对战游戏。PYNQ-Z1 开发板当裁判和对手，电脑只画画面。对手出招前要模拟大量后续对战，这一步有普通代码、**ARM NEON**、**HLS 硬件**三个版本，结果逐位相同，窗口里可以当场切换。

困难难度下，对手想一步（约 246 万场模拟）在板子上实测：

| 普通代码 | NEON | HLS 硬件，1 条流水线 |
|---|---|---|
| 35.2 秒 | 10.3 秒 | 26 毫秒 |

## 1. 先玩起来

**没有板子**：Windows 上装好 Python 3，在本目录打开命令行，运行 `.\play.bat pc`。

**有板子**：

1. 把 `paths.example.txt` 复制成 `paths.txt`，改成自己电脑上的路径。
2. 按第 2 节编译出 `build/game2_pl.elf` 和 `build/monster2.bit`。
3. 接好 USB、打开电源，双击 `play.bat`，约 10 秒开窗。断电后要重新双击。

按键：1–7 点对应的按钮，M 开关音效，B 开关背景音乐。
演示时难度选困难，先用 HLS 打一回合，再切到 NEON 打一回合。普通代码加困难要等半分钟。

## 2. 从源码编译

环境：Windows，PYNQ-Z1（XC7Z020），Vivado / Vivado HLS / SDK 2018.3，装好 PYNQ-Z1 板卡文件。命令在 **Git Bash** 里、在本目录运行，生成物全部进 `build/`。

| 步骤 | 命令 | 大约多久 | 正常的结果 |
|---|---|---|---|
| 1 综合并打包 HLS 模块 | `bash hls/syn.sh 1` | 4–6 分钟 | 最后一行 `IP OK` |
| 2 整机布线 | `bash hw/full.sh 1` | 10–15 分钟 | `MONSTER WNS` 是正数，最后一行 `build/monster2.bit OK` |
| 3 编译板子程序 | `bash sw/build.sh game2` | 几秒 | 打印程序大小 |
| 4 下载并开始玩 | 双击 `play.bat` | 10 秒 | 打开游戏窗口 |

命令里的 `1` 是流水线条数。换成 2 条时，第 1、2 步写 `2`，第 3 步写 `LANES=2 bash sw/build.sh game2`，**三处必须一致**。

## 3. 怎么确认是对的

| 查什么 | 命令 | 正常的结果 |
|---|---|---|
| 板子上三种方法的结果一样 | `bash sw/build.sh bench2`，再 `bash tb/check.sh` | 三行都是 `different numbers 0`，`hash` 相同 |
| HLS 源码和普通代码一样（电脑上） | `bash tb/quick.sh 1` | `different numbers 0` |
| HLS 生成的 Verilog 一样 | `bash tb/cosim.sh 1` | Verilog 一行是 `Pass` |
| 快速版和普通代码一样（电脑上） | `bash tb/pc.sh` | `different numbers 0` |
| 随机连打，逐回合核对 | `python tb/soak2.py 30 COM3` | `wrong 0` |
| 动画和裁判的血量一样 | `python tb/anim_test2.py 30 1 board` | `different from the referee: 0` |

最后两项先运行 `bash sw/load.sh` 把游戏下载到板子上，并关掉游戏窗口。没有板子时把 `COM3` 换成 `pc`，或去掉 `board`。
`quick.sh`、`pc.sh` 需要电脑上有 gcc（例如 MSYS2）。

## 4. 文件在哪

| 位置 | 内容 |
|---|---|
| `sw/rules2.c`、`sw/mon2.h` | 怪兽数据和一个回合的规则 |
| `sw/think2.c` | 普通代码版推演，另外两个版本都和它核对 |
| `sw/think2_vec.c` | NEON 版推演（同一份代码在电脑上用 AVX2） |
| `hls/think2_hls.cpp`、`sw/pl2.c` | HLS 版推演；处理器怎么调用它 |
| `sw/game2.c`、`sw/solve2.c` | 裁判程序；从胜率表里选招 |
| `sw/window/` | 游戏窗口、图片、音效。`bin/` 里两个小程序由 `sw/build_pc.sh` 编译，源码都在仓库里 |
| `hw/` | 整机搭建和布线脚本，含 ILA |
| `tb/` | 核对脚本，`arena2.c` 是 AI 自动对打 |
| `sw/board/` | 板级支持包（只留用到的部分）、下载脚本 |
| `docs/` | [规则、胜率和踩坑记录](docs/原型记录.md)，[性能和资源数据](docs/PPA对比表.md) |

文件名里的 2 指 2 对 2。

## 5. 来源

- 代码、脚本、图片和本说明由 AI（Claude）编写，由使用者提出需求。
- 音效和音乐由 AI（Codex、Claude）从 CC0 录音剪辑，逐条来源见 [SOURCES.md](sw/window/sfx/SOURCES.md)。
- `sw/board/` 里的支持包和初始化脚本由 Xilinx SDK / Vivado 2018.3 生成，版权归 Xilinx，许可见各头文件开头。
- 玩法参考了 rafaelwang112/Pokemon-on-FPGA 和 SuhYoonbeom/VHDL-Pokemon-Demo 的思路，没有使用其代码和素材。

**课程同学使用前**：请先看课程对参考代码和 AI 使用的要求。用到了哪些部分，在自己的报告里写清楚。
