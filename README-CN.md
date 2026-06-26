# Mini EMC & Signal Integrity（迷你电磁兼容与信号完整性）

**从零开始、零依赖的 C 语言实现**，涵盖大学级电磁兼容（EMC）、信号完整性（SI）和电源完整性（PI）理论。每个模块对应 MIT（及其他顶尖大学）的一门或多门课程，将教科书中的公式转化为可运行的 C 代码，实现理论与实践的桥接。

## 子模块总览

| 子模块 | 主题 | 参考课程 |
|--------|------|----------|
| [mini-emc-basics](mini-emc-basics/) | EMC 基础：分贝运算、梯形波频谱、近场/远场分界、屏蔽效能、滤波原理、测量方法（LISN、频谱仪） | MIT 6.630, Stanford EE247, Illinois ECE 451 |
| [mini-emc-compliance](mini-emc-compliance/) | EMC 合规框架：传导/电容/电感/辐射耦合机制、传导与辐射发射、滤波器设计、抗扰度测试（ESD、EFT、浪涌） | Georgia Tech ECE 6350, TU Munich HF Eng. |
| [mini-emi-suppression](mini-emi-suppression/) | EMI 抑制：滤波器综合（L/C/LC/CL/PI/T 拓扑）、铁氧体磁珠、共模扼流圈、X/Y 电容、开关电源噪声、CISPR/FCC/MIL-STD 标准 | MIT 6.630, Berkeley EE117, Michigan EECS 411 |
| [mini-esd-protection](mini-esd-protection/) | ESD 防护：放电模型（HBM、CDM、MM）、TVS 二极管/压敏电阻器件物理、保护电路拓扑、ESD 优化 PCB 布局、IEC 61000-4-2 | MIT 6.630, Stanford EE247 |
| [mini-grounding-shielding](mini-grounding-shielding/) | 接地与屏蔽：接地系统（单点/多点/混合）、屏蔽理论（SE = R + A + B）、孔缝泄漏、腔体谐振、导电衬垫与转移阻抗 | MIT 6.630, Stanford EE247, TU Munich HF Eng. |
| [mini-high-speed-si](mini-high-speed-si/) | 高速信号完整性：传输线理论、串扰（NEXT/FEXT）、差分信号、均衡（CTLE/DFE）、眼图、抖动分解、S 参数、电源分配网络 | Stanford EE247, Illinois ECE 451, Georgia Tech ECE 6350 |
| [mini-pcb-layout](mini-pcb-layout/) | PCB 布局：地平面设计与回流路径、I/O 连接器滤波布局、分区隔离、器件布局、走线规则（3W/20H）、过孔栅栏与保护环 | MIT 6.630, Stanford EE247 |
| [mini-power-integrity](mini-power-integrity/) | 电源完整性：PDN 频域分析、去耦电容模型与选型、目标阻抗、RLC 网络仿真、噪声耦合与优化 | Stanford EE247, Illinois ECE 451 |

## 设计理念

- **零外部依赖** — 纯 C（C99/C11），仅使用 `libc` 和 `libm`
- **模块自包含** — 每个目录自带 `Makefile`、`include/`、`src/`、`examples/`、`demos/`、`tests/`
- **理论到代码的映射** — 每个模块包含 `docs/` 目录，内有课程对齐说明
- **实用演示程序** — LISN 测量仿真、EMI 滤波设计工具、眼图分析器、PDN 阻抗分析工具等

## 构建方式

每个模块相互独立。进入模块目录后运行：

```bash
cd mini-emc-basics
make all    # 构建全部
make test   # 运行测试
```

需要 **GCC** 和 **GNU Make**。

## 项目结构

```
mini-emc-signal-integrity/
├── mini-emc-basics/              # EMC 基础：分贝运算、信号频谱、近远场、屏蔽、滤波、测量
├── mini-emc-compliance/          # EMC 合规：耦合机制、发射建模、滤波器设计、抗扰度测试
├── mini-emi-suppression/         # EMI 抑制：滤波器综合、铁氧体磁珠、共模扼流圈、噪声分析、标准
├── mini-esd-protection/          # ESD 防护：放电模型、TVS 器件、保护电路、PCB 布局
├── mini-grounding-shielding/     # 接地与屏蔽：系统拓扑、屏蔽效能理论、孔缝泄漏、导电衬垫
├── mini-high-speed-si/           # 高速 SI：传输线、串扰、均衡、眼图、抖动
├── mini-pcb-layout/              # PCB 布局：地平面、I/O 滤波、分区、布局、走线、屏蔽
└── mini-power-integrity/         # 电源完整性：PDN 分析、去耦电容、RLC 仿真、优化
```

## 许可证

MIT
