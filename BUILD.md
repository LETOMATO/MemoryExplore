# MemoryExplore 构建与复现指南

本文档描述如何从源代码构建、运行和记录 `memory-explore`。当前支持 macOS 和 Linux；Windows 暂不支持构建，待有可验证环境后再考虑恢复。项目不依赖第三方 C 库；构建只需要 CMake、支持 C11 的 C 编译器和对应平台的基础系统 API。

## 1. 项目要求

### 必需工具

- CMake 3.20 或更高版本
- 支持 C11 的 C 编译器
- 支持 Unix Make 或 Ninja 等 CMake 生成器（Make 可由 CMake 自动使用）
- Git（仅用于获取源码）

推荐编译器：


| 平台  | 编译器                                          |
| ----- | ----------------------------------------------- |
| macOS | Apple Clang（随 Xcode Command Line Tools 提供） |
| Linux | GCC 或 Clang                                    |

项目未使用包管理器，也没有必须安装的第三方运行时库。

### macOS 环境准备

```sh
xcode-select --install
brew install cmake
cmake --version
cc --version
```

若没有使用 Homebrew，可直接使用已安装的 CMake；只要 `cmake --version` 返回 3.20 或更高版本即可。

### Linux 环境准备

Debian/Ubuntu：

```sh
sudo apt update
sudo apt install build-essential cmake
```

Fedora：

```sh
sudo dnf install gcc cmake make
```

验证：

```sh
cmake --version
cc --version
```

## 2. 获取源码

在仓库根目录执行。仓库根目录应同时包含 `CMakeLists.txt`、`src/` 和 `include/`。

```sh
git clone git@github.com:LETOMATO/MemoryExplore.git memory-explore
cd memory-explore
git status
```

若源码已经位于本地，直接进入其根目录，不要从 `build/` 或 `src/` 子目录开始构建。

## 3. 标准构建

### macOS 和 Linux

Release 构建：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

可执行文件位置：

```text
build/memory-explore
```

### 使用 Ninja

若已安装 Ninja：

```sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
```

可执行文件为 `build-ninja/memory-explore`。

### Debug 构建

Debug 构建会保留调试信息，但不适合作为性能基准：

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
```

性能测试必须使用 Release 构建。

## 4. 从零开始的干净构建

macOS/Linux：

```sh
rm -rf build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

`build/` 已在 `.gitignore` 中忽略，不应提交构建产物。

## 5. 验证构建

macOS/Linux：

```sh
./build/memory-explore --help
./build/memory-explore list
./build/memory-explore system-info
./build/memory-explore stride --bytes 1M --min-stride 8 --max-stride 64 --reps 2
```

成功的顶层命令应列出：

```text
system-info
stride
matrix
pointer-chase
bandwidth
```

系统未暴露缓存拓扑时，部分字段可能显示 `unavailable`；这是预期降级，不等同于构建失败。

## 6. 命令与参数

所有命令都支持 `--help` 或 `-h`。

参数可以写成：

```sh
./build/memory-explore stride --bytes 64M
./build/memory-explore stride --bytes=64M
```

大小参数支持不区分大小写的二进制后缀：

- `K`、`KB`、`KiB`
- `M`、`MB`、`MiB`
- `G`、`GB`、`GiB`
- 可省略后缀，但裸数字按字节解释

数值不能为负数或零。无后缀时，`4096` 表示 4096 字节；`4096K` 表示 4194304 字节。

所有实验结果均输出为逗号分隔表格，每列固定宽度 20 字符并左对齐填充。读取 CSV 时应裁剪表头和字段值的首尾空白。

所有实验都支持 `--warmup N`，默认执行 1 轮预热；传入 `--warmup 0` 可禁用。预热在测量计时开始前进行，不计入测量值；每个实验按被测访问模式预热。

### `system-info`

```sh
./build/memory-explore system-info
```

作用：输出平台、逻辑 CPU、物理核心、页和内存信息，以及平台可读取的缓存参数。

- Linux 从 `sysconf` 与 `/sys/devices/system/cpu` 读取数据。
- macOS 从公开 `sysctlbyname` 键读取数据。
- 其他平台目前不受支持，CMake 配置会明确报错。

该命令的结果用于记录实验环境，不是缓存计数器实测值。

### `stride`

```sh
./build/memory-explore stride --bytes 64M --min-stride 8 --max-stride 1M --reps 4
```

选项：


| 选项           | 默认值 | 约束和作用                               |
| -------------- | -----: | ---------------------------------------- |
| `--bytes`      |    64M | 工作集字节数；至少 8 字节且是 8 的倍数   |
| `--min-stride` |      8 | 最小步长；至少 8 字节且是 8 的倍数       |
| `--max-stride` |     1M | 最大步长；不得小于最小步长且是 8 的倍数  |
| `--reps`       |      4 | 每个步长重复的完整扫描次数               |
| `--warmup`     |      1 | 每个步长计时前的完整扫描轮数；0 表示关闭 |

