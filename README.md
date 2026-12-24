# MemoryExplore

MemoryExplore 是一个用于观察内存访问模式与缓存/内存层次性能关系的本地微基准项目。当前实验通过耗时和吞吐量间接观察性能，不直接读取硬件缓存命中/未命中计数器。

## 当前实验

- `stride`：比较不同内存访问步长的平均加载耗时。
- `matrix`：比较矩阵行优先与列优先遍历。
- `pointer-chase`：测量不同工作集大小下的依赖加载延迟。
- `bandwidth`：测量顺序读写吞吐量。
- `system-info`：显示操作系统可提供的 CPU、内存和缓存配置。

项目当前支持 macOS 和 Linux，需要 CMake 3.20+ 及 C11 编译器。TLB、预取和多核一致性实验目前不在可运行实现范围内。

## 快速开始

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/memory-explore --help
./build/memory-explore matrix --size 2048 --reps 3
```

完整的构建方式、命令参数、验证步骤和复现实验说明见 [BUILD.md](./BUILD.md)。

微基准结果会受频率调节、温度和后台负载等因素影响。请重复测量并比较结果，不要把单次数据视为硬件规格。