步长序列为倍增：从 `--min-stride` 开始，每次乘 2，直到 `--max-stride` 或该序列的下一个值超过最大值为止。

输出：

```text
stride_bytes,ns_per_load
```

每行是一个步长及每次加载的平均纳秒数。

### `matrix`

```sh
./build/memory-explore matrix --size 2048 --reps 3
```

选项：


| 选项       | 默认值 | 约束和作用                               |
| ---------- | -----: | ---------------------------------------- |
| `--size`   |   2048 | 行数和列数                               |
| `--reps`   |      1 | 每种遍历顺序重复次数                     |
| `--warmup` |      1 | 每种遍历顺序计时前的遍历轮数；0 表示关闭 |

矩阵尺寸为 `N x N`、元素为 64 位整数。程序依次测试行优先和列优先遍历。

输出示例：

```text
order,seconds_per_rep,GB_per_s
row,...,...
column,...,...
```

所有列均固定为 20 字符宽并左对齐填充。这里的 GB/s 为按 10^9 字节计量的访问数据量除以实测时间，不是峰值硬件规格。

### `pointer-chase`

```sh
./build/memory-explore pointer-chase --min-bytes 256K --max-bytes 64M --steps 4000000
```

选项：


| 选项                                                                                                                                                                                                                                                                                      |  默认值 | 约束和作用                                                                      |
| ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------: | ------------------------------------------------------------------------------- |
| `--min-bytes`                                                                                                                                                                                                                                                                             |    256K | 最小工作集；必须是 4 的倍数                                                     |
| `--max-bytes`                                                                                                                                                                                                                                                                             |     64M | 最大工作集；必须不小于最小值且元素数不超过 UINT32_MAX                           |
| `--steps`                                                                                                                                                                                                                                                                                 | 4000000 | 每个工作集的最少加载次数                                                        |
| `--warmup`                                                                                                                                                                                                                                                                                |       1 | 每个工作集计时前完整追逐的轮数；每轮执行与`--steps` 相同数量的 load，0 表示关闭 |
| 工作集按倍增从最小值扫描到最大值。每个工作集使用操作系统随机源生成无偏 Sattolo 单环，形成 32 位依赖链；每次加载都依赖前一次加载的结果。macOS 使用`arc4random_uniform` 生成无偏随机索引；Linux 使用 `getrandom` 和拒绝采样。随机源失败时实验会报错退出，不会改用固定种子或弱随机数发生器。 |         |                                                                                 |

输出：

```text
working_set_bytes,ns_per_load
```

两列均固定为 20 字符宽并左对齐填充，保持逗号分隔；读取 CSV 时应对列名和字段值执行空白裁剪。工作集规模跨越缓存容量台阶时，常用于观察平均依赖加载延迟变化。

### `bandwidth`

```sh
./build/memory-explore bandwidth --bytes 32M --read-reps 8 --write-reps 4
```

选项：


| 选项           | 默认值 | 约束和作用                                           |
| -------------- | -----: | ---------------------------------------------------- |
| `--bytes`      |    32M | 缓冲区字节数；必须是 8 的倍数                        |
| `--read-reps`  |      8 | 顺序读完整缓冲区的次数                               |
| `--write-reps` |      4 | 顺序写完整缓冲区的次数                               |
| `--warmup`     |      1 | 读和写测量各自计时前的完整缓冲区访问轮数；0 表示关闭 |

输出为包含顺序读、写结果的 CSV：

```text
operation,GB_per_s
sequential_read,...
sequential_write,...
```

每列固定为 20 字符宽并左对齐填充。读按读取字节数乘重复次数计算；写按写入字节数乘重复次数计算。

## 7. 保存复现结果

建议按平台保存环境快照和原始输出到 `results/<平台名>/`。结果文件不会被 `.gitignore` 忽略；新实验应使用新文件名，避免覆盖历史数据。

```sh
PLATFORM=m5-macos-14
mkdir -p "results/$PLATFORM"
./scripts/collect_env.sh "results/$PLATFORM/env.txt"
./build/memory-explore system-info > "results/$PLATFORM/system-info.txt"
./build/memory-explore stride --bytes 64M --max-stride 1M --reps 4 --warmup 1 \
  > "results/$PLATFORM/stride-run-1.csv"
./build/memory-explore matrix --size 2048 --reps 3 --warmup 1 \
  > "results/$PLATFORM/matrix-run-1.csv"
./build/memory-explore pointer-chase --min-bytes 256K --max-bytes 64M --steps 4000000 --warmup 1 \
  > "results/$PLATFORM/pointer-chase-run-1.csv"
./build/memory-explore bandwidth --bytes 32M --read-reps 8 --write-reps 4 --warmup 1 \
  > "results/$PLATFORM/bandwidth-run-1.csv"
```

每次实验还应记录：

- 日期和时间
- CPU 型号
- OS 和内核/版本
- 编译器及其版本
- CMake 和构建类型
- 电源或温度状态
- 后台负载
- 虚拟机或容器状态
- 线程亲和性
- 精确命令行
- 预热方式
- `--warmup` 值
- 重复次数和统计方法
- 原始输出路径

建议以 `results/run-template.md` 为模板保存配套记录。

### 绘制 stride 曲线

绘图脚本只使用 Python 标准库，可从单个 CSV 生成 SVG 曲线图：

```sh
python3 scripts/plot.py results/<平台名>/stride-run-1.csv
```

默认图片保存在 CSV 旁边，文件名相同、扩展名为 `.svg`。也可对多个重复运行结果叠加绘制，或指定输出路径：

```sh
python3 scripts/plot.py 'results/<平台名>/stride-run-*.csv' \
  --output results/<平台名>/stride-comparison.svg
```

横轴是步长（字节，对数刻度），纵轴是平均每次加载耗时（纳秒）。输入 CSV 需要包含 `stride_bytes` 和 `ns_per_load` 两列；绘图时会裁剪固定宽度填充产生的空白。

获取环境版本示例：

macOS/Linux：

```sh
cmake --version
cc --version
uname -a
./build/memory-explore system-info
```

基准测试应先空闲预热，再重复运行并比较中位数，不应把一次运行或理论峰值当作硬件规格。

## 8. 源码构建映射

顶层构建目标由 `CMakeLists.txt` 定义：

```text
CMakeLists.txt
├── src/main.c                                  命令注册和分发
├── src/common/
│   ├── cli.c                                   通用参数解析
│   ├── timer.c                                 单调计时
│   └── system_info.c                           系统信息通用入口
├── src/platform/
│   ├── linux/system_info_linux.c                Linux sysfs 实现
│   └── macos/system_info_macos.c                macOS sysctl 实现
└── src/experiments/
    ├── basic/
    │   ├── stride.c                            步长扫描
    │   ├── matrix_traversal.c                         行列遍历
    │   ├── associativity.c                     相联度实验预留
    │   └── pointer_chase.c                     依赖链工作集扫描
    ├── bandwidth/
    │   └── read_write.c                        顺序读写带宽
    └── prefetch/
        └── mlp.c                               MLP 实验预留
```

头文件位于：

```text
include/memory_explore/cli.h
include/memory_explore/system_info.h
include/memory_explore/internal/experiments.h
include/memory_explore/internal/system_info_platform.h
include/memory_explore/internal/timer.h
```

CMake 在 macOS 选择 `src/platform/macos/system_info_macos.c`，在 Linux 选择 `src/platform/linux/system_info_linux.c`。其他平台的配置会失败并提示当前支持范围。

`src/experiments/basic/associativity.c` 和 `src/experiments/prefetch/mlp.c` 是未来实验的预留文件；实验实现完成并注册命令后再加入 CMake 构建目标。其他实验主题目录也会在对应实验开始实现时再创建。

## 9. 常见构建问题

### CMake 找不到编译器

macOS 先执行：

```sh
xcode-select --install
```

Linux 先安装 `build-essential` 或 GCC/Clang 开发包。

### CMake 版本过低

升级 CMake 或使用官方二进制包。最低要求是 CMake 3.20。

### 构建成功但找不到可执行文件

- macOS/Linux：检查 `build/memory-explore`
- Ninja：检查实际的 `-B` 输出目录，如 `build-ninja/memory-explore`

### 参数提示“Invalid value”

- 确认未拼写多余空格或未知单位
- 确认数值大于零且符合项目约束
- 对包含空格的单位或参数不要加引号，推荐直接使用 `64M`

### `system-info` 中 Cache details unavailable

Linux 通常表示 `/sys/devices/system/cpu` 不可用或被容器限制。虚拟机中的缓存数据可能是宿主机或 hypervisor 暴露值，不等同于访客机真实硬件拓扑。

macOS 某些 sysctl 键可能因芯片或系统版本而不可用；通用 `hw.l1*/hw.l2*/hw.l3*` 值可能表示最低性能核心级别。

## 10. 可复现性能实验流程

建议按以下顺序执行：

```sh
./build/memory-explore system-info
./build/memory-explore stride --bytes 64M --min-stride 8 --max-stride 1M --reps 4
./build/memory-explore pointer-chase --min-bytes 256K --max-bytes 64M --steps 4000000
./build/memory-explore matrix --size 2048 --reps 3
./build/memory-explore bandwidth --bytes 32M --read-reps 8 --write-reps 4
```

必须注意：

- 不要与后台性能压力混合运行
- 不要在 Debug 构建上比较性能
- 不要把一次结果解释为硬件规格
- 不要把不同 CPU 样本、虚拟机和裸机结果直接比较
- 不要假定虚拟地址冲突等同于物理缓存冲突
- 不实现或运行针对其他进程秘密数据的缓存侧信道攻击
